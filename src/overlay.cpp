#include "overlay.hpp"
#include "messages.hpp"

#include <algorithm>

namespace ct {
namespace {
constexpr wchar_t kOverlayClass[] = L"CursorTrail.Overlay";
constexpr UINT_PTR kTopmostTimer = 1;
}

DesktopBounds virtual_desktop() {
    return {GetSystemMetrics(SM_XVIRTUALSCREEN), GetSystemMetrics(SM_YVIRTUALSCREEN),
            std::max(1, GetSystemMetrics(SM_CXVIRTUALSCREEN)),
            std::max(1, GetSystemMetrics(SM_CYVIRTUALSCREEN))};
}

bool Overlay::create(HINSTANCE instance, HWND owner, std::wstring& error) {
    owner_ = owner;
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.hInstance = instance;
    wc.lpfnWndProc = window_proc;
    wc.lpszClassName = kOverlayClass;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        error = L"Could not register the overlay window class."; return false;
    }
    DesktopBounds b = virtual_desktop();
    constexpr DWORD ex = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW |
                         WS_EX_NOACTIVATE | WS_EX_NOREDIRECTIONBITMAP;
    window_ = CreateWindowExW(ex, kOverlayClass, L"CursorTrail overlay", WS_POPUP,
                              b.x, b.y, b.width, b.height, nullptr, nullptr, instance, this);
    if (!window_) { error = L"Could not create the desktop overlay window."; return false; }
    // A layered window must be initialized before it can become visible. Pixels
    // themselves come exclusively from the premultiplied DirectComposition visual.
    if (!SetLayeredWindowAttributes(window_, 0, 255, LWA_ALPHA)) {
        error = L"Could not initialize overlay transparency.";
        destroy(); return false;
    }
    SetTimer(window_, kTopmostTimer, 3000, nullptr);
    return true;
}
void Overlay::show() {
    if (window_) SetWindowPos(window_, HWND_TOPMOST, 0, 0, 0, 0,
                              SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
}
void Overlay::hide() {
    if (window_) ShowWindow(window_, SW_HIDE);
}
void Overlay::reposition(DesktopBounds b) {
    if (window_) SetWindowPos(window_, HWND_TOPMOST, b.x, b.y, b.width, b.height,
                              SWP_NOACTIVATE | SWP_NOOWNERZORDER);
}
void Overlay::destroy() {
    if (window_) {
        KillTimer(window_, kTopmostTimer);
        DestroyWindow(window_);
        window_ = nullptr;
    }
}

LRESULT CALLBACK Overlay::window_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    Overlay* self = reinterpret_cast<Overlay*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        self = static_cast<Overlay*>(reinterpret_cast<CREATESTRUCTW*>(lparam)->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    switch (message) {
        case WM_NCHITTEST: return HTTRANSPARENT;
        case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: { PAINTSTRUCT ps{}; BeginPaint(hwnd, &ps); EndPaint(hwnd, &ps); return 0; }
        case WM_WINDOWPOSCHANGING:
            reinterpret_cast<WINDOWPOS*>(lparam)->flags |= SWP_NOACTIVATE;
            break;
        case WM_DISPLAYCHANGE:
        case WM_DPICHANGED:
            if (self && self->owner_) PostMessageW(self->owner_, kDisplayChanged, 0, 0);
            return 0;
        case WM_TIMER:
            if (wparam == kTopmostTimer && IsWindowVisible(hwnd))
                SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                             SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
            return 0;
    }
    return DefWindowProcW(hwnd, message, wparam, lparam);
}
}  // namespace ct
