#include "dx11_surface.hpp"
#include <d3dcompiler.h>
#include <algorithm>
#include <cmath>

namespace meter {
void log(const char*, ...);
namespace {
constexpr char shader[] = R"(
struct V { float4 position : SV_Position; float2 uv : TEXCOORD0; };
V vs(uint id : SV_VertexID) {
    V o; o.uv = float2((id << 1) & 2, id & 2);
    o.position = float4(o.uv * float2(2,-2) + float2(-1,1), 0, 1); return o;
}
Texture2D image : register(t0); SamplerState sampling : register(s0);
float4 ps(V input) : SV_Target { return image.Sample(sampling, input.uv); }
)";
}
HRESULT Dx11Surface::initialize(ID3D11Device* device, ID3D11Device** drawingDevice, ID3D11DeviceContext** drawingContext) {
    game=device;
    Ptr<ID3D11Device1> device1;
    HRESULT hr=game.As(&device1); if(FAILED(hr))return hr;
    Ptr<ID3D11DeviceContext> immediate;game->GetImmediateContext(&immediate);
    hr=immediate.As(&context);if(FAILED(hr))return hr;
    const auto level=game->GetFeatureLevel();
    const UINT flags=(game->GetCreationFlags()&D3D11_CREATE_DEVICE_SINGLETHREADED)?D3D11_1_CREATE_DEVICE_CONTEXT_STATE_SINGLETHREADED:0;
    hr=device1->CreateDeviceContextState(flags,&level,1,D3D11_SDK_VERSION,__uuidof(ID3D11Device),nullptr,&state);
    if(FAILED(hr))return hr;
    Ptr<IDXGIDevice> dxgi;hr=game.As(&dxgi);if(FAILED(hr))return hr;
    Ptr<IDXGIAdapter> adapter;hr=dxgi->GetAdapter(&adapter);if(FAILED(hr))return hr;
    hr=D3D11CreateDevice(adapter.Get(),D3D_DRIVER_TYPE_UNKNOWN,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,
        nullptr,0,D3D11_SDK_VERSION,&ui,nullptr,&uiContext);if(FAILED(hr))return hr;
    hr=createPipeline();if(FAILED(hr))return hr;
    hr=ui.CopyTo(drawingDevice);if(FAILED(hr))return hr;
    return uiContext.CopyTo(drawingContext);
}
HRESULT Dx11Surface::initialize12(ID3D12CommandQueue* gameQueue, ID3D11Device** drawingDevice, ID3D11DeviceContext** drawingContext) {
    dx12=true;queue=gameQueue;
    Ptr<ID3D12Device> device12;
    HRESULT hr=queue->GetDevice(IID_PPV_ARGS(&device12));if(FAILED(hr))return hr;
    IUnknown* queues[]={queue.Get()};
    hr=D3D11On12CreateDevice(device12.Get(),D3D11_CREATE_DEVICE_BGRA_SUPPORT,nullptr,0,queues,1,0,
        &ui,&uiContext,nullptr);if(FAILED(hr))return hr;
    hr=ui.As(&on12);if(FAILED(hr))return hr;
    // The private On12 device both draws and composites: no shared texture or state swap.
    game=ui;hr=uiContext.As(&context);if(FAILED(hr))return hr;
    hr=device12->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence));if(FAILED(hr))return hr;
    fenceEvent=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    if(!fenceEvent)return HRESULT_FROM_WIN32(GetLastError());
    hr=createPipeline();if(FAILED(hr))return hr;
    hr=ui.CopyTo(drawingDevice);if(FAILED(hr))return hr;
    return uiContext.CopyTo(drawingContext);
}
HRESULT Dx11Surface::createPipeline() {
    // Compile once at initialization, never from the frame path.
    Ptr<ID3DBlob> vs,ps,error;
    HRESULT hr=D3DCompile(shader,sizeof(shader)-1,nullptr,nullptr,nullptr,"vs","vs_4_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&vs,&error);
    if(FAILED(hr))return hr;
    hr=D3DCompile(shader,sizeof(shader)-1,nullptr,nullptr,nullptr,"ps","ps_4_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&ps,&error);
    if(FAILED(hr))return hr;
    hr=game->CreateVertexShader(vs->GetBufferPointer(),vs->GetBufferSize(),nullptr,&vertex);if(FAILED(hr))return hr;
    hr=game->CreatePixelShader(ps->GetBufferPointer(),ps->GetBufferSize(),nullptr,&pixel);if(FAILED(hr))return hr;
    D3D11_SAMPLER_DESC s{};s.Filter=D3D11_FILTER_MIN_MAG_MIP_POINT;s.AddressU=s.AddressV=s.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
    s.MaxLOD=D3D11_FLOAT32_MAX;hr=game->CreateSamplerState(&s,&sampler);if(FAILED(hr))return hr;
    D3D11_BLEND_DESC b{};auto& rt=b.RenderTarget[0];rt.BlendEnable=TRUE;
    rt.SrcBlend=D3D11_BLEND_ONE;rt.DestBlend=D3D11_BLEND_INV_SRC_ALPHA;rt.BlendOp=D3D11_BLEND_OP_ADD;
    rt.SrcBlendAlpha=D3D11_BLEND_ONE;rt.DestBlendAlpha=D3D11_BLEND_INV_SRC_ALPHA;rt.BlendOpAlpha=D3D11_BLEND_OP_ADD;
    rt.RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_ALL;hr=game->CreateBlendState(&b,&blend);if(FAILED(hr))return hr;
    D3D11_RASTERIZER_DESC r{};r.FillMode=D3D11_FILL_SOLID;r.CullMode=D3D11_CULL_NONE;r.DepthClipEnable=TRUE;r.ScissorEnable=TRUE;
    return game->CreateRasterizerState(&r,&raster);
}
HRESULT Dx11Surface::createTarget(IDXGISwapChain* chain,ID2D1DeviceContext* drawingContext,ID2D1Bitmap1** bitmap) {
    if(dx12)return createTarget12(chain,drawingContext,bitmap);
    Ptr<ID3D11Texture2D> back;HRESULT hr=chain->GetBuffer(0,IID_PPV_ARGS(&back));if(FAILED(hr))return hr;
    D3D11_TEXTURE2D_DESC d{};back->GetDesc(&d);width=d.Width;height=d.Height;
    hr=game->CreateRenderTargetView(back.Get(),nullptr,&target);if(FAILED(hr))return hr;
    d.MipLevels=1;d.ArraySize=1;d.Format=DXGI_FORMAT_B8G8R8A8_UNORM;d.SampleDesc={1,0};
    d.Usage=D3D11_USAGE_DEFAULT;d.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
    d.CPUAccessFlags=0;d.MiscFlags=D3D11_RESOURCE_MISC_SHARED_KEYEDMUTEX;
    hr=ui->CreateTexture2D(&d,nullptr,&texture);if(FAILED(hr))return hr;
    hr=texture.As(&producer);if(FAILED(hr))return hr;
    Ptr<IDXGIResource> resource;hr=texture.As(&resource);if(FAILED(hr))return hr;
    HANDLE handle=nullptr;hr=resource->GetSharedHandle(&handle);if(FAILED(hr))return hr;
    // A legacy DXGI shared handle is owned by the resource; do not CloseHandle.
    hr=game->OpenSharedResource(handle,IID_PPV_ARGS(&opened));if(FAILED(hr))return hr;
    hr=opened.As(&consumer);if(FAILED(hr))return hr;
    hr=game->CreateShaderResourceView(opened.Get(),nullptr,&view);if(FAILED(hr))return hr;
    Ptr<IDXGISurface> surface;hr=texture.As(&surface);if(FAILED(hr))return hr;
    const auto properties=D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET|D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        D2D1::PixelFormat(d.Format,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96);
    return drawingContext->CreateBitmapFromDxgiSurface(surface.Get(),&properties,bitmap);
}
HRESULT Dx11Surface::createTarget12(IDXGISwapChain* chain,ID2D1DeviceContext* drawingContext,ID2D1Bitmap1** bitmap) {
    if(lost)return E_FAIL;
    DXGI_SWAP_CHAIN_DESC desc{};HRESULT hr=chain->GetDesc(&desc);if(FAILED(hr))return hr;
    if(!desc.BufferCount || desc.BufferCount>maxBuffers)return E_INVALIDARG;
    hr=chain->QueryInterface(IID_PPV_ARGS(&chain3));if(FAILED(hr))return hr;
    for(UINT i=0;i<desc.BufferCount;++i) {
        Ptr<ID3D12Resource> back;hr=chain->GetBuffer(i,IID_PPV_ARGS(&back));if(FAILED(hr))return hr;
        if(!i) {const auto d=back->GetDesc();width=static_cast<UINT>(d.Width);height=d.Height;}
        D3D11_RESOURCE_FLAGS flags{};flags.BindFlags=D3D11_BIND_RENDER_TARGET;
        // Present has already returned the game's buffer to the PRESENT state.
        hr=on12->CreateWrappedResource(back.Get(),&flags,D3D12_RESOURCE_STATE_PRESENT,D3D12_RESOURCE_STATE_PRESENT,
            IID_PPV_ARGS(&wrapped[i]));if(FAILED(hr))return hr;
        hr=ui->CreateRenderTargetView(wrapped[i].Get(),nullptr,&targets[i]);if(FAILED(hr))return hr;
    }
    bufferCount=desc.BufferCount;
    D3D11_TEXTURE2D_DESC d{};d.Width=width;d.Height=height;d.MipLevels=1;d.ArraySize=1;
    d.Format=DXGI_FORMAT_B8G8R8A8_UNORM;d.SampleDesc={1,0};d.Usage=D3D11_USAGE_DEFAULT;
    d.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
    hr=ui->CreateTexture2D(&d,nullptr,&texture);if(FAILED(hr))return hr;
    hr=ui->CreateShaderResourceView(texture.Get(),nullptr,&view);if(FAILED(hr))return hr;
    uiContext->Flush();
    Ptr<IDXGISurface> surface;hr=texture.As(&surface);if(FAILED(hr))return hr;
    const auto properties=D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET|D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        D2D1::PixelFormat(d.Format,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96);
    return drawingContext->CreateBitmapFromDxgiSurface(surface.Get(),&properties,bitmap);
}
bool Dx11Surface::waitIdle() {
    if(!queue || !fence || !fenceEvent)return true;
    const auto value=++fenceValue;
    if(FAILED(queue->Signal(fence.Get(),value)))return false;
    if(fence->GetCompletedValue()>=value)return true;
    if(FAILED(fence->SetEventOnCompletion(value,fenceEvent)))return false;
    return WaitForSingleObject(fenceEvent,3000)==WAIT_OBJECT_0;
}
void Dx11Surface::releaseTarget() {
    if(dx12) {
        // ResizeBuffers needs every back-buffer reference gone, including On12's
        // deferred ones. Resize is not the frame path, so a bounded wait is acceptable.
        if(uiContext){uiContext->ClearState();uiContext->Flush();}
        if(!waitIdle()){lost=true;log("DX12 GPU wait failed before resize; panels disabled.");}
        for(auto& t:targets)t.Reset();
        for(auto& w:wrapped)w.Reset();
        view.Reset();texture.Reset();chain3.Reset();bufferCount=0;rasterReady=false;
        if(uiContext)uiContext->Flush();
        return;
    }
    if(owner==Owner::consumer)consumer->ReleaseSync(0);
    owner=Owner::producer;
    target.Reset();view.Reset();consumer.Reset();producer.Reset();opened.Reset();texture.Reset();rasterReady=false;
    if(uiContext)uiContext->Flush();
}
HRESULT Dx11Surface::begin() {
    if(dx12)return lost?E_FAIL:S_OK;
    if(owner==Owner::pendingConsumer)return S_FALSE;
    if(owner==Owner::consumer) {
        const HRESULT released=consumer->ReleaseSync(0);
        if(FAILED(released))return released;
        owner=Owner::producer;
    }
    const HRESULT hr=producer->AcquireSync(0,0);
    if(hr==WAIT_TIMEOUT)return S_FALSE;
    return hr==S_OK?S_OK:(FAILED(hr)?hr:E_FAIL);
}
HRESULT Dx11Surface::end(std::span<const D2D1_RECT_F> regions) {
    clipCount=0;
    for(const auto& r:regions) {
        clips[clipCount++]={std::max(0L,LONG(std::floor(r.left))),std::max(0L,LONG(std::floor(r.top))),
            std::min(LONG(width),LONG(std::ceil(r.right))),std::min(LONG(height),LONG(std::ceil(r.bottom)))};
    }
    rasterReady=true;++rasterizations;
    if(dx12)return composite(); // Same device and context: the composite follows the D2D work in order.
    uiContext->Flush();
    const HRESULT hr=producer->ReleaseSync(1);if(FAILED(hr))return hr;
    owner=Owner::pendingConsumer;
    return composite();
}
HRESULT Dx11Surface::reuse() {
    return rasterReady?composite():S_FALSE;
}
HRESULT Dx11Surface::composite() {
    if(dx12) {
        if(lost)return E_FAIL;
        if(!rasterReady || !chain3)return S_OK;
        const UINT index=chain3->GetCurrentBackBufferIndex();
        if(index>=bufferCount || !targets[index])return S_OK;
        ID3D11Resource* resource=wrapped[index].Get();
        on12->AcquireWrappedResources(&resource,1);
        draw(targets[index].Get());
        on12->ReleaseWrappedResources(&resource,1);
        // Submit to the game's queue before its Present is queued.
        uiContext->Flush();
        return S_OK;
    }
    if(owner==Owner::producer)return S_OK;
    if(owner==Owner::pendingConsumer) {
        const HRESULT hr=consumer->AcquireSync(1,0);
        if(hr==WAIT_TIMEOUT)return S_OK;
        if(hr!=S_OK)return FAILED(hr)?hr:E_FAIL;
        // Keep ownership while the cached image is current. begin() hands it back on an edit.
        owner=Owner::consumer;
    }
    return draw(target.Get());
}
HRESULT Dx11Surface::draw(ID3D11RenderTargetView* output) {
    Ptr<ID3DDeviceContextState> previous;
    if(state)context->SwapDeviceContextState(state.Get(),&previous);
    context->OMSetRenderTargets(1,&output,nullptr);
    context->OMSetBlendState(blend.Get(),nullptr,0xffffffff);
    context->RSSetState(raster.Get());
    const D3D11_VIEWPORT viewport{0,0,static_cast<float>(width),static_cast<float>(height),0,1};
    context->RSSetViewports(1,&viewport);
    context->IASetInputLayout(nullptr);context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->VSSetShader(vertex.Get(),nullptr,0);context->PSSetShader(pixel.Get(),nullptr,0);
    ID3D11ShaderResourceView* input=view.Get();context->PSSetShaderResources(0,1,&input);
    ID3D11SamplerState* sampling=sampler.Get();context->PSSetSamplers(0,1,&sampling);
    for(unsigned i=0;i<clipCount;++i) {
        context->RSSetScissorRects(1,&clips[i]);
        context->Draw(3,0);
    }
    // Our saved state must not retain resize-sensitive backbuffer references.
    input=nullptr;context->PSSetShaderResources(0,1,&input);context->OMSetRenderTargets(0,nullptr,nullptr);
    if(state)context->SwapDeviceContextState(previous.Get(),nullptr);
    ++composites;
    return S_OK;
}
}
