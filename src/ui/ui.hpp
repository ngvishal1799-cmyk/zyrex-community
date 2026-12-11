#pragma once

#ifndef IMGUI_DEFINE_MATH_OPERATORS
#define IMGUI_DEFINE_MATH_OPERATORS
#endif

#include <imgui.h>
#include "fonts.hpp"

namespace ui
{
    // Combat Settings
    struct combat_vars
    {
        bool silent_aim = false;
        bool pull_enemy = false;
        bool show_aim_fov = false;
        bool no_recoil = false;
        bool no_reload = false;
        bool ignore_bots = false;
        bool ignore_knocked = false;

        float fov_radius = 1200.f;
        float aim_distance = 100.f;
        bool glitch_fire = false;
        bool sniper_scope = false;
        bool burst_fire = false;
    };

    // Player Settings
    struct player_vars_t
    {
        bool esp = true;
        bool line = true;
        ImVec4 line_color = ImVec4{ 1.f, 1.f, 1.f, 1.f };
        int line_anchor = 0;
        bool line_logo = true;
        bool box = false;
        bool fill = false;
        bool skeleton = false;
        bool name = false;
        bool visual_name = false;
        bool distance = false;
        bool moco = false;
        bool timer = false;
        bool rainbow = false;

        bool health = true;
        bool weapon_icon = false;
        bool weapon_name = false;
        bool origin_line = false;
        bool teammate_esp = false;
        bool ignore_bots = false;
        float range = 70.f;
    };

    // Exploits Settings
    struct exploit_vars
    {
        bool speed_hack = false;
        bool fly_hack = false;
        bool high_jump = false;
        bool no_clip = false;
        bool god_mode = false;
        bool teleport_kill = false;
        bool fake_lag = false;

        float speed_mult = 2.5f;
        float jump_height = 2.0f;
        bool ghost_mode = false;
        bool instant_revive = false;
        bool fast_medkit = false;
    };

    // Keybinds Settings
    struct keybind_vars
    {
        char aim_key[32] = "MOUSE 4";
        char silent_key[32] = "LALT";
        char trigger_key[32] = "MOUSE 5";
        char speed_key[32] = "LSHIFT";
        char menu_key[32] = "INSERT";

        char panic_key[32] = "END";
        char esp_key[32] = "F1";
        char fly_key[32] = "SPACE";
        char tp_key[32] = "V";
    };

    // System Settings
    struct system_vars
    {
        bool stream_proof = false;
        bool vsync = true;
        bool show_fps = true;
        bool auto_save = true;
        float menu_scale = 100.f;
        float watermark_alpha = 100.f;
    };

    inline combat_vars combat_cfg;
    inline player_vars_t player_cfg;
    inline exploit_vars exploit_cfg;
    inline keybind_vars keybind_cfg;
    inline system_vars system_cfg;

    // Backward compatibility for existing references
    inline bool bools[ 16 ]{
        true, false, false, false, false, false, false, false,
        false, false, false, false, false, false, false, false
    };
    inline bool ignore_bots_val = false;

    struct variables
    {
        int page = 1;
        float slider_filled_part = 70.f;
    };

    inline variables vars;

    inline constexpr float login_width = 432.f;
    inline constexpr float login_height = 452.f;

    void resize_to_main_window( );

    bool is_in_main_menu( );
    void set_main_menu( );

    ImVec2 frame_size( );
    void render( );
}
