#include "xplayer_renderer_video.h"

#include "xplayer_config.h"
#include "xplayer_log.h"
#include "xplayer_renderer_osd.h"
#include "video/xplayer_renderer_video_opengl.h"
#include "video/xplayer_renderer_video_d3d11.h"

bool ICXPlayerRendererVideo::initOSD(ID3D11Device * device, ID3D11DeviceContext * ctx)
{
    auto path = CXPlayerConfig::uniqueInstance().get<xplayer_font_path_t>();
    auto size = CXPlayerConfig::uniqueInstance().get<xplayer_font_size_t>();
    struct xplayer_renderer_osd_d3d11_t
    {
        ID3D11Device * device;
        ID3D11DeviceContext * context;
    };

    xplayer_renderer_osd_d3d11_t tmp{};
    tmp.context = ctx;
    tmp.device = device;
    XPLAYER_OSD_RENDERER_TYPE type = XPLAYER_OSD_RENDERER_NONE;
    if (_type == XPLAYER_VIDEO_RENDERER_D3D11)
        type = XPLAYER_OSD_RENDERER_D3D11;
    else if (_type == XPLAYER_VIDEO_RENDERER_OPENGL)
        type = XPLAYER_OSD_RENDERER_OPENGL;
    _osd = CXPlayerRendererOsdFactory::create(type);
    if (!_osd->initialize(path, size, &tmp))
    {
        _osd.reset();
        _osd = nullptr;
        shutdown();
        return false;
    }
    return true;
}

void ICXPlayerRendererVideo::deinitOSD()
{
    if (!_osd)
        return;

    _osd->release();
    _osd.reset();
    _osd = nullptr;
}

std::unique_ptr<ICXPlayerRendererVideo> CXPlayerRendererVideoFactory::create(XPLAYER_VIDEO_RENDERER_TYPE type)
{
    if (XPLAYER_VIDEO_RENDERER_OPENGL == type)
        return std::make_unique<CXPlayerRendererVideoOpenGL>();

    if (XPLAYER_VIDEO_RENDERER_D3D11 == type)
        return std::make_unique<CXPlayerRendererVideoD3D11>();

    return nullptr;
}
