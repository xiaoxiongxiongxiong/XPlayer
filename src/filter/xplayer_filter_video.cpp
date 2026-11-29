#include "xplayer_filter_video.h"

extern "C" {
#include "libavcodec/avcodec.h"
}

#include "xplayer_utils.h"
#include "xplayer_log.h"

bool CXPlayerFilterVideo::init(const AVCodecContext * ctx, const std::string & desc)
{
	if (nullptr == ctx || desc.empty())
	{
		xplayer_log_warn("Invalid params");
		return false;
	}

	_name = "buffer";
	_sink_name = "buffersink";

	auto args = xpu_format_string(
		"video_size=%dx%d:pix_fmt=%d:time_base=%d/%d:pixel_aspect=%d/%d",
		ctx->width, ctx->height, ctx->pix_fmt,
		ctx->time_base.num, ctx->time_base.den,
		ctx->sample_aspect_ratio.num, ctx->sample_aspect_ratio.den
	);
	return ICXPlayerFilter::create(args, desc);
}

void CXPlayerFilterVideo::uninit()
{
	ICXPlayerFilter::destroy();
}
