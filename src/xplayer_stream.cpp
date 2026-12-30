#include "xplayer_stream.h"

extern "C" {
#include "libavcodec/avcodec.h"
#include "libavutil/display.h"
}

#include "xplayer_log.h"
#include "xplayer_utils.h"
#include "xplayer_config.h"
#include "xplayer_filter_bitstream.h"
#include "xplayer_decoder.h"
#include "xplayer_video_rescaler.h"
#include "xplayer_audio_resampler.h"
#include "xplayer_audio_speex.h"

CXPlayerStream::CXPlayerStream(int index) :
    _index(index)
{
    _pkt_dts = AV_NOPTS_VALUE;
}

CXPlayerStream::~CXPlayerStream()
{
    _index = -1;
}

bool CXPlayerStream::init(const AVCodecParameters * codecpar, const AVRational & timebase, const AVRational & fps)
{
    if (nullptr == codecpar)
    {
        xplayer_log_warn("Invalid params");
        return false;
    }

    const auto cache_duration = CXPlayerConfig::uniqueInstance().get<xplayer_cache_duration_t>();
    const auto radio = static_cast<float>(cache_duration) / 1000.0f;

    if (AVMEDIA_TYPE_AUDIO == codecpar->codec_type)
    {
        auto pkts = static_cast<float>(codecpar->sample_rate) / static_cast<float>(codecpar->frame_size);
        _max_pkts = static_cast<int>(ceil(radio * pkts));
    }
    else if (AVMEDIA_TYPE_VIDEO == codecpar->codec_type)
    {
        auto pkts = static_cast<float>(av_q2d(codecpar->framerate));
        if (0 == codecpar->framerate.den || 0 == codecpar->framerate.num)
            pkts = static_cast<float>(av_q2d(fps));
        if (pkts < 1.0f && (0 == fps.den || 0 == fps.num))
            pkts = 25.0f;
        _max_pkts = static_cast<int>(ceil(radio * pkts));
    }
    else
    {
        xplayer_log_warn("Unsupported codec type: %d", codecpar->codec_type);
        return false;
    }

    _codecpar = avcodec_parameters_alloc();
    if (nullptr == _codecpar)
    {
        xplayer_log_warn("avcodec_parameters_alloc failed");
        return false;
    }

    int ret = avcodec_parameters_copy(_codecpar, codecpar);
    if (ret < 0)
    {
        char buff[AV_ERROR_MAX_STRING_SIZE] = { 0 };
        av_make_error_string(buff, AV_ERROR_MAX_STRING_SIZE, ret);
        xplayer_log_warn("%s", buff);
        avcodec_parameters_free(&_codecpar);
        return false;
    }

    _timebase = timebase;
    _max_frms = CXPlayerConfig::uniqueInstance().get<xplayer_cache_frame_t>();

    return true;
}

void CXPlayerStream::uninit()
{
    if (nullptr == _codecpar)
        return;

    _running.store(false);
    _cond.notify_one();
    _frms_cond.notify_one();
    if (_thr.joinable())
        _thr.join();

    reset();
    avcodec_parameters_free(&_codecpar);
    destroyDecoder();
    destroyFilter();
    uninitAudioSpeex();
    uninitResampler();
    uninitRescaler();
}

bool CXPlayerStream::prepare(const xplayer_specs_t & specs, const std::vector<AVPixelFormat> & formats)
{
    _formats = formats;
    _specs = specs;

    //if (!createFilter())
    //    return false;

    if (!createDecoder())
        return false;

    try
    {
        _running.store(true);
        _thr = std::thread{ &CXPlayerStream::decodeThr, this };
    }
    catch (const std::exception & e)
    {
        xplayer_log_error("%s", e.what());
        return false;
    }

    return true;
}

void CXPlayerStream::setSpeed(double speed)
{
    if (_speex)
        _speex->setSpeed(speed);
    _speed.store(speed);
}

bool CXPlayerStream::send(AVPacket & pkt, int64_t ver, const bool & over)
{
    if (over)
    {
        _demux_over.store(true);
        _cond.notify_one();
        return true;
    }

    if (_index != pkt.stream_index)
    {
        xplayer_log_warn("Stream index mismatch");
        return false;
    }

    if (AV_NOPTS_VALUE != pkt.dts && AV_NOPTS_VALUE != _pkt_dts && pkt.dts < _pkt_dts)
    {
        xplayer_log_warn("Recv non-increasing timecode");
        return false;
    }

    _demux_over.store(over);

    if (AV_NOPTS_VALUE != pkt.dts)
    {
        _pkt_dts = pkt.dts;
    }

    if (!_bsf)
    {
        _pkts.push(std::make_pair(ver, pkt));
        _cond.notify_one();
        return true;
    }

    bool succ = _bsf->send(pkt);
    av_packet_unref(&pkt);
    if (!succ)
    {
        xplayer_log_warn("%s", _bsf->err());
        return false;
    }

    bool got = false;
    do 
    {
        AVPacket tmp = {};
        if (!_bsf->recv(tmp, got))
        {
            xplayer_log_warn("%s", _bsf->err());
            break;
        }
        if (got)
        {
            _pkts.push(std::make_pair(ver, tmp));
            _cond.notify_one();
        }
    } while (got);

    return true;
}

