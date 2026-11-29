#ifndef __XPLAYER_FILTER_VIDEO_H__
#define __XPLAYER_FILTER_VIDEO_H__

#include "xplayer_filter_base.h"

class CXPlayerFilterVideo : public ICXPlayerFilter
{
public:
	CXPlayerFilterVideo() = default;
	~CXPlayerFilterVideo() = default;

    bool init(const AVCodecContext * ctx, const std::string & desc) override;
    void uninit() override;
};

#endif
