#include "xplayer_filter_base.h"

extern "C" {
#include "libavutil/frame.h"
#include "libavfilter/avfilter.h"
#include "libavfilter/buffersrc.h"
#include "libavfilter/buffersink.h"
}

#include "xplayer_log.h"
#include "xplayer_utils.h"
#include "xplayer_filter_audio.h"
#include "xplayer_filter_video.h"

bool ICXPlayerFilter::send(AVFrame * frm)
{
    if (nullptr == _ctx)
    {
        xplayer_log_warn("Not init yet");
        return false;
    }

    int ret = av_buffersrc_add_frame_flags(_ctx, frm, AV_BUFFERSRC_FLAG_KEEP_REF);
    if (ret < 0)
    {
        xplayer_log_error("%s", xpu_ffmpeg_error(ret).c_str());
        return false;
    }

    return true;
}

bool ICXPlayerFilter::recv(AVFrame * frm, bool & got, bool & over)
{
    if (nullptr == _sink_ctx)
    {
        xplayer_log_warn("Not init yet");
        return false;
    }

    int ret = av_buffersink_get_frame(_sink_ctx, frm);
    if (ret < 0)
    {
        if (AVERROR(EAGAIN) == ret)
        {
            got = false;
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

bool ICXPlayerFilter::create(const std::string & args, const std::string & desc)
{
    _graph = avfilter_graph_alloc();
    if (nullptr == _graph)
    {
        xplayer_log_error("avfilter_graph_alloc failed");
        return false;
    }

    const auto * abuffer = avfilter_get_by_name(_name.c_str());
    if (nullptr == abuffer)
    {
        xplayer_log_error("avfilter_get_by_name 'abuffer' failed");
        return false;
    }

    int ret = avfilter_graph_create_filter(&_ctx, abuffer, "in", args.c_str(), nullptr, _graph);
    if (ret < 0)
    {
        xplayer_log_error("%s", xpu_ffmpeg_error(ret).c_str());
        avfilter_graph_free(&_graph);
        return false;
    }

    const auto * abuffer_sink = avfilter_get_by_name(_sink_name.c_str());
    ret = avfilter_graph_create_filter(&_sink_ctx, abuffer_sink, "out", nullptr, nullptr, _graph);
    if (ret < 0)
    {
        xplayer_log_error("%s", xpu_ffmpeg_error(ret).c_str());
        avfilter_graph_free(&_graph);
        return false;
    }

    // 配置输入输出引脚
    AVFilterInOut * outputs = avfilter_inout_alloc();
    AVFilterInOut * inputs = avfilter_inout_alloc();
    outputs->name = av_strdup("in");
    outputs->filter_ctx = _ctx;
    outputs->pad_idx = 0;
    outputs->next = nullptr;

    inputs->name = av_strdup("out");
    inputs->filter_ctx = _sink_ctx;
    inputs->pad_idx = 0;
    inputs->next = nullptr;

    // 解析外部传入的命令字符串
    ret = avfilter_graph_parse_ptr(_graph, desc.c_str(), &inputs, &outputs, nullptr);
    avfilter_inout_free(&inputs);
    avfilter_inout_free(&outputs);
    if (ret < 0)
    {
        xplayer_log_error("%s", xpu_ffmpeg_error(ret).c_str());
        avfilter_graph_free(&_graph);
        return false;
    }

    // 配置图
    ret = avfilter_graph_config(_graph, nullptr);
    if (ret < 0)
    {
        xplayer_log_error("%s", xpu_ffmpeg_error(ret).c_str());
        avfilter_graph_free(&_graph);
        return false;
    }

    return true;
}

void ICXPlayerFilter::destroy()
{
    if (nullptr != _graph)
    {
        avfilter_graph_free(&_graph);
    }
}

std::unique_ptr<ICXPlayerFilter> CXPlayerFilterFactory::create(
    XPLAYER_FILTER_TYPE type, const AVCodecContext * ctx, const std::string & desc
)
{
    std::unique_ptr<ICXPlayerFilter> filter;

    if (type == XPLAYER_FILTER_VIDEO)
    {
        filter = std::make_unique<CXPlayerFilterVideo>();
    }
    else if (type == XPLAYER_FILTER_AUDIO)
    {
        filter = std::make_unique<CXPlayerFilterAudio>();
    }
    else
    {
        xplayer_log_warn("Unsupported filter type: %d", type);
        return nullptr;
    }

    if (!filter->init(ctx, desc))
    {
        xplayer_log_warn("Failed init filter graph: %s", desc.c_str());
        return nullptr;
    }

    return filter;
}
