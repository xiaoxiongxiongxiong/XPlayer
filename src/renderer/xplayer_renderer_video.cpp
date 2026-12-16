#include "xplayer_renderer_video.h"

#include "xplayer_log.h"
#include "xplayer_renderer_utils.h"
#include "xplayer_renderer_text.h"

CXPlayerRendererVideo::CXPlayerRendererVideo()
{
    initPolicies();
    _format.store(AV_PIX_FMT_NV12);
    _text_renderer = std::make_unique<CXPlayerRendererText>();
}

CXPlayerRendererVideo::~CXPlayerRendererVideo() = default;

bool CXPlayerRendererVideo::init(int width, int height, const void * data, ID3D11Device * device)
{
    if (nullptr == data)
    {
        xplayer_log_warn("Input param is invalid");
        return false;
    }

    if (_is_running.load())
        return true;

    _hwnd = reinterpret_cast<HWND>(const_cast<void *>(data));

    _wnd_width.store(width);
    _wnd_height.store(height);

    if (nullptr != device)
        _format.store(AV_PIX_FMT_D3D11);
    else
        _format.store(AV_PIX_FMT_NV12);

    try
    {
        _is_running.store(true);
        _thr = std::thread{ &CXPlayerRendererVideo::renderThr, this, device };
    }
    catch (const std::exception & e)
    {
        xplayer_log_error("Init falied for %s", e.what());
        _is_running.store(false);
        return false;
    }

    return true;
}

void CXPlayerRendererVideo::deinit()
{
    if (!_is_running)
        return;

    _is_running.store(false);
    _cond.notify_one();
    if (_thr.joinable())
        _thr.join();
    _wnd_width.store(0);
    _wnd_height.store(0);
}

