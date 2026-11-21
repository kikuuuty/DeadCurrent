#include "renderer.hpp"
#include "model_shop.hpp"
#include <d3d12sdklayers.h>
#include <fstream>
#include <cstdio>
#include <stdexcept>
namespace dc {
void hr(HRESULT h, const char *op) {
    if (FAILED(h)) {
        char s[220];
        sprintf_s(s, "%s: HRESULT 0x%08X", op, (unsigned)h);
        throw std::runtime_error(s);
    }
}
static constexpr DXGI_FORMAT rgba = DXGI_FORMAT_R8G8B8A8_UNORM, hdr = DXGI_FORMAT_R16G16B16A16_FLOAT,
                             d32 = DXGI_FORMAT_D32_FLOAT;
static constexpr auto readState = D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE;
static auto heapProps(D3D12_HEAP_TYPE type) {
    D3D12_HEAP_PROPERTIES h{};
    h.Type = type;
    h.CreationNodeMask = h.VisibleNodeMask = 1;
    return h;
}
Resource Renderer::buffer(size_t bytes, D3D12_HEAP_TYPE heap, D3D12_RESOURCE_STATES state,
                          D3D12_RESOURCE_FLAGS flags) {
    D3D12_RESOURCE_DESC d{};
    d.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    d.Width = bytes;
    d.Height = d.SampleDesc.Count = 1;
    d.DepthOrArraySize = d.MipLevels = 1;
    d.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    d.Flags = flags;
    auto h = heapProps(heap);
    Resource r;
    hr(device->CreateCommittedResource(&h, D3D12_HEAP_FLAG_NONE, &d, state, nullptr, IID_PPV_ARGS(&r)),
       "buffer");
    return r;
}
D3D12_CPU_DESCRIPTOR_HANDLE Renderer::rt(int i) const {
    auto h = rtv->GetCPUDescriptorHandleForHeapStart();
    h.ptr += i * rtStep;
    return h;
}
D3D12_CPU_DESCRIPTOR_HANDLE Renderer::ds(int i) const {
    auto h = dsv->GetCPUDescriptorHandleForHeapStart();
    h.ptr += i * dsStep;
    return h;
}
D3D12_CPU_DESCRIPTOR_HANDLE Renderer::view(int i) const {
    auto h = views->GetCPUDescriptorHandleForHeapStart();
    h.ptr += i * viewStep;
    return h;
}
D3D12_GPU_DESCRIPTOR_HANDLE Renderer::table(int i) const {
    auto h = views->GetGPUDescriptorHandleForHeapStart();
    h.ptr += i * 9 * viewStep;
    return h;
}
void Renderer::wait(uint64_t v) {
    if (fence->GetCompletedValue() < v) {
        hr(fence->SetEventOnCompletion(v, event), "wait fence");
        WaitForSingleObject(event, INFINITE);
    }
}
void Renderer::drain() {
    hr(queue->Signal(fence.Get(), ++ticket), "signal queue");
    wait(ticket);
}
void Renderer::transition(GpuTex &t, D3D12_RESOURCE_STATES s) {
    if (t.state == s)
        return;
    D3D12_RESOURCE_BARRIER b{};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition = {t.res.Get(), D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, t.state, s};
    cmd->ResourceBarrier(1, &b);
    t.state = s;
}
void Renderer::viewport(int w, int h) {
    D3D12_VIEWPORT vp{0, 0, (float)w, (float)h, 0, 1};
    D3D12_RECT sc{0, 0, w, h};
    cmd->RSSetViewports(1, &vp);
    cmd->RSSetScissorRects(1, &sc);
}
D3D12_GPU_VIRTUAL_ADDRESS Renderer::upload(const void *p, size_t n, size_t a) {
    size_t k = (cur->used + a - 1) & ~(a - 1);
    if (k + n > 8 * 1024 * 1024)
        throw std::runtime_error("frame arena exhausted");
    if (n)
        memcpy(cur->mapped + k, p, n);
    cur->used = k + std::max<size_t>(16, n);
    return cur->upload->GetGPUVirtualAddress() + k;
}
void Renderer::initDevice(bool wantDebug) {
    if (wantDebug) {
        ComPtr<ID3D12Debug> layer;
        if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&layer)))) {
            layer->EnableDebugLayer();
            debug = true;
        }
        log(debug ? "D3D12 debug layer enabled" : "D3D12 debug layer unavailable");
    }
    hr(CreateDXGIFactory2(0, IID_PPV_ARGS(&factory)), "DXGI factory");
    ComPtr<IDXGIAdapter1> gpu;
    for (UINT n = 0; factory->EnumAdapterByGpuPreference(n, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,
                                                         IID_PPV_ARGS(&gpu)) != DXGI_ERROR_NOT_FOUND;
         n++) {
        DXGI_ADAPTER_DESC1 d{};
        gpu->GetDesc1(&d);
        if (!(d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) &&
            SUCCEEDED(D3D12CreateDevice(gpu.Get(), D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&device)))) {
            char s[256]{};
            WideCharToMultiByte(CP_UTF8, 0, d.Description, -1, s, 256, nullptr, nullptr);
            adapter = s;
            break;
        }
        gpu.Reset();
    }
    if (!device)
        throw std::runtime_error("No hardware D3D12 FL12 adapter");
    log("Adapter: " + adapter);
    D3D12_COMMAND_QUEUE_DESC q{};
    hr(device->CreateCommandQueue(&q, IID_PPV_ARGS(&queue)), "direct queue");
    D3D12_QUERY_HEAP_DESC qh{};
    qh.Type = D3D12_QUERY_HEAP_TYPE_TIMESTAMP;
    qh.Count = 2 * frames;
    hr(device->CreateQueryHeap(&qh, IID_PPV_ARGS(&clockQueries)), "GPU timestamps");
    hr(queue->GetTimestampFrequency(&frequency), "timestamp frequency");
    clockResults = buffer(qh.Count * 8, D3D12_HEAP_TYPE_READBACK, D3D12_RESOURCE_STATE_COPY_DEST);
    DXGI_SWAP_CHAIN_DESC1 sw{};
    sw.Width = width;
    sw.Height = height;
    sw.Format = rgba;
    sw.SampleDesc.Count = 1;
    sw.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sw.BufferCount = frames;
    sw.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    BOOL tearing = FALSE;
    if (SUCCEEDED(factory->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &tearing, sizeof(tearing))) && tearing)
        swapFlags = DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING;
    sw.Flags = swapFlags;
    log(swapFlags ? "DXGI: windowed/borderless tearing supported" : "DXGI: tearing unavailable; using interval 0 fallback for VSYNC OFF");
    ComPtr<IDXGISwapChain1> sc;
    hr(factory->CreateSwapChainForHwnd(queue.Get(), window, &sw, nullptr, nullptr, &sc), "swapchain");
    hr(sc.As(&chain), "swapchain3");
    factory->MakeWindowAssociation(window, DXGI_MWA_NO_ALT_ENTER);
    hr(device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence)), "fence");
    event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!event)
        throw std::runtime_error("CreateEvent failed");
    for (auto &s : slots) {
        hr(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&s.alloc)), "allocator");
        s.upload = buffer(8 * 1024 * 1024, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ);
        D3D12_RANGE no{0, 0};
        hr(s.upload->Map(0, &no, (void **)&s.mapped), "map frame");
    }
    hr(device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, slots[0].alloc.Get(), nullptr,
                                 IID_PPV_ARGS(&cmd)),
       "command list");
    auto heap = [&](auto type, int n, bool visible, auto &dest) {
        D3D12_DESCRIPTOR_HEAP_DESC h{};
        h.Type = type;
        h.NumDescriptors = n;
        h.Flags = visible ? D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE : D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
        hr(device->CreateDescriptorHeap(&h, IID_PPV_ARGS(&dest)), "descriptor heap");
        return device->GetDescriptorHandleIncrementSize(type);
    };
    rtStep = heap(D3D12_DESCRIPTOR_HEAP_TYPE_RTV, frames + TargetCount, false, rtv);
    dsStep = heap(D3D12_DESCRIPTOR_HEAP_TYPE_DSV, 3, false, dsv);
    viewStep = heap(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, 21, true, views);
}
Renderer::Renderer(HWND hwnd, int w, int h, std::filesystem::path dir, bool wantDebug)
    : window(hwnd), width(w), height(h), data(std::move(dir)) {
    initDevice(wantDebug);
    pipelines();
    mesh();
    font();
    auto staging = stageMaterials();
    auto skyStaging = stageMaterials(Pack::Sky);
    auto compressorStaging = stageMaterials(Pack::Compressor);
    createTargets();
    descriptors();
    hr(cmd->Close(), "init close");
    ID3D12CommandList *list[] = {cmd.Get()};
    queue->ExecuteCommandLists(1, list);
    drain();
    validate();
    log("Renderer online");
}
Renderer::~Renderer() {
    if (queue && fence) {
        try {
            drain();
        } catch (...) {
        }
    }
    if (event)
        CloseHandle(event);
}
void Renderer::validate() {
    if (!debug)
        return;
    ComPtr<ID3D12InfoQueue> info;
    if (FAILED(device.As(&info)))
        return;
    bool error = false;
    for (UINT64 i = 0; i < info->GetNumStoredMessages(); i++) {
        SIZE_T size = 0;
        info->GetMessage(i, nullptr, &size);
        std::vector<uint8_t> bytes(size);
        auto m = (D3D12_MESSAGE *)bytes.data();
        if (SUCCEEDED(info->GetMessage(i, m, &size)) && m->Severity <= D3D12_MESSAGE_SEVERITY_WARNING) {
            log(m->pDescription);
            error |= m->Severity <= D3D12_MESSAGE_SEVERITY_ERROR;
        }
    }
    info->ClearStoredMessages();
    if (error)
        throw std::runtime_error("D3D12 validation error (see log)");
}
void Renderer::createTargets() {
    for (int j = 0; j < frames; j++) {
        hr(chain->GetBuffer(j, IID_PPV_ARGS(&backbuf[j].res)), "back buffer");
        device->CreateRenderTargetView(backbuf[j].res.Get(), nullptr, rt(j));
        backbuf[j].state = D3D12_RESOURCE_STATE_PRESENT;
    }
    for (int i = 0; i < Font; i++) {
        auto &t = targets[i];
        bool depth = i == Depth || i == Sun;
        int w = i == Sun    ? 2048
                : i == Glow ? std::max(1, width / 4)
                            : width,
            h = i == Sun    ? 2048
                : i == Glow ? std::max(1, height / 4)
                            : height;
        D3D12_RESOURCE_DESC d{};
        d.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        d.Width = w;
        d.Height = h;
        d.DepthOrArraySize = d.MipLevels = 1;
        d.SampleDesc.Count = 1;
        d.Format = depth ? DXGI_FORMAT_R32_TYPELESS : i == Base ? rgba : hdr;
        d.Flags = depth ? D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL : D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
        auto heap = heapProps(D3D12_HEAP_TYPE_DEFAULT);
        D3D12_CLEAR_VALUE cv{};
        cv.Format = depth ? d32 : d.Format;
        if (depth)
            cv.DepthStencil.Depth = 1;
        t.state = D3D12_RESOURCE_STATE_COMMON;
        hr(device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &d, t.state, &cv, IID_PPV_ARGS(&t.res)),
           "render target");
        if (depth) {
            D3D12_DEPTH_STENCIL_VIEW_DESC dv{};
            dv.Format = d32;
            dv.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
            device->CreateDepthStencilView(t.res.Get(), &dv, ds(i == Sun ? 1 : 0));
            if (i == Depth) {
                dv.Flags = D3D12_DSV_FLAG_READ_ONLY_DEPTH;
                device->CreateDepthStencilView(t.res.Get(), &dv, ds(2));
            }
        } else
            device->CreateRenderTargetView(t.res.Get(), nullptr, rt(frames + i));
    }
    tiles = {buffer((size_t)((width + 15) / 16) * ((height + 15) / 16) * 49 * 4, D3D12_HEAP_TYPE_DEFAULT,
                    D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS),
             D3D12_RESOURCE_STATE_COMMON};
    exposure = {buffer(256, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_COMMON,
                       D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS),
                D3D12_RESOURCE_STATE_COMMON};
    fresh = true;
}
void Renderer::descriptors() {
    for (int h = 0; h < 2; h++) {
        int ids[] = {Base, Normal, Motion, Depth, Sun, HDR, H0 + h, Glow, Font};
        for (int j = 0; j < 9; j++) {
            auto t = ids[j];
            D3D12_SHADER_RESOURCE_VIEW_DESC d{};
            d.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
            d.Format = t == Depth || t == Sun ? DXGI_FORMAT_R32_FLOAT : targets[t].res->GetDesc().Format;
            d.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
            d.Texture2D.MipLevels = 1;
            device->CreateShaderResourceView(targets[t].res.Get(), &d, view(h * 9 + j));
        }
    }
}
void Renderer::resize(int w, int h) {
    if (w <= 0 || h <= 0 || (w == width && h == height))
        return;
    drain();
    for (auto &b : backbuf)
        b.res.Reset();
    for (int j = 0; j < Font; j++)
        targets[j].res.Reset();
    hr(chain->ResizeBuffers(frames, w, h, rgba, swapFlags), "resize buffers");
    resetFrameRate();
    width = w;
    height = h;
    createTargets();
    descriptors();
    log("Resize: " + std::to_string(w) + "x" + std::to_string(h));
}
void Renderer::pipelines() {
    D3D12_ROOT_PARAMETER p[10]{};
    auto desc = [&](int n, D3D12_ROOT_PARAMETER_TYPE type, int reg) {
        p[n].ParameterType = type;
        p[n].Descriptor.ShaderRegister = reg;
        p[n].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    };
    desc(0, D3D12_ROOT_PARAMETER_TYPE_CBV, 0);
    desc(1, D3D12_ROOT_PARAMETER_TYPE_SRV, 0);
    desc(2, D3D12_ROOT_PARAMETER_TYPE_SRV, 1);
    desc(3, D3D12_ROOT_PARAMETER_TYPE_SRV, 2);
    D3D12_DESCRIPTOR_RANGE range{D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 9, 3, 0, 0};
    p[4].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    p[4].DescriptorTable = {1, &range};
    desc(5, D3D12_ROOT_PARAMETER_TYPE_UAV, 0);
    desc(6, D3D12_ROOT_PARAMETER_TYPE_UAV, 1);
    desc(7, D3D12_ROOT_PARAMETER_TYPE_SRV, 12);
    desc(8, D3D12_ROOT_PARAMETER_TYPE_SRV, 13);
    D3D12_STATIC_SAMPLER_DESC s{};
    s.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
    s.AddressU = s.AddressV = s.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    s.MaxLOD = D3D12_FLOAT32_MAX;
    s.ComparisonFunc = D3D12_COMPARISON_FUNC_ALWAYS;
    s.MaxAnisotropy = 1;
    D3D12_DESCRIPTOR_RANGE materials{D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 3, 14, 0, 0};
    p[9].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    p[9].DescriptorTable = {1, &materials};
    D3D12_STATIC_SAMPLER_DESC ss[] = {s, s};
    ss[1].AddressU = ss[1].AddressV = ss[1].AddressW = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    ss[1].ShaderRegister = 1;
    ss[1].Filter = D3D12_FILTER_ANISOTROPIC;
    ss[1].MaxAnisotropy = 8;
    D3D12_ROOT_SIGNATURE_DESC rd{10, p, 2, ss, D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT};
    ComPtr<ID3DBlob> blob, err;
    hr(D3D12SerializeRootSignature(&rd, D3D_ROOT_SIGNATURE_VERSION_1, &blob, &err), "serialize root");
    hr(device->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&root)),
       "root signature");
    std::map<std::string, std::vector<char>> bytes;
    auto shader = [&](std::string name) {
        auto &b = bytes[name];
        if (b.empty()) {
            std::ifstream f(data / (name + ".cso"), std::ios::binary);
            if (!f)
                throw std::runtime_error("Missing compiled shader " + name);
            b.assign(std::istreambuf_iterator<char>(f), {});
        }
        return D3D12_SHADER_BYTECODE{b.data(), b.size()};
    };
    D3D12_INPUT_ELEMENT_DESC geom[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 24, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0}};
    D3D12_INPUT_ELEMENT_DESC ui[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 8, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 16, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0}};
    const char *vs[] = {"Geometry", "Shadow",    "Screen",    "Screen",  "Screen",
                        "Screen",   "Billboard", "Interface", "Geometry","Plume"},
               *ps[] = {"Material", "",         "Illuminate", "Temporal",   "Bloom",
                        "Finish",   "Particle", "Ink",        "WindowGlass","Aerosol"};
    for (int i = 0; i <= SmokePass; i++) {
        D3D12_GRAPHICS_PIPELINE_STATE_DESC d{};
        d.pRootSignature = root.Get();
        d.VS = shader(vs[i]);
        if (i != ShPass)
            d.PS = shader(ps[i]);
        d.SampleMask = UINT_MAX;
        d.SampleDesc.Count = 1;
        d.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        d.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
        d.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
        d.RasterizerState.DepthClipEnable = TRUE;
        if (i == ShPass) {
            d.RasterizerState.DepthBias = 500;
            d.RasterizerState.SlopeScaledDepthBias = 1;
        }
        if (i <= ShPass || i == GlassPass)
            d.InputLayout = {geom, 3};
        if (i == UiPass)
            d.InputLayout = {ui, 3};
        bool depth = i <= ShPass || i == PpPass || i == GlassPass || i==SmokePass;
        d.DepthStencilState.DepthEnable = depth;
        d.DepthStencilState.DepthWriteMask =
            i <= ShPass ? D3D12_DEPTH_WRITE_MASK_ALL : D3D12_DEPTH_WRITE_MASK_ZERO;
        d.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;
        d.DSVFormat = depth ? d32 : DXGI_FORMAT_UNKNOWN;
        d.NumRenderTargets = i == GPass ? 3 : i == ShPass ? 0 : 1;
        for (UINT j = 0; j < d.NumRenderTargets; j++)
            d.RTVFormats[j] = (i == GPass && j == 0) || i == FPass || i == UiPass ? rgba : hdr;
        auto &b = d.BlendState.RenderTarget[0];
        b.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
        b.BlendEnable = i == UiPass || i == PpPass || i == GlassPass || i==SmokePass;
        b.SrcBlend = D3D12_BLEND_SRC_ALPHA;
        b.DestBlend = i == PpPass ? D3D12_BLEND_ONE : D3D12_BLEND_INV_SRC_ALPHA;
        b.BlendOp = b.BlendOpAlpha = D3D12_BLEND_OP_ADD;
        b.SrcBlendAlpha = D3D12_BLEND_ONE;
        b.DestBlendAlpha = D3D12_BLEND_ZERO;
        hr(device->CreateGraphicsPipelineState(&d, IID_PPV_ARGS(&pipe[i])), vs[i]);
    }
    for (int i = Cull; i <= Adapt; i++) {
        D3D12_COMPUTE_PIPELINE_STATE_DESC d{};
        d.pRootSignature = root.Get();
        d.CS = shader(i == Cull ? "Tile" : "Meter");
        hr(device->CreateComputePipelineState(&d, IID_PPV_ARGS(&pipe[i])), "compute PSO");
    }
}
void Renderer::mesh() {
    using Vertex = ModelVertex;
    std::vector<Vertex> v;
    std::vector<uint32_t> idx;
    auto grid = [&](int cols, int rows, auto fn) {
        auto base = (uint32_t)v.size();
        for (int j = 0; j <= rows; j++)
            for (int k = 0; k <= cols; k++) {
                float u = (float)k / cols, t = (float)j / rows;
                auto [p, n] = fn(u, t);
                v.push_back({p, n, u, t});
            }
        for (int j = 0; j < rows; j++)
            for (int k = 0; k < cols; k++) {
                uint32_t a = base + j * (cols + 1) + k, b = a + cols + 1;
                idx.insert(idx.end(), {a, a + 1, b, b, a + 1, b + 1});
            }
    };
    for (V n : std::array<V, 6>{{{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}}}) {
        V r = std::abs(n.y) > .9f ? V{1, 0, 0} : unit(cross(n, {0, 1, 0})), u = cross(r, n);
        grid(1, 1, [&](float x, float y) { return std::pair{n * .5f + r * (x - .5f) + u * (.5f - y), n}; });
    }
    ranges[0] = {static_cast<unsigned>(idx.size()), 0};
    unsigned begin = (unsigned)idx.size();
    grid(20, 1, [](float u, float t) {
        V n{std::cos(u * 2 * pi), std::sin(u * 2 * pi), 0};
        return std::pair{n * .5f + V{0, 0, t - .5f}, n};
    });
    for (float s : {-.5f, .5f})
        grid(20, 1, [&](float u, float t) {
            return std::pair{V{std::cos(u * 2 * pi) * .5f * t, std::sin(u * 2 * pi) * .5f * t, s},
                             V{0, 0, 2 * s}};
        });
    ranges[1] = {(unsigned)idx.size() - begin, begin};
    begin = (unsigned)idx.size();
    grid(18, 12, [](float u, float t) {
        float h = t * pi;
        V n{std::sin(h) * std::cos(u * 2 * pi), std::cos(h), std::sin(h) * std::sin(u * 2 * pi)};
        return std::pair{n * .5f, n};
    });
    ranges[2] = {(unsigned)idx.size() - begin, begin};
    begin = (unsigned)idx.size();
    for (V n : std::array<V, 6>{{{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}}}) {
        V r = std::abs(n.y) > .9f ? V{1, 0, 0} : unit(cross(n, {0, 1, 0})), u = cross(r, n);
        grid(4, 4, [&](float x, float y) {
            auto edge = [](float t) {
                return t < .5f ? mix(-.5f, -.43f, t * 4) : t > .5f ? mix(.43f, .5f, (t - .75f) * 4) : 0.f;
            };
            V p = n * .5f + r * edge(x) - u * edge(y);
            V core{clamp(p.x, -.43f, .43f), clamp(p.y, -.43f, .43f), clamp(p.z, -.43f, .43f)},
                normal = unit(p - core);
            return std::pair{core + normal * .07f, normal};
        });
    }
    ranges[3] = {(unsigned)idx.size() - begin, begin};
    // Section-lofted pressure casting: chamfered flanks, contracted neck, closed ends.
    // Longitudinal axis is Z, so the same foundry profile can be mounted in any frame.
    begin=(unsigned)idx.size();
    const float zStations[]={-.50f,-.475f,-.39f,-.29f,.16f,.34f,.43f,.495f,.50f};
    const float section[]={.01f,.71f,.97f,1.f,.97f,.86f,.76f,.61f,.01f};
    auto loft=[&](float u,float t){int k=clamp((int)std::round(t*8),0,8);float angle=u*2*pi;
        float x=std::cos(angle),y=std::sin(angle);return V{.5f*section[k]*std::copysign(std::pow(std::abs(x),.60f),x),
            .49f*section[k]*std::copysign(std::pow(std::abs(y),.65f),y)+.027f*(section[k]-1),zStations[k]};};
    grid(32,8,[&](float u,float t){V p=loft(u,t),du=loft(u+.002f,t)-loft(u-.002f,t);
        V n=unit(cross(du,loft(u,std::min(1.f,t+.125f))-loft(u,std::max(0.f,t-.125f))));return std::pair{p,n};});
    ranges[(int)Mesh::Casting]={(unsigned)idx.size()-begin,begin};
    begin=(unsigned)idx.size();
    grid(56,12,[](float u,float t){float a=u*2*pi,b=t*2*pi;V n{std::cos(a)*std::cos(b),std::sin(a)*std::cos(b),std::sin(b)};
        return std::pair{V{std::cos(a)*(.445f+.055f*std::cos(b)),std::sin(a)*(.445f+.055f*std::cos(b)),.50f*std::sin(b)},n};});
    ranges[(int)Mesh::Ring]={(unsigned)idx.size()-begin,begin};
    begin=(unsigned)idx.size();
    auto vane=[](float u,float t){float chord=mix(.23f,.86f,t);return V{(u-.5f)*chord+.28f*t*t,t-.5f,(u-.5f)*(.3f+.47f*t)+.22f*(1-4*(u-.5f)*(u-.5f))};};
    grid(8,12,[&](float u,float t){V n=unit(cross(vane(u,t+.001f)-vane(u,t-.001f),vane(u+.001f,t)-vane(u-.001f,t)));return std::pair{vane(u,t),n};});
    ranges[(int)Mesh::Vane]={(unsigned)idx.size()-begin,begin};
    // Pressed shield blank: eight cut corners, five unequal stations and a pitched brow.
    // Independent faces keep the ridgelines crisp; unlike an ellipsoid these facets
    // make a legible plane break even in the shadow of the crane.
    begin=(unsigned)idx.size();
    const V perimeter[]={{-.64f,0,-1},{.64f,0,-1},{1,0,-.52f},{1,0,.48f},
        {.62f,0,1},{-.62f,0,1},{-1,0,.48f},{-1,0,-.52f}};
    const float level[]={-.50f,-.40f,.10f,.40f,.50f},wx[]={.53f,.78f,1.f,.95f,.67f},depths[]={.51f,.86f,.98f,.93f,.67f};
    auto corner=[&](int j,int k){V d=perimeter[k%8];return V{d.x*.5f*wx[j],level[j]+d.z*(j==4?.055f:.018f),d.z*.5f*depths[j]+(j==0?.062f:0)};};
    auto face4=[&](V a,V b,V c,V d){unsigned first=(unsigned)v.size();V n=unit(cross(b-a,c-a));
        v.insert(v.end(),{{a,n,0,1},{b,n,0,0},{c,n,1,1},{d,n,1,0}});
        idx.insert(idx.end(),{first,first+1,first+2,first+2,first+1,first+3});};
    for(int k=0;k<8;k++){for(int j=0;j<4;j++)face4(corner(j,k),corner(j+1,k),corner(j,k+1),corner(j+1,k+1));
        face4(corner(4,k),V{0,.5f,0},corner(4,k+1),V{0,.5f,0});
        face4(corner(0,k+1),V{0,-.5f,0},corner(0,k),V{0,-.5f,0});}
    ranges[(int)Mesh::Plate]={(unsigned)idx.size()-begin,begin};
    for(int id=(int)Mesh::ArcShroud;id<(int)Mesh::Compressor;++id){begin=(unsigned)idx.size();
        makeModel((Mesh)id,v,idx);ranges[id]={(unsigned)idx.size()-begin,begin};}
    {
        static_assert(sizeof(Vertex)==32);
        std::ifstream src(data/"compressor.mesh",std::ios::binary);uint32_t h[3]{};
        src.read((char*)h,sizeof(h));if(!src||h[0]!=0x314d4344||!h[1]||h[1]>100000||!h[2]||h[2]>400000||h[2]%3)
            throw std::runtime_error("Invalid compressor.mesh");
        auto first=(uint32_t)v.size();begin=(unsigned)idx.size();v.resize(first+h[1]);idx.resize(begin+h[2]);
        src.read((char*)&v[first],sizeof(Vertex)*h[1]);src.read((char*)&idx[begin],sizeof(uint32_t)*h[2]);
        if(!src)throw std::runtime_error("Incomplete compressor.mesh");
        for(size_t i=begin;i<idx.size();i++){if(idx[i]>=h[1])throw std::runtime_error("Invalid compressor index");idx[i]+=first;}
        ranges[(int)Mesh::Compressor]={h[2],begin};
    }
    auto immutable = [&](auto &vec, Resource &res) {
        size_t size = vec.size() * sizeof(vec[0]);
        res = buffer(size, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ);
        void *dst;
        hr(res->Map(0, nullptr, &dst), "mesh map");
        memcpy(dst, vec.data(), size);
        res->Unmap(0, nullptr);
        return (UINT)size;
    };
    vbv.SizeInBytes = immutable(v, vb);
    vbv.BufferLocation = vb->GetGPUVirtualAddress();
    vbv.StrideInBytes = sizeof(Vertex);
    ibv.SizeInBytes = immutable(idx, ib);
    ibv.BufferLocation = ib->GetGPUVirtualAddress();
    ibv.Format = DXGI_FORMAT_R32_UINT;
}
void Renderer::font() { // Rasterize installed OS glyphs into a private atlas; UI geometry and layout are ours.
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = 1024;
    bi.bmiHeader.biHeight = -384;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    HDC dc = CreateCompatibleDC(nullptr);
    void *bits;
    HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!dc || !bm)
        throw std::runtime_error("font atlas allocation");
    auto old = SelectObject(dc, bm);
    HFONT face = CreateFontW(-49, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, ANSI_CHARSET, OUT_DEFAULT_PRECIS,
                             CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, FIXED_PITCH, L"Consolas");
    auto oldFont = SelectObject(dc, face);
    HFONT displayFace=CreateFontW(-58,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,ANSI_CHARSET,OUT_DEFAULT_PRECIS,
                             CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,VARIABLE_PITCH,L"Impact");
    SetBkColor(dc, RGB(0, 0, 0));
    SetTextColor(dc, RGB(255, 255, 255));
    for (int n = 1; n < 96; n++) {
        wchar_t ch = (wchar_t)(32 + n);
        if(ch>=L'a'&&ch<=L'z'){SelectObject(dc,displayFace);ch-=32;}else SelectObject(dc,face);
        TextOutW(dc, (n % 16) * 64, (n / 16) * 64, &ch, 1);
    }
    GdiFlush();
    ((DWORD *)bits)[0] = 0xffffff;
    auto &t = targets[Font];
    D3D12_RESOURCE_DESC d{};
    d.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    d.Width = 1024;
    d.Height = 384;
    d.DepthOrArraySize = d.MipLevels = 1;
    d.SampleDesc.Count = 1;
    d.Format = DXGI_FORMAT_R8_UNORM;
    auto h = heapProps(D3D12_HEAP_TYPE_DEFAULT);
    t.state = D3D12_RESOURCE_STATE_COPY_DEST;
    hr(device->CreateCommittedResource(&h, D3D12_HEAP_FLAG_NONE, &d, t.state, nullptr, IID_PPV_ARGS(&t.res)),
       "font tex");
    for (int i = 0; i < 1024 * 384; i++)
        slots[0].mapped[i] = ((uint8_t *)bits)[i * 4];
    D3D12_TEXTURE_COPY_LOCATION src{}, dst{};
    src.pResource = slots[0].upload.Get();
    src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    src.PlacedFootprint.Footprint = {d.Format, 1024, 384, 1, 1024};
    dst.pResource = t.res.Get();
    dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    cmd->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
    transition(t, readState);
    SelectObject(dc, oldFont);
    SelectObject(dc, old);
    DeleteObject(face);
    DeleteObject(displayFace);
    DeleteObject(bm);
    DeleteDC(dc);
}
Resource Renderer::stageMaterials(Pack pack) {
    bool skyMap=pack==Pack::Sky, compressor=pack==Pack::Compressor;
    auto& target=skyMap?sky:compressor?compressorFinish:surfaces;
    std::ifstream f(data / (skyMap?"dusk.sky":compressor?"compressor.dct":"surface.dct"), std::ios::binary);
    uint32_t header[4]{};
    f.read((char *)header, sizeof(header));
    if (!f || (skyMap ? (header[0]!=0x31594b53||header[1]!=2048||header[2]!=1024||header[3]!=12) :
        (header[0] != 0x31544344 || header[1] != (compressor?1024u:512u) || header[2] != (compressor?11u:10u) || header[3] != (compressor?3u:6u))))
        throw std::runtime_error("Invalid or missing material/sky pack");
    D3D12_RESOURCE_DESC d{};
    d.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    d.Width = header[1];d.Height=skyMap?1024:header[1];
    d.MipLevels = skyMap?12:static_cast<UINT16>(header[2]);
    d.DepthOrArraySize = skyMap?1:static_cast<UINT16>(header[3]);
    d.SampleDesc.Count = 1;
    d.Format = skyMap?DXGI_FORMAT_R9G9B9E5_SHAREDEXP:DXGI_FORMAT_B8G8R8A8_UNORM;
    auto heap = heapProps(D3D12_HEAP_TYPE_DEFAULT);
    target.state = D3D12_RESOURCE_STATE_COPY_DEST;
    hr(device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &d, target.state, nullptr,
                                       IID_PPV_ARGS(&target.res)),
       "surface array");
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT layouts[60];
    UINT64 total = 0;
    int slices=d.MipLevels*d.DepthOrArraySize;device->GetCopyableFootprints(&d, 0, slices, 0, layouts, nullptr, nullptr, &total);
    auto staging = buffer(total, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ);
    uint8_t *ptr;
    hr(staging->Map(0, nullptr, (void **)&ptr), "map materials");
    for (int i = 0; i < slices; i++) {
        auto layout = layouts[i];
        auto &foot = layout.Footprint;
        for (UINT y = 0; y < foot.Height; y++)
            f.read((char *)ptr + layout.Offset + y * foot.RowPitch, foot.Width * 4);
        D3D12_TEXTURE_COPY_LOCATION src{}, dst{};
        src.pResource = staging.Get();
        src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        src.PlacedFootprint = layout;
        dst.pResource = target.res.Get();
        dst.SubresourceIndex = i;
        cmd->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
    }
    if (!f)
        throw std::runtime_error("Truncated material pack");
    staging->Unmap(0, nullptr);
    transition(target, readState);
    D3D12_SHADER_RESOURCE_VIEW_DESC srv{};
    srv.Format = d.Format;
    srv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2DARRAY;
    srv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    srv.Texture2DArray.ArraySize = d.DepthOrArraySize;
    srv.Texture2DArray.MipLevels = d.MipLevels;
    if(skyMap){srv.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;srv.Texture2D.MipLevels=12;srv.Texture2D.PlaneSlice=0;srv.Texture2D.ResourceMinLODClamp=0;}
    device->CreateShaderResourceView(target.res.Get(), &srv, view(skyMap?19:compressor?20:18));
    return staging;
}
Renderer::Batch Renderer::batch(const Game &g, const Visuals &v, bool shadow) {
    for (auto &bin : bins)
        bin.clear();
    auto put = [&](const Part &p, uint64_t key) {
        Instance i = p.i;
        if (shadow && i.params.z)
            return;
        V delta = i.p.xyz() - v.camera.p;
        float r = .5f *
                  std::sqrt(dot(i.x.xyz(), i.x.xyz()) + dot(i.y.xyz(), i.y.xyz()) + dot(i.z.xyz(), i.z.xyz())),
              z = dot(delta, v.camera.a.f);
        float ty = v.camera.tanFov, tx = ty * width / height;
        if (!shadow && (z + r < .07f || std::abs(dot(delta, v.camera.a.r)) > z * tx + r * (1 + tx) ||
                        std::abs(dot(delta, v.camera.a.u)) > z * ty + r * (1 + ty)))
            return;
        if (key && !shadow) {
            auto it = prevInstances.find(key);
            if (it != prevInstances.end() && !fresh) {
                auto &old = it->second;
                i.oldX = old.x;
                i.oldY = old.y;
                i.oldZ = old.z;
                i.oldP = old.p;
            }
            prevInstances[key] = p.i;
        }
        bins[(int)p.mesh].push_back(i);
    };
    for (auto &p : g.world.scenery)
        put(p, 0);
    for (size_t j = 0; j < v.dynamic.size(); j++)
        put(v.dynamic[j], v.keys[j]);
    Batch b;
    for (int i = 0; i < meshCount; i++) {
        b.count[i] = (unsigned)bins[i].size();
        b.addr[i] = upload(bins[i].data(), bins[i].size() * sizeof(Instance));
    }
    return b;
}
void Renderer::draw(const Batch &b) {
    cmd->IASetVertexBuffers(0, 1, &vbv);
    cmd->IASetIndexBuffer(&ibv);
    for (int i = 0; i < meshCount; i++)
        if (b.count[i]) {
            cmd->SetGraphicsRootShaderResourceView(1, b.addr[i]);
            cmd->DrawIndexedInstanced(ranges[i].count, b.count[i], ranges[i].first, 0, 0);
        }
}
void Renderer::render(const Game &g, const Visuals &v, const UI &ui, float dt,
                      const std::filesystem::path &capture) {
    unsigned idx = chain->GetCurrentBackBufferIndex();
    cur = &slots[idx];
    wait(cur->fence);
    cur->used = 0;
    hr(cur->alloc->Reset(), "reset allocator");
    hr(cmd->Reset(cur->alloc.Get(), nullptr), "reset list");
    if (cur->fence) {
        D3D12_RANGE range{idx * 16, idx * 16 + 16};
        uint64_t *t;
        hr(clockResults->Map(0, &range, (void **)&t), "GPU timing map");
        gpuMs = (t[idx * 2 + 1] - t[idx * 2]) * 1000. / frequency;
        D3D12_RANGE no{0, 0};
        clockResults->Unmap(0, &no);
    }
    cmd->EndQuery(clockQueries.Get(), D3D12_QUERY_TYPE_TIMESTAMP, idx * 2);
    int viewer=g.observing()?g.watch:0;
    if (lastMode != g.mode || lastViewer != viewer) {
        fresh = true;
        prevInstances.clear();
    }
    lastMode = g.mode;
    lastViewer = viewer;
    const Camera &cam = v.camera;
    Camera old = fresh ? cam : previous;
    float aspect = (float)width / height;
    static const float hx[] = {.5f, .25f, .75f, .125f, .625f, .375f, .875f, .0625f},
                       hy[] = {.3333f, .6667f, .1111f, .4444f, .7778f, .2222f, .5556f, .8889f};
    int n = frameNo % 8;
    float jx = g.cfg[Taa] ? (hx[n] - .5f) * 2 / width : 0, jy = g.cfg[Taa] ? (hy[n] - .5f) * 2 / height : 0;
    Constants c{{cam.p, cam.tanFov},
                {cam.a.r, aspect},
                {cam.a.u, 0},
                {cam.a.f, 0},
                {old.p, old.tanFov},
                {old.a.r, aspect},
                {old.a.u, 0},
                {old.a.f, 0},
                {(float)width, (float)height, jx, jy},
                {jitterX, jitterY, g.time, dt},
                {(float)v.lights.size(), (float)((width + 15) / 16), fresh ? 0.f : 1.f, g.cfg[Quality]},
                {g.cfg[Ao] * g.cfg[AoPower], g.cfg[Ssr], g.cfg[BloomOn] * g.cfg[BloomPower], g.cfg[Exposure]},
                {g.cfg[Blur] * g.cfg[BlurPower], g.cfg[Focus], g.cfg[Dof], g.cfg[Taa]}};
    c.tuning = {g.cfg[AutoExpose], g.cfg[AdaptSpeed], g.cfg[TaaMix], g.cfg[ReflectPower]};
    for(size_t k=0;k<std::min<size_t>(8,g.enemies.size());k++)c.feet[k]={g.enemies[k].b.p,g.enemies[k].b.radius};
    c.optics.z *= g.cfg[FocusPower];
    auto cb = upload(&c, sizeof(c), 256), ls = upload(v.lights.data(), v.lights.size() * sizeof(Light)),
         fx = upload(v.particles.data(), v.particles.size() * sizeof(F4));
    auto shadow = batch(g, v, true), geo = batch(g, v, false);
    unsigned h = frameNo % 2;
    ID3D12DescriptorHeap *heaps[] = {views.Get()};
    cmd->SetDescriptorHeaps(1, heaps);
    cmd->SetGraphicsRootSignature(root.Get());
    cmd->SetComputeRootSignature(root.Get());
    cmd->SetGraphicsRootConstantBufferView(0, cb);
    cmd->SetComputeRootConstantBufferView(0, cb);
    cmd->SetGraphicsRootShaderResourceView(2, ls);
    cmd->SetComputeRootShaderResourceView(2, ls);
    cmd->SetGraphicsRootDescriptorTable(4, table(1 - h));
    cmd->SetComputeRootDescriptorTable(4, table(h));
    cmd->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    cmd->SetGraphicsRootDescriptorTable(9, table(2));
    auto depth = [&](int j, int d) {
        transition(targets[j], D3D12_RESOURCE_STATE_DEPTH_WRITE);
        cmd->ClearDepthStencilView(ds(d), D3D12_CLEAR_FLAG_DEPTH, 1, 0, 0, nullptr);
    };
    viewport(2048, 2048);
    depth(Sun, 1);
    auto depthView = ds(1);
    cmd->OMSetRenderTargets(0, nullptr, FALSE, &depthView);
    cmd->SetPipelineState(pipe[ShPass].Get());
    draw(shadow);
    transition(targets[Sun], readState);
    viewport(width, height);
    depth(Depth, 0);
    float zero[4]{};
    D3D12_CPU_DESCRIPTOR_HANDLE gb[3];
    for (int i = 0; i < 3; i++) {
        transition(targets[i], D3D12_RESOURCE_STATE_RENDER_TARGET);
        gb[i] = rt(frames + i);
        cmd->ClearRenderTargetView(gb[i], zero, 0, nullptr);
    }
    depthView = ds(0);
    cmd->OMSetRenderTargets(3, gb, FALSE, &depthView);
    cmd->SetPipelineState(pipe[GPass].Get());
    draw(geo);
    for (int i = 0; i < 4; i++)
        transition(targets[i], readState);
    transition(tiles, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    cmd->SetPipelineState(pipe[Cull].Get());
    cmd->SetComputeRootUnorderedAccessView(5, tiles.res->GetGPUVirtualAddress());
    cmd->Dispatch((width + 15) / 16, (height + 15) / 16, 1);
    transition(tiles, readState);
    cmd->SetGraphicsRootShaderResourceView(3, tiles.res->GetGPUVirtualAddress());
    auto full = [&](int target, int pipeline) {
        transition(targets[target], D3D12_RESOURCE_STATE_RENDER_TARGET);
        auto dest = rt(frames + target);
        cmd->OMSetRenderTargets(1, &dest, FALSE, nullptr);
        cmd->SetPipelineState(pipe[pipeline].Get());
        cmd->DrawInstanced(3, 1, 0, 0);
    };
    full(HDR, LPass);
    {
        transition(targets[Depth], D3D12_RESOURCE_STATE_DEPTH_READ | D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        auto dest = rt(frames + HDR);
        depthView = ds(2);
        cmd->OMSetRenderTargets(1, &dest, FALSE, &depthView);
        drawParts = g.world.glass;
        std::sort(drawParts.begin(), drawParts.end(),
                  [&](auto &a, auto &b) { return dot(a.i.p.xyz(), cam.a.f) > dot(b.i.p.xyz(), cam.a.f); });
        cmd->SetPipelineState(pipe[GlassPass].Get());
        for (const auto &p : drawParts) {
            Batch b{};
            b.count[0] = 1;
            b.addr[0] = upload(&p.i, sizeof(p.i));
            draw(b);
        }
        if (!v.particles.empty()) {
            cmd->SetGraphicsRootShaderResourceView(8, fx);
            cmd->SetPipelineState(pipe[PpPass].Get());
            cmd->DrawInstanced(6, (UINT)v.particles.size() / 2, 0, 0);
        }
        if(!v.clouds.empty()){
            cmd->SetGraphicsRootShaderResourceView(8,upload(v.clouds.data(),v.clouds.size()*sizeof(Visuals::Cloud)));
            cmd->SetPipelineState(pipe[SmokePass].Get());
            cmd->DrawInstanced(6,(UINT)v.clouds.size(),0,0);
        }
        transition(targets[Depth], readState);
    }
    transition(targets[HDR], readState);
    transition(targets[H0 + 1 - h], readState);
    full(H0 + h, TPass);
    transition(targets[H0 + h], readState);
    cmd->SetGraphicsRootDescriptorTable(4, table(h));
    transition(exposure, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    cmd->SetPipelineState(pipe[Adapt].Get());
    cmd->SetComputeRootUnorderedAccessView(6, exposure.res->GetGPUVirtualAddress());
    cmd->Dispatch(1, 1, 1);
    transition(exposure, readState);
    cmd->SetGraphicsRootShaderResourceView(7, exposure.res->GetGPUVirtualAddress());
    if (c.post.z > 0) {
        viewport(std::max(1, width / 4), std::max(1, height / 4));
        full(Glow, BPass);
    }
    transition(targets[Glow], readState);
    viewport(width, height);
    auto &back = backbuf[idx];
    transition(back, D3D12_RESOURCE_STATE_RENDER_TARGET);
    auto dest = rt(idx);
    cmd->OMSetRenderTargets(1, &dest, FALSE, nullptr);
    cmd->SetPipelineState(pipe[FPass].Get());
    cmd->DrawInstanced(3, 1, 0, 0);
    if (!ui.vertices.empty()) {
        D3D12_VERTEX_BUFFER_VIEW b{upload(ui.vertices.data(), ui.vertices.size() * sizeof(UIVertex)),
                                   (UINT)(ui.vertices.size() * sizeof(UIVertex)), sizeof(UIVertex)};
        cmd->IASetVertexBuffers(0, 1, &b);
        cmd->SetPipelineState(pipe[UiPass].Get());
        cmd->DrawInstanced((UINT)ui.vertices.size(), 1, 0, 0);
    }
    Resource readback;
    unsigned stride = (width * 4 + 255) & ~255u;
    if (!capture.empty()) {
        readback = buffer((size_t)stride * height, D3D12_HEAP_TYPE_READBACK, D3D12_RESOURCE_STATE_COPY_DEST);
        transition(back, D3D12_RESOURCE_STATE_COPY_SOURCE);
        D3D12_TEXTURE_COPY_LOCATION src{}, dst{};
        src.pResource = back.res.Get();
        dst.pResource = readback.Get();
        dst.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        dst.PlacedFootprint.Footprint = {rgba, (UINT)width, (UINT)height, 1, stride};
        cmd->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
    }
    transition(back, D3D12_RESOURCE_STATE_PRESENT);
    cmd->EndQuery(clockQueries.Get(), D3D12_QUERY_TYPE_TIMESTAMP, idx * 2 + 1);
    cmd->ResolveQueryData(clockQueries.Get(), D3D12_QUERY_TYPE_TIMESTAMP, idx * 2, 2, clockResults.Get(),
                          idx * 16);
    hr(cmd->Close(), "frame close");
    ID3D12CommandList *lists[] = {cmd.Get()};
    queue->ExecuteCommandLists(1, lists);
    const int interval = g.cfg[Vsync] != 0 ? 1 : 0;
    const UINT presentFlags = !interval && swapFlags ? DXGI_PRESENT_ALLOW_TEARING : 0;
    const HRESULT result = chain->Present(interval, presentFlags);
    hr(result, "present");
    if (interval != lastSyncInterval) {
        lastSyncInterval = interval;
        resetFrameRate();
        log("Present: interval=" + std::to_string(interval) + ", ALLOW_TEARING=" + (presentFlags ? "1" : "0"));
    }
    if (result == S_OK) {
        const auto now = Clock::now();
        if (sampleStart == Clock::time_point{}) {
            sampleStart = now;
        } else {
            ++sampleFrames;
            const double elapsed = std::chrono::duration<double>(now - sampleStart).count();
            if (elapsed >= 1.0) {
                measuredFps = static_cast<int>(std::lround(sampleFrames / elapsed));
                sampleFrames = 0;
                sampleStart = now;
            }
        }
    } else {
        resetFrameRate(); // An occluded present is a status, not a visible application frame.
    }
    hr(queue->Signal(fence.Get(), ++ticket), "frame fence");
    cur->fence = ticket;
    if (readback) {
        wait(ticket);
        uint8_t *bytes = nullptr;
        hr(readback->Map(0, nullptr, (void **)&bytes), "readback");
        BITMAPFILEHEADER fh{};
        BITMAPINFOHEADER bi{};
        bi.biSize = sizeof(bi);
        bi.biWidth = width;
        bi.biHeight = -height;
        bi.biPlanes = 1;
        bi.biBitCount = 32;
        fh.bfType = 0x4D42;
        fh.bfOffBits = sizeof(fh) + sizeof(bi);
        fh.bfSize = fh.bfOffBits + width * height * 4;
        std::ofstream f(capture, std::ios::binary);
        f.write((char *)&fh, sizeof(fh));
        f.write((char *)&bi, sizeof(bi));
        std::vector<uint8_t> row(width * 4);
        for (int y = 0; y < height; y++) {
            memcpy(row.data(), bytes + y * stride, row.size());
            for (int x = 0; x < width; x++)
                std::swap(row[x * 4], row[x * 4 + 2]);
            f.write((char *)row.data(), row.size());
        }
        readback->Unmap(0, nullptr);
        if (!f)
            throw std::runtime_error("capture write failed");
    }
    previous = cam;
    jitterX = jx;
    jitterY = jy;
    fresh = false;
    ++frameNo;
    if (debug)
        validate();
}
} // namespace dc
