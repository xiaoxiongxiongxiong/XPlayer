#include "xplayer_renderer_text.h"

#include <QOpenGLFunctions_3_0>
#include "SDL2/SDL_ttf.h"

#include "xplayer_log.h"
#include "xplayer_renderer_utils.h"

CXPlayerRendererText::CXPlayerRendererText(QOpenGLFunctions_3_0 * gl):
    _gl(gl)
{
}

bool CXPlayerRendererText::open(const std::string & path, int size)
{
    if (!initFont(path, size))
        return false;

    if (!initGL())
    {
        TTF_CloseFont(_ctx);
        _ctx = nullptr;
        return false;
    }

    return true;
}

void CXPlayerRendererText::close()
{
    if (nullptr == _gl)
    {
        xplayer_log_warn("OpenGL functions pointer is nullptr");
        return;
    }

    if (nullptr != _ctx)
    {
        TTF_CloseFont(_ctx);
        _ctx = nullptr;
    }

    if (0 != _program)
    {
        _gl->glDeleteProgram(_program);
        _program = 0;
    }

    std::vector<GLuint> textures = { _texture };
    xgl::deinitTextures(_gl, textures);

    deinitVertices();

    _path.clear();
    _size = 0;
}

bool CXPlayerRendererText::render(int width, int height, const std::string & str, const xplayer_color_t & color)
{
    if (str.empty() || nullptr == _ctx)
        return true;

    if (nullptr == _gl)
    {
        xplayer_log_warn("OpenGL functions pointer is nullptr");
        return false;
    }

    _gl->glUseProgram(_program);
    _gl->glActiveTexture(GL_TEXTURE3);
    _gl->glBindTexture(GL_TEXTURE_2D, _texture);
    _gl->glUniform1i(_loc_text, 3);
    const auto r = static_cast<float>(color.red) / 255.f;
    const auto g = static_cast<float>(color.green) / 255.f;
    const auto b = static_cast<float>(color.blue) / 255.f;
    const auto a = static_cast<float>(color.alpha) / 255.f;
    _gl->glUniform4f(_loc_color, r, g, b, a);

    _gl->glBindVertexArray(_vao);

    // 行距
    const float line_space = 12.0f;
    // 边距
    const float margin = 10.0f;
    const auto screen_ratio_x = 2.0f / static_cast<float>(width);
    const auto screen_ratio_y = 2.0f / static_cast<float>(height);
    float cur_height = margin;

    TTF_SetFontSize(_ctx, _size);

    SDL_Color font_color = { 0 };
    font_color.r = static_cast<uint8_t>(color.red);
    font_color.g = static_cast<uint8_t>(color.green);
    font_color.b = static_cast<uint8_t>(color.blue);
    font_color.a = static_cast<uint8_t>(color.alpha);

    std::string val;
    std::istringstream iss(str);
    while (getline(iss, val, '\n'))
    {
        if (val.empty())
            continue;

        SDL_Surface * surface = TTF_RenderUTF8_Blended(_ctx, val.c_str(), font_color);
        if (nullptr == surface)
        {
            xplayer_log_error("TTF_RenderUTF8_Blended error: %s", TTF_GetError());
            return false;
        }

        const auto sw = surface->w;
        const auto sh = surface->h;

        GLenum pixel_format;
        if (surface->format->Rmask == 0x000000ff)
            pixel_format = GL_RGBA;
        else
            pixel_format = GL_BGRA;

        _gl->glPixelStorei(GL_UNPACK_ALIGNMENT, 1); // 允许非4字节对齐
        _gl->glPixelStorei(GL_UNPACK_ROW_LENGTH, surface->pitch / 4); // 告诉 OpenGL 每行有多少像素

        _gl->glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, sw, sh, 0, pixel_format, GL_UNSIGNED_BYTE, surface->pixels);

        _gl->glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);

        SDL_FreeSurface(surface);

        // 左上坐标
        float x_start = -1.0f + margin * screen_ratio_x;
        float x_end = -1.0f + (margin + sw) * screen_ratio_x;
        float y_top = 1.0f - cur_height * screen_ratio_y;
        float y_bottom = 1.0f - (cur_height + sh) * screen_ratio_y;

        float vertices[] = {
            x_start, y_top,    0.0f, 0.0f, 0.0f, // 0: 左上
            x_end,   y_top,    0.0f, 1.0f, 0.0f, // 1: 右上
            x_end,   y_bottom, 0.0f, 1.0f, 1.0f, // 2: 右下
            x_start, y_bottom, 0.0f, 0.0f, 1.0f  // 3: 左下
        };

        _gl->glBindBuffer(GL_ARRAY_BUFFER, _vbo);
        // 使用 glBufferSubData 比 glBufferData 更安全，不需要重新分配内存
        _gl->glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(vertices), vertices);

        _gl->glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);

        cur_height += (line_space + sh);
    }

    _gl->glBindVertexArray(0);
    _gl->glUseProgram(0);

    return true;
}

