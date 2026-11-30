#ifndef __XPLAYER_RENDERER_UTILS_H__
#define __XPLAYER_RENDERER_UTILS_H__

#include <QOpenGLFunctions_3_0>

namespace xgl {

GLuint compileShader(QOpenGLFunctions_3_0 * f, GLenum type, const std::string & path);

GLuint linkProgram(QOpenGLFunctions_3_0 * f, GLuint vs, GLuint fs, const std::map<GLuint, std::string> & attribs);

bool initTextures(QOpenGLFunctions_3_0 * f, std::vector<GLuint> & textures, int cnt);

void deinitTextures(QOpenGLFunctions_3_0 * f, std::vector<GLuint> & textures);

}

#endif
