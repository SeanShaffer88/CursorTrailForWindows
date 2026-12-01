@echo off
setlocal
cd /d "%~dp0"
where cl >nul 2>nul || (echo Run this from a Visual Studio 2022 x64 Native Tools Command Prompt. & exit /b 1)
where rc >nul 2>nul || (echo Windows SDK resource compiler rc.exe was not found. & exit /b 1)
if not exist build mkdir build
rc /nologo /i . /fo build\app.res app.rc
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /utf-8 /EHsc /O2 /MT /W4 /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /D_WIN32_WINNT=0x0A00 /I src ^
  src\main.cpp src\config.cpp src\input.cpp src\overlay.cpp src\renderer.cpp src\settings.cpp src\startup.cpp src\startup_template.cpp src\trail.cpp src\tray.cpp ^
  build\app.res /Fo:build\ /Fe:build\CursorTrail.exe /link /SUBSYSTEM:WINDOWS /MANIFEST:NO ^
  d3d11.lib dxgi.lib dwmapi.lib dcomp.lib d3dcompiler.lib user32.lib gdi32.lib shell32.lib ole32.lib oleaut32.lib advapi32.lib
if errorlevel 1 exit /b 1
echo Built build\CursorTrail.exe
endlocal
