#pragma once
#include <string>
#include <vector>
#include <cmath>
#include <algorithm>
#include "imgui.h"

struct Config {
    // Auth & Login
    bool is_logged_in = false;
    char username[64] = "Admin";
    char password[64] = "SilentMax2026";
    bool remember_me = false;
    bool is_authenticating = false;
    float login_progress = 0.0f;
    std::string auth_status = "Ready to connect";
    float auth_timer = 0.0f;
    int auth_stage = 0;

    // 4-Side Outside Dock Positions (Exact match to ANKUSH CUTEY UI: 0=Left, 1=Top, 2=Right, 3=Bottom)
    enum DockPosition {
        DOCK_LEFT   = 0,
        DOCK_TOP    = 1,
        DOCK_RIGHT  = 2,
        DOCK_BOTTOM = 3
    };
    // Compatibility aliases
    static const int DOCK_OUTSIDE_LEFT   = DOCK_LEFT;
    static const int DOCK_OUTSIDE_TOP    = DOCK_TOP;
    static const int DOCK_OUTSIDE_RIGHT  = DOCK_RIGHT;
    static const int DOCK_OUTSIDE_BOTTOM = DOCK_BOTTOM;

    int nav_dock = DOCK_BOTTOM; // Fixed at Bottom (Attached to UI)
    bool is_dragging_nav = false;
    bool nav_grab_active = false;
    float nav_drag_start_x = 0.0f;
    float nav_drag_start_y = 0.0f;
    float nav_drag_off_x = 0.0f;
    float nav_drag_off_y = 0.0f;
    float nav_drag_x = 10.0f;
    float nav_drag_y = 48.0f;
    int nav_preview_dock = DOCK_BOTTOM;
    float nav_anim_pos = 0.0f;

    int active_tab = 0;       // 0=Aim, 1=Visuals, 2=Misc, 3=Configs, 4=Settings
    int active_subtab = 0;    // 0=Combat, 1=Anti-Aim, 2=Exploits
    int selected_weapon = 0;  // 0=Glock, 1=Deagle, 2=USP-S, 3=AK-47, 4=M4A4, 5=AWP, 6=Scout

    // Layout helper: Main Cheat Window Card Rect (wider 385x525 HD vertical card)
    inline void GetMainCardRect(float canvas_w, float canvas_h, float& x, float& y, float& w, float& h) const {
        w = 385.0f;
        h = 525.0f;
        x = (canvas_w - w) * 0.5f;
        y = 28.0f;
    }

    // Layout helper: Tab Bar Rect (Stable, attached directly to the bottom of Main Card)
    inline void GetNavBarRect(float canvas_w, float canvas_h, float& x, float& y, float& w, float& h) const {
        float mx, my, mw, mh;
        GetMainCardRect(canvas_w, canvas_h, mx, my, mw, mh);
        w = mw;
        h = 38.0f;
        x = mx;
        y = my + mh + 2.0f; // Attached cleanly right under the main card!
    }

    // Mathematical ClosestDockSide (Exact ANKUSH CUTEY UI logic)
    inline int ClosestDockSide(float canvas_w, float canvas_h, ImVec2 p) const {
        float mx, my, mw, mh;
        GetMainCardRect(canvas_w, canvas_h, mx, my, mw, mh);
        float cx = mx + mw * 0.5f;
        float cy = my + mh * 0.5f;
        float nx = (p.x - cx) / (mw * 0.5f);
        float ny = (p.y - cy) / (mh * 0.5f);
        if (fabsf(nx) > fabsf(ny)) {
            return (nx < 0.0f) ? DOCK_LEFT : DOCK_RIGHT;
        }
        return (ny < 0.0f) ? DOCK_TOP : DOCK_BOTTOM;
    }

    // Layout helper: Login Card Rect (Larger HD 340x310)
    inline void GetLoginCardRect(float canvas_w, float canvas_h, float& x, float& y, float& w, float& h) const {
        w = 340.0f;
        h = 310.0f;
        x = (canvas_w - w) * 0.5f;
        y = (canvas_h - h) * 0.5f;
    }

    // Ragebot - General
    bool enable_override = false;
    int override_key = 2; // [M3]
    bool silent_aim = false;
    int silent_key = 0;   // None -> the Silent Aim toggle alone is enough
    bool auto_fire = false;
    bool auto_wall = false;
    bool force_shoot = false;
    bool delay_shot = false;

