#ifndef __XPLAYER_RENDERER_TEXT_H__
#define __XPLAYER_RENDERER_TEXT_H__

#include "xplayer_definitions.h"

class QOpenGLFunctions_3_0;
typedef struct TTF_Font TTF_Font;

class CXPlayerRendererText
{
public:
	CXPlayerRendererText(QOpenGLFunctions_3_0 * gl);
	~CXPlayerRendererText() = default;

    // 打开
    bool open(const std::string & path, int size);
    // 关闭
    void close();

    // 渲染
    bool render(int width, int height, const std::string & str, const xplayer_color_t & color);

private:
    bool initFont(const std::string & path, int size);
    bool initGL();

    void initVertices();
    void deinitVertices();

private:
    QOpenGLFunctions_3_0 * _gl = nullptr;

    // 字体路径
    std::string _path;
    // 字体大小
    int _size = 24;
    // 字体颜色
    xplayer_color_t _color{};
    // 字体上下文
    TTF_Font * _ctx = nullptr;

    // 字体
    uint32_t _texture = 0;
    uint32_t _program = 0;
    uint32_t _vao = 0;
    uint32_t _vbo = 0;
    uint32_t _ebo = 0;

    int32_t _vertex_loc = 0;
    int32_t _texture_loc = 1;
    int32_t _loc_text = 0;
    int32_t _loc_color = 0;
};

#endif
