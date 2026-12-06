#include "xplayer_renderer_video.h"

#pragma comment(lib, "Opengl32.lib")

#include "xplayer_log.h"
#include "xplayer_renderer_utils.h"

CXPlayerRendererVideo::CXPlayerRendererVideo(QOpenGLFunctions_3_0 * gl):
    _gl(gl)
{
    initPolicies();
}

bool CXPlayerRendererVideo::init(AVPixelFormat format)
{
    if (nullptr == _gl)
    {
        xplayer_log_warn("OpenGL functions pointer is nullptr");
        return false;
    }

    if (!initShader(format))
        return false;

    initVertices();

    initDX11Interface();

    _format.store(format);

    return true;
}

void CXPlayerRendererVideo::deinit()
{
    if (nullptr == _gl)
    {
        xplayer_log_warn("OpenGL functions pointer is nullptr");
        return;
    }

    deinitShader();
    deinitVertices();
}

bool CXPlayerRendererVideo::render(const std::shared_ptr<AVFrame> & frm)
{
    if (nullptr == _gl)
    {
        xplayer_log_warn("OpenGL functions pointer is nullptr");
        return false;
    }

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

    _gl->glDisable(GL_BLEND);
    _gl->glUseProgram(_program);
    for (int i = 0; i < pol.plane_cnt; ++i)
    {
        const auto & pl = pol.planes[i];
        const int uw = pl.upload_w(frm->width);
        const int uh = pl.upload_h(frm->height);
        _gl->glActiveTexture(GL_TEXTURE0 + i);
        _gl->glBindTexture(GL_TEXTURE_2D, _textures[i]);
        if (changed)
            _gl->glTexImage2D(GL_TEXTURE_2D, 0, pl.ifmt, uw, uh, 0, pl.fmt, GL_UNSIGNED_BYTE, frm->data[i]);
        else
            _gl->glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, uw, uh, pl.fmt, GL_UNSIGNED_BYTE, frm->data[i]);
        if (_locs[i] >= 0)
            _gl->glUniform1i(_locs[i], i);
    }
    //if (_color_space_loc >= 0) 
    //    glUniform1i(_color_space_loc, 0);

    _gl->glBindVertexArray(_vao);
    _gl->glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
    _gl->glBindVertexArray(0);
    _gl->glUseProgram(0);

    return true;
}

