#pragma once

#include "trail.hpp"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>

namespace ct {

DesktopBounds virtual_desktop();

class Overlay {
public:
    bool create(HINSTANCE instance, HWND owner, std::wstring& error);
    void show();
    void hide();
    void reposition(DesktopBounds bounds);
    void destroy();
    HWND window() const { return window_; }
private:
    static LRESULT CALLBACK window_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
    HWND window_ = nullptr;
    HWND owner_ = nullptr;
};

}  // namespace ct
