#include "startup.hpp"
#include "startup_template.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <objbase.h>
#include <oleauto.h>
#include <sddl.h>
#include <taskschd.h>

#include <cwchar>
#include <iterator>
#include <vector>

namespace ct {
namespace {
template <typename T> class ComPtr {
public:
    ~ComPtr() { if (value_) value_->Release(); }
    ComPtr() = default;
    ComPtr(const ComPtr&) = delete;
    ComPtr& operator=(const ComPtr&) = delete;
    T* operator->() const { return value_; }
    T** put() { if (value_) { value_->Release(); value_ = nullptr; } return &value_; }
private:
    T* value_ = nullptr;
};
class BStr {
public:
    explicit BStr(const std::wstring& s) : value_(SysAllocStringLen(s.data(), static_cast<UINT>(s.size()))) {}
    ~BStr() { SysFreeString(value_); }
    BStr(const BStr&) = delete;
    BStr& operator=(const BStr&) = delete;
    BSTR get() const { return value_; }
private:
    BSTR value_ = nullptr;
};
std::wstring failure(const wchar_t* action, HRESULT hr) {
    wchar_t code[16]{};
    std::swprintf(code, std::size(code), L"0x%08lX", static_cast<unsigned long>(hr));
    return std::wstring(action) + L" failed (" + code + L").";
}

bool user_sid(std::wstring& sid, std::wstring& error) {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) {
        error = failure(L"Read the current user", HRESULT_FROM_WIN32(GetLastError())); return false;
    }
    DWORD size = 0;
    GetTokenInformation(token, TokenUser, nullptr, 0, &size);
    std::vector<unsigned char> buffer(size);
    if (!size || !GetTokenInformation(token, TokenUser, buffer.data(), size, &size)) {
        DWORD code = GetLastError(); CloseHandle(token);
        error = failure(L"Read the current user", HRESULT_FROM_WIN32(code)); return false;
    }
    CloseHandle(token);
    LPWSTR text = nullptr;
    if (!ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(buffer.data())->User.Sid, &text)) {
        error = failure(L"Identify the current user", HRESULT_FROM_WIN32(GetLastError())); return false;
    }
    sid = text;
    LocalFree(text);
    return true;
}

bool scheduler(ComPtr<ITaskService>& service, ComPtr<ITaskFolder>& root, std::wstring& error) {
    // Task Scheduler 2.0, available as a Windows component. No registration is
    // created merely by connecting or querying it.
    static constexpr GUID kScheduler = {0x0f87369f, 0xa4e5, 0x4cfc, {0xbd, 0x3e, 0x73, 0xe6, 0x15, 0x45, 0x72, 0xdd}};
    HRESULT hr = CoCreateInstance(kScheduler, nullptr, CLSCTX_INPROC_SERVER,
                                  __uuidof(ITaskService), reinterpret_cast<void**>(service.put()));
    if (FAILED(hr)) { error = failure(L"Open Task Scheduler", hr); return false; }
    VARIANT empty{}; VariantInit(&empty);
    hr = service->Connect(empty, empty, empty, empty);
    if (FAILED(hr)) { error = failure(L"Connect to Task Scheduler", hr); return false; }
    BStr path(L"\\");
    if (!path.get()) { error = L"Out of memory."; return false; }
    hr = service->GetFolder(path.get(), root.put());
    if (FAILED(hr)) { error = failure(L"Open the Task Scheduler folder", hr); return false; }
    return true;
}
} // namespace

namespace startup_test_support {
bool query(const std::wstring& suffix, bool& enabled, std::wstring& error, bool* exists) {
    enabled = false; error.clear();
    if (exists) *exists = false;
    std::wstring sid;
    if (!user_sid(sid, error)) return false;
    ComPtr<ITaskService> service; ComPtr<ITaskFolder> root;
    if (!scheduler(service, root, error)) return false;
    BStr name(startup_task_name(sid) + suffix);
    if (!name.get()) { error = L"Out of memory."; return false; }
    ComPtr<IRegisteredTask> task;
    HRESULT hr = root->GetTask(name.get(), task.put());
    if (hr == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)) return true;
    if (FAILED(hr)) { error = failure(L"Read the startup task", hr); return false; }
    if (exists) *exists = true;
    VARIANT_BOOL value = VARIANT_FALSE;
    hr = task->get_Enabled(&value);
    if (FAILED(hr)) { error = failure(L"Read the startup task state", hr); return false; }
    enabled = value != VARIANT_FALSE;
    return true;
}

bool set_impl(const std::wstring& suffix, bool enabled, const std::filesystem::path& executable,
              bool validate_only, std::wstring& error, bool* registered) {
    error.clear();
    if (registered) *registered = false;
    std::wstring sid;
    if (!user_sid(sid, error)) return false;
    ComPtr<ITaskService> service; ComPtr<ITaskFolder> root;
    if (!scheduler(service, root, error)) return false;
    BStr name(startup_task_name(sid) + suffix);
    if (!name.get()) { error = L"Out of memory."; return false; }
    if (!enabled) {
        HRESULT hr = root->DeleteTask(name.get(), 0);
        if (hr == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)) return true;
        if (FAILED(hr)) { error = failure(L"Remove the startup task", hr); return false; }
        return true;
    }
    if (executable.empty() || !executable.is_absolute()) {
        error = L"The executable path is not absolute."; return false;
    }
    BStr xml(startup_task_xml(sid, executable.wstring(), executable.parent_path().wstring()));
    BStr user(sid);
    if (!xml.get() || !user.get()) { error = L"Out of memory."; return false; }
    VARIANT identity{}; VariantInit(&identity); identity.vt = VT_BSTR; identity.bstrVal = user.get();
    VARIANT empty{}; VariantInit(&empty);
    ComPtr<IRegisteredTask> task;
    const LONG flags = validate_only ? TASK_VALIDATE_ONLY : suffix.empty() ? TASK_CREATE_OR_UPDATE : TASK_CREATE;
    const HRESULT hr = root->RegisterTask(name.get(), xml.get(), flags, identity, empty,
                                          TASK_LOGON_INTERACTIVE_TOKEN, empty, task.put());
    if (FAILED(hr)) { error = failure(validate_only ? L"Validate the startup task" : L"Create the startup task", hr); return false; }
    if (registered && !validate_only) *registered = true;
    // These are success-severity HRESULTs, but they mean the registered task may
    // not run. Do not silently present them as a working startup registration.
    constexpr HRESULT kSomeTriggersFailed = 0x0004131B;
    constexpr HRESULT kBatchLogonProblem = 0x0004131C;
    if (hr == kSomeTriggersFailed || hr == kBatchLogonProblem) {
        error = L"Windows registered the task but reported that it may not start. " + failure(L"Task Scheduler", hr);
        return false;
    }
    return true;
}
bool validate(const std::filesystem::path& executable, std::wstring& error) {
    return set_impl(L"-validation", true, executable, true, error, nullptr);
}
bool set(const std::wstring& suffix, bool enabled, const std::filesystem::path& executable, std::wstring& error,
         bool* registered) {
    return set_impl(suffix, enabled, executable, false, error, registered);
}
} // namespace startup_test_support

bool query_startup(bool& enabled, std::wstring& error) {
    return startup_test_support::query(L"", enabled, error);
}
bool set_startup(bool enabled, const std::filesystem::path& executable, std::wstring& error) {
    return startup_test_support::set(L"", enabled, executable, error);
}
} // namespace ct
