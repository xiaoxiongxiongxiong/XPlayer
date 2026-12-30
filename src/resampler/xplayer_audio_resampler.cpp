#include "xplayer_audio_resampler.h"

#include "utils/xplayer_utils.h"
#include "utils/xplayer_log.h"

CXPlayerAudioInfo::CXPlayerAudioInfo(AVChannelLayout layout, enum AVSampleFormat fmt, int sample_rate):
    _layout(layout),
    _fmt(fmt),
    _sample_rate(sample_rate)
{
}

bool CXPlayerAudioInfo::operator==(const CXPlayerAudioInfo & other) const
{
    if (0 != av_channel_layout_compare(&_layout, &other._layout))
        return false;

    if (_fmt != other._fmt)
        return false;

    if (_sample_rate != other._sample_rate)
        return false;

    return true;
}

bool CXPlayerAudioInfo::equal(AVChannelLayout layout, enum AVSampleFormat fmt, int sample_rate)
{
    if (0 != av_channel_layout_compare(&_layout, &layout))
        return false;

    if (_fmt != fmt)
        return false;

    if (_sample_rate != sample_rate)
        return false;

    return true;
}

bool CXPlayerAudioResampler::create(const CXPlayerAudioInfo & src, const CXPlayerAudioInfo & dst)
{
    if (src._fmt <= AV_SAMPLE_FMT_NONE || src._fmt >= AV_SAMPLE_FMT_NB)
    {
        xplayer_log_warn("Invalid input format: %d!", src._fmt);
        return false;
    }

    if (dst._fmt <= AV_SAMPLE_FMT_NONE || dst._fmt >= AV_SAMPLE_FMT_NB)
    {
        xplayer_log_warn("Invalid output format: %d!", dst._fmt);
        return false;
    }

    if (dst._layout.nb_channels <= 0)
    {
        xplayer_log_warn("Output channels %d is invalid.", dst._layout.nb_channels);
        return false;
    }

    _in._fmt = src._fmt;
    _out._fmt = dst._fmt;

    if (src == dst)
    {
        _need_rescale = false;
        return true;
    }

    int ret = swr_alloc_set_opts2(&_swr_ctx, &dst._layout, _out._fmt, dst._sample_rate,
                                  &src._layout, _in._fmt, src._sample_rate, 0, nullptr);
    if (0 != ret)
    {
        xplayer_log_error("swr_init failed, err: %s", xpu_ffmpeg_error(ret).c_str());
        return false;
    }

    ret = swr_init(_swr_ctx);
    if (ret < 0)
    {
        xplayer_log_error("swr_init failed, err: %s", xpu_ffmpeg_error(ret).c_str());
        swr_free(&_swr_ctx);
        _swr_ctx = nullptr;
        return false;
    }

    _in = src;
    _out = dst;
    _need_rescale = true;

    return true;
}

void CXPlayerAudioResampler::destroy()
{
    if (nullptr != _swr_ctx)
    {
        swr_close(_swr_ctx);
        swr_free(&_swr_ctx);
        _swr_ctx = nullptr;
    }
}

bool CXPlayerAudioResampler::resample(const AVFrame * src, AVFrame * dst)
{
    if (nullptr == src || nullptr == dst)
    {
        xplayer_log_warn("Input param is nullptr!");
        return false;
    }

    if (!_in.equal(src->ch_layout, static_cast<AVSampleFormat>(src->format), src->sample_rate))
    {
        CXPlayerAudioInfo pai(src->ch_layout, static_cast<AVSampleFormat>(src->format), src->sample_rate);
        destroy();
        if (!create(pai, _out))
        {
            xplayer_log_warn("Reopen resampler failed!");
            return false;
        }
    }

    if (!_need_rescale)
    {
        int ret = av_frame_ref(dst, src);
        if (0 != ret)
        {
            xplayer_log_warn("av_frame_ref failed, err: %s", xpu_ffmpeg_error(ret).c_str());
            return false;
        }

        return true;
    }

    if (nullptr == _swr_ctx)
    {
        xplayer_log_warn("rescaler is not open!");
        return false;
    }

    dst->format = _out._fmt;
    dst->sample_rate = _out._sample_rate;
    av_channel_layout_copy(&dst->ch_layout, &_out._layout);

    int ret = swr_convert_frame(_swr_ctx, dst, src);
    if (0 != ret)
    {
        xplayer_log_error("swr_convert_frame failed, err: %s", xpu_ffmpeg_error(ret).c_str());
        return false;
    }

    return true;
}
