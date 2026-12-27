#ifndef __XPLAYER_RENDERER_OSD_D3D11_H__
#define __XPLAYER_RENDERER_OSD_D3D11_H__

#include <d3d11.h>
#include <dxgi1_2.h>
#include <wrl/client.h> // 使用 Microsoft::WRL::ComPtr 管理生命周期

#include "xplayer_renderer_osd.h"

class CXPlayerRendererOsdD3D11 : public ICXPlayerRendererOsd
{
public:
    CXPlayerRendererOsdD3D11();
    ~CXPlayerRendererOsdD3D11() override;

    // 初始化
    bool initialize(const std::string & path, int size, void * data) override;

    // 释放
    void release() override;

    // 渲染
    bool render(int width, int height, const std::string & str) override;

private:
    bool createShaders();
    bool createBuffers();
    bool createPipelineStates();
    bool createTexture(int width, int height);

private:
    Microsoft::WRL::ComPtr<ID3D11Device> _device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> _context;

    // Shaders & Layout
    Microsoft::WRL::ComPtr<ID3D11VertexShader> _vertex_shader;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> _pixel_shader;
    Microsoft::WRL::ComPtr<ID3D11InputLayout> _layout;

    // Resources
    Microsoft::WRL::ComPtr<ID3D11Buffer> _vertex_buffer;
    Microsoft::WRL::ComPtr<ID3D11Buffer> _index_buffer;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> _texture;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> _srv;

    // States
    Microsoft::WRL::ComPtr<ID3D11BlendState> _blend_state;
    Microsoft::WRL::ComPtr<ID3D11RasterizerState> _rasterizer_state;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> _sampler_state;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> _depth_stencil_state;

    // 记录当前纹理尺寸，避免频繁重建
    int _tex_width = 0;
    int _tex_height = 0;
};

#endif
