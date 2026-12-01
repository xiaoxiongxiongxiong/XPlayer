#include "ScreenWidget.h"

#include <QOpenGLVersionFunctionsFactory>

#include "xplayer_utils.h"
#include "xplayer_log.h"
#include "xplayer_renderer_video.h"
#include "xplayer_renderer_text.h"

CScreenWidget::CScreenWidget(QWidget * parent)
    : QOpenGLWidget(parent)
{
    _format.store(XPLAYER_PIXEL_FORMAT_P010);
}

CScreenWidget::~CScreenWidget()
{
    makeCurrent();

    _video_renderer->deinit();

    doneCurrent();
}

bool CScreenWidget::isFormatSupported(XPLAYER_PIXEL_FORMAT_TYPE formats) const
{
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

    auto * glf = QOpenGLVersionFunctionsFactory::get<QOpenGLFunctions_3_0>(context());
    if (glf)
    {
        _video_renderer = std::make_unique<CXPlayerRendererVideo>(glf);
        _text_renderer = std::make_unique<CXPlayerRendererText>(glf);
    }

    _video_renderer->init(_format.load());
    _text_renderer->open(_font_path, _font_size);
}

void CScreenWidget::paintGL()
{
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    update();
}

void CScreenWidget::resizeGL(int w, int h)
{
    glViewport(0, 0, w, h);
}
