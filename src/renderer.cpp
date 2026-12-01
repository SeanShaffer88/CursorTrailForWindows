#include "renderer.hpp"
#include "messages.hpp"
#include "shader.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <cwchar>
#include <future>
#include <limits>
#include <sstream>
#include <utility>
#include <vector>

#include <objbase.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <dcomp.h>
#include <dwmapi.h>
#include <dxgi1_2.h>

namespace ct {
namespace {

template <typename T> class ComPtr {
public:
    ComPtr() = default;
    ~ComPtr() { reset(); }
    ComPtr(const ComPtr&) = delete;
    ComPtr& operator=(const ComPtr&) = delete;
    T* get() const { return p_; }
    T* operator->() const { return p_; }
    T** put() { reset(); return &p_; }
    void reset() { if (p_) { p_->Release(); p_ = nullptr; } }
private:
    T* p_ = nullptr;
};

std::wstring hr_error(const wchar_t* operation, HRESULT hr) {
    wchar_t code[16]{};
    swprintf(code, 16, L"0x%08lX", static_cast<unsigned long>(hr));
    return std::wstring(operation) + L" failed (" + code + L").";
}



struct alignas(16) Constants {
    float width, height, glow, glow_enabled;
    float primary[4];
    float core[4];
};
static_assert(sizeof(Constants) % 16 == 0);

class Graphics {
public:
    bool initialize(HWND hwnd, DesktopBounds bounds, std::wstring& error);
    bool resize(DesktopBounds bounds, std::wstring& error);
    bool draw(const std::vector<Vertex>& vertices, const Config& config, DesktopBounds bounds, std::wstring& error);
    void shutdown();
    ~Graphics() { shutdown(); }
private:
    bool make_target(std::wstring& error);
    bool make_shaders(std::wstring& error);
    bool ensure_vertices(std::size_t count, std::wstring& error);
    ComPtr<ID3D11Device> device_;
    ComPtr<ID3D11DeviceContext> context_;
    ComPtr<IDXGISwapChain1> swap_chain_;
    ComPtr<IDCompositionDevice> composition_;
    ComPtr<IDCompositionTarget> target_;
    ComPtr<IDCompositionVisual> visual_;
    ComPtr<ID3D11RenderTargetView> render_target_;
    ComPtr<ID3D11VertexShader> vertex_shader_;
    ComPtr<ID3D11PixelShader> pixel_shader_;
    ComPtr<ID3D11InputLayout> layout_;
    ComPtr<ID3D11BlendState> blend_;
    ComPtr<ID3D11RasterizerState> rasterizer_;
    ComPtr<ID3D11Buffer> constants_;
    ComPtr<ID3D11Buffer> vertices_;
    std::size_t vertex_capacity_ = 0;
};

bool Graphics::make_shaders(std::wstring& error) {
    ComPtr<ID3DBlob> vs, ps, diagnostics;
    HRESULT hr = D3DCompile(kShader, std::strlen(kShader), "CursorTrail", nullptr, nullptr, "VSMain", "vs_4_0",
                            D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, vs.put(), diagnostics.put());
    if (FAILED(hr)) {
        error = hr_error(L"Vertex shader compilation", hr);
        if (diagnostics.get()) {
            auto p = static_cast<const char*>(diagnostics->GetBufferPointer());
            error += L"\n" + std::wstring(p, p + diagnostics->GetBufferSize());
        }
        return false;
    }
    hr = D3DCompile(kShader, std::strlen(kShader), "CursorTrail", nullptr, nullptr, "PSMain", "ps_4_0",
                    D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, ps.put(), diagnostics.put());
    if (FAILED(hr)) {
        error = hr_error(L"Pixel shader compilation", hr);
        if (diagnostics.get()) {
            auto p = static_cast<const char*>(diagnostics->GetBufferPointer());
            error += L"\n" + std::wstring(p, p + diagnostics->GetBufferSize());
        }
        return false;
    }
    hr = device_->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(), nullptr, vertex_shader_.put());
    if (FAILED(hr)) { error = hr_error(L"CreateVertexShader", hr); return false; }
    hr = device_->CreatePixelShader(ps->GetBufferPointer(), ps->GetBufferSize(), nullptr, pixel_shader_.put());
    if (FAILED(hr)) { error = hr_error(L"CreatePixelShader", hr); return false; }
    constexpr D3D11_INPUT_ELEMENT_DESC elements[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 8, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 1, DXGI_FORMAT_R32_FLOAT, 0, 16, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 2, DXGI_FORMAT_R32_FLOAT, 0, 20, D3D11_INPUT_PER_VERTEX_DATA, 0},
    };
    static_assert(sizeof(Vertex) == 24);
    hr = device_->CreateInputLayout(elements, static_cast<UINT>(std::size(elements)), vs->GetBufferPointer(),
                                    vs->GetBufferSize(), layout_.put());
    if (FAILED(hr)) { error = hr_error(L"CreateInputLayout", hr); return false; }
    D3D11_BLEND_DESC blend{};
    auto& rt = blend.RenderTarget[0];
    rt.BlendEnable = TRUE;
    rt.SrcBlend = D3D11_BLEND_SRC_ALPHA;
    rt.DestBlend = D3D11_BLEND_ONE;
    rt.BlendOp = D3D11_BLEND_OP_ADD;
    rt.SrcBlendAlpha = D3D11_BLEND_ONE;
    rt.DestBlendAlpha = D3D11_BLEND_ONE;
    rt.BlendOpAlpha = D3D11_BLEND_OP_ADD;
    rt.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    hr = device_->CreateBlendState(&blend, blend_.put());
    if (FAILED(hr)) { error = hr_error(L"CreateBlendState", hr); return false; }
    D3D11_RASTERIZER_DESC raster{};
    raster.FillMode = D3D11_FILL_SOLID;
    raster.CullMode = D3D11_CULL_NONE; // curved ribbons can reverse winding on tight turns
    raster.DepthClipEnable = TRUE;
    hr = device_->CreateRasterizerState(&raster, rasterizer_.put());
    if (FAILED(hr)) { error = hr_error(L"CreateRasterizerState", hr); return false; }
    D3D11_BUFFER_DESC cb{};
    cb.ByteWidth = sizeof(Constants);
    cb.Usage = D3D11_USAGE_DEFAULT;
    cb.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    hr = device_->CreateBuffer(&cb, nullptr, constants_.put());
    if (FAILED(hr)) { error = hr_error(L"CreateBuffer (constants)", hr); return false; }
    return true;
}

