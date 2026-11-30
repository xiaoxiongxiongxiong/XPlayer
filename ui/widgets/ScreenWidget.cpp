#include "ScreenWidget.h"

#include "xplayer_utils.h"
#include "xplayer_log.h"
#include "xplayer_renderer_video.h"

CScreenWidget::CScreenWidget(QWidget * parent)
    : QOpenGLWidget(parent)
{
    _format.store(XPLAYER_PIXEL_FORMAT_P010);
}

CScreenWidget::~CScreenWidget()
{
    makeCurrent();

    _renderer->deinit();

    doneCurrent();
}

bool CScreenWidget::supportedPixelFormat(std::vector<XPLAYER_PIXEL_FORMAT_TYPE> & formats)
{
    formats.clear();

    formats.push_back(XPLAYER_PIXEL_FORMAT_YUV420P);
    formats.push_back(XPLAYER_PIXEL_FORMAT_YUY2);
    formats.push_back(XPLAYER_PIXEL_FORMAT_UYVY);
    formats.push_back(XPLAYER_PIXEL_FORMAT_YVYU);
    formats.push_back(XPLAYER_PIXEL_FORMAT_YUV420P10);
    formats.push_back(XPLAYER_PIXEL_FORMAT_NV12);
    formats.push_back(XPLAYER_PIXEL_FORMAT_NV21);
    formats.push_back(XPLAYER_PIXEL_FORMAT_P010);

    return true;
}

void CScreenWidget::setFontPath(const std::string & path)
{
    _font_path = path;
}

void CScreenWidget::setFontSize(int size)
{
    _font_size = size;
}

void CScreenWidget::setFontColor(const xplayer_color_t & color)
{
    _font_color = color;

    _color.setX(static_cast<float>(color.red) / 255.f);
    _color.setY(static_cast<float>(color.green) / 255.f);
    _color.setZ(static_cast<float>(color.blue) / 255.f);
    _color.setW(static_cast<float>(color.alpha) / 255.f);
}

bool CScreenWidget::renderer(int width, int height, XPLAYER_PIXEL_FORMAT_TYPE format,
                             uint8_t * data[8], int linesize[8], const std::string & str)
{
    //auto found = _opts.find(format);
    //if (_opts.end() == found)
    //{
    //    _err = xpu_format_string("Unsupported format %d", format);
    //    return false;
    //}

    //const auto index = _write_index.load();
    //_cache[index]._width = width;
    //_cache[index]._height = height;
    //_cache[index]._format = format;
    //if (!(*found).second.cache(index, data, linesize))
    //    return false;
    //_cache[index]._data[3] = QByteArray(str.c_str(), str.size());

    //_write_index.store((index + 1) % XPLAYER_OPENGL_FRAME_CACHE);

    //_write_times++;

    //update();

    return true;
}

void CScreenWidget::clear()
{
    _write_index.store(0);
    _read_index.store(0);
    _write_times.store(0);
    _read_times.store(0);
    update();
}

void CScreenWidget::initializeGL()
{
    // 【重要】初始化 OpenGL 函数解析器
    initializeOpenGLFunctions();

    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);

    _renderer->init(_format.load());
}

void CScreenWidget::paintGL()
{
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void CScreenWidget::resizeGL(int w, int h)
{
    glViewport(0, 0, w, h);
}
