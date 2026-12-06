#pragma once

#include <QOpenGLWidget>
#include <QOpenGLFunctions_3_0>

#include "xplayer_definitions.h"
#include "xplayer_queue.h"
#include "xplayer_listener.h"

#define XPLAYER_OPENGL_FRAME_CACHE 3

class CXPlayerRendererVideo;
class CXPlayerRendererText;

typedef struct _xplayer_frame_t
{
    std::string str;
    std::shared_ptr<AVFrame> frm;
} xplayer_frame_t;

class CScreenWidget : public QOpenGLWidget, protected QOpenGLFunctions_3_0, public ICXPlayerListener
{
	Q_OBJECT
public:
    explicit CScreenWidget(QWidget * parent = nullptr);
	~CScreenWidget();

    // 设置字体路径
    void setFontPath(const std::string & path);
    // 设置字体大小
    void setFontSize(int size);
    // 设置字体颜色
    void setFontColor(const xplayer_color_t & color);

    // 清空画面
    void clear();

    void onDeviceReady(ID3D11Device * device) override;

    void onFrameReady(const std::shared_ptr<AVFrame> & frm, const std::string & str) override;

    void onFrameDrop() override;

protected:
    // 1. 初始化 OpenGL 资源和状态（只调用一次）
    void initializeGL() override;

    // 2. 渲染 OpenGL 场景（循环调用）
    void paintGL() override;

    // 3. 处理窗口大小改变（调整视口等）
    void resizeGL(int w, int h) override;

private:
    // 字体路径
    std::string _font_path;
    // 字体大小
    int _font_size = 24;
    // 字体颜色
    xplayer_color_t _font_color{};

    // 像素格式
    std::atomic<AVPixelFormat> _format = {};

    ID3D11Device * _device = nullptr;

    // 视频渲染器
    std::unique_ptr<CXPlayerRendererVideo> _video_renderer;
    // 字体渲染器
    std::unique_ptr<CXPlayerRendererText> _text_renderer;
    // 待渲染数据队列
    CXPlayerQueue<xplayer_frame_t> _frms;
};
