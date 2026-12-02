#include "ScreenWidget.h"

#include <QOpenGLVersionFunctionsFactory>

#include "xplayer_utils.h"
#include "xplayer_log.h"
#include "xplayer_renderer_video.h"
#include "xplayer_renderer_text.h"
#include "xplayer_source.h"

CScreenWidget::CScreenWidget(QWidget * parent)
    : QOpenGLWidget(parent)
{
    _format.store(XPLAYER_PIXEL_FORMAT_YUV420P);
}

CScreenWidget::~CScreenWidget()
{
    makeCurrent();

    _video_renderer->deinit();

    doneCurrent();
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
    update();
}

void CScreenWidget::onFrameReady(const std::shared_ptr<AVFrame> & frm, const std::string & str)
{
    _frms.push(xplayer_frame_t{ str, frm });
    QMetaObject::invokeMethod(this, [this]() { this->update(); }, Qt::QueuedConnection);
}

void CScreenWidget::onFrameDrop()
{
    _frms.clear();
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

    if (_frms.empty())
        return;

    xplayer_frame_t frm{};
    if (_frms.pop(frm))
    {
        _video_renderer->render(frm.frm->width, frm.frm->height, _format.load(), frm.frm->data, frm.frm->linesize);
        frm.frm.reset();
    }
}

void CScreenWidget::resizeGL(int w, int h)
{
    glViewport(0, 0, w, h);
}
