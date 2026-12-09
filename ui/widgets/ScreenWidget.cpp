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
    _format.store(AV_PIX_FMT_D3D11);
}

CScreenWidget::~CScreenWidget()
{
    makeCurrent();

    if (_video_renderer)
    {
        _video_renderer->deinit();
        _video_renderer.reset();
        _video_renderer = nullptr;
    }

    if (_text_renderer)
    {
        _text_renderer->close();
        _text_renderer.reset();
        _text_renderer = nullptr;
    }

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

void CScreenWidget::onDeviceChanged(ID3D11Device * device)
{
    _device = device;
    QMetaObject::invokeMethod(this, [this]() { this->update(); }, Qt::QueuedConnection);
}

void CScreenWidget::onFrameReady(const std::shared_ptr<AVFrame> & frm, const std::string & str)
{
    _frms.push(xplayer_frame_t{ str, frm });
    while (_frms.size() > 3)
    {
        xplayer_frame_t tmp{};
        _frms.pop(tmp);
        tmp.frm.reset();
    }
    QMetaObject::invokeMethod(this, [this]() { this->update(); }, Qt::QueuedConnection);
}

void CScreenWidget::clear()
{
    _frms.clear();
    QMetaObject::invokeMethod(this, [this]() { this->update(); }, Qt::QueuedConnection);
}

void CScreenWidget::initializeGL()
{
    // 【重要】初始化 OpenGL 函数解析器
    initializeOpenGLFunctions();

    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);

    auto * glf = QOpenGLVersionFunctionsFactory::get<QOpenGLFunctions_3_0>(context());
    if (nullptr == glf)
    {
        xplayer_log_error("Get QOpenGLFunctions_3_0 context failed");
        return;
    }

    _video_renderer = std::make_unique<CXPlayerRendererVideo>(glf);
    if (!_video_renderer->init(_format.load()))
    {
        xplayer_log_warn("Init video renderer failed");
        _video_renderer.reset();
        _video_renderer = nullptr;
        return;
    }

    _text_renderer = std::make_unique<CXPlayerRendererText>(glf);
    if (!_text_renderer->open(_font_path, _font_size))
    {
        xplayer_log_warn("Init text renderer failed");
        _text_renderer.reset();
        _text_renderer = nullptr;
    }
}

void CScreenWidget::paintGL()
{
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    if (_frms.empty())
        return;

    xplayer_frame_t frm{};
    if (!_frms.pop(frm))
        return;

    if (_video_renderer)
    {
        _video_renderer->render(frm.frm, _device);
        frm.frm.reset();
    }

    if (_text_renderer)
    {
        _text_renderer->render(this->width(), this->height(), frm.str, _font_color);
    }
}

void CScreenWidget::resizeGL(int w, int h)
{
    glViewport(0, 0, w, h);
}
