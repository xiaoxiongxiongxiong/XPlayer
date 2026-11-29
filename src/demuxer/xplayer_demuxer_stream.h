#ifndef __XPLAYER_DEMUXER_STREAM_H__
#define __XPLAYER_DEMUXER_STREAM_H__

#include <cstdint>

extern "C" {
#include "libavutil/avutil.h"
#include "libavformat/avformat.h"
}

class CXPlayerDemuxerStream
{
public:
	explicit CXPlayerDemuxerStream(AVStream * s, int64_t timeout_ms);
	~CXPlayerDemuxerStream();

	// 处理时码
	bool processPacketTimecode(AVPacket & pkt);

	// 检测是否读包超时
	bool checkReadPacketTimeout();

	// 检查倍速是否正常
	int checkSpeed(const AVPacket & pkt);

	// 重置状态
	void reset();

private:
    // 预测下一包时码
    bool predictPacketTimecode(const AVPacket & pkt);

    // 校验时码是否正常
    bool validatePacketTimecode(const AVPacket & pkt);

    // 修正时码
    bool fixPacketTimecode(AVPacket & pkt);

private:
	// 源流信息
	AVStream * _s = nullptr;

	// 超时
	int64_t _timeout_ms = 10000;

	// 流索引
	int _stream_index = -1;

	// 翻转时间
	int64_t _wrap_ms = 0;
	// 翻转补偿值
	int64_t _wrap_offset = 0;

	// 跳变阈值
	int64_t _jump_threshold_ms = 200;
	// 翻转阈值
	int64_t _wrap_threshold_ms = 5000;
	// 根据阈值和时间基转换为时码
	int64_t _jump_threshold_tc = 0;
	// 翻转时码
	int64_t _wrap_threshold_tc = 0;

	// 下一个数据包dts
	int64_t _next_dts = AV_NOPTS_VALUE;
	// 下一个数据包pts
	int64_t _next_pts = AV_NOPTS_VALUE;
	// 时码补偿值
	int64_t _tc_offset = 0;

	// 首包时码
	int64_t _first_pkt_dts = AV_NOPTS_VALUE;
	// 首包时间
	int64_t _first_pkt_ms = 0;
	// 最后一次读包时间
	int64_t _last_pkt_ms = 0;
};

#endif
