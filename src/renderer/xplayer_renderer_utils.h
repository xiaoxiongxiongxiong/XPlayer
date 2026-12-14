#ifndef __XPLAYER_RENDERER_UTILS_H__
#define __XPLAYER_RENDERER_UTILS_H__

#include <string>
#include <vector>
#include <map>

namespace xgl {

GLuint compileShader(GLenum type, const std::string & path);

GLuint linkProgram(GLuint vs, GLuint fs, const std::map<GLuint, std::string> & attribs);

bool initTextures(std::vector<GLuint> & textures, int cnt);

void deinitTextures(std::vector<GLuint> & textures);

}

#endif
