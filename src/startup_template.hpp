#pragma once

#include <string>
#include <string_view>

namespace ct {
// Pure helpers shared by the Windows scheduler integration and portable tests.
std::wstring startup_task_name(std::wstring_view user_sid);
std::wstring startup_task_xml(std::wstring_view user_sid, std::wstring_view executable,
                              std::wstring_view working_directory);
} // namespace ct