bool CXPlayerStream::recv(std::shared_ptr<AVFrame> & frm, bool & got, bool & over)
{
    if (!_frms.pop(frm))
    {
        got = false;
        over = _decode_over.load();
        return true;
    }

    got = true;
    over = false;
    _frms_cond.notify_one();

    return true;
}

void CXPlayerStream::clear()
{
    _need_reset.store(true);
    _cond.notify_one();
    _frms_cond.notify_one();

    std::unique_lock<std::mutex> lck(_reset_mtx);
    _reset_cond.wait(lck, [&] { return !_running.load() || !_need_reset.load(); });
}

bool CXPlayerStream::isFull()
{
    return _max_pkts <= _pkts.size();
}

void CXPlayerStream::updateVersion(int64_t ver)
{
    _ver.store(ver);
}

int64_t CXPlayerStream::timestamp(int64_t timecode)
{
    if (AV_NOPTS_VALUE == timecode)
        return AV_NOPTS_VALUE;

    return timecode * _timebase.num * 1000 / _timebase.den;
}

int64_t CXPlayerStream::frameDuration()
{
    return static_cast<int64_t>(1000.0 / av_q2d(_codecpar->framerate));
}

double CXPlayerStream::getRotation()
{
    if (nullptr == _codecpar)
        return 0.0;

    const auto * sd = av_packet_side_data_get(_codecpar->coded_side_data, _codecpar->nb_coded_side_data, AV_PKT_DATA_DISPLAYMATRIX);
    if (nullptr == sd)
    {
        xplayer_log_warn("av_packet_side_data_get failed");
        return 0.0;
    }

    double theta = av_display_rotation_get(reinterpret_cast<int32_t *>(sd->data));
    theta = std::fmod(theta, 360.0);
    if (theta < 0) theta += 360.0;

    return theta;
}

ID3D11Device * CXPlayerStream::getDevice()
{
    if (nullptr != _decoder)
        return _decoder->getID3D11Device();
    return nullptr;
}

bool CXPlayerStream::createFilter()
{
    _bsf = std::make_unique<CXPlayerFilterBsf>();
    if (nullptr == _bsf)
    {
        xplayer_log_error("Create filter failed");
        return false;
    }

    int ret = _bsf->create(_codecpar);
    if (1 != ret)
    {
        xplayer_log_warn("%s", _bsf->err());
        _bsf.reset();
        _bsf = nullptr;
        return 0 == ret;
    }

    return true;
}

void CXPlayerStream::destroyFilter()
{
    if (nullptr != _bsf)
    {
        _bsf->destroy();
        _bsf.reset();
        _bsf = nullptr;
    }
}

bool CXPlayerStream::createDecoder()
{
    // 视频优先使用硬件解码
    if (AVMEDIA_TYPE_VIDEO == _codecpar->codec_type && XPLAYER_DECODER_HARDWARE == _specs.video_decoder)
    {
        std::string specs;
        if (XPLAYER_VIDEO_RENDERER_D3D11 == _specs.video_renderer)
            specs.append("xplayer_zero_copy=true");
        else
            specs.append("xplayer_zero_copy=false");
        _decoder = CXPlayerDecoderFactory::create(XPLAYER_DECODER_HARDWARE, _codecpar, specs);
        if (nullptr != _decoder)
            return true;

        xplayer_log_warn("Create hardware decoder failed, use software");
    }

    _decoder = CXPlayerDecoderFactory::create(XPLAYER_DECODER_SOFTWARE, _codecpar);
    if (nullptr == _decoder)
    {
        xplayer_log_warn("Create software decoder failed");
        return false;
    }

    return true;
}

void CXPlayerStream::destroyDecoder()
{
    if (nullptr == _decoder)
        return;

    _decoder->destroy();
    _decoder.reset();
    _decoder = nullptr;
}

