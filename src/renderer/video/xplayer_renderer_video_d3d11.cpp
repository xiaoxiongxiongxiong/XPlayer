#include "xplayer_renderer_video_d3d11.h"

extern "C" {
#include "libavutil/hwcontext.h"
}

#include "xplayer_log.h"
#include "xplayer_renderer_osd.h"

CXPlayerRendererVideoD3D11::CXPlayerRendererVideoD3D11()
{
    _type = XPLAYER_VIDEO_RENDERER_D3D11;
}

CXPlayerRendererVideoD3D11::~CXPlayerRendererVideoD3D11()
{
    shutdown();
}

bool CXPlayerRendererVideoD3D11::initialize(void * hwnd, int width, int height, const xplayer_renderer_video_param_t & rvp)
{
    if (nullptr == hwnd || width <= 0 || height <= 0 || nullptr == rvp.data)
    {
        xplayer_log_warn("Input param is invalid");
        return false;
    }

    _device = reinterpret_cast<ID3D11Device *>(rvp.data);
    _hwnd = reinterpret_cast<HWND>(hwnd);
    _width.store(width);
    _height.store(height);
    _angle = rvp.rotation;

    _device->GetImmediateContext(&_ctx);

    Microsoft::WRL::ComPtr<IDXGIDevice> dxgi_device;
    Microsoft::WRL::ComPtr<IDXGIAdapter> dxgi_adapter;
    Microsoft::WRL::ComPtr<IDXGIFactory2> dxgi_factory;

    if (FAILED(_device->QueryInterface(__uuidof(IDXGIDevice), (void **)dxgi_device.GetAddressOf())))
    {
        xplayer_log_error("Failed to get IDXGIDevice");
        return false;
    }

    if (FAILED(dxgi_device->GetAdapter(dxgi_adapter.GetAddressOf())))
    {
        xplayer_log_error("Failed to get IDXGIAdapter");
        return false;
    }

    if (FAILED(dxgi_adapter->GetParent(__uuidof(IDXGIFactory2), (void **)dxgi_factory.GetAddressOf())))
    {
        xplayer_log_error("Failed to get IDXGIFactory2");
        return false;
    }

    DXGI_SWAP_CHAIN_DESC1 desc = {};
    desc.Width = width;
    desc.Height = height;
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount = 2;
    desc.Scaling = DXGI_SCALING_STRETCH;
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    desc.AlphaMode = DXGI_ALPHA_MODE_IGNORE;

    HRESULT hr = dxgi_factory->CreateSwapChainForHwnd(
        _device.Get(), _hwnd, &desc, nullptr, nullptr, _swap_chain.GetAddressOf());
    if (FAILED(hr))
    {
        xplayer_log_error("CreateSwapChainForHwnd failed: 0x%x", hr);
        return false;
    }

    if (-90 == rvp.rotation || 270 == rvp.rotation)
        _swap_chain->SetRotation(DXGI_MODE_ROTATION_ROTATE270);
    else if (90 == rvp.rotation)
        _swap_chain->SetRotation(DXGI_MODE_ROTATION_ROTATE90);
    else if (180 == rvp.rotation)
        _swap_chain->SetRotation(DXGI_MODE_ROTATION_ROTATE180);

    if (!initRenderTargetView())
    {
        xplayer_log_warn("initRenderTargetView failed");
        shutdown();
        return false;
    }

    if (!initShaders())
    {
        xplayer_log_warn("initShaders failed");
        shutdown();
        return false;
    }

    if (!initOSD(_device.Get(), _ctx.Get()))
    {
        xplayer_log_warn("initOSD failed");
        shutdown();
        return false;
    }

    return true;
}

void CXPlayerRendererVideoD3D11::shutdown()
{
    deinitOSD();

    if (_ctx)
    {
        _ctx->ClearState();
    }

    _view.Reset();
    _srv_y.Reset();
    _srv_uv.Reset();

    _vertex_shader.Reset();
    _pixel_shader.Reset();
    _tex.Reset();
    _sampler.Reset();
    _swap_chain.Reset();

    if (_ctx)
    {
        _ctx->Flush();
        _ctx.Reset();
    }

    _device.Reset();
}

