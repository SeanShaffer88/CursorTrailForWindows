#include "startup_template.hpp"

namespace ct {
namespace {
std::wstring xml_escape(std::wstring_view value) {
    std::wstring result;
    for (wchar_t c : value) {
        switch (c) {
            case L'&': result += L"&amp;"; break;
            case L'<': result += L"&lt;"; break;
            case L'>': result += L"&gt;"; break;
            case L'\"': result += L"&quot;"; break;
            case L'\'': result += L"&apos;"; break;
            default: result += c; break;
        }
    }
    return result;
}
} // namespace

std::wstring startup_task_name(std::wstring_view user_sid) {
    return L"CursorTrail-" + std::wstring(user_sid);
}

std::wstring startup_task_xml(std::wstring_view user_sid, std::wstring_view executable,
                              std::wstring_view working_directory) {
    const std::wstring sid = xml_escape(user_sid);
    return L"<?xml version=\"1.0\" encoding=\"UTF-16\"?>"
           L"<Task version=\"1.4\" xmlns=\"http://schemas.microsoft.com/windows/2004/02/mit/task\">"
           L"<RegistrationInfo><Description>Start CursorTrail when this user signs in.</Description></RegistrationInfo>"
           L"<Triggers><LogonTrigger><Enabled>true</Enabled><UserId>" + sid +
           L"</UserId></LogonTrigger></Triggers>"
           L"<Principals><Principal id=\"CursorTrailUser\"><UserId>" + sid +
           L"</UserId><LogonType>InteractiveToken</LogonType><RunLevel>LeastPrivilege</RunLevel></Principal></Principals>"
           L"<Settings><MultipleInstancesPolicy>IgnoreNew</MultipleInstancesPolicy>"
           L"<DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries>"
           L"<StopIfGoingOnBatteries>false</StopIfGoingOnBatteries>"
           L"<StartWhenAvailable>true</StartWhenAvailable><ExecutionTimeLimit>PT0S</ExecutionTimeLimit>"
           L"<Enabled>true</Enabled></Settings>"
           L"<Actions Context=\"CursorTrailUser\"><Exec><Command>" + xml_escape(executable) +
           L"</Command><WorkingDirectory>" + xml_escape(working_directory) +
           L"</WorkingDirectory></Exec></Actions></Task>";
}
} // namespace ct
