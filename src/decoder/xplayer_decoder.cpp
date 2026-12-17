#include "xplayer_decoder.h"

extern "C" {
#include "libavutil/frame.h"
#include "libavcodec/avcodec.h"
}

#include "utils/xplayer_utils.h"
#include "utils/xplayer_log.h"
#include "xplayer_decoder_software.h"
#include "xplayer_decoder_hardware.h"

void ICXPlayerDecoder::destroy()
{
    if (nullptr == _ctx)
        return;

    avcodec_free_context(&_ctx);
}

bool ICXPlayerDecoder::clear()
{
    if (nullptr == _ctx)
    {
        xplayer_log_warn("Decoder not open yet");
        return false;
    }

    avcodec_flush_buffers(_ctx);

    return true;
}

bool ICXPlayerDecoder::send(const AVPacket * pkt)
{
    if (nullptr == _ctx)
    {
        xplayer_log_warn("Decoder not open yet");
        return false;
    }

    int ret = avcodec_send_packet(_ctx, pkt);
    if (0 != ret)
    {
        xplayer_log_error("%s", xpu_ffmpeg_error(ret).c_str());
        return false;
    }

    return true;
}

bool ICXPlayerDecoder::recv(AVFrame * frm, bool & got, bool & over)
{
    if (nullptr == _ctx)
    {
        xplayer_log_warn("Decoder not open yet");
        return false;
    }

    int ret = avcodec_receive_frame(_ctx, frm);
    if (0 != ret)
    {
        got = false;
        if (AVERROR(EAGAIN) == ret)
        {
            return true;
        }
        if (AVERROR_EOF == ret)
        {
            over = true;
            return true;
        }
        xplayer_log_error("%s", xpu_ffmpeg_error(ret).c_str());
        return false;
    }

    got = true;

    return true;
}

bool ICXPlayerDecoder::initCodecContext(const AVCodecParameters * codec_par, const AVCodec *& codec, const std::string & specs)
{
    if (nullptr == codec_par)
    {
        xplayer_log_warn("Invalid params");
        return false;
    }

    if (!_xdp.parse(specs))
    {
        xplayer_log_warn("Parse specs '%s' failed", specs.c_str());
        return false;
    }

    codec = avcodec_find_decoder(codec_par->codec_id);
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

    return true;
}

std::unique_ptr<ICXPlayerDecoder> CXPlayerDecoderFactory::create(
    XPLAYER_DECODER_TYPE type, const AVCodecParameters * codec_par, const std::string & specs)
{
    std::unique_ptr<ICXPlayerDecoder> decoder;
    if (XPLAYER_DECODER_SOFTWARE == type)
    {
        auto ctx = std::make_unique<CXPlayerDecoderSoftware>();
        if (nullptr == ctx)
            return nullptr;

        decoder = std::move(ctx);
    }
    else if (XPLAYER_DECODER_HARDWARE == type)
    {
        auto ctx = std::make_unique<CXPlayerDecoderHardware>();
        if (nullptr == ctx)
            return nullptr;

        decoder = std::move(ctx);
    }
    else
        return nullptr;

    if (!decoder->create(codec_par, specs))
    {
        decoder.reset();
        return nullptr;
    }

    return decoder;
}
