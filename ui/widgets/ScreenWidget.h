#pragma once

#include <QOpenGLWidget>
#include <QOpenGLFunctions_3_0>
#include <QOpenGLShaderProgram>
#include <QOpenGLContext>
#include <QVector4D>

#include "xplayer_definitions.h"

#define XPLAYER_OPENGL_FRAME_CACHE 3

class CXPlayerOpenGLCache
{
public:
    int _width = 0;
    int _height = 0;
    XPLAYER_PIXEL_FORMAT_TYPE _format = XPLAYER_PIXEL_FORMAT_NONE;
    QByteArray _data[4];
};

class CScreenWidget : public QOpenGLWidget, protected QOpenGLFunctions_3_0
{
	Q_OBJECT
public:
    explicit CScreenWidget(QWidget * parent = nullptr);
	~CScreenWidget();

    // 是否支持对应像素格式
    bool supportedPixelFormat(std::vector<XPLAYER_PIXEL_FORMAT_TYPE> & formats);

    // 设置字体路径
    void setFontPath(const std::string & path);
    // 设置字体大小
    void setFontSize(int size);
    // 设置字体颜色
    void setFontColor(const xplayer_color_t & color);

    // 渲染
    bool renderer(int width, int height, XPLAYER_PIXEL_FORMAT_TYPE format, 
                  uint8_t * data[8], int linesize[8], const std::string & str = "");

    // 清空画面
    void clear();

protected:
    // 1. 初始化 OpenGL 资源和状态（只调用一次）
    void initializeGL() override;

    // 2. 渲染 OpenGL 场景（循环调用）
    void paintGL() override;

    // 3. 处理窗口大小改变（调整视口等）
    void resizeGL(int w, int h) override;

private:
    // 保存图像数据
    bool cacheYUV420P(const int & index, uint8_t * data[8], int linesize[8]);
    bool cacheYUY2(const int & index, uint8_t * data[8], int linesize[8]);
    bool cacheUYVY(const int & index, uint8_t * data[8], int linesize[8]);
    bool cacheYVYU(const int & index, uint8_t * data[8], int linesize[8]);
    bool cacheYUV420P10(const int & index, uint8_t * data[8], int linesize[8]);
    bool cacheNV12(const int & index, uint8_t * data[8], int linesize[8]);
    bool cacheNV21(const int & index, uint8_t * data[8], int linesize[8]);
    bool cacheP010(const int & index, uint8_t * data[8], int linesize[8]);

private:
    // 字体路径
    std::string _font_path;
    // 字体大小
    int _font_size = 24;
    // 字体颜色
    xplayer_color_t _font_color{};

    // 缓冲
    CXPlayerOpenGLCache _cache[XPLAYER_OPENGL_FRAME_CACHE];
    // 写索引
    std::atomic_int _write_index = { 0 };
    // 读索引
    std::atomic_int _read_index = { 0 };
    // 写次数
    std::atomic_int _write_times = { 0 };
    // 读次数
    std::atomic_int _read_times = { 0 };

    GLuint _vertex_loc = 0;
    GLuint _texture_loc = 1;

    QVector4D _color;

    // 错误信息
    std::string _err;

    // 像素格式
    std::atomic<XPLAYER_PIXEL_FORMAT_TYPE> _format = {};
};
