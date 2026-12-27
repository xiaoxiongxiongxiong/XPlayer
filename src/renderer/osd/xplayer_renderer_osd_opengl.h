#ifndef __XPLAYER_RENDERER_OSD_OPENGL_H__
#define __XPLAYER_RENDERER_OSD_OPENGL_H__

#include "xplayer_renderer_osd.h"

class CXPlayerRendererOsdOpenGL : public ICXPlayerRendererOsd
{
public:
	CXPlayerRendererOsdOpenGL();
	~CXPlayerRendererOsdOpenGL() override;

    bool initialize(const std::string & path, int size, void * data) override;

    // 释放
    void release() override;

    // 渲染
    bool render(int width, int height, const std::string & str) override;

private:
    bool initGL();

    void initVertices();
    void deinitVertices();

    void setColor(SDL_Color & c);

private:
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
