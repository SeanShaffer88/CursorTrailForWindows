#pragma once
#include "config.hpp"
#include <string>

namespace ct {
class UiDelegate {
public:
    virtual ~UiDelegate() = default;
    virtual Config current_config() const = 0;
    virtual void update_config(const Config& config) = 0;
    virtual bool change_hotkey(Hotkey hotkey, std::wstring& error) = 0;
    virtual bool hotkey_available() const = 0;
    virtual void restore_defaults() = 0;
    virtual bool query_launch_with_windows(bool& enabled, std::wstring& error) = 0;
    virtual void set_launch_with_windows(bool enabled) = 0;
    virtual void open_config_folder() = 0;
    virtual void show_settings() = 0;
    virtual void request_exit() = 0;
};
}  // namespace ct