bool CXPlayerRendererVideoD3D11::render(const std::shared_ptr<AVFrame> & frm, const std::string & str)
{
    if (!frm || frm->format != AV_PIX_FMT_D3D11)
    {
        xplayer_log_warn("Unsupported pixel format: %d", (frm ? frm->format : -1));
        return false;
    }

    if (!_device || !_ctx || !_swap_chain || !_view)
    {
        xplayer_log_warn("Renderer not initialized");
        return false;
    }

    ID3D11Texture2D * tex = reinterpret_cast<ID3D11Texture2D *>(frm->data[0]);
    UINT tex_index = static_cast<UINT>(reinterpret_cast<uintptr_t>(frm->data[1]));

    D3D11_TEXTURE2D_DESC desc = {};
    tex->GetDesc(&desc);

    if (!createRenderResourceView(frm, desc.Width, desc.Height))
    {
        xplayer_log_warn("createRenderResourceView failed");
        return false;
    }

    // 拷贝数据 (从 OPAQUE 到 NV12)
    D3D11_BOX box = {};
    box.right = desc.Width;
    box.bottom = desc.Height;
    box.back = 1;

    // 拷贝 Y 平面
    _ctx->CopySubresourceRegion(
        _tex.Get(),
        D3D11CalcSubresource(0, 0, 1),
        0, 0, 0,
        tex,
        D3D11CalcSubresource(0, tex_index, desc.MipLevels),
        &box
    );

    // 拷贝 UV 平面
    _ctx->CopySubresourceRegion(
        _tex.Get(),
        D3D11CalcSubresource(0, 1, 1),
        0, 0, 0,
        tex,
        D3D11CalcSubresource(0, tex_index, desc.MipLevels),
        &box
    );

    // 设置 Render Target
    _ctx->OMSetRenderTargets(1, _view.GetAddressOf(), nullptr);

    // 清除背景
    float color[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    _ctx->ClearRenderTargetView(_view.Get(), color);

    // 设置 Viewport (确保尺寸正确)
    serViewPort(_width.load(), _height.load());

    // 设置 Shader 和资源
    _ctx->VSSetShader(_vertex_shader.Get(), nullptr, 0);
    _ctx->PSSetShader(_pixel_shader.Get(), nullptr, 0);

    ID3D11ShaderResourceView * srvs[2] = { _srv_y.Get(), _srv_uv.Get() };
    _ctx->PSSetShaderResources(0, 2, srvs);
    _ctx->PSSetSamplers(0, 1, _sampler.GetAddressOf());

    _ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    _ctx->Draw(3, 0);

    if (_osd)
        _osd->render(_width.load(), _height.load(), str);

    // 5. 呈现
    _swap_chain->Present(1, 0);

    return true;
}

void CXPlayerRendererVideoD3D11::resize(int width, int height)
{
    if (width <= 0 || height <= 0)
        return;

    // 必须先解绑 RTV 才能 ResizeBuffers
    _ctx->OMSetRenderTargets(0, nullptr, nullptr);
    _view.Reset();

    HRESULT hr = _swap_chain->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, 0);
    if (FAILED(hr))
    {
        xplayer_log_error("ResizeBuffers failed");
        return;
    }

    _width.store(width);
    _height.store(height);
    initRenderTargetView(); // 重新创建 RTV 和 Viewport
}

void CXPlayerRendererVideoD3D11::clear()
{
    if (_ctx && _view)
    {
        float color[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        _ctx->ClearRenderTargetView(_view.Get(), color);
        _swap_chain->Present(0, 0);
    }
}

void CXPlayerRendererVideoD3D11::supportPixelFormats(std::vector<AVPixelFormat> & formats)
{
    formats = { AV_PIX_FMT_D3D11 };
}

XPLAYER_VIDEO_RENDERER_TYPE CXPlayerRendererVideoD3D11::getType() const
{
    return _type;
}

void CXPlayerRendererVideoD3D11::serViewPort(int width, int height)
{
    // 设置 Viewport
    D3D11_VIEWPORT vp = {};
    vp.Width = static_cast<float>(width);
    vp.Height = static_cast<float>(height);
    vp.MinDepth = 0.0f;
    vp.MaxDepth = 1.0f;
    _ctx->RSSetViewports(1, &vp);
}

bool CXPlayerRendererVideoD3D11::initShaders()
{
    Microsoft::WRL::ComPtr<ID3DBlob> vs, ps, err;

    HRESULT hr = D3DCompileFromFile(L"shaders/xplayer_nv12.hlsl", nullptr, nullptr,
                                    "VSMain", "vs_4_0", 0, 0, vs.GetAddressOf(), err.GetAddressOf());
    if (FAILED(hr))
    {
        if (err) xplayer_log_error("VS Compile Error: %s", (char *)err->GetBufferPointer());
        return false;
    }

    // 编译 Pixel Shader，入口点严格指定为 "PSMain"
    hr = D3DCompileFromFile(L"shaders/xplayer_nv12.hlsl", nullptr, nullptr,
                            "PSMain", "ps_4_0", 0, 0, ps.GetAddressOf(), err.GetAddressOf());
    if (FAILED(hr))
    {
        if (err) xplayer_log_error("PS Compile Error: %s", (char *)err->GetBufferPointer());
        return false;
    }

    hr = _device->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(), nullptr, _vertex_shader.GetAddressOf());
    if (FAILED(hr))
    {
        xplayer_log_error("CreateVertexShader failed");
        return false;
    }

    hr = _device->CreatePixelShader(ps->GetBufferPointer(), ps->GetBufferSize(), nullptr, _pixel_shader.GetAddressOf());
    if (FAILED(hr))
    {
        xplayer_log_error("CreatePixelShader failed");
        return false;
    }

    // 创建采样器
    D3D11_SAMPLER_DESC desc = {};
    desc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    desc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    desc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    desc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    desc.ComparisonFunc = D3D11_COMPARISON_NEVER;
    desc.MinLOD = 0;
    desc.MaxLOD = D3D11_FLOAT32_MAX;
    hr = _device->CreateSamplerState(&desc, &_sampler);
    if (FAILED(hr))
    {
        xplayer_log_error("CreateSamplerState failed");
        return false;
    }

    return true;
}

