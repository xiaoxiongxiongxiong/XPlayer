#include "xplayer_renderer_video_opengl.h"

#include "xplayer_log.h"
#include "xplayer_renderer_utils.h"
#include "xplayer_renderer_osd.h"

static void * xglGetProcAddress(const char * name)
{
    // 首先尝试通过 wglGetProcAddress 获取（适用于 1.2+ 扩展函数）
    void * func = (void *)wglGetProcAddress(name);
    if (func != nullptr)
        return func;

    // 如果 wglGetProcAddress 返回 NULL，说明可能是 OpenGL 1.1 的内置函数
    // 此时需要从 opengl32.dll 中通过 GetProcAddress 获取
    static HMODULE hmodule = LoadLibraryA("opengl32.dll");
    if (hmodule)
    {
        func = (void *)GetProcAddress(hmodule, name);
    }
    return func;
}

CXPlayerRendererVideoOpenGL::CXPlayerRendererVideoOpenGL()
{
    _type = XPLAYER_VIDEO_RENDERER_OPENGL;
    _format.store(AV_PIX_FMT_NV12);
    initPolicies();
}

CXPlayerRendererVideoOpenGL::~CXPlayerRendererVideoOpenGL()
{
    shutdown();
}

bool CXPlayerRendererVideoOpenGL::initialize(void * hwnd, int width, int height, const xplayer_renderer_video_param_t & rvp)
{
    if (nullptr == hwnd || width <= 0 || height <= 0)
    {
        xplayer_log_warn("Input param is invalid");
        return false;
    }

    if (_is_running.load())
        return true;

    _osd = CXPlayerRendererOsdFactory::create(XPLAYER_OSD_RENDERER_OPENGL);
    if (!_osd)
    {
        xplayer_log_error("std::make_unique<CXPlayerRendererText> failed");
        return false;
    }

    _hwnd = reinterpret_cast<HWND>(hwnd);
    _width.store(width);
    _height.store(height);
    _angle = rvp.rotation;

    _state.store(XPLAYER_RENDERER_READY);

    try
    {
        _is_running.store(true);
        _thr = std::thread{ &CXPlayerRendererVideoOpenGL::renderThr, this };
    }
    catch (const std::exception & e)
    {
        xplayer_log_error("Init falied for %s", e.what());
        _is_running.store(false);
        _osd.reset();
        _osd = nullptr;
        return false;
    }

    std::unique_lock<std::mutex> lck(_mtx);
    _cond.wait(lck, [&] { return XPLAYER_RENDERER_READY != _state.load(); });

    if (XPLAYER_RENDERER_FAIL == _state.load())
    {
        shutdown();
        return false;
    }

    return true;
}

void CXPlayerRendererVideoOpenGL::shutdown()
{
    if (!_is_running)
        return;

    _is_running.store(false);
    _cond.notify_one();
    if (_thr.joinable())
        _thr.join();
    _width.store(0);
    _height.store(0);
    _osd.reset();
    _osd = nullptr;
}

bool CXPlayerRendererVideoOpenGL::render(const std::shared_ptr<AVFrame> & frm, const std::string & str)
{
    if (!_is_running)
    {
        xplayer_log_warn("Not initialize yet");
        return false;
    }

    if (nullptr == frm)
    {
        xplayer_log_warn("Input param is nullptr");
        return false;
    }

    auto found = _policies.find(static_cast<AVPixelFormat>(frm->format));
    if (_policies.end() == found)
    {
        xplayer_log_warn("Unsupported pixel format: %d", frm->format);
        return false;
    }

    while (_frms.size() > 3)
    {
        std::pair<std::shared_ptr<AVFrame>, std::string> tmp;
        _frms.pop(tmp);
        _drop_frms_cnt++;
    }

    std::string osd = str;
    if (!osd.empty())
    {
        std::string tmp = "\nDrop " + std::to_string(_drop_frms_cnt.load()) + " frames";
        osd.append(tmp);
    }

    _frms.push(std::make_pair(frm, osd));
    _cond.notify_one();

    return true;
}

