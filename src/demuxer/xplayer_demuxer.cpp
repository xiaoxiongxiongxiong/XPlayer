#include "xplayer_demuxer.h"

extern "C" {
#include "libavformat/avformat.h"
}
#include "utils/xplayer_utils.h"
#include "xplayer_param_parser.h"

bool CXPlayerDemuxImpl::open(const std::string & url, const std::string & specs)
{
    AVDictionary * dict = nullptr;

    CXPlayerParser pp;
    if (!pp.parse(specs, ':', '=', XPLAYER_PARSER_ALL))
    {
        _err = xpu_format_string("Parse '%s' failed", specs.c_str());
        return false;
    }

    auto kvs = pp.get();
    for (const auto & kv : kvs)
    {
        av_dict_set(&dict, kv.first.c_str(), kv.second.c_str(), 0);
    }

    int ret = avformat_open_input(&_ctx, url.c_str(), nullptr, &dict);
    if (nullptr != dict)
        av_dict_free(&dict);
    if (0 != ret)
    {
        char buff[AV_ERROR_MAX_STRING_SIZE] = {};
        av_make_error_string(buff, AV_ERROR_MAX_STRING_SIZE, ret);
        _err.assign(buff);
        return false;
    }

    ret = avformat_find_stream_info(_ctx, nullptr);
    if (ret < 0)
    {
        char buff[AV_ERROR_MAX_STRING_SIZE] = {};
        av_make_error_string(buff, AV_ERROR_MAX_STRING_SIZE, ret);
        _err.assign(buff);
        avformat_close_input(&_ctx);
        return false;
    }

    const auto timebase = av_make_q(1, AV_TIME_BASE);
    _duration_ms = static_cast<int64_t>(static_cast<double>(_ctx->duration) * av_q2d(timebase) * 1000.0);

    return true;
}

void CXPlayerDemuxImpl::close()
{
    if (nullptr != _ctx)
    {
        avformat_close_input(&_ctx);
        _ctx = nullptr;
    }
}

int64_t CXPlayerDemuxImpl::duration() const
{
    return _duration_ms;
}

int CXPlayerDemuxImpl::getStreamsCount()
{
    if (nullptr == _ctx)
        return 0;

    return static_cast<int>(_ctx->nb_streams);
}

// 获取流信息
AVStream * CXPlayerDemuxImpl::getStreamInfo(const int index)
{
    if (nullptr == _ctx)
    {
        _err = xpu_format_string("not open yet");
        return nullptr;
    }

    if (index < 0 || index >= static_cast<int>(_ctx->nb_streams))
    {
        _err = xpu_format_string("invalid stream index: %d", index);
        return nullptr;
    }

    return _ctx->streams[index];
}

int CXPlayerDemuxImpl::seek(int stream_index, int64_t timestamp)
{
    if (nullptr == _ctx)
    {
        _err = xpu_format_string("not open yet");
        return -1;
    }

    if (stream_index < 0 || stream_index >= static_cast<int>(_ctx->nb_streams))
    {
        _err = xpu_format_string("invalid stream index: %d", stream_index);
        return -1;
    }

    const auto time_base = _ctx->streams[stream_index]->time_base;
    const auto ts = static_cast<int64_t>(static_cast<double>(timestamp) / av_q2d(time_base) / 1000.0);
    int ret = av_seek_frame(_ctx, stream_index, ts, AVSEEK_FLAG_BACKWARD);
    if (ret < 0)
    {
        char buff[AV_ERROR_MAX_STRING_SIZE] = {};
        av_make_error_string(buff, AV_ERROR_MAX_STRING_SIZE, ret);
        _err = xpu_format_string("%s", buff);
    }

    return ret;
}

bool CXPlayerDemuxImpl::readPacket(AVPacket & pkt, bool & over)
{
    if (nullptr == _ctx)
    {
        _err = xpu_format_string("not open yet");
        return false;
    }

    int ret = av_read_frame(_ctx, &pkt);
    if (0 != ret)
    {
        if (AVERROR_EOF == ret)
        {
            over = true;
            return true;
        }

        char buff[AV_ERROR_MAX_STRING_SIZE] = { 0 };
        av_make_error_string(buff, AV_ERROR_MAX_STRING_SIZE, ret);
        _err = xpu_format_string("%s", buff);
        return false;
    }

    return true;
}

const char * CXPlayerDemuxImpl::err() const
{
    return _err.c_str();
}
