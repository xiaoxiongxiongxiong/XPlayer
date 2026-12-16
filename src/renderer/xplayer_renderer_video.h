#ifndef __XPLAYER_VIDEO_RENDERER_OPENGL_H__
#define __XPLAYER_VIDEO_RENDERER_OPENGL_H__

#include "glad/glad.h"
#include <windows.h>
#include <string>
#include <vector>
#include <atomic>
#include <thread>
#include <condition_variable>
#include <unordered_map>
#include <d3d11.h>
#include <wingdi.h>

#include "GL/wglext.h"

#include "xplayer_definitions.h"
#include "xplayer_queue.h"

class CXPlayerRendererText;

typedef struct _xplayer_plane_desc_t
{
    int wd = 1;   // 宽度分离
    int hd = 1;   // 高度分离
    int uwd = 1;  // 上传宽度
    int uhd = 1;  // 上传高度
    int fmt = 0;  // 上传格式
    int ifmt = 0; // internal格式
    int bytes_per_raw; // 每个数据字节数
    std::string uniform_name;
    int upload_w(int w) const { return w / uwd; }
    int upload_h(int h) const { return h / uhd; }
} xplayer_plane_desc_t;

typedef struct _xplayer_policy_t
{
    int plane_cnt = 0;
    std::string fs_path;
    std::string color_space_uniform;
    std::vector<xplayer_plane_desc_t> planes;
} xplayer_policy_t;

class CXPlayerRendererVideo
{
public:
    CXPlayerRendererVideo();
	~CXPlayerRendererVideo();

    // 初始化
    bool init(int width, int height, const void * data, ID3D11Device * device);
    // 销毁
    void deinit();

    // 渲染
    bool render(const std::shared_ptr<AVFrame> & frm, const std::string & str = "");

    // 重置窗口大小
    void resize(int width, int height);

    // 清空
    void clear();

    // 支持的像素格式
    void supportedPixelFormat(std::vector<AVPixelFormat> & formats);

private:
    // 初始化策略
    void initPolicies();

    // WGL 函数加载
    bool initWGLEntries();

    bool initShader(AVPixelFormat format);
    void deinitShader();

    void initVertices();
    void deinitVertices();

    bool openD3D11Device(ID3D11Device * device);
    void closeD3D11Device();

    bool reopenDX11Texture(int width, int height);
    void releaseVideoProcessor();
    void releaseDX11Texture();

    // 硬件帧拷贝辅助
    void releaseInterop();

    // 设置色彩空间
    void setColorSpace(const std::shared_ptr<AVFrame> & frm);

    // 软件渲染
    bool renderSoftwareFrame(const std::shared_ptr<AVFrame> & frm);
    // 硬件渲染
    bool renderHardwareFrame(const std::shared_ptr<AVFrame> & frm);

    // 初始化WGL
    bool initWGL();
    // 反初始化
    void deinitWGL();

    // 初始化wgl texture
    bool initWGLTexture();

    bool initSurface();
    void deinitSurface();

    // 开始
    bool startup(ID3D11Device * device);
    // 清理
    void cleanup();

    // 渲染线程
    void renderThr(ID3D11Device * device);

    static void * xglGetProcAddress(const char * name);

private:
    std::unordered_map<AVPixelFormat, xplayer_policy_t> _policies;

    ID3D11Device * _d3d11_device = nullptr;
    ID3D11DeviceContext * _d3d11_ctx = nullptr;

    // VideoProcessor（NV12 -> RGBA）
    ID3D11VideoDevice * _d3d11_video_device = nullptr;
    ID3D11VideoContext * _d3d11_video_ctx = nullptr;
    ID3D11VideoProcessorEnumerator * _vp_enum = nullptr;
    ID3D11VideoProcessor * _vp = nullptr;
    ID3D11VideoProcessorOutputView * _vp_output = nullptr;
    ID3D11VideoProcessorInputView * _vp_input = nullptr;   // 每帧重建，也可缓存

    ID3D11Texture2D * _d3d11_tex = nullptr;
    ID3D11RenderTargetView * _d3d11_rtv = nullptr;

    // WGL Interop（只有一张 RGBA 纹理）
    HANDLE _wgl_device = nullptr;
    HANDLE _wgl_handle = nullptr;
    GLuint _wgl_texture = 0;
    bool _interop_registered = false;

    // WGL 函数指针
    PFNWGLCREATECONTEXTATTRIBSARBPROC wglCreateContextAttribsARB = nullptr;
    PFNWGLDXOPENDEVICENVPROC wglDXOpenDeviceNV = nullptr;
    PFNWGLDXREGISTEROBJECTNVPROC wglDXRegisterObjectNV = nullptr;
    PFNWGLDXUNREGISTEROBJECTNVPROC wglDXUnregisterObjectNV = nullptr;
    PFNWGLDXSETRESOURCESHAREHANDLENVPROC wglDXSetResourceShareHandleNV = nullptr;
    PFNWGLDXLOCKOBJECTSNVPROC wglDXLockObjectsNV = nullptr;
    PFNWGLDXUNLOCKOBJECTSNVPROC wglDXUnlockObjectsNV = nullptr;
    PFNWGLDXCLOSEDEVICENVPROC wglDXCloseDeviceNV = nullptr;

    // 图像
    std::vector<GLuint> _textures;
    GLuint _program = 0;
    GLuint _vao = 0;
    GLuint _vbo = 0;
    GLuint _ebo = 0;
    GLint _locs[3] = { -1 };

    GLuint _vertex_loc = 0;
    GLuint _texture_loc = 1;

    std::atomic_int _img_width = { 0 };
    std::atomic_int _img_height = { 0 };
    // 像素格式
    std::atomic<AVPixelFormat> _format = {};

    enum AVColorSpace _color_space = AVCOL_SPC_UNSPECIFIED;
    enum AVColorRange _color_range = AVCOL_RANGE_UNSPECIFIED;

    std::thread _thr;
    std::mutex _mtx;
    std::condition_variable _cond;
    std::atomic_bool _is_running = { false };

    // 窗口宽度、高度
    std::atomic_int _wnd_width = { 0 };
    std::atomic_int _wnd_height = { 0 };
    std::atomic_bool _wnd_changed = { false };

    HWND _hwnd = nullptr;
    HDC _hdc = nullptr;
    HGLRC _hglrc = nullptr;
    CXPlayerQueue<std::pair<std::shared_ptr<AVFrame>, std::string>> _frms;
    // 丢弃帧个数
    std::atomic_int64_t _drop_frms_cnt = { 0 };

    // 字体渲染器
    std::unique_ptr<CXPlayerRendererText> _text_renderer;
};

#endif
