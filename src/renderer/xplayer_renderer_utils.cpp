#include "xplayer_renderer_utils.h"
#include "xplayer_utils.h"
#include "xplayer_log.h"

namespace xgl {
GLuint compileShader(QOpenGLFunctions_3_0 * f, GLenum type, const std::string & path)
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
    auto shader = f->glCreateShader(type);
    f->glShaderSource(shader, 1, &src, nullptr);
    f->glCompileShader(shader);

    // 检查编译错误
    f->glGetShaderiv(shader, GL_COMPILE_STATUS, &status);
    if (GL_FALSE == status)
    {
        char msg[512] = {};
        f->glGetShaderInfoLog(shader, 512, nullptr, msg);
        xplayer_log_error("%s", msg);
        f->glDeleteShader(shader);
        shader = 0;
    }

    return shader;
}

GLuint linkProgram(QOpenGLFunctions_3_0 * f, GLuint vs, GLuint fs, const std::map<GLuint, std::string> & attribs)
{
    if (nullptr == f || 0 == vs || 0 == fs)
    {
        xplayer_log_warn("Invalid params");
        return 0;
    }

    // 链接着色器程序
    auto res = f->glCreateProgram();
    f->glAttachShader(res, vs);
    f->glAttachShader(res, fs);
    for (const auto & attrib : attribs)
    {
        f->glBindAttribLocation(res, attrib.first, attrib.second.c_str());
    }

    f->glLinkProgram(res);

    GLint status = 0;
    // 检查链接错误
    f->glGetProgramiv(res, GL_LINK_STATUS, &status);
    if (GL_FALSE == status)
    {
        GLint len = 0;
        f->glGetProgramiv(res, GL_INFO_LOG_LENGTH, &len);
        if (len > 1)
        {
            std::vector<char> buff(static_cast<size_t>(len), '\0');
            f->glGetProgramInfoLog(res, len, nullptr, buff.data());
            xplayer_log_error("linkProgram failed: %s", buff.data());
        }

        f->glDeleteProgram(res);
        return 0;
    }

    f->glDetachShader(res, vs);
    f->glDetachShader(res, fs);

    return res;
}

bool initTextures(QOpenGLFunctions_3_0 * f, std::vector<GLuint> & textures, int cnt)
{
    textures.resize(cnt);
    f->glGenTextures(cnt, textures.data());
    for (int i = 0; i < cnt; ++i)
    {
        f->glBindTexture(GL_TEXTURE_2D, textures[i]);
        f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        f->glBindTexture(GL_TEXTURE_2D, 0);
    }

    return true;
}

void deinitTextures(QOpenGLFunctions_3_0 * f, std::vector<GLuint> & textures)
{
    for (auto & val : textures)
    {
        f->glDeleteTextures(1, &val);
        val = 0;
    }
    textures.clear();
}

}