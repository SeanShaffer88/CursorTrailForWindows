#include "config.hpp"
#include "resource.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

namespace {
int failures = 0;

void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << message << '\n';
        ++failures;
    }
}

void verify_pe(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    IMAGE_DOS_HEADER dos{};
    if (!file.read(reinterpret_cast<char*>(&dos), sizeof(dos)) || dos.e_magic != IMAGE_DOS_SIGNATURE ||
        dos.e_lfanew < static_cast<LONG>(sizeof(dos))) {
        check(false, "Executable has an invalid DOS header.");
        return;
    }
    file.seekg(dos.e_lfanew);
    DWORD signature = 0;
    IMAGE_FILE_HEADER coff{};
    IMAGE_OPTIONAL_HEADER64 optional{};
    if (!file.read(reinterpret_cast<char*>(&signature), sizeof(signature)) || signature != IMAGE_NT_SIGNATURE ||
        !file.read(reinterpret_cast<char*>(&coff), sizeof(coff)) ||
        coff.SizeOfOptionalHeader < sizeof(optional) ||
        !file.read(reinterpret_cast<char*>(&optional), sizeof(optional))) {
        check(false, "Executable has an invalid PE header.");
        return;
    }
    check(coff.Machine == IMAGE_FILE_MACHINE_AMD64, "Executable is not Windows x64.");
    check(optional.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC, "Executable is not PE32+.");
    check(optional.Subsystem == IMAGE_SUBSYSTEM_WINDOWS_GUI, "Executable is not a Windows GUI application.");
}

void verify_resources(const std::filesystem::path& path) {
    HMODULE module = LoadLibraryExW(path.c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE);
    if (!module) {
        check(false, "Could not open executable resources.");
        return;
    }
    HRSRC icon = FindResourceW(module, MAKEINTRESOURCEW(IDI_CURSORTRAIL), MAKEINTRESOURCEW(14)); // RT_GROUP_ICON
    check(icon && SizeofResource(module, icon) > 0, "Application icon is missing.");
    HRSRC manifest = FindResourceW(module, MAKEINTRESOURCEW(1), MAKEINTRESOURCEW(24)); // RT_MANIFEST
    if (!manifest) {
        check(false, "Application manifest is missing.");
    } else {
        DWORD length = SizeofResource(module, manifest);
        HGLOBAL data = LoadResource(module, manifest);
        const auto* bytes = data ? static_cast<const char*>(LockResource(data)) : nullptr;
        if (!bytes || !length) {
            check(false, "Application manifest is empty or unreadable.");
        } else {
            std::string text(bytes, length);
            check(text.find("PerMonitorV2") != std::string::npos, "Per-Monitor-V2 DPI awareness is missing.");
            check(text.find("{8e0f7a12-bfb3-4fe8-b9a5-48fd50a15a9a}") != std::string::npos,
                  "Windows 10/11 compatibility declaration is missing.");
            check(text.find("asInvoker") != std::string::npos && text.find("uiAccess=\"false\"") != std::string::npos,
                  "Manifest does not declare unelevated execution without UIAccess.");
        }
    }
    FreeLibrary(module);
}

void verify_default_config(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    check(text.find("\"config_version\": 2") != std::string::npos,
          "Packaged configuration must identify the subtle v2 defaults.");
    ct::Config config;
    const auto result = ct::load_config(path, config);
    if (result.status != ct::LoadStatus::Loaded) {
        std::cerr << "Default config could not be loaded: " << result.error << '\n';
        ++failures;
        return;
    }
    check(ct::serialize_config(config) == ct::serialize_config(ct::Config{}),
          "Packaged configuration does not match the documented defaults.");
}
} // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc != 3) {
        std::cerr << "Usage: cursortrail_package_tests <executable> <default-config>\n";
        return 1;
    }
    const std::filesystem::path executable(argv[1]);
    verify_pe(executable);
    verify_resources(executable);
    verify_default_config(std::filesystem::path(argv[2]));
    if (failures) return 1;
    std::cout << "Windows x64 GUI, embedded resources, and default config checks passed.\n";
    return 0;
}
