#include "config.hpp"
#include "input.hpp"
#include "messages.hpp"
#include "overlay.hpp"
#include "renderer.hpp"
#include "settings.hpp"
#include "startup.hpp"
#include "tray.hpp"
#include "ui_delegate.hpp"

#include <algorithm>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <objbase.h>
#include <shellapi.h>

namespace ct {
namespace {
constexpr wchar_t kOwnerClass[] = L"CursorTrail.TrayOwner";
constexpr wchar_t kMutexName[] = L"Local\\CursorTrail.Win.Singleton.8EE42063";
constexpr int kHotkeyId = 1;
constexpr UINT_PTR kSaveTimer = 42;
constexpr UINT_PTR kTrayRetryTimer = 43;

std::wstring widen_utf8(const std::string& value) {
    if (value.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), nullptr, 0);
    if (n <= 0) return std::wstring(value.begin(), value.end());
    std::wstring result(static_cast<std::size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), result.data(), n);
    return result;
}

std::filesystem::path executable_path() {
    std::vector<wchar_t> path(512);
    for (;;) {
        DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (!length) return {};
        if (length < path.size() - 1) return std::filesystem::path(std::wstring(path.data(), length));
        if (path.size() >= 32768) return {};
        path.resize(std::min<std::size_t>(path.size() * 2, 32768));
    }
}

UINT win32_modifiers(Hotkey key) {
    UINT result = MOD_NOREPEAT;
    if (key.modifiers & Hotkey::Ctrl) result |= MOD_CONTROL;
    if (key.modifiers & Hotkey::Alt) result |= MOD_ALT;
    if (key.modifiers & Hotkey::Shift) result |= MOD_SHIFT;
    if (key.modifiers & Hotkey::Win) result |= MOD_WIN;
    return result;
}
bool equal_bounds(DesktopBounds a, DesktopBounds b) {
    return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
}

class App final : public UiDelegate {
public:
    explicit App(HINSTANCE instance) : instance_(instance) {}
    ~App() { shutdown(); }
    bool initialize();
    int run();
    Config current_config() const override { return config_; }
    void update_config(const Config& config) override;
    bool change_hotkey(Hotkey hotkey, std::wstring& error) override;
    bool hotkey_available() const override { return hotkey_registered_; }
    void restore_defaults() override;
    bool query_launch_with_windows(bool& enabled, std::wstring& error) override;
    void set_launch_with_windows(bool enabled) override;
    void open_config_folder() override;
    void show_settings() override;
    void request_exit() override { if (owner_) PostMessageW(owner_, WM_CLOSE, 0, 0); }
private:
    static LRESULT CALLBACK window_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
    LRESULT handle(UINT message, WPARAM wparam, LPARAM lparam);
    bool register_hotkey(Hotkey hotkey);
    void on_display_changed();
    void save(bool interactive);
    void shutdown();
    void error_box(const std::wstring& text, UINT style = MB_ICONERROR) const {
        MessageBoxW(owner_, text.c_str(), L"CursorTrail", MB_OK | style);
    }
    HINSTANCE instance_;
    HWND owner_ = nullptr;
    UINT taskbar_created_ = 0;
    std::filesystem::path executable_path_, config_path_;
    Config config_;
    DesktopBounds bounds_{};
    std::uint64_t epoch_ = 1;
    bool hotkey_registered_ = false;
    bool dirty_ = false, save_error_reported_ = false, shutting_down_ = false;
    MouseQueue queue_;
    Overlay overlay_;
    std::unique_ptr<Renderer> renderer_;
    std::unique_ptr<RawInput> input_;
    std::unique_ptr<Tray> tray_;
    std::unique_ptr<Settings> settings_;
};

