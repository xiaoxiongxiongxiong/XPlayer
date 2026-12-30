#ifndef __XPLAYER_VIDEO_RENDERER_OPENGL_H__
#define __XPLAYER_VIDEO_RENDERER_OPENGL_H__

#include <windows.h>
#include <string>
#include <atomic>
#include <vector>

#include "xplayer_definitions.h"

class ICXPlayerRendererOsd;
struct ID3D11Device;
struct ID3D11DeviceContext;

typedef struct _xplayer_renderer_video_param_t
{
    double rotation;  // 旋转角度
    void * data;      // 自定义参数，d3d11目前为ID3D11Device
} xplayer_renderer_video_param_t;

class ICXPlayerRendererVideo
{
public:
    virtual ~ICXPlayerRendererVideo() = default;

    // 初始化
    virtual bool initialize(void * hwnd, int width, int height, const xplayer_renderer_video_param_t & rvp) = 0;

    // 释放资源
    virtual void shutdown() = 0;

    // 渲染
    virtual bool render(const std::shared_ptr<AVFrame> & frm, const std::string & str = "") = 0;

    // 改变窗口
    virtual void resize(int width, int height) = 0;

    // 清理
    virtual void clear() = 0;

    // 支持的像素格式
    virtual void supportPixelFormats(std::vector<AVPixelFormat> & formats) = 0;

    virtual XPLAYER_VIDEO_RENDERER_TYPE getType() const = 0;

protected:
    // 初始化OSD
    bool initOSD(ID3D11Device * device, ID3D11DeviceContext * ctx);
    // 销毁OSD
    void deinitOSD();

protected:
    // 渲染器类型
    XPLAYER_VIDEO_RENDERER_TYPE _type = XPLAYER_VIDEO_RENDERER_NONE;

    // 窗口句柄
    HWND _hwnd = nullptr;

    // 窗口宽度
    std::atomic_int _width = 0;
    // 窗口高度
    std::atomic_int _height = 0;
    // 窗口改变
    std::atomic_bool _wnd_changed = { false };

    // 旋转角度
    double _angle = 0.0;

    // osd渲染器
    std::unique_ptr<ICXPlayerRendererOsd> _osd;
};

class CXPlayerRendererVideoFactory
{
public:
    static std::unique_ptr<ICXPlayerRendererVideo> create(XPLAYER_VIDEO_RENDERER_TYPE type);

};

#endif
