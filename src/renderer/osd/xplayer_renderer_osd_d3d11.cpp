#include "xplayer_renderer_osd_d3d11.h"
#include <d3dcompiler.h>

#include <SDL2/SDL_ttf.h>
#include <SDL2/SDL_surface.h>

#include "xplayer_log.h"

struct xplayer_renderer_osd_d3d11_t
{
    ID3D11Device * device;
    ID3D11DeviceContext * context;
};

CXPlayerRendererOsdD3D11::CXPlayerRendererOsdD3D11()
{
    _type = XPLAYER_OSD_RENDERER_D3D11;
}

CXPlayerRendererOsdD3D11::~CXPlayerRendererOsdD3D11()
{
    release();
}

bool CXPlayerRendererOsdD3D11::initialize(const std::string & path, int size, void * data)
{
    if (!ICXPlayerRendererOsd::initFont(path, size))
    {
        xplayer_log_warn("initFont failed");
        return false;
    }

    auto * ptr = reinterpret_cast<xplayer_renderer_osd_d3d11_t *>(data);
    if (nullptr == ptr)
    {
        xplayer_log_warn("Input param is invalid");
        return false;
    }
    _device = ptr->device;
    _context = ptr->context;

    if (!createShaders())
    {
        release();
        return false;
    }

    if (!createPipelineStates())
    {
        release();
        return false;
    }

    if (!createBuffers())
    {
        release();
        return false;
    }

    return true;
}

void CXPlayerRendererOsdD3D11::release()
{
    ICXPlayerRendererOsd::deinitFont();

    if (_context)
    {
        _context->ClearState();
    }

    _srv.Reset();

    _vertex_shader.Reset();
    _pixel_shader.Reset();
    _layout.Reset();
    _vertex_buffer.Reset();
    _index_buffer.Reset();
    _texture.Reset();

    _blend_state.Reset();
    _rasterizer_state.Reset();
    _sampler_state.Reset();
    _depth_stencil_state.Reset();

    if (_context)
    {
        _context->Flush();
        _context.Reset();
    }

    _device.Reset();
}

bool CXPlayerRendererOsdD3D11::render(int width, int height, const std::string & str)
{
    if (nullptr == _device || nullptr == _font)
    {
        xplayer_log_warn("Not initialize yet");
        return false;
    }

    if (str.empty()) 
        return true;

    // 设置全局管线状态 (隔离外部状态污染)
    _context->VSSetShader(_vertex_shader.Get(), nullptr, 0);
    _context->PSSetShader(_pixel_shader.Get(), nullptr, 0);
    _context->IASetInputLayout(_layout.Get());
    _context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    float blend_factor[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
    _context->OMSetBlendState(_blend_state.Get(), blend_factor, 0xFFFFFFFF);
    _context->OMSetDepthStencilState(_depth_stencil_state.Get(), 0);
    _context->RSSetState(_rasterizer_state.Get());
    _context->PSSetSamplers(0, 1, _sampler_state.GetAddressOf());

    // 绑定动态顶点缓冲
    UINT stride = sizeof(float) * 4;
    UINT offset = 0;
    _context->IASetVertexBuffers(0, 1, _vertex_buffer.GetAddressOf(), &stride, &offset);
    _context->IASetIndexBuffer(_index_buffer.Get(), DXGI_FORMAT_R32_UINT, 0);

    int cur_height = 10;
    std::string val;
    std::istringstream iss(str);

    while (getline(iss, val, '\n'))
    {
        if (val.empty()) continue;

        // 设置颜色并渲染到 SDL_Surface
        SDL_Color font_color = { };
        ICXPlayerRendererOsd::setColor(font_color);
        SDL_Surface * surface = TTF_RenderUTF8_Blended(_font, val.c_str(), font_color);
        if (!surface) continue;

        // 确保纹理尺寸足够 (这里简单处理，如果文字变长则重建纹理)
        if (!createTexture(surface->w, surface->h))
        {
            SDL_FreeSurface(surface);
            return false;
        }

        // 上传纹理数据 (处理 Pitch 对齐问题)
        D3D11_BOX box = { 0, 0, 0, surface->w, surface->h, 1 };
        _context->UpdateSubresource(_texture.Get(), 0, &box, surface->pixels, surface->pitch, 0);

        // 绑定刚更新的纹理 SRV
        _context->PSSetShaderResources(0, 1, _srv.GetAddressOf());

        std::vector<float> vertices;
        cur_height = calcPos(width, height, surface->w, surface->h, cur_height, vertices);

        // 映射并更新动态顶点缓冲
        D3D11_MAPPED_SUBRESOURCE src{};
        if (SUCCEEDED(_context->Map(_vertex_buffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &src)))
        {
            memcpy(src.pData, vertices.data(), vertices.size() * sizeof(float));
            _context->Unmap(_vertex_buffer.Get(), 0);
            _context->DrawIndexed(6, 0, 0);
        }

        SDL_FreeSurface(surface);
    }

    // 清理绑定，防止资源泄漏或后续管线冲突
    ID3D11ShaderResourceView * nullSRV[1] = { nullptr };
    _context->PSSetShaderResources(0, 1, nullSRV);

    return true;
}

bool CXPlayerRendererOsdD3D11::createShaders()
{
    Microsoft::WRL::ComPtr<ID3DBlob> vs, ps, err;

    if (FAILED(D3DCompileFromFile(L"shaders/xplayer_osd.hlsl", nullptr, nullptr, "VSMain", "vs_4_0", 0, 0, &vs, &err)))
    {
        if (err) xplayer_log_error("D3DCompileFromFile failed, err: %s", (char *)err->GetBufferPointer());
        return false;
    }

    if (FAILED(D3DCompileFromFile(L"shaders/xplayer_osd.hlsl", nullptr, nullptr, "PSMain", "ps_4_0", 0, 0, &ps, &err)))
    {
        if (err) xplayer_log_error("D3DCompileFromFile failed, err: %s", (char *)err->GetBufferPointer());
        return false;
    }

    // 编译顶点着色器
    if (FAILED(_device->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(), nullptr, &_vertex_shader)))
    {
        xplayer_log_error("CreateVertexShader failed");
        return false;
    }

    // 编译像素着色器
    if (FAILED(_device->CreatePixelShader(ps->GetBufferPointer(), ps->GetBufferSize(), nullptr, &_pixel_shader)))
    {
        xplayer_log_error("CreatePixelShader failed");
        return false;
    }

    // 创建 InputLayout
    D3D11_INPUT_ELEMENT_DESC layout[] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0,  D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 8,  D3D11_INPUT_PER_VERTEX_DATA, 0 },
    };
    if (FAILED(_device->CreateInputLayout(layout, 2, vs->GetBufferPointer(), vs->GetBufferSize(), &_layout)))
    {
        xplayer_log_error("CreateInputLayout failed");
        return false;
    }

    return true;
}