bool CXPlayerRendererVideoD3D11::initRenderTargetView()
{
    Microsoft::WRL::ComPtr<ID3D11Texture2D> tex;
    if (FAILED(_swap_chain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void **)tex.GetAddressOf())))
    {
        xplayer_log_error("Failed to get ID3D11Texture2D");
        return false;
    }

    if (FAILED(_device->CreateRenderTargetView(tex.Get(), nullptr, _view.GetAddressOf())))
    {
        xplayer_log_error("CreateRenderTargetView failed");
        return false;
    }

    serViewPort(_width.load(), _height.load());

    return true;
}

bool CXPlayerRendererVideoD3D11::createRenderResourceView(const std::shared_ptr<AVFrame> & frm, UINT width, UINT height)
{
    if (_tex)
        return true;

    auto * ctx = reinterpret_cast<AVHWFramesContext *>(frm->hw_frames_ctx->data);
    bool is_nv12 = ctx->sw_format == AV_PIX_FMT_NV12;

    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = width;
    desc.Height = height;
    desc.MipLevels = 1;
    desc.ArraySize = 2;  // Y plane + UV plane
    desc.Format = is_nv12 ? DXGI_FORMAT_NV12 : DXGI_FORMAT_P010;
    desc.SampleDesc.Count = 1;
    desc.SampleDesc.Quality = 0;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    desc.CPUAccessFlags = 0;
    desc.MiscFlags = 0;

    HRESULT hr = _device->CreateTexture2D(&desc, nullptr, _tex.GetAddressOf());
    if (FAILED(hr))
    {
        xplayer_log_error("CreateTexture2D failed: %08x (format=%d, w=%u, h=%u)",
                          hr, (int)desc.Format, desc.Width, desc.Height);
        return false;
    }
    // 创建 SRV (Y 和 UV)
    // Y Plane SRV (Slice 0)
    D3D11_SHADER_RESOURCE_VIEW_DESC y_desc = {};
    y_desc.Format = is_nv12 ? DXGI_FORMAT_R8_UNORM : DXGI_FORMAT_R16_UNORM;
    y_desc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DARRAY;
    y_desc.Texture2DArray.MostDetailedMip = 0;
    y_desc.Texture2DArray.MipLevels = 1;
    y_desc.Texture2DArray.FirstArraySlice = 0;
    y_desc.Texture2DArray.ArraySize = 1;

    hr = _device->CreateShaderResourceView(_tex.Get(), &y_desc, _srv_y.GetAddressOf());
    if (FAILED(hr))
    {
        xplayer_log_error("Create SRV Y failed: %08x", hr);
        return false;
    }

    // UV Plane SRV (Slice 1)
    D3D11_SHADER_RESOURCE_VIEW_DESC uv_desc = {};
    uv_desc.Format = is_nv12 ? DXGI_FORMAT_R8G8_UNORM : DXGI_FORMAT_R16G16_UNORM;
    uv_desc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DARRAY;
    uv_desc.Texture2DArray.MostDetailedMip = 0;
    uv_desc.Texture2DArray.MipLevels = 1;
    uv_desc.Texture2DArray.FirstArraySlice = 1;
    uv_desc.Texture2DArray.ArraySize = 1;

    hr = _device->CreateShaderResourceView(_tex.Get(), &uv_desc, _srv_uv.GetAddressOf());
    if (FAILED(hr))
    {
        xplayer_log_error("Create SRV UV failed: %08x", hr);
        return false;
    }

    return true;
}