bool CXPlayerRendererVideo::renderHardwareFrame(ID3D11Device * device, const std::shared_ptr<AVFrame> & frm)
{
    if (!openDX11Device(device))
        return false;

    // 1. 提取 D3D11 纹理数组和切片索引
    ID3D11Texture2D * texture_array = reinterpret_cast<ID3D11Texture2D *>(frm->data[0]);
    UINT slice_index = static_cast<UINT>(reinterpret_cast<uintptr_t>(frm->data[1]));

    // 2. 确保共享纹理存在且尺寸正确
    if (!reopenDX11Texture(frm->width, frm->height))
        return false;

    // 3. 显存内拷贝：从 Texture Array 的 Slice 拷贝到共享纹理
    D3D11_BOX src_box = { 0, 0, 0, static_cast<UINT>(frm->width), static_cast<UINT>(frm->height), 1 };
    _d3d_ctx->CopySubresourceRegion(_d3d_share_texture, 0, 0, 0, 0, texture_array, slice_index, &src_box);
    _d3d_ctx->Flush();

    // 4. 注册 Interop (仅首次)
    if (_d3d_texture == 0)
    {
        _gl->glGenTextures(1, &_d3d_texture);
        _gl->glBindTexture(GL_TEXTURE_2D, _d3d_texture);
        wglDXRegisterObjectNV(_d3d_handle, _d3d_share_texture, _d3d_texture, GL_TEXTURE_2D, WGL_ACCESS_READ_ONLY_NV);
        _gl->glBindTexture(GL_TEXTURE_2D, 0);
    }

    // 5. 锁定并渲染 (RAII 守卫)
    HANDLE objs[1] = { reinterpret_cast<HANDLE>(static_cast<uintptr_t>(_d3d_texture)) };
    wglDXLockObjectsNV(_d3d_handle, 1, objs);

    // 绑定纹理并绘制 (复用你现有的 Shader 和 VAO)
    _gl->glDisable(GL_BLEND);
    _gl->glUseProgram(_program);

    // 假设 Shader 需要 Y 和 UV 两个纹理，这里将同一个 Interop 纹理绑定到两个采样器
    // 实际 Shader 中需通过偏移量或格式解释来区分 Y 和 UV
    _gl->glActiveTexture(GL_TEXTURE0);
    _gl->glBindTexture(GL_TEXTURE_2D, _d3d_texture);
    if (_locs[0] >= 0) _gl->glUniform1i(_locs[0], 0);

    _gl->glActiveTexture(GL_TEXTURE1);
    _gl->glBindTexture(GL_TEXTURE_2D, _d3d_texture);
    if (_locs[1] >= 0) _gl->glUniform1i(_locs[1], 1);

    _gl->glBindVertexArray(_vao);
    _gl->glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
    _gl->glBindVertexArray(0);
    _gl->glUseProgram(0);

    // 6. 解锁
    wglDXUnlockObjectsNV(_d3d_handle, 1, reinterpret_cast<HANDLE *>(&_d3d_texture));

    return true;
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
        { 1, 1, 1, 1, GL_LUMINANCE_ALPHA, GL_LUMINANCE_ALPHA, 2, "xplayer_TextureY"  },
        { 2, 2, 2, 2, GL_RGBA,            GL_RGBA,            4, "xplayer_TextureUV" }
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
    GLuint vs = xgl::compileShader(_gl, GL_VERTEX_SHADER, "shaders/xplayer_common.vs");
    if (0 == vs)
    {
        xplayer_log_warn("Compile shader file 'shaders/xplayer_common.vs' failed");
        return false;
    }

    GLuint fs = xgl::compileShader(_gl, GL_FRAGMENT_SHADER, pol.fs_path);
    if (0 == fs)
    {
        xplayer_log_warn("Compile shader file '%s' failed", pol.fs_path.c_str());
        _gl->glDeleteShader(vs);
        return false;
    }

    std::map<GLuint, std::string> attribs = {
        { _vertex_loc,  "xplayer_Position" },
        { _texture_loc, "xplayer_TextureIn" }
    };
    _program = xgl::linkProgram(_gl, vs, fs, attribs);
    _gl->glDeleteShader(vs);
    _gl->glDeleteShader(fs);
    if (0 == _program)
    {
        xplayer_log_warn("Link video shader program failed");
        return false;
    }

    for (int i = 0; i < pol.plane_cnt; i++)
    {
        _locs[i] = _gl->glGetUniformLocation(_program, pol.planes[i].uniform_name.c_str());
    }

    if (!xgl::initTextures(_gl, _textures, pol.plane_cnt))
    {
        xplayer_log_warn("Init font texture failed");
        _gl->glDeleteProgram(_program);
        _program = 0;
        return false;
    }

    return true;
}

void CXPlayerRendererVideo::deinitShader()
{
    if (0 != _program)
    {
        _gl->glDeleteProgram(_program);
        _program = 0;
    }

    xgl::deinitTextures(_gl, _textures);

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

    const uint indices[] =
    {
        0, 1, 2,
        1, 2, 3
    };

    _gl->glGenVertexArrays(1, &_vao);
    _gl->glGenBuffers(1, &_vbo);
    _gl->glGenBuffers(1, &_ebo);

    _gl->glBindVertexArray(_vao);

    _gl->glBindBuffer(GL_ARRAY_BUFFER, _vbo);
    _gl->glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

    _gl->glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, _ebo);
    _gl->glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);

    // 位置属性 (location = 0)
    _gl->glVertexAttribPointer(_vertex_loc, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void *)0);
    _gl->glEnableVertexAttribArray(_vertex_loc);

    // 纹理坐标属性 (location = 1)
    _gl->glVertexAttribPointer(_texture_loc, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void *)(3 * sizeof(float)));
    _gl->glEnableVertexAttribArray(_texture_loc);

    _gl->glBindBuffer(GL_ARRAY_BUFFER, 0);
    _gl->glBindVertexArray(0);
}

void CXPlayerRendererVideo::deinitVertices()
{
    if (0 != _vao)
    {
        _gl->glDeleteVertexArrays(1, &_vao);
        _vao = 0;
    }

    if (0 != _vbo)
    {
        _gl->glDeleteBuffers(1, &_vbo);
        _vbo = 0;
    }

    if (0 != _ebo)
    {
        _gl->glDeleteBuffers(1, &_ebo);
        _ebo = 0;
    }
}

