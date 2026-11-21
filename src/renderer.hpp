#pragma once
#include "presentation.hpp"
#include <windows.h>
#include <wrl/client.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <filesystem>
#include <chrono>
#include <map>
#include <unordered_map>
namespace dc {
using Microsoft::WRL::ComPtr;
using Resource = ComPtr<ID3D12Resource>;
void log(const std::string &message);
void hr(HRESULT code, const char *what);
struct GpuTex {
    Resource res;
    D3D12_RESOURCE_STATES state{};
};
class Renderer {
    static constexpr int frames = 3;
    struct Slot {
        ComPtr<ID3D12CommandAllocator> alloc;
        Resource upload;
        uint8_t *mapped = nullptr;
        uint64_t fence = 0;
        size_t used = 0;
    };
    struct Range {
        unsigned count, first;
    };
    struct Constants {
        F4 eye, r, u, f, oldEye, oldR, oldU, oldF, screen, oldJ, flags, post, optics, tuning;
        F4 feet[8]{};
    };
    HWND window{};
    int width{}, height{};
    std::filesystem::path data;
    ComPtr<IDXGIFactory6> factory;
    ComPtr<ID3D12Device> device;
    ComPtr<ID3D12CommandQueue> queue;
    ComPtr<IDXGISwapChain3> chain;
    UINT swapFlags = 0;
    int lastSyncInterval = -1;
    using Clock = std::chrono::steady_clock;
    Clock::time_point sampleStart{};
    unsigned sampleFrames = 0;
    int measuredFps = 0;
    ComPtr<ID3D12GraphicsCommandList> cmd;
    ComPtr<ID3D12Fence> fence;
    HANDLE event{};
    uint64_t ticket = 0, frameNo = 0;
    Slot slots[frames];
    Slot *cur{};
    ComPtr<ID3D12DescriptorHeap> rtv, dsv, views;
    unsigned rtStep{}, dsStep{}, viewStep{};
    enum Target { Base, Normal, Motion, Depth, Sun, HDR, H0, H1, Glow, Font, TargetCount };
    GpuTex targets[TargetCount], backbuf[frames], tiles, exposure;
    bool fresh = true, debug = false;
    static constexpr int meshCount = (int)Mesh::Count;
    Resource vb, ib;
    D3D12_VERTEX_BUFFER_VIEW vbv{};
    D3D12_INDEX_BUFFER_VIEW ibv{};
    Range ranges[meshCount]{};
    ComPtr<ID3D12QueryHeap> clockQueries;
    Resource clockResults;
    uint64_t frequency = 0;
    double gpuMs = 0;
    enum class Pack { Surfaces, Sky, Compressor };
    GpuTex surfaces,sky,compressorFinish;
    Resource stageMaterials(Pack pack=Pack::Surfaces);
    ComPtr<ID3D12RootSignature> root;
    enum Pipeline { GPass, ShPass, LPass, TPass, BPass, FPass, PpPass, UiPass, GlassPass, SmokePass, Cull, Adapt };
    ComPtr<ID3D12PipelineState> pipe[Adapt+1];
    Camera previous{};
    float jitterX = 0, jitterY = 0;
    Mode lastMode = Mode::Title;
    int lastViewer = 0;
    std::unordered_map<uint64_t, Instance> prevInstances;
    struct Batch {
        unsigned count[meshCount]{};
        D3D12_GPU_VIRTUAL_ADDRESS addr[meshCount]{};
    };
    std::vector<Instance> bins[meshCount];
    std::vector<Part> drawParts;
    D3D12_CPU_DESCRIPTOR_HANDLE rt(int i) const;
    D3D12_CPU_DESCRIPTOR_HANDLE ds(int i) const;
    D3D12_CPU_DESCRIPTOR_HANDLE view(int i) const;
    D3D12_GPU_DESCRIPTOR_HANDLE table(int n) const;
    Resource buffer(size_t bytes, D3D12_HEAP_TYPE heap, D3D12_RESOURCE_STATES state,
                    D3D12_RESOURCE_FLAGS flags = D3D12_RESOURCE_FLAG_NONE);
    D3D12_GPU_VIRTUAL_ADDRESS upload(const void *ptr, size_t size, size_t align = 16);
    void transition(GpuTex &tex, D3D12_RESOURCE_STATES state);
    void wait(uint64_t value);
    void drain();
    void createTargets();
    void descriptors();
    void pipelines();
    void mesh();
    void font();
    void viewport(int w, int h);
    Batch batch(const Game &g, const Visuals &v, bool shadow);
    void draw(const Batch &b);
    void initDevice(bool wantDebug);

  public:
    Renderer(HWND hwnd, int w, int h, std::filesystem::path dir, bool wantDebug);
    ~Renderer();
    void resize(int w, int h);
    void render(const Game &g, const Visuals &visual, const UI &ui, float dt,
                const std::filesystem::path &capture = {});
    void validate();
    void resetFrameRate() { sampleStart = {}; sampleFrames = 0; measuredFps = 0; }
    int frameRate() const { return measuredFps; }
    UINT presentCount() const {
        UINT count{};
        hr(chain->GetLastPresentCount(&count), "read DXGI present count");
        return count;
    }
    std::string adapter;
    bool debugActive() const { return debug; }
    double lastGpuMs() const { return gpuMs; }
};
} // namespace dc