bool CXPlayerRendererText::initFont(const std::string & path, int size)
{
    if (path.empty() || size < 1)
    {
        xplayer_log_warn("Font path or size is invalid");
        return false;
    }

    _ctx = TTF_OpenFont(path.c_str(), size);
    if (nullptr == _ctx)
    {
        xplayer_log_error("TTF_OpenFont error: %s", TTF_GetError());
        return false;
    }

    return true;
}

bool CXPlayerRendererText::initGL()
{
    if (nullptr == _gl)
    {
        xplayer_log_warn("OpenGL functions pointer is nullptr");
        return false;
    }

    // 顶点着色器
    GLuint vs = xgl::compileShader(_gl, GL_VERTEX_SHADER, "shaders/xplayer_common.vs");
    if (0 == vs)
    {
        xplayer_log_warn("Compile shader file 'shaders/xplayer_common.vs' failed");
        return false;
    }

    // 片段着色器
    GLuint fs = xgl::compileShader(_gl, GL_FRAGMENT_SHADER, "shaders/xplayer_text.fs");
    if (0 == fs)
    {
        xplayer_log_warn("Compile shader file 'shaders/xplayer_text.fs' failed");
        _gl->glDeleteShader(vs);
        return false;
    }

    _gl->glEnable(GL_BLEND);
    _gl->glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    std::map<GLuint, std::string> attribs = {
        { _vertex_loc,  "xplayer_Position" },
        { _texture_loc, "xplayer_TextureIn" }
    };
    _program = xgl::linkProgram(_gl, vs, fs, attribs);
    _gl->glDeleteShader(vs);
    _gl->glDeleteShader(fs);
    if (0 == _program)
    {
        xplayer_log_warn("Link text shader program failed");
        return false;
    }

    _loc_text = _gl->glGetUniformLocation(_program, "xplayer_TextureStr");
    _loc_color = _gl->glGetUniformLocation(_program, "xplayer_FontColor");

    std::vector<GLuint> textures;
    if (!xgl::initTextures(_gl, textures, 1))
    {
        xplayer_log_warn("Init font texture failed");
        _gl->glDeleteProgram(_program);
        _program = 0;
        return false;
    }
    _texture = textures[0];

    initVertices();

    return true;
}

void CXPlayerRendererText::initVertices()
{
    const uint indices[] =
    {
        0, 1, 3,
        1, 2, 3
    };

    // 字体
    _gl->glGenVertexArrays(1, &_vao);
    _gl->glGenBuffers(1, &_vbo);
    _gl->glGenBuffers(1, &_ebo);

    _gl->glBindVertexArray(_vao);

    _gl->glBindBuffer(GL_ARRAY_BUFFER, _vbo);
    _gl->glBufferData(GL_ARRAY_BUFFER, 4 * 5 * sizeof(float), nullptr, GL_STATIC_DRAW);

    _gl->glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, _ebo);
    _gl->glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);

    _gl->glVertexAttribPointer(_vertex_loc, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void *)0);
    _gl->glEnableVertexAttribArray(_vertex_loc);

    _gl->glVertexAttribPointer(_texture_loc, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void *)(3 * sizeof(float)));
    _gl->glEnableVertexAttribArray(_texture_loc);

    _gl->glBindVertexArray(0); // 解绑字体 VAO
}

void CXPlayerRendererText::deinitVertices()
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
