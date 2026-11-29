#include "xplayer_filter_bitstream.h"
#include "xplayer_utils.h"

extern "C" {
#include "libavcodec/avcodec.h"
#include "libavcodec/bsf.h"
}

int CXPlayerFilterBsf::create(AVCodecParameters * par)
{
    if (nullptr == par)
    {
        _err = xpu_format_string("Input param is nullptr");
        return -1;
    }

    const char * bsf_name = nullptr;
    if (AV_CODEC_ID_H264 == par->codec_id)
        bsf_name = "h264_mp4toannexb";
    else if (AV_CODEC_ID_HEVC == par->codec_id)
        bsf_name = "hevc_mp4toannexb";
    else
    {
        _err = xpu_format_string("Unsupported codec '%s'", avcodec_get_name(par->codec_id));
        return 0;
    }

    auto * filter = av_bsf_get_by_name(bsf_name);
    if (nullptr == filter)
    {
        _err = xpu_format_string("av_bsf_get_by_name '%s' failed", bsf_name);
        return -1;
    }

    int ret = av_bsf_alloc(filter, &_ctx);
    if (0 != ret)
    {
        goto err;
    }

    ret = avcodec_parameters_copy(_ctx->par_in, par);
    if (ret < 0)
    {
        av_bsf_free(&_ctx);
        goto err;
    }

    ret = av_bsf_init(_ctx);
    if (ret < 0)
    {
        av_bsf_free(&_ctx);
        goto err;
    }

    ret = avcodec_parameters_copy(par, _ctx->par_out);
    if (ret < 0)
    {
        av_bsf_free(&_ctx);
        goto err;
    }

    return 1;

err:
    char buff[AV_ERROR_MAX_STRING_SIZE] = { 0 };
    av_make_error_string(buff, AV_ERROR_MAX_STRING_SIZE, ret);
    _err = xpu_format_string("%s", buff);
    return -1;
}

void CXPlayerFilterBsf::destroy()
{
    if (nullptr != _ctx)
    {
        av_bsf_free(&_ctx);
    }
}

bool CXPlayerFilterBsf::send(AVPacket & pkt)
{
    if (nullptr == _ctx)
    {
        _err = xpu_format_string("Not initialized yet");
        return false;
    }

    int ret = av_bsf_send_packet(_ctx, &pkt);
    if (0 != ret)
    {
        char buff[AV_ERROR_MAX_STRING_SIZE] = { 0 };
        av_make_error_string(buff, AV_ERROR_MAX_STRING_SIZE, ret);
        _err = xpu_format_string("%s", buff);
        return false;
    }

    return true;
}

bool CXPlayerFilterBsf::recv(AVPacket & pkt, bool & got)
{
    got = false;

    if (nullptr == _ctx)
    {
        _err = xpu_format_string("Not initialized yet");
        return false;
    }

    int ret = av_bsf_receive_packet(_ctx, &pkt);
    if (0 != ret)
    {
        if (AVERROR(EAGAIN) == ret || AVERROR_EOF == ret)
            return true;

        char buff[AV_ERROR_MAX_STRING_SIZE] = { 0 };
        av_make_error_string(buff, AV_ERROR_MAX_STRING_SIZE, ret);
        _err = xpu_format_string("%s", buff);
        return false;
    }

    got = true;

    return true;
}

const char * CXPlayerFilterBsf::err() const
{
    return _err.c_str();
}
