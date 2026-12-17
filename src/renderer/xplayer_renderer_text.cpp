#include "glad/glad.h"
#include "xplayer_renderer_text.h"

#include "SDL2/SDL_ttf.h"

#include "xplayer_config.h"
#include "xplayer_log.h"
#include "xplayer_renderer_utils.h"

CXPlayerRendererText::CXPlayerRendererText() = default;
CXPlayerRendererText::~CXPlayerRendererText() = default;

bool CXPlayerRendererText::open()
{
    auto path = CXPlayerConfig::uniqueInstance().get<xplayer_font_path_t>();
    auto size = CXPlayerConfig::uniqueInstance().get<xplayer_font_size_t>();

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
    if (nullptr != _ctx)
    {
        TTF_CloseFont(_ctx);
        _ctx = nullptr;
    }

    if (0 != _program)
    {
        glDeleteProgram(_program);
        _program = 0;
    }

    std::vector<GLuint> textures = { _texture };
    xgl::deinitTextures(textures);
    _texture = 0;

    deinitVertices();
}

bool CXPlayerRendererText::render(int width, int height, const std::string & str)
{
    if (str.empty() || nullptr == _ctx)
        return true;

    SDL_Color font_color = { 0 };
    glUseProgram(_program);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, _texture);
    glUniform1i(_loc_text, 3);
    setColor(font_color);

    glBindVertexArray(_vao);

    // 行距
    const float line_space = 12.0f;
    // 边距
    const float margin = 10.0f;
    const auto screen_ratio_x = 2.0f / static_cast<float>(width);
    const auto screen_ratio_y = 2.0f / static_cast<float>(height);
    float cur_height = margin;

    TTF_SetFontSize(_ctx, CXPlayerConfig::uniqueInstance().get<xplayer_font_size_t>());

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

        glPixelStorei(GL_UNPACK_ALIGNMENT, 1); // 允许非4字节对齐
        glPixelStorei(GL_UNPACK_ROW_LENGTH, surface->pitch / 4); // 告诉 OpenGL 每行有多少像素

        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, sw, sh, 0, pixel_format, GL_UNSIGNED_BYTE, surface->pixels);

        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);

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

        glBindBuffer(GL_ARRAY_BUFFER, _vbo);
        // 使用 glBufferSubData 比 glBufferData 更安全，不需要重新分配内存
        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(vertices), vertices);

        glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);

        cur_height += (line_space + sh);
    }

    glBindVertexArray(0);
    glUseProgram(0);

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
    // 顶点着色器
    GLuint vs = xgl::compileShader(GL_VERTEX_SHADER, "shaders/xplayer_common.vs");
    if (0 == vs)
    {
        xplayer_log_warn("Compile shader file 'shaders/xplayer_common.vs' failed");
        return false;
    }

    // 片段着色器
    GLuint fs = xgl::compileShader(GL_FRAGMENT_SHADER, "shaders/xplayer_text.fs");
    if (0 == fs)
    {
        xplayer_log_warn("Compile shader file 'shaders/xplayer_text.fs' failed");
        glDeleteShader(vs);
        return false;
    }

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    std::map<GLuint, std::string> attribs = {
        { _vertex_loc,  "xplayer_Position" },
        { _texture_loc, "xplayer_TextureIn" }
    };
    _program = xgl::linkProgram(vs, fs, attribs);
    glDeleteShader(vs);
    glDeleteShader(fs);
    if (0 == _program)
    {
        xplayer_log_warn("Link text shader program failed");
        return false;
    }

    _loc_text = glGetUniformLocation(_program, "xplayer_TextureStr");
    _loc_color = glGetUniformLocation(_program, "xplayer_FontColor");

    std::vector<GLuint> textures;
    if (!xgl::initTextures(textures, 1))
    {
        xplayer_log_warn("Init font texture failed");
        glDeleteProgram(_program);
        _program = 0;
        return false;
    }
    _texture = textures[0];

    initVertices();

    return true;
}

void CXPlayerRendererText::initVertices()
{
    const GLuint indices[] =
    {
        0, 1, 3,
        1, 2, 3
    };

    // 字体
    glGenVertexArrays(1, &_vao);
    glGenBuffers(1, &_vbo);
    glGenBuffers(1, &_ebo);

    glBindVertexArray(_vao);

    glBindBuffer(GL_ARRAY_BUFFER, _vbo);
    glBufferData(GL_ARRAY_BUFFER, 4 * 5 * sizeof(float), nullptr, GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, _ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);

    glVertexAttribPointer(_vertex_loc, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void *)0);
    glEnableVertexAttribArray(_vertex_loc);

    glVertexAttribPointer(_texture_loc, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void *)(3 * sizeof(float)));
    glEnableVertexAttribArray(_texture_loc);

    glBindVertexArray(0); // 解绑字体 VAO
}

void CXPlayerRendererText::deinitVertices()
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

void CXPlayerRendererText::setColor(SDL_Color & c)
{
    auto color = CXPlayerConfig::uniqueInstance().get<xplayer_font_color_t>();

    c.r = static_cast<uint8_t>(color.red);
    c.g = static_cast<uint8_t>(color.green);
    c.b = static_cast<uint8_t>(color.blue);
    c.a = static_cast<uint8_t>(color.alpha);

    const auto r = static_cast<float>(color.red) / 255.f;
    const auto g = static_cast<float>(color.green) / 255.f;
    const auto b = static_cast<float>(color.blue) / 255.f;
    const auto a = static_cast<float>(color.alpha) / 255.f;
    glUniform4f(_loc_color, r, g, b, a);
}
