#ifndef __XPLAYER_RENDERER_TEXT_H__
#define __XPLAYER_RENDERER_TEXT_H__

#include "xplayer_definitions.h"
#include <QOpenGLFunctions_3_0>

typedef struct TTF_Font TTF_Font;

class CXPlayerRendererText : protected QOpenGLFunctions_3_0
{
public:
	CXPlayerRendererText() = default;
	~CXPlayerRendererText() = default;

    // 打开
    bool open(const std::string & path, int size);
    // 关闭
    void close();

    // 画
    bool draw(const std::string & str, const xplayer_color_t & color);

private:
    void initVertices();
    void deinitVertices();

private:
    // 字体路径
    std::string _path;
    // 字体大小
    int _size = 24;
    // 字体颜色
    xplayer_color_t _color{};
    // 字体上下文
    TTF_Font * _ctx = nullptr;

    // 字体
    GLuint _texture = 0;
    GLuint _program = 0;
    GLuint _vao = 0;
    GLuint _vbo = 0;
    GLuint _ebo = 0;

    GLuint _vertex_loc = 0;
    GLuint _texture_loc = 1;
};

#endif