    // Ragebot - working feature switches
    float aim_fov = 150.0f;         // Aim Fov value (crosshair selection radius, px)
    bool aim_fov_enabled = false;   // Aim Fov limit + on-screen ring
    bool aim_no_recoil = false;     // zero weapon recoil
    // External Collider: every eligible enemy's Hip bone pointer is replaced
    // with the head bone pointer (body shots resolve on the head collider)
    // and the bullet ray is synced to the head while shooting. Original
    // pointers are restored when the toggle goes off or the match changes.
    bool external_collider = false;
    bool fast_reload = false;       // NoReload flag on the weapon

    // Ragebot - Timewarp
    int timewarp_history = 4; // 0=Off, 1=Low, 2=Medium, 3=High, 4=Maximum

    // Ragebot - Movement
    bool duck_peek_assist = false;
    bool quick_peek_assist = false;
    int quick_peek_key = 3; // [ALT]
    // Back jump (ported from TELAPARADA BackJump.cpp): flips two GameVarDef
    // falling flags so the player keeps speed while falling backwards.
    bool back_jump = false;
    // Speed boost (reference Data.cpp "Speed Int / Speed Timer Boost"): scales
    // the game's fixed delta time, so the whole match ticks faster.
    bool speed_boost = false;
    float speed_multiplier = 2.0f; // 1.0x - 5.0x, controller lives in Accuracy
    // X86 movement (ported from the C# X86Movement class): rewrites the local
    // player's visual orientation quaternion from WASD + camera basis.
    bool x86_movement = false;

    // No Gravity Fly / Fly x10: writes the local player's transform position
    // through the same chain X86 movement uses (Bones::Root -> +0x8 -> +0x8 ->
    // +0x20, position at +0x60), so the character hovers instead of falling.
    // Space = up, Ctrl = down. Fly x10 additionally holds the player at
    // fly_height feet above the take-off point.
    bool no_gravity_fly = false;
    bool fly_x10 = false;
    float fly_speed = 10.0f;   // vertical units per second (x10 default)
    float fly_height = 10.0f;  // feet above the ground anchor (Fly x10)

    // Ragebot - Accuracy
    float hitchance = 100.0f;   // % of shots silent aim is allowed to redirect
    float min_damage = 0.0f;
    bool auto_stop = false;
    int auto_stop_key = 0;
    bool remove_spread = false;

    // Ragebot - Bones Selector
    bool bone_head = false;
    bool bone_neck = false;
    bool bone_chest = false;
    bool bone_pelvis = false;
    bool bone_arms = false;
    bool bone_legs = false;

    bool multipoint_head = false;
    bool multipoint_chest = false;
    bool multipoint_legs = false;

    float multipoints_scale = 0.0f; // 0 = Auto, >0 = %
    bool multipoints_auto = false;

    // Ragebot - Anti-Aim
    int aa_pitch = 1;       // 0=Off, 1=Down, 2=Zero, 3=Up, 4=Jitter
    int aa_yaw = 1;         // 0=Off, 1=Backward, 2=Spin, 3=Manual, 4=Jitter
    float aa_desync = 58.0f; // 0-60 degrees
    int aa_fakelag = 14;     // 1-16 ticks
    bool aa_invert = false;

    // Ragebot - Exploits
    bool exploit_doubletap = false;
    bool exploit_hideshots = false;
    bool exploit_teleport = false;
    int exploit_tickbase = 16;

    // Legitbot
    bool legit_aim_assist = false;
    float legit_smooth = 4.5f;
    float legit_fov = 8.0f;
    int legit_hitbox = 0; // 0=Nearest, 1=Head, 2=Chest

    // Visuals - ESP
    bool esp_box = false;
    int esp_box_type = 0; // 0=2D, 1=Corner, 2=3D
    bool esp_name = false;
    bool esp_health = false;
    bool esp_weapon = false;
    bool esp_skeleton = false;
    bool esp_snaplines = false;
    bool esp_chams = false;
    int esp_chams_type = 1; // 0=Flat, 1=Glow, 2=Metallic, 3=Wireframe
    float esp_color[4] = { 0.95f, 0.25f, 0.25f, 1.0f };
    bool esp_preview_rotate = false;

