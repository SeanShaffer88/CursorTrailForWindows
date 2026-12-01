#include "settings.hpp"

#include <iostream>
#include <iterator>
#include <string>

namespace {
int failures = 0;
#define CHECK(expr) do { if (!(expr)) { std::cerr << __FILE__ << ':' << __LINE__ << ": " #expr "\n"; ++failures; } } while (false)

class FakeDelegate final : public ct::UiDelegate {
public:
    ct::Config config;
    int restores = 0;
    ct::Config current_config() const override { return config; }
    void update_config(const ct::Config& next) override { config = next; }
    bool change_hotkey(ct::Hotkey hotkey, std::wstring&) override {
        config.toggle_hotkey = ct::format_hotkey(hotkey);
        return true;
    }
    bool hotkey_available() const override { return true; }
    void restore_defaults() override { ++restores; config = ct::Config{}; }
    bool query_launch_with_windows(bool& enabled, std::wstring&) override { enabled = false; return true; }
    void set_launch_with_windows(bool) override {}
    void open_config_folder() override {}
    void show_settings() override {}
    void request_exit() override {}
};

struct Lookup { HWND owner; HWND result = nullptr; };
BOOL CALLBACK find_settings(HWND hwnd, LPARAM param) {
    auto& lookup = *reinterpret_cast<Lookup*>(param);
    wchar_t name[64]{};
    DWORD process = 0;
    GetWindowThreadProcessId(hwnd, &process);
    if (process == GetCurrentProcessId() && GetWindow(hwnd, GW_OWNER) == lookup.owner &&
        GetClassNameW(hwnd, name, static_cast<int>(std::size(name))) && std::wstring(name) == L"CursorTrail.Settings") {
        lookup.result = hwnd;
        return FALSE;
    }
    return TRUE;
}

void key(HWND window, WPARAM value) { SendMessageW(window, WM_KEYDOWN, value, 0); }
void click(HWND window, int x, int y) {
    RECT client{}; GetClientRect(window, &client);
    const int px = MulDiv(x, client.right, 440), py = MulDiv(y, client.bottom, 810);
    SendMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(px, py));
    SendMessageW(window, WM_LBUTTONUP, 0, MAKELPARAM(px, py));
}
}

