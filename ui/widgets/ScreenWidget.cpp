#include "ScreenWidget.h"

#include "xplayer_utils.h"

CScreenWidget::CScreenWidget(QWidget * parent)
    : QOpenGLWidget(parent)
{
    _format.store(XPLAYER_PIXEL_FORMAT_P010);
}

CScreenWidget::~CScreenWidget()
{
    makeCurrent();

    //uninitShader();
    //uninitTextures();
    //uninitVertices();
    //uninitFontVertices();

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

    //initShader(_format.load());

    //initTextures(_format.load());

    //initVertices();

    //initFontVertices();
}

void CScreenWidget::paintGL()
{
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    if (_read_times.load() == _write_times.load())
        return;

    const auto index = _read_index.load();
    const auto w = _cache[index]._width;
    const auto h = _cache[index]._height;
    const auto format = _cache[index]._format;

    //if (_format.load() != format)
    //{
    //    uninitShader();
    //    initShader(format);
    //    uninitTextures(true);
    //    initTextures(format, true);
    //    _format.store(format);
    //}

    //if (_img_width.load() != w || _img_height.load() != h)
    //{
    //    _img_width.store(w);
    //    _img_height.store(h);
    //    _changed.store(true);
    //}

    //// 1. 使用着色器程序
    //glUseProgram(_program);

    //auto found = _opts.find(_format.load());
    //if (_opts.end() != found)
    //    (*found).second.render(w, h, index);

    //// 4. 解绑（可选，保持状态整洁）
    //glBindVertexArray(0);
    //glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    //glUseProgram(0);

    //rendererText(_cache[index]._data[3].toStdString());
    //_changed.store(false);
    //_read_index.store((index + 1) % XPLAYER_OPENGL_FRAME_CACHE);
    //_read_times++;
}

void CScreenWidget::resizeGL(int w, int h)
{
    glViewport(0, 0, w, h);
}

bool CScreenWidget::cacheYUV420P(const int & index, uint8_t * data[8], int linesize[8])
{
    if (nullptr == data[0] || nullptr == data[1] || nullptr == data[2])
    {
        _err = xpu_format_string("Invalid params");
        return false;
    }

    const int bytes = _cache[index]._width * _cache[index]._height;
    if (_cache[index]._data[0].size() != bytes)
    {
        _cache[index]._data[0].resize(bytes);
        _cache[index]._data[1].resize(bytes / 4);
        _cache[index]._data[2].resize(bytes / 4);
    }

    memcpy(_cache[index]._data[0].data(), data[0], bytes);
    memcpy(_cache[index]._data[1].data(), data[1], bytes / 4);
    memcpy(_cache[index]._data[2].data(), data[2], bytes / 4);

    return true;
}

bool CScreenWidget::cacheYUY2(const int & index, uint8_t * data[8], int linesize[8])
{
    return true;
}

bool CScreenWidget::cacheUYVY(const int & index, uint8_t * data[8], int linesize[8])
{
    return true;
}

bool CScreenWidget::cacheYVYU(const int & index, uint8_t * data[8], int linesize[8])
{
    return true;
}

bool CScreenWidget::cacheYUV420P10(const int & index, uint8_t * data[8], int linesize[8])
{
    if (nullptr == data[0] || nullptr == data[1] || nullptr == data[2])
    {
        _err = xpu_format_string("Invalid params");
        return false;
    }

    const int bytes = _cache[index]._width * _cache[index]._height * 2;
    if (_cache[index]._data[0].size() != bytes)
    {
        _cache[index]._data[0].resize(bytes);
        _cache[index]._data[1].resize(bytes / 4);
        _cache[index]._data[2].resize(bytes / 4);
    }

    memcpy(_cache[index]._data[0].data(), data[0], bytes);
    memcpy(_cache[index]._data[1].data(), data[1], bytes / 4);
    memcpy(_cache[index]._data[2].data(), data[2], bytes / 4);

    return true;
}

bool CScreenWidget::cacheNV12(const int & index, uint8_t * data[8], int linesize[8])
{
    if (nullptr == data[0] || nullptr == data[1])
    {
        _err = xpu_format_string("Invalid params");
        return false;
    }

    const int bytes = _cache[index]._width * _cache[index]._height;
    if (_cache[index]._data[0].size() != bytes)
    {
        _cache[index]._data[0].resize(bytes);
        _cache[index]._data[1].resize(bytes / 2);
    }

    memcpy(_cache[index]._data[0].data(), data[0], bytes);
    memcpy(_cache[index]._data[1].data(), data[1], bytes / 2);

    return true;
}

bool CScreenWidget::cacheNV21(const int & index, uint8_t * data[8], int linesize[8])
{
    return true;
}

bool CScreenWidget::cacheP010(const int & index, uint8_t * data[8], int linesize[8])
{
    if (nullptr == data[0] || nullptr == data[1])
    {
        _err = xpu_format_string("Invalid params");
        return false;
    }

    const int bytes = _cache[index]._width * _cache[index]._height * 2;
    if (_cache[index]._data[0].size() != bytes)
    {
        _cache[index]._data[0].resize(bytes);
        _cache[index]._data[1].resize(bytes / 2);
    }

    memcpy(_cache[index]._data[0].data(), data[0], bytes);
    memcpy(_cache[index]._data[1].data(), data[1], bytes / 2);

    return true;
}
