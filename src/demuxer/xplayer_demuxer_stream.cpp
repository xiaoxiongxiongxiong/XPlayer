#include "xplayer_demuxer_stream.h"
#include "utils/xplayer_log.h"

CXPlayerDemuxerStream::CXPlayerDemuxerStream(AVStream * s, int64_t timeout_ms):
    _s(s),
    _timeout_ms(timeout_ms)
{
    if (s)
    {
        _stream_index = s->index;
    }
}

CXPlayerDemuxerStream::~CXPlayerDemuxerStream()
{
}

bool CXPlayerDemuxerStream::processPacketTimecode(AVPacket & pkt)
{
    if (nullptr == _s)
    {
        xplayer_log_warn("Stream ptr is nullptr");
        return false;
    }

    if (_stream_index != pkt.stream_index)
    {
        xplayer_log_warn("Stream index mismatch, expacted %d, got %d", _stream_index, pkt.stream_index);
        return false;
    }

    if (!predictPacketTimecode(pkt))
        return false;

    if (!validatePacketTimecode(pkt))
        fixPacketTimecode(pkt);

    return true;
}

bool CXPlayerDemuxerStream::checkReadPacketTimeout()
{
    return true;
}

int CXPlayerDemuxerStream::checkSpeed(const AVPacket & pkt)
{
    return 0;
}

void CXPlayerDemuxerStream::reset()
{
    _next_dts = AV_NOPTS_VALUE;
    _next_pts = AV_NOPTS_VALUE;
}

bool CXPlayerDemuxerStream::predictPacketTimecode(const AVPacket & pkt)
{
    int64_t ts_delta = 0;
    if (AVMEDIA_TYPE_AUDIO == _s->codecpar->codec_type)
    {
        if (_s->codecpar->sample_rate > 0 && _s->codecpar->frame_size > 0)
        {
            auto tmp = av_make_q(1, _s->codecpar->sample_rate);
            ts_delta = av_rescale_q(_s->codecpar->frame_size, tmp, _s->time_base);
        }
        else if (AV_NOPTS_VALUE != pkt.duration)
            ts_delta = pkt.duration;
    }
    else if (AVMEDIA_TYPE_VIDEO == _s->codecpar->codec_type)
    {
        if (pkt.duration && pkt.duration < _jump_threshold_tc)
            ts_delta = pkt.duration;
        else if (0 != _s->codecpar->framerate.num)
            ts_delta = av_rescale_q(AV_TIME_BASE, _s->codecpar->framerate, _s->time_base);
    }
    if (AV_NOPTS_VALUE != pkt.dts)
    {
        _next_dts = pkt.dts + ts_delta;
    }
    if (AV_NOPTS_VALUE != pkt.pts)
    {
        _next_pts = pkt.pts + ts_delta;
    }
    _tc_offset = ts_delta;

    return true;
}

bool CXPlayerDemuxerStream::validatePacketTimecode(const AVPacket & pkt)
{
    return true;
}

bool CXPlayerDemuxerStream::fixPacketTimecode(AVPacket & pkt)
{
    return true;
}
