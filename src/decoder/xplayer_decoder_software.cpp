#include "xplayer_decoder_software.h"

extern "C" {
#include "libavutil/frame.h"
#include "libavcodec/avcodec.h"
}

#include "utils/xplayer_log.h"

bool CXPlayerDecoderSoftware::create(const AVCodecParameters * codec_par)
{
    if (nullptr == codec_par)
    {
        xplayer_log_warn("Invalid params");
        return false;
    }

    auto * codec = avcodec_find_decoder(codec_par->codec_id);
    if (nullptr == codec)
    {
        xplayer_log_warn("Find decoder by id '%d' failed", codec_par->codec_id);
        return false;
    }

    _ctx = avcodec_alloc_context3(codec);
    if (nullptr == _ctx)
    {
        xplayer_log_error("avcodec_alloc_context3 failed for decoder %d", codec_par->codec_id);
        return false;
    }

    int ret = avcodec_parameters_to_context(_ctx, codec_par);
    if (ret < 0)
    {
        xplayer_log_warn("Copy parameters to decoder '%d' failed", codec_par->codec_id);
        avcodec_free_context(&_ctx);
        return false;
    }

    ret = avcodec_open2(_ctx, codec, nullptr);
    if (0 != ret)
    {
        xplayer_log_error("Open decoder '%d' failed", codec_par->codec_id);
        avcodec_free_context(&_ctx);
        return false;
    }

    return true;
}

void CXPlayerDecoderSoftware::destroy()
{
    ICXPlayerDecoder::destroy();
}

ID3D11Device * CXPlayerDecoderSoftware::getID3D11Device()
{
    return nullptr;
}

bool CXPlayerDecoderSoftware::clear()
{
    return ICXPlayerDecoder::clear();
}

bool CXPlayerDecoderSoftware::send(const AVPacket * pkt)
{
    return ICXPlayerDecoder::send(pkt);
}

bool CXPlayerDecoderSoftware::recv(AVFrame * frm, bool & got, bool & over)
{
    return ICXPlayerDecoder::recv(frm, got, over);
}

XPLAYER_DECODER_TYPE CXPlayerDecoderSoftware::getType() const
{
    return XPLAYER_DECODER_SOFTWARE;
}