bool CXPlayerStream::initRescaler(int format, int width, int height)
{
    if (nullptr != _rescaler)
        return true;

    if (_formats.empty())
    {
        xplayer_log_warn("Supported pixel format is empty");
        return false;
    }

    _rescaler = std::make_unique<CXPlayerVideoRescaler>();
    if (nullptr == _rescaler)
    {
        xplayer_log_error("Create CXPlayerVideoRescaler instance failed");
        return false;
    }

    auto pix_fmt = static_cast<AVPixelFormat>(format);
    auto found = std::find(_formats.begin(), _formats.end(), pix_fmt);
    if (_formats.end() == found)
    {
        pix_fmt = _formats[0];
    }

    CXPlayerVideoInfo src(static_cast<AVPixelFormat>(format), width, height);
    CXPlayerVideoInfo dst(pix_fmt, width, height);
    if (!_rescaler->create(src, dst))
    {
        xplayer_log_warn("Create rescaler failed");
        _rescaler.reset();
        _rescaler = nullptr;
        return false;
    }

    return true;
}

void CXPlayerStream::uninitRescaler()
{
    if (nullptr == _rescaler)
        return;

    _rescaler->destroy();
    _rescaler.reset();
    _rescaler = nullptr;
}

bool CXPlayerStream::initResampler(const AVChannelLayout & layout, int format, int sample_rate)
{
    if (nullptr == _codecpar)
    {
        xplayer_log_warn("Invalid params");
        return false;
    }

    if (nullptr != _resampler)
        return true;

    _resampler = std::make_unique<CXPlayerAudioResampler>();
    if (nullptr == _resampler)
    {
        xplayer_log_error("Create CXPlayerAudioResampler instance failed");
        return false;
    }

    CXPlayerAudioInfo src(layout, static_cast<AVSampleFormat>(format), sample_rate);
    AVChannelLayout dst_layout{};
    av_channel_layout_default(&dst_layout, 2);
    CXPlayerAudioInfo dst(dst_layout, AV_SAMPLE_FMT_S16, sample_rate);
    if (!_resampler->create(src, dst))
    {
        xplayer_log_warn("Create resampler failed");
        _resampler.reset();
        _resampler = nullptr;
        return false;
    }

    return true;
}

void CXPlayerStream::uninitResampler()
{
    if (nullptr == _resampler)
        return;

    _resampler->destroy();
    _resampler.reset();
    _resampler = nullptr;
}

bool CXPlayerStream::initAudioSpeex(int channels, int sample_rate, int frame_size)
{
    if (_speex)
    {
        return true;
    }

    _speex = std::make_unique<CXPlayerAudioSpeex>();
    if (nullptr == _speex)
    {
        xplayer_log_error("Create CXPlayerAudioSpeex instance failed");
        return false;
    }

    if (!_speex->create(channels, sample_rate, frame_size))
    {
        xplayer_log_warn("%s", _speex->err());
        _speex.reset();
        _speex = nullptr;
        return false;
    }

    _speex->setSpeed(_speed.load());

    return true;
}

void CXPlayerStream::uninitAudioSpeex()
{
    if (nullptr != _speex)
    {
        _speex->destroy();
        _speex.reset();
        _speex = nullptr;
    }
}

void CXPlayerStream::decodeThr()
{
    bool flush_decoder = false;
    while (_running.load())
    {
        std::unique_lock<std::mutex> lck(_mtx);
        _cond.wait(lck, [&] { return !_running.load() || !_pkts.empty() || _demux_over.load() || _need_reset.load(); });

        if (_need_reset.load())
        {
            reset();
            _need_reset.store(false);
            _reset_cond.notify_one();
        }

        std::pair<int64_t, AVPacket> tmp;
        bool succ = true;
        if (_pkts.pop(tmp))
        {
            auto & pkt = tmp.second;
            if (tmp.first < _ver.load())
            {
                av_packet_unref(&pkt);
                if (!flush_decoder)
                {
                    flush_decoder = true;
                    _decoder->clear();
                }
                continue;
            }

            succ = _decoder->send(&pkt);
            av_packet_unref(&pkt);
            flush_decoder = false;
        }
        else if (_demux_over.load() && !_flushed.load())
        {
            succ = _decoder->send(nullptr);
            _flushed.store(true);
        }
        else
            continue;

        if (!succ)
        {
            xplayer_log_warn("Send AVPacket failed");
            break;
        }

        bool got = false;
        bool over = false;
        do 
        {
            std::shared_ptr<AVFrame> frm(av_frame_alloc(), [](AVFrame * f)
            {
                if (f) av_frame_free(&f);
            });
            if (nullptr == frm)
            {
                xplayer_log_warn("No enough memory");
                break;
            }

            succ = _decoder->recv(frm.get(), got, over);
            if (got)
            {
                {
                    std::unique_lock<std::mutex> frms_lck(_frms_mtx);
                    _frms_cond.wait(frms_lck, [&] { return !_running.load() || _frms.size() <= _max_frms || _need_reset.load(); });

                    if (!_running.load() || _need_reset.load())
                        break;
                }

                if (AVMEDIA_TYPE_VIDEO == _codecpar->codec_type)
                    processVideoFrame(frm);
                else if (AVMEDIA_TYPE_AUDIO == _codecpar->codec_type)
                    processAudioFrame(frm);
            }

            if (!succ)
            {
                xplayer_log_warn("Recv AVFrame failed");
                break;
            }

            if (over)
            {
                _decode_over.store(true);
                break;
            }
        } while (got);
    }

    _running.store(false);
}

