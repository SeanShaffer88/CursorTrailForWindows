#pragma once

#include "ui_delegate.hpp"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>

namespace ct {

class Settings {
public:
    Settings(HINSTANCE instance, HWND owner, UiDelegate& delegate);
    ~Settings();
    bool show();
    void refresh();
    void destroy();
    bool capturing_hotkey() const { return capturing_hotkey_; }
    void accept_current_hotkey();
private:
    static LRESULT CALLBACK window_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
    LRESULT handle(UINT message, WPARAM wparam, LPARAM lparam);
    void paint(HDC dc);
    void click(int x, int y);
    void drag_to(int x);
    void key_down(WPARAM key);
    void apply(const Config& config);
    int scale(int n) const;
    HINSTANCE instance_;
    HWND owner_, window_ = nullptr;
    UiDelegate& delegate_;
    UINT dpi_ = 96;
    int editing_color_ = 0;  // 0: main view, 1: primary, 2: core
    int dragging_ = 0;       // 1–3: effect sliders, 4–6: RGB sliders
    int focus_ = 0;
    bool keyboard_focus_ = false;
    bool capturing_hotkey_ = false;
    std::wstring shortcut_hint_;
};

}  // namespace ct
