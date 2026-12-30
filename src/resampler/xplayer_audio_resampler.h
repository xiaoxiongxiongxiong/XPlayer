#ifndef __XPLAYER_AUDIO_RESCALER_H__
#define __XPLAYER_AUDIO_RESCALER_H__

#include <cstdio>
#include <cstdint>
#include <cstdbool>
#include <string>

extern "C" {
#include "libswresample/swresample.h"
}

// 音频信息
class CXPlayerAudioInfo
{
public:
    CXPlayerAudioInfo() = default;

    CXPlayerAudioInfo(AVChannelLayout layout, enum AVSampleFormat fmt, int sample_rate);

    bool operator==(const CXPlayerAudioInfo & other) const;

    bool equal(AVChannelLayout layout, enum AVSampleFormat fmt, int sample_rate);

public:
    // 声道排列
    AVChannelLayout _layout{};

    // 采样格式
    enum AVSampleFormat _fmt = AVSampleFormat::AV_SAMPLE_FMT_NONE;

    // 采样率
    int _sample_rate = 0;
};

class CXPlayerAudioResampler
{
public:
    CXPlayerAudioResampler() = default;
    ~CXPlayerAudioResampler() = default;

    // 创建转换器
    bool create(const CXPlayerAudioInfo & src, const CXPlayerAudioInfo & dst);

    // 销毁
    void destroy();

    // 转换
    bool resample(const AVFrame * src, AVFrame * dst);

private:
    // 是否需要转换
    bool _need_rescale = true;

    // 输入音频信息
    CXPlayerAudioInfo _in;

    // 输出音频信息
    CXPlayerAudioInfo _out;

    // 转换器
    SwrContext * _swr_ctx = nullptr;
};

#endif
