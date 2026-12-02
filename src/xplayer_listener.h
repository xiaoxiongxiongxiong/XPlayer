#ifndef __XPLAYER_LISTENER_H__
#define __XPLAYER_LISTENER_H__

#include <string>

typedef struct AVFrame AVFrame;

class ICXPlayerListener
{
public:
	virtual ~ICXPlayerListener() = default;

	virtual void onFrameReady(const std::shared_ptr<AVFrame> & frm, const std::string & str) = 0;

	virtual void onFrameDrop() = 0;
};

#endif
