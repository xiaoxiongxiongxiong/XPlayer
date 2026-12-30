#ifndef __XPLAYER_RENDERER_VIDEO_OPENGL_H__
#define __XPLAYER_RENDERER_VIDEO_OPENGL_H__

#include "glad/glad.h"
#include "xplayer_renderer_video.h"
#include <thread>
#include <condition_variable>
#include <unordered_map>
#include "GL/wglext.h"
#include "xplayer_queue.h"

typedef enum _XPLAYER_RENDERER_STATE
{
    XPLAYER_RENDERER_IDLE,
    XPLAYER_RENDERER_READY,
    XPLAYER_RENDERER_RUN,
    XPLAYER_RENDERER_FAIL,
    XPLAYER_RENDERER_SUCC
} XPLAYER_RENDERER_STATE;

typedef struct _xplayer_renderer_plane_t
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
} xplayer_renderer_plane_t;

typedef struct _xplayer_renderer_policy_t
{
    int plane_cnt = 0;
    std::string fs_path;
    std::string color_space_uniform;
    std::vector<xplayer_renderer_plane_t> planes;
} xplayer_renderer_policy_t;

class CXPlayerRendererVideoOpenGL : public ICXPlayerRendererVideo
{
public:
	CXPlayerRendererVideoOpenGL();
	~CXPlayerRendererVideoOpenGL() override;

    // 初始化
    bool initialize(void * hwnd, int width, int height, const xplayer_renderer_video_param_t & rvp) override;

    // 释放资源
    void shutdown() override;

    // 渲染
    bool render(const std::shared_ptr<AVFrame> & frm, const std::string & str = "") override;

    // 改变窗口
    void resize(int width, int height) override;

    // 清理
    void clear() override;

    // 支持的像素格式
    void supportPixelFormats(std::vector<AVPixelFormat> & formats) override;

    // 类型
    XPLAYER_VIDEO_RENDERER_TYPE getType() const override;

private:
    // 初始化策略
    void initPolicies();

    bool initSurface();
    void deinitSurface();

    // 初始化wgl
    bool initWGL();
    // 反初始化
    void deinitWGL();

    bool initShader(AVPixelFormat format);
    void deinitShader();

    void getVertices(double angle, std::vector<float>& elems);
    void initVertices();
    void deinitVertices();

    // 开始
    bool startup();
    // 清理
    void cleanup();

    // 渲染帧
    void renderFrame(const std::shared_ptr<AVFrame> & frm);

    // 渲染线程
    void renderThr();

private:
    // 策略
    std::unordered_map<AVPixelFormat, xplayer_renderer_policy_t> _policies;

    // 状态
    std::atomic<XPLAYER_RENDERER_STATE> _state = { XPLAYER_RENDERER_IDLE };

    PFNWGLCREATECONTEXTATTRIBSARBPROC wglCreateContextAttribsARB = nullptr;

    HDC _hdc = nullptr;
    HGLRC _hglrc = nullptr;

    std::thread _thr;
    std::mutex _mtx;
    std::condition_variable _cond;
    std::atomic_bool _is_running = { false };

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

    // 帧队列
    CXPlayerQueue<std::pair<std::shared_ptr<AVFrame>, std::string>> _frms;
    // 丢弃帧个数
    std::atomic_int64_t _drop_frms_cnt = { 0 };
};

#endif
