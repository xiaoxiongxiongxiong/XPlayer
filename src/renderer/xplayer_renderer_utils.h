#ifndef __XPLAYER_RENDERER_UTILS_H__
#define __XPLAYER_RENDERER_UTILS_H__

#include <QOpenGLFunctions_3_0>

namespace xgl {

GLuint compileShader(QOpenGLFunctions_3_0 * f, GLenum type, const std::string & path);

bool initShader(QOpenGLFunctions_3_0 * f, const std::string & path, GLuint vertex, GLuint & program);

bool initTextures(QOpenGLFunctions_3_0 * f, std::vector<GLuint> & textures, int cnt);
}

#endif