void CXPlayerRendererVideoOpenGL::resize(int width, int height)
{
    if (_width.load() != width || _height.load() != height)
    {
        _width.store(width);
        _height.store(height);
        _wnd_changed.store(true);
        _cond.notify_one();
    }
}

void CXPlayerRendererVideoOpenGL::clear()
{
    _frms.clear();
    _cond.notify_one();
}

void CXPlayerRendererVideoOpenGL::supportPixelFormats(std::vector<AVPixelFormat> & formats)
{
    formats.clear();
    for (const auto & pol : _policies)
    {
        formats.emplace_back(pol.first);
    }
}

XPLAYER_VIDEO_RENDERER_TYPE CXPlayerRendererVideoOpenGL::getType() const
{
    return _type;
}

void CXPlayerRendererVideoOpenGL::initPolicies()
{
    // YUV420P
    _policies[AV_PIX_FMT_YUV420P].plane_cnt = 3;
    _policies[AV_PIX_FMT_YUV420P].fs_path = "shaders/xplayer_yuv420p.fs";
    _policies[AV_PIX_FMT_YUV420P].color_space_uniform = "xplayer_ColorSpace";
    _policies[AV_PIX_FMT_YUV420P].planes = {
        { 1, 1, 1, 1, GL_RED, GL_RED, 1, "xplayer_TextureY" },
        { 2, 2, 2, 2, GL_RED, GL_RED, 1, "xplayer_TextureU" },
        { 2, 2, 2, 2, GL_RED, GL_RED, 1, "xplayer_TextureV" }
    };

    // P010
    _policies[AV_PIX_FMT_P010].plane_cnt = 2;
    _policies[AV_PIX_FMT_P010].fs_path = "shaders/xplayer_p010.fs";
    _policies[AV_PIX_FMT_P010].planes = {
        { 1, 1, 1, 1, GL_R8,   GL_RED,  2, "xplayer_TextureY"  },
        { 2, 2, 2, 2, GL_RGBA, GL_RGBA, 4, "xplayer_TextureUV" }
    };

    // NV12
    _policies[AV_PIX_FMT_NV12].plane_cnt = 2;
    _policies[AV_PIX_FMT_NV12].fs_path = "shaders/xplayer_nv12.fs";
    _policies[AV_PIX_FMT_NV12].planes = {
        { 1, 1, 1, 1, GL_RED, GL_RED, 1, "xplayer_TextureY"  },
        { 2, 2, 2, 2, GL_RG,  GL_RG,  2, "xplayer_TextureUV" }
    };

    // YUV420P10
    _policies[AV_PIX_FMT_YUV420P10].plane_cnt = 3;
    _policies[AV_PIX_FMT_YUV420P10].fs_path = "shaders/xplayer_yuv420p10.fs";
    _policies[AV_PIX_FMT_YUV420P10].planes = {
        { 1, 1, 1, 1, GL_RED, GL_RED, 2, "xplayer_TextureY" },
        { 2, 2, 2, 2, GL_RED, GL_RED, 2, "xplayer_TextureU" },
        { 2, 2, 2, 2, GL_RED, GL_RED, 2, "xplayer_TextureV" },
    };

    auto packed = [&](AVPixelFormat f, const char * fs)
    {
        _policies[f].plane_cnt = 1;
        _policies[f].fs_path = fs;
        _policies[f].planes = {
            {1, 1, 1, 1, GL_RG, GL_RG, 2, "xplayer_Texture"}
        };
    };
    packed(AV_PIX_FMT_YUYV422, "shaders/xplayer_yuy2.fs");
    packed(AV_PIX_FMT_UYVY422, "shaders/xplayer_uyvy.fs");
    packed(AV_PIX_FMT_YVYU422, "shaders/xplayer_yvyu.fs");
}

