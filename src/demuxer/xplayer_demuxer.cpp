#include "xplayer_demuxer.h"

#include <atomic>

extern "C" {
#include "libavutil/opt.h"
#include "libavformat/avformat.h"
#include "libavcodec/avcodec.h"
}
#include "utils/xplayer_utils.h"
#include "utils/xplayer_log.h"
#include "xplayer_param_parser.h"

typedef enum XPLAYER_DEMUXER_STATE
{
    XPLAYER_DEMUXER_NONE = -1,
    XPLAYER_DEMUXER_OPEN,
    XPLAYER_DEMUXER_FIND,
    XPLAYER_DEMUXER_READ,
    XPLAYER_DEMUXER_MAX
} XPLAYER_DEMUXER_STATE;

namespace {
    struct AVFormatContextDeleter {
        void operator()(AVFormatContext * ctx) const {
            if (ctx) avformat_close_input(&ctx);
        }
    };
    using AVFormatContextPtr = std::unique_ptr<AVFormatContext, AVFormatContextDeleter>;
}

struct CXPlayerDemuxImpl::xplayer_format_context_t
{
    AVFormatContextPtr ctx;
    // 状态
    std::atomic<XPLAYER_DEMUXER_STATE> state = XPLAYER_DEMUXER_NONE;
    // 时间戳
    std::atomic_int64_t ts = { 0 };
};

static inline std::string xplayer_error(int code)
{
    char buff[AV_ERROR_MAX_STRING_SIZE] = { 0 };
    av_strerror(code, buff, AV_ERROR_MAX_STRING_SIZE);
    return std::string(buff);
}

CXPlayerDemuxImpl::CXPlayerDemuxImpl()
{
    _ctx = std::make_unique<xplayer_format_context_t>();
}

CXPlayerDemuxImpl::~CXPlayerDemuxImpl()
{
    close();
}

bool CXPlayerDemuxImpl::open(const std::string & url, const std::string & specs, int timeout)
{
    AVDictionary * dict = nullptr;

    if (nullptr != _ctx->ctx)
        close();

    CXPlayerParser pp;
    if (!pp.parse(specs, ':', '=', XPLAYER_PARSER_ALL))
    {
        xplayer_log_warn("Parse '%s' failed", specs.c_str());
        return false;
    }

    auto kvs = pp.get();
    dict = setupOpt(kvs);

    _url = url;
    _timeout_ms = timeout;

    auto * ctx = avformat_alloc_context();
    if (nullptr == ctx)
    {
        av_dict_free(&dict);
        xplayer_log_error("Open '%s' failed, err: avformat_alloc_context failed", url.c_str());
        return false;
    }

    ctx->interrupt_callback.opaque = this;
    ctx->interrupt_callback.callback = &CXPlayerDemuxImpl::interruptCallback;

    update(XPLAYER_DEMUXER_OPEN);

    int ret = avformat_open_input(&ctx, url.c_str(), nullptr, &dict);
    av_dict_free(&dict);
    if (0 != ret)
    {
        xplayer_log_error("Open '%s' failed, err: %s", url.c_str(), xplayer_error(ret).c_str());
        update();
        return false;
    }

    xplayer_log_info("Open '%s' successfully", url.c_str());

    AVFormatContextPtr ptr(ctx);
    _ctx->ctx = std::move(ptr);

    // 原始流个数
    int origin_streams = static_cast<int>(_ctx->ctx->nb_streams);
    AVDictionary ** opts = nullptr;

    if (!setupOpts(kvs, opts))
    {
        update();
        return false;
    }

    update(XPLAYER_DEMUXER_FIND);

    ret = avformat_find_stream_info(_ctx->ctx.get(), opts);
    if (opts)
    {
        for (int i = 0; i < origin_streams; i++)
            av_dict_free(&opts[i]);
        av_freep(&opts);
    }
    update();
    if (ret < 0)
    {
        xplayer_log_warn("Find '%s' stream info failed, err: %s", url.c_str(), xplayer_error(ret).c_str());
        return false;
    }

    xplayer_log_info("Get '%s' stream info successfully", url.c_str());

    av_dump_format(_ctx->ctx.get(), 0, _url.c_str(), 0);

    const auto timebase = av_make_q(1, AV_TIME_BASE);
    if (AV_NOPTS_VALUE != _ctx->ctx->duration)
        _duration_ms = av_rescale_q(_ctx->ctx->duration, timebase, { 1, 1000 });

    return true;
}

