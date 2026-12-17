#include "glad/glad.h"
#include "xplayer_renderer_utils.h"
#include "xplayer_utils.h"
#include "xplayer_log.h"

namespace xgl {
GLuint compileShader(GLenum type, const std::string & path)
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
        char msg[512] = {};
        glGetShaderInfoLog(shader, 512, nullptr, msg);
        xplayer_log_error("%s", msg);
        glDeleteShader(shader);
        shader = 0;
    }

    return shader;
}

GLuint linkProgram(GLuint vs, GLuint fs, const std::map<GLuint, std::string> & attribs)
{
    if (0 == vs || 0 == fs)
    {
        xplayer_log_warn("Invalid params");
        return 0;
    }

    // 链接着色器程序
    auto res = glCreateProgram();
    glAttachShader(res, vs);
    glAttachShader(res, fs);
    for (const auto & attrib : attribs)
    {
        glBindAttribLocation(res, attrib.first, attrib.second.c_str());
    }

    glLinkProgram(res);

    GLint status = 0;
    // 检查链接错误
    glGetProgramiv(res, GL_LINK_STATUS, &status);
    if (GL_FALSE == status)
    {
        GLint len = 0;
        glGetProgramiv(res, GL_INFO_LOG_LENGTH, &len);
        if (len > 1)
        {
            std::vector<char> buff(static_cast<size_t>(len), '\0');
            glGetProgramInfoLog(res, len, nullptr, buff.data());
            xplayer_log_error("linkProgram failed: %s", buff.data());
        }

        glDeleteProgram(res);
        return 0;
    }

    glDetachShader(res, vs);
    glDetachShader(res, fs);

    return res;
}

bool initTextures(std::vector<GLuint> & textures, int cnt)
{
    textures.resize(cnt);
    glGenTextures(cnt, textures.data());
    for (int i = 0; i < cnt; ++i)
    {
        glBindTexture(GL_TEXTURE_2D, textures[i]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glBindTexture(GL_TEXTURE_2D, 0);
    }

    return true;
}

void deinitTextures(std::vector<GLuint> & textures)
{
    for (auto & val : textures)
    {
        glDeleteTextures(1, &val);
        val = 0;
    }
    textures.clear();
}

}