bool CXPlayerRendererVideoOpenGL::initSurface()
{
    _hdc = GetDC(_hwnd);
    if (!_hdc)
    {
        xplayer_log_error("GetDC failed");
        return false;
    }

    PIXELFORMATDESCRIPTOR pfd = {
        sizeof(PIXELFORMATDESCRIPTOR), 1,
        PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER,
        PFD_TYPE_RGBA, 32, 0, 0, 0, 0, 0, 0, 24, 8, 0, 0, 0, 0, 0
    };

    int pixel_fmt = ChoosePixelFormat(_hdc, &pfd);
    if (!SetPixelFormat(_hdc, pixel_fmt, &pfd))
    {
        xplayer_log_error("SetPixelFormat failed");
        deinitSurface();
        return false;
    }

    return true;
}

void CXPlayerRendererVideoOpenGL::deinitSurface()
{
    if (_hdc)
    {
        ReleaseDC(_hwnd, _hdc);
        _hwnd = nullptr;
        _hdc = nullptr;
    }
}

bool CXPlayerRendererVideoOpenGL::initWGL()
{
    HGLRC tmp = wglCreateContext(_hdc);
    if (!tmp)
    {
        xplayer_log_error("wglCreateContext failed");
        return false;
    }
    if (!wglMakeCurrent(_hdc, tmp))
    {
        xplayer_log_error("wglMakeCurrent failed");
        wglDeleteContext(tmp);
        return false;
    }

    wglCreateContextAttribsARB = (PFNWGLCREATECONTEXTATTRIBSARBPROC)wglGetProcAddress("wglCreateContextAttribsARB");
    if (nullptr == wglCreateContextAttribsARB)
    {
        xplayer_log_warn("initWGLEntries failed");
        wglMakeCurrent(nullptr, nullptr);
        wglDeleteContext(tmp);
        return false;
    }

    int attribs[] = {
            WGL_CONTEXT_MAJOR_VERSION_ARB, 3,
            WGL_CONTEXT_MINOR_VERSION_ARB, 3,
            WGL_CONTEXT_PROFILE_MASK_ARB, WGL_CONTEXT_CORE_PROFILE_BIT_ARB,
            0 // 必须以 0 结尾
    };

    HGLRC ctx = wglCreateContextAttribsARB(_hdc, 0, attribs);
    if (ctx)
    {
        // 成功创建 3.3 上下文，解除并销毁 1.1 临时上下文
        wglMakeCurrent(nullptr, nullptr);
        wglDeleteContext(tmp);

        // 激活新上下文
        if (!wglMakeCurrent(_hdc, ctx))
        {
            xplayer_log_error("wglMakeCurrent failed");
            wglDeleteContext(ctx);
            return false;
        }
        _hglrc = ctx;
        xplayer_log_info("Use opengl V3.3");
    }
    else
    {
        _hglrc = tmp;
        xplayer_log_info("Use opengl V1.1");
    }

    if (!gladLoadGLLoader((GLADloadproc)xglGetProcAddress))
    {
        xplayer_log_warn("gladLoadGLLoader failed");
        wglMakeCurrent(nullptr, nullptr);
        wglDeleteContext(_hglrc);
        _hglrc = nullptr;
        return false;
    }

    return true;
}

void CXPlayerRendererVideoOpenGL::deinitWGL()
{
    wglMakeCurrent(nullptr, nullptr);
    if (_hglrc)
    {
        wglDeleteContext(_hglrc);
        _hglrc = nullptr;
    }
}