void CXPlayerDemuxImpl::close()
{
    if (nullptr == _ctx)
        return;

    std::string url = _url;
    update();
    if (nullptr != _ctx->ctx)
        _ctx->ctx.reset();
    _url.clear();
    _duration_ms = -1;
    xplayer_log_info("Close '%s' successfully", url.c_str());
}

int64_t CXPlayerDemuxImpl::duration() const
{
    return _duration_ms;
}

int CXPlayerDemuxImpl::getStreamsCount() const
{
    if (nullptr == _ctx || nullptr == _ctx->ctx)
        return 0;

    return static_cast<int>(_ctx->ctx->nb_streams);
}

// 获取流信息
AVStream * CXPlayerDemuxImpl::getStreamInfo(int index) const
{
    if (nullptr == _ctx || nullptr == _ctx->ctx)
    {
        xplayer_log_warn("Not open yet");
        return nullptr;
    }

    if (index < 0 || index >= static_cast<int>(_ctx->ctx->nb_streams))
    {
        xplayer_log_warn("Invalid stream index: %d for url %s", index, _url.c_str());
        return nullptr;
    }

    return _ctx->ctx->streams[index];
}

bool CXPlayerDemuxImpl::seek(int stream_index, int64_t timestamp)
{
    if (nullptr == _ctx || nullptr == _ctx->ctx)
    {
        xplayer_log_warn("Not open yet");
        return false;
    }

    if (stream_index < 0 || stream_index >= static_cast<int>(_ctx->ctx->nb_streams))
    {
        xplayer_log_warn("Invalid stream index: %d for url %s", stream_index, _url.c_str());
        return false;
    }

    const auto time_base = _ctx->ctx->streams[stream_index]->time_base;
    const auto ts = av_rescale_q(timestamp * AV_TIME_BASE / 1000, AV_TIME_BASE_Q, time_base);
    int ret = av_seek_frame(_ctx->ctx.get(), stream_index, ts, AVSEEK_FLAG_BACKWARD);
    if (ret < 0)
    {
        xplayer_log_error("Url '%s' seek to %" PRId64 " failed for %s", 
                          _url.c_str(), timestamp, xplayer_error(ret).c_str());
        return false;
    }

    return true;
}

bool CXPlayerDemuxImpl::readPacket(AVPacket & pkt, bool & over)
{
    over = false;

    if (nullptr == _ctx || nullptr == _ctx->ctx)
    {
        xplayer_log_warn("Not open yet");
        return false;
    }

    update(XPLAYER_DEMUXER_READ);

    int ret = av_read_frame(_ctx->ctx.get(), &pkt);
    if (0 != ret)
    {
        if (AVERROR_EOF == ret)
        {
            over = true;
            return true;
        }

        xplayer_log_error("Url '%s' read failed for %s", _url.c_str(), xplayer_error(ret).c_str());
        return false;
    }

    xplayer_log_debug("Read si: %d, flags: %d, dts: %" PRId64 ", pts: %" PRId64 ", duration: %" PRId64 ", bytes: %d in url %s",
                      pkt.stream_index, pkt.flags, pkt.dts, pkt.pts, pkt.duration, pkt.size, _url.c_str());

    return true;
}

int CXPlayerDemuxImpl::interruptCallback(void * opaque)
{
    auto * ctx = reinterpret_cast<CXPlayerDemuxImpl *>(opaque);
    const auto ts = xpu_time_ms();
    const auto state = ctx->_ctx->state.load();
    if (ctx->_timeout_ms < 1 || XPLAYER_DEMUXER_NONE == state ||
        (ctx->_timeout_ms > 0 && ts - ctx->_ctx->ts.load() < ctx->_timeout_ms))
        return 0;

    std::string label;
    switch (state)
    {
    case XPLAYER_DEMUXER_OPEN:
        label = "avformat_open_input";
        break;
    case XPLAYER_DEMUXER_FIND:
        label = "avformat_find_stream_info";
        break;
    case XPLAYER_DEMUXER_READ:
        label = "av_read_frame";
        break;
    default:
        break;
    }
    xplayer_log_error("Url '%s' %s timeout", ctx->_url.c_str(), label.c_str());

    return AVERROR_EXIT;
}

