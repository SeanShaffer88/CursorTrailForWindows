#pragma once

#include <filesystem>
#include <string>

namespace ct {
// No scheduled task is created or modified until the user explicitly opts in.
// Calls run on the app's COM-initialized UI thread.
bool query_startup(bool& enabled, std::wstring& error);
bool set_startup(bool enabled, const std::filesystem::path& executable, std::wstring& error);

namespace startup_test_support {
// Validation does not register a task. The suffixed variants let opt-in tests
// use a unique task without touching the real user's CursorTrail startup task.
bool validate(const std::filesystem::path& executable, std::wstring& error);
bool query(const std::wstring& suffix, bool& enabled, std::wstring& error, bool* exists = nullptr);
bool set(const std::wstring& suffix, bool enabled, const std::filesystem::path& executable, std::wstring& error,
         bool* registered = nullptr);
} // namespace startup_test_support
} // namespace ct