bool Graphics::initialize(HWND hwnd, DesktopBounds bounds, std::wstring& error) {
    shutdown();
    if (bounds.width <= 0 || bounds.height <= 0) { error = L"The virtual desktop has no drawable area."; return false; }
    constexpr D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
    D3D_FEATURE_LEVEL selected{};
    HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                                    levels, static_cast<UINT>(std::size(levels)), D3D11_SDK_VERSION,
                                    device_.put(), &selected, context_.put());
    if (FAILED(hr)) { error = hr_error(L"Hardware D3D11 device creation", hr); return false; }
    ComPtr<IDXGIDevice1> dxgi_device;
    hr = device_->QueryInterface(__uuidof(IDXGIDevice1), reinterpret_cast<void**>(dxgi_device.put()));
    if (FAILED(hr)) { error = hr_error(L"QueryInterface IDXGIDevice1", hr); return false; }
    dxgi_device->SetMaximumFrameLatency(1);
    ComPtr<IDXGIAdapter> adapter;
    hr = dxgi_device->GetAdapter(adapter.put());
    if (FAILED(hr)) { error = hr_error(L"GetAdapter", hr); return false; }
    ComPtr<IDXGIFactory2> factory;
    hr = adapter->GetParent(__uuidof(IDXGIFactory2), reinterpret_cast<void**>(factory.put()));
    if (FAILED(hr)) { error = hr_error(L"Get DXGI factory", hr); return false; }
    DXGI_SWAP_CHAIN_DESC1 desc{};
    desc.Width = static_cast<UINT>(bounds.width);
    desc.Height = static_cast<UINT>(bounds.height);
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount = 2;
    desc.Scaling = DXGI_SCALING_STRETCH;
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    desc.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
    hr = factory->CreateSwapChainForComposition(device_.get(), &desc, nullptr, swap_chain_.put());
    // Microsoft's CreateSwapChainForComposition documentation requires FLIP_SEQUENTIAL.
    // Prefer the requested FLIP_DISCARD on Windows 11, but preserve functionality on
    // drivers/runtimes that enforce the documented restriction.
    if (FAILED(hr)) {
        desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
        hr = factory->CreateSwapChainForComposition(device_.get(), &desc, nullptr, swap_chain_.put());
    }
    if (FAILED(hr)) { error = hr_error(L"CreateSwapChainForComposition", hr); return false; }
    hr = DCompositionCreateDevice(dxgi_device.get(), __uuidof(IDCompositionDevice),
                                  reinterpret_cast<void**>(composition_.put()));
    if (FAILED(hr)) { error = hr_error(L"DCompositionCreateDevice", hr); return false; }
    hr = composition_->CreateTargetForHwnd(hwnd, TRUE, target_.put());
    if (FAILED(hr)) { error = hr_error(L"CreateTargetForHwnd", hr); return false; }
    hr = composition_->CreateVisual(visual_.put());
    if (FAILED(hr)) { error = hr_error(L"CreateVisual", hr); return false; }
    hr = visual_->SetContent(swap_chain_.get());
    if (SUCCEEDED(hr)) hr = target_->SetRoot(visual_.get());
    if (SUCCEEDED(hr)) hr = composition_->Commit();
    if (FAILED(hr)) { error = hr_error(L"Attach DirectComposition visual", hr); return false; }
    return make_target(error) && make_shaders(error);
}

