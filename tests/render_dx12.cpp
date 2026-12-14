// DX12 panel fixture: Core's renderer on a WARP D3D12 flip swapchain.
// Usage: render_dx12.exe early|late
//   early: hooks installed before the swapchain exists (factory capture).
//   late:  hooks installed afterwards (ExecuteCommandLists queue discovery).
#include "../src/sampling.hpp"
#include "../src/settings.hpp"
#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>
#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>
using Microsoft::WRL::ComPtr;
using namespace meter;
namespace meter {
std::atomic<bool> stopping{};
void log(const char* fmt,...) {
    va_list args;va_start(args,fmt);vprintf(fmt,args);va_end(args);puts("");
}
std::array<unsigned,2> fixtureDrawCounts();
}
namespace {
void require(HRESULT hr,const char* what) {
    if(FAILED(hr)) {fprintf(stderr,"%s: HRESULT %08lx\n",what,static_cast<unsigned long>(hr));exit(2);}
}
struct Pixels {
    std::vector<uint8_t> data;
    UINT pitch{},width{},height{};
    const uint8_t* at(int x,int y) const {return data.data()+size_t(y)*pitch+size_t(x)*4;}
    bool crimson(int x,int y) const {
        const auto* p=at(x,y);
        return p[0]>120 && p[1]<110 && p[2]<105 && p[0]>p[1]*1.6;
    }
    unsigned crimsonCount() const {
        unsigned n=0;
        for(UINT y=0;y<height;++y)for(UINT x=0;x<width;++x)n+=crimson(int(x),int(y));
        return n;
    }
};
struct Gpu {
    ComPtr<ID3D12Device> device;
    ComPtr<ID3D12CommandQueue> queue;
    ComPtr<ID3D12CommandAllocator> allocator;
    ComPtr<ID3D12GraphicsCommandList> list;
    ComPtr<ID3D12DescriptorHeap> rtvHeap;
    ComPtr<ID3D12Fence> fence;
    HANDLE event{};
    UINT64 value{};
    void wait() {
        require(queue->Signal(fence.Get(),++value),"Signal");
        if(fence->GetCompletedValue()<value) {
            require(fence->SetEventOnCompletion(value,event),"SetEventOnCompletion");
            assert(WaitForSingleObject(event,10000)==WAIT_OBJECT_0);
        }
    }
    void begin() {require(allocator->Reset(),"Allocator reset");require(list->Reset(allocator.Get(),nullptr),"List reset");}
    void submit() {
        require(list->Close(),"Close");
        ID3D12CommandList* lists[]={list.Get()};queue->ExecuteCommandLists(1,lists);wait();
    }
    static D3D12_RESOURCE_BARRIER barrier(ID3D12Resource* r,D3D12_RESOURCE_STATES from,D3D12_RESOURCE_STATES to) {
        D3D12_RESOURCE_BARRIER b{};b.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;b.Transition.pResource=r;
        b.Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;b.Transition.StateBefore=from;b.Transition.StateAfter=to;
        return b;
    }
    void clear(IDXGISwapChain3* chain,float gray) {
        ComPtr<ID3D12Resource> back;require(chain->GetBuffer(chain->GetCurrentBackBufferIndex(),IID_PPV_ARGS(&back)),"GetBuffer");
        const auto rtv=rtvHeap->GetCPUDescriptorHandleForHeapStart();
        device->CreateRenderTargetView(back.Get(),nullptr,rtv);
        begin();
        auto b=barrier(back.Get(),D3D12_RESOURCE_STATE_PRESENT,D3D12_RESOURCE_STATE_RENDER_TARGET);list->ResourceBarrier(1,&b);
        const float color[4]={gray,gray,gray,1};list->ClearRenderTargetView(rtv,color,0,nullptr);
        b=barrier(back.Get(),D3D12_RESOURCE_STATE_RENDER_TARGET,D3D12_RESOURCE_STATE_PRESENT);list->ResourceBarrier(1,&b);
        submit();
    }
    Pixels read(IDXGISwapChain3* chain,UINT index) {
        ComPtr<ID3D12Resource> back;require(chain->GetBuffer(index,IID_PPV_ARGS(&back)),"GetBuffer readback");
        const auto desc=back->GetDesc();
        D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{};UINT64 bytes{};
        device->GetCopyableFootprints(&desc,0,1,0,&footprint,nullptr,nullptr,&bytes);
        D3D12_HEAP_PROPERTIES heap{};heap.Type=D3D12_HEAP_TYPE_READBACK;
        D3D12_RESOURCE_DESC buffer{};buffer.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;buffer.Width=bytes;buffer.Height=1;
        buffer.DepthOrArraySize=1;buffer.MipLevels=1;buffer.SampleDesc.Count=1;buffer.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        ComPtr<ID3D12Resource> readback;
        require(device->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&buffer,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,
            IID_PPV_ARGS(&readback)),"Readback buffer");
        begin();
        auto b=barrier(back.Get(),D3D12_RESOURCE_STATE_PRESENT,D3D12_RESOURCE_STATE_COPY_SOURCE);list->ResourceBarrier(1,&b);
        D3D12_TEXTURE_COPY_LOCATION from{},to{};
        from.pResource=back.Get();from.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        to.pResource=readback.Get();to.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;to.PlacedFootprint=footprint;
        list->CopyTextureRegion(&to,0,0,0,&from,nullptr);
        b=barrier(back.Get(),D3D12_RESOURCE_STATE_COPY_SOURCE,D3D12_RESOURCE_STATE_PRESENT);list->ResourceBarrier(1,&b);
        submit();
        Pixels out;out.pitch=footprint.Footprint.RowPitch;out.width=UINT(desc.Width);out.height=desc.Height;
        void* mapped{};D3D12_RANGE range{0,SIZE_T(bytes)};require(readback->Map(0,&range,&mapped),"Map");
        out.data.assign(static_cast<uint8_t*>(mapped),static_cast<uint8_t*>(mapped)+bytes);
        D3D12_RANGE none{};readback->Unmap(0,&none);
        return out;
    }
};
}
// Optional coexistence: load an isolated copy of the public meter, which has its own DX12 renderer.
void loadMeter(const wchar_t* path) {
    const auto file=std::filesystem::absolute(path);
    const auto logfile=file.parent_path()/L"iceborne_damage_meter.log";
    const auto offset=std::filesystem::exists(logfile)?std::filesystem::file_size(logfile):0;
    assert(LoadLibraryExW(file.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32));
    for(int i=0;i<1200;++i) {
        MSG msg{};
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
        std::ifstream log(logfile,std::ios::binary);
        log.seekg(static_cast<std::streamoff>(offset));
        for(std::string line;std::getline(log,line);)if(line.find("Initialization complete.")!=std::string::npos)return;
        log.close();Sleep(50);
    }
    assert(!"meter initialization");
}
int wmain(int argc,wchar_t** argv) {
    // render_dx12.exe early|late [meter-first|core-first meter.dll]
    const bool late=argc>=2 && std::wstring_view(argv[1])==L"late";
    const bool meterFirst=argc>=4 && std::wstring_view(argv[2])==L"meter-first";
    if(meterFirst)loadMeter(argv[3]);
    const auto ini=std::filesystem::absolute(late?"settings-test-dx12-late.ini":"settings-test-dx12.ini");
    std::error_code ignored;std::filesystem::remove(ini,ignored);
    HWND win=CreateWindowExW(0,L"STATIC",L"Core DX12 panel fixture",WS_OVERLAPPEDWINDOW,0,0,800,600,
                             nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    assert(win);
    if(!late)assert(installHooks());
    ComPtr<IDXGIFactory4> factory;require(CreateDXGIFactory2(0,IID_PPV_ARGS(&factory)),"CreateDXGIFactory2");
    ComPtr<IDXGIAdapter> warp;require(factory->EnumWarpAdapter(IID_PPV_ARGS(&warp)),"EnumWarpAdapter");
    Gpu gpu;
    require(D3D12CreateDevice(warp.Get(),D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&gpu.device)),"D3D12CreateDevice");
    D3D12_COMMAND_QUEUE_DESC queueDesc{};
    require(gpu.device->CreateCommandQueue(&queueDesc,IID_PPV_ARGS(&gpu.queue)),"CreateCommandQueue");
    require(gpu.device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&gpu.allocator)),"Allocator");
    require(gpu.device->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,gpu.allocator.Get(),nullptr,IID_PPV_ARGS(&gpu.list)),"List");
    require(gpu.list->Close(),"Initial close");
    D3D12_DESCRIPTOR_HEAP_DESC heap{};heap.Type=D3D12_DESCRIPTOR_HEAP_TYPE_RTV;heap.NumDescriptors=1;
    require(gpu.device->CreateDescriptorHeap(&heap,IID_PPV_ARGS(&gpu.rtvHeap)),"RTV heap");
    require(gpu.device->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&gpu.fence)),"Fence");
    gpu.event=CreateEventW(nullptr,FALSE,FALSE,nullptr);assert(gpu.event);
    DXGI_SWAP_CHAIN_DESC1 desc{};desc.Width=800;desc.Height=600;desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count=1;desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;desc.BufferCount=3;
    desc.SwapEffect=DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL; // Retains contents for readback after Present.
    ComPtr<IDXGISwapChain1> one;
    require(factory->CreateSwapChainForHwnd(gpu.queue.Get(),win,&desc,nullptr,nullptr,&one),"CreateSwapChainForHwnd");
    ComPtr<IDXGISwapChain3> chain;require(one.As(&chain),"IDXGISwapChain3");
    if(late)assert(installHooks());
    if(argc>=4 && !meterFirst)loadMeter(argv[3]);
    initializeSettings(ini,true);

    // Each frame clears the current buffer, then Present composites the cached panel into it.
    auto frames=[&](float gray) {
        UINT shown=0;
        for(int i=0;i<6;++i) {
            serviceSettings();
            gpu.clear(chain.Get(),gray);
            shown=chain->GetCurrentBackBufferIndex();
            require(chain->Present(0,0),"Present");
            Sleep(15);
        }
        gpu.wait();
        return gpu.read(chain.Get(),shown);
    };
    Scene scene{};scene.count=2;
    scene.rows[0]={0xfa4f0080,"Kulu-Ya-Ku",752.5f,821.5f};
    scene.rows[1]={0xfa510fa0,"Tzitzi-Ya-Ku",2093.5f,2093.5f};
    publish(scene);

    auto pixels=frames(0);
    assert(pixels.crimson(300,32) && !pixels.crimson(515,32)); // Kulu's empty tail.
    assert(pixels.crimson(300,61) && pixels.crimson(515,61));  // Full Tzitzi below.
    assert(!pixels.crimson(100,235));
    const auto drawn=fixtureDrawCounts();
    assert(drawn[0]>=1 && drawn[1]>=6);
    // Unchanged scene: cached pixels are composited without rasterizing again.
    pixels=frames(0);
    assert(pixels.crimson(300,32) && fixtureDrawCounts()[0]==drawn[0]);
    puts("PASS DX12 health panel pixels and cached composite");

    publish({});
    pixels=frames(0);
    assert(pixels.crimsonCount()==0);
    puts("PASS DX12 hidden panel leaves no pixels");

    publish(scene);
    gpu.wait();
    require(chain->ResizeBuffers(0,1024,768,DXGI_FORMAT_UNKNOWN,0),"ResizeBuffers");
    pixels=frames(0);
    assert(pixels.width==1024 && pixels.height==768 && pixels.crimsonCount()>200);
    puts("PASS DX12 ResizeBuffers releases and recreates wrapped back buffers");

    publish({});
    findDamageSettings();
    testMenuOpen();
    pixels=frames(0);
    const MenuLayout layout(1024,768);
    const auto* menuPixel=pixels.at(512,int(layout.top+0.5f));
    assert(menuPixel[0]>90 && menuPixel[1]>80 && menuPixel[0]>menuPixel[2]);
    testMenuKey(VK_ESCAPE);
    pixels=frames(0);
    menuPixel=pixels.at(512,int(layout.top+0.5f));
    assert(!(menuPixel[0]>90 && menuPixel[1]>80 && menuPixel[0]>menuPixel[2]));
    puts("PASS DX12 settings menu opens and closes");
    printf("PASS DX12 %s attachment\n",late?"late":"early");
    return 0;
}
