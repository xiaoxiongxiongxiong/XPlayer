#include "xplayer_renderer_osd.h"

#include "SDL2/SDL_ttf.h"

#include "xplayer_config.h"
#include "xplayer_log.h"

#include "osd/xplayer_renderer_osd_d3d11.h"
#include "osd/xplayer_renderer_osd_opengl.h"

bool ICXPlayerRendererOsd::initFont(const std::string & path, int size)
{
    if (path.empty() || size < 1)
    {
        xplayer_log_warn("Font path or size is invalid");
        return false;
    }

    _font = TTF_OpenFont(path.c_str(), size);
    if (nullptr == _font)
    {
        xplayer_log_error("TTF_OpenFont error: %s", TTF_GetError());
        return false;
    }

    return true;
}

void ICXPlayerRendererOsd::deinitFont()
{
    if (nullptr != _font)
    {
        TTF_CloseFont(_font);
        _font = nullptr;
    }
}

void ICXPlayerRendererOsd::setColor(SDL_Color & c)
{
    auto color = CXPlayerConfig::uniqueInstance().get<xplayer_font_color_t>();

    c.r = static_cast<uint8_t>(color.red);
    c.g = static_cast<uint8_t>(color.green);
    c.b = static_cast<uint8_t>(color.blue);
    c.a = static_cast<uint8_t>(static_cast<float>(color.alpha) * 2.55f);
}

int ICXPlayerRendererOsd::calcPos(int width, int height, int sw, int sh, int cur_height, std::vector<float> & vertices)
{
    if (width != _width || height != _height)
    {
        _ratio_x = 2.0f / static_cast<float>(width);
        _ratio_y = 2.0f / static_cast<float>(height);
        _width = width;
        _height = height;
    }

    float x_start = -1.0f + _margin * _ratio_x;
    float x_end = -1.0f + (_margin + static_cast<float>(sw)) * _ratio_x;
    float y_top = 1.0f - static_cast<float>(cur_height) * _ratio_y;
    float y_bottom = 1.0f - static_cast<float>(cur_height + sh) * _ratio_y;

    if (XPLAYER_OSD_RENDERER_OPENGL == _type)
    {
        vertices = {
            x_start, y_top,    0.0f, 0.0f, 0.0f, // 0: 左上
            x_end,   y_top,    0.0f, 1.0f, 0.0f, // 1: 右上
            x_end,   y_bottom, 0.0f, 1.0f, 1.0f, // 2: 右下
            x_start, y_bottom, 0.0f, 0.0f, 1.0f  // 3: 左下
        };
    }
    else if (XPLAYER_OSD_RENDERER_D3D11 == _type)
    {
        vertices = {
           x_start, y_top,    0.0f, 0.0f,
           x_end,   y_top,    1.0f, 0.0f,
           x_end,   y_bottom, 1.0f, 1.0f,
           x_start, y_bottom, 0.0f, 1.0f
        };
    }

    return (cur_height + _space + sh);
}

std::unique_ptr<ICXPlayerRendererOsd> CXPlayerRendererOsdFactory::create(XPLAYER_OSD_RENDERER_TYPE type)
{
    if (XPLAYER_OSD_RENDERER_OPENGL == type)
        return std::make_unique<CXPlayerRendererOsdOpenGL>();

    if (XPLAYER_OSD_RENDERER_D3D11 == type)
        return std::make_unique<CXPlayerRendererOsdD3D11>();

    return nullptr;
}
