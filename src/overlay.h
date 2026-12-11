#pragma once
// ============================================================================
//  Click-through transparent overlay window + ESP renderer
//  Ported from D:\ff-india (ui/overlay/Overlay.cpp) and rewired to the
//  kernel bridge + EspData worker of this project.
// ============================================================================

#include <Windows.h>

namespace Overlay {

    // Creates the overlay window / D3D11 device / ImGui context.
    bool Start();

    // Tears everything down (safe to call when not started).
    void Stop();

    // Call once per frame from the main loop.
    void RenderFrame();

    // Main cheat-menu window. The ESP overlay keeps itself directly BELOW it,
    // so the menu is always readable above the ESP (never hidden by it).
    void SetMenuWindow(HWND hwnd);

    // Streamer mode: hides the menu window + ESP overlay from screen capture
    // (OBS / Discord / Medal / Game Bar). They stay visible on your own screen.
    void SetStreamerMode(bool enable);
    bool StreamerModeActive();

    bool IsActive();
    HWND Window();

    // Overlay (== emulator view) size, used by the combat worker for W2S.
    int ScreenWidth();
    int ScreenHeight();

} // namespace Overlay
