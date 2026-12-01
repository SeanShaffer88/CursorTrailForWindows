#include "tray.hpp"
#include "messages.hpp"
#include "resource.h"

#include <algorithm>
#include <cwchar>
#include <iterator>

namespace ct {
namespace {
constexpr UINT kTrayId = 1;
constexpr UINT kToggle = 100, kSettings = 101, kExit = 102, kOpenConfig = 103, kStartup = 104, kPresetBase = 200;
constexpr UINT preset_id(Preset preset) { return kPresetBase + static_cast<UINT>(preset); }
constexpr COLORREF kText = RGB(235, 219, 178);
constexpr COLORREF kMuted = RGB(168, 153, 132);
constexpr COLORREF kBackground = RGB(40, 40, 40);
constexpr COLORREF kHover = RGB(75, 48, 43);
std::wstring widen(const std::string& s) { return std::wstring(s.begin(), s.end()); }
int scaled(int n) { return MulDiv(n, static_cast<int>(GetDpiForSystem()), 96); }
void fill(HDC dc, RECT rect, COLORREF color) {
    HBRUSH brush = CreateSolidBrush(color); FillRect(dc, &rect, brush); DeleteObject(brush);
}
}

Tray::Tray(HWND owner, HINSTANCE instance, UiDelegate& delegate)
    : owner_(owner), instance_(instance), delegate_(delegate) {
    icon_ = static_cast<HICON>(LoadImageW(instance_, MAKEINTRESOURCEW(IDI_CURSORTRAIL), IMAGE_ICON,
                                         scaled(16), scaled(16), LR_SHARED));
    if (!icon_) icon_ = LoadIconW(nullptr, IDI_APPLICATION);
}
Tray::~Tray() { remove(); }
void Tray::fill_notify(NOTIFYICONDATAW& data) const {
    data = {};
    data.cbSize = sizeof(data); data.hWnd = owner_; data.uID = kTrayId;
    data.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP | NIF_SHOWTIP;
    data.uCallbackMessage = kTrayMessage; data.hIcon = icon_;
    Config config = delegate_.current_config();
    std::wstring tip = L"CursorTrail — ";
    tip += config.enabled ? L"enabled" : L"paused";
    tip += L"\n" + widen(config.toggle_hotkey);
    if (!delegate_.hotkey_available()) tip += L" (unavailable)";
    std::wcsncpy(data.szTip, tip.c_str(), std::size(data.szTip) - 1);
    data.szTip[std::size(data.szTip) - 1] = L'\0';
}
bool Tray::add() {
    NOTIFYICONDATAW data{}; fill_notify(data);
    if (!Shell_NotifyIconW(NIM_ADD, &data) && !Shell_NotifyIconW(NIM_MODIFY, &data)) {
        added_ = false;
        return false;
    }
    added_ = true;
    data.uVersion = NOTIFYICON_VERSION_4;
    Shell_NotifyIconW(NIM_SETVERSION, &data);
    return true;
}
void Tray::remove() {
    if (!added_) return;
    NOTIFYICONDATAW data{}; data.cbSize = sizeof(data); data.hWnd = owner_; data.uID = kTrayId;
    Shell_NotifyIconW(NIM_DELETE, &data);
    added_ = false;
}
void Tray::update() {
    if (!added_) return;
    NOTIFYICONDATAW data{}; fill_notify(data);
    Shell_NotifyIconW(NIM_MODIFY, &data);
}
void Tray::on_callback(LPARAM lparam) {
    UINT event = LOWORD(lparam);
    if (event == WM_CONTEXTMENU) menu();
    else if (event == NIN_SELECT || event == NIN_KEYSELECT || event == WM_LBUTTONDBLCLK) delegate_.show_settings();
}
void Tray::add_item(HMENU menu_handle, UINT id, const wchar_t* label, const std::wstring& detail,
                    COLORREF dot, HMENU submenu, bool separator, bool disabled, bool checked) {
    auto item = std::make_unique<MenuItem>();
    item->id = id; item->label = label; item->detail = detail; item->dot = dot;
    item->accessible_label = item->label;
    if (!detail.empty()) item->accessible_label += L" — " + detail;
    item->separator = separator; item->submenu = submenu != nullptr;
    MENUITEMINFOW info{};
    info.cbSize = sizeof(info);
    info.fMask = MIIM_FTYPE | MIIM_ID | MIIM_DATA | MIIM_STRING | MIIM_STATE;
    info.fType = MFT_OWNERDRAW;
    info.fState = (disabled ? MFS_DISABLED : MFS_ENABLED) | (checked ? MFS_CHECKED : MFS_UNCHECKED);
    info.wID = id; info.dwItemData = reinterpret_cast<ULONG_PTR>(item.get());
    info.dwTypeData = item->accessible_label.data();
    if (submenu) { info.fMask |= MIIM_SUBMENU; info.hSubMenu = submenu; }
    InsertMenuItemW(menu_handle, GetMenuItemCount(menu_handle), TRUE, &info);
    menu_items_.push_back(std::move(item));
}
void Tray::menu() {
    Config config = delegate_.current_config();
    bool startup = false;
    std::wstring startup_error;
    const bool startup_available = delegate_.query_launch_with_windows(startup, startup_error);
    HMENU root = CreatePopupMenu(), presets = CreatePopupMenu();
    if (!root || !presets) { if (root) DestroyMenu(root); if (presets) DestroyMenu(presets); return; }
    HBRUSH menu_brush = CreateSolidBrush(kBackground);
    MENUINFO mi{}; mi.cbSize = sizeof(mi); mi.fMask = MIM_BACKGROUND; mi.hbrBack = menu_brush;
    SetMenuInfo(root, &mi); SetMenuInfo(presets, &mi);
    menu_items_.clear();
    add_item(root, kToggle, config.enabled ? L"Pause trail" : L"Enable trail",
             delegate_.hotkey_available() ? widen(config.toggle_hotkey) : L"Shortcut unavailable",
             config.enabled ? RGB(184, 187, 38) : RGB(146, 131, 116));
    add_item(presets, preset_id(Preset::ReducedEffects), L"Subtle (reduced effects)", L"", RGB(184, 187, 38));
    add_item(presets, preset_id(Preset::Expressive), L"Expressive", L"Glow + sparks on", RGB(251, 73, 52));
    add_item(presets, 0, L"", L"", 0, nullptr, true);
    add_item(presets, preset_id(Preset::CrimsonArc), L"Crimson Arc", L"", RGB(251, 73, 52));
    add_item(presets, preset_id(Preset::ArcaneViolet), L"Arcane Violet", L"", RGB(177, 98, 246));
    add_item(presets, preset_id(Preset::FelEmerald), L"Fel Emerald", L"", RGB(119, 222, 69));
    add_item(presets, preset_id(Preset::SolarGold), L"Solar Gold", L"", RGB(250, 189, 47));
    add_item(presets, preset_id(Preset::FrostRibbon), L"Frost Ribbon", L"", RGB(131, 211, 255));
    add_item(root, 0, L"Quick presets", L"", RGB(251, 73, 52), presets);
    add_item(root, 0, L"", L"", 0, nullptr, true);
    add_item(root, kStartup, L"Launch with Windows", startup_available ? (startup ? L"On" : L"Off") : L"Unavailable",
             startup && startup_available ? RGB(184, 187, 38) : RGB(146, 131, 116), nullptr, false, false,
             startup && startup_available);
    add_item(root, kOpenConfig, L"Open config folder", L"", RGB(168, 153, 132));
    add_item(root, kSettings, L"Settings…", L"", RGB(168, 153, 132));
    add_item(root, kExit, L"Exit", L"", RGB(168, 153, 132));
    POINT cursor{}; GetCursorPos(&cursor);
    SetForegroundWindow(owner_);
    UINT command = TrackPopupMenuEx(root, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON,
                                    cursor.x, cursor.y, owner_, nullptr);
    PostMessageW(owner_, WM_NULL, 0, 0);
    DestroyMenu(root);  // destroys the attached submenu as well
    DeleteObject(menu_brush);
    menu_items_.clear();
    if (command == kToggle) { config.enabled = !config.enabled; delegate_.update_config(config); }
    else if (command == kSettings) delegate_.show_settings();
    else if (command == kOpenConfig) delegate_.open_config_folder();
    else if (command == kStartup) {
        if (startup_available) delegate_.set_launch_with_windows(!startup);
        else {
            std::wstring message = L"Could not read Launch with Windows. Check the Task Scheduler service and your account's permissions.";
            if (!startup_error.empty()) message += L"\n\n" + startup_error;
            MessageBoxW(owner_, message.c_str(), L"CursorTrail", MB_OK | MB_ICONWARNING);
        }
    }
    else if (command == kExit) delegate_.request_exit();
    else if (command >= kPresetBase && command < kPresetBase + kPresetCount) {
        apply_preset(config, static_cast<Preset>(command - kPresetBase));
        delegate_.update_config(config);
    }
}
bool Tray::measure(MEASUREITEMSTRUCT* measure) {
    if (!measure || measure->CtlType != ODT_MENU || !measure->itemData) return false;
    auto* item = reinterpret_cast<MenuItem*>(measure->itemData);
    measure->itemWidth = scaled(!item->detail.empty() ? 320 : item->submenu ? 275 : 215);
    measure->itemHeight = scaled(item->separator ? 10 : 36);
    return true;
}
bool Tray::draw(DRAWITEMSTRUCT* draw_info) {
    if (!draw_info || draw_info->CtlType != ODT_MENU || !draw_info->itemData) return false;
    auto* item = reinterpret_cast<MenuItem*>(draw_info->itemData);
    HDC dc = draw_info->hDC;
    RECT rect = draw_info->rcItem;
    fill(dc, rect, (draw_info->itemState & ODS_SELECTED) ? kHover : kBackground);
    if (item->separator) {
        RECT line = rect; line.left += scaled(15); line.right -= scaled(15);
        line.top = (rect.top + rect.bottom) / 2; line.bottom = line.top + std::max(1, scaled(1));
        fill(dc, line, RGB(80, 73, 69)); return true;
    }
    const int cx = rect.left + scaled(17), cy = (rect.top + rect.bottom) / 2;
    HBRUSH dot = CreateSolidBrush(item->dot); HGDIOBJ old_brush = SelectObject(dc, dot);
    HGDIOBJ old_pen = SelectObject(dc, GetStockObject(NULL_PEN));
    Ellipse(dc, cx - scaled(3), cy - scaled(3), cx + scaled(4), cy + scaled(4));
    SelectObject(dc, old_pen); SelectObject(dc, old_brush); DeleteObject(dot);
    HFONT font = CreateFontW(-scaled(13), 0, 0, 0, FW_MEDIUM, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                             OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    HGDIOBJ old_font = SelectObject(dc, font); SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, (draw_info->itemState & (ODS_DISABLED | ODS_GRAYED)) ? kMuted : kText);
    RECT label = rect; label.left += scaled(31); label.right -= scaled(18);
    if (!item->detail.empty()) label.right -= scaled(125);
    DrawTextW(dc, item->label.c_str(), -1, &label, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    if (!item->detail.empty()) {
        SetTextColor(dc, kMuted); RECT detail = rect; detail.right -= scaled(13); detail.left += scaled(130);
        DrawTextW(dc, item->detail.c_str(), -1, &detail, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    }
    if (item->submenu) {
        SetTextColor(dc, kMuted); RECT arrow = rect; arrow.right -= scaled(10);
        DrawTextW(dc, L"›", -1, &arrow, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }
    SelectObject(dc, old_font); DeleteObject(font);
    return true;
}
}  // namespace ct