bool CXPlayerRendererOsdD3D11::createBuffers()
{
    D3D11_BUFFER_DESC vbd = {};
    vbd.Usage = D3D11_USAGE_DYNAMIC;
    vbd.ByteWidth = sizeof(float) * 16 * 10;
    vbd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    vbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(_device->CreateBuffer(&vbd, nullptr, &_vertex_buffer)))
    {
        xplayer_log_error("Create vertex buffer failed");
        return false;
    }

    // 四边形由两个三角形组成：(0,1,2) 和 (0,2,3)
    UINT indices[] = { 0, 1, 2, 0, 2, 3 };

    D3D11_BUFFER_DESC ibd = {};
    ibd.Usage = D3D11_USAGE_DEFAULT;
    ibd.ByteWidth = sizeof(indices);
    ibd.BindFlags = D3D11_BIND_INDEX_BUFFER;

    D3D11_SUBRESOURCE_DATA initData = {};
    initData.pSysMem = indices;

    if (FAILED(_device->CreateBuffer(&ibd, &initData, &_index_buffer)))
    {
        xplayer_log_error("Create index buffer failed");
        return false;
    }

    return true;
}

bool CXPlayerRendererOsdD3D11::createPipelineStates()
{
    // 混合状态 (标准 Alpha 混合)
    D3D11_BLEND_DESC blend_desc = {};
    blend_desc.RenderTarget[0].BlendEnable = TRUE;
    blend_desc.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
    blend_desc.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    blend_desc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    blend_desc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    blend_desc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO;
    blend_desc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    blend_desc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    if (FAILED(_device->CreateBlendState(&blend_desc, &_blend_state)))
    {
        xplayer_log_error("CreateBlendState failed");
        return false;
    }

    // 深度模板状态 (禁用深度测试，防止被视频帧深度剔除)
    D3D11_DEPTH_STENCIL_DESC stencil_desc = {};
    stencil_desc.DepthEnable = FALSE;
    stencil_desc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    stencil_desc.DepthFunc = D3D11_COMPARISON_ALWAYS;
    if (FAILED(_device->CreateDepthStencilState(&stencil_desc, &_depth_stencil_state)))
    {
        xplayer_log_error("CreateDepthStencilState failed");
        return false;
    }

    // 光栅化状态 (关闭背面剔除，防止顶点绕序问题)
    D3D11_RASTERIZER_DESC rasterizer_desc = {};
    rasterizer_desc.FillMode = D3D11_FILL_SOLID;
    rasterizer_desc.CullMode = D3D11_CULL_NONE;
    rasterizer_desc.ScissorEnable = FALSE;
    if (FAILED(_device->CreateRasterizerState(&rasterizer_desc, &_rasterizer_state)))
    {
        xplayer_log_error("CreateRasterizerState failed");
        return false;
    }

    // 采样器状态 (线性过滤，边缘钳位)
    D3D11_SAMPLER_DESC sampler_desc = {};
    sampler_desc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sampler_desc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampler_desc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampler_desc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampler_desc.ComparisonFunc = D3D11_COMPARISON_NEVER;
    if (FAILED(_device->CreateSamplerState(&sampler_desc, &_sampler_state))) 
    {
        xplayer_log_error("CreateSamplerState failed");
        return false;
    }

    return true;
}

bool CXPlayerRendererOsdD3D11::createTexture(int width, int height)
{
    if (_texture && width == _tex_width && height == _tex_height)
        return true;

    _texture.Reset();
    _srv.Reset();

    D3D11_TEXTURE2D_DESC td = {};
    td.Width = width;
    td.Height = height;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_B8G8R8A8_UNORM; // 匹配 SDL_Surface 的常见格式
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;

    if (FAILED(_device->CreateTexture2D(&td, nullptr, &_texture)))
    {
        xplayer_log_error("CreateTexture2D failed");
        return false;
    }

    if (FAILED(_device->CreateShaderResourceView(_texture.Get(), nullptr, &_srv)))
    {
        xplayer_log_error("CreateShaderResourceView failed");
        return false;
    }

    _tex_width = width;
    _tex_height = height;
    return true;
}
