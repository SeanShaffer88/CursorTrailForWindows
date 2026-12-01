#pragma once
#include <windows.h>

namespace ct {
constexpr UINT kTrayMessage = WM_APP + 1;
constexpr UINT kDisplayChanged = WM_APP + 2;
constexpr UINT kRendererFailed = WM_APP + 3;
constexpr UINT kOverlayReady = WM_APP + 4;
}
