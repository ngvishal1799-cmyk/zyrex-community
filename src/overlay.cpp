#include "overlay.h"
#include <atomic>

#include "imgui.h"
#include "imgui_internal.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"

#include "esp/esp_data.h"
#include "esp/silent_aim.h"
#include "esp/namegun.hpp"
#include "esp/icon_weapon.h"
#include "esp_settings.h"
#include "config.h"
#include "kernel/kernel_bridge.hpp"

#include <Windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <dwmapi.h>
#include <TlHelp32.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dwmapi.lib")

namespace Overlay {
namespace {

    HWND                     g_hwnd = nullptr;
    HWND                     g_target = nullptr;
    HWND                     g_menu_hwnd = nullptr; // main cheat-menu window
    ID3D11Device*            g_device = nullptr;
    ID3D11DeviceContext*     g_device_ctx = nullptr;
    IDXGISwapChain*          g_swap = nullptr;
    ID3D11RenderTargetView*  g_rtv = nullptr;
    ImGuiContext*            g_imgui = nullptr;
    ImFont*                  g_icon_font = nullptr;
    bool                     g_active = false;

    // Current overlay (== emulator view) size, read by the silent aim worker.
    std::atomic<int>         g_screen_w{ 0 };
    std::atomic<int>         g_screen_h{ 0 };

    // ── Streamer mode ────────────────────────────────────────────────────
    // Windows 10 2004+ can drop a window from every screen-capture path
    // (OBS display capture, Discord, Medal, Xbox Game Bar, ...). The window
    // stays fully visible on the local monitor, it is just missing in the
    // stream / recording.
#ifndef WDA_EXCLUDEFROMCAPTURE
#define WDA_EXCLUDEFROMCAPTURE 0x00000011
#endif

    bool                     g_streamer = false;    // requested by the UI
    bool                     g_streamer_ok = false; // last apply succeeded

    static bool ExcludeWindowFromCapture(HWND hwnd, bool exclude) {
        if (!hwnd || !IsWindow(hwnd))
            return false;

        if (SetWindowDisplayAffinity(hwnd, exclude ? WDA_EXCLUDEFROMCAPTURE
                                                   : WDA_NONE))
            return true;

        // Old Windows: WDA_MONITOR makes the window capture as a black box.
        // Safe for the small menu window, but NEVER for the fullscreen ESP
        // overlay - that would black out the whole shared screen.
        if (exclude && hwnd == g_menu_hwnd && SetWindowDisplayAffinity(hwnd, WDA_MONITOR))
            return true;

        return false;
    }

    static void ApplyStreamerModeWindows() {
        const bool overlay_ok = ExcludeWindowFromCapture(g_hwnd, g_streamer);
        const bool menu_ok = ExcludeWindowFromCapture(g_menu_hwnd, g_streamer);
        g_streamer_ok = g_streamer ? (overlay_ok || menu_ok) : true;
    }

    constexpr short kMaxHealth = 200;


    LRESULT WINAPI WndProc(HWND, UINT, WPARAM, LPARAM);

    // ── Window targeting (BlueStacks / MEmu / LDPlayer) ──────────────────
    bool LooksLikeGameView(HWND hwnd) {
        char class_name[256] = {};
        GetClassNameA(hwnd, class_name, sizeof(class_name));

        char title[256] = {};
        GetWindowTextA(hwnd, title, sizeof(title));

        return strstr(class_name, "BlueStacks") ||
               strstr(class_name, "Qt5") ||
               strstr(class_name, "RenderWindow") ||
               strstr(class_name, "subWin") ||
               strstr(title, "BlueStacks") ||
               strstr(title, "MEmu") ||
               strstr(title, "LDPlayer") ||
               strstr(title, "Android");
    }

    bool IsExactRenderView(HWND hwnd) {
        char class_name[256] = {};
        GetClassNameA(hwnd, class_name, sizeof(class_name));

        char title[256] = {};
        GetWindowTextA(hwnd, title, sizeof(title));

        // Same two signatures ff-india's Render::FindRenderWindow() uses.
        if (_stricmp(title, "_ctl.Window") == 0 && strstr(class_name, "BlueStacksApp"))
            return true;
        if (_stricmp(title, "HD-Player") == 0 && strstr(class_name, "Qt"))
            return true;

        return false;
    }

    struct TargetSearch {
        HWND exact = nullptr;
        LONG exact_area = 0;
        HWND best = nullptr;
        LONG best_area = 0;
        // Largest child of the emulator window. In every BlueStacks / MSI build
        // this is the render surface (the toolbar / ad panels are tiny).
        HWND largest = nullptr;
        LONG largest_area = 0;
    };

    void ConsiderWindow(HWND hwnd, TargetSearch& search) {
        RECT r{};
        if (!GetWindowRect(hwnd, &r))
            return;

        const LONG w = r.right - r.left;
        const LONG h = r.bottom - r.top;
        if (w < 100 || h < 100)
            return;

        const LONG area = w * h;
        if (area > search.largest_area) {
            search.largest = hwnd;
            search.largest_area = area;
        }

        // Tiny helper windows are never the game view.
        if (w < 200 || h < 200)
            return;

        if (IsExactRenderView(hwnd) && area > search.exact_area) {
            search.exact = hwnd;
            search.exact_area = area;
        }
        if (LooksLikeGameView(hwnd) && area > search.best_area) {
            search.best = hwnd;
            search.best_area = area;
        }
    }

    BOOL CALLBACK EnumChildProc(HWND hwnd, LPARAM lParam) {
        ConsiderWindow(hwnd, *reinterpret_cast<TargetSearch*>(lParam));
        return TRUE;
    }

