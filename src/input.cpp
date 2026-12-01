#include "input.hpp"

namespace ct {

std::int64_t qpc_now() {
    LARGE_INTEGER value{};
    QueryPerformanceCounter(&value);
    return value.QuadPart;
}

std::int64_t qpc_frequency() {
    LARGE_INTEGER value{};
    QueryPerformanceFrequency(&value);
    return value.QuadPart;
}

bool RawInput::register_for(HWND window) {
    RAWINPUTDEVICE device{};
    device.usUsagePage = 0x01;
    device.usUsage = 0x02;
    device.dwFlags = RIDEV_INPUTSINK;
    device.hwndTarget = window;
    if (!RegisterRawInputDevices(&device, 1, sizeof(device))) return false;
    window_ = window;
    return true;
}

void RawInput::unregister() {
    if (!window_) return;
    RAWINPUTDEVICE device{};
    device.usUsagePage = 0x01;
    device.usUsage = 0x02;
    device.dwFlags = RIDEV_REMOVE;
    device.hwndTarget = nullptr;
    RegisterRawInputDevices(&device, 1, sizeof(device));
    window_ = nullptr;
}

void RawInput::reset(bool enabled, std::uint64_t epoch) {
    publisher_.reset(enabled, epoch);
    POINT p{};
    // Seed the first stroke at the real desktop cursor, not a (0, 0) default.
    if (enabled && GetCursorPos(&p) && publisher_.observe(static_cast<float>(p.x), static_cast<float>(p.y), qpc_now()))
        SetEvent(wake_event_);
}

void RawInput::on_input(HRAWINPUT raw_input) {
    if (!publisher_.enabled()) return;
    RAWINPUT input{};
    UINT size = sizeof(input);
    UINT received = GetRawInputData(raw_input, RID_INPUT, &input, &size, sizeof(RAWINPUTHEADER));
    if (received == static_cast<UINT>(-1) || received < sizeof(RAWINPUTHEADER) || input.header.dwType != RIM_TYPEMOUSE)
        return;
    POINT current{};
    if (!GetCursorPos(&current)) return;
    // GetCursorPos supplies physical virtual-desktop coordinates for both relative and absolute mice.
    const auto when = qpc_now();
    bool wake = publisher_.observe(static_cast<float>(current.x), static_cast<float>(current.y), when);
    constexpr USHORT down = RI_MOUSE_LEFT_BUTTON_DOWN | RI_MOUSE_RIGHT_BUTTON_DOWN | RI_MOUSE_MIDDLE_BUTTON_DOWN |
                            RI_MOUSE_BUTTON_4_DOWN | RI_MOUSE_BUTTON_5_DOWN;
    if (input.data.mouse.usButtonFlags & down)
        wake = publisher_.click(static_cast<float>(current.x), static_cast<float>(current.y), when) || wake;
    if (wake) SetEvent(wake_event_);
}

}  // namespace ct
