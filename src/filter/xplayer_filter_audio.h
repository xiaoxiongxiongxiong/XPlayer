#ifndef __XPLAYER_FILTER_AUDIO_H__
#define __XPLAYER_FILTER_AUDIO_H__

#include "xplayer_filter_base.h"

class CXPlayerFilterAudio : public ICXPlayerFilter
{
public:
    CXPlayerFilterAudio() = default;
	~CXPlayerFilterAudio() = default;

    bool init(const AVCodecContext * ctx, const std::string & desc) override;
    void uninit() override;
};

#endif
