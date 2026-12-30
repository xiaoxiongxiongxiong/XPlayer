#ifndef __XPLAYER_RENDERER_VIDEO_D3D11_H__
#define __XPLAYER_RENDERER_VIDEO_D3D11_H__

#include "xplayer_renderer_video.h"
#include <d3d11.h>
#include <dxgi1_2.h>
#include <wrl/client.h>
#include <d3dcompiler.h>

class CXPlayerRendererVideoD3D11 : public ICXPlayerRendererVideo
{
public:
	CXPlayerRendererVideoD3D11();
	~CXPlayerRendererVideoD3D11() override;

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
    void serViewPort(int width, int height);
    bool initShaders();
    bool initRenderTargetView();
    bool createRenderResourceView(const std::shared_ptr<AVFrame> & frm, UINT width, UINT height);

private:
    // D3D11 核心组件
    Microsoft::WRL::ComPtr<ID3D11Device> _device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> _ctx;
    Microsoft::WRL::ComPtr<IDXGISwapChain1> _swap_chain; // 使用 Flip Model
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> _view;

    Microsoft::WRL::ComPtr<ID3D11Texture2D> _tex;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> _srv_y;    // Y 平面 SRV
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> _srv_uv;   // UV 平面 SRV

    // 渲染管线资源
    Microsoft::WRL::ComPtr<ID3D11VertexShader> _vertex_shader;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> _pixel_shader;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> _sampler;
};

#endif