    // Misc
    bool misc_bhop = false;
    bool misc_autostrafe = false;
    bool misc_fastduck = false;
    bool misc_thirdperson = false;
    // Up player (ported from the C# UpPlayer class): lifts every visible
    // enemy by up_player_height while the trigger is held.
    bool up_player = false;
    float up_player_height = 0.7f; // 0.1 - 5.0 (0.7 = recommended, 3-4 = high lift)
    float misc_tp_dist = 120.0f;
    bool misc_crosshair = false;
    bool misc_watermark = false;

    // Streamer mode: hides the cheat menu window and the ESP overlay from every
    // screen-capture path (OBS display capture, Discord, Medal, Game Bar, ...).
    // They stay visible on the local screen, just not in the stream.
    bool streamer_mode = false;

    // Settings
    int theme_accent = 0; // 0=Red, 1=Cyan, 2=Violet, 3=Green
    float anim_speed = 1.0f;
    bool vsync = false;
    bool d3d11_hook_active = false;

    // Kernel / game profile (0=Primary, 1=Secondary, 2=India, 3=FF MAX)
    int game_version = 2; // Default: Free Fire MAX (com.dts.freefiremax)
    bool kernel_auto_start = false;

    // Profiles / Configs
    std::vector<std::string> configs = { "HvH Aggressive", "Legit Daily", "Sniper Only" };
    int active_config = 0;

    // ========================================================================
    // Android Backend Controller Settings & State Cache (Tab 5)
    // ========================================================================
    char backend_host[64] = "127.0.0.1";
    int backend_port = 28888;
    bool backend_auto_reconnect = true;

    // Combat & Aimbot (Backend)
    bool bk_enable_functions = false;     // [102]
    bool bk_aimkill_send = false;         // [1063]
    bool bk_target_360 = false;           // [59926]
    bool bk_downkill_normal = false;      // [5658]
    bool bk_rise_up = false;              // [111]
    bool bk_auto_telespot = false;        // [59910]
    bool bk_speed_timer = false;          // [517]
    bool bk_up_player = false;            // [1057]
    float bk_up_player_height = 0.7f;     // [1059]
    bool bk_safe_aimkill = false;         // [1058]
    bool bk_aimkill_take = false;         // [991925]
    bool bk_down_cover = false;           // [5666]
    bool bk_fly_80x_simple = false;       // [88480]
    float bk_flyhack_height = 15.0f;      // [5660]
    float bk_aimbot_fov = 104.0f;         // [104]
    bool bk_target_lock = false;          // [523]
    bool bk_auto_switch_safe = false;     // [508]
    bool bk_no_bullet_tracking = false;   // [889]
    bool bk_back_fake_fix = false;        // [1305]

    // Visuals & ESP (Backend)
    bool bk_esp_line = false;             // [1]
    bool bk_esp_box = false;              // [2]
    bool bk_esp_health = false;           // [3]
    bool bk_esp_distance = false;         // [4]
    bool bk_esp_name = false;             // [9]
    bool bk_esp_draw_fov = false;         // [16]
    bool bk_esp_headline = false;         // [17]
    bool bk_esp_weapon_icon = false;      // [32]
    bool bk_esp_grenade = false;          // [33]
    bool bk_match_timer_hud = false;      // [6003]
    int bk_esp_color = 0;                 // [5] (0=White, 1=Green, 2=Orange, 3=Red, 4=Black, 5=Yellow, 6=Cyan, 7=Magenta, 8=Gray, 9=Purple)
    int bk_line_type = 0;                 // [6] (0=Top, 1=Center, 2=Bottom)
    int bk_box_type = 0;                  // [7] (0=2D, 1=3D, 2=Corner)

    // Special Exploits & Look Changer (Backend)
    bool bk_black_sky = false;            // [7001]
    bool bk_chrono_defender = false;      // [5661]
    bool bk_football_invisible = false;   // [5662]
    bool bk_cancel_invisible = false;     // [5663]
    bool bk_grenade_crasher = false;      // [5677]
    float bk_grenade_splinters = 64.0f;   // [5678]
    bool bk_bypass_india_400 = true;      // [5020] Anti-ban bypass enabled by default
    bool bk_look_changer_master = false;  // [7100]
    bool bk_look_changer_others = false;  // [7101]
    int bk_look_changer_preset = 0;       // [7127..7131] (0 to 4)
};

extern Config g_Config;
