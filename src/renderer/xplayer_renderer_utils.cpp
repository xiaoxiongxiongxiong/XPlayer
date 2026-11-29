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
        char buff[512] = {};
        f->glGetShaderInfoLog(shader, 512, nullptr, buff);
        xplayer_log_error("%s", buff);
        f->glDeleteShader(shader);
        shader = 0;
    }

    return shader;
}

bool initShader(QOpenGLFunctions_3_0 * f, const std::string & path, GLuint vertex, GLuint & program)
{
    return true;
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

}