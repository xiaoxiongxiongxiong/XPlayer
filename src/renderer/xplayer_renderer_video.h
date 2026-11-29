#ifndef __XPLAYER_VIDEO_RENDERER_OPENGL_H__
#define __XPLAYER_VIDEO_RENDERER_OPENGL_H__

#include <string>
#include <vector>
#include <unordered_map>
#include <QOpenGLFunctions_3_0>
#include <QVector4D>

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

class CXPlayerRendererVideo : protected QOpenGLFunctions_3_0
{
public:
	CXPlayerRendererVideo() = default;
	~CXPlayerRendererVideo() = default;

    // 初始化
    bool init(XPLAYER_PIXEL_FORMAT_TYPE format);
    // 销毁
    void deinit();

    // 渲染
    bool render(
        int width, int height, XPLAYER_PIXEL_FORMAT_TYPE format,
        uint8_t * data[8], int linesize[8], const std::string & str = ""
    );

private:
    void initPolicies();

    GLuint compileShader(GLenum type, const std::string & path);

    bool initShader(const XPLAYER_PIXEL_FORMAT_TYPE & format);
    void uninitShader();

    bool initShader(const std::string & path, GLuint vertex, GLuint & program, const bool & flag = true);

    bool initTextures(const XPLAYER_PIXEL_FORMAT_TYPE & format, const bool & flag = false);
    void uninitTextures(const bool & flag = false);

    void initVertices();
    void uninitVertices();

private:
    std::unordered_map<XPLAYER_PIXEL_FORMAT_TYPE, xplayer_policy_t> _policies;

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
    std::atomic<XPLAYER_PIXEL_FORMAT_TYPE> _format = {};
};

#endif
