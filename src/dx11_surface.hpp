#pragma once
#include <d3d11_1.h>
#include <d3d11on12.h>
#include <dxgi1_4.h>
#include <d2d1_1.h>
#include <wrl/client.h>
#include <array>
#include <span>

namespace meter {
// DX11: private BGRA UI device. A shared GPU texture avoids CPU readback and
// synchronization never waits a frame.
// DX12: the UI device is a D3D11On12 device on the game's direct queue. The
// cached UI texture lives on that device and is composited into the wrapped
// current back buffer; the GPU is only awaited while releasing for a resize.
class Dx11Surface {
    template<class T> using Ptr = Microsoft::WRL::ComPtr<T>;
    static constexpr unsigned maxBuffers=16;
    Ptr<ID3D11Device> game, ui;
    Ptr<ID3D11DeviceContext1> context;
    Ptr<ID3D11DeviceContext> uiContext;
    Ptr<ID3DDeviceContextState> state;
    Ptr<ID3D11VertexShader> vertex;
    Ptr<ID3D11PixelShader> pixel;
    Ptr<ID3D11SamplerState> sampler;
    Ptr<ID3D11BlendState> blend;
    Ptr<ID3D11RasterizerState> raster;
    Ptr<ID3D11Texture2D> texture, opened;
    Ptr<IDXGIKeyedMutex> producer, consumer;
    Ptr<ID3D11ShaderResourceView> view;
    Ptr<ID3D11RenderTargetView> target;
    // DX12 only.
    Ptr<ID3D11On12Device> on12;
    Ptr<ID3D12CommandQueue> queue;
    Ptr<ID3D12Fence> fence;
    HANDLE fenceEvent{};
    uint64_t fenceValue{};
    Ptr<IDXGISwapChain3> chain3;
    std::array<Ptr<ID3D11Resource>,maxBuffers> wrapped{};
    std::array<Ptr<ID3D11RenderTargetView>,maxBuffers> targets{};
    UINT bufferCount=0;
    bool dx12=false, lost=false;
    UINT width=0, height=0;
    enum class Owner { producer, pendingConsumer, consumer };
    Owner owner=Owner::producer;
    std::array<D3D11_RECT,3> clips{};
    unsigned clipCount{};
    unsigned composites=0;
    bool rasterReady=false;
    unsigned rasterizations=0;
    HRESULT createPipeline();
    HRESULT createTarget12(IDXGISwapChain* chain, ID2D1DeviceContext* drawingContext, ID2D1Bitmap1** bitmap);
    HRESULT draw(ID3D11RenderTargetView* output);
    bool waitIdle();
public:
    HRESULT initialize(ID3D11Device* device, ID3D11Device** drawingDevice, ID3D11DeviceContext** drawingContext);
    HRESULT initialize12(ID3D12CommandQueue* gameQueue, ID3D11Device** drawingDevice, ID3D11DeviceContext** drawingContext);
    HRESULT createTarget(IDXGISwapChain* chain, ID2D1DeviceContext* drawingContext, ID2D1Bitmap1** bitmap);
    void releaseTarget();
    HRESULT begin(); // S_FALSE means busy: skip UI production, never stall the game.
    HRESULT end(std::span<const D2D1_RECT_F> regions);
    HRESULT composite();
    HRESULT reuse();
    bool usesDx12() const { return dx12; }
    unsigned compositeCount() const { return composites; }
    unsigned rasterCount() const { return rasterizations; }
};
}
