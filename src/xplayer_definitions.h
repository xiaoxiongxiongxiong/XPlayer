#ifndef __XPLAYER_DEFINITIONS_H__
#define __XPLAYER_DEFINITIONS_H__

#include <sstream>
extern "C" {
#include "libavutil/frame.h"
}

// 播放器状态
typedef enum _XPLAYER_STATE
{
    XPLAYER_STATE_NONE,
    XPLAYER_STATE_READY,      // 已就绪
    XPLAYER_STATE_PAUSE,      // 暂停
    XPLAYER_STATE_PLAYING,    // 播放中
    XPLAYER_STATE_OVER,       // 播放完成
    XPLAYER_STATE_ERROR,      // 播放出错
    XPLAYER_STATE_MAX
} XPLAYER_STATE;

// 解码器类型
typedef enum _XPLAYER_DECODER_TYPE
{
    XPLAYER_DECODER_NONE,
    XPLAYER_DECODER_SOFTWARE,
    XPLAYER_DECODER_HARDWARE,
    XPLAYER_DECODER_MAX
} XPLAYER_DECODER_TYPE;

// 视频渲染器类型
typedef enum _XPLAYER_VIDEO_RENDERER_TYPE
{
    XPLAYER_VIDEO_RENDERER_NONE,
    XPLAYER_VIDEO_RENDERER_OPENGL,  // OpenGL
    XPLAYER_VIDEO_RENDERER_D3D11,   // D3D11
    XPLAYER_VIDEO_RENDERER_MAX
} XPLAYER_VIDEO_RENDERER_TYPE;

// OSD渲染器类型
typedef enum _XPLAYER_OSD_RENDERER_TYPE
{
    XPLAYER_OSD_RENDERER_NONE,
    XPLAYER_OSD_RENDERER_OPENGL,  // OpenGL
    XPLAYER_OSD_RENDERER_D3D11,   // D3D11
    XPLAYER_OSD_RENDERER_MAX
} XPLAYER_OSD_RENDERER_TYPE;

// 播放记录模式
typedef enum _XPLAYER_RECORD_MODE
{
    XPLAYER_RECORD_NONE,
    XPLAYER_RECORD_VOD,    // 点播
    XPLAYER_RECORD_LIVE,   // 直播
    XPLAYER_RECORD_MAX
} XPLAYER_RECORD_MODE;

// 颜色
struct xplayer_color_t
{
    int red;
    int green;
    int blue;
    int alpha;
    xplayer_color_t() = default;
    explicit xplayer_color_t(const char * str)
    {
        char comma;
        std::istringstream iss(str);
        if (!(iss >> red >> comma >> green >> comma >> blue >> comma >> alpha))
        {
            red = 255;
            green = 0;
            blue = 0;
            alpha = 255;
        }
    }
};

typedef struct _xplayer_specs_t
{
    // 音频输出设备
    std::string audio_device;

    // 视频解码器类型
    XPLAYER_DECODER_TYPE video_decoder;

    // 视频渲染器类型
    XPLAYER_VIDEO_RENDERER_TYPE video_renderer;

    // 特有参数
    std::string specs;
    // 视频解码器特有参数
    std::string video_specs;
    // 音频解码器特有参数
    std::string audio_spces;
} xplayer_specs_t;

#endif
