#pragma once

#include <imgui.h>

namespace ui::theme
{
    inline constexpr float frame_width = 920.f;
    inline constexpr float frame_height = 637.f;
    inline constexpr float rounding = 24.f;

    inline float primary_rgb[3]{ 0.149f, 0.592f, 0.620f };
    inline float secondary_rgb[3]{ 0.518f, 0.435f, 0.855f };
    inline float background_rgb[3]{ 0.949f, 0.973f, 0.988f };
    inline float glow = 0.75f;

    inline ImU32 background, background_a20;
    inline ImU32 surface, surface_2, surface_2_a60, surface_3, surface_4, surface_5, surface_6;
    inline ImU32 surface_7, surface_7_a62, surface_8, surface_9, surface_10, surface_11, surface_12_a60;
    inline ImU32 surface_13, surface_14, surface_15, surface_16, surface_17, surface_18, surface_19;
    inline ImU32 surface_20, surface_21, surface_22, surface_23, surface_24, surface_25, surface_26;
    inline ImU32 surface_27, surface_28, surface_29, surface_30, surface_31, surface_32, surface_33;
    inline ImU32 surface_34, surface_35;
    inline ImU32 border, border_2, border_3, border_4, border_5, border_6;
    inline ImU32 border_red, border_red_2, border_red_3, border_red_4, border_red_5, border_red_6;
    inline ImU32 border_red_7, border_red_8, border_red_9, border_red_10, border_red_11;
    inline ImU32 text, text_muted, text_subtle, text_faint, text_red, text_red_2;
    inline ImU32 text_5, text_6, text_7, text_8, text_9, text_10, text_11, text_12;
    inline ImU32 text_13, text_14, text_15, text_16;
    inline ImU32 icon, icon_muted, icon_subtle, icon_faint, icon_red, icon_red_2, icon_red_3;
    inline ImU32 accent, aurora, glass, danger, shine, knob, card_fill, card_border;
    inline ImU32 fill_orange, fill_red, fill_red_2, fill_red_3, fill_red_4, fill_red_5;
    inline ImU32 fill_red_6, fill_red_7, fill_red_8, fill_red_9, fill_red_10, fill_red_11;

    inline ImU32 blend( ImU32 from, ImU32 to, float amount, float alpha = 1.f )
    {
        const ImVec4 a = ImGui::ColorConvertU32ToFloat4( from );
        const ImVec4 b = ImGui::ColorConvertU32ToFloat4( to );
        return ImGui::ColorConvertFloat4ToU32( ImVec4{
            a.x + ( b.x - a.x ) * amount,
            a.y + ( b.y - a.y ) * amount,
            a.z + ( b.z - a.z ) * amount, alpha
        } );
    }

    inline void apply( )
    {
        background = ImGui::ColorConvertFloat4ToU32( ImVec4{ background_rgb[0], background_rgb[1], background_rgb[2], 1.f } );
        accent = ImGui::ColorConvertFloat4ToU32( ImVec4{ primary_rgb[0], primary_rgb[1], primary_rgb[2], 1.f } );
        aurora = ImGui::ColorConvertFloat4ToU32( ImVec4{ secondary_rgb[0], secondary_rgb[1], secondary_rgb[2], 1.f } );
        const bool light = background_rgb[0] * 0.2126f + background_rgb[1] * 0.7152f + background_rgb[2] * 0.0722f > 0.55f;
        const ImU32 white = IM_COL32( 255, 255, 255, 255 );
        const ImU32 foreground = light ? IM_COL32( 25, 39, 60, 255 ) : IM_COL32( 240, 247, 255, 255 );
        const ImU32 raised = light ? blend( background, white, 0.82f ) : blend( background, white, 0.065f );
        const ImU32 tint = blend( accent, aurora, 0.45f );
        surface = surface_4 = surface_6 = surface_8 = surface_16 = surface_18 = raised;
        surface_20 = surface_21 = surface_22 = surface_27 = surface_31 = surface_35 = raised;
        surface_2 = surface_11 = surface_19 = surface_34 = blend( raised, tint, light ? 0.035f : 0.055f );
        surface_2_a60 = surface_12_a60 = blend( surface_2, surface_2, 0.f, 0.88f );
        surface_5 = surface_9 = surface_13 = surface_14 = surface_15 = surface_23 = surface_24 = blend( raised, tint, 0.10f );
        surface_7 = surface_25 = surface_26 = surface_29 = blend( raised, accent, 0.16f );
        surface_7_a62 = blend( surface_7, surface_7, 0.f, 0.62f );
        surface_3 = surface_10 = surface_17 = surface_30 = surface_32 = blend( raised, tint, 0.22f );
        surface_28 = accent;
        surface_33 = blend( foreground, raised, 0.42f );
        border = border_2 = border_3 = border_4 = border_5 = border_6 = blend( raised, tint, light ? 0.28f : 0.40f );
        border_red = border_red_2 = border_red_3 = border_red_5 = border_red_6 = border_red_7 = border;
        border_red_10 = border_red_11 = border;
        border_red_4 = border_red_8 = blend( raised, accent, 0.55f );
        border_red_9 = raised;
        text = foreground;
        text_subtle = text_7 = blend( foreground, raised, 0.12f );
        text_muted = text_5 = text_6 = text_8 = text_9 = blend( foreground, raised, 0.30f );
        text_faint = text_10 = text_11 = text_12 = text_13 = text_14 = text_15 = text_16 = blend( foreground, raised, 0.43f );
        text_red = text_red_2 = blend( foreground, accent, 0.35f );
        icon = icon_muted = icon_subtle = icon_faint = blend( foreground, tint, 0.55f );
        icon_red = icon_red_2 = accent;
        icon_red_3 = aurora;
        glass = blend( raised, raised, 0.f, 0.88f );
        background_a20 = blend( raised, raised, 0.f, 0.20f );
        danger = light ? IM_COL32( 184, 54, 88, 255 ) : IM_COL32( 255, 141, 165, 255 );
        shine = white;
        knob = IM_COL32( 252, 254, 255, 255 );
        card_fill = blend( raised, tint, light ? 0.025f : 0.04f, 0.93f );
        card_border = blend( raised, tint, light ? 0.23f : 0.42f );
        fill_orange = fill_red = fill_red_3 = fill_red_6 = fill_red_7 = fill_red_9 = blend( raised, tint, 0.12f );
        fill_red_2 = fill_red_4 = fill_red_5 = fill_red_8 = fill_red_10 = accent;
        fill_red_11 = aurora;
    }

    inline void reset( )
    {
        primary_rgb[0] = 0.149f; primary_rgb[1] = 0.592f; primary_rgb[2] = 0.620f;
        secondary_rgb[0] = 0.518f; secondary_rgb[1] = 0.435f; secondary_rgb[2] = 0.855f;
        background_rgb[0] = 0.949f; background_rgb[1] = 0.973f; background_rgb[2] = 0.988f;
        glow = 0.75f;
        apply( );
    }
}