bool CXPlayerRendererVideoOpenGL::initShader(AVPixelFormat format)
{
    auto found = _policies.find(format);
    if (_policies.end() == found)
    {
        xplayer_log_warn("Unsupported pixel format: %d", format);
        return false;
    }

    const auto & pol = (*found).second;

    // 顶点着色器
    GLuint vs = xgl::compileShader(GL_VERTEX_SHADER, "shaders/xplayer_common.vs");
    if (0 == vs)
    {
        xplayer_log_warn("Compile shader file 'shaders/xplayer_common.vs' failed");
        return false;
    }

    GLuint fs = xgl::compileShader(GL_FRAGMENT_SHADER, pol.fs_path);
    if (0 == fs)
    {
        xplayer_log_warn("Compile shader file '%s' failed", pol.fs_path.c_str());
        glDeleteShader(vs);
        return false;
    }

    std::map<GLuint, std::string> attribs = {
        { _vertex_loc,  "xplayer_Position" },
        { _texture_loc, "xplayer_TextureIn" }
    };
    _program = xgl::linkProgram(vs, fs, attribs);
    glDeleteShader(vs);
    glDeleteShader(fs);
    if (0 == _program)
    {
        xplayer_log_warn("Link video shader program failed");
        return false;
    }

    for (int i = 0; i < pol.plane_cnt; i++)
    {
        _locs[i] = glGetUniformLocation(_program, pol.planes[i].uniform_name.c_str());
    }

    if (!xgl::initTextures(_textures, pol.plane_cnt))
    {
        xplayer_log_warn("Init font texture failed");
        glDeleteProgram(_program);
        _program = 0;
        return false;
    }

    return true;
}

void CXPlayerRendererVideoOpenGL::deinitShader()
{
    if (0 != _program)
    {
        glDeleteProgram(_program);
        _program = 0;
    }

    xgl::deinitTextures(_textures);

    memset(_locs, -1, sizeof(_locs));
}

void CXPlayerRendererVideoOpenGL::getVertices(double angle, std::vector<float>& elems)
{
    if (-90 == angle || 270 == angle)
    {
        elems = {
            // 位置              // 纹理坐标
            -1.0f, -1.0f, 0.0f, 1.0f, 1.0f,
             1.0f, -1.0f, 0.0f, 1.0f, 0.0f,
            -1.0f,  1.0f, 0.0f, 0.0f, 1.0f,
             1.0f,  1.0f, 0.0f, 0.0f, 0.0f
        };
    }
    else if (180 == angle)
    {
        elems = {
            // 位置              // 纹理坐标
            -1.0f, -1.0f, 0.0f, 0.0f, 0.0f,
             1.0f, -1.0f, 0.0f, 1.0f, 0.0f,
            -1.0f,  1.0f, 0.0f, 0.0f, 1.0f,
             1.0f,  1.0f, 0.0f, 1.0f, 1.0f
        };
    }
    else
    {
        elems = {
            // 位置              // 纹理坐标
            -1.0f, -1.0f, 0.0f, 0.0f, 1.0f,
             1.0f, -1.0f, 0.0f, 1.0f, 1.0f,
            -1.0f,  1.0f, 0.0f, 0.0f, 0.0f,
             1.0f,  1.0f, 0.0f, 1.0f, 0.0f
        };
    }
}

void CXPlayerRendererVideoOpenGL::initVertices()
{
    std::vector<float> vertices;
    getVertices(_angle, vertices);

    const GLuint indices[] =
    {
        0, 1, 2,
        1, 2, 3
    };

    glGenVertexArrays(1, &_vao);
    glGenBuffers(1, &_vbo);
    glGenBuffers(1, &_ebo);

    glBindVertexArray(_vao);

    glBindBuffer(GL_ARRAY_BUFFER, _vbo);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, _ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);

    // 位置属性 (location = 0)
    glVertexAttribPointer(_vertex_loc, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void *)0);
    glEnableVertexAttribArray(_vertex_loc);

    // 纹理坐标属性 (location = 1)
    glVertexAttribPointer(_texture_loc, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void *)(3 * sizeof(float)));
    glEnableVertexAttribArray(_texture_loc);

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
}

void CXPlayerRendererVideoOpenGL::deinitVertices()
{
    if (0 != _vao)
    {
        glDeleteVertexArrays(1, &_vao);
        _vao = 0;
    }

    if (0 != _vbo)
    {
        glDeleteBuffers(1, &_vbo);
        _vbo = 0;
    }

    if (0 != _ebo)
    {
        glDeleteBuffers(1, &_ebo);
        _ebo = 0;
    }
}

