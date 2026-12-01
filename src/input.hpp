#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace ct {

// Single producer (the Win32 message thread), single consumer (the render thread).
// A full queue drops the new sample rather than racing the consumer over an old slot.
template <typename T, std::size_t Capacity>
class SpscRing {
    static_assert(Capacity > 1);
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free, "64-bit lock-free atomics are required");
    static_assert(std::is_trivially_copyable_v<T>);
public:
    bool push(const T& value) noexcept {
        const auto write = write_.load(std::memory_order_relaxed);
        if (write - read_.load(std::memory_order_acquire) >= Capacity) return false;
        slots_[write % Capacity] = value;
        write_.store(write + 1, std::memory_order_release);
        return true;
    }
    bool pop(T& value) noexcept {
        const auto read = read_.load(std::memory_order_relaxed);
        if (read == write_.load(std::memory_order_acquire)) return false;
        value = slots_[read % Capacity];
        read_.store(read + 1, std::memory_order_release);
        return true;
    }
private:
    std::array<T, Capacity> slots_{};
    alignas(64) std::atomic<std::uint64_t> write_{0};
    alignas(64) std::atomic<std::uint64_t> read_{0};
};

struct MouseSample {
    float x = 0, y = 0;
    std::int64_t qpc = 0;
    std::uint64_t epoch = 0;
    bool left_click = false;
};
// Overflow never overwrites a slot the consumer may be reading. Instead the
// consumer resynchronizes to GetCursorPos once after draining the queue.
class MouseQueue {
    static_assert(std::atomic<bool>::is_always_lock_free);
public:
    bool push(const MouseSample& sample) noexcept {
        if (ring_.push(sample)) return true;
        overflow_.store(true, std::memory_order_release);
        return false;
    }
    bool pop(MouseSample& sample) noexcept { return ring_.pop(sample); }
    bool take_overflow() noexcept { return overflow_.exchange(false, std::memory_order_acq_rel); }
private:
    SpscRing<MouseSample, 8192> ring_;
    std::atomic<bool> overflow_{false};
};

// Maintains the last real desktop position even after the renderer has gone
// idle. The first movement after a pause gets a fresh anchor, so a single raw
// packet can still form a visible stroke instead of starting at its endpoint.
class SamplePublisher {
public:
    SamplePublisher(MouseQueue& queue, std::int64_t frequency)
        : queue_(queue), frequency_(frequency > 0 ? frequency : 1) {}
    void reset(bool enabled, std::uint64_t epoch) noexcept {
        enabled_ = enabled; epoch_ = epoch; have_last_ = false;
    }
    bool enabled() const noexcept { return enabled_; }
    bool observe(float x, float y, std::int64_t qpc) noexcept {
        if (!enabled_) return false;
        if (have_last_ && (qpc <= last_qpc_ || (x == last_x_ && y == last_y_))) return false;
        if (have_last_ && qpc - last_qpc_ > frequency_ / 12) {
            const std::int64_t lookback = frequency_ / 120 > 0 ? frequency_ / 120 : 1;
            const std::int64_t anchor_qpc = qpc - lookback;
            if (anchor_qpc > last_qpc_ && anchor_qpc < qpc)
                queue_.push({last_x_, last_y_, anchor_qpc, epoch_});
        }
        queue_.push({x, y, qpc, epoch_});
        last_x_ = x; last_y_ = y; last_qpc_ = qpc; have_last_ = true;
        return true;  // wake the renderer even when the bounded queue overflowed
    }
    // A click is an independent event even if the cursor did not move.
    bool click(float x, float y, std::int64_t qpc) noexcept {
        if (!enabled_) return false;
        queue_.push({x, y, qpc, epoch_, true});
        return true;
    }
private:
    MouseQueue& queue_;
    std::int64_t frequency_, last_qpc_ = 0;
    float last_x_ = 0, last_y_ = 0;
    std::uint64_t epoch_ = 0;
    bool enabled_ = false, have_last_ = false;
};

#ifdef _WIN32
}  // namespace ct
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
namespace ct {

std::int64_t qpc_now();
std::int64_t qpc_frequency();

class RawInput {
public:
    RawInput(MouseQueue& queue, HANDLE wake_event) : publisher_(queue, qpc_frequency()), wake_event_(wake_event) {}
    bool register_for(HWND window);
    void unregister();
    // Call on the message thread after every enable/disable or coordinate-space reset.
    void reset(bool enabled, std::uint64_t epoch);
    void on_input(HRAWINPUT raw_input);
private:
    SamplePublisher publisher_;
    HANDLE wake_event_ = nullptr;
    HWND window_ = nullptr;
};
#endif

}  // namespace ct
