#ifndef __XPLAYER_RENDERER_OSD_H__
#define __XPLAYER_RENDERER_OSD_H__

#include "xplayer_definitions.h"
#include <vector>

typedef struct TTF_Font TTF_Font;
typedef struct SDL_Color SDL_Color;

class ICXPlayerRendererOsd
{
public:
	virtual ~ICXPlayerRendererOsd() = default;

	// 初始化
	virtual bool initialize(const std::string & path, int size, void * data) = 0;

	// 释放
	virtual void release() = 0;

	// 渲染
	virtual bool render(int width, int height, const std::string & str) = 0;

protected:
	// 字体初始化
	bool initFont(const std::string & path, int size);
	// 销毁
	void deinitFont();

	// 设置颜色
	void setColor(SDL_Color & c);

	/*
	* @param width  屏幕宽度
	* @param height 屏幕高度
	* @param surface_height 渲染器高度
	* @param cur_height     当前高度
	* @param vertices 顶点坐标
	* @return 预期高度
	*/
	int calcPos(int width, int height, int sw, int sh, int cur_height, std::vector<float> & vertices);

protected:
	// 字体实例
	TTF_Font * _font = nullptr;

	// 渲染器类型
	XPLAYER_OSD_RENDERER_TYPE _type = XPLAYER_OSD_RENDERER_NONE;

private:
	int _width = 0;
	int _height = 0;
	float _ratio_x = 0.0f;
	float _ratio_y = 0.0f;
	float _margin = 10.0f;
	int _space = 12;
};

class CXPlayerRendererOsdFactory
{
public:
    static std::unique_ptr<ICXPlayerRendererOsd> create(XPLAYER_OSD_RENDERER_TYPE type);

};

#endif
