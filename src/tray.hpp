#pragma once

#include "ui_delegate.hpp"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#include <memory>
#include <string>
#include <vector>

namespace ct {

class Tray {
public:
    Tray(HWND owner, HINSTANCE instance, UiDelegate& delegate);
    ~Tray();
    bool add();
    void remove();
    void update();
    void on_callback(LPARAM lparam);
    bool measure(MEASUREITEMSTRUCT* item);
    bool draw(DRAWITEMSTRUCT* item);
private:
    struct MenuItem {
        UINT id = 0;
        std::wstring label, detail, accessible_label;
        COLORREF dot = 0;
        bool separator = false, submenu = false;
    };
    void menu();
    void add_item(HMENU menu, UINT id, const wchar_t* label, const std::wstring& detail,
                  COLORREF dot, HMENU submenu = nullptr, bool separator = false, bool disabled = false, bool checked = false);
    void fill_notify(NOTIFYICONDATAW& data) const;
    HWND owner_;
    HINSTANCE instance_;
    UiDelegate& delegate_;
    HICON icon_ = nullptr;
    bool added_ = false;
    std::vector<std::unique_ptr<MenuItem>> menu_items_;
};

}  // namespace ct
