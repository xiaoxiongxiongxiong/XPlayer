#ifndef __XPLAYER_VIDEO_RENDERER_OPENGL_H__
#define __XPLAYER_VIDEO_RENDERER_OPENGL_H__

#include <string>
#include <vector>
#include <unordered_map>
#include <QOpenGLFunctions_3_0>
#include <d3d11.h>
#include <wingdi.h>
#include "GL/wglext.h"

#include "xplayer_definitions.h"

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
    CXPlayerRendererVideo(QOpenGLFunctions_3_0 * gl);
	~CXPlayerRendererVideo() = default;

    // 初始化
    bool init(AVPixelFormat format);
    // 销毁
    void deinit();

    // 渲染
    bool render(const std::shared_ptr<AVFrame> & frm);

    bool renderHardwareFrame(ID3D11Device * device, const std::shared_ptr<AVFrame> & frm);

    // 支持的像素格式
    void supportedPixelFormat(std::vector<AVPixelFormat> & formats);

private:
    void initPolicies();

    bool initShader(AVPixelFormat format);
    void deinitShader();

    void initVertices();
    void deinitVertices();

    bool initDX11Interface();

    bool openDX11Device(ID3D11Device * device);

    bool reopenDX11Texture(int width, int height);

private:
    QOpenGLFunctions_3_0 * _gl = nullptr;

    std::unordered_map<AVPixelFormat, xplayer_policy_t> _policies;

    // D3D11 相关
    ID3D11Device * _d3d_device = nullptr;
    ID3D11DeviceContext * _d3d_ctx = nullptr;
    ID3D11Texture2D * _d3d_share_texture = nullptr; // 中转共享纹理

    // WGL Interop 相关
    HANDLE _d3d_handle = nullptr;
    GLuint _d3d_texture = 0;

    // WGL 函数指针
    PFNWGLDXOPENDEVICENVPROC wglDXOpenDeviceNV = nullptr;
    PFNWGLDXREGISTEROBJECTNVPROC wglDXRegisterObjectNV = nullptr;
    PFNWGLDXSETRESOURCESHAREHANDLENVPROC wglDXSetResourceShareHandleNV = nullptr;
    PFNWGLDXLOCKOBJECTSNVPROC wglDXLockObjectsNV = nullptr;
    PFNWGLDXUNLOCKOBJECTSNVPROC wglDXUnlockObjectsNV = nullptr;
    PFNWGLDXCLOSEDEVICENVPROC wglDXCloseDeviceNV = nullptr;

    // 图像
    std::vector<uint32_t> _textures;
    uint32_t _program = 0;
    uint32_t _vao = 0;
    uint32_t _vbo = 0;
    uint32_t _ebo = 0;
    int32_t _locs[3] = { -1 };

    uint32_t _vertex_loc = 0;
    uint32_t _texture_loc = 1;

    std::atomic_int _img_width = { 0 };
    std::atomic_int _img_height = { 0 };
    // 像素格式
    std::atomic<AVPixelFormat> _format = {};
};

#endif
