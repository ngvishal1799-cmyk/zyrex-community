#pragma once
// ============================================================================
//  ESP settings - ported feature-set from D:\ff-india (ui/menu/views/EspTab.hpp)
//  Every checkbox from the original Visuals/ESP tab is present here.
//  All feature switches default to OFF - nothing is auto-enabled on launch.
// ============================================================================

struct EspSettings {
    // ── Master ───────────────────────────────────────────────────────────
    bool master = false;

    // ── Player ESP (card 1) ──────────────────────────────────────────────
    bool lines = false;
    bool box = false;
    bool name = false;
    bool distance = false;
    bool level = false;
    bool health_bar = false;

    float distance_limit = 300.0f;
    int box_type = 1;          // 0=None, 1=Full, 2=Corner
    int health_bar_type = 1;   // 0=None, 1=Left, 2=Right, 3=Bottom, 4=Text
    int line_type = 1;         // 0=Top, 1=Bottom, 2=Center

    // ── Info & markers (card 2) ─────────────────────────────────────────
    bool weapon_name = false;
    bool gun_icons = false;
    bool moco = false;
    bool wukong = false;
    bool show_enemy_count = false;
    bool ignore_bots = false;
    bool credit_overlay = false;

    float box_color[4]  = { 1.00f, 1.00f, 1.00f, 1.0f };
    float line_color[4] = { 1.00f, 1.00f, 1.00f, 1.0f };
    float gun_color[4]  = { 1.00f, 1.00f, 1.00f, 1.0f };
    float text_color[4]        = { 1.00f, 1.00f, 1.00f, 1.0f }; // player name
    float distance_color[4]    = { 1.00f, 1.00f, 1.00f, 1.0f }; // "123m" text
    float weapon_icon_color[4] = { 1.00f, 1.00f, 1.00f, 1.0f }; // weapon icon

    // ── Chams & skins (card 3) ──────────────────────────────────────────
    bool connect_chams = false;
    bool chams_3d = false;
    bool wukong_chams = false;

    bool skin_changer = false;
    bool cloth_changer = false;
    bool show_skin_picker = false;

    // ── Loot ESP (card 4) ───────────────────────────────────────────────
    bool loot_enabled = false;
    bool loot_distance_label = false;
    bool loot_battle_mode = false;
    int loot_battle_key = 0;

    float loot_render_distance = 120.0f;
    bool loot_pistol = false;
    bool loot_rifle = false;
    bool loot_shotgun = false;
    bool loot_sniper = false;
};

extern EspSettings g_Esp;