bool CXPlayerRendererVideo::render(const std::shared_ptr<AVFrame> & frm, const std::string & str)
{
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

void CXPlayerRendererVideo::resize(int width, int height)
{
    if (_wnd_width.load() != width || _wnd_height.load() != height)
    {
        _wnd_width.store(width);
        _wnd_height.store(height);
        _wnd_changed.store(true);
        _cond.notify_one();
    }
}

void CXPlayerRendererVideo::clear()
{
    _frms.clear();
}

void CXPlayerRendererVideo::supportedPixelFormat(std::vector<AVPixelFormat> & formats)
{
    formats.clear();
    for (const auto & pol : _policies)
    {
        formats.emplace_back(pol.first);
    }
}

void CXPlayerRendererVideo::initPolicies()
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

    // D3D11
    _policies[AV_PIX_FMT_D3D11].plane_cnt = 1;
    _policies[AV_PIX_FMT_D3D11].fs_path = "shaders/xplayer_rgba.fs";
    _policies[AV_PIX_FMT_D3D11].planes = {
        { 1, 1, 1, 1, GL_RED, GL_RED, 1, "xplayer_TextureY" }
    };

    // AV_PIX_FMT_D3D11VA_VLD
    _policies[AV_PIX_FMT_D3D11VA_VLD].plane_cnt = 1;
    _policies[AV_PIX_FMT_D3D11VA_VLD].fs_path = "shaders/xplayer_rgba.fs";
    _policies[AV_PIX_FMT_D3D11VA_VLD].planes = {
        { 1, 1, 1, 1, GL_RED, GL_RED, 1, "xplayer_TextureY" }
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

bool CXPlayerRendererVideo::initWGLEntries()
{
    if (wglDXOpenDeviceNV && wglDXRegisterObjectNV && wglDXUnlockObjectsNV)
        return true;

    wglCreateContextAttribsARB = (PFNWGLCREATECONTEXTATTRIBSARBPROC)wglGetProcAddress("wglCreateContextAttribsARB");
    wglDXOpenDeviceNV = (PFNWGLDXOPENDEVICENVPROC)wglGetProcAddress("wglDXOpenDeviceNV");
    wglDXRegisterObjectNV = (PFNWGLDXREGISTEROBJECTNVPROC)wglGetProcAddress("wglDXRegisterObjectNV");
    wglDXUnregisterObjectNV = (PFNWGLDXUNREGISTEROBJECTNVPROC)wglGetProcAddress("wglDXUnregisterObjectNV");
    wglDXSetResourceShareHandleNV = (PFNWGLDXSETRESOURCESHAREHANDLENVPROC)wglGetProcAddress("wglDXSetResourceShareHandleNV");
    wglDXLockObjectsNV = (PFNWGLDXLOCKOBJECTSNVPROC)wglGetProcAddress("wglDXLockObjectsNV");
    wglDXUnlockObjectsNV = (PFNWGLDXUNLOCKOBJECTSNVPROC)wglGetProcAddress("wglDXUnlockObjectsNV");
    wglDXCloseDeviceNV = (PFNWGLDXCLOSEDEVICENVPROC)wglGetProcAddress("wglDXCloseDeviceNV");

    if (!wglCreateContextAttribsARB || !wglDXOpenDeviceNV || !wglDXRegisterObjectNV || !wglDXUnlockObjectsNV)
    {
        xplayer_log_warn("WGL_NV_DX_interop2 extension not supported");
        return false;
    }

    return true;
}

bool CXPlayerRendererVideo::initShader(AVPixelFormat format)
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

void CXPlayerRendererVideo::deinitShader()
{
    if (0 != _program)
    {
        glDeleteProgram(_program);
        _program = 0;
    }

    xgl::deinitTextures(_textures);

    memset(_locs, -1, sizeof(_locs));
}

void CXPlayerRendererVideo::initVertices()
{
    // 设置顶点数据
    const float vertices[] =
    {
        // 位置              // 纹理坐标
        -1.0f, -1.0f, 0.0f, 0.0f, 1.0f,
         1.0f, -1.0f, 0.0f, 1.0f, 1.0f,
        -1.0f,  1.0f, 0.0f, 0.0f, 0.0f,
         1.0f,  1.0f, 0.0f, 1.0f, 0.0f
    };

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
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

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

void CXPlayerRendererVideo::deinitVertices()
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

bool CXPlayerRendererVideo::openD3D11Device(ID3D11Device * device)
{
    if (nullptr == device)
    {
        xplayer_log_warn("Input param is nullptr");
        return false;
    }

    if (nullptr != _d3d11_device)
    {
        if (device == _d3d11_device)
            return true;
        xplayer_log_info("Device changed, will reopen");
    }

    releaseInterop();
    releaseVideoProcessor();
    releaseDX11Texture();

    closeD3D11Device();

    _d3d11_device = device;
    _d3d11_device->AddRef();
    _d3d11_device->GetImmediateContext(&_d3d11_ctx);
    if (!_d3d11_ctx)
    {
        xplayer_log_error("GetImmediateContext failed");
        return false;
    }

    // 视频接口
    _d3d11_device->QueryInterface(__uuidof(ID3D11VideoDevice), (void **)&_d3d11_video_device);
    _d3d11_ctx->QueryInterface(__uuidof(ID3D11VideoContext), (void **)&_d3d11_video_ctx);
    if (!_d3d11_video_device || !_d3d11_video_ctx)
    {
        xplayer_log_error("QueryInterface failed");
        return false;
    }

    if (_wgl_device)
        return true;

    _wgl_device = wglDXOpenDeviceNV(_d3d11_device);
    if (!_wgl_device)
    {
        xplayer_log_error("wglDXOpenDeviceNV failed");
        return false;
    }

    return true;
}

void CXPlayerRendererVideo::closeD3D11Device()
{
    if (_wgl_device)
    {
        wglDXCloseDeviceNV(_wgl_device);
        _wgl_device = nullptr;
    }

    if (_d3d11_video_ctx)
    {
        _d3d11_video_ctx->Release(); 
        _d3d11_video_ctx = nullptr; 
    }

    if (_d3d11_video_device)
    { 
        _d3d11_video_device->Release(); 
        _d3d11_video_device = nullptr; 
    }

    if (_d3d11_ctx)
    {
        _d3d11_ctx->Release();
        _d3d11_ctx = nullptr;
    }

    if (_d3d11_device)
    {
        _d3d11_device->Release();
        _d3d11_device = nullptr;
    }
}

bool CXPlayerRendererVideo::reopenDX11Texture(int width, int height)
{
    if (width <= 0 || height <= 0)
        return false;

    if (_d3d11_tex && _img_width.load() == width && _img_height.load() == height)
        return true;

    releaseInterop();
    releaseVideoProcessor();
    releaseDX11Texture();

    D3D11_TEXTURE2D_DESC td = {};
    td.Width = width;
    td.Height = height;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    td.MiscFlags = D3D11_RESOURCE_MISC_SHARED;
    if (FAILED(_d3d11_device->CreateTexture2D(&td, nullptr, &_d3d11_tex)))
    {
        xplayer_log_warn("CreateTexture2D failed");
        return false;
    }

    if (FAILED(_d3d11_device->CreateRenderTargetView(_d3d11_tex, nullptr, &_d3d11_rtv)))
    {
        xplayer_log_warn("CreateRenderTargetView failed");
        return false;
    }

    _img_width.store(width);
    _img_height.store(height);

    D3D11_VIDEO_PROCESSOR_CONTENT_DESC cd = {};
    cd.InputFrameFormat = D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE;
    cd.InputWidth = width;
    cd.InputHeight = height;
    cd.OutputWidth = width;
    cd.OutputHeight = height;
    cd.Usage = D3D11_VIDEO_USAGE_PLAYBACK_NORMAL;

    if (FAILED(_d3d11_video_device->CreateVideoProcessorEnumerator(&cd, &_vp_enum)))
    {
        xplayer_log_warn("CreateVideoProcessorEnumerator failed");
        return false;
    }

    if (FAILED(_d3d11_video_device->CreateVideoProcessor(_vp_enum, 0, &_vp)))
    {
        xplayer_log_warn("CreateVideoProcessor failed");
        return false;
    }

    D3D11_VIDEO_PROCESSOR_OUTPUT_VIEW_DESC ovd = {};
    ovd.ViewDimension = D3D11_VPOV_DIMENSION_TEXTURE2D;
    ovd.Texture2D.MipSlice = 0;
    if (FAILED(_d3d11_video_device->CreateVideoProcessorOutputView(_d3d11_tex, _vp_enum, &ovd, &_vp_output)))
    {
        xplayer_log_warn("CreateVideoProcessorOutputView failed");
        return false;
    }

    return true;
}

void CXPlayerRendererVideo::releaseVideoProcessor()
{
    if (_vp_input)
    {
        _vp_input->Release();
        _vp_input = nullptr;
    }

    if (_vp_output)
    {
        _vp_output->Release();
        _vp_output = nullptr;
    }
    
    if (_vp)
    {
        _vp->Release();
        _vp = nullptr;
    }
    
    if (_vp_enum)
    {
        _vp_enum->Release();
        _vp_enum = nullptr;
    }
}

void CXPlayerRendererVideo::releaseDX11Texture()
{
    if (_d3d11_rtv)
    {
        _d3d11_rtv->Release();
        _d3d11_rtv = nullptr;
    }

    if (_d3d11_tex)
    {
        _d3d11_tex->Release();
        _d3d11_tex = nullptr;
    }

    _img_width.store(0);
    _img_height.store(0);
}

void CXPlayerRendererVideo::releaseInterop()
{
    if (nullptr == _wgl_device || nullptr == wglDXUnregisterObjectNV)
        return;

    if (_wgl_device && wglDXUnregisterObjectNV && _wgl_handle)
    {
        wglDXUnregisterObjectNV(_wgl_device, _wgl_handle);
        _wgl_handle = nullptr;
    }

    if (_wgl_texture)
    {
        glDeleteTextures(1, &_wgl_texture);
        _wgl_texture = 0;
    }
    _interop_registered = false;
}

void CXPlayerRendererVideo::setColorSpace(const std::shared_ptr<AVFrame> & frm)
{
    if (nullptr == _d3d11_video_ctx || nullptr == _vp)
        return;

    if (_color_space == frm->colorspace && _color_range == frm->color_range)
        return;

    // 配置输入流色彩空间
    D3D11_VIDEO_PROCESSOR_COLOR_SPACE cs = {};
    cs.Usage = 0;
    cs.RGB_Range = 0;     // 输出 RGB 全范围
    cs.YCbCr_xvYCC = 0;

    switch (frm->colorspace)
    {
    case AVCOL_SPC_BT709:
        cs.YCbCr_Matrix = 1;   // BT.709
        break;
    case AVCOL_SPC_BT470BG:
    case AVCOL_SPC_SMPTE170M:
    case AVCOL_SPC_SMPTE240M:
    case AVCOL_SPC_FCC:
    case AVCOL_SPC_BT2020_NCL:
    case AVCOL_SPC_BT2020_CL:
        cs.YCbCr_Matrix = 0;   // BT.601 系列
        break;
    default:
        cs.YCbCr_Matrix = (frm->height >= 720) ? 1 : 0;
        break;
    }

    cs.Nominal_Range = (AVCOL_RANGE_JPEG == frm->color_range) ? 0 : 1;
    _d3d11_video_ctx->VideoProcessorSetStreamColorSpace(_vp, 0, &cs);

    // 配置输出流色彩空间
    D3D11_VIDEO_PROCESSOR_COLOR_SPACE out_cs = {};
    out_cs.Usage = 0;
    out_cs.YCbCr_xvYCC = 0;
    out_cs.RGB_Range = 0;       // 核心：强制输出 Full Range (0-255) 的 RGB，防止画面发灰
    out_cs.Nominal_Range = 0;   // 输出端通常也配合 Full Range
    _d3d11_video_ctx->VideoProcessorSetOutputColorSpace(_vp, &out_cs);

    _color_space = frm->colorspace;
    _color_range = frm->color_range;
}

bool CXPlayerRendererVideo::renderSoftwareFrame(const std::shared_ptr<AVFrame> & frm)
{
    auto found = _policies.find(static_cast<AVPixelFormat>(frm->format));
    if (_policies.end() == found)
    {
        xplayer_log_warn("Unsupported pixel format: %d", frm->format);
        return false;
    }

    const auto & pol = (*found).second;
    if (_format.load() != frm->format)
    {
        deinitShader();
        if (!initShader((*found).first))
        {
            return false;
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

    return true;
}

bool CXPlayerRendererVideo::renderHardwareFrame(const std::shared_ptr<AVFrame> & frm)
{
    // 1. 提取 D3D11 纹理数组和切片索引
    ID3D11Texture2D * src_tex = reinterpret_cast<ID3D11Texture2D *>(frm->data[0]);
    UINT slice_index = static_cast<UINT>(reinterpret_cast<uintptr_t>(frm->data[1]));
    if (nullptr == src_tex)
    {
        xplayer_log_warn("Invalid texture");
        return false;
    }

    // 2. 确保共享纹理存在且尺寸正确
    if (!reopenDX11Texture(frm->width, frm->height))
        return false;

    // 1) 当前帧的 InputView（NV12 纹理数组的某个 slice）
    if (_vp_input)
    {
        _vp_input->Release();
        _vp_input = nullptr;
    }

    D3D11_VIDEO_PROCESSOR_INPUT_VIEW_DESC ivd = {};
    ivd.FourCC = 0;
    ivd.ViewDimension = D3D11_VPIV_DIMENSION_TEXTURE2D;
    ivd.Texture2D.MipSlice = 0;
    ivd.Texture2D.ArraySlice = slice_index;
    if (FAILED(_d3d11_video_device->CreateVideoProcessorInputView(src_tex, _vp_enum, &ivd, &_vp_input)))
    {
        xplayer_log_warn("CreateVideoProcessorInputView failed");
        return false;
    }

    setColorSpace(frm);

    // 2) blit：NV12 slice -> RGBA 纹理
    D3D11_VIDEO_PROCESSOR_STREAM stream = {};
    stream.Enable = TRUE;
    stream.pInputSurface = _vp_input;
    if (FAILED(_d3d11_video_ctx->VideoProcessorBlt(_vp, _vp_output, 0, 1, &stream)))
    {
        xplayer_log_warn("VideoProcessorBlt failed");
        return false;
    }

    _d3d11_ctx->Flush();

    if (!initWGLTexture())
        return false;

    HANDLE objs[1] = { _wgl_handle };
    if (!wglDXLockObjectsNV(_wgl_device, 1, objs))
        return false;

    glDisable(GL_BLEND);
    glUseProgram(_program);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, _wgl_texture);
    if (_locs[0] >= 0) glUniform1i(_locs[0], 0);

    glBindVertexArray(_vao);
    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
    glBindVertexArray(0);

    glUseProgram(0);
    glActiveTexture(GL_TEXTURE0);

    wglDXUnlockObjectsNV(_wgl_device, 1, objs);

    return true;
}

bool CXPlayerRendererVideo::initWGL()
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

    if (!initWGLEntries())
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

void CXPlayerRendererVideo::deinitWGL()
{
    wglMakeCurrent(nullptr, nullptr);
    if (_hglrc)
    {
        wglDeleteContext(_hglrc);
        _hglrc = nullptr;
    }
}

bool CXPlayerRendererVideo::initWGLTexture()
{
    if (_interop_registered)
        return true;

    glGenTextures(1, &_wgl_texture);
    glBindTexture(GL_TEXTURE_2D, _wgl_texture);
    _wgl_handle = wglDXRegisterObjectNV(_wgl_device, _d3d11_tex, _wgl_texture, GL_TEXTURE_2D, WGL_ACCESS_READ_ONLY_NV);
    glBindTexture(GL_TEXTURE_2D, 0);
    if (!_wgl_handle)
    {
        xplayer_log_error("wglDXRegisterObjectNV failed");
        return false;
    }
    _interop_registered = true;

    return true;
}

bool CXPlayerRendererVideo::initSurface()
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

void CXPlayerRendererVideo::deinitSurface()
{
    if (_hdc)
    {
        ReleaseDC(_hwnd, _hdc);
        _hwnd = nullptr;
        _hdc = nullptr;
    }
}

bool CXPlayerRendererVideo::startup(ID3D11Device * device)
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

    if (!_text_renderer || !_text_renderer->open())
    {
        xplayer_log_warn("Open font renderer failed");
        goto fail;
    }

    if (!openD3D11Device(device))
    {
        xplayer_log_warn("openDX11Device failed");
        goto fail;
    }

    return true;

fail:
    cleanup();

    return false;
}

void CXPlayerRendererVideo::cleanup()
{
    _frms.clear();

    releaseInterop();
    releaseVideoProcessor();
    releaseDX11Texture();

    closeD3D11Device();

    deinitShader();

    deinitVertices();

    if (_text_renderer)
    {
        _text_renderer->close();
    }
    
    deinitWGL();

    deinitSurface();
}

void CXPlayerRendererVideo::renderThr(ID3D11Device * device)
{
    if (!startup(device))
    {
        xplayer_log_warn("startup failed");
        return;
    }

    glViewport(0, 0, _wnd_width.load(), _wnd_height.load());

    while (_is_running.load())
    {
        std::unique_lock lck(_mtx);
        _cond.wait(lck, [&] { return !_is_running || !_frms.empty() || _wnd_changed; });

        if (_wnd_changed.load())
        {
            glViewport(0, 0, _wnd_width.load(), _wnd_height.load());
            _wnd_changed.store(false);
        }

        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        std::pair<std::shared_ptr<AVFrame>, std::string> tmp;
        if (!_frms.pop(tmp))
        {
            SwapBuffers(_hdc);
            continue;
        }

        if (AV_PIX_FMT_D3D11 == tmp.first->format || AV_PIX_FMT_D3D11VA_VLD == tmp.first->format)
            renderHardwareFrame(tmp.first);
        else
            renderSoftwareFrame(tmp.first);
        if (_text_renderer)
            _text_renderer->render(_wnd_width.load(), _wnd_height.load(), tmp.second);
        SwapBuffers(_hdc);
    }

    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    SwapBuffers(_hdc);

    cleanup();
}

void * CXPlayerRendererVideo::xglGetProcAddress(const char * name)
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
