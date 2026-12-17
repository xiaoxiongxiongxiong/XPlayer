#ifndef __XPLAYER_RENDERER_TEXT_H__
#define __XPLAYER_RENDERER_TEXT_H__

#include "xplayer_definitions.h"

typedef struct TTF_Font TTF_Font;
typedef struct SDL_Color SDL_Color;

class CXPlayerRendererText
{
public:
	CXPlayerRendererText();
	~CXPlayerRendererText();

    // 打开
    bool open();
    // 关闭
    void close();

    // 渲染
    bool render(int width, int height, const std::string & str);

private:
    bool initFont(const std::string & path, int size);
    bool initGL();

    void initVertices();
    void deinitVertices();

    void setColor(SDL_Color & c);

private:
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
