#include "xplayer_filter_audio.h"

extern "C" {
#include "libavcodec/avcodec.h"
}

#include "xplayer_utils.h"
#include "xplayer_log.h"

bool CXPlayerFilterAudio::init(const AVCodecContext * ctx, const std::string & desc)
{
    if (nullptr == ctx || desc.empty())
    {
        xplayer_log_warn("Invalid params");
        return false;
    }

    _name = "abuffer";
    _sink_name = "abuffersink";

    auto args = xpu_format_string(
        "time_base=%d/%d:sample_rate=%d:sample_fmt=%s:channel_layout=0x%" PRIx64,
        ctx->time_base.num, ctx->time_base.den,
        ctx->sample_rate, av_get_sample_fmt_name(ctx->sample_fmt),
        ctx->ch_layout.u.mask
    );
    return ICXPlayerFilter::create(args, desc);
}

void CXPlayerFilterAudio::uninit()
{
    ICXPlayerFilter::destroy();
}
