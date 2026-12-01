cmake_minimum_required(VERSION 3.21)
project(CursorTrail VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_compile_options("$<$<COMPILE_LANG_AND_ID:CXX,MSVC>:/utf-8>")
# A release build has no dependency on a separately installed MSVC runtime.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_library(cursortrail_core STATIC src/config.cpp src/startup_template.cpp src/trail.cpp)
target_include_directories(cursortrail_core PUBLIC src)

if(MINGW)
  set(CURSORTRAIL_SHADER_COMPILER d3dcompiler_47)
else()
  set(CURSORTRAIL_SHADER_COMPILER d3dcompiler)
endif()

if(WIN32)
  enable_language(RC)
  set_source_files_properties(app.rc PROPERTIES OBJECT_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/app.manifest;${CMAKE_CURRENT_SOURCE_DIR}/assets/cursortrail.ico")
  add_executable(CursorTrail WIN32
    src/main.cpp src/input.cpp src/overlay.cpp src/renderer.cpp src/settings.cpp src/startup.cpp src/tray.cpp app.rc)
  target_include_directories(CursorTrail PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" src)
  target_compile_definitions(CursorTrail PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0A00)
  target_link_libraries(CursorTrail PRIVATE cursortrail_core d3d11 dxgi dwmapi dcomp ${CURSORTRAIL_SHADER_COMPILER} user32 gdi32 shell32 ole32 oleaut32 advapi32)
  if(MSVC)
    # app.rc already embeds the complete DPI-aware manifest.
    target_link_options(CursorTrail PRIVATE /MANIFEST:NO)
  elseif(MINGW)
    target_link_options(CursorTrail PRIVATE -municode -static -static-libgcc -static-libstdc++)
  endif()
endif()

include(CTest)
if(BUILD_TESTING)
  find_package(Threads REQUIRED)
  add_executable(cursortrail_tests tests/core_tests.cpp)
  target_link_libraries(cursortrail_tests PRIVATE cursortrail_core Threads::Threads)
  add_test(NAME cursortrail_core COMMAND cursortrail_tests)
  if(WIN32)
    add_executable(cursortrail_shader_tests tests/shader_tests.cpp)
    target_include_directories(cursortrail_shader_tests PRIVATE src)
    target_link_libraries(cursortrail_shader_tests PRIVATE ${CURSORTRAIL_SHADER_COMPILER})
    add_test(NAME cursortrail_hlsl COMMAND cursortrail_shader_tests)

    add_executable(cursortrail_package_tests tests/package_tests.cpp)
    target_link_libraries(cursortrail_package_tests PRIVATE cursortrail_core)
    if(MINGW)
      target_link_options(cursortrail_package_tests PRIVATE -municode)
    endif()
    add_dependencies(cursortrail_package_tests CursorTrail)
    add_test(NAME cursortrail_package COMMAND cursortrail_package_tests
      "$<TARGET_FILE:CursorTrail>" "${CMAKE_CURRENT_SOURCE_DIR}/release/config.json")
    add_test(NAME cursortrail_cross_release_package COMMAND cursortrail_package_tests
      "${CMAKE_CURRENT_SOURCE_DIR}/release/CursorTrail.exe" "${CMAKE_CURRENT_SOURCE_DIR}/release/config.json")

    add_executable(cursortrail_startup_tests tests/startup_tests.cpp src/startup.cpp)
    target_compile_definitions(cursortrail_startup_tests PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0A00)
    target_link_libraries(cursortrail_startup_tests PRIVATE cursortrail_core ole32 oleaut32 advapi32)
    if(MINGW)
      target_link_options(cursortrail_startup_tests PRIVATE -municode)
    endif()
    add_test(NAME cursortrail_startup_definition COMMAND cursortrail_startup_tests)

    add_executable(cursortrail_settings_tests tests/settings_tests.cpp src/settings.cpp)
    target_compile_definitions(cursortrail_settings_tests PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN _WIN32_WINNT=0x0A00)
    target_link_libraries(cursortrail_settings_tests PRIVATE cursortrail_core user32 gdi32)
    add_test(NAME cursortrail_settings_controls COMMAND cursortrail_settings_tests)
  endif()
endif()