bool Graphics::make_target(std::wstring& error) {
    ComPtr<ID3D11Texture2D> buffer;
    HRESULT hr = swap_chain_->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(buffer.put()));
    if (FAILED(hr)) { error = hr_error(L"GetBuffer", hr); return false; }
    hr = device_->CreateRenderTargetView(buffer.get(), nullptr, render_target_.put());
    if (FAILED(hr)) { error = hr_error(L"CreateRenderTargetView", hr); return false; }
    return true;
}

bool Graphics::resize(DesktopBounds bounds, std::wstring& error) {
    if (bounds.width <= 0 || bounds.height <= 0) { error = L"The virtual desktop has no drawable area."; return false; }
    context_->OMSetRenderTargets(0, nullptr, nullptr);
    render_target_.reset();
    context_->Flush();
    HRESULT hr = swap_chain_->ResizeBuffers(0, static_cast<UINT>(bounds.width), static_cast<UINT>(bounds.height),
                                             DXGI_FORMAT_UNKNOWN, 0);
    if (FAILED(hr)) { error = hr_error(L"ResizeBuffers", hr); return false; }
    return make_target(error);
}

bool Graphics::ensure_vertices(std::size_t count, std::wstring& error) {
    if (count <= vertex_capacity_) return true;
    std::size_t capacity = std::max<std::size_t>(1024, vertex_capacity_);
    while (capacity < count) capacity *= 2;
    if (capacity > std::numeric_limits<UINT>::max() / sizeof(Vertex)) {
        error = L"The trail vertex buffer exceeded the D3D11 size limit."; return false;
    }
    D3D11_BUFFER_DESC desc{};
    desc.ByteWidth = static_cast<UINT>(capacity * sizeof(Vertex));
    desc.Usage = D3D11_USAGE_DYNAMIC;
    desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    HRESULT hr = device_->CreateBuffer(&desc, nullptr, vertices_.put());
    if (FAILED(hr)) { vertex_capacity_ = 0; error = hr_error(L"CreateBuffer (vertices)", hr); return false; }
    vertex_capacity_ = capacity;
    return true;
}

