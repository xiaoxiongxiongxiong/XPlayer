#ifndef __XPLAYER_FILTER_BASE_H__
#define __XPLAYER_FILTER_BASE_H__

#include <string>
#include <memory>

typedef struct AVFrame AVFrame;
typedef struct AVCodecContext AVCodecContext;
typedef struct AVFilterGraph AVFilterGraph;
typedef struct AVFilterContext AVFilterContext;

typedef enum _XPLAYER_FILTER_TYPE
{
	XPLAYER_FILTER_NONE,
	XPLAYER_FILTER_VIDEO,
	XPLAYER_FILTER_AUDIO,
	XPLAYER_FILTER_MAX
} XPLAYER_FILTER_TYPE;

class ICXPlayerFilter
{
public:
	ICXPlayerFilter() = default;
	virtual ~ICXPlayerFilter() = default;

	virtual bool init(const AVCodecContext * ctx, const std::string & desc) = 0;
	virtual void uninit() = 0;

	bool send(AVFrame * frm);
	bool recv(AVFrame * frm, bool & got, bool & over);

protected:
	// 创建
	bool create(const std::string & args, const std::string & desc);

	// 销毁
	void destroy();

protected:
    // 过滤器图
    AVFilterGraph * _graph = nullptr;

	// 过滤器名称
	std::string _name;
    // 过滤器上下文
    AVFilterContext * _ctx = nullptr;

	// 过滤器输出名称
	std::string _sink_name;
    // 过滤器输出上下文
    AVFilterContext * _sink_ctx = nullptr;
};

class CXPlayerFilterFactory
{
public:
	static std::unique_ptr<ICXPlayerFilter> create(
		XPLAYER_FILTER_TYPE type, const AVCodecContext * ctx, const std::string & desc
	);
};

#endif // !__XPLAYER_FILTER_BASE_H__
