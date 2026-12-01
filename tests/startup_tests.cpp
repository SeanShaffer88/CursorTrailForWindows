#include "startup.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <objbase.h>

#include <filesystem>
#include <iostream>
#include <iterator>
#include <string>

namespace {
struct TemporaryTask {
    std::wstring suffix;
    bool created = false;
    ~TemporaryTask() {
        if (created) {
            std::wstring ignored;
            ct::startup_test_support::set(suffix, false, {}, ignored);
        }
    }
};
}

int wmain(int argc, wchar_t** argv) {
    const bool roundtrip = argc == 2 && std::wstring(argv[1]) == L"--roundtrip";
    if (argc > 2 || (argc == 2 && !roundtrip)) {
        std::wcerr << L"Usage: cursortrail_startup_tests [--roundtrip]\n"; return 1;
    }
    const HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(initialized)) { std::wcerr << L"COM initialization failed.\n"; return 1; }
    int result = 0;
    {
        wchar_t path[32768]{};
        DWORD length = GetModuleFileNameW(nullptr, path, static_cast<DWORD>(std::size(path)));
        if (!length || length >= std::size(path)) { std::wcerr << L"Could not get test executable path.\n"; result = 1; }
        else {
            std::filesystem::path executable(std::wstring(path, length));
            std::wstring error;
            if (!ct::startup_test_support::validate(executable, error)) {
                std::wcerr << L"Startup task XML validation failed: " << error << L'\n'; result = 1;
            } else if (roundtrip) {
                TemporaryTask test{L"-test-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64())};
                bool enabled = false, exists = false;
                if (!ct::startup_test_support::query(test.suffix, enabled, error, &exists) || exists) {
                    std::wcerr << L"Test task name was not available: " << error << L'\n'; result = 1;
                } else {
                    bool registered = false;
                    const bool ok = ct::startup_test_support::set(test.suffix, true, executable, error, &registered);
                    test.created = registered; // also clean up if Windows registered it with a warning
                    if (!ok) {
                        std::wcerr << L"Could not create temporary startup task: " << error << L'\n'; result = 1;
                    } else if (!ct::startup_test_support::query(test.suffix, enabled, error, &exists) || !exists || !enabled) {
                        std::wcerr << L"Temporary startup task was not enabled: " << error << L'\n'; result = 1;
                    }
                    if (test.created) {
                        if (!ct::startup_test_support::set(test.suffix, false, {}, error)) {
                            std::wcerr << L"Could not remove temporary startup task: " << error << L'\n'; result = 1;
                        } else {
                            test.created = false;
                            if (!ct::startup_test_support::query(test.suffix, enabled, error, &exists) || exists) {
                                std::wcerr << L"Temporary startup task remained registered: " << error << L'\n'; result = 1;
                            }
                        }
                    }
                }
            }
        }
    }
    CoUninitialize();
    if (!result) std::wcout << (roundtrip ? L"Startup task round-trip passed.\n" : L"Startup task XML validation passed.\n");
    return result;
}
