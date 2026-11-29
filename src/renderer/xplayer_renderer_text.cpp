#include "xplayer_renderer_text.h"

#include <QOpenGLShaderProgram>
#include "SDL2/SDL_ttf.h"

#include "xplayer_log.h"

bool CXPlayerRendererText::open(const std::string & path, int size)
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

void CXPlayerRendererText::close()
{
    if (nullptr != _ctx)
    {
        TTF_CloseFont(_ctx);
        _ctx = nullptr;
    }

    _path.clear();
    _size = 0;
}

bool CXPlayerRendererText::draw(const std::string & str, const xplayer_color_t & color)
{
    if (str.empty() || nullptr == _ctx)
        return true;

    glUseProgram(_program);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, _texture);
    glUniform1i(glGetUniformLocation(_program, "xplayer_TextureStr"), 3);
    glUniform4f(glGetUniformLocation(_program, "xplayer_FontColor"), color.red, color.green, color.blue, color.alpha);

    glBindVertexArray(_vao);

    // 行距
    const float line_space = 12.0f;
    // 边距
    const float margin = 10.0f;
    const auto screen_ratio_x = 2.0f;// / static_cast<float>(this->width());
    const auto screen_ratio_y = 2.0f;// / static_cast<float>(this->height());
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

        const auto width = surface->w;
        const auto height = surface->h;

        glPixelStorei(GL_UNPACK_ALIGNMENT, 1); // 允许非4字节对齐
        glPixelStorei(GL_UNPACK_ROW_LENGTH, surface->pitch / 4); // 告诉 OpenGL 每行有多少像素

        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_BGRA, GL_UNSIGNED_BYTE, surface->pixels);

        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);

        SDL_FreeSurface(surface);

        // 左上坐标
        float x_start = -1.0f + margin * screen_ratio_x;
        float x_end = -1.0f + (margin + width) * screen_ratio_x;
        float y_top = 1.0f - cur_height * screen_ratio_y;
        float y_bottom = 1.0f - (cur_height + height) * screen_ratio_y;

        float vertices[] = {
            x_start, y_top,    0.0f, 0.0f, 0.0f, // 0: 左上
            x_end,   y_top,    0.0f, 1.0f, 0.0f, // 1: 右上
            x_end,   y_bottom, 0.0f, 1.0f, 1.0f, // 2: 右下
            x_start, y_bottom, 0.0f, 0.0f, 1.0f  // 3: 左下
        };

        // 5. 更新 VBO
        glBindBuffer(GL_ARRAY_BUFFER, _vbo);
        // 使用 glBufferSubData 比 glBufferData 更安全，不需要重新分配内存
        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(vertices), vertices);

        glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);

        cur_height += (line_space + height);
    }

    glBindVertexArray(0);
    glUseProgram(0);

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