int main() {
    HINSTANCE instance = GetModuleHandleW(nullptr);
    HWND owner = CreateWindowExW(WS_EX_TOOLWINDOW, L"STATIC", L"CursorTrail settings test owner", WS_POPUP,
                                 0, 0, 1, 1, nullptr, nullptr, instance, nullptr);
    if (!owner) { std::cerr << "Could not create test owner window.\n"; return 1; }
    {
        FakeDelegate delegate;
        ct::Settings settings(instance, owner, delegate);
        if (!settings.show()) { std::cerr << "Could not create settings window.\n"; DestroyWindow(owner); return 1; }
        Lookup lookup{owner}; EnumWindows(find_settings, reinterpret_cast<LPARAM>(&lookup));
        HWND window = lookup.result;
        if (!window) { std::cerr << "Could not find settings window.\n"; settings.destroy(); DestroyWindow(owner); return 1; }

        // The initial profile is subtle. Selecting Sparks does not silently
        // override that preference, and its focused description explains why.
        CHECK(delegate.config.mode == ct::TrailMode::Ribbon && delegate.config.max_trail_length_px == 300);
        CHECK(!delegate.config.glow_enabled && !delegate.config.sparks_enabled && delegate.config.speed_sensitivity == 0);
        key(window, VK_TAB); key(window, VK_RIGHT);
        wchar_t title[512]{}; GetWindowTextW(window, title, static_cast<int>(std::size(title)));
        CHECK(delegate.config.mode == ct::TrailMode::Sparks && !delegate.config.sparks_enabled);
        CHECK(std::wstring(title).find(L"Sparks are off") != std::wstring::npos);
        key(window, VK_LEFT); // return to Ribbon
        for (int i = 0; i < 3; ++i) key(window, VK_TAB); // Styles and motion
        key(window, VK_RETURN);
        for (int i = 0; i < 7; ++i) key(window, VK_TAB); // Sparkle
        GetWindowTextW(window, title, static_cast<int>(std::size(title)));
        CHECK(std::wstring(title).find(L"Sparks are off") != std::wstring::npos);
        key(window, VK_RETURN); CHECK(delegate.config.mode == ct::TrailMode::Sparkle && !delegate.config.sparks_enabled);
        key(window, VK_ESCAPE); // return to the main page
        click(window, 80, 128); // Ribbon
        // Reach the length slider from the first focused control.
        for (int i = 0; i < 7; ++i) key(window, VK_TAB);
        GetWindowTextW(window, title, static_cast<int>(std::size(title)));
        CHECK(std::wstring(title).find(L"Maximum trail length 300") != std::wstring::npos);
        key(window, VK_HOME); CHECK(delegate.config.max_trail_length_px == ct::kMinTrailLengthPx);
        key(window, VK_RIGHT); CHECK(delegate.config.max_trail_length_px == 200);
        key(window, VK_END); CHECK(delegate.config.max_trail_length_px == ct::kMaxTrailLengthPx);
        key(window, VK_LEFT); CHECK(delegate.config.max_trail_length_px == 9900);

        // All RGB values are reachable without using the mouse or swatches.
        key(window, VK_TAB); key(window, VK_RETURN); // primary color, then red
        key(window, VK_HOME); key(window, VK_TAB); key(window, VK_END); // red 0, green 255
        key(window, VK_TAB); key(window, VK_HOME); key(window, VK_TAB); key(window, VK_RETURN); // blue 0, done
        CHECK(delegate.config.primary == (ct::Color{0, 255, 0}));
        key(window, VK_TAB); key(window, VK_TAB); key(window, VK_SPACE); // core, glow
        CHECK(delegate.config.glow_enabled);
        key(window, VK_TAB); key(window, VK_SPACE); CHECK(delegate.config.sparks_enabled);
        key(window, VK_TAB); key(window, VK_RETURN); // Subtle
        CHECK(delegate.config.mode == ct::TrailMode::Ribbon && delegate.config.fade_duration_ms == 150);
        CHECK(delegate.config.max_trail_length_px == 300 && delegate.config.max_thickness_px == 4);
        CHECK(!delegate.config.glow_enabled && !delegate.config.sparks_enabled);
        key(window, VK_TAB); // Expressive is reachable and announces its effects.
        GetWindowTextW(window, title, static_cast<int>(std::size(title)));
        CHECK(std::wstring(title).find(L"Expressive preset") != std::wstring::npos);
        key(window, VK_RETURN);
        CHECK(delegate.config.mode == ct::TrailMode::Hybrid && delegate.config.speed_sensitivity == 1);
        CHECK(delegate.config.glow_enabled && delegate.config.sparks_enabled && !delegate.config.pulse_rings_enabled);
        CHECK(delegate.config.primary == (ct::Color{0, 255, 0})); // keeps chosen colors
        key(window, VK_TAB); key(window, VK_SPACE); CHECK(!delegate.config.idle_fps_sleep);
        key(window, VK_TAB); key(window, VK_RETURN); CHECK(settings.capturing_hotkey());
        key(window, VK_UP); CHECK(settings.capturing_hotkey()); // arrows are not valid hotkeys
        key(window, VK_ESCAPE); CHECK(!settings.capturing_hotkey());
        key(window, VK_TAB); key(window, VK_SPACE); CHECK(!delegate.config.enabled);
        key(window, VK_TAB); key(window, VK_RETURN); CHECK(delegate.restores == 1 && delegate.config.enabled);
        CHECK(delegate.config.mode == ct::TrailMode::Ribbon && delegate.config.max_trail_length_px == 300);
        CHECK(!delegate.config.glow_enabled && !delegate.config.sparks_enabled && !delegate.config.pulse_rings_enabled);
        key(window, VK_TAB); key(window, VK_RETURN); CHECK(!IsWindowVisible(window));

        // Reopening starts a fresh keyboard traversal; mouse hit targets use the
        // same DPI-scaled layout as painting, including both quick profiles.
        CHECK(settings.show());
        click(window, 360, 575); CHECK(delegate.config.glow_enabled && delegate.config.sparks_enabled);
        CHECK(delegate.config.mode == ct::TrailMode::Hybrid && delegate.config.max_trail_length_px == 1200);
        click(window, 260, 575); CHECK(!delegate.config.glow_enabled && !delegate.config.sparks_enabled);
        CHECK(delegate.config.mode == ct::TrailMode::Ribbon && delegate.config.speed_sensitivity == 0);
        click(window, 70, 575); CHECK(delegate.config.glow_enabled);
        click(window, 165, 575); CHECK(delegate.config.sparks_enabled);
        click(window, 410, 388); CHECK(delegate.config.max_trail_length_px == ct::kMaxTrailLengthPx);
        click(window, 320, 90); // styles and motion
        click(window, 120, 322); CHECK(delegate.config.mode == ct::TrailMode::None);
        click(window, 320, 132); CHECK(delegate.config.mode == ct::TrailMode::Dotted);
        click(window, 410, 400); CHECK(delegate.config.particle_size_px == 32);
        click(window, 30, 456); CHECK(delegate.config.particle_spacing_px == 4);
        click(window, 30, 512); CHECK(delegate.config.speed_sensitivity == 0);
        click(window, 220, 580); CHECK(delegate.config.pulse_rings_enabled);
        click(window, 220, 760); // back to main settings

        // Navigate the style selector and its controls using only the keyboard.
        settings.show();
        for (int i = 0; i < 4; ++i) key(window, VK_TAB); // Styles and motion
        key(window, VK_RETURN); // focused Dotted style
        for (int i = 0; i < 10; ++i) key(window, VK_TAB); // particle size
        key(window, VK_HOME); CHECK(delegate.config.particle_size_px == 2);
        key(window, VK_TAB); key(window, VK_END); CHECK(delegate.config.particle_spacing_px == 100);
        key(window, VK_TAB); key(window, VK_END); CHECK(delegate.config.speed_sensitivity == 2);
        key(window, VK_TAB); key(window, VK_SPACE); CHECK(!delegate.config.pulse_rings_enabled);
        key(window, VK_TAB); key(window, VK_RETURN); // Done returns to the main page
        key(window, VK_RETURN); // reopen styles from the focused entry
        key(window, VK_RIGHT); CHECK(delegate.config.mode == ct::TrailMode::Orbit);
        key(window, VK_UP); CHECK(delegate.config.mode == ct::TrailMode::Ribbon);
        key(window, VK_UP); CHECK(delegate.config.mode == ct::TrailMode::None); // wrap in the left column
        GetWindowTextW(window, title, static_cast<int>(std::size(title)));
        CHECK(std::wstring(title).find(L"No trail style, selected") != std::wstring::npos);
        key(window, VK_DOWN); CHECK(delegate.config.mode == ct::TrailMode::Ribbon);
        key(window, VK_RIGHT); CHECK(delegate.config.mode == ct::TrailMode::Dotted);
        key(window, VK_UP); CHECK(delegate.config.mode == ct::TrailMode::Hybrid); // wrap in the right column
        key(window, VK_DOWN); CHECK(delegate.config.mode == ct::TrailMode::Dotted);
        key(window, VK_DOWN); CHECK(delegate.config.mode == ct::TrailMode::Comet);
        key(window, VK_ESCAPE); // return without closing settings
        CHECK(IsWindowVisible(window));
        settings.destroy();
    }
    DestroyWindow(owner);
    if (failures) return 1;
    std::cout << "Settings keyboard and pointer interaction checks passed.\n";
    return 0;
}