bool Graphics::draw(const std::vector<Vertex>& vertices, const Config& config, DesktopBounds bounds, std::wstring& error) {
    ID3D11RenderTargetView* target = render_target_.get();
    context_->OMSetRenderTargets(1, &target, nullptr);
    constexpr float transparent[4] = {0, 0, 0, 0};
    context_->ClearRenderTargetView(target, transparent);
    if (!vertices.empty()) {
        if (!ensure_vertices(vertices.size(), error)) return false;
        D3D11_MAPPED_SUBRESOURCE mapped{};
        HRESULT hr = context_->Map(vertices_.get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
        if (FAILED(hr)) { error = hr_error(L"Map vertex buffer", hr); return false; }
        std::memcpy(mapped.pData, vertices.data(), vertices.size() * sizeof(Vertex));
        context_->Unmap(vertices_.get(), 0);
        Constants c{};
        c.width = static_cast<float>(bounds.width); c.height = static_cast<float>(bounds.height);
        c.glow = config.glow_enabled ? std::clamp(config.glow_intensity, 0.0f, 2.0f) : 0.0f;
        c.glow_enabled = config.glow_enabled ? 1.0f : 0.0f;
        c.primary[0] = config.primary.r / 255.0f; c.primary[1] = config.primary.g / 255.0f; c.primary[2] = config.primary.b / 255.0f; c.primary[3] = 1;
        c.core[0] = config.core.r / 255.0f; c.core[1] = config.core.g / 255.0f; c.core[2] = config.core.b / 255.0f; c.core[3] = 1;
        context_->UpdateSubresource(constants_.get(), 0, nullptr, &c, 0, 0);
        D3D11_VIEWPORT viewport{0, 0, static_cast<float>(bounds.width), static_cast<float>(bounds.height), 0, 1};
        context_->RSSetViewports(1, &viewport);
        context_->RSSetState(rasterizer_.get());
        context_->IASetInputLayout(layout_.get());
        context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        UINT stride = sizeof(Vertex), offset = 0;
        ID3D11Buffer* vb = vertices_.get();
        context_->IASetVertexBuffers(0, 1, &vb, &stride, &offset);
        context_->VSSetShader(vertex_shader_.get(), nullptr, 0);
        context_->PSSetShader(pixel_shader_.get(), nullptr, 0);
        ID3D11Buffer* cb = constants_.get();
        context_->VSSetConstantBuffers(0, 1, &cb);
        context_->PSSetConstantBuffers(0, 1, &cb);
        constexpr float blend_factor[4] = {0, 0, 0, 0};
        context_->OMSetBlendState(blend_.get(), blend_factor, 0xffffffffu);
        context_->Draw(static_cast<UINT>(vertices.size()), 0);
    }
    HRESULT hr = swap_chain_->Present(1, 0);
    if (FAILED(hr)) { error = hr_error(L"Present", hr); return false; }
    // Also pace the composition path when Present is allowed to queue immediately.
    // This call blocks until DWM has processed a compositor frame.
    DwmFlush();
    return true;
}

void Graphics::shutdown() {
    if (target_.get()) target_->SetRoot(nullptr);
    if (visual_.get()) visual_->SetContent(nullptr);
    if (composition_.get()) {
        if (SUCCEEDED(composition_->Commit())) composition_->WaitForCommitCompletion();
    }
    if (context_.get()) context_->ClearState();
    render_target_.reset(); vertices_.reset(); constants_.reset(); rasterizer_.reset(); blend_.reset(); layout_.reset();
    pixel_shader_.reset(); vertex_shader_.reset();
    visual_.reset(); target_.reset(); composition_.reset(); swap_chain_.reset();
    // D3D11 defers destruction of flip chains; flush after releasing every view
    // and chain reference so a device-loss recovery can create a new tree.
    if (context_.get()) context_->Flush();
    context_.reset(); device_.reset(); vertex_capacity_ = 0;
}

bool same_size(DesktopBounds a, DesktopBounds b) { return a.width == b.width && a.height == b.height; }
}  // namespace

Renderer::Renderer(HWND overlay, HWND owner, MouseQueue& queue) : overlay_(overlay), owner_(owner), queue_(queue) {
    wake_event_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
}
Renderer::~Renderer() { stop(); if (wake_event_) CloseHandle(wake_event_); }