bool CXPlayerRendererVideo::initDX11Interface()
{
    wglDXOpenDeviceNV = (PFNWGLDXOPENDEVICENVPROC)wglGetProcAddress("wglDXOpenDeviceNV");
    wglDXRegisterObjectNV = (PFNWGLDXREGISTEROBJECTNVPROC)wglGetProcAddress("wglDXRegisterObjectNV");
    wglDXSetResourceShareHandleNV = (PFNWGLDXSETRESOURCESHAREHANDLENVPROC)wglGetProcAddress("wglDXSetResourceShareHandleNV");
    wglDXLockObjectsNV = (PFNWGLDXLOCKOBJECTSNVPROC)wglGetProcAddress("wglDXLockObjectsNV");
    wglDXUnlockObjectsNV = (PFNWGLDXUNLOCKOBJECTSNVPROC)wglGetProcAddress("wglDXUnlockObjectsNV");
    wglDXCloseDeviceNV = (PFNWGLDXCLOSEDEVICENVPROC)wglGetProcAddress("wglDXCloseDeviceNV");

    if (!wglDXOpenDeviceNV || !wglDXRegisterObjectNV || !wglDXUnlockObjectsNV)
    {
        xplayer_log_warn("WGL_NV_DX_interop2 extension not supported");
        return false;
    }

    return true;
}

bool CXPlayerRendererVideo::openDX11Device(ID3D11Device * device)
{
    if (nullptr == device)
    {
        xplayer_log_warn("Input param is nullptr");
        return false;
    }

    if (nullptr != _d3d_device)
        return true;

    wglDXOpenDeviceNV = (PFNWGLDXOPENDEVICENVPROC)wglGetProcAddress("wglDXOpenDeviceNV");
    wglDXRegisterObjectNV = (PFNWGLDXREGISTEROBJECTNVPROC)wglGetProcAddress("wglDXRegisterObjectNV");
    wglDXSetResourceShareHandleNV = (PFNWGLDXSETRESOURCESHAREHANDLENVPROC)wglGetProcAddress("wglDXSetResourceShareHandleNV");
    wglDXLockObjectsNV = (PFNWGLDXLOCKOBJECTSNVPROC)wglGetProcAddress("wglDXLockObjectsNV");
    wglDXUnlockObjectsNV = (PFNWGLDXUNLOCKOBJECTSNVPROC)wglGetProcAddress("wglDXUnlockObjectsNV");
    wglDXCloseDeviceNV = (PFNWGLDXCLOSEDEVICENVPROC)wglGetProcAddress("wglDXCloseDeviceNV");

    if (!wglDXOpenDeviceNV || !wglDXRegisterObjectNV || !wglDXUnlockObjectsNV)
    {
        xplayer_log_warn("WGL_NV_DX_interop2 extension not supported");
        return false;
    }

    _d3d_device = device;
    _d3d_device->GetImmediateContext(&_d3d_ctx);

    _d3d_handle = wglDXOpenDeviceNV(_d3d_device);
    if (nullptr == _d3d_handle)
    {
        xplayer_log_warn("wglDXOpenDeviceNV failed");
        return false;
    }

    return true;
}

bool CXPlayerRendererVideo::reopenDX11Texture(int width, int height)
{
    // 如果纹理已存在且尺寸匹配，直接返回
    if (nullptr != _d3d_share_texture)
    {
        D3D11_TEXTURE2D_DESC desc{};
        _d3d_share_texture->GetDesc(&desc);
        if (desc.Width == width && desc.Height == height)
            return true;

        // 尺寸变化，释放旧资源
        _d3d_share_texture->Release();
        _d3d_share_texture = nullptr;
        if (_d3d_texture)
        {
            _gl->glDeleteTextures(1, &_d3d_texture);
            _d3d_texture = 0;
        }
    }

    // 创建带有 SHARED 标志的 NV12 纹理
    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = width;
    desc.Height = height;
    desc.MipLevels = 1;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_NV12;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    desc.MiscFlags = D3D11_RESOURCE_MISC_SHARED; // 关键标志

    if (FAILED(_d3d_device->CreateTexture2D(&desc, nullptr, &_d3d_share_texture)))
    {
        xplayer_log_warn("Failed to create shared texture");
        return false;
    }

    return true;
}
