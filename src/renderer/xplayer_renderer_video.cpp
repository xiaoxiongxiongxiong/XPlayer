#include "xplayer_renderer_video.h"

#include <QOpenGLFunctions_3_0>

#include "xplayer_utils.h"
#include "xplayer_log.h"
#include "xplayer_renderer_utils.h"

CXPlayerRendererVideo::CXPlayerRendererVideo(QOpenGLFunctions_3_0 * gl):
    _gl(gl)
{
    initPolicies();
}

bool CXPlayerRendererVideo::init(XPLAYER_PIXEL_FORMAT_TYPE format)
{
    if (nullptr == _gl)
    {
        xplayer_log_warn("OpenGL functions pointer is nullptr");
        return false;
    }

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

    initVertices();

    return true;
}

void CXPlayerRendererVideo::deinit()
{
    if (nullptr == _gl)
    {
        xplayer_log_warn("OpenGL functions pointer is nullptr");
        return;
    }

    uninitShader();
    xgl::deinitTextures(_gl, _textures);
    uninitVertices();
}

bool CXPlayerRendererVideo::render(int width, int height, XPLAYER_PIXEL_FORMAT_TYPE format,
                                   uint8_t * data[8], int linesize[8])
{
    if (nullptr == _gl)
    {
        xplayer_log_warn("OpenGL functions pointer is nullptr");
        return false;
    }

    auto found = _policies.find(format);
    if (_policies.end() == found)
    {
        xplayer_log_warn("Unsupported pixel format: %d", format);
        return false;
    }

    const auto & pol = (*found).second;

    //const auto * pol = policy(frame._format);
    //if (nullptr == pol) { err = xpu_format_string("no policy fmt=%d", frame._format); return false; }

    //if (_cur_format != frame._format)
    //{
    //    if (_video_program) { glDeleteProgram(_video_program); _video_program = 0; }
    //    uninitTextures();
    //    std::vector<std::string> uniforms;
    //    for (auto & p : pol->planes) uniforms.push_back(p.uniform_name);
    //    if (!linkProgram(_common_vs, pol->fs_path, uniforms, _video_program, _locs, pol->plane_cnt, err))
    //        return false;
    //    _color_space_loc = pol->color_space_uniform.empty() ? -1
    //        : glGetUniformLocation(_video_program, pol->color_space_uniform.c_str());
    //    initTextures(pol->plane_cnt);
    //    _cur_format = frame._format;
    //}

    bool changed = false;
    if (_img_width.load() != width || _img_height.load() != height)
    {
        _img_width.store(width);
        _img_height.store(height);
        changed = true;
    }

    _gl->glDisable(GL_BLEND);
    _gl->glUseProgram(_program);
    for (int i = 0; i < pol.plane_cnt; ++i)
    {
        const auto & pl = pol.planes[i];
        const int uw = pl.upload_w(width);
        const int uh = pl.upload_h(height);
        _gl->glActiveTexture(GL_TEXTURE0 + i);
        _gl->glBindTexture(GL_TEXTURE_2D, _textures[i]);
        if (changed)
            _gl->glTexImage2D(GL_TEXTURE_2D, 0, pl.ifmt, uw, uh, 0, pl.fmt, GL_UNSIGNED_BYTE, data[i]);
        else
            _gl->glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, uw, uh, pl.fmt, GL_UNSIGNED_BYTE, data[i]);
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

void CXPlayerRendererVideo::supportedPixelFormat(std::vector<XPLAYER_PIXEL_FORMAT_TYPE> & formats)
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
    _policies[XPLAYER_PIXEL_FORMAT_YUV420P].plane_cnt = 3;
    _policies[XPLAYER_PIXEL_FORMAT_YUV420P].fs_path = "shaders/xplayer_yuv420p.fs";
    _policies[XPLAYER_PIXEL_FORMAT_YUV420P].color_space_uniform = "xplayer_ColorSpace";
    _policies[XPLAYER_PIXEL_FORMAT_YUV420P].planes = {
        { 1, 1, 1, 1, GL_RED, GL_RED, 1, "xplayer_TextureY" },
        { 2, 2, 2, 2, GL_RED, GL_RED, 1, "xplayer_TextureU" },
        { 2, 2, 2, 2, GL_RED, GL_RED, 1, "xplayer_TextureV" }
    };

    // P010
    _policies[XPLAYER_PIXEL_FORMAT_P010].plane_cnt = 2;
    _policies[XPLAYER_PIXEL_FORMAT_P010].fs_path = "shaders/xplayer_p010.fs";
    _policies[XPLAYER_PIXEL_FORMAT_P010].planes = {
        { 1, 1, 1, 1, GL_LUMINANCE_ALPHA, GL_LUMINANCE_ALPHA, 2, "xplayer_TextureY"  },
        { 2, 2, 2, 2, GL_RGBA,            GL_RGBA,            4, "xplayer_TextureUV" }
    };

    // NV12
    _policies[XPLAYER_PIXEL_FORMAT_NV12].plane_cnt = 2;
    _policies[XPLAYER_PIXEL_FORMAT_NV12].fs_path = "shaders/xplayer_nv12.fs";
    _policies[XPLAYER_PIXEL_FORMAT_NV12].planes = {
        { 1, 1, 1, 1, GL_RED, GL_RED, 1, "xplayer_TextureY"  },
        { 2, 2, 2, 2, GL_RG,  GL_RG,  2, "xplayer_TextureUV" }
    };

    // YUV420P10
    _policies[XPLAYER_PIXEL_FORMAT_YUV420P10].plane_cnt = 3;
    _policies[XPLAYER_PIXEL_FORMAT_YUV420P10].fs_path = "shaders/xplayer_yuv420p10.fs";
    _policies[XPLAYER_PIXEL_FORMAT_YUV420P10].planes = {
        { 1, 1, 1, 1, GL_RED, GL_RED, 2, "xplayer_TextureY" },
        { 2, 2, 2, 2, GL_RED, GL_RED, 2, "xplayer_TextureU" },
        { 2, 2, 2, 2, GL_RED, GL_RED, 2, "xplayer_TextureV" },
    };

    auto packed = [&](XPLAYER_PIXEL_FORMAT_TYPE f, const char * fs)
    {
        _policies[f].plane_cnt = 1;
        _policies[f].fs_path = fs;
        _policies[f].planes = {
            {1, 1, 1, 1, GL_RG, GL_RG, 2, "xplayer_Texture"}
        };
    };
    packed(XPLAYER_PIXEL_FORMAT_YUY2, "shaders/xplayer_yuy2.fs");
    packed(XPLAYER_PIXEL_FORMAT_UYVY, "shaders/xplayer_uyvy.fs");
    packed(XPLAYER_PIXEL_FORMAT_YVYU, "shaders/xplayer_yvyu.fs");
}

void CXPlayerRendererVideo::uninitShader()
{
    if (0 != _program)
    {
        _gl->glDeleteProgram(_program);
        _program = 0;
    }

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

void CXPlayerRendererVideo::uninitVertices()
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
