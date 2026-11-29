#include "xplayer_renderer_video.h"
#include "xplayer_utils.h"
#include "xplayer_log.h"

bool CXPlayerRendererVideo::init(XPLAYER_PIXEL_FORMAT_TYPE format)
{
    return true;
}

void CXPlayerRendererVideo::deinit()
{
}

bool CXPlayerRendererVideo::render(
    int width, int height, XPLAYER_PIXEL_FORMAT_TYPE format,
    uint8_t * data[8], int linesize[8], const std::string & str
)
{
    auto found = _policies.find(format);
    if (_policies.end() == found)
    {
        xplayer_log_warn("Unsupported format: %d", format);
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

    glDisable(GL_BLEND);
    glUseProgram(_program);
    for (int i = 0; i < pol.plane_cnt; ++i)
    {
        const auto & pl = pol.planes[i];
        const int uw = pl.upload_w(width);
        const int uh = pl.upload_h(height);
        glActiveTexture(GL_TEXTURE0 + i);
        glBindTexture(GL_TEXTURE_2D, _textures[i]);
        if (changed)
            glTexImage2D(GL_TEXTURE_2D, 0, pl.ifmt, uw, uh, 0, pl.fmt, GL_UNSIGNED_BYTE, data[i]);
        else
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, uw, uh, pl.fmt, GL_UNSIGNED_BYTE, data[i]);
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

void CXPlayerRendererVideo::initPolicies()
{
    // YUV420P
    _policies[XPLAYER_PIXEL_FORMAT_YUV420P].plane_cnt = 3;
    _policies[XPLAYER_PIXEL_FORMAT_YUV420P].fs_path = "shaders/xplayer_yuv420p.fs";
    _policies[XPLAYER_PIXEL_FORMAT_YUV420P].color_space_uniform = "xplayer_ColorSpace";
    _policies[XPLAYER_PIXEL_FORMAT_YUV420P].planes = {
        { 1, 1, 1, 1, 1, GL_RED, GL_RED, "xplayer_TextureY" },
        { 2, 2, 2, 2, 1, GL_RED, GL_RED, "xplayer_TextureU" },
        { 2, 2, 2, 2, 1, GL_RED, GL_RED, "xplayer_TextureV" }
    };

    // P010
    _policies[XPLAYER_PIXEL_FORMAT_P010].plane_cnt = 2;
    _policies[XPLAYER_PIXEL_FORMAT_P010].fs_path = "shaders/xplayer_p010.fs";
    _policies[XPLAYER_PIXEL_FORMAT_P010].planes = {
        { 1, 1, 1, 1, 2, GL_LUMINANCE_ALPHA, GL_LUMINANCE_ALPHA, "xplayer_TextureY"  },
        { 2, 2, 2, 2, 4, GL_RGBA,            GL_RGBA,            "xplayer_TextureUV" }
    };

    // NV12
    _policies[XPLAYER_PIXEL_FORMAT_NV12].plane_cnt = 2;
    _policies[XPLAYER_PIXEL_FORMAT_NV12].fs_path = "shaders/xplayer_nv12.fs";
    _policies[XPLAYER_PIXEL_FORMAT_NV12].planes = {
        { 1, 1, 1, 1, 1, GL_RED, GL_RED, "xplayer_TextureY"  },
        { 2, 2, 2, 2, 2, GL_RG,  GL_RG,  "xplayer_TextureUV" }
    };

    // YUV420P10
    _policies[XPLAYER_PIXEL_FORMAT_YUV420P10].plane_cnt = 3;
    _policies[XPLAYER_PIXEL_FORMAT_YUV420P10].fs_path = "shaders/xplayer_yuv420p10.fs";
    _policies[XPLAYER_PIXEL_FORMAT_YUV420P10].planes = {
        { 1, 1, 1, 1, 2, GL_RED, GL_RED, "xplayer_TextureY" },
        { 2, 2, 2, 2, 2, GL_RED, GL_RED, "xplayer_TextureU" },
        { 2, 2, 2, 2, 2, GL_RED, GL_RED, "xplayer_TextureV" },
    };

    auto packed = [&](XPLAYER_PIXEL_FORMAT_TYPE f, const char * fs)
    {
        _policies[f].plane_cnt = 1;
        _policies[f].fs_path = fs;
        _policies[f].planes = {
            {1, 1, 1, 1, 2, GL_RG, GL_RG, "xplayer_Texture"}
        };
    };
    packed(XPLAYER_PIXEL_FORMAT_YUY2, "shaders/xplayer_yuy2.fs");
    packed(XPLAYER_PIXEL_FORMAT_UYVY, "shaders/xplayer_uyvy.fs");
    packed(XPLAYER_PIXEL_FORMAT_YVYU, "shaders/xplayer_yvyu.fs");
}

GLuint CXPlayerRendererVideo::compileShader(GLenum type, const std::string & path)
{
    GLint status = 0;

    std::vector<char> buff;
    std::string err;
    if (!xpu_file2str(path, buff, err))
    {
        xplayer_log_error("%s", err.c_str());
        return 0;
    }
    buff.push_back('\0');

    const auto * src = buff.data();
    auto shader = glCreateShader(type);
    glShaderSource(shader, 1, &src, nullptr);
    glCompileShader(shader);

    // 检查编译错误
    glGetShaderiv(shader, GL_COMPILE_STATUS, &status);
    if (GL_FALSE == status)
    {
        char buff[512] = {};
        glGetShaderInfoLog(shader, 512, nullptr, buff);
        xplayer_log_error("%s", buff);
        glDeleteShader(shader);
        shader = 0;
    }

    return shader;
}

bool CXPlayerRendererVideo::initShader(const XPLAYER_PIXEL_FORMAT_TYPE & format)
{
    bool succ = false;
    // 顶点着色器
    GLuint vertex = compileShader(GL_VERTEX_SHADER, "shaders/xplayer_common.vs");
    if (0 == vertex)
        return false;

    switch (format)
    {
    case XPLAYER_PIXEL_FORMAT_YUV420P:
    {
        succ = initShader("shaders/xplayer_yuv420p.fs", vertex, _program);
        _locs[0] = glGetUniformLocation(_program, "xplayer_TextureY");
        _locs[1] = glGetUniformLocation(_program, "xplayer_TextureU");
        _locs[2] = glGetUniformLocation(_program, "xplayer_TextureV");
    }
    break;
    case XPLAYER_PIXEL_FORMAT_YUY2:
        succ = initShader("shaders/xplayer_yuy2.fs", vertex, _program);
        break;
    case XPLAYER_PIXEL_FORMAT_UYVY:
        succ = initShader("shaders/xplayer_uyvy.fs", vertex, _program);
        break;
    case XPLAYER_PIXEL_FORMAT_YVYU:
        succ = initShader("shaders/xplayer_yvyu.fs", vertex, _program);
        break;
    case XPLAYER_PIXEL_FORMAT_YUV420P10:
        succ = initShader("shaders/xplayer_yuv420p10.fs", vertex, _program);
        break;
    case XPLAYER_PIXEL_FORMAT_NV12:
    {
        succ = initShader("shaders/xplayer_nv12.fs", vertex, _program);
        _locs[0] = glGetUniformLocation(_program, "xplayer_TextureY");
        _locs[1] = glGetUniformLocation(_program, "xplayer_TextureUV");
    }
    break;
    case XPLAYER_PIXEL_FORMAT_NV21:
        succ = initShader("shaders/xplayer_nv21.fs", vertex, _program);
        break;
    case XPLAYER_PIXEL_FORMAT_P010:
    {
        succ = initShader("shaders/xplayer_p010.fs", vertex, _program);
        _locs[0] = glGetUniformLocation(_program, "xplayer_TextureY");
        _locs[1] = glGetUniformLocation(_program, "xplayer_TextureUV");
    }
    break;
    default:
        break;
    }

    glDeleteShader(vertex);

    return succ;
}

void CXPlayerRendererVideo::uninitShader()
{
    if (0 != _program)
    {
        glDeleteProgram(_program);
        _program = 0;
    }

    memset(_locs, -1, sizeof(_locs));
}

bool CXPlayerRendererVideo::initShader(const std::string & path, GLuint vertex, GLuint & program, const bool & flag)
{
    bool succ = false;
    GLint status = 0;

    // 片段着色器
    GLuint fragment = 0;

    // 创建片段着色器
    fragment = compileShader(GL_FRAGMENT_SHADER, path);
    if (0 == fragment)
        goto end;

    if (!flag)
    {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }

    // 链接着色器程序
    program = glCreateProgram();
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    if (flag)
    {
        glBindAttribLocation(program, _vertex_loc, "xplayer_Position");
        glBindAttribLocation(program, _texture_loc, "xplayer_TextureIn");
    }
    glLinkProgram(program);

    // 检查链接错误
    glGetProgramiv(program, GL_LINK_STATUS, &status);
    if (GL_FALSE == status)
    {
        char buff[512] = {};
        glGetProgramInfoLog(program, 512, nullptr, buff);
        xplayer_log_error("%s", buff);
        goto end;
    }

    succ = true;

end:
    if (0 != fragment)
    {
        glDeleteShader(fragment);
        fragment = 0;
    }
    if (0 != program && !succ)
    {
        glDeleteProgram(program);
        program = 0;
    }

    return succ;
}

bool CXPlayerRendererVideo::initTextures(const XPLAYER_PIXEL_FORMAT_TYPE & format, const bool & flag)
{
    auto found = _policies.find(format);
    if (_policies.end() == found)
    {
        xplayer_log_warn("Unsupported pixel format %d", format);
        return false;
    }

    int cnt = (*found).second.plane_cnt;
    _textures.resize(cnt);
    glGenTextures(cnt, _textures.data());
    for (int i = 0; i < cnt; ++i)
    {
        glBindTexture(GL_TEXTURE_2D, _textures[i]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glBindTexture(GL_TEXTURE_2D, 0);
    }

    return true;
}

void CXPlayerRendererVideo::uninitTextures(const bool & flag)
{
    for (auto & val : _textures)
    {
        glDeleteTextures(1, &val);
        val = 0;
    }
    _textures.clear();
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

void CXPlayerRendererVideo::uninitVertices()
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
