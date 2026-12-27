#include "glad/glad.h"
#include "xplayer_renderer_osd_opengl.h"

#include "SDL2/SDL_ttf.h"

#include "xplayer_config.h"
#include "xplayer_log.h"
#include "xplayer_renderer_utils.h"

CXPlayerRendererOsdOpenGL::CXPlayerRendererOsdOpenGL()
{
    _type = XPLAYER_OSD_RENDERER_OPENGL;
}

CXPlayerRendererOsdOpenGL::~CXPlayerRendererOsdOpenGL() = default;

bool CXPlayerRendererOsdOpenGL::initialize(const std::string & path, int size, void * data)
{
    if (!ICXPlayerRendererOsd::initFont(path, size))
    {
        xplayer_log_warn("initFont failed");
        return false;
    }

    if (!initGL())
    {
        ICXPlayerRendererOsd::deinitFont();
        xplayer_log_warn("initGL failed");
        return false;
    }

    return true;
}

void CXPlayerRendererOsdOpenGL::release()
{
    ICXPlayerRendererOsd::deinitFont();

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

bool CXPlayerRendererOsdOpenGL::render(int width, int height, const std::string & str)
{
    if (str.empty() || nullptr == _font)
        return true;

    SDL_Color font_color = { 0 };
    glUseProgram(_program);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, _texture);
    glUniform1i(_loc_text, 3);
    setColor(font_color);

    glBindVertexArray(_vao);

    TTF_SetFontSize(_font, CXPlayerConfig::uniqueInstance().get<xplayer_font_size_t>());

    int cur_height = 10;
    std::string val;
    std::istringstream iss(str);

    while (getline(iss, val, '\n'))
    {
        if (val.empty())
            continue;

        SDL_Surface * surface = TTF_RenderUTF8_Blended(_font, val.c_str(), font_color);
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
        glPixelStorei(GL_UNPACK_ROW_LENGTH, surface->pitch / 4);

        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, sw, sh, 0, pixel_format, GL_UNSIGNED_BYTE, surface->pixels);

        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);

        SDL_FreeSurface(surface);

        std::vector<float> vertices;
        cur_height = calcPos(width, height, surface->w, surface->h, cur_height, vertices);

        glBindBuffer(GL_ARRAY_BUFFER, _vbo);
        glBufferSubData(GL_ARRAY_BUFFER, 0, vertices.size() * sizeof(float), vertices.data());

        glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
    }

    glBindVertexArray(0);
    glUseProgram(0);

    return true;
}

bool CXPlayerRendererOsdOpenGL::initGL()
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

void CXPlayerRendererOsdOpenGL::initVertices()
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

void CXPlayerRendererOsdOpenGL::deinitVertices()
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

void CXPlayerRendererOsdOpenGL::setColor(SDL_Color & c)
{
    ICXPlayerRendererOsd::setColor(c);

    const auto r = static_cast<float>(c.r) / 255.f;
    const auto g = static_cast<float>(c.g) / 255.f;
    const auto b = static_cast<float>(c.b) / 255.f;
    const auto a = static_cast<float>(c.a) / 255.f;
    glUniform4f(_loc_color, r, g, b, a);
}