bool App::initialize() {
    executable_path_ = executable_path();
    auto dir = executable_path_.parent_path();
    if (dir.empty()) { error_box(L"Could not determine the executable directory."); return false; }
    config_path_ = dir / L"config.json";
    auto recovery = load_config_with_recovery(config_path_, config_);
    const auto& loaded = recovery.primary;
    if (loaded.status == LoadStatus::Missing) {
        std::string error;
        if (!save_config(config_path_, config_, error)) {
            std::wstring message = L"Could not create config.json beside CursorTrail.exe. Move the executable to a writable folder. ";
            message += recovery.used_backup ? L"The backup is being used for this session." : L"Defaults are being used for this session.";
            error_box(message + L"\n\n" + widen_utf8(error), MB_ICONWARNING);
            save_error_reported_ = true;
        } else if (recovery.used_backup) {
            error_box(L"config.json was missing and has been restored from the last-known-good backup.", MB_ICONWARNING);
        }
    } else if (loaded.status == LoadStatus::Loaded) {
        std::string error;
        if (!backup_valid_config(config_path_, error)) {
            error_box(L"Settings were loaded, but a last-known-good backup could not be saved beside the executable. "
                      L"Move CursorTrail to a writable folder.\n\n" + widen_utf8(error), MB_ICONWARNING);
            save_error_reported_ = true;
        }
    } else {
        std::wstring message = L"Could not load the adjacent config.json. The file has not been changed. ";
        message += recovery.used_backup ? L"The last-known-good backup is being used. " : L"Defaults are being used. ";
        message += loaded.status == LoadStatus::Invalid
            ? L"If you change a setting, the invalid file will first be copied to config.json.invalid."
            : L"The original cannot be replaced until the read error is resolved.";
        error_box(message + L"\n\n" + widen_utf8(loaded.error), MB_ICONWARNING);
    }
    WNDCLASSEXW wc{}; wc.cbSize = sizeof(wc); wc.hInstance = instance_;
    wc.lpfnWndProc = window_proc; wc.lpszClassName = kOwnerClass;
    if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        error_box(L"Could not register the tray window class."); return false;
    }
    owner_ = CreateWindowExW(WS_EX_TOOLWINDOW, kOwnerClass, L"CursorTrail", WS_OVERLAPPED,
                             0, 0, 0, 0, nullptr, nullptr, instance_, this);
    if (!owner_) { error_box(L"Could not create the tray window."); return false; }
    taskbar_created_ = RegisterWindowMessageW(L"TaskbarCreated");
    bounds_ = virtual_desktop();
    std::wstring error;
    if (!overlay_.create(instance_, owner_, error)) { error_box(error); return false; }
    renderer_ = std::make_unique<Renderer>(overlay_.window(), owner_, queue_);
    if (!renderer_->start(config_, bounds_, epoch_, error)) {
        error_box(error + L"\n\nA Direct3D 11-capable GPU and Windows desktop composition are required.");
        return false;
    }
    input_ = std::make_unique<RawInput>(queue_, renderer_->wake_event());
    if (!input_->register_for(owner_)) { error_box(L"Could not register for mouse Raw Input."); return false; }
    input_->reset(config_.enabled, epoch_);
    auto hotkey = parse_hotkey(config_.toggle_hotkey);
    hotkey_registered_ = hotkey && register_hotkey(*hotkey);
    settings_ = std::make_unique<Settings>(instance_, owner_, *this);
    tray_ = std::make_unique<Tray>(owner_, instance_, *this);
    if (!tray_->add()) { error_box(L"Could not add the system tray icon. Check that Windows Explorer is running."); return false; }
    if (config_.enabled) overlay_.show();
    if (!hotkey_registered_) {
        error_box(L"The configured global shortcut is already in use or unavailable. "
                  L"The tray menu still works; open Settings to choose another shortcut.", MB_ICONWARNING);
    }
    return true;
}
int App::run() {
    MSG message{};
    BOOL result = 0;
    while ((result = GetMessageW(&message, nullptr, 0, 0)) > 0) {
        TranslateMessage(&message); DispatchMessageW(&message);
    }
    return result == -1 ? 1 : static_cast<int>(message.wParam);
}
bool App::register_hotkey(Hotkey hotkey) {
    return RegisterHotKey(owner_, kHotkeyId, win32_modifiers(hotkey), hotkey.key) != FALSE;
}
void App::update_config(const Config& config) {
    bool reset = config.enabled != config_.enabled;
    bool update_tray = reset || config.toggle_hotkey != config_.toggle_hotkey;
    config_ = config;
    if (reset) {
        ++epoch_;
        if (!config_.enabled) overlay_.hide();
    }
    if (renderer_) renderer_->configure(config_, bounds_, epoch_);
    if (reset && input_) input_->reset(config_.enabled, epoch_);
    dirty_ = true;
    SetTimer(owner_, kSaveTimer, 500, nullptr);
    if (settings_) settings_->refresh();
    if (tray_ && update_tray) tray_->update();
}
bool App::change_hotkey(Hotkey hotkey, std::wstring& error) {
    std::string label = format_hotkey(hotkey);
    auto validated = parse_hotkey(label);
    if (!validated || *validated != hotkey) { error = L"Invalid shortcut."; return false; }
    auto old = parse_hotkey(config_.toggle_hotkey);
    if (old && *old == hotkey && hotkey_registered_) return true;
    bool had_old = hotkey_registered_;
    if (had_old) UnregisterHotKey(owner_, kHotkeyId);
    hotkey_registered_ = register_hotkey(hotkey);
    if (!hotkey_registered_) {
        if (had_old && old) hotkey_registered_ = register_hotkey(*old);
        error = L"The shortcut is already in use or unavailable.";
        if (tray_) tray_->update();
        return false;
    }
    Config updated = config_; updated.toggle_hotkey = label;
    update_config(updated);
    if (tray_) tray_->update();  // availability may have changed even if the text did not
    return true;
}
void App::restore_defaults() {
    if (MessageBoxW(owner_, L"Restore the default trail, accessibility, and shortcut settings?\n\n"
                            L"This enables the subtle ribbon and turns off glow, sparks, and click rings. "
                            L"Launch with Windows is not changed.",
                    L"CursorTrail", MB_OKCANCEL | MB_DEFBUTTON2 | MB_ICONQUESTION) != IDOK) return;
    Config defaults;
    std::wstring error;
    const auto shortcut = parse_hotkey(defaults.toggle_hotkey);
    const bool changed = shortcut && change_hotkey(*shortcut, error);
    if (!changed) defaults.toggle_hotkey = config_.toggle_hotkey;
    update_config(defaults);
    if (!changed) error_box(L"The default shortcut could not be registered. The previous shortcut was retained when possible.\n\n" + error,
                            MB_ICONWARNING);
}
bool App::query_launch_with_windows(bool& enabled, std::wstring& error) {
    return query_startup(enabled, error);
}
void App::set_launch_with_windows(bool enabled) {
    if (enabled && MessageBoxW(owner_, L"Launch CursorTrail when you sign in to Windows?\n\n"
                                      L"This creates a Windows Task Scheduler entry for your account, outside the portable folder. "
                                      L"No password or elevation is requested. Turn this off before moving or removing the app.",
                               L"CursorTrail", MB_OKCANCEL | MB_DEFBUTTON2 | MB_ICONQUESTION) != IDOK) return;
    std::wstring error;
    if (!set_startup(enabled, executable_path_, error))
        error_box(L"Windows could not confirm the startup change. The task may exist; check its state in the tray or Task Scheduler.\n\n" + error,
                  MB_ICONWARNING);
}
void App::open_config_folder() {
    const auto directory = config_path_.parent_path();
    auto result = ShellExecuteW(owner_, L"open", directory.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    if (reinterpret_cast<INT_PTR>(result) <= 32) error_box(L"Could not open the configuration folder.", MB_ICONWARNING);
}
void App::show_settings() {
    if (settings_ && !settings_->show()) error_box(L"Could not open the settings window.");
}
void App::on_display_changed() {
    DesktopBounds updated = virtual_desktop();
    if (!equal_bounds(updated, bounds_)) overlay_.reposition(updated);
    bounds_ = updated;
    ++epoch_;
    if (renderer_) renderer_->configure(config_, bounds_, epoch_);
    if (input_) input_->reset(config_.enabled, epoch_);
}
void App::save(bool interactive) {
    if (!dirty_) return;
    std::string error;
    if (save_config(config_path_, config_, error)) { dirty_ = false; save_error_reported_ = false; }
    else if (interactive && !save_error_reported_) {
        save_error_reported_ = true;
        error_box(L"Settings could not be saved next to the executable. Move CursorTrail.exe to a writable folder.\n\n" +
                  widen_utf8(error), MB_ICONWARNING);
    }
}
void App::shutdown() {
    if (shutting_down_) return;
    shutting_down_ = true;
    if (owner_) { KillTimer(owner_, kSaveTimer); KillTimer(owner_, kTrayRetryTimer); }
    save(true);
    if (tray_) tray_->remove();
    if (settings_) settings_->destroy();
    if (input_) input_->unregister();
    if (hotkey_registered_ && owner_) { UnregisterHotKey(owner_, kHotkeyId); hotkey_registered_ = false; }
    if (renderer_) renderer_->stop();
    overlay_.destroy();
    settings_.reset(); tray_.reset(); input_.reset(); renderer_.reset();
    if (owner_) { DestroyWindow(owner_); owner_ = nullptr; }
}
LRESULT CALLBACK App::window_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    App* self = reinterpret_cast<App*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        self = static_cast<App*>(reinterpret_cast<CREATESTRUCTW*>(lparam)->lpCreateParams);
        self->owner_ = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    return self ? self->handle(message, wparam, lparam) : DefWindowProcW(hwnd, message, wparam, lparam);
}
LRESULT App::handle(UINT message, WPARAM wparam, LPARAM lparam) {
    if (taskbar_created_ && message == taskbar_created_) {
        if (tray_ && !tray_->add()) SetTimer(owner_, kTrayRetryTimer, 2000, nullptr);
        return 0;
    }
    switch (message) {
        case WM_INPUT:
            if (input_) input_->on_input(reinterpret_cast<HRAWINPUT>(lparam));
            return DefWindowProcW(owner_, message, wparam, lparam);
        case WM_HOTKEY:
            if (wparam == kHotkeyId) {
                if (settings_ && settings_->capturing_hotkey()) settings_->accept_current_hotkey();
                else { Config updated = config_; updated.enabled = !updated.enabled; update_config(updated); }
            }
            return 0;
        case kTrayMessage: if (tray_) tray_->on_callback(lparam); return 0;
        case WM_MEASUREITEM: if (tray_ && tray_->measure(reinterpret_cast<MEASUREITEMSTRUCT*>(lparam))) return TRUE; break;
        case WM_DRAWITEM: if (tray_ && tray_->draw(reinterpret_cast<DRAWITEMSTRUCT*>(lparam))) return TRUE; break;
        case WM_DISPLAYCHANGE: PostMessageW(owner_, kDisplayChanged, 0, 0); return 0;
        case kDisplayChanged: on_display_changed(); return 0;
        case kOverlayReady:
            if (config_.enabled && static_cast<std::uint64_t>(wparam) == epoch_) overlay_.show();
            return 0;
        case kRendererFailed:
            if (renderer_) error_box(renderer_->last_error());
            PostQuitMessage(1); return 0;
        case WM_TIMER:
            if (wparam == kSaveTimer) { KillTimer(owner_, kSaveTimer); save(true); }
            else if (wparam == kTrayRetryTimer && tray_ && tray_->add()) KillTimer(owner_, kTrayRetryTimer);
            return 0;
        case WM_QUERYENDSESSION: save(false); return TRUE;
        case WM_ENDSESSION: if (wparam) PostQuitMessage(0); return 0;
        case WM_CLOSE: PostQuitMessage(0); return 0;
        case WM_NCDESTROY: {
            HWND old = owner_; owner_ = nullptr;
            SetWindowLongPtrW(old, GWLP_USERDATA, 0);
            return DefWindowProcW(old, message, wparam, lparam);
        }
    }
    return DefWindowProcW(owner_, message, wparam, lparam);
}
}  // namespace
}  // namespace ct

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(com)) {
        MessageBoxW(nullptr, L"Could not initialize COM.", L"CursorTrail", MB_OK | MB_ICONERROR);
        return 1;
    }
    SetLastError(ERROR_SUCCESS);
    HANDLE mutex = CreateMutexW(nullptr, TRUE, ct::kMutexName);
    DWORD mutex_error = GetLastError();
    if (!mutex || mutex_error == ERROR_ALREADY_EXISTS) {
        MessageBoxW(nullptr, mutex ? L"CursorTrail is already running. Open it from the system tray." :
                                      L"Could not create the single-instance mutex.",
                    L"CursorTrail", MB_OK | (mutex ? MB_ICONINFORMATION : MB_ICONERROR));
        if (mutex) CloseHandle(mutex);
        CoUninitialize();
        return 1;
    }
    int exit_code = 1;
    {
        ct::App app(instance);
        if (app.initialize()) exit_code = app.run();
    }
    ReleaseMutex(mutex); CloseHandle(mutex);
    CoUninitialize();
    return exit_code;
}
