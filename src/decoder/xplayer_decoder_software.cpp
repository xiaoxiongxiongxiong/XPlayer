#include "xplayer_decoder_software.h"

extern "C" {
#include "libavutil/frame.h"
#include "libavcodec/avcodec.h"
}

#include "utils/xplayer_utils.h"
#include "utils/xplayer_log.h"

bool CXPlayerDecoderSoftware::create(const AVCodecParameters * codec_par, const std::string & specs)
{
    const AVCodec * codec = nullptr;
    if (!initCodecContext(codec_par, codec, specs))
    {
        xplayer_log_warn("initCodecContext failed");
        return false;
    }

    int ret = avcodec_open2(_ctx, codec, nullptr);
    if (0 != ret)
    {
        xplayer_log_error("Open decoder '%d' failed, err: %s", codec_par->codec_id, xpu_ffmpeg_error(ret).c_str());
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
