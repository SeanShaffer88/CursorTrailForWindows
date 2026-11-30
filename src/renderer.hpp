#pragma once

#include "config.hpp"
#include "input.hpp"
#include "trail.hpp"

#include <mutex>
#include <string>
#include <thread>

namespace ct {

// D3D/DComp and all trail state live exclusively on the render thread. The Win32
// message thread only publishes immutable snapshots and raw-input samples.
class Renderer {
public:
    Renderer(HWND overlay, HWND owner, MouseQueue& queue);
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;
    bool start(const Config& config, DesktopBounds bounds, std::uint64_t epoch, std::wstring& error);
    void configure(const Config& config, DesktopBounds bounds, std::uint64_t epoch);
    void stop();
    HANDLE wake_event() const { return wake_event_; }
    std::wstring last_error() const;
private:
    struct State {
        Config config;
        DesktopBounds bounds;
        std::uint64_t epoch = 0;
        std::uint64_t revision = 0;
        bool stop = false;
    };
    HWND overlay_, owner_;
    MouseQueue& queue_;
    HANDLE wake_event_ = nullptr;
    mutable std::mutex mutex_;
    State state_;
    std::wstring error_;
    std::thread worker_;
};

}  // namespace ct