bool Renderer::start(const Config& config, DesktopBounds bounds, std::uint64_t epoch, std::wstring& error) {
    if (!wake_event_) { error = L"Could not create the render wake event."; return false; }
    {
        std::lock_guard lock(mutex_);
        state_ = {config, bounds, epoch, 1, false};
    }
    std::promise<std::wstring> ready;
    auto result = ready.get_future();
    try {
        worker_ = std::thread([this, ready = std::move(ready)]() mutable {
            HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
            if (FAILED(com)) { ready.set_value(hr_error(L"Render thread COM initialization", com)); return; }
            bool announced = false;
            try {
                State local;
                { std::lock_guard lock(mutex_); local = state_; }
                Graphics graphics;
                std::wstring failure;
                if (!graphics.initialize(overlay_, local.bounds, failure)) {
                    ready.set_value(failure);
                    announced = true;
                } else {
                    std::vector<Vertex> vertices;
                    if (!graphics.draw(vertices, local.config, local.bounds, failure)) {
                        ready.set_value(failure);
                        announced = true;
                    } else {
                        ready.set_value(L"");
                        announced = true;
                        TrailModel model;
                        bool visible = false;
                        std::uint64_t show_after_frame = 0;
                        const double frequency = static_cast<double>(qpc_frequency());
                        for (;;) {
                            State latest;
                            { std::lock_guard lock(mutex_); latest = state_; }
                            if (latest.stop) break;
                            bool clear_frame = false;
                            if (latest.revision != local.revision) {
                                if (!same_size(latest.bounds, local.bounds)) {
                                    if (!graphics.resize(latest.bounds, failure)) {
                                        graphics.shutdown();
                                        if (!graphics.initialize(overlay_, latest.bounds, failure)) break;
                                    }
                                    clear_frame = true;
                                }
                                if (latest.epoch != local.epoch) {
                                    model.clear(); clear_frame = true;
                                    show_after_frame = latest.config.enabled ? latest.epoch : 0;
                                }
                                local = latest;
                            }
                            MouseSample raw;
                            while (queue_.pop(raw)) {
                                if (local.config.enabled && raw.epoch == local.epoch) {
                                    if (raw.left_click) model.pulse({raw.x, raw.y}, raw.qpc / frequency, local.config);
                                    else model.add({{raw.x, raw.y}, raw.qpc / frequency}, local.config);
                                }
                            }
                            if (queue_.take_overflow() && local.config.enabled) {
                                POINT cursor{};
                                const double snapshot_time = qpc_now() / frequency;
                                if (GetCursorPos(&cursor)) {
                                    model.add({{static_cast<float>(cursor.x), static_cast<float>(cursor.y)},
                                               snapshot_time}, local.config);
                                }
                            }
                            const double now = qpc_now() / frequency;
                            model.update(now, local.config);
                            if (local.config.enabled) model.build(now, local.config, local.bounds, vertices);
                            else vertices.clear();
                            bool has_geometry = !vertices.empty();
                            if (has_geometry || visible || clear_frame || (local.config.enabled && !local.config.idle_fps_sleep)) {
                                if (!graphics.draw(vertices, local.config, local.bounds, failure)) {
                                    graphics.shutdown();
                                    if (!graphics.initialize(overlay_, local.bounds, failure)) break;
                                    model.clear(); visible = false;
                                    vertices.clear();
                                    if (!graphics.draw(vertices, local.config, local.bounds, failure)) break;
                                    if (show_after_frame) {
                                        PostMessageW(owner_, kOverlayReady, static_cast<WPARAM>(show_after_frame), 0);
                                        show_after_frame = 0;
                                    }
                                    continue;
                                }
                                if (show_after_frame) {
                                    PostMessageW(owner_, kOverlayReady, static_cast<WPARAM>(show_after_frame), 0);
                                    show_after_frame = 0;
                                }
                                visible = has_geometry;
                            }
                            if (!has_geometry && (!local.config.enabled || local.config.idle_fps_sleep)) {
                                // The last transparent frame has already been presented. No draw calls
                                // are made while idle, and input/settings/resize/exit wake this event.
                                WaitForSingleObject(wake_event_, INFINITE);
                            }
                        }
                        State final_state;
                        { std::lock_guard lock(mutex_); final_state = state_; }
                        if (!final_state.stop && !failure.empty()) {
                            { std::lock_guard lock(mutex_); error_ = failure; }
                            PostMessageW(owner_, kRendererFailed, 0, 0);
                        }
                    }
                }
            } catch (const std::exception& ex) {
                std::string detail = ex.what();
                std::wstring message = L"Renderer exception: " + std::wstring(detail.begin(), detail.end());
                if (!announced) ready.set_value(message);
                else { std::lock_guard lock(mutex_); error_ = message; PostMessageW(owner_, kRendererFailed, 0, 0); }
            } catch (...) {
                if (!announced) ready.set_value(L"Unexpected renderer error.");
                else { std::lock_guard lock(mutex_); error_ = L"Unexpected renderer error."; PostMessageW(owner_, kRendererFailed, 0, 0); }
            }
            CoUninitialize();
        });
    } catch (const std::exception&) { error = L"Could not start the render thread."; return false; }
    error = result.get();
    if (!error.empty()) { if (worker_.joinable()) worker_.join(); return false; }
    return true;
}

void Renderer::configure(const Config& config, DesktopBounds bounds, std::uint64_t epoch) {
    {
        std::lock_guard lock(mutex_);
        state_.config = config; state_.bounds = bounds; state_.epoch = epoch; ++state_.revision;
    }
    if (wake_event_) SetEvent(wake_event_);
}
void Renderer::stop() {
    if (!worker_.joinable()) return;
    { std::lock_guard lock(mutex_); state_.stop = true; }
    if (wake_event_) SetEvent(wake_event_);
    worker_.join();
}
std::wstring Renderer::last_error() const { std::lock_guard lock(mutex_); return error_; }

}  // namespace ct
