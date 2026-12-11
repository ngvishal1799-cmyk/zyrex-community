#include "silkui/silkui.hpp"
#include "silkui/window.hpp"

#include "ui/ui.hpp"
#include "ui/theme.hpp"

#include "config.h"
#include "esp_settings.h"
#include "overlay.h"
#include "kernel/kernel_bridge.hpp"
#include "kernel/offsets.hpp"

#include <timeapi.h>
#include <cstdlib>
#include <cstring>

#pragma comment(lib, "winmm.lib")

int WINAPI WinMain( HINSTANCE instance, HINSTANCE, LPSTR lpCmdLine, int )
{
    // Enable DPI awareness & 1ms timer resolution
    SetProcessDPIAware();
    timeBeginPeriod(1);

    // Initialize Offsets
    Offsets::BuildProfiles();
    Offsets::LoadFF_x32(g_Config.game_version);

    // Auto-login CLI switch support
    if (lpCmdLine && strstr(lpCmdLine, "--autologin")) {
        g_Config.is_logged_in = true;
        ui::set_main_menu();
    }

    const int init_w = static_cast< int >( ui::login_width );
    const int init_h = static_cast< int >( ui::login_height );
    const int screen_w = ::GetSystemMetrics( SM_CXSCREEN );
    const int screen_h = ::GetSystemMetrics( SM_CYSCREEN );

    silkui::window_config config;
    config.class_name = L"DICTATORS";
    config.title = L"DICTATORS";
    config.width = init_w;
    config.height = init_h;
    config.x = ( screen_w - init_w ) / 2;
    config.y = ( screen_h - init_h ) / 2;
    config.dpi_aware = true;

    silkui::app_window host;
    if ( !host.initialize( instance, config ) )
    {
        ::MessageBoxW( nullptr, L"DirectX 11 could not be initialized.", config.title.c_str( ), MB_OK | MB_ICONERROR );
        return EXIT_FAILURE;
    }
    silkui::app = { host.window( ), host.device( ), host.device_context( ), host.swap_chain( ) };

    ( void )ui::load_fonts( );
    if ( ui::is_in_main_menu( ) )
        ui::resize_to_main_window( );

    Overlay::SetMenuWindow(host.window());
    Overlay::SetStreamerMode(g_Config.streamer_mode);

    bool overlay_running = false;
    bool menu_visible = true;
    bool insert_was_down = ( ::GetAsyncKeyState( VK_INSERT ) & 0x8000 ) != 0;

    host.show( SW_SHOWDEFAULT );
    while ( host.pump_messages( ) )
    {
        if (ui::is_in_main_menu()) {
            g_Config.is_logged_in = true;
            if (!overlay_running) {
                overlay_running = Overlay::Start();
            }
        } else if (overlay_running) {
            Overlay::Stop();
            overlay_running = false;
        }

        host.begin_frame( );
        const bool insert_down = ( ::GetAsyncKeyState( VK_INSERT ) & 0x8000 ) != 0
            || ImGui::IsKeyDown( ImGuiKey_Insert );
        if ( insert_down && !insert_was_down )
        {
            menu_visible = !menu_visible;
            host.show( menu_visible ? SW_SHOWNOACTIVATE : SW_HIDE );
        }
        insert_was_down = insert_down;
        if ( menu_visible )
            ui::render( );
        host.end_frame( );

        if (overlay_running) {
            Overlay::RenderFrame();
        }
    }

    Overlay::Stop();
    Kernel::Stop();
    timeEndPeriod(1);

    return EXIT_SUCCESS;
}
