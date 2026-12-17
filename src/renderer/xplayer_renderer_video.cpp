#include "xplayer_renderer_video.h"

#include "xplayer_renderer_text.h"
#include "xplayer_renderer_video_opengl.h"
#include "xplayer_renderer_video_d3d11.h"

std::unique_ptr<ICXPlayerRendererVideo> CXPlayerRendererVideoFactory::create(XPLAYER_VIDEO_RENDERER_TYPE type)
{
    if (XPLAYER_VIDEO_RENDERER_OPENGL == type)
        return std::make_unique<CXPlayerRendererVideoOpenGL>();

    if (XPLAYER_VIDEO_RENDERER_D3D11 == type)
        return std::make_unique<CXPlayerRendererVideoD3D11>();

    return nullptr;
}
