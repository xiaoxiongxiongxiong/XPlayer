#ifndef __XPLAYER_STREAM_H__
#define __XPLAYER_STREAM_H__

#include <cstdbool>
#include <string>
#include <atomic>
#include <memory>
#include <thread>
#include <mutex>
#include <condition_variable>

extern "C" {
#include "libavcodec/packet.h"
}
#include "xplayer_queue.h"
#include "xplayer_definitions.h"

struct ID3D11Device;
typedef struct AVCodecParameters AVCodecParameters;
class ICXPlayerDecoder;
class CXPlayerFilterBsf;
class CXPlayerVideoRescaler;
class CXPlayerAudioResampler;
class CXPlayerAudioSpeex;

class CXPlayerStream
{
public:
    CXPlayerStream(int index);
    ~CXPlayerStream();

    // 创建
    bool init(const AVCodecParameters * codec_par, const AVRational & timebase, const AVRational & fps);
    // 销毁
    void uninit();

    // 准备
    bool prepare(const xplayer_specs_t & specs, const std::vector<AVPixelFormat> & formats);

    // 设置倍速
    void setSpeed(double speed);

    // 发包
    bool send(AVPacket & pkt, int64_t ver, const bool & over = false);
    // 收帧
    bool recv(std::shared_ptr<AVFrame> & frm, bool & got, bool & over);

    // 清空缓冲区和解码器内部缓冲
    void clear();
    // 缓冲区是否已满
    bool isFull();

    // 更新版本
    void updateVersion(int64_t ver);

    // 时间戳
    int64_t timestamp(int64_t timecode);

    // 单帧时长
    int64_t frameDuration();

    // 获取旋转角度
    double getRotation();

    //
    ID3D11Device * getDevice();

private:
    // 创建过滤器
    bool createFilter();
    // 销毁过滤器
    void destroyFilter();

    // 创建解码器
    bool createDecoder();
    // 销毁解码器
    void destroyDecoder();

    // 初始化画幅转换器
    bool initRescaler(int format, int width, int height);
    // 销毁画幅转换器
    void uninitRescaler();

    // 初始化重采样器
    bool initResampler(const AVChannelLayout & layout, int format, int sample_rate);
    // 销毁重采样器
    void uninitResampler();

    // 初始化音频倍速过滤器
    bool initAudioSpeex(int channels, int sample_rate, int frame_size);
    // 销毁音频倍速过滤器
    void uninitAudioSpeex();

    // 解码线程
    void decodeThr();

    // 处理视频帧
    bool processVideoFrame(const std::shared_ptr<AVFrame> & src);

    // 处理音频帧
    bool processAudioFrame(const std::shared_ptr<AVFrame> & src);

    // 构造音频帧
    std::shared_ptr<AVFrame> makeAudioFrame(const std::shared_ptr<AVFrame> & src, const uint8_t * data, int len);

    // 重置
    void reset();

private:
    // 索引
    int _index = -1;

    // flush
    std::atomic_bool _flushed = { false };
    // 是否已结束
    std::atomic_bool _demux_over = { false };
    // 是否解码结束
    std::atomic_bool _decode_over = { false };
    // 最新版本号
    std::atomic_int64_t _ver = { 0 };

    // 编解码器参数
    AVCodecParameters * _codecpar = nullptr;
    // 时间基
    AVRational _timebase = { 0,1 };

    // 支持的像素格式集合
    std::vector<AVPixelFormat> _formats;
    // 特有参数
    xplayer_specs_t _specs{};

    // 解码器
    std::unique_ptr<ICXPlayerDecoder> _decoder = nullptr;
    std::unique_ptr<CXPlayerFilterBsf> _bsf = nullptr;

    // 画幅转换器
    std::unique_ptr<CXPlayerVideoRescaler> _rescaler = nullptr;
    // 重采样器
    std::unique_ptr<CXPlayerAudioResampler> _resampler = nullptr;

    // 音频倍速过滤器
    std::unique_ptr<CXPlayerAudioSpeex> _speex = nullptr;
    // 当前倍速
    std::atomic<double> _speed = { 1.0 };
    // 缓冲
    std::vector<uint8_t> _cache;

    // 是否需要重置
    std::atomic_bool _need_reset = { false };
    // 重置锁
    std::mutex _reset_mtx;
    // 重置信号量
    std::condition_variable _reset_cond;

    // 队列长度上限
    int _max_pkts = 0;
    // 最后一包时码
    int64_t _pkt_dts = 0;
    // 数据包队列
    CXPlayerQueue<std::pair<int64_t, AVPacket>> _pkts;

    // 缓冲帧个数
    int _max_frms = 5;
    // 解码后数据
    CXPlayerQueue<std::shared_ptr<AVFrame>> _frms;
    // 锁
    std::mutex _frms_mtx;
    //
    std::condition_variable _frms_cond;

    // 运行标记
    std::atomic_bool _running = { false };
    // 解码线程
    std::thread _thr;
    // 锁
    std::mutex _mtx;
    //
    std::condition_variable _cond;
};

#endif
