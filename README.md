# CursorTrail for Windows

A portable, system-wide cursor trail for Windows 11 x64, inspired by the World of Warcraft addon. It uses Raw Input, Direct3D 11 and DirectComposition rather than an injected game overlay. It has no network code, telemetry, installer, registry settings, or files under `%AppData%`.

## Screenshots

**Settings panel**

![CursorTrail settings panel with trail modes, appearance controls, idle sleep, and global shortcut](assets/screenshots/settings.jpg)

**Cursor trail in action**

![Glowing red cursor trail over Windows File Explorer](assets/screenshots/trail.jpg)

## Run

1. Put [`CursorTrail.exe`](release/CursorTrail.exe) in a **writable folder** and run it. The executable is unsigned; Windows may display a SmartScreen warning.
2. Move the mouse. Find the CursorTrail icon in the notification area (it may be in the **Show hidden icons** overflow).
3. Left-click the icon for settings; right-click for the dark tray menu, quick presets, pause, and exit. **Ctrl+Alt+T** pauses or resumes the trail globally by default.

A default `config.json` is provided **next to the executable**; if it is absent, the app creates it on first run. Settings are applied immediately and saved automatically; pausing also hides the overlay. Exit from the tray menu before moving the executable and its configuration together. There is no startup/auto-run registration. The app runs as the current user without elevation.

Requires 64-bit Windows 11, desktop composition, and a Direct3D 11-capable hardware GPU (feature level 10.0 or later). Windows' own Direct3D, DirectComposition, DWM, shader compiler (`D3DCompiler_47.dll`), and Universal CRT components are used; no separately installed runtime or third-party libraries are needed.

## Controls and presets

The settings panel has **Ribbon**, **Sparks**, and **Hybrid** modes, duration/thickness/glow sliders, and two color controls. Click either swatch to choose a preset color or mix any RGB value with the three sliders. The idle-sleep switch stops drawing once the trail has faded. Click the shortcut row and press a modifier plus a letter, digit, or F1–F24 to record a new shortcut; **Esc** cancels recording. Some Windows-key combinations are intercepted by Windows and are easier to configure in the JSON file. If a hotkey is already registered by another program, the tray remains usable and the previous shortcut is retained when possible.

The tray's five quick presets are **Crimson Arc**, **Arcane Violet**, **Fel Emerald**, **Solar Gold**, and **Frost Ribbon**. They change the effect and its appearance without changing the enabled state, idle-sleep preference, or hotkey. In settings, **Tab/Shift+Tab** moves keyboard focus, **Enter/Space** activates buttons, and the **arrow keys** adjust a focused slider. Drag the title bar to move the panel.

## Portable configuration

The default `config.json` is equivalent to:

```json
{
  "mode": "Hybrid",
  "primary_color": "#FB4934",
  "core_color": "#FFF5E4",
  "fade_duration_ms": 350,
  "max_thickness_px": 12.0,
  "glow_intensity": 1.2,
  "idle_fps_sleep": true,
  "enabled": true,
  "toggle_hotkey": "Ctrl+Alt+T"
}
```

| Key | Accepted values |
| --- | --- |
| `mode` | `Ribbon`, `Sparks`, or `Hybrid` |
| `primary_color`, `core_color` | `#RRGGBB` hex strings |
| `fade_duration_ms` | Integer from 100 through 1500 |
| `max_thickness_px` | Number from 2.0 through 32.0, in physical desktop pixels |
| `glow_intensity` | Number from 0.0 through 2.0 |
| `idle_fps_sleep`, `enabled` | `true` or `false` |
| `toggle_hotkey` | One or more of `Ctrl`, `Alt`, `Shift`, `Win`, plus `A`–`Z`, `0`–`9`, or `F1`–`F24` |

For manual edits, **exit the application first**, edit `config.json`, then restart; the file is not watched while the app is running. Missing fields use defaults. Invalid JSON or out-of-range values are reported, and the invalid file is left untouched at startup; changing a setting subsequently attempts to replace it. Writes use a temporary file and an atomic replacement next to the executable. If the folder is not writable, a warning is shown and changes cannot persist; move both files to a writable folder.

## Build from source

The implementation is C++20 and uses only the Windows SDK and C++ standard library. Install Visual Studio 2022's **Desktop development with C++** workload and a Windows SDK. In an **x64 Native Tools Command Prompt**, either run:

```bat
build.cmd
```

