#include "xplayer_decoder_hardware.h"

#include <d3d11.h>
extern "C" {
#include "libavcodec/avcodec.h"
#include "libavutil/pixdesc.h"
#include "libavutil/hwcontext.h"
#include "libavutil/hwcontext_d3d11va.h"
}

#include "xplayer_utils.h"
#include "xplayer_log.h"

bool CXPlayerDecoderHardware::create(const AVCodecParameters * codec_par)
{
    enum AVHWDeviceType type = AVHWDeviceType::AV_HWDEVICE_TYPE_NONE;
    auto * codec = avcodec_find_decoder(codec_par->codec_id);
    if (!probeDevice(codec, type))
    {
        xplayer_log_warn("Find best pixel format failed");
        return false;
    }

    _ctx = avcodec_alloc_context3(codec);
    if (nullptr == _ctx)
    {
        xplayer_log_error("avcodec_alloc_context3 failed");
        return false;
    }

    int ret = avcodec_parameters_to_context(_ctx, codec_par);
    if (ret < 0)
    {
        xplayer_log_error("%s", xpu_ffmpeg_error(ret).c_str());
        avcodec_free_context(&_ctx);
        return false;
    }

    _ctx->opaque = this;
    _ctx->get_format = [](struct AVCodecContext * s, const enum AVPixelFormat * fmt)->enum AVPixelFormat
    {
        auto * ctx = static_cast<CXPlayerDecoderHardware *>(s->opaque);
        const enum AVPixelFormat * p;

        for (p = fmt; *p != -1; p++) {
            if (*p == ctx->_pix_fmt)
                return *p;
        }

        return AVPixelFormat::AV_PIX_FMT_NONE;
    };

    ret = av_hwdevice_ctx_create(&_hw_ctx, type, nullptr, nullptr, 0);
    if (0 != ret)
    {
        xplayer_log_error("%s", xpu_ffmpeg_error(ret).c_str());
        avcodec_free_context(&_ctx);
        return false;
    }
    _ctx->hw_device_ctx = av_buffer_ref(_hw_ctx);

    ret = avcodec_open2(_ctx, codec, nullptr);
    if (0 != ret)
    {
        xplayer_log_error("%s", xpu_ffmpeg_error(ret).c_str());
        avcodec_free_context(&_ctx);
        return false;
    }

    return true;
}

void CXPlayerDecoderHardware::destroy()
{
    ICXPlayerDecoder::destroy();
    av_buffer_unref(&_hw_ctx);
}

ID3D11Device * CXPlayerDecoderHardware::getID3D11Device()
{
    if (nullptr == _hw_ctx)
    {
        xplayer_log_warn("Not open yet");
        return nullptr;
    }

    AVHWDeviceContext * hw_device_context = reinterpret_cast<AVHWDeviceContext *>(_hw_ctx->data);
    if (nullptr == hw_device_context || AV_HWDEVICE_TYPE_D3D11VA != hw_device_context->type)
    {
        xplayer_log_warn("Invalid device type");
        return nullptr;
    }

    // 强转为 D3D11VA 专属上下文
    AVD3D11VADeviceContext * d3d11va_ctx = reinterpret_cast<AVD3D11VADeviceContext *>(hw_device_context->hwctx);

    return d3d11va_ctx->device;
}

bool CXPlayerDecoderHardware::clear()
{
    return ICXPlayerDecoder::clear();
}

bool CXPlayerDecoderHardware::send(const AVPacket * pkt)
{
    return ICXPlayerDecoder::send(pkt);
}

bool CXPlayerDecoderHardware::recv(AVFrame * frm, bool & got, bool & over)
{
    AVFrame tmp = {};
    bool succ = ICXPlayerDecoder::recv(tmp, got, over);
    if (!got)
        return succ;

    if (_pix_fmt == tmp.format)
    {
        auto * ctx = reinterpret_cast<AVHWFramesContext *>(tmp.hw_frames_ctx->data);

        frm->width = tmp.width;
        frm->height = tmp.height;
        frm->format = ctx->sw_format;
        auto ret = av_hwframe_transfer_data(frm, &tmp, 0);
        if (0 != ret)
        {
            xplayer_log_error("%s", xpu_ffmpeg_error(ret).c_str());
            got = false;
            av_frame_unref(&tmp);
            return false;
        }

        ret = av_frame_copy_props(frm, &tmp);
        av_frame_unref(&tmp);
        if (0 != ret)
        {
            xplayer_log_error("%s", xpu_ffmpeg_error(ret).c_str());
            got = false;
            return false;
        }
    }

    return true;
}

XPLAYER_DECODER_TYPE CXPlayerDecoderHardware::getType() const
{
    return XPLAYER_DECODER_HARDWARE;
}

bool CXPlayerDecoderHardware::probeDevice(const AVCodec * codec, enum AVHWDeviceType & type)
{
    if (nullptr == codec)
    {
        xplayer_log_warn("Invalid param");
        return false;
    }

    std::vector<enum AVHWDeviceType> types = {
        AV_HWDEVICE_TYPE_QSV,
        AV_HWDEVICE_TYPE_D3D11VA,
        AV_HWDEVICE_TYPE_DXVA2
    };

    _pix_fmt = AVPixelFormat::AV_PIX_FMT_NONE;

    for (const auto & ht : types)
    {
        for (int i = 0; ; i++)
        {
            const AVCodecHWConfig * config = avcodec_get_hw_config(codec, i);
            if (nullptr == config)
                break;

            if ((config->methods & AV_CODEC_HW_CONFIG_METHOD_HW_DEVICE_CTX) && config->device_type == ht)
            {
                _pix_fmt = config->pix_fmt;
                type = ht;
                return true;
            }
        }
    }

    return false;
}
