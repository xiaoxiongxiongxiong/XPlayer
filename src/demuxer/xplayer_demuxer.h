#ifndef __XPLAYER_DEMUXER_H__
#define __XPLAYER_DEMUXER_H__

#include <cstdint>
#include <string>
#include <map>
#include <memory>

typedef struct AVDictionary AVDictionary;
typedef struct AVStream AVStream;
typedef struct AVPacket AVPacket;

class CXPlayerDemuxImpl
{
public:
    CXPlayerDemuxImpl();
    ~CXPlayerDemuxImpl();

    CXPlayerDemuxImpl(const CXPlayerDemuxImpl &) = delete;
    CXPlayerDemuxImpl & operator=(const CXPlayerDemuxImpl &) = delete;

    // 打开
    bool open(const std::string & url, const std::string & specs, int timeout = 10000);
    // 关闭
    void close();

    // 时长
    int64_t duration() const;

    // 获取流个数
    int getStreamsCount() const;

    // 获取流信息
    AVStream * getStream(int index) const;

    // 定位
    bool seek(int stream_index, int64_t timestamp);

    // 读包
    bool readPacket(AVPacket & pkt, bool & over);

private:
    static int interruptCallback(void * opaque);

    // 更新状态
    void update(int state = -1);

    // 构造AVDictionary
    AVDictionary * setupOpt(const std::map<std::string, std::string> & kvs);

    // 过滤选项
    bool filterCodecOpts(const AVDictionary * dict, int stream_index, AVDictionary *& opt);

    // 处理字典
    bool setupOpts(const std::map<std::string, std::string> & kvs, AVDictionary **& opts);

private:
    // 源时长
    int64_t _duration_ms = -1;

    struct xplayer_format_context_t;
    std::unique_ptr<xplayer_format_context_t> _ctx;

    // 超时
    int64_t _timeout_ms = 10000;

    // 源流地址
    std::string _url;
};

#endif
