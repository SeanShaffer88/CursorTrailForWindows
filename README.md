# CursorTrail for Windows

Make your mouse pointer easier to follow with a customizable trail on Windows 11.

**On this page:** [Start here](#start-here) · [Screenshots](#app-preview) · [Guide](#help-and-reference)

## Start here

Download the Windows x64 portable ZIP and extract the whole folder. Start with one trail preset.

[Downloads](https://github.com/SeanShaffer88/CursorTrailForWindows/releases)

## Run

1. Put [`CursorTrail.exe`](release/CursorTrail.exe) in a **writable folder** and run it. The executable is unsigned; Windows may display a SmartScreen warning.
2. Move the mouse. On a fresh install, a short, subtle ribbon appears without glow, sparks, or click rings. Find the CursorTrail icon in the notification area (it may be in the **Show hidden icons** overflow).
3. Left-click the icon for settings; right-click for the tray menu, quick presets, pause, and exit. Choose **Expressive** in settings or Quick presets to opt into a longer, speed-reactive trail with glow and sparks. **Ctrl+Alt+T** pauses or resumes the trail globally by default.

A default [`config.json`](release/config.json) can be placed **next to the executable**; if it is absent, the app creates or recovers it on first run. Changes apply live and save automatically. Pausing also hides the overlay. Exit from the tray before moving the executable and its configuration together. When updating an existing installation, keep its `config.json` and `config.json.bak` rather than overwriting them with the packaged defaults.

The app is portable by default: it runs as the current user without elevation, does not directly write the registry or `%AppData%`, and does not register itself to start with Windows unless you explicitly opt in. The optional startup feature creates a Windows Task Scheduler entry **outside** the portable folder; see [Launch with Windows](#launch-with-windows-optional).

Requires 64-bit Windows 11, desktop composition, and a Direct3D 11-capable hardware GPU (feature level 10.0 or later). Windows' own Direct3D, DirectComposition, DWM, shader compiler (`D3DCompiler_47.dll`), and Universal CRT components are used; no separately installed runtime or third-party libraries are needed.

> **v1.2.0** adds the subtle first-run profile, the Expressive preset, and improvements to short strokes and fade continuity. The checked-in `release/CursorTrail.exe` is an unsigned cross-build of this source; existing v1.1.0 release assets remain unchanged.

## App preview

![CursorTrail active on a Windows desktop](assets/screenshots/trail.jpg)

<details>
<summary>More screenshots</summary>

![CursorTrailForWindows: settings](assets/screenshots/settings.jpg)

</details>

## Help and reference

<details>
<summary>Usage and troubleshooting</summary>

CursorTrail is a portable, system-wide cursor trail for Windows 11 x64, made for players, presenters, and anyone who wants their pointer to be easier to follow or more expressive. Inspired by the World of Warcraft addon, it uses a click-through Direct3D 11/DirectComposition desktop overlay rather than injecting into games. It has adjustable and reduced-effects modes, no account, network code, telemetry, or installer.

## Screenshots

**Settings panel** (v1.0.0; the current panel also includes the controls described below)

![CursorTrail settings panel with trail modes, appearance controls, idle sleep, and global shortcut](assets/screenshots/settings.jpg)

**Cursor trail in action**

![Glowing red cursor trail over Windows File Explorer](assets/screenshots/trail.jpg)

## Controls, accessibility, and presets

* Select the quick **Ribbon**, **Sparks**, or **Hybrid** buttons, or open **Styles** for the full selection and motion controls. Adjust duration, thickness, glow intensity, and **maximum trail length** (100–10,000 physical pixels). The length caps the recent sampled pointer path, not a rectangular clipping radius: smoothing and drifting particles can extend outside that distance. Reducing the limit trims the existing trail immediately.
* In **Styles**, adjust dot/particle size, spacing (larger values mean lower density), and speed sensitivity. Dotted, Pixel and Sparkle strokes start with a mark as soon as the pointer moves, even when the movement is shorter than the selected spacing; subsequent marks are spaced along the path. A fresh stroke after a pause or cursor warp starts its own spacing. A sensitivity of **0** makes the speed-controlled width and brightness steady; **1** matches the original response and **2** emphasizes the difference between slow and fast movement. Duration controls the fade; primary/core colors and glow are on the main page. Pixel and ink deliberately keep their crisp or soft look rather than adding a halo.
* **Pulse rings on click** is an independent, off-by-default switch in Styles. Mouse-button presses produce an expanding, fading ring even when the cursor is stationary, without intercepting the click. Choose **No trail** to use rings alone. Ring color, size, and fade use the primary color, particle size, and duration settings. This is a click trigger, not an automatic interval.
* Switch **Glow** or **Sparks** on or off independently. With sparks off, Hybrid draws only a ribbon and Sparks and Sparkle fall back to a ribbon. Selecting a style does not turn the switch back on; the panel notes when sparks are off. Dots, pixels, orbits, and optional click rings are independent of that switch. Glow intensity is retained while glow is off.
* Choose **Subtle** in settings or **Subtle (reduced effects)** in the tray's Quick presets. This is the former Reduced effects preset and matches the fresh-install effect: Ribbon, glow/sparks/rings off, speed sensitivity 0, duration 150 ms, thickness 4 px, and length 300 px. It keeps your colors, particle size/spacing, pause state, idle-sleep preference, and shortcut.
* Choose **Expressive** in settings or Quick presets to opt in to Hybrid, glow and sparks, speed sensitivity 1, duration 350 ms, thickness 12 px, glow intensity 1.2, and length 1200 px. It preserves your colors, particle size/spacing, click-ring switch, pause state, idle preference, and shortcut; it does not enable click rings unless you already had them on.
* The appearance presets **Crimson Arc**, **Arcane Violet**, **Fel Emerald**, **Solar Gold**, and **Frost Ribbon** retain the glow/sparks switches, ring setting, speed sensitivity, and length limit, as well as the pause state, idle preference, and shortcut. Choose Expressive or turn Glow/Sparks on separately if you want them after Subtle.
* Click a color swatch to choose a quick color or mix any RGB value with the sliders. **Idle sleep** stops drawing after the trail fades. Click the shortcut row and press a modifier plus a letter, digit, or F1–F24; **Esc** cancels recording. Some Windows-key combinations are intercepted by Windows and are easier to set in JSON. If the shortcut is unavailable, the tray remains usable and the previous shortcut is retained when possible.
* **Restore defaults** asks for confirmation, then resets appearance, enabled state, accessibility, idle sleep, and shortcut. It enables the trail with the subtle profile and turns glow, sparks, and rings off. If the default shortcut is already taken, the previous shortcut is retained when possible and a warning is shown. The optional Windows startup task is not changed.

### Trail styles

| Style | Appearance |
| --- | --- |
| Ribbon | Smooth, fading tapered band. |
| Dotted path | Evenly spaced circular marks along the sampled route. |
| Orbiting | Three subtle particles orbit the pointer and fade after movement stops. |
| Comet | Bright head with a tapered tail. |
| Neon tube | Continuous, bright line with adjustable color and glow. |
| Ink / brush | Wider, soft-edged paint-like stroke. |
| Pixel trail | Crisp square marks. |
| Sparkle trail | Sparse, fading starbursts. |
| Sparks | Drifting spark particles. |
| Hybrid | Ribbon and sparks together. |
| No trail | Suppresses the movement trail; optional click rings can still be shown. |

### Keyboard navigation

In settings, **Tab / Shift+Tab** moves the visible focus outline; **Enter / Space** activates the focused button, switch, color editor, or shortcut recorder. **Arrow keys** change a focused slider or mode; **Home / End** set a slider to its minimum / maximum. Open **Styles** to reach the style grid, motion sliders, and ring switch by keyboard. In a color editor, Tab reaches the Red, Green, Blue sliders and Done; arrows adjust each channel and Home/End select 0/255. **Esc** cancels shortcut recording, returns from Styles or the color editor, or closes settings. The window can also be moved by dragging its header.

The panel is custom-painted rather than a set of native controls. It exposes the focused control's description through its window name, but complete screen-reader/UI Automation support has not been verified; keyboard navigation is the supported accessibility path and should be checked on the target machine.

## Launch with Windows (optional)

The tray's **Launch with Windows** item starts **Off**. Selecting it and confirming registers `CursorTrail-<your Windows user SID>` in the root of Windows Task Scheduler. It triggers when that user signs in, runs in their interactive session at least privilege, and requests neither elevation nor a password. Windows manages this task outside the portable folder; no task is created merely by starting the app or opening the menu. The displayed On/Off value reflects whether that task is enabled, not a guarantee that its target still exists or that Windows will run it. If the menu says **Unavailable**, select it for the reported Task Scheduler error.

Turn the item **Off before moving or deleting** the application. The task contains an absolute executable path; after moving the app, turn it Off and On again to register the new location. If the executable has already been removed, delete the matching `CursorTrail-<SID>` task in **Task Scheduler → Task Scheduler Library**. Task Scheduler or organizational policies may prevent registration; normal portable use remains available. Restore defaults does not change startup.

## Portable configuration and recovery

The default `config.json` is equivalent to:

```json
{
  "config_version": 2,
  "mode": "Ribbon",
  "primary_color": "#FB4934",
  "core_color": "#FFF5E4",
  "fade_duration_ms": 150,
  "max_thickness_px": 4.0,
  "glow_intensity": 1.2,
  "max_trail_length_px": 300,
  "particle_size_px": 6,
  "particle_spacing_px": 16,
  "speed_sensitivity": 0.0,
  "glow_enabled": false,
  "sparks_enabled": false,
  "pulse_rings_enabled": false,
  "idle_fps_sleep": true,
  "enabled": true,
  "toggle_hotkey": "Ctrl+Alt+T"
}
```

| Key | Accepted values |
| --- | --- |
| `config_version` | `2` for the subtle defaults; `1` or absent for the legacy defaults. Unsupported versions are rejected. |
| `mode` | `Ribbon`, `Sparks`, `Hybrid`, `Dotted`, `Orbit`, `Comet`, `Neon`, `Ink`, `Pixel`, `Sparkle`, or `None` |
| `primary_color`, `core_color` | `#RRGGBB` hex strings |
| `fade_duration_ms` | Integer from 100 through 1500 |
| `max_thickness_px` | Number from 2.0 through 32.0, in physical desktop pixels |
| `glow_intensity` | Number from 0.0 through 2.0 |
| `max_trail_length_px` | Integer from 100 through 10,000, in physical desktop pixels |
| `particle_size_px` | Integer from 2 through 32, in physical desktop pixels |
| `particle_spacing_px` | Integer from 4 through 100, in physical desktop pixels; larger values are less dense |
| `speed_sensitivity` | Number from 0.0 through 2.0; 0 disables speed-driven width/brightness changes |
| `glow_enabled`, `sparks_enabled`, `pulse_rings_enabled`, `idle_fps_sleep`, `enabled` | `true` or `false` |
| `toggle_hotkey` | One or more of `Ctrl`, `Alt`, `Shift`, `Win`, plus `A`–`Z`, `0`–`9`, or `F1`–`F24` |

Use **Open config folder** in the tray to find these files. For manual edits, **exit the application first**, edit `config.json`, then restart; the file is not watched while the app runs. Missing fields in a version-2 file use the new subtle defaults. Existing unversioned or version-1 files use the previous defaults for omitted fields, so even partial older configs keep their prior behavior. When settings are saved, the resolved values are written in full as version 2.

A valid config is copied to `config.json.bak` on startup and before a later valid config is replaced. Writes use temporary files and atomic replacement beside the executable. If `config.json` is invalid or unreadable at startup, the app warns and uses the valid backup, if available, or defaults in memory. The original is left untouched. On a subsequent settings change, an invalid file is first copied to `config.json.invalid` (or `.invalid.1`, `.invalid.2`, etc., without overwriting older copies) before saving. Invalid backup files are likewise preserved as `config.json.bak.invalid…`. If preservation or validation fails, the app refuses to replace the original and warns instead of silently discarding it. An unreadable file must become readable before it can be safely replaced.

If the main config is missing but a valid backup exists, the app restores it and reports that recovery; otherwise it creates defaults. To restore a backup manually, exit the app and copy `config.json.bak` over `config.json`, keeping any `.invalid` files you want to inspect. If the folder is not writable, changes cannot persist; move the executable and config files to a writable folder.

## How it works and limitations

* The no-activate, tool-window overlay spans the virtual desktop, including monitors with negative screen coordinates. Layered/transparent window styles make it click-through. Display and DPI changes reposition it and resize its GPU buffers; the topmost position is periodically reasserted without activation.
* A background Raw Input sink synchronizes mouse movement and optional click-ring events with `GetCursorPos` and places QPC-timestamped physical positions in a bounded lock-free SPSC queue. If it overflows, intermediate samples or click events can be dropped and the endpoint is resynchronized to the current cursor position. A separate renderer interpolates Catmull–Rom bands, places dot/pixel/sparkle marks by traveled distance rather than input packet count, adjusts width/brightness by speed, and fades effects over time. Partially expired path segments are clipped at the fade boundary so newer marks are not removed with the older sample. Sparks use frame-rate-independent gravity and drag.
* A premultiplied-alpha D3D11 composition swap chain draws additive ribbons and particles, then presents at compositor VSync. The implementation first requests `DXGI_SWAP_EFFECT_FLIP_DISCARD`; if a driver/runtime rejects it, it falls back to `FLIP_SEQUENTIAL`, the mode explicitly required in Microsoft's [`CreateSwapChainForComposition` documentation](https://learn.microsoft.com/en-us/windows/win32/api/dxgi1_2/nf-dxgi1_2-idxgifactory2-createswapchainforcomposition). With idle sleep enabled, the last transparent frame is presented and the render thread blocks until input or a configuration/display change; it does not keep issuing GPU draw calls.
* This is an ordinary, non-injected desktop window. **Exclusive fullscreen**, the secure desktop/UAC prompt, higher-privilege windows, protected content, and some anti-cheat configurations can prevent an overlay or hotkey from appearing/working. Borderless-windowed games are the intended gaming mode. A game that hides, locks, or draws its own virtual cursor may not expose the in-game cursor position through `GetCursorPos`. No elevation or UIAccess bypass is attempted.
* Very large virtual desktops can exceed the GPU's maximum texture size. In that case the app reports the graphics initialization error. Mixed-refresh multi-monitor presentation is paced by DWM, so it is not a guarantee of an independent 240 Hz on every monitor.

## Manual Windows 11 test matrix

The following checks require an interactive Windows 11 x64 desktop and have **not** been verified by the automated CI. Use a disposable writable copy of the app/config, and record GPU, monitor layout/scaling, Windows build, and results when testing.

| Area | Steps | Expected result |
| --- | --- | --- |
| First run and presets | Start a fresh writable copy with no config or backup, then apply Expressive and Subtle from both settings and the tray. Restart. Separately test an existing unversioned partial config and a missing primary with a valid old backup. | Fresh installs start with a short ribbon, no glow/sparks/rings, and no speed response. Expressive opts into glow, sparks, and speed response; Subtle reverses them. Changes persist; older settings and valid backups are preserved. |
| Click-through | With a document or browser underneath the moving trail, click, drag, select text, hover, and scroll. Repeat on another monitor. | The underlying app receives the input; the overlay has no opaque/black background. |
| Focus and keyboard | Type in another app while moving the pointer; open settings, traverse every control with Tab/Shift+Tab, adjust sliders with arrows/Home/End, edit a color, use Esc, and try the global shortcut. | Moving the pointer never steals focus; settings accept keyboard input with a visible focus indicator; closing them leaves the overlay non-activating. |
| Display and DPI | Move between monitors with different scaling/refresh rates and negative origins; change scale or orientation and connect/disconnect a monitor while running. Move settings between monitors. | The trail follows the pointer across the virtual desktop; the overlay resizes/repositions without artifacts, and settings remain usable. |
| Styles and motion | Try each style; vary dot size, spacing, duration, color, glow, and speed sensitivity. Compare slow and fast movement, including short movements smaller than the selected spacing and a fresh stroke after a pause. | Styles are visibly distinct; short Dotted, Pixel and Sparkle strokes leave a mark, subsequent marks remain evenly spaced and fade without dropping early, settings apply and persist, and zero sensitivity removes speed-driven width/brightness changes. |
| Click rings | Turn rings on in Styles, click without moving and then while dragging; select No trail, then turn rings off. | An expanding ring appears on a mouse-button press without blocking the underlying click, including with No trail; it fades and stops when disabled. |
| Reduced effects | Enable rings, apply Subtle from settings and the tray, toggle glow/sparks separately, change length, then restart. Try Sparks and Sparkle with sparks off. | Subtle settings take effect immediately and persist; rings, glow, and sparks are off; Sparks and Sparkle fall back to a ribbon and the panel explains that sparks are off. |
| Defaults and shortcut conflict | Take the default shortcut in another app, set a different CursorTrail shortcut, and use Restore defaults; repeat with the default shortcut free. | Confirmation precedes reset; an unavailable default produces a warning and preserves the old shortcut when possible; the free default registers successfully. Startup is unchanged. |
| Recovery and folder action | Use Open config folder, exit, corrupt `config.json`, restart, change one setting, and inspect the adjacent files. Repeat after temporarily removing the main config. | The valid backup is used automatically; the malformed original is preserved as a unique `.invalid` copy before replacement; a missing main file is restored from a valid backup. |
| Opt-in startup | Verify no task exists initially. Enable the tray item, inspect the per-user task, sign out/in, then disable it and sign out/in again. Move the app and re-enable if desired. | No automatic start before opt-in or after removal; the opted-in app starts for that user without elevation/password; the task points to the selected executable. |
| Idle and compatibility | Let the trail fade and inspect GPU activity, restart Explorer, and try a borderless game. Compare an exclusive-fullscreen or elevated window. | Drawing stops when idle, the tray icon returns after Explorer restarts, and the documented fullscreen/privilege limitations are respected. |

</details>

<details>
<summary>Build, tests and automation</summary>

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

The platform-independent configuration, recovery, startup-task template, SPSC queue, spline, trail, and particle tests can also run on Linux/macOS with CMake and a C++20 compiler:

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

`.github/workflows/build.yml` defines Windows x64 and Linux build/test jobs. The Windows job builds with MSVC using both CMake and `build.cmd`, runs the core and settings-interaction tests, compiles the HLSL shaders, validates the Task Scheduler XML and creates/queries/removes a uniquely named temporary test task. It checks both x64 GUI executables' embedded icon and DPI manifest and validates the default configuration, then uploads a portable artifact containing the executable and adjacent `config.json`. On a Windows development machine, `build\Release\cursortrail_startup_tests.exe --roundtrip` runs the same temporary task round-trip; it does not touch the real CursorTrail startup task. Automated checks do not test actual desktop composition or logon.

### Preparing release assets

Create a GitHub **draft** release whose `vX.Y.Z` tag matches the CMake project version and whose target is the exact full commit SHA. Dispatch the **Build and test** workflow on that commit's branch with `release_tag` set to the same tag. After both test jobs pass, it validates the draft target and uploads the checked-in cross-build, default configuration, portable ZIP, and SHA-256 checksums. It does not publish the release; review the draft and publish it separately.

</details>