void CXPlayerDemuxImpl::update(int state)
{
    if (XPLAYER_DEMUXER_NONE == state)
    {
        _ctx->ts.store(0);
        _ctx->state.store(XPLAYER_DEMUXER_NONE);
    }
    else
    {
        _ctx->ts.store(xpu_time_ms());
        _ctx->state.store(static_cast<XPLAYER_DEMUXER_STATE>(state));
    }
}

AVDictionary * CXPlayerDemuxImpl::setupOpt(const std::map<std::string, std::string> & kvs)
{
    AVDictionary * dict = nullptr;

    if (kvs.empty())
        return dict;

    for (const auto & kv : kvs)
    {
        const auto & key = kv.first;
        const auto & val = kv.second;

        int ret = av_dict_set(&dict, key.c_str(), val.c_str(), 0);
        if (ret >= 0)
            continue;

        xplayer_log_warn("Set key: %s, val: %s failed, err: %s", key.c_str(), val.c_str(), xplayer_error(ret).c_str());
        if (nullptr != dict)
            av_dict_free(&dict);
        return nullptr;
    }

    return dict;
}

bool CXPlayerDemuxImpl::filterCodecOpts(const AVDictionary * dict, int stream_index, AVDictionary *& opt)
{
    int flags = AV_OPT_FLAG_DECODING_PARAM;
    char prefix = 0;
    const auto * codecpar = _ctx->ctx->streams[stream_index]->codecpar;
    const AVClass * cc = avcodec_get_class();

    switch (codecpar->codec_type)
    {
    case AVMEDIA_TYPE_VIDEO:
        prefix = 'v';
        flags |= AV_OPT_FLAG_VIDEO_PARAM;
        break;
    case AVMEDIA_TYPE_AUDIO:
        prefix = 'a';
        flags |= AV_OPT_FLAG_AUDIO_PARAM;
        break;
    case AVMEDIA_TYPE_SUBTITLE:
        prefix = 's';
        flags |= AV_OPT_FLAG_SUBTITLE_PARAM;
        break;
    default:
        break;
    }

    auto * codec = avcodec_find_decoder(codecpar->codec_id);
    const AVDictionaryEntry * t = nullptr;

    while (nullptr != (t = av_dict_iterate(dict, t)))
    {
        const AVClass * priv_class = nullptr;
        if (nullptr != codec)
            priv_class = codec->priv_class;
        char * key = t->key;
        if (t->key[0] == prefix)
            key++;
        if (nullptr == av_opt_find(&cc, key, nullptr, flags, AV_OPT_SEARCH_FAKE_OBJ))
            continue;

        int ret = 0;
        if (!codec || (priv_class && av_opt_find(&priv_class, t->key, nullptr, flags, AV_OPT_SEARCH_FAKE_OBJ)))
            ret = av_dict_set(&opt, t->key, t->value, 0);
        else if (t->key[0] == prefix)
            ret = av_dict_set(&opt, t->key + 1, t->value, 0);
        if (ret < 0)
        {
            xplayer_log_warn("Set key: %s, val: %s failed, err: %s", key, t->value, xplayer_error(ret).c_str());
            av_dict_free(&opt);
            return false;
        }
    }

    return true;
}

bool CXPlayerDemuxImpl::setupOpts(const std::map<std::string, std::string> & kvs, AVDictionary **& opts)
{
    if (kvs.empty() || nullptr == _ctx || _ctx->ctx->nb_streams < 1)
        return true;

    auto * dict = setupOpt(kvs);
    if (nullptr == dict)
        return false;

    const auto cnt = static_cast<int>(_ctx->ctx->nb_streams);
    opts = static_cast<AVDictionary **>(av_calloc(cnt, sizeof(AVDictionary *)));
    if (!opts)
    {
        xplayer_log_error("No enough memory");
        av_dict_free(&dict);
        return false;
    }

    bool succ = true;
    for (int i = 0; i < cnt; i++)
    {
        if (filterCodecOpts(dict, i, opts[i]))
            continue;

        succ = false;
        for (int j = 0; j <= i; j++)
            av_dict_free(&opts[j]);
        av_freep(&opts);
        break;
    }

    av_dict_free(&dict);

    return succ;
}
