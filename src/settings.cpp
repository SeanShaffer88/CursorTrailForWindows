#include "settings.hpp"
#include "resource.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>
#include <windowsx.h>

namespace ct {
namespace {
constexpr wchar_t kSettingsClass[] = L"CursorTrail.Settings";
constexpr int kWidth = 440, kHeight = 810;
constexpr COLORREF kBg = RGB(29, 32, 33);
constexpr COLORREF kSurface = RGB(40, 40, 40);
constexpr COLORREF kRaised = RGB(50, 48, 47);
constexpr COLORREF kBorder = RGB(80, 73, 69);
constexpr COLORREF kText = RGB(235, 219, 178);
constexpr COLORREF kMuted = RGB(168, 153, 132);
constexpr COLORREF kRed = RGB(251, 73, 52);
constexpr COLORREF kDeepRed = RGB(204, 36, 29);
constexpr COLORREF kGreen = RGB(184, 187, 38);
struct Box { int l, t, r, b; };
bool inside(Box b, int x, int y) { return x >= b.l && x < b.r && y >= b.t && y < b.b; }
UINT fitted_dpi(UINT monitor_dpi, RECT work) {
    const long available_width = std::max(1L, work.right - work.left - 16);
    const long available_height = std::max(1L, work.bottom - work.top - 16);
    const auto fit = static_cast<UINT>(std::max(48L, std::min(available_width * 96 / kWidth,
                                                            available_height * 96 / kHeight)));
    return std::min(monitor_dpi ? monitor_dpi : 96u, fit);
}
COLORREF rgb(Color c) { return RGB(c.r, c.g, c.b); }
std::wstring widen(const std::string& s) { return std::wstring(s.begin(), s.end()); }

class Painter {
public:
    Painter(HDC dc, UINT dpi) : dc_(dc), dpi_(dpi) { SetBkMode(dc_, TRANSPARENT); }
    int s(int n) const { return MulDiv(n, static_cast<int>(dpi_), 96); }
    RECT rect(Box b) const { return {s(b.l), s(b.t), s(b.r), s(b.b)}; }
    void fill(Box b, COLORREF color) {
        RECT r = rect(b); HBRUSH brush = CreateSolidBrush(color); FillRect(dc_, &r, brush); DeleteObject(brush);
    }
    void round(Box b, COLORREF background, COLORREF border = CLR_INVALID, int radius = 9) {
        RECT r = rect(b);
        HBRUSH brush = CreateSolidBrush(background);
        HPEN pen = border == CLR_INVALID ? static_cast<HPEN>(GetStockObject(NULL_PEN)) : CreatePen(PS_SOLID, std::max(1, s(1)), border);
        HGDIOBJ old_b = SelectObject(dc_, brush), old_p = SelectObject(dc_, pen);
        RoundRect(dc_, r.left, r.top, r.right, r.bottom, s(radius), s(radius));
        SelectObject(dc_, old_p); SelectObject(dc_, old_b);
        if (border != CLR_INVALID) DeleteObject(pen);
        DeleteObject(brush);
    }
    void circle(int x, int y, int radius, COLORREF color, COLORREF border = CLR_INVALID) {
        HBRUSH brush = CreateSolidBrush(color);
        HPEN pen = border == CLR_INVALID ? static_cast<HPEN>(GetStockObject(NULL_PEN)) : CreatePen(PS_SOLID, std::max(1, s(1)), border);
        HGDIOBJ old_b = SelectObject(dc_, brush), old_p = SelectObject(dc_, pen);
        Ellipse(dc_, s(x - radius), s(y - radius), s(x + radius), s(y + radius));
        SelectObject(dc_, old_p); SelectObject(dc_, old_b);
        if (border != CLR_INVALID) DeleteObject(pen);
        DeleteObject(brush);
    }
    void text(Box b, const std::wstring& value, int size, COLORREF color, int weight = FW_NORMAL,
              UINT flags = DT_LEFT | DT_VCENTER | DT_SINGLELINE) {
        HFONT font = CreateFontW(-s(size), 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                 OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        HGDIOBJ old = SelectObject(dc_, font);
        SetTextColor(dc_, color); RECT r = rect(b);
        DrawTextW(dc_, value.c_str(), -1, &r, flags | DT_NOPREFIX | DT_END_ELLIPSIS);
        SelectObject(dc_, old); DeleteObject(font);
    }
    void slider(int y, float value, COLORREF accent = kRed) {
        value = std::clamp(value, 0.0f, 1.0f);
        constexpr int left = 34, right = 406;
        fill({left, y - 2, right, y + 2}, kBorder);
        int x = left + static_cast<int>(std::lround((right - left) * value));
        fill({left, y - 2, x, y + 2}, accent);
        circle(x, y, 6, kText, accent);
    }
private:
    HDC dc_; UINT dpi_;
};

constexpr std::array<Color, 16> kPalette = {{
    {251,73,52}, {177,98,246}, {119,222,69}, {250,189,47},
    {131,211,255}, {255,126,185}, {255,143,69}, {235,219,178},
    {204,36,29}, {111,82,204}, {42,165,121}, {215,153,33},
    {69,133,198}, {211,134,155}, {255,245,228}, {255,255,255}
}};
const Box kModeButtons[3] = {{28, 111, 150, 145}, {159, 111, 281, 145}, {290, 111, 412, 145}};
constexpr Box kStylesEntry = {228, 74, 412, 104};
const int kEffectSliders[4] = {220, 276, 332, 388};
const int kRgbSliders[3] = {379, 435, 491};
const int kStyleSliders[3] = {400, 456, 512};
constexpr Box kStyleRings = {28, 556, 412, 607};
constexpr Box kStyleDone = {16, 738, 424, 782};
constexpr TrailMode kStyleModes[kTrailModeCount] = {
    TrailMode::Ribbon, TrailMode::Dotted, TrailMode::Orbit, TrailMode::Comet, TrailMode::Neon,
    TrailMode::Ink, TrailMode::Pixel, TrailMode::Sparkle, TrailMode::Sparks, TrailMode::Hybrid, TrailMode::None
};
const wchar_t* const kStyleNames[kTrailModeCount] = {
    L"Ribbon", L"Dotted path", L"Orbiting", L"Comet", L"Neon tube",
    L"Ink / brush", L"Pixel trail", L"Sparkle trail", L"Sparks", L"Hybrid", L"No trail"
};
Box style_box(int i) {
    const int left = i % 2 ? 228 : 28, top = 116 + (i / 2) * 38;
    return {left, top, left + 184, top + 32};
}
int style_index(TrailMode mode) {
    for (int i = 0; i < kTrailModeCount; ++i) if (kStyleModes[i] == mode) return i;
    return 0;
}
constexpr Box kColorBoxes[2] = {{28, 462, 212, 502}, {228, 462, 412, 502}};
constexpr Box kGlowToggle = {28, 557, 116, 593};
constexpr Box kSparksToggle = {121, 557, 210, 593};
constexpr Box kReduced = {215, 557, 303, 593};
constexpr Box kExpressive = {308, 557, 412, 593};
constexpr Box kIdle = {16, 617, 424, 668};
constexpr Box kShortcut = {16, 676, 424, 728};
constexpr Box kPause = {16, 738, 143, 782};
constexpr Box kDefaults = {153, 738, 286, 782};
constexpr Box kClose = {296, 738, 424, 782};
constexpr Box kColorDone = {16, 738, 424, 782};
enum MainFocus {
    kRibbonFocus, kSparksModeFocus, kHybridFocus, kStylesFocus, kDurationFocus, kThicknessFocus, kIntensityFocus,
    kLengthFocus, kPrimaryFocus, kCoreFocus, kGlowFocus, kSparksFocus, kReducedFocus, kExpressiveFocus, kIdleFocus,
    kShortcutFocus, kPauseFocus, kDefaultsFocus, kCloseFocus, kMainFocusCount
};
enum StyleFocus {
    kStyleSizeFocus = kTrailModeCount, kStyleSpacingFocus, kStyleSpeedFocus, kStyleRingsFocus, kStyleDoneFocus,
    kStyleFocusCount
};
}

Settings::Settings(HINSTANCE instance, HWND owner, UiDelegate& delegate)
    : instance_(instance), owner_(owner), delegate_(delegate) {}
Settings::~Settings() { destroy(); }
int Settings::scale(int n) const { return MulDiv(n, static_cast<int>(dpi_), 96); }

bool Settings::show() {
    if (!window_) {
        WNDCLASSEXW wc{}; wc.cbSize = sizeof(wc); wc.hInstance = instance_;
        wc.lpfnWndProc = window_proc; wc.lpszClassName = kSettingsClass;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return false;
        POINT cursor{}; GetCursorPos(&cursor);
        MONITORINFO info{}; info.cbSize = sizeof(info);
        if (!GetMonitorInfoW(MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST), &info))
            SystemParametersInfoW(SPI_GETWORKAREA, 0, &info.rcWork, 0);
        window_ = CreateWindowExW(WS_EX_TOOLWINDOW, kSettingsClass, L"CursorTrail settings", WS_POPUP | WS_SYSMENU,
                                  info.rcWork.left, info.rcWork.top, kWidth, kHeight, owner_, nullptr, instance_, this);
        if (!window_) return false;
        dpi_ = fitted_dpi(GetDpiForWindow(window_), info.rcWork);
        int width = scale(kWidth), height = scale(kHeight);
        int x = info.rcWork.left + std::max(0L, (info.rcWork.right - info.rcWork.left - width) / 2);
        int y = info.rcWork.top + std::max(0L, (info.rcWork.bottom - info.rcWork.top - height) / 2);
        SetWindowPos(window_, HWND_TOP, x, y, width, height, SWP_NOACTIVATE);
    }
    editing_color_ = 0; editing_styles_ = false; dragging_ = 0; focus_ = -1; keyboard_focus_ = false;
    capturing_hotkey_ = false; shortcut_hint_.clear(); accessible_title_.clear();
    SetWindowTextW(window_, L"CursorTrail settings");
    ShowWindow(window_, SW_SHOWNORMAL);
    SetForegroundWindow(window_); SetFocus(window_); InvalidateRect(window_, nullptr, FALSE);
    return true;
}
void Settings::refresh() {
    if (window_) {
        InvalidateRect(window_, nullptr, FALSE);
        if (keyboard_focus_) announce_focus();
    }
}
void Settings::destroy() { if (window_) { DestroyWindow(window_); window_ = nullptr; } }
void Settings::accept_current_hotkey() {
    capturing_hotkey_ = false;
    shortcut_hint_.clear();
    refresh();
}
void Settings::apply(const Config& config) { delegate_.update_config(config); refresh(); }

void Settings::paint(HDC dc) {
    Painter p(dc, dpi_);
    Config c = delegate_.current_config();
    p.fill({0, 0, kWidth, kHeight}, kBg);
    p.fill({0, 0, kWidth, 2}, kDeepRed);
    p.round({16, 13, 50, 47}, RGB(68, 38, 34), RGB(110, 51, 43), 9);
    HICON icon = static_cast<HICON>(LoadImageW(instance_, MAKEINTRESOURCEW(IDI_CURSORTRAIL), IMAGE_ICON,
                                              scale(24), scale(24), LR_SHARED));
    if (icon) DrawIconEx(dc, scale(21), scale(18), icon, scale(24), scale(24), 0, nullptr, DI_NORMAL);
    p.text({59, 12, 250, 34}, L"CursorTrail", 18, kText, FW_BOLD);
    p.text({60, 34, 250, 49}, L"DESKTOP OVERLAY", 9, kMuted, FW_SEMIBOLD);
    p.round({297, 18, 369, 43}, c.enabled ? RGB(48, 54, 38) : RGB(54, 49, 44));
    p.circle(309, 30, 3, c.enabled ? kGreen : kMuted);
    p.text({318, 18, 366, 43}, c.enabled ? L"LIVE" : L"PAUSED", 10, c.enabled ? kGreen : kMuted, FW_BOLD);
    p.round({389, 15, 424, 47}, kSurface, kBorder, 7);
    p.text({389, 15, 424, 46}, L"×", 20, kMuted, FW_NORMAL, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    if (!editing_color_ && !editing_styles_) {
        p.round({16, 68, 424, 159}, kSurface, kBorder);
        p.text({28, 78, 185, 101}, L"TRAIL MODE", 10, kMuted, FW_BOLD);
        p.round(kStylesEntry, kRaised, keyboard_focus_ && focus_ == kStylesFocus ? kText : kBorder, 7);
        p.text(kStylesEntry, std::wstring(L"Styles: ") + kStyleNames[style_index(c.mode)] + L" ›", 10, kText, FW_SEMIBOLD,
               DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        const wchar_t* names[] = {L"Ribbon", L"Sparks", L"Hybrid"};
        const TrailMode modes[] = {TrailMode::Ribbon, TrailMode::Sparks, TrailMode::Hybrid};
        for (int i = 0; i < 3; ++i) {
            bool selected = c.mode == modes[i];
            bool focus = keyboard_focus_ && focus_ == i;
            p.round(kModeButtons[i], selected ? RGB(70, 42, 38) : kRaised, focus ? kText : selected ? kRed : kBorder, 7);
            p.text(kModeButtons[i], names[i], 12, selected ? RGB(255, 204, 190) : kText, FW_SEMIBOLD,
                   DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        if (!c.sparks_enabled && (c.mode == TrailMode::Sparks || c.mode == TrailMode::Hybrid))
            p.text({28, 145, 412, 158}, L"Sparks are off. Enable them below or choose Expressive.", 9, kMuted);
        p.round({16, 169, 424, 413}, kSurface, kBorder);
        const wchar_t* labels[] = {L"DURATION", L"THICKNESS", c.glow_enabled ? L"GLOW INTENSITY" : L"GLOW INTENSITY (OFF)", L"MAX TRAIL LENGTH"};
        const float values[] = {(c.fade_duration_ms - 100) / 1400.0f, (c.max_thickness_px - 2.0f) / 30.0f,
                                c.glow_intensity / 2.0f, (c.max_trail_length_px - kMinTrailLengthPx) /
                                static_cast<float>(kMaxTrailLengthPx - kMinTrailLengthPx)};
        for (int i = 0; i < 4; ++i) {
            int y = kEffectSliders[i];
            wchar_t value[48]{};
            if (i == 0) std::swprintf(value, std::size(value), L"%d ms", c.fade_duration_ms);
            else if (i == 1) std::swprintf(value, std::size(value), L"%.1f px", c.max_thickness_px);
            else if (i == 2) std::swprintf(value, std::size(value), L"%.1f×", c.glow_intensity);
            else std::swprintf(value, std::size(value), L"%d px", c.max_trail_length_px);
            p.text({30, y - 40, 240, y - 19}, labels[i], 10, kMuted, FW_BOLD);
            p.text({265, y - 40, 408, y - 19}, value, 13, kText, FW_SEMIBOLD, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            if (keyboard_focus_ && focus_ == kDurationFocus + i) p.round({25, y - 12, 415, y + 13}, kSurface, kRed, 6);
            p.slider(y, values[i]);
        }
        p.round({16, 423, 424, 514}, kSurface, kBorder);
        p.text({28, 433, 240, 452}, L"COLOR PALETTE", 10, kMuted, FW_BOLD);
        p.text({260, 433, 412, 452}, L"TAP TO CUSTOMIZE", 9, kMuted, FW_SEMIBOLD,
               DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        Color colors[] = {c.primary, c.core};
        for (int i = 0; i < 2; ++i) {
            Box box = kColorBoxes[i];
            p.round(box, kRaised, keyboard_focus_ && focus_ == kPrimaryFocus + i ? kRed : kBorder, 7);
            p.round({box.l + 7, box.t + 7, box.l + 33, box.b - 7}, rgb(colors[i]), CLR_INVALID, 5);
            p.text({box.l + 40, box.t + 3, box.r - 4, box.t + 19}, i == 0 ? L"PRIMARY" : L"HOT CORE", 9, kMuted, FW_BOLD);
            p.text({box.l + 40, box.t + 18, box.r - 4, box.b - 2}, widen(color_hex(colors[i])), 11, kText, FW_SEMIBOLD);
        }
        p.round({16, 524, 424, 607}, kSurface, kBorder);
        p.text({28, 530, 300, 551}, L"EFFECTS & QUICK PRESETS", 10, kMuted, FW_BOLD);
        auto effect_button = [&](Box box, const wchar_t* label, bool enabled, int focus) {
            p.round(box, enabled ? RGB(70, 42, 38) : kRaised,
                    keyboard_focus_ && focus_ == focus ? kText : enabled ? kRed : kBorder, 7);
            p.text(box, label, 11, kText, FW_SEMIBOLD, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        };
        effect_button(kGlowToggle, c.glow_enabled ? L"Glow: on" : L"Glow: off", c.glow_enabled, kGlowFocus);
        effect_button(kSparksToggle, c.sparks_enabled ? L"Sparks: on" : L"Sparks: off", c.sparks_enabled, kSparksFocus);
        effect_button(kReduced, L"Subtle", false, kReducedFocus);
        effect_button(kExpressive, L"Expressive", false, kExpressiveFocus);
        p.round(kIdle, kSurface, keyboard_focus_ && focus_ == kIdleFocus ? kRed : kBorder);
        p.text({30, 622, 260, 641}, L"Idle sleep", 12, kText, FW_SEMIBOLD);
        p.text({30, 640, 300, 659}, L"Stop drawing when the trail fades", 10, kMuted);
        p.round({365, 631, 410, 654}, c.idle_fps_sleep ? kDeepRed : kBorder, CLR_INVALID, 20);
        p.circle(c.idle_fps_sleep ? 399 : 376, 642, 8, c.idle_fps_sleep ? kText : kMuted);
        p.round(kShortcut, kSurface, keyboard_focus_ && focus_ == kShortcutFocus ? kRed : kBorder);
        p.text({30, 681, 215, 701}, L"Global shortcut", 12, kText, FW_SEMIBOLD);
        std::wstring hint = !shortcut_hint_.empty() ? shortcut_hint_ :
                            capturing_hotkey_ ? L"Press a shortcut · Esc to cancel" :
                            delegate_.hotkey_available() ? L"Click to record a new shortcut" : L"Unavailable · click to change";
        p.text({30, 699, 255, 720}, hint, 10, capturing_hotkey_ ? kRed : kMuted);
        p.text({249, 684, 410, 720}, capturing_hotkey_ ? L"RECORDING" : widen(c.toggle_hotkey), 11,
               capturing_hotkey_ ? kRed : kText, FW_SEMIBOLD, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        p.round(kPause, c.enabled ? RGB(76, 42, 38) : kDeepRed, keyboard_focus_ && focus_ == kPauseFocus ? kText : kRed, 8);
        p.text(kPause, c.enabled ? L"PAUSE TRAIL" : L"ENABLE TRAIL", 10, kText, FW_BOLD, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        p.round(kDefaults, kRaised, keyboard_focus_ && focus_ == kDefaultsFocus ? kRed : kBorder, 8);
        p.text(kDefaults, L"RESTORE DEFAULTS", 10, kText, FW_BOLD, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        p.round(kClose, kRaised, keyboard_focus_ && focus_ == kCloseFocus ? kRed : kBorder, 8);
        p.text(kClose, L"CLOSE", 10, kText, FW_BOLD, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        p.text({16, 786, 424, 806}, L"Tab: navigate  ·  Arrows: adjust  ·  Enter: select  ·  Esc: close", 9, kMuted,
               FW_NORMAL, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    } else if (editing_styles_) {
        p.round({16, 68, 424, 728}, kSurface, kBorder);
        p.text({28, 80, 260, 105}, L"TRAIL STYLES & MOTION", 11, kMuted, FW_BOLD);
        for (int i = 0; i < kTrailModeCount; ++i) {
            const Box box = style_box(i);
            const bool selected = c.mode == kStyleModes[i];
            p.round(box, selected ? RGB(70, 42, 38) : kRaised,
                    keyboard_focus_ && focus_ == i ? kText : selected ? kRed : kBorder, 7);
            p.text(box, kStyleNames[i], 11, selected ? RGB(255, 204, 190) : kText, FW_SEMIBOLD,
                   DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        p.text({228, 306, 412, 338}, L"RINGS CAN BE USED ALONE", 9, kMuted, FW_SEMIBOLD,
               DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        const wchar_t* labels[] = {L"DOT / PARTICLE SIZE", L"SPACING (LESS DENSE →)", L"SPEED SENSITIVITY"};
        const float values[] = {(c.particle_size_px - 2) / 30.0f, (c.particle_spacing_px - 4) / 96.0f,
                                c.speed_sensitivity / 2.0f};
        for (int i = 0; i < 3; ++i) {
            const int y = kStyleSliders[i];
            wchar_t value[48]{};
            if (i == 0) std::swprintf(value, std::size(value), L"%d px", c.particle_size_px);
            else if (i == 1) std::swprintf(value, std::size(value), L"%d px", c.particle_spacing_px);
            else std::swprintf(value, std::size(value), L"%.1f×", c.speed_sensitivity);
            p.text({30, y - 40, 270, y - 19}, labels[i], 10, kMuted, FW_BOLD);
            p.text({282, y - 40, 408, y - 19}, value, 13, kText, FW_SEMIBOLD, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            if (keyboard_focus_ && focus_ == kStyleSizeFocus + i) p.round({25, y - 12, 415, y + 13}, kSurface, kRed, 6);
            p.slider(y, values[i]);
        }
        p.round(kStyleRings, kRaised, keyboard_focus_ && focus_ == kStyleRingsFocus ? kText : c.pulse_rings_enabled ? kRed : kBorder, 7);
        p.text({40, 560, 280, 582}, L"Pulse rings on click", 12, kText, FW_SEMIBOLD);
        p.text({40, 582, 305, 601}, L"Independent of the trail style", 10, kMuted);
        p.text({325, 561, 400, 601}, c.pulse_rings_enabled ? L"ON" : L"OFF", 11, kText, FW_BOLD,
               DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        p.text({30, 625, 410, 646}, c.sparks_enabled ? L"Sparkle and Sparks use the Sparks switch." :
               L"Sparks are off. Turn them on from the main page.", 11, kMuted);
        p.text({30, 649, 410, 670}, L"Zero speed sensitivity keeps the width steady.", 11, kMuted);
        p.round(kStyleDone, kDeepRed, keyboard_focus_ && focus_ == kStyleDoneFocus ? kText : kRed, 8);
        p.text(kStyleDone, L"DONE", 11, kText, FW_BOLD, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        p.text({16, 786, 424, 806}, L"Tab: navigate  ·  Arrows: adjust  ·  Enter: select  ·  Esc: back", 9, kMuted,
               FW_NORMAL, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    } else {
        Color selected = editing_color_ == 1 ? c.primary : c.core;
        p.round({16, 68, 424, 728}, kSurface, kBorder);
        p.text({28, 81, 250, 105}, editing_color_ == 1 ? L"PRIMARY COLOR" : L"HOT CORE COLOR", 11, kMuted, FW_BOLD);
        p.text({250, 81, 412, 105}, widen(color_hex(selected)), 14, kText, FW_BOLD,
               DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        p.round({28, 116, 412, 202}, rgb(selected), kBorder, 10);
        p.text({28, 213, 260, 235}, L"QUICK SWATCHES", 10, kMuted, FW_BOLD);
        p.text({250, 213, 412, 235}, L"OR MIX BELOW", 9, kMuted, FW_SEMIBOLD,
               DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        for (int i = 0; i < 16; ++i) {
            int x = 28 + (i % 8) * 48, y = 243 + (i / 8) * 44;
            p.round({x, y, x + 39, y + 34}, rgb(kPalette[i]), selected == kPalette[i] ? kText : kBorder, 6);
        }
        const wchar_t* labels[] = {L"RED", L"GREEN", L"BLUE"};
        int values[] = {selected.r, selected.g, selected.b};
        COLORREF accents[] = {RGB(251, 73, 52), RGB(142, 192, 124), RGB(131, 165, 218)};
        for (int i = 0; i < 3; ++i) {
            int y = kRgbSliders[i];
            p.text({30, y - 37, 180, y - 17}, labels[i], 10, kMuted, FW_BOLD);
            p.text({300, y - 37, 408, y - 17}, std::to_wstring(values[i]), 13, kText, FW_SEMIBOLD,
                   DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            if (keyboard_focus_ && focus_ == i) p.round({25, y - 12, 415, y + 13}, kSurface, kRed, 6);
            p.slider(y, values[i] / 255.0f, accents[i]);
        }
        p.text({30, 522, 410, 560}, L"Choose a swatch or mix any RGB color.", 11, kMuted);
        p.round(kColorDone, kDeepRed, keyboard_focus_ && focus_ == 3 ? kText : kRed, 8);
        p.text(kColorDone, L"DONE", 11, kText, FW_BOLD, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        p.text({16, 786, 424, 806}, L"Tab: navigate  ·  Arrows: adjust  ·  Enter: select  ·  Esc: back", 9, kMuted,
               FW_NORMAL, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
}

void Settings::drag_to(int x) {
    if (!dragging_) return;
    float value = std::clamp((x - 34) / 372.0f, 0.0f, 1.0f);
    Config c = delegate_.current_config();
    if (dragging_ == 1) c.fade_duration_ms = static_cast<int>(std::lround((100 + value * 1400) / 10.0f)) * 10;
    else if (dragging_ == 2) c.max_thickness_px = std::round((2 + value * 30) * 2) / 2;
    else if (dragging_ == 3) c.glow_intensity = std::round(value * 20) / 10;
    else if (dragging_ == 4) c.max_trail_length_px = std::clamp(
        static_cast<int>(std::lround((kMinTrailLengthPx + value * (kMaxTrailLengthPx - kMinTrailLengthPx)) / 100.0f)) * 100,
        kMinTrailLengthPx, kMaxTrailLengthPx);
    else if (dragging_ == 8) c.particle_size_px = static_cast<int>(std::lround(2 + value * 30));
    else if (dragging_ == 9) c.particle_spacing_px = static_cast<int>(std::lround(4 + value * 96));
    else if (dragging_ == 10) c.speed_sensitivity = std::round(value * 20) / 10;
    else {
        Color& color = editing_color_ == 1 ? c.primary : c.core;
        auto channel = static_cast<std::uint8_t>(std::lround(value * 255));
        if (dragging_ == 5) color.r = channel;
        if (dragging_ == 6) color.g = channel;
        if (dragging_ == 7) color.b = channel;
    }
    apply(c);
}

void Settings::click(int x, int y) {
    keyboard_focus_ = false;
    if (inside({389, 15, 424, 47}, x, y)) { ShowWindow(window_, SW_HIDE); capturing_hotkey_ = false; return; }
    if (capturing_hotkey_ && !inside(kShortcut, x, y)) { capturing_hotkey_ = false; shortcut_hint_.clear(); }
    Config c = delegate_.current_config();
    if (editing_styles_) {
        if (inside(kStyleDone, x, y)) { editing_styles_ = false; focus_ = kStylesFocus; refresh(); return; }
        for (int i = 0; i < kTrailModeCount; ++i) if (inside(style_box(i), x, y)) {
            focus_ = i; c.mode = kStyleModes[i]; apply(c); return;
        }
        for (int i = 0; i < 3; ++i) if (inside({24, kStyleSliders[i] - 13, 416, kStyleSliders[i] + 14}, x, y)) {
            focus_ = kStyleSizeFocus + i; dragging_ = 8 + i; SetCapture(window_); drag_to(x); return;
        }
        if (inside(kStyleRings, x, y)) {
            focus_ = kStyleRingsFocus; c.pulse_rings_enabled = !c.pulse_rings_enabled; apply(c); return;
        }
        return;
    }
    if (editing_color_) {
        if (inside(kColorDone, x, y)) {
            focus_ = editing_color_ == 1 ? kPrimaryFocus : kCoreFocus;
            editing_color_ = 0; refresh(); return;
        }
        for (int i = 0; i < 16; ++i) {
            int sx = 28 + (i % 8) * 48, sy = 243 + (i / 8) * 44;
            if (inside({sx, sy, sx + 39, sy + 34}, x, y)) {
                (editing_color_ == 1 ? c.primary : c.core) = kPalette[i]; apply(c); return;
            }
        }
        for (int i = 0; i < 3; ++i) if (inside({24, kRgbSliders[i] - 13, 416, kRgbSliders[i] + 14}, x, y)) {
            focus_ = i; dragging_ = 5 + i; SetCapture(window_); drag_to(x); return;
        }
        return;
    }
    if (inside(kStylesEntry, x, y)) {
        editing_styles_ = true; focus_ = style_index(c.mode); refresh(); return;
    }
    for (int i = 0; i < 3; ++i) if (inside(kModeButtons[i], x, y)) {
        focus_ = i;
        c.mode = i == 0 ? TrailMode::Ribbon : i == 1 ? TrailMode::Sparks : TrailMode::Hybrid;
        apply(c); return;
    }
    for (int i = 0; i < 4; ++i) if (inside({24, kEffectSliders[i] - 13, 416, kEffectSliders[i] + 14}, x, y)) {
        focus_ = kDurationFocus + i; dragging_ = i + 1; SetCapture(window_); drag_to(x); return;
    }
    for (int i = 0; i < 2; ++i) if (inside(kColorBoxes[i], x, y)) {
        editing_color_ = i + 1; focus_ = -1; refresh(); return;
    }
    if (inside(kGlowToggle, x, y)) { focus_ = kGlowFocus; c.glow_enabled = !c.glow_enabled; apply(c); return; }
    if (inside(kSparksToggle, x, y)) { focus_ = kSparksFocus; c.sparks_enabled = !c.sparks_enabled; apply(c); return; }
    if (inside(kReduced, x, y)) { focus_ = kReducedFocus; apply_preset(c, Preset::ReducedEffects); apply(c); return; }
    if (inside(kExpressive, x, y)) { focus_ = kExpressiveFocus; apply_preset(c, Preset::Expressive); apply(c); return; }
    if (inside(kIdle, x, y)) { focus_ = kIdleFocus; c.idle_fps_sleep = !c.idle_fps_sleep; apply(c); return; }
    if (inside(kShortcut, x, y)) {
        focus_ = kShortcutFocus; capturing_hotkey_ = true; shortcut_hint_.clear(); SetFocus(window_); refresh(); return;
    }
    if (inside(kPause, x, y)) { focus_ = kPauseFocus; c.enabled = !c.enabled; apply(c); return; }
    if (inside(kDefaults, x, y)) { focus_ = kDefaultsFocus; delegate_.restore_defaults(); refresh(); return; }
    if (inside(kClose, x, y)) { focus_ = kCloseFocus; ShowWindow(window_, SW_HIDE); return; }
}

void Settings::key_down(WPARAM key) {
    if (capturing_hotkey_) {
        if (key == VK_ESCAPE) { capturing_hotkey_ = false; shortcut_hint_.clear(); refresh(); return; }
        if (key == VK_CONTROL || key == VK_SHIFT || key == VK_MENU || key == VK_LWIN || key == VK_RWIN) return;
        unsigned mods = 0;
        if (GetKeyState(VK_CONTROL) & 0x8000) mods |= Hotkey::Ctrl;
        if (GetKeyState(VK_MENU) & 0x8000) mods |= Hotkey::Alt;
        if (GetKeyState(VK_SHIFT) & 0x8000) mods |= Hotkey::Shift;
        if ((GetKeyState(VK_LWIN) | GetKeyState(VK_RWIN)) & 0x8000) mods |= Hotkey::Win;
        if (!mods || !((key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9') || (key >= VK_F1 && key <= VK_F24))) {
            shortcut_hint_ = L"Use a modifier + letter, digit, or F-key"; refresh(); return;
        }
        std::wstring error;
        if (delegate_.change_hotkey({mods, static_cast<unsigned>(key)}, error)) {
            capturing_hotkey_ = false; shortcut_hint_.clear();
        } else shortcut_hint_ = L"Shortcut in use · try another";
        refresh(); return;
    }
    if (key == VK_ESCAPE) {
        if (editing_styles_) {
            editing_styles_ = false; focus_ = kStylesFocus; keyboard_focus_ = true; refresh();
        } else if (editing_color_) {
            focus_ = editing_color_ == 1 ? kPrimaryFocus : kCoreFocus;
            editing_color_ = 0; keyboard_focus_ = true; refresh();
        } else ShowWindow(window_, SW_HIDE);
        return;
    }
    if (key == VK_TAB) {
        const int count = editing_styles_ ? kStyleFocusCount : editing_color_ ? 4 : kMainFocusCount;
        const int delta = (GetKeyState(VK_SHIFT) & 0x8000) ? -1 : 1;
        focus_ = focus_ < 0 ? (delta > 0 ? 0 : count - 1) : (focus_ + delta + count) % count;
        keyboard_focus_ = true; refresh(); return;
    }
    if (key == VK_LEFT || key == VK_RIGHT || key == VK_UP || key == VK_DOWN || key == VK_HOME || key == VK_END) {
        if (focus_ < 0) return;
        const bool limit = key == VK_HOME || key == VK_END;
        const int direction = key == VK_LEFT || key == VK_DOWN || key == VK_HOME ? -1 : 1;
        Config c = delegate_.current_config();
        if (editing_styles_ && focus_ < kTrailModeCount && !limit) {
            if (key == VK_UP) {
                if (focus_ >= 2) focus_ -= 2;
                else {
                    // Wrap to the last entry in the same column, even when the
                    // final row has only one style.
                    int last = kTrailModeCount - 1;
                    if (last % 2 != focus_ % 2) --last;
                    focus_ = last;
                }
            } else if (key == VK_DOWN) {
                focus_ = focus_ + 2 < kTrailModeCount ? focus_ + 2 : focus_ % 2;
            } else {
                focus_ = (focus_ + direction + kTrailModeCount) % kTrailModeCount;
            }
            c.mode = kStyleModes[focus_];
        } else if (editing_styles_ && focus_ == kStyleSizeFocus)
            c.particle_size_px = limit ? (direction < 0 ? 2 : 32) : std::clamp(c.particle_size_px + direction, 2, 32);
        else if (editing_styles_ && focus_ == kStyleSpacingFocus)
            c.particle_spacing_px = limit ? (direction < 0 ? 4 : 100) : std::clamp(c.particle_spacing_px + direction, 4, 100);
        else if (editing_styles_ && focus_ == kStyleSpeedFocus)
            c.speed_sensitivity = limit ? (direction < 0 ? 0.0f : 2.0f) : std::clamp(c.speed_sensitivity + direction * 0.1f, 0.0f, 2.0f);
        else if (editing_color_ && focus_ < 3) {
            Color& color = editing_color_ == 1 ? c.primary : c.core;
            auto* channel = focus_ == 0 ? &color.r : focus_ == 1 ? &color.g : &color.b;
            *channel = static_cast<std::uint8_t>(limit ? (direction < 0 ? 0 : 255) :
                                                    std::clamp(static_cast<int>(*channel) + direction, 0, 255));
        } else if (!editing_color_ && !editing_styles_ && focus_ <= kHybridFocus && !limit) {
            focus_ = (focus_ + direction + 3) % 3;
            c.mode = focus_ == kRibbonFocus ? TrailMode::Ribbon : focus_ == kSparksModeFocus ? TrailMode::Sparks : TrailMode::Hybrid;
        } else if (!editing_color_ && !editing_styles_ && focus_ == kDurationFocus)
            c.fade_duration_ms = limit ? (direction < 0 ? 100 : 1500) : std::clamp(c.fade_duration_ms + direction * 10, 100, 1500);
        else if (!editing_color_ && !editing_styles_ && focus_ == kThicknessFocus)
            c.max_thickness_px = limit ? (direction < 0 ? 2.0f : 32.0f) : std::clamp(c.max_thickness_px + direction * 0.5f, 2.0f, 32.0f);
        else if (!editing_color_ && !editing_styles_ && focus_ == kIntensityFocus)
            c.glow_intensity = limit ? (direction < 0 ? 0.0f : 2.0f) : std::clamp(c.glow_intensity + direction * 0.1f, 0.0f, 2.0f);
        else if (!editing_color_ && !editing_styles_ && focus_ == kLengthFocus)
            c.max_trail_length_px = limit ? (direction < 0 ? kMinTrailLengthPx : kMaxTrailLengthPx) :
                std::clamp(c.max_trail_length_px + direction * 100, kMinTrailLengthPx, kMaxTrailLengthPx);
        else return;
        keyboard_focus_ = true; apply(c); return;
    }
    if ((key == VK_RETURN || key == VK_SPACE) && focus_ >= 0) {
        const bool was_editing = editing_color_ != 0;
        const bool was_styles = editing_styles_;
        Box box{};
        bool activate = true;
        if (was_styles) {
            if (focus_ < kTrailModeCount) box = style_box(focus_);
            else if (focus_ == kStyleRingsFocus) box = kStyleRings;
            else if (focus_ == kStyleDoneFocus) box = kStyleDone;
            else activate = false;
        } else if (was_editing) {
            if (focus_ == 3) box = kColorDone; else activate = false;
        } else if (focus_ <= kHybridFocus) box = kModeButtons[focus_];
        else if (focus_ == kStylesFocus) box = kStylesEntry;
        else if (focus_ == kPrimaryFocus || focus_ == kCoreFocus) box = kColorBoxes[focus_ - kPrimaryFocus];
        else if (focus_ == kGlowFocus) box = kGlowToggle;
        else if (focus_ == kSparksFocus) box = kSparksToggle;
        else if (focus_ == kReducedFocus) box = kReduced;
        else if (focus_ == kExpressiveFocus) box = kExpressive;
        else if (focus_ == kIdleFocus) box = kIdle;
        else if (focus_ == kShortcutFocus) box = kShortcut;
        else if (focus_ == kPauseFocus) box = kPause;
        else if (focus_ == kDefaultsFocus) box = kDefaults;
        else if (focus_ == kCloseFocus) box = kClose;
        else activate = false;
        if (activate) click((box.l + box.r) / 2, (box.t + box.b) / 2);
        if (!was_editing && !was_styles && editing_color_) focus_ = 0;
        keyboard_focus_ = true; refresh();
    }
}

void Settings::announce_focus() {
    if (!window_ || focus_ < 0) return;
    const Config c = delegate_.current_config();
    std::wstring label;
    wchar_t value[48]{};
    if (editing_styles_) {
        if (focus_ < kTrailModeCount) {
            label = std::wstring(kStyleNames[focus_]) + L" style";
            if (c.mode == kStyleModes[focus_]) label += L", selected";
            label += L". Press Enter to select";
            if (!c.sparks_enabled && (kStyleModes[focus_] == TrailMode::Sparkle ||
                                      kStyleModes[focus_] == TrailMode::Sparks || kStyleModes[focus_] == TrailMode::Hybrid))
                label += L". Sparks are off; turn them on from the main page";
        } else if (focus_ == kStyleSizeFocus)
            label = L"Dot and particle size " + std::to_wstring(c.particle_size_px) + L" pixels. Use arrow keys to adjust";
        else if (focus_ == kStyleSpacingFocus)
            label = L"Spacing " + std::to_wstring(c.particle_spacing_px) + L" pixels. Use arrow keys to adjust";
        else if (focus_ == kStyleSpeedFocus) {
            std::swprintf(value, std::size(value), L"%.1f", c.speed_sensitivity);
            label = std::wstring(L"Speed sensitivity ") + value + L". Use arrow keys to adjust";
        } else if (focus_ == kStyleRingsFocus)
            label = std::wstring(L"Pulse rings on click ") + (c.pulse_rings_enabled ? L"on" : L"off") + L". Press Enter to toggle";
        else label = L"Done editing styles. Press Enter";
    } else if (editing_color_) {
        const Color color = editing_color_ == 1 ? c.primary : c.core;
        if (focus_ < 3) {
            const wchar_t* names[] = {L"Red", L"Green", L"Blue"};
            const int channels[] = {color.r, color.g, color.b};
            label = std::wstring(names[focus_]) + L" " + std::to_wstring(channels[focus_]) + L". Use arrow keys to adjust";
        } else label = L"Done editing color. Press Enter";
    } else {
        switch (focus_) {
            case kRibbonFocus: label = L"Ribbon mode"; if (c.mode == TrailMode::Ribbon) label += L", selected"; break;
            case kSparksModeFocus:
                label = L"Sparks mode"; if (c.mode == TrailMode::Sparks) label += L", selected";
                if (!c.sparks_enabled) label += L". Sparks are off; turn them on below or choose Expressive";
                break;
            case kHybridFocus:
                label = L"Hybrid mode"; if (c.mode == TrailMode::Hybrid) label += L", selected";
                if (!c.sparks_enabled) label += L". Sparks are off; turn them on below or choose Expressive";
                break;
            case kStylesFocus: label = std::wstring(L"Styles and motion. Current style ") + kStyleNames[style_index(c.mode)] + L". Press Enter to edit"; break;
            case kDurationFocus: label = L"Duration " + std::to_wstring(c.fade_duration_ms) + L" milliseconds. Use arrow keys to adjust"; break;
            case kThicknessFocus:
                std::swprintf(value, std::size(value), L"%.1f", c.max_thickness_px);
                label = std::wstring(L"Thickness ") + value + L" pixels. Use arrow keys to adjust"; break;
            case kIntensityFocus:
                std::swprintf(value, std::size(value), L"%.1f", c.glow_intensity);
                label = std::wstring(L"Glow intensity ") + value + (c.glow_enabled ? L"" : L", glow is off") + L". Use arrow keys to adjust"; break;
            case kLengthFocus: label = L"Maximum trail length " + std::to_wstring(c.max_trail_length_px) + L" pixels. Use arrow keys to adjust"; break;
            case kPrimaryFocus: label = L"Primary color " + widen(color_hex(c.primary)) + L". Press Enter to edit"; break;
            case kCoreFocus: label = L"Core color " + widen(color_hex(c.core)) + L". Press Enter to edit"; break;
            case kGlowFocus: label = std::wstring(L"Glow ") + (c.glow_enabled ? L"on" : L"off") + L". Press Enter to toggle"; break;
            case kSparksFocus: label = std::wstring(L"Sparks ") + (c.sparks_enabled ? L"on" : L"off") + L". Press Enter to toggle"; break;
            case kReducedFocus: label = L"Subtle preset, reduced effects. Turns off glow, sparks, and click rings. Press Enter to apply"; break;
            case kExpressiveFocus: label = L"Expressive preset. Turns on glow, sparks, and speed response. Press Enter to apply"; break;
            case kIdleFocus: label = std::wstring(L"Idle sleep ") + (c.idle_fps_sleep ? L"on" : L"off") + L". Press Enter to toggle"; break;
            case kShortcutFocus: label = capturing_hotkey_ ? L"Recording shortcut. Press a modifier and key, or Escape to cancel" :
                L"Global shortcut " + widen(c.toggle_hotkey) + L". Press Enter to change"; break;
            case kPauseFocus: label = c.enabled ? L"Pause trail. Press Enter" : L"Enable trail. Press Enter"; break;
            case kDefaultsFocus: label = L"Restore defaults. Press Enter"; break;
            case kCloseFocus: label = L"Close settings. Press Enter"; break;
        }
    }
    std::wstring title = L"CursorTrail settings — " + label;
    if (title != accessible_title_) {
        accessible_title_ = title;
        SetWindowTextW(window_, title.c_str());
        NotifyWinEvent(EVENT_OBJECT_NAMECHANGE, window_, OBJID_WINDOW, 0);
    }
}

LRESULT CALLBACK Settings::window_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    Settings* self = reinterpret_cast<Settings*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        self = static_cast<Settings*>(reinterpret_cast<CREATESTRUCTW*>(lparam)->lpCreateParams);
        self->window_ = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    return self ? self->handle(message, wparam, lparam) : DefWindowProcW(hwnd, message, wparam, lparam);
}
LRESULT Settings::handle(UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
        case WM_PAINT: {
            PAINTSTRUCT ps{}; HDC dc = BeginPaint(window_, &ps);
            RECT client{}; GetClientRect(window_, &client);
            HDC buffer = CreateCompatibleDC(dc);
            HBITMAP bitmap = CreateCompatibleBitmap(dc, client.right, client.bottom);
            HGDIOBJ previous = SelectObject(buffer, bitmap);
            paint(buffer);
            BitBlt(dc, 0, 0, client.right, client.bottom, buffer, 0, 0, SRCCOPY);
            SelectObject(buffer, previous); DeleteObject(bitmap); DeleteDC(buffer);
            EndPaint(window_, &ps); return 0;
        }
        case WM_ERASEBKGND: return 1;
        case WM_NCHITTEST: {
            POINT pt{GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam)}; ScreenToClient(window_, &pt);
            int x = MulDiv(pt.x, 96, static_cast<int>(dpi_)); int y = MulDiv(pt.y, 96, static_cast<int>(dpi_));
            if (y >= 0 && y < 60 && x < 380) return HTCAPTION;
            return HTCLIENT;
        }
        case WM_LBUTTONDOWN:
            SetFocus(window_);
            click(MulDiv(GET_X_LPARAM(lparam), 96, static_cast<int>(dpi_)),
                  MulDiv(GET_Y_LPARAM(lparam), 96, static_cast<int>(dpi_))); return 0;
        case WM_MOUSEMOVE:
            if (dragging_ && (wparam & MK_LBUTTON)) drag_to(MulDiv(GET_X_LPARAM(lparam), 96, static_cast<int>(dpi_)));
            return 0;
        case WM_LBUTTONUP:
            if (dragging_) { dragging_ = 0; ReleaseCapture(); } return 0;
        case WM_CAPTURECHANGED: dragging_ = 0; return 0;
        case WM_KILLFOCUS:
            if (capturing_hotkey_) { capturing_hotkey_ = false; shortcut_hint_.clear(); refresh(); }
            return 0;
        case WM_KEYDOWN: case WM_SYSKEYDOWN: key_down(wparam); return 0;
        case WM_SYSCHAR: return 0;
        case WM_DPICHANGED: {
            auto* suggested = reinterpret_cast<RECT*>(lparam);
            MONITORINFO info{}; info.cbSize = sizeof(info);
            if (GetMonitorInfoW(MonitorFromRect(suggested, MONITOR_DEFAULTTONEAREST), &info)) {
                dpi_ = fitted_dpi(HIWORD(wparam), info.rcWork);
                int width = scale(kWidth), height = scale(kHeight);
                LONG x = std::clamp(suggested->left, info.rcWork.left, std::max(info.rcWork.left, info.rcWork.right - width));
                LONG y = std::clamp(suggested->top, info.rcWork.top, std::max(info.rcWork.top, info.rcWork.bottom - height));
                SetWindowPos(window_, nullptr, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
            } else {
                dpi_ = HIWORD(wparam) ? HIWORD(wparam) : 96;
                SetWindowPos(window_, nullptr, suggested->left, suggested->top, scale(kWidth), scale(kHeight),
                             SWP_NOZORDER | SWP_NOACTIVATE);
            }
            refresh(); return 0;
        }
        case WM_CLOSE: ShowWindow(window_, SW_HIDE); capturing_hotkey_ = false; return 0;
        case WM_NCDESTROY: {
            HWND old = window_; window_ = nullptr;
            SetWindowLongPtrW(old, GWLP_USERDATA, 0);
            return DefWindowProcW(old, message, wparam, lparam);
        }
    }
    return DefWindowProcW(window_, message, wparam, lparam);
}
}  // namespace ct