bool CXPlayerStream::processVideoFrame(const std::shared_ptr<AVFrame> & src)
{
    if (src->format == AV_PIX_FMT_D3D11)
    {
        _frms.push(src);
        return true;
    }

    if (!initRescaler(src->format, src->width, src->height))
        return false;

    std::shared_ptr<AVFrame> frm(av_frame_alloc(), [](AVFrame * f)
    {
        if (f) av_frame_free(&f);
    });
    if (nullptr == frm)
    {
        xplayer_log_warn("No enough memory");
        return false;
    }

    if (!_rescaler->rescale(src.get(), frm.get()))
    {
        xplayer_log_warn("rescale failed");
        return false;
    }

    _frms.push(frm);

    return true;
}

bool CXPlayerStream::processAudioFrame(const std::shared_ptr<AVFrame> & src)
{
    if (!initResampler(src->ch_layout, src->format, src->sample_rate))
        return false;

    std::shared_ptr<AVFrame> frm(av_frame_alloc(), [](AVFrame * f)
    {
        if (f) av_frame_free(&f);
    });
    if (nullptr == frm)
    {
        xplayer_log_warn("No enough memory");
        return false;
    }

    if (!_resampler->resample(src.get(), frm.get()))
    {
        xplayer_log_warn("resample failed");
        return false;
    }

    if (1.0 == _speed.load())
    {
        _frms.push(frm);
        return true;
    }

    if (!initAudioSpeex(2, src->sample_rate, _codecpar->frame_size))
        return false;

    if (!_speex->send(frm->data[0], frm->linesize[0]))
    {
        xplayer_log_warn("%s", _speex->err());
        return false;
    }

    int bytes = 0;
    const auto len = frm->linesize[0];
    do 
    {
        std::vector<uint8_t> cache(len);
        bytes = _speex->recv(cache.data(), len);
        if (bytes <= 0)
            continue;

        _cache.insert(_cache.end(), cache.begin(), cache.begin() + bytes);
        if (_cache.size() < len)
            continue;

        auto tmp = makeAudioFrame(src, _cache.data(), len);
        if (nullptr == tmp)
            return false;

        _frms.push(tmp);
        _cache.erase(_cache.begin(), _cache.begin() + len);
    } while (bytes > 0);

    return true;
}

std::shared_ptr<AVFrame> CXPlayerStream::makeAudioFrame(const std::shared_ptr<AVFrame> & src, const uint8_t * data, int len)
{
    std::shared_ptr<AVFrame> frm(av_frame_alloc(), [](AVFrame * f)
    {
        if (f) av_frame_free(&f);
    });
    if (nullptr == frm)
    {
        xplayer_log_warn("No enough memory");
        return nullptr;
    }

    frm->format = AV_SAMPLE_FMT_S16;
    av_channel_layout_from_string(&frm->ch_layout, "stereo");
    frm->sample_rate = src->sample_rate;
    frm->nb_samples = src->nb_samples;
    int ret = av_frame_copy_props(frm.get(), src.get());
    if (0 != ret)
    {
        xplayer_log_warn("%s", xpu_ffmpeg_error(ret).c_str());
        return nullptr;
    }

    ret = av_frame_get_buffer(frm.get(), 0);
    if (0 != ret)
    {
        xplayer_log_warn("%s", xpu_ffmpeg_error(ret).c_str());
        return nullptr;
    }

    memcpy(frm->data[0], data, len);
    frm->linesize[0] = len;

    return frm;
}

void CXPlayerStream::reset()
{
    std::pair<int64_t, AVPacket> tmp;
    while (_pkts.pop(tmp))
    {
        auto & pkt = tmp.second;
        av_packet_unref(&pkt);
    }

    _pkts.clear();
    _frms.clear();
    _frms_cond.notify_one();
    _pkt_dts = AV_NOPTS_VALUE;
    if (_decoder)
        _decoder->clear();
    if (_speex)
        _speex->clear();
}