This produces `build\CursorTrail.exe` with the MSVC runtime linked statically. CMake is not needed for this route. Alternatively, with CMake 3.21 or newer:

```bat
cmake -S . -B build -A x64 -DBUILD_TESTING=ON
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

The result is `build\Release\CursorTrail.exe`. The icon and Per-Monitor-V2 DPI manifest are embedded; no companion DLLs or assets are required. The provided `release/CursorTrail.exe` is an unsigned x64 cross-build made with Zig/Clang 0.14.0-dev.2456, not the MSVC build. It imports only Windows system components. To rebuild it on a Linux/macOS machine with Zig on `PATH`, run `tools/build-cross.sh`. The source builds do not fetch dependencies.

The platform-independent configuration, SPSC queue, spline, trail, and particle tests can also be run on Linux/macOS with CMake and a C++20 compiler:

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

`.github/workflows/build.yml` defines Windows x64 and Linux build/test jobs. The Windows job builds with MSVC using both CMake and `build.cmd`, runs the portable tests and compiles both HLSL shaders with the system shader compiler. It also checks the x64 GUI executables' embedded icon and DPI manifest and validates the default configuration, then uploads a portable artifact containing the executable and adjacent `config.json`. These automated checks do not test actual desktop composition.

### Preparing release assets

Create a GitHub **draft** release whose `vX.Y.Z` tag matches the CMake project version and whose target is the exact full commit SHA. Dispatch the **Build and test** workflow on that commit's branch with `release_tag` set to the same tag. After both test jobs pass, it validates the draft target and uploads the checked-in cross-build, default configuration, portable ZIP, and SHA-256 checksums. It does not publish the release; review the draft and publish it separately.

## How it works and limitations

* The no-activate, tool-window overlay spans the virtual desktop, including monitors with negative screen coordinates. Layered/transparent window styles make it click-through. Display and DPI changes reposition it and resize its GPU buffers; the topmost position is periodically reasserted without activation.
* A background Raw Input sink synchronizes each mouse movement with `GetCursorPos` and places QPC-timestamped physical positions in a bounded lock-free SPSC queue. If it overflows, intermediate samples can be dropped and the endpoint is resynchronized to the current cursor position. A separate renderer interpolates Catmull–Rom segments at distance-based intervals, scales the ribbon/glow and spark emission by velocity, and fades them over time. Sparks use frame-rate-independent gravity and drag.
* A premultiplied-alpha D3D11 composition swap chain draws additive ribbons and particles, then presents at compositor VSync. The implementation first requests `DXGI_SWAP_EFFECT_FLIP_DISCARD`; if a driver/runtime rejects it, it falls back to `FLIP_SEQUENTIAL`, the mode explicitly required in Microsoft's [`CreateSwapChainForComposition` documentation](https://learn.microsoft.com/en-us/windows/win32/api/dxgi1_2/nf-dxgi1_2-idxgifactory2-createswapchainforcomposition). With idle sleep enabled, the last transparent frame is presented and the render thread blocks until input or a configuration/display change; it does not keep issuing GPU draw calls.
* This is an ordinary, non-injected desktop window. **Exclusive fullscreen**, the secure desktop/UAC prompt, higher-privilege windows, protected content, and some anti-cheat configurations can prevent an overlay or hotkey from appearing/working. Borderless-windowed games are the intended gaming mode. A game that hides, locks, or draws its own virtual cursor may not expose the in-game cursor position through `GetCursorPos`. No elevation or UIAccess bypass is attempted.
* Very large virtual desktops can exceed the GPU's maximum texture size. In that case the app reports the graphics initialization error. Mixed-refresh multi-monitor presentation is paced by DWM, so it is not a guarantee of an independent 240 Hz on every monitor.

### Windows smoke-test checklist

The repository's core tests and an x64 Windows cross-build can be run without a Windows desktop, but the overlay, tray, hotkey, shader compilation, and GPU/display behavior **must also be checked on a real Windows 11 machine**. In particular:

1. Confirm the trail appears without an opaque background and that clicks, drags, hover, and keyboard focus reach other applications.
2. Exercise all modes, presets, colors, sliders, pause/resume, hotkey conflicts, tray exit, and persistence after restart. Restart Explorer to check tray-icon recovery.
3. Move across monitors with negative origins and different DPI/refresh rates; connect/disconnect or rescale a monitor while running.
4. Check the last trail clears and GPU draws stop after idle; test a borderless game and verify the documented fullscreen limitations.