bool CXPlayerRendererVideoOpenGL::startup()
{
    if (!initSurface())
    {
        xplayer_log_warn("initSurface failed");
        return false;
    }

    if (!initWGL())
    {
        xplayer_log_warn("initWGL failed");
        deinitSurface();
        return false;
    }

    if (!initShader(_format.load()))
    {
        xplayer_log_warn("initShader failed, format is %d", _format.load());
        goto fail;
    }

    initVertices();

    if (!initOSD(nullptr, nullptr))
    {
        xplayer_log_warn("initOSD failed");
        shutdown();
        return false;
    }

    return true;

fail:
    cleanup();

    return false;
}

void CXPlayerRendererVideoOpenGL::cleanup()
{
    _frms.clear();

    deinitShader();

    deinitVertices();

    deinitOSD();

    deinitWGL();

    deinitSurface();
}

void CXPlayerRendererVideoOpenGL::renderFrame(const std::shared_ptr<AVFrame> & frm)
{
    auto found = _policies.find(static_cast<AVPixelFormat>(frm->format));
    if (_policies.end() == found)
    {
        xplayer_log_warn("Unsupported pixel format: %d", frm->format);
        return;
    }

    const auto & pol = (*found).second;
    if (_format.load() != frm->format)
    {
        deinitShader();
        if (!initShader((*found).first))
        {
            xplayer_log_warn("initShader failed, format: %d", (*found).first);
            return;
        }
        _format.store((*found).first);
    }

    bool changed = false;
    if (_img_width.load() != frm->width || _img_height.load() != frm->height)
    {
        _img_width.store(frm->width);
        _img_height.store(frm->height);
        changed = true;
    }

    glDisable(GL_BLEND);
    glUseProgram(_program);
    for (int i = 0; i < pol.plane_cnt; ++i)
    {
        const auto & pl = pol.planes[i];
        const int uw = pl.upload_w(frm->width);
        const int uh = pl.upload_h(frm->height);
        glActiveTexture(GL_TEXTURE0 + i);
        glBindTexture(GL_TEXTURE_2D, _textures[i]);
        if (changed)
            glTexImage2D(GL_TEXTURE_2D, 0, pl.ifmt, uw, uh, 0, pl.fmt, GL_UNSIGNED_BYTE, frm->data[i]);
        else
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, uw, uh, pl.fmt, GL_UNSIGNED_BYTE, frm->data[i]);
        if (_locs[i] >= 0)
            glUniform1i(_locs[i], i);
    }
    //if (_color_space_loc >= 0) 
    //    glUniform1i(_color_space_loc, 0);

    glBindVertexArray(_vao);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);
    glUseProgram(0);
}

void CXPlayerRendererVideoOpenGL::renderThr()
{
    if (!startup())
    {
        xplayer_log_warn("startup failed");
        _state.store(XPLAYER_RENDERER_FAIL);
        _cond.notify_one();
        return;
    }

    _state.store(XPLAYER_RENDERER_RUN);
    _cond.notify_one();

    glViewport(0, 0, _width.load(), _height.load());

    while (_is_running.load())
    {
        std::unique_lock lck(_mtx);
        _cond.wait(lck, [&] { return !_is_running || !_frms.empty(); });

        if (_wnd_changed.load())
        {
            glViewport(0, 0, _width.load(), _height.load());
            _wnd_changed.store(false);
        }

        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        std::pair<std::shared_ptr<AVFrame>, std::string> tmp;
        if (!_frms.pop(tmp))
        {
            SwapBuffers(_hdc);
            continue;
        }

        renderFrame(tmp.first);
        _osd->render(_width.load(), _height.load(), tmp.second);
        SwapBuffers(_hdc);
    }

    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    SwapBuffers(_hdc);

    cleanup();
    _state.store(XPLAYER_RENDERER_SUCC);
}