    HWND FindTarget() {
        DWORD pid = 0;
        const wchar_t* targets[] = { L"HD-Player.exe", L"MEmu.exe", L"dnplayer.exe" };

        PROCESSENTRY32W entry{};
        entry.dwSize = sizeof(entry);

        HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (snapshot != INVALID_HANDLE_VALUE) {
            if (Process32FirstW(snapshot, &entry)) {
                do {
                    for (const wchar_t* name : targets) {
                        if (_wcsicmp(entry.szExeFile, name) == 0) {
                            pid = entry.th32ProcessID;
                            break;
                        }
                    }
                    if (pid != 0)
                        break;
                } while (Process32NextW(snapshot, &entry));
            }
            CloseHandle(snapshot);
        }

        g_target = nullptr;
        if (pid == 0)
            return nullptr;

        TargetSearch search;

        // Enumerate the emulator's top-level windows: the largest visible one is
        // the fallback, and its children are scanned for the real render view.
        struct Ctx {
            DWORD pid;
            TargetSearch* search;
            HWND top_level;
            LONG top_area;
        } ctx{ pid, &search, nullptr, 0 };

        EnumWindows([](HWND hwnd, LPARAM lParam) -> BOOL {
            auto* c = reinterpret_cast<Ctx*>(lParam);
            DWORD wpid = 0;
            GetWindowThreadProcessId(hwnd, &wpid);
            if (wpid != c->pid)
                return TRUE;
            if (!IsWindowVisible(hwnd))
                return TRUE;

            RECT r{};
            if (!GetWindowRect(hwnd, &r))
                return TRUE;

            const LONG area = (r.right - r.left) * (r.bottom - r.top);
            if (area > c->top_area) {
                c->top_area = area;
                c->top_level = hwnd;
            }

            EnumChildWindows(hwnd, EnumChildProc, reinterpret_cast<LPARAM>(c->search));
            return TRUE;
        }, reinterpret_cast<LPARAM>(&ctx));

        if (search.exact) {
            g_target = search.exact;
        } else {
            // Compare candidates against the client area of the emulator window:
            // the render surface always covers most of it, while toolbars /
            // helper panels never do.
            LONG top_area = 0;
            if (ctx.top_level && IsWindow(ctx.top_level)) {
                RECT cr{};
                if (GetClientRect(ctx.top_level, &cr))
                    top_area = (cr.right - cr.left) * (cr.bottom - cr.top);
            }

            if (search.best && (top_area == 0 || search.best_area * 2 >= top_area))
                g_target = search.best;
            else if (search.largest && search.largest_area > 200 * 200 &&
                     (top_area == 0 || search.largest_area * 2 >= top_area))
                g_target = search.largest;
            else
                g_target = ctx.top_level;
        }

        return g_target;
    }

    void UpdatePosition() {
        if (!g_hwnd)
            return;

        if (!g_target || !IsWindow(g_target)) {
            // Enumerating every process/window is expensive: retry at most
            // once per 750 ms instead of every overlay frame.
            static ULONGLONG last_search = 0;
            const ULONGLONG now = GetTickCount64();
            if (now - last_search < 750)
                return;
            last_search = now;
            g_target = FindTarget();
        }

        if (g_target && IsWindow(g_target)) {
            // Anchor the overlay to the CLIENT area of the render view instead of
            // its window rect. The window rect still contains the emulator title
            // bar / borders, which used to push every ESP element up (or down)
            // by that many pixels - that was the "ESP upar neeche ho rahi hai".
            RECT client{};
            if (!GetClientRect(g_target, &client))
                return;

            POINT origin{ 0, 0 };
            if (!ClientToScreen(g_target, &origin))
                return;

            const int w = client.right - client.left;
            const int h = client.bottom - client.top;
            if (w < 100 || h < 100)
                return;

            RECT cur{};
            GetWindowRect(g_hwnd, &cur);
            if (cur.left != origin.x || cur.top != origin.y ||
                (cur.right - cur.left) != w || (cur.bottom - cur.top) != h) {
                MoveWindow(g_hwnd, origin.x, origin.y, w, h, FALSE);
            }
        }
    }

    // ── D3D11 helpers ────────────────────────────────────────────────────
    bool CreateDeviceD3D(HWND hwnd) {
        DXGI_SWAP_CHAIN_DESC sd{};
        sd.BufferCount = 2;
        sd.BufferDesc.Width = 0;
        sd.BufferDesc.Height = 0;
        sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        sd.BufferDesc.RefreshRate.Numerator = 60;
        sd.BufferDesc.RefreshRate.Denominator = 1;
        sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
        sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        sd.OutputWindow = hwnd;
        sd.SampleDesc.Count = 1;
        sd.SampleDesc.Quality = 0;
        sd.Windowed = TRUE;
        sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

        const D3D_FEATURE_LEVEL levels[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };
        D3D_FEATURE_LEVEL obtained = D3D_FEATURE_LEVEL_11_0;

        HRESULT hr = D3D11CreateDeviceAndSwapChain(
            nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels, 2,
            D3D11_SDK_VERSION, &sd, &g_swap, &g_device, &obtained, &g_device_ctx);
        if (hr == DXGI_ERROR_UNSUPPORTED) {
            hr = D3D11CreateDeviceAndSwapChain(
                nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, levels, 2,
                D3D11_SDK_VERSION, &sd, &g_swap, &g_device, &obtained, &g_device_ctx);
        }
        if (FAILED(hr))
            return false;

        ID3D11Texture2D* back = nullptr;
        if (SUCCEEDED(g_swap->GetBuffer(0, IID_PPV_ARGS(&back))) && back) {
            g_device->CreateRenderTargetView(back, nullptr, &g_rtv);
            back->Release();
        }
        return g_rtv != nullptr;
    }

    void CleanupRenderTarget() {
        if (g_rtv) {
            g_rtv->Release();
            g_rtv = nullptr;
        }
    }

    void CleanupDeviceD3D() {
        CleanupRenderTarget();
        if (g_swap) { g_swap->Release(); g_swap = nullptr; }
        if (g_device_ctx) { g_device_ctx->Release(); g_device_ctx = nullptr; }
        if (g_device) { g_device->Release(); g_device = nullptr; }
    }

    LRESULT WINAPI WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
        switch (msg) {
        case WM_SIZE:
            if (g_device && wParam != SIZE_MINIMIZED) {
                CleanupRenderTarget();
                g_swap->ResizeBuffers(0, static_cast<UINT>(LOWORD(lParam)),
                                      static_cast<UINT>(HIWORD(lParam)), DXGI_FORMAT_UNKNOWN, 0);
                ID3D11Texture2D* back = nullptr;
                if (SUCCEEDED(g_swap->GetBuffer(0, IID_PPV_ARGS(&back))) && back) {
                    g_device->CreateRenderTargetView(back, nullptr, &g_rtv);
                    back->Release();
                }
            }
            return 0;
        case WM_SYSCOMMAND:
            if ((wParam & 0xfff0) == SC_KEYMENU)
                return 0;
            break;
        case WM_DESTROY:
            return 0;
        }
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }

    // ── Colours / text helpers ───────────────────────────────────────────
    ImU32 FromColor(const float c[4]) {
        return ImGui::ColorConvertFloat4ToU32(ImVec4(c[0], c[1], c[2], c[3]));
    }

    ImU32 HealthColor(float ratio) {
        if (ratio <= 0.25f) return IM_COL32(255, 60, 60, 255);
        if (ratio <= 0.50f) return IM_COL32(255, 215, 0, 255);
        return IM_COL32(0, 255, 0, 255);
    }

    ImU32 LevelColor(int level) {
        if (level <= 10) return IM_COL32(15, 200, 210, 255);
        if (level <= 20) return IM_COL32(100, 200, 50, 255);
        if (level <= 30) return IM_COL32(240, 180, 20, 255);
        if (level <= 40) return IM_COL32(230, 140, 20, 255);
        if (level <= 50) return IM_COL32(220, 80, 40, 255);
        if (level <= 60) return IM_COL32(220, 30, 30, 255);
        if (level <= 70) return IM_COL32(180, 20, 20, 255);
        if (level <= 80) return IM_COL32(140, 10, 10, 255);
        return IM_COL32(100, 0, 0, 255);
    }

    ImVec2 MeasureText(const char* text, float size) {
        return ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, 0.0f, text);
    }

    void TextOutlined(ImDrawList* dl, ImVec2 pos, ImU32 color, const char* text,
                      float size = 0.0f) {
        ImFont* font = ImGui::GetFont();
        if (size <= 0.0f)
            size = ImGui::GetFontSize();

        const ImU32 outline = IM_COL32(0, 0, 0, 180);
        dl->AddText(font, size, ImVec2(pos.x - 1.0f, pos.y), outline, text);
        dl->AddText(font, size, ImVec2(pos.x + 1.0f, pos.y), outline, text);
        dl->AddText(font, size, ImVec2(pos.x, pos.y - 1.0f), outline, text);
        dl->AddText(font, size, ImVec2(pos.x, pos.y + 1.0f), outline, text);
        dl->AddText(font, size, pos, color, text);
    }

    void IconOutlined(ImDrawList* dl, ImFont* font, float size, ImVec2 pos,
                      ImU32 color, const char* text) {
        if (font == nullptr || text == nullptr || text[0] == '\0')
            return;

        const ImU32 outline = IM_COL32(0, 0, 0, 180);
        for (float x = -1.0f; x <= 1.0f; x += 1.0f)
            for (float y = -1.0f; y <= 1.0f; y += 1.0f)
                if (x != 0.0f || y != 0.0f)
                    dl->AddText(font, size, ImVec2(pos.x + x, pos.y + y), outline, text);

        dl->AddText(font, size, pos, color, text);
    }

    // ── Health bars (same geometry as ff-india) ──────────────────────────
    void DrawVerticalHealthBar(ImDrawList* dl, short hp, ImVec2 pos, float totalHeight) {
        float ratio = static_cast<float>(hp) / static_cast<float>(kMaxHealth);
        ratio = std::clamp(ratio, 0.0f, 1.0f);

        const float barWidth = 2.5f;
        const float filled = totalHeight * ratio;
        const float top = pos.y + (totalHeight - filled);

        dl->AddRectFilled(pos, ImVec2(pos.x + barWidth, pos.y + totalHeight), IM_COL32(0, 0, 0, 120));
        dl->AddRectFilled(ImVec2(pos.x, top), ImVec2(pos.x + barWidth, pos.y + totalHeight), HealthColor(ratio));
    }

    void DrawHorizontalHealthBarTop(ImDrawList* dl, short hp, float x, float y, float w) {
        float ratio = static_cast<float>(hp) / static_cast<float>(kMaxHealth);
        ratio = std::clamp(ratio, 0.0f, 1.0f);

        const float barHeight = 2.5f;

        dl->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + barHeight), IM_COL32(0, 0, 0, 128));
        dl->AddRectFilled(ImVec2(x, y), ImVec2(x + w * ratio, y + barHeight), HealthColor(ratio));
    }

    void DrawHealthBarBelowFullBox(ImDrawList* dl, short hp, float x, float y,
                                   float w, float h) {
        float ratio = static_cast<float>(hp) / static_cast<float>(kMaxHealth);
        ratio = std::clamp(ratio, 0.0f, 1.0f);

        const float barHeight = 2.5f;
        const float offsetY = 5.0f;
        const float barY = y + h + offsetY;

        dl->AddRectFilled(ImVec2(x, barY), ImVec2(x + w, barY + barHeight), IM_COL32(0, 0, 0, 128));
        dl->AddRectFilled(ImVec2(x, barY), ImVec2(x + w * ratio, barY + barHeight), HealthColor(ratio));

        char healthText[16];
        std::snprintf(healthText, sizeof(healthText), "%d HP", static_cast<int>(hp));

        const ImVec2 textSize = MeasureText(healthText, ImGui::GetFontSize());
        const ImVec2 textPos(x + (w * 0.5f) - (textSize.x * 0.5f), barY + barHeight + 2.0f);

        ImU32 textColor = IM_COL32(255, 255, 255, 230);
        if (ratio <= 0.25f) textColor = IM_COL32(255, 60, 60, 230);
        else if (ratio <= 0.50f) textColor = IM_COL32(255, 215, 0, 230);

        dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), textPos, textColor, healthText);
    }

    // ── Boxes (same geometry as ff-india) ────────────────────────────────
    void DrawFullBox(ImDrawList* dl, float x, float y, float w, float h,
                     ImU32 color, float thickness) {
        const float newWidth = w * 0.95f;
        const float newHeight = h * 1.15f;
        const float newX = x + (w - newWidth) / 2.0f;
        const float newY = y - (newHeight - h);

        dl->AddRect(ImVec2(newX, newY), ImVec2(newX + newWidth, newY + newHeight),
                    color, 1.0f, ImDrawFlags_None, thickness);
    }

    void DrawCorneredBox(ImDrawList* dl, float x, float y, float w, float h,
                         ImU32 color, float thickness) {
        const float newWidth = w;
        const float newHeight = h * 1.15f;
        const float newY = y - (newHeight - h);

        const float w6 = newWidth / 6.0f;
        const float h6 = newHeight / 6.0f;

        dl->AddLine(ImVec2(x, newY), ImVec2(x + w6, newY), color, thickness);
        dl->AddLine(ImVec2(x, newY), ImVec2(x, newY + h6), color, thickness);

        dl->AddLine(ImVec2(x + newWidth, newY), ImVec2(x + newWidth - w6, newY), color, thickness);
        dl->AddLine(ImVec2(x + newWidth, newY), ImVec2(x + newWidth, newY + h6), color, thickness);

        dl->AddLine(ImVec2(x, newY + newHeight), ImVec2(x + w6, newY + newHeight), color, thickness);
        dl->AddLine(ImVec2(x, newY + newHeight), ImVec2(x, newY + newHeight - h6), color, thickness);

        dl->AddLine(ImVec2(x + newWidth, newY + newHeight), ImVec2(x + newWidth - w6, newY + newHeight), color, thickness);
        dl->AddLine(ImVec2(x + newWidth, newY + newHeight), ImVec2(x + newWidth, newY + newHeight - h6), color, thickness);
    }

    // ── Per-player ESP (ported 1:1 from ff-india Visual.cpp) ─────────────
    void DrawPlayer(const EspData::Snapshot& snap, const EspData::Player& p,
                    int W, int H) {
        float hx = 0, hy = 0, rx = 0, ry = 0;

        if (!EspData::WorldToScreen(snap.view, p.head, W, H, hx, hy))
            return;
        if (!EspData::WorldToScreen(snap.view, p.root, W, H, rx, ry))
            return;

        if (hx <= 0.0f || hy <= 0.0f || rx <= 0.0f || ry <= 0.0f ||
            hx >= static_cast<float>(W) || rx >= static_cast<float>(W) ||
            hy >= static_cast<float>(H) || ry >= static_cast<float>(H))
            return;

        const float screenW = static_cast<float>(W);
        const float screenH = static_cast<float>(H);

        ImDrawList* bg = ImGui::GetBackgroundDrawList();
        ImDrawList* fg = ImGui::GetForegroundDrawList();

        const ImU32 boxColor = FromColor(g_Esp.box_color);
        const ImU32 lineColor = FromColor(g_Esp.line_color);
        const ImU32 gunColor = FromColor(g_Esp.gun_color);
        const ImU32 playerNameColor = FromColor(g_Esp.text_color);
        const ImU32 distTextColor = FromColor(g_Esp.distance_color);
        const ImU32 weaponIconColor = FromColor(g_Esp.weapon_icon_color);

        float boxHeight = std::fabs(hy - ry);
        float boxWidth = boxHeight * 0.65f;
        if (boxHeight < 5.0f) {
            boxHeight = 50.0f;
            boxWidth = 30.0f;
        }

        // ── Snap line ────────────────────────────────────────────────────
        if (g_Esp.lines) {
            const float lineBoxW = boxHeight * 0.65f;
            const float lineBoxX = hx - (lineBoxW / 2.0f);
            const float lineBoxY = hy;

            const float newW = lineBoxW * 0.95f;
            const float newH = boxHeight * 1.15f;
            const float newX = lineBoxX + (lineBoxW - newW) * 0.5f;
            const float newY = lineBoxY - (newH - boxHeight);

            ImVec2 attachPoint(newX + newW * 0.5f, newY);
            if (g_Esp.name)
                attachPoint.y = hy - 57.0f;

            const ImVec2 screenTop(screenW * 0.5f, 0.0f);
            const ImVec2 screenBottom(screenW * 0.5f, screenH);
            const ImVec2 screenCenter(screenW * 0.5f, screenH * 0.5f);

            switch (g_Esp.line_type) {
            case 0: // Top
                bg->AddLine(attachPoint, screenTop, lineColor, 1.0f);
                break;
            case 2: // Center
                bg->AddLine(screenCenter, attachPoint, lineColor, 1.0f);
                break;
            default: // Bottom
                bg->AddLine(screenBottom, attachPoint, lineColor, 1.0f);
                break;
            }
        }

        // ── Box ──────────────────────────────────────────────────────────
        if (g_Esp.box) {
            const float x = hx - (boxWidth / 2.0f);
            switch (g_Esp.box_type) {
            case 1: // Full
                DrawFullBox(fg, x, hy - 1.0f, boxWidth, boxHeight, boxColor, 1.0f);
                break;
            case 2: // Corner
                DrawCorneredBox(fg, x, hy, boxWidth, boxHeight, boxColor, 1.0f);
                break;
            default:
                break;
            }
        }

        // ── Health bar ───────────────────────────────────────────────────
        if (g_Esp.health_bar && g_Esp.health_bar_type != 0) {
            const float liveBoxHeight = std::fabs(hy - ry);
            const float scaledBoxHeight = (liveBoxHeight < 5.0f ? 50.0f : liveBoxHeight) * 1.15f;
            const float boxTopY = hy - 1.0f - (scaledBoxHeight - (liveBoxHeight < 5.0f ? 50.0f : liveBoxHeight));
            const float boxLeftX = hx - (boxWidth / 2.0f);

            const float fontQuote = 0.75f;
            const float fontSize = ImGui::GetFontSize() * fontQuote;

            char healthText[16];

            switch (g_Esp.health_bar_type) {
            case 1: // Left
            {
                DrawVerticalHealthBar(fg, p.health, ImVec2(boxLeftX - 5.0f, boxTopY), scaledBoxHeight);

                std::snprintf(healthText, sizeof(healthText), "%d", static_cast<int>(p.health));
                const ImVec2 textPos(boxLeftX - 0.5f, boxTopY + scaledBoxHeight + 1.0f);

                float ratio = static_cast<float>(p.health) / kMaxHealth;
                ImU32 textColor = IM_COL32(255, 255, 255, 200);
                if (ratio <= 0.25f) textColor = IM_COL32(255, 60, 60, 220);
                else if (ratio <= 0.50f) textColor = IM_COL32(255, 215, 0, 220);

                fg->AddText(ImGui::GetFont(), fontSize, textPos, textColor, healthText);
                break;
            }
            case 2: // Right
            {
                DrawVerticalHealthBar(fg, p.health, ImVec2(boxLeftX + boxWidth + 5.0f, boxTopY), scaledBoxHeight);

                std::snprintf(healthText, sizeof(healthText), "%d", static_cast<int>(p.health));
                const ImVec2 textPos(boxLeftX + boxWidth + 9.5f, boxTopY + scaledBoxHeight + 1.0f);

                float ratio = static_cast<float>(p.health) / kMaxHealth;
                ImU32 textColor = IM_COL32(255, 255, 255, 200);
                if (ratio <= 0.25f) textColor = IM_COL32(255, 60, 60, 220);
                else if (ratio <= 0.50f) textColor = IM_COL32(255, 215, 0, 220);

                fg->AddText(ImGui::GetFont(), fontSize, textPos, textColor, healthText);
                break;
            }
            case 3: // Bottom full box
                DrawHealthBarBelowFullBox(fg, p.health, hx - (boxWidth / 2.0f), hy, boxWidth, boxHeight);
                break;
            case 4: // Text only
            {
                std::snprintf(healthText, sizeof(healthText), "%d HP", static_cast<int>(p.health));
                const ImVec2 textPos(boxLeftX + boxWidth + 7.0f, boxTopY + scaledBoxHeight + 1.0f);

                const float ratio = static_cast<float>(p.health) / kMaxHealth;
                ImU32 mainColor = IM_COL32(3, 252, 32, 250);
                if (ratio <= 0.25f) mainColor = IM_COL32(255, 60, 60, 250);
                else if (ratio <= 0.50f) mainColor = IM_COL32(255, 215, 0, 250);

                fg->AddText(ImGui::GetFont(), fontSize, textPos, mainColor, healthText);
                break;
            }
            default:
                break;
            }
        }

        // ── Name / distance / moco / level (ff-india text block) ─────────
        if (g_Esp.name || g_Esp.distance || g_Esp.level || g_Esp.moco) {
            const float base = ImGui::GetFontSize();
            const float nameFontSize = base * 0.80f;
            const float distFontSize = base * 0.70f;
            const float levelFontSize = base * 0.75f;

            const char* playerName = p.name.empty() ? "BOT" : p.name.c_str();
            const ImVec2 textSize = MeasureText(playerName, nameFontSize);
            const ImVec2 textPos(hx - (textSize.x / 2.0f), hy - 50.0f);

            if (g_Esp.name)
                TextOutlined(fg, textPos, playerNameColor, playerName, nameFontSize);

            ImVec2 mocoBasePos;
            if (g_Esp.distance) {
                char distanceText[16];
                std::snprintf(distanceText, sizeof(distanceText), "%dm", p.distance);

                const ImVec2 distSize = MeasureText(distanceText, distFontSize);
                const ImVec2 distPos(textPos.x + (textSize.x - distSize.x) / 2.0f,
                                     textPos.y + textSize.y + 1.0f);

                TextOutlined(fg, distPos, distTextColor, distanceText, distFontSize);
                mocoBasePos = ImVec2(distPos.x + distSize.x / 2.0f, distPos.y + distSize.y);
            } else {
                mocoBasePos = ImVec2(textPos.x + textSize.x / 2.0f,
                                     textPos.y + textSize.y + 5.0f);
            }

            if (g_Esp.moco) {
                const float triangleHeight = 6.0f;
                const float triangleBase = 10.0f;
                const ImVec2 triangleCenter(mocoBasePos.x, mocoBasePos.y + 8.0f);

                const ImVec2 tri[3] = {
                    ImVec2(triangleCenter.x - triangleBase / 2.0f, triangleCenter.y),
                    ImVec2(triangleCenter.x + triangleBase / 2.0f, triangleCenter.y),
                    ImVec2(triangleCenter.x, triangleCenter.y + triangleHeight)
                };
                fg->AddTriangleFilled(tri[0], tri[1], tri[2], IM_COL32(15, 252, 3, 255));
            }

            if (g_Esp.level) {
                char levelText[16];
                std::snprintf(levelText, sizeof(levelText), "%d", p.level);

                const ImVec2 levelTextSize = MeasureText(levelText, levelFontSize);

                const float paddingX = 6.0f;
                const float paddingY = 2.0f;
                const float spacing = 8.0f;

                const ImVec2 boxSize(levelTextSize.x + 2 * paddingX, levelTextSize.y + 2 * paddingY);
                const ImVec2 levelPos(textPos.x - boxSize.x - spacing, textPos.y - paddingY);

                const ImU32 lvlColor = LevelColor(p.level);

                fg->AddRectFilled(ImVec2(levelPos.x - 2, levelPos.y - 2),
                                  ImVec2(levelPos.x + boxSize.x + 2, levelPos.y + boxSize.y + 2),
                                  (lvlColor & 0x00FFFFFF) | 0x40000000, 6.0f);
                fg->AddRectFilled(levelPos,
                                  ImVec2(levelPos.x + boxSize.x, levelPos.y + boxSize.y),
                                  lvlColor, 6.0f);
                fg->AddRect(levelPos,
                            ImVec2(levelPos.x + boxSize.x, levelPos.y + boxSize.y),
                            IM_COL32(0, 0, 0, 180), 6.0f, 0, 1.2f);
                fg->AddText(ImGui::GetFont(), levelFontSize,
                            ImVec2(levelPos.x + paddingX, levelPos.y + paddingY),
                            IM_COL32(255, 255, 255, 255), levelText);
            }
        }

        // ── Weapon name ──────────────────────────────────────────────────
        if (g_Esp.weapon_name && p.weapon_id != 0) {
            const std::string gunName = Namegun::GetGunName(p.weapon_id);
            const float fontSize = ImGui::GetFontSize() * 0.85f;
            const ImVec2 textSize = MeasureText(gunName.c_str(), fontSize);
            const ImVec2 textPos(rx - (textSize.x / 2.0f), ry + 32.0f);

            TextOutlined(fg, textPos, gunColor, gunName.c_str(), fontSize);
        }

        // ── Weapon icon (ff-india geometry) ──────────────────────────────
        if (g_Esp.gun_icons && p.weapon_id != 0 && g_icon_font) {
            const std::string icon = Namegun::GetGunIcon(p.weapon_id);
            if (!icon.empty()) {
                // Same defaults as ff-india Globals: IconScale 0.72,
                // IconOffsetX 63.0, IconOffsetY 0.5.
                constexpr float kIconScale = 0.72f;
                constexpr float kIconOffsetX = 63.0f;
                constexpr float kIconOffsetY = 0.5f;

                const float iconSize = g_icon_font->FontSize * kIconScale;
                const ImVec2 iconTextSize =
                    g_icon_font->CalcTextSizeA(iconSize, FLT_MAX, 0.0f, icon.c_str());
                const ImVec2 iconPos(rx - iconTextSize.x * 2.7f + kIconOffsetX,
                                     ry + 25.0f + kIconOffsetY);

                IconOutlined(fg, g_icon_font, iconSize, iconPos, weaponIconColor, icon.c_str());
            }
        }
    }

    // ff-india watermark: always drawn once the kernel/ADB link is up.
    void DrawWatermarkTitle(ImDrawList* fg, int W) {
        const float titleSize = ImGui::GetFontSize();
        const char* titleText = "Cɾιɳȥσ Cԋҽαƚʂ";

        const ImVec2 ts = MeasureText(titleText, titleSize);
        const ImVec2 titlePos((W - ts.x) * 0.5f, 65.0f);

        fg->AddText(ImGui::GetFont(), titleSize,
                    ImVec2(titlePos.x + 1.0f, titlePos.y + 1.0f),
                    IM_COL32(0, 0, 0, 255), titleText);
        fg->AddText(ImGui::GetFont(), titleSize, titlePos,
                    IM_COL32(255, 255, 255, 255), titleText);
    }

    void DrawEsp() {
        if (!g_active || !g_hwnd)
            return;

        const ImGuiIO& io = ImGui::GetIO();
        const int W = static_cast<int>(io.DisplaySize.x);
        const int H = static_cast<int>(io.DisplaySize.y);
        if (W < 64 || H < 64)
            return;

        ImDrawList* fg = ImGui::GetForegroundDrawList();

        // If the emulator is minimized/hidden, draw nothing (the frame is cleared).
        if (g_target && IsWindow(g_target)) {
            const HWND root = GetAncestor(g_target, GA_ROOT);
            if ((root && IsIconic(root)) || !IsWindowVisible(g_target))
                return;
        }

        if (!Kernel::IsConnected()) {
            if (g_Esp.master && g_target && IsWindow(g_target))
                TextOutlined(fg, ImVec2(8.0f, 8.0f),
                             IM_COL32(220, 120, 120, 170), "ESP waiting - kernel not connected", 12.0f);
            return;
        }

        // Connected (START KERNEL succeeded) -> show the watermark immediately,
        // even while Master ESP / elements are still disabled.
        DrawWatermarkTitle(fg, W);

        // ── Aim FOV ring (works independently of Master ESP) ─────────────
        if (g_Config.aim_fov_enabled) {
            const float radius = (g_Config.aim_fov > 4.0f) ? g_Config.aim_fov : 4.0f;
            const ImVec2 center(static_cast<float>(W) * 0.5f,
                                static_cast<float>(H) * 0.5f);
            fg->AddCircle(center, radius + 1.0f, IM_COL32(0, 0, 0, 70), 96, 1.0f);
            fg->AddCircle(center, radius, IM_COL32(255, 255, 255, 110), 96, 1.5f);
        }

        // ── Combat status (only while a combat feature is enabled) ───────
        const bool combat_on = g_Config.silent_aim || g_Config.external_collider ||
                               g_Config.aim_no_recoil || g_Config.fast_reload ||
                               g_Config.speed_boost || g_Config.x86_movement ||
                               g_Config.no_gravity_fly || g_Config.fly_x10 ||
                               g_Config.back_jump || g_Config.up_player;
        if (combat_on) {
            const int st = SilentAim::DebugState();
            char spd[24];
            if (g_Config.speed_boost)
                std::snprintf(spd, sizeof(spd), "%.1fx", g_Config.speed_multiplier);
            else
                std::snprintf(spd, sizeof(spd), "off");
            char info[256];
            std::snprintf(info, sizeof(info),
                          "Combat  target:%s  fire:%s  write:%s  fov:%.0fpx  ring:%s  spd:%s  x86:%s  bj:%s  up:%s  extcol:%s  fly:%s %.0fft",
                          (st & 2) ? "yes" : "no",
                          (st & 4) ? "yes" : "no",
                          (st & 8) ? "yes" : "no",
                          g_Config.aim_fov,
                          g_Config.aim_fov_enabled ? "on" : "off",
                          spd,
                          g_Config.x86_movement ? "on" : "off",
                          g_Config.back_jump ? "on" : "off",
                          g_Config.up_player ? "on" : "off",
                          g_Config.external_collider ? "on" : "off",
                          g_Config.no_gravity_fly ? "ng" :
                              (g_Config.fly_x10 ? "x10" : "off"),
                          g_Config.fly_height);
            TextOutlined(fg, ImVec2(8.0f, static_cast<float>(H) - 22.0f),
                         IM_COL32(200, 230, 200, 190), info, 12.0f);
        }

        if (!g_Esp.master)
            return;

        if (!g_target || !IsWindow(g_target)) {
            TextOutlined(fg, ImVec2(8.0f, 8.0f),
                         IM_COL32(220, 200, 120, 170), "ESP waiting - BlueStacks view not found", 12.0f);
            return;
        }

        EspData::Snapshot snap;
        EspData::GetSnapshot(snap);

        // Fresh data only. When the match ends the worker stops publishing and
        // the last frame ages out, so the ESP disappears in the lobby instead of
        // drawing the previous match on top of the menu.
        const bool stale = (snap.updated_ms == 0) ||
                           (GetTickCount64() - snap.updated_ms > 400);

        if (!snap.has_view || stale || snap.local_player == 0) {
            char dbg[160];
            std::snprintf(dbg, sizeof(dbg),
                          "ESP waiting - %s  local: 0x%X  entities: %d",
                          stale ? "not in match" : "view: no",
                          snap.local_player, static_cast<int>(snap.players.size()));
            TextOutlined(fg, ImVec2(8.0f, 8.0f),
                         IM_COL32(200, 200, 210, 160), dbg, 12.0f);
            return;
        }

        int realCount = 0, botCount = 0, femaleCount = 0;

        for (const auto& p : snap.players) {
            if (p.is_dead)
                continue;
            if (g_Esp.ignore_bots && p.is_bot)
                continue;
            if (static_cast<float>(p.distance) > g_Esp.distance_limit)
                continue;

            // Knocked players have almost no vertical head/root delta.
            const float wHeight = std::fabs(p.head.Y - p.root.Y);
            if (wHeight > 0.01f && wHeight < 0.75f)
                continue;

            if (p.is_bot) ++botCount; else ++realCount;
            if (p.is_female) ++femaleCount;

            DrawPlayer(snap, p, W, H);
        }

        // ── Enemy counter (title already drawn by DrawWatermarkTitle) ────
        if (g_Esp.show_enemy_count) {
            char header[128];
            std::snprintf(header, sizeof(header), "Players: %d | Bots: %d | Females: %d",
                          realCount, botCount, femaleCount);

            const float titleSize = ImGui::GetFontSize();
            const ImVec2 ts = MeasureText("Cɾιɳȥσ Cԋҽαƚʂ", titleSize);
            const ImVec2 hs = MeasureText(header, titleSize);
            const ImVec2 headerPos((W - hs.x) * 0.5f, 65.0f + ts.y + 4.0f);

            fg->AddText(ImGui::GetFont(), titleSize,
                        ImVec2(headerPos.x + 1.0f, headerPos.y + 1.0f),
                        IM_COL32(0, 0, 0, 255), header);
            fg->AddText(ImGui::GetFont(), titleSize, headerPos,
                        IM_COL32(200, 175, 255, 255), header);
        }

        if (g_Esp.credit_overlay) {
            TextOutlined(fg, ImVec2(static_cast<float>(W) - 190.0f, static_cast<float>(H) - 26.0f),
                         IM_COL32(200, 200, 210, 200), "KernelSilentAimMax", 12.0f);
        }
    }

} // namespace

    // ── Public API ───────────────────────────────────────────────────────
    static void KeepMenuAboveOverlay(HWND overlay, HWND menu);

    bool Start() {
        if (g_active)
            return true;

        SetProcessDPIAware();

        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.style = CS_CLASSDC;
        wc.lpfnWndProc = WndProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = L"KernelSilentAimMaxOverlay";
        RegisterClassExW(&wc);

        const int screenW = GetSystemMetrics(SM_CXSCREEN);
        const int screenH = GetSystemMetrics(SM_CYSCREEN);

        g_hwnd = CreateWindowExW(
            WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
            wc.lpszClassName,
            L"KernelSilentAimMax Overlay",
            WS_POPUP,
            0, 0, screenW, screenH,
            nullptr, nullptr, wc.hInstance, nullptr);

        if (!g_hwnd) {
            UnregisterClassW(wc.lpszClassName, wc.hInstance);
            return false;
        }

        MARGINS margins = { -1, -1, -1, -1 };
        DwmExtendFrameIntoClientArea(g_hwnd, &margins);
        SetLayeredWindowAttributes(g_hwnd, 0, 255, LWA_ALPHA);

        if (!CreateDeviceD3D(g_hwnd)) {
            CleanupDeviceD3D();
            DestroyWindow(g_hwnd);
            g_hwnd = nullptr;
            UnregisterClassW(wc.lpszClassName, wc.hInstance);
            return false;
        }

        ShowWindow(g_hwnd, SW_SHOWNOACTIVATE);
        UpdateWindow(g_hwnd);

        // Streamer mode survives overlay restarts (STOP/START KERNEL).
        if (g_streamer)
            ApplyStreamerModeWindows();

        // Start directly below the cheat menu so the ESP can never cover it.
        if (g_menu_hwnd)
            KeepMenuAboveOverlay(g_hwnd, g_menu_hwnd);

        // CreateContext() makes the new context current, so remember the menu
        // context and restore it before returning. Without this the main loop
        // would keep rendering on the overlay context whose font atlas is not
        // built yet (crashes inside ImGui::NewFrame).
        ImGuiContext* previous = ImGui::GetCurrentContext();

        g_imgui = ImGui::CreateContext();
        ImGui::SetCurrentContext(g_imgui);

        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.LogFilename = nullptr;

        static const ImWchar full_unicode_ranges[] = {
            0x0020, 0x052F, // Basic Latin, Latin-1, Latin Ext, IPA, Greek, Cyrillic
            0
        };
        if (GetFileAttributesW(L"C:\\Windows\\Fonts\\segoeui.ttf") != INVALID_FILE_ATTRIBUTES)
            io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", 14.0f, nullptr, full_unicode_ranges);
        else if (GetFileAttributesW(L"C:\\Windows\\Fonts\\bahnschrift.ttf") != INVALID_FILE_ATTRIBUTES)
            io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\bahnschrift.ttf", 14.0f, nullptr, full_unicode_ranges);
        else
            io.Fonts->AddFontDefault();

        // Weapon icon font - private-use glyphs 0xE000..0xE204, 40px, same
        // configuration as ff-india's FWork::Fonts::IconWeapon.
        static const ImWchar icon_ranges[] = { 0xE000, 0xE204, 0 };
        ImFontConfig icon_config;
        icon_config.OversampleH = 1;
        icon_config.OversampleV = 1;
        icon_config.PixelSnapH = true;
        g_icon_font = io.Fonts->AddFontFromMemoryCompressedTTF(
            weapon_icon_compressed_data, weapon_icon_compressed_size,
            40.0f, &icon_config, icon_ranges);

        ImGuiStyle& style = ImGui::GetStyle();
        style.AntiAliasedLines = true;
        style.AntiAliasedFill = true;
        ImGui::StyleColorsDark();

        ImGui_ImplWin32_Init(g_hwnd);
        ImGui_ImplDX11_Init(g_device, g_device_ctx);

        // Hand the main menu context back to the caller.
        ImGui::SetCurrentContext(previous);

        g_active = true;
        return true;
    }

    void Stop() {
        if (!g_active && !g_hwnd)
            return;

        // Join the data workers first: they read overlay state every pass and
        // their static std::thread objects must never be destroyed while still
        // running (that used to call std::terminate on exit).
        if (EspData::IsRunning())
            EspData::Stop();
        if (SilentAim::IsRunning())
            SilentAim::Stop();

        g_active = false;

        if (g_imgui) {
            ImGuiContext* previous = ImGui::GetCurrentContext();
            ImGui::SetCurrentContext(g_imgui);
            ImGui_ImplDX11_Shutdown();
            ImGui_ImplWin32_Shutdown();
            ImGui::DestroyContext(g_imgui);
            g_imgui = nullptr;
            if (previous != nullptr)
                ImGui::SetCurrentContext(previous);
        }

        CleanupDeviceD3D();

        if (g_hwnd) {
            DestroyWindow(g_hwnd);
            g_hwnd = nullptr;
        }

        UnregisterClassW(L"KernelSilentAimMaxOverlay", GetModuleHandleW(nullptr));
        g_target = nullptr;
    }

    // ESP must stay above the game, but the cheat menu must stay above the
    // ESP (otherwise ESP lines draw over the menu as soon as the game window
    // is clicked). Both windows are WS_EX_TOPMOST; re-raising the menu right
    // after the overlay keeps that order stable without stealing focus.
    static void KeepMenuAboveOverlay(HWND overlay, HWND menu) {
        if (!overlay || !menu || !IsWindow(overlay) || !IsWindow(menu))
            return;
        if (IsIconic(menu))
            return;

        const HWND fg = GetForegroundWindow();
        const HWND game_root =
            (g_target && IsWindow(g_target)) ? GetAncestor(g_target, GA_ROOT) : nullptr;
        const HWND menu_root = GetAncestor(menu, GA_ROOT);
        if (fg != menu_root && fg != game_root)
            return;

        SetWindowPos(overlay, HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
        SetWindowPos(menu, HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
    }

    void RenderFrame() {
        if (!g_active || !g_imgui || !g_hwnd)
            return;

        // The overlay is never shown on the login screen.
        if (!g_Config.is_logged_in)
            return;

        const ULONGLONG now = GetTickCount64();

        // ESP does not need 60 FPS: pace it at ~30 FPS, which halves the GPU
        // and DWM composition cost without any visible difference.
        static ULONGLONG lastFrame = 0;
        if (now - lastFrame < 30)
            return;
        lastFrame = now;

        // Follow the emulator window (~15 Hz is plenty).
        static ULONGLONG lastPositionSync = 0;
        if (now - lastPositionSync >= 66) {
            UpdatePosition();
            lastPositionSync = now;
        }

        // Keep the cheat menu above the ESP overlay (and the overlay above the
        // game). Cheap, but 4 syncs per second are plenty.
        static ULONGLONG lastZSync = 0;
        if (g_menu_hwnd && now - lastZSync >= 250) {
            lastZSync = now;
            KeepMenuAboveOverlay(g_hwnd, g_menu_hwnd);
        }

        // Streamer mode: re-assert once a second. Some GPU drivers / display
        // mode changes reset the display affinity, and this is cheap.
        static ULONGLONG lastAffinitySync = 0;
        if (g_streamer && now - lastAffinitySync >= 1000) {
            lastAffinitySync = now;
            ApplyStreamerModeWindows();
        }

        // Data worker runs while the kernel is connected and something needs
        // entity data: Master ESP, any of the combat features, or a speed boost
        // restore that is still pending.
        const bool combat_enabled = g_Config.silent_aim || g_Config.external_collider ||
                                    g_Config.aim_no_recoil || g_Config.fast_reload ||
                                    g_Config.speed_boost || g_Config.x86_movement ||
                                    g_Config.no_gravity_fly || g_Config.fly_x10 ||
                                    g_Config.back_jump || g_Config.up_player;
        const bool combat_pending = combat_enabled || SilentAim::NeedsRestore();
        if (Kernel::IsConnected() && (g_Esp.master || combat_pending)) {
            if (!EspData::IsRunning())
                EspData::Start();
        } else {
            if (EspData::IsRunning())
                EspData::Stop();
        }

        // Aim / silent aim / recoil / reload / speed worker follows the same
        // toggles. NeedsRestore keeps it alive for one more pass so the game's
        // delta time is put back after Speed Boost is switched off.
        if (Kernel::IsConnected() && combat_pending) {
            if (!SilentAim::IsRunning())
                SilentAim::Start();
        } else {
            if (SilentAim::IsRunning())
                SilentAim::Stop();
        }

        // Nothing to draw -> clear the transparent window once and idle.
        const bool draw_wanted = Kernel::IsConnected() &&
                                 (g_Esp.master || g_Config.aim_fov_enabled || combat_pending);
        static bool overlay_dirty = false;
        if (!draw_wanted) {
            if (overlay_dirty && g_rtv && g_device_ctx && g_swap) {
                const float clear[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
                g_device_ctx->OMSetRenderTargets(1, &g_rtv, nullptr);
                g_device_ctx->ClearRenderTargetView(g_rtv, clear);
                g_swap->Present(0, 0);
            }
            overlay_dirty = false;
            return;
        }
        overlay_dirty = true;

        ImGuiContext* previous = ImGui::GetCurrentContext();
        ImGui::SetCurrentContext(g_imgui);

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        const ImGuiIO& frame_io = ImGui::GetIO();
        g_screen_w.store(static_cast<int>(frame_io.DisplaySize.x));
        g_screen_h.store(static_cast<int>(frame_io.DisplaySize.y));

        DrawEsp();

        ImGui::Render();

        if (g_rtv && g_device_ctx && g_swap) {
            const float clear[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
            g_device_ctx->OMSetRenderTargets(1, &g_rtv, nullptr);
            g_device_ctx->ClearRenderTargetView(g_rtv, clear);
            ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
            g_swap->Present(0, 0);
        }

        ImGui::SetCurrentContext(previous);
    }

    bool IsActive() {
        return g_active;
    }

    HWND Window() {
        return g_hwnd;
    }

    void SetMenuWindow(HWND hwnd) {
        g_menu_hwnd = hwnd;
        // Menu window may be created after the toggle was already switched on.
        if (g_streamer)
            ApplyStreamerModeWindows();
    }

    void SetStreamerMode(bool enable) {
        g_streamer = enable;
        ApplyStreamerModeWindows();
    }

    bool StreamerModeActive() {
        return g_streamer && g_streamer_ok;
    }

    int ScreenWidth() {
        return g_screen_w.load();
    }

    int ScreenHeight() {
        return g_screen_h.load();
    }

} // namespace Overlay
