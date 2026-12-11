#include "ui.hpp"
#include "pages.hpp"
#include "widgets.hpp"
#include "theme.hpp"
#include "fonts.hpp"

#include "config.h"
#include "esp_settings.h"
#include "overlay.h"
#include "kernel/kernel_bridge.hpp"
#include "kernel/offsets.hpp"

#include <cstdio>
#include <cmath>

namespace ui::pages
{
    using namespace silkui;

    namespace
    {
        struct card_luminous_entry
        {
            float x = -9999.f;
            float y = -9999.f;
            float hover = 0.f;
            float progress = 0.f;
            bool was_hovered = false;
        };

        inline card_luminous_entry& get_card_luminous( ImVec2 at )
        {
            static card_luminous_entry entries[ 128 ];
            for ( auto& e : entries )
            {
                if ( fabsf( e.x - at.x ) < 1.5f && fabsf( e.y - at.y ) < 1.5f )
                    return e;
            }
            for ( auto& e : entries )
            {
                if ( e.x < -9000.f )
                {
                    e.x = at.x;
                    e.y = at.y;
                    return e;
                }
            }
            return entries[ 0 ];
        }

        inline void add_slanted_quad_multicolor( ImDrawList* draw,
            ImVec2 p0, ImVec2 p1, ImVec2 p2, ImVec2 p3,
            ImU32 col_left, ImU32 col_right )
        {
            draw->PrimReserve( 6, 4 );
            const ImDrawIdx idx = (ImDrawIdx)draw->_VtxCurrentIdx;
            draw->PrimWriteIdx( idx );
            draw->PrimWriteIdx( (ImDrawIdx)(idx + 1) );
            draw->PrimWriteIdx( (ImDrawIdx)(idx + 2) );
            draw->PrimWriteIdx( idx );
            draw->PrimWriteIdx( (ImDrawIdx)(idx + 2) );
            draw->PrimWriteIdx( (ImDrawIdx)(idx + 3) );

            const ImVec2 uv = draw->_Data->TexUvWhitePixel;
            draw->PrimWriteVtx( p0, uv, col_left );
            draw->PrimWriteVtx( p1, uv, col_right );
            draw->PrimWriteVtx( p2, uv, col_right );
            draw->PrimWriteVtx( p3, uv, col_left );
        }

        inline void draw_card_surface( ImDrawList* draw, ImVec2 at, ImVec2 size )
        {
            const float glow = ImSaturate( theme::glow );
            const ImU32 halo = mix_color( theme::accent, theme::aurora, 0.4f );
            add_rounded_rect_filled( draw, at + ImVec2{ 0.f, 2.f }, at + size + ImVec2{ 0.f, 2.f }, corner_radii{ 9.f }, fade( theme::text_muted, 0.045f ) );
            add_rounded_rect_stroke( draw, at - ImVec2{ 2.f, 2.f }, at + size + ImVec2{ 2.f, 2.f }, corner_radii{ 11.f }, fade( halo, 0.035f * glow ), 3.f );
            add_rounded_rect_stroke( draw, at - ImVec2{ 0.5f, 0.5f }, at + size + ImVec2{ 0.5f, 0.5f }, corner_radii{ 9.5f }, fade( halo, 0.10f * glow ), 2.f );
            add_rounded_rect_filled( draw, at, at + size, corner_radii{ 9.f }, theme::card_fill );
            add_rounded_rect_stroke( draw, at + ImVec2{ 0.5f, 0.5f }, at + size - ImVec2{ 0.5f, 0.5f }, corner_radii{ 8.5f }, mix_color( theme::card_border, halo, 0.22f * glow ), 1.f );
            draw->AddLine( at + ImVec2{ 9.f, 1.f }, at + ImVec2{ size.x - 9.f, 1.f }, fade( theme::shine, 0.42f * glow ), 1.f );

            card_luminous_entry& lum = get_card_luminous( at );
            const bool hovered = ImGui::IsMouseHoveringRect( at, at + size );

            const float dt = ImGui::GetIO().DeltaTime > 0.0001f ? ImGui::GetIO().DeltaTime : 1.f / 60.f;

            if ( hovered && !lum.was_hovered )
            {
                if ( lum.hover < 0.15f )
                    lum.progress = 0.f;
            }
            lum.was_hovered = hovered;

            if ( hovered )
                lum.hover = ImMin( 1.f, lum.hover + dt * 8.0f );
            else
                lum.hover = ImMax( 0.f, lum.hover - dt * 3.5f );

            if ( lum.hover > 0.005f )
            {
                lum.progress += dt * 2.50f;
                if ( lum.progress >= 1.20f )
                    lum.progress -= 1.20f;

                const float intensity = lum.hover * glow;
                const float slant = 32.f;

                const float t = ImClamp( lum.progress / 1.0f, 0.f, 1.f );
                const float center_x = at.x - 60.f + t * ( size.x + 120.f );

                draw->PushClipRect( at, at + size, true );

                const float top_y = at.y;
                const float bot_y = at.y + size.y;
                const float top_center = center_x - slant * 0.5f;
                const float bot_center = center_x + slant * 0.5f;

                // 1. Broad soft ambient satin wings
                const float r1 = 60.f;
                const ImU32 ambient = mix_color( theme::accent, theme::shine, 0.25f );
                const ImU32 col_amb_0 = fade( ambient, 0.f );
                const ImU32 col_amb_1 = fade( ambient, 0.196f * intensity );

                add_slanted_quad_multicolor( draw,
                    ImVec2{ top_center - r1, top_y }, ImVec2{ top_center, top_y },
                    ImVec2{ bot_center, bot_y }, ImVec2{ bot_center - r1, bot_y },
                    col_amb_0, col_amb_1 );

                add_slanted_quad_multicolor( draw,
                    ImVec2{ top_center, top_y }, ImVec2{ top_center + r1, top_y },
                    ImVec2{ bot_center + r1, bot_y }, ImVec2{ bot_center, bot_y },
                    col_amb_1, col_amb_0 );

                // 2. Focused radiant titanium-satin band
                const float r2 = 25.f;
                const ImU32 beam = mix_color( theme::aurora, theme::shine, 0.3f );
                const ImU32 col_beam_0 = fade( beam, 0.f );
                const ImU32 col_beam_1 = fade( beam, 0.353f * intensity );

                add_slanted_quad_multicolor( draw,
                    ImVec2{ top_center - r2, top_y }, ImVec2{ top_center, top_y },
                    ImVec2{ bot_center, bot_y }, ImVec2{ bot_center - r2, bot_y },
                    col_beam_0, col_beam_1 );

                add_slanted_quad_multicolor( draw,
                    ImVec2{ top_center, top_y }, ImVec2{ top_center + r2, top_y },
                    ImVec2{ bot_center + r2, bot_y }, ImVec2{ bot_center, bot_y },
                    col_beam_1, col_beam_0 );

                // 3. Crisp specular white sheen core
                const float r3 = 8.f;
                const ImU32 col_spec_0 = fade( theme::shine, 0.f );
                const ImU32 col_spec_1 = fade( theme::shine, 0.647f * intensity );

                add_slanted_quad_multicolor( draw,
                    ImVec2{ top_center - r3, top_y }, ImVec2{ top_center, top_y },
                    ImVec2{ bot_center, bot_y }, ImVec2{ bot_center - r3, bot_y },
                    col_spec_0, col_spec_1 );

                add_slanted_quad_multicolor( draw,
                    ImVec2{ top_center, top_y }, ImVec2{ top_center + r3, top_y },
                    ImVec2{ bot_center + r3, bot_y }, ImVec2{ bot_center, bot_y },
                    col_spec_1, col_spec_0 );

                // 4. Luminous bottom accent line streak
                const float line_y = at.y + size.y - 0.5f;
                const float line_x0 = bot_center - 28.f;
                const float line_x1 = bot_center + 28.f;
                draw->AddLine( ImVec2{ line_x0, line_y }, ImVec2{ line_x1, line_y },
                    fade( mix_color( theme::accent, theme::shine, 0.25f ), 0.902f * intensity ), 1.5f );

                draw->PopClipRect( );

                add_rounded_rect_stroke( draw,
                    at + ImVec2{ 0.5f, 0.5f }, at + size - ImVec2{ 0.5f, 0.5f },
                    corner_radii{ 8.5f }, fade( mix_color( theme::accent, theme::aurora, 0.25f ), 0.353f * intensity ), 1.0f );
            }
        }

        void draw_switch_row( ImDrawList* draw, const char* label, bool& value, switch_state& state, ImVec2 at, ImVec2 size = ImVec2{ 361.f, 46.f } )
        {
            update_switch( state, value, at, at + size );
            draw_card_surface( draw, at, size );

            draw_text( draw, fonts::rubik_light_500_13, at + ImVec2{ 16.f, 16.f }, theme::text_subtle, label );

            draw_text( draw, fonts::rubik_light_600_12_5, at + ImVec2{ size.x - 70.f, 15.5f }, mix_color( theme::text_faint, theme::text_red, state.anim ), value ? "ON" : "OFF", align_right );
            widgets::draw_switch_visual( draw, at + ImVec2{ size.x - 60.f, 11.f }, ImVec2{ 44.f, 24.f }, state );
        }

        template<typename Callback>
        void draw_switch_row_cb( ImDrawList* draw, const char* label, bool& value, switch_state& state, ImVec2 at, Callback on_change, ImVec2 size = ImVec2{ 361.f, 46.f } )
        {
            const bool prev = value;
            draw_switch_row( draw, label, value, state, at, size );
            if ( prev != value )
            {
                on_change( value );
            }
        }

        void draw_color_swatch_row( ImDrawList* draw, const char* label, float color_arr[4], ImVec2 at, ImVec2 size = ImVec2{ 361.f, 46.f } )
        {
            const bool hover = ImGui::IsMouseHoveringRect( at, at + size );
            if ( hover && ImGui::IsMouseClicked( 0 ) )
            {
                if ( color_arr[0] > 0.5f && color_arr[1] > 0.5f )
                {
                    color_arr[0] = 1.0f; color_arr[1] = 0.15f; color_arr[2] = 0.12f; color_arr[3] = 1.0f;
                }
                else
                {
                    color_arr[0] = 1.0f; color_arr[1] = 1.0f; color_arr[2] = 1.0f; color_arr[3] = 1.0f;
                }
            }

            draw_card_surface( draw, at, size );

            draw_icon_glyph( draw, at + ImVec2{ 16.f, 16.5f }, theme::icon_red_2, icons::circle_dot_glyph );
            draw_text( draw, fonts::rubik_light_500_13, at + ImVec2{ 34.f, 16.f }, theme::text_subtle, label );

            const ImVec2 swatch_min = at + ImVec2{ size.x - 37.f, 14.f };
            const ImVec2 swatch_max = swatch_min + ImVec2{ 19.f, 19.f };
            add_rounded_rect_filled( draw, swatch_min, swatch_max, corner_radii{ 3.5f }, ImColor( color_arr[0], color_arr[1], color_arr[2], color_arr[3] ) );
            add_rounded_rect_stroke( draw, swatch_min, swatch_max, corner_radii{ 3.5f }, fade( theme::border, 0.71f ), 1.f );
        }

        void draw_dropdown_row( ImDrawList* draw, const char* label, int& current_idx, const char* const items[], int item_count, ImVec2 at, ImVec2 size = ImVec2{ 361.f, 46.f } )
        {
            float box_width = 104.f;
            ImFont* font = slot_font( fonts::rubik_light_500_12 );
            for ( int index = 0; index < item_count; ++index )
                box_width = ImMax( box_width, font->CalcTextSizeA( slot_font_size( fonts::rubik_light_500_12 ), FLT_MAX, 0.f, items[index] ).x + 36.f );
            const ImVec2 box_min = at + ImVec2{ size.x - box_width - 16.f, 11.f };
            const ImVec2 box_max = at + ImVec2{ size.x - 16.f, 36.f };

            const bool box_hover = ImGui::IsMouseHoveringRect( box_min, box_max );
            if ( box_hover && ImGui::IsMouseClicked( 0 ) )
            {
                current_idx = ( current_idx + 1 ) % item_count;
            }

            draw_card_surface( draw, at, size );

            draw_icon_glyph( draw, at + ImVec2{ 16.f, 16.5f }, theme::icon_red_3, icons::line_flow_diagonal_up_right_24_regular_glyph );
            draw_text( draw, fonts::rubik_light_500_13, at + ImVec2{ 34.f, 16.f }, theme::text_subtle, label );

            const ImU32 box_bg = box_hover ? theme::surface_7 : theme::surface_5;
            add_rounded_rect_filled( draw, box_min, box_max, corner_radii{ 3.f }, box_bg );
            add_rounded_rect_stroke( draw, box_min, box_max, corner_radii{ 3.f }, theme::border, 1.f );

            const char* disp = ( items && current_idx >= 0 && current_idx < item_count ) ? items[ current_idx ] : "Select";
            draw_text( draw, fonts::rubik_light_500_12, box_min + ImVec2{ 12.f, 4.5f }, theme::text_subtle, disp );

            const ImVec2 chev_pos = ImVec2{ box_max.x - 14.f, box_min.y + 11.f };
            draw->AddTriangleFilled( chev_pos, chev_pos + ImVec2{ 6.f, 0.f }, chev_pos + ImVec2{ 3.f, 3.5f }, theme::icon_subtle );
        }

        template<typename Callback>
        void draw_dropdown_row_cb( ImDrawList* draw, const char* label, int& current_idx, const char* const items[], int item_count, ImVec2 at, Callback on_change, ImVec2 size = ImVec2{ 361.f, 46.f } )
        {
            const int prev = current_idx;
            draw_dropdown_row( draw, label, current_idx, items, item_count, at, size );
            if ( prev != current_idx )
            {
                on_change( current_idx );
            }
        }

        void draw_slider_row( ImDrawList* draw, const char* label, float& value, float min_v, float max_v, const char* suffix, slider_state& state, ImVec2 at, ImVec2 size = ImVec2{ 361.f, 46.f } )
        {
            draw_card_surface( draw, at, size );

            const ImVec2 icon_c = at + ImVec2{ 20.f, 23.5f };
            draw->PathArcTo( icon_c, 5.f, 0.f, 6.28318f );
            draw->PathStroke( theme::accent, true, 1.5f );
            draw->AddCircleFilled( icon_c, 2.f, theme::accent );

            draw_text( draw, fonts::rubik_light_500_13, at + ImVec2{ 34.f, 16.f }, theme::text_subtle, label );

            const ImVec2 track_min = at + ImVec2{ 150.f, 22.f };
            const ImVec2 track_max = at + ImVec2{ size.x - 55.f, 24.5f };
            update_slider( state, value, min_v, max_v, track_min, track_max, track_min - ImVec2{ 5.f, 10.f }, track_max + ImVec2{ 5.f, 10.f } );

            const float range = max_v - min_v;
            const float frac = range > 0.001f ? ImClamp( ( value - min_v ) / range, 0.f, 1.f ) : 0.f;
            const float fill_w = ( track_max.x - track_min.x ) * frac;

            add_rounded_rect_filled( draw, track_min, track_max, corner_radii{ 1.5f }, theme::surface_3 );
            if ( fill_w > 0.f )
                add_rounded_rect_filled( draw, track_min, ImVec2{ track_min.x + fill_w, track_max.y }, corner_radii{ 1.5f }, theme::accent );
            draw->AddCircleFilled( ImVec2{ track_min.x + fill_w, at.y + 23.5f }, 3.5f, theme::knob );

            // Value label on right
            char val_buf[32];
            if ( suffix && suffix[0] != '\0' )
                snprintf( val_buf, sizeof( val_buf ), "%.0f%s", value, suffix );
            else
                snprintf( val_buf, sizeof( val_buf ), "%.0f", value );
            draw_text( draw, fonts::rubik_light_500_11_5, at + ImVec2{ size.x - 48.f, 16.f }, theme::text_subtle, val_buf );
        }

        bool draw_button_row( ImDrawList* draw, const char* label, button_state& state, ImVec2 at, ImVec2 size = ImVec2{ 361.f, 46.f }, bool is_refresh = false, const char* btn_tag = "RUN" )
        {
            update_button( state, at, at + size );
            draw_card_surface( draw, at, size );
            if ( state.hover > 0.01f )
                add_rounded_rect_filled( draw, at, at + size, corner_radii{ 9.f }, fade( mix_color( theme::accent, theme::shine, 0.25f ), 0.157f * ImSaturate( state.hover ) ) );

            if ( is_refresh )
            {
                const ImVec2 icon_center = at + ImVec2{ 20.f, 23.5f };
                draw->PathArcTo( icon_center, 5.5f, 0.5f, 5.5f );
                draw->PathStroke( theme::accent, false, 1.5f );
                draw->AddTriangleFilled( icon_center + ImVec2{ 3.5f, 2.5f }, icon_center + ImVec2{ 7.5f, 4.5f }, icon_center + ImVec2{ 3.5f, 6.5f }, theme::accent );
                draw_text( draw, fonts::rubik_light_500_13, at + ImVec2{ 34.f, 16.f }, theme::text_subtle, label );
            }
            else
            {
                draw_text( draw, fonts::rubik_light_500_13, at + ImVec2{ 16.f, 16.f }, theme::text_subtle, label );
                const float tag_w = 78.f;
                const ImVec2 tag_min = at + ImVec2{ size.x - tag_w - 16.f, 12.f };
                const ImVec2 tag_max = tag_min + ImVec2{ tag_w, 23.f };
                add_rounded_rect_filled( draw, tag_min, tag_max, corner_radii{ 3.f }, mix_color( theme::surface_5, theme::surface_7, state.hover ) );
                add_rounded_rect_stroke( draw, tag_min, tag_max, corner_radii{ 3.f }, theme::border, 1.f );

                const ImVec2 tag_text_size = ImGui::CalcTextSize( btn_tag );
                const float tx = tag_min.x + ( tag_w - tag_text_size.x ) * 0.5f;
                draw_text( draw, fonts::rubik_light_500_11_5, ImVec2{ tx, tag_min.y + 4.f }, theme::text, btn_tag );
            }

            const bool clicked = ImGui::IsMouseHoveringRect( at, at + size ) && ImGui::IsMouseClicked( 0 );
            return clicked;
        }

        void draw_keybind_row( ImDrawList* draw, const char* label, char* key_val, button_state& state, ImVec2 at, ImVec2 size = ImVec2{ 361.f, 46.f } )
        {
            update_button( state, at, at + size );
            draw_card_surface( draw, at, size );

            draw_text( draw, fonts::rubik_light_500_13, at + ImVec2{ 16.f, 16.f }, theme::text_subtle, label );

            const ImVec2 badge_min = at + ImVec2{ size.x - 90.f, 12.f };
            const ImVec2 badge_max = badge_min + ImVec2{ 74.f, 23.f };
            const ImU32 badge_bg = mix_color( mix_color( theme::surface_5, theme::surface_7, state.hover ), theme::surface_26, state.press );
            add_rounded_rect_filled( draw, badge_min, badge_max, corner_radii{ 3.f }, badge_bg );
            add_rounded_rect_stroke( draw, badge_min, badge_max, corner_radii{ 3.f }, theme::border, 1.f );

            const char* disp_text = state.press ? "PRESS..." : key_val;
            draw_text( draw, fonts::rubik_light_500_11_5, badge_min + ImVec2{ 10.f, 4.f }, theme::text, disp_text );
        }

        void draw_status_row( ImDrawList* draw, const char* label, const char* value_text, ImU32 value_col, ImVec2 at, ImVec2 size = ImVec2{ 361.f, 46.f } )
        {
            draw_card_surface( draw, at, size );
            draw_text( draw, fonts::rubik_light_500_13, at + ImVec2{ 16.f, 16.f }, theme::text_subtle, label );

            const ImVec2 textSize = ImGui::CalcTextSize( value_text );
            const float badge_w = ImMax( textSize.x + 20.f, 95.f );
            const ImVec2 badge_min = at + ImVec2{ size.x - badge_w - 14.f, 12.f };
            const ImVec2 badge_max = badge_min + ImVec2{ badge_w, 23.f };
            add_rounded_rect_filled( draw, badge_min, badge_max, corner_radii{ 3.f }, theme::surface_5 );
            add_rounded_rect_stroke( draw, badge_min, badge_max, corner_radii{ 3.f }, theme::border, 1.f );

            const float tx = badge_min.x + ( badge_w - textSize.x ) * 0.5f;
            draw_text( draw, fonts::rubik_light_500_11_5, ImVec2{ tx, badge_min.y + 4.f }, value_col, value_text );
        }

        // ====================================================================
        // State structs for interactive animations
        // ====================================================================
        // Combat states
        switch_state combat_l_states[ 8 ];
        switch_state combat_r_states[ 2 ];
        slider_state combat_fov_slider{};
        slider_state combat_dist_slider{};
        slider_state combat_hit_slider{};
        slider_state combat_lift_slider{};

        // Player states
        switch_state player_l_states[ 8 ];
        switch_state player_r_states[ 7 ];
        slider_state player_range_slider{};

        // Exploits states
        switch_state exploit_l_states[ 5 ];
        switch_state exploit_r_states[ 4 ];
        slider_state exploit_speed_slider{};
        slider_state exploit_flyh_slider{};
        slider_state exploit_flys_slider{};

        // Keybinds states
        button_state keybind_l_states[ 8 ];
        button_state keybind_r_states[ 5 ];

        // System states
        button_state sys_kernel_btn{};
        button_state sys_unload_btn{};
        switch_state sys_l_states[ 2 ];
    }

    void combat( )
    {
        const ImVec2 origin = ImGui::GetWindowPos( );
        ImDrawList* draw = ImGui::GetWindowDrawList( );

        const float left_x = origin.x + 175.f;
        const float right_x = origin.x + 546.f;

        // ================= Left Column: Combat Essentials =================
        draw_switch_row( draw, "Silent Aim", g_Config.silent_aim, combat_l_states[0], ImVec2{ left_x, origin.y + 19.f + 0 * 51.f } );
        draw_switch_row( draw, "Show Aim FOV", g_Config.aim_fov_enabled, combat_l_states[1], ImVec2{ left_x, origin.y + 19.f + 1 * 51.f } );
        draw_switch_row( draw, "No Recoil", g_Config.aim_no_recoil, combat_l_states[2], ImVec2{ left_x, origin.y + 19.f + 2 * 51.f } );
        draw_switch_row( draw, "Fast Reload", g_Config.fast_reload, combat_l_states[3], ImVec2{ left_x, origin.y + 19.f + 3 * 51.f } );
        draw_switch_row( draw, "Ignore Bots", g_Esp.ignore_bots, combat_l_states[4], ImVec2{ left_x, origin.y + 19.f + 4 * 51.f } );
        draw_switch_row( draw, "Up Player", g_Config.up_player, combat_l_states[5], ImVec2{ left_x, origin.y + 19.f + 5 * 51.f } );
        draw_switch_row( draw, "External Collider", g_Config.external_collider, combat_l_states[6], ImVec2{ left_x, origin.y + 19.f + 6 * 51.f } );
        draw_switch_row( draw, "Burst Fire (Double Tap)", g_Config.exploit_doubletap, combat_l_states[7], ImVec2{ left_x, origin.y + 19.f + 7 * 51.f } );

        // ================= Right Column: Aim Tuning & Advanced Targeting =================
        draw_slider_row( draw, "FOV Radius", g_Config.aim_fov, 10.f, 2000.f, "px", combat_fov_slider, ImVec2{ right_x, origin.y + 19.f + 0 * 51.f } );
        draw_slider_row( draw, "Aim Distance", g_Esp.distance_limit, 10.f, 500.f, "m", combat_dist_slider, ImVec2{ right_x, origin.y + 19.f + 1 * 51.f } );
        draw_slider_row( draw, "Hitchance", g_Config.hitchance, 0.f, 100.f, "%", combat_hit_slider, ImVec2{ right_x, origin.y + 19.f + 2 * 51.f } );
        draw_slider_row( draw, "Up Player Lift", g_Config.up_player_height, 0.1f, 5.0f, "m", combat_lift_slider, ImVec2{ right_x, origin.y + 19.f + 3 * 51.f } );
        draw_switch_row( draw, "Remove Spread", g_Config.remove_spread, combat_r_states[0], ImVec2{ right_x, origin.y + 19.f + 4 * 51.f } );
        draw_switch_row( draw, "Hide Shots", g_Config.exploit_hideshots, combat_r_states[1], ImVec2{ right_x, origin.y + 19.f + 5 * 51.f } );
    }

    void player( )
    {
        const ImVec2 origin = ImGui::GetWindowPos( );
        ImDrawList* draw = ImGui::GetWindowDrawList( );

        const float left_x = origin.x + 175.f;
        const float right_x = origin.x + 546.f;

        static const char* const anchor_options[] = { "Top", "Bottom", "Center" };
        static const char* const box_options[]    = { "None", "Full", "Corner" };
        static const char* const health_options[] = { "None", "Left", "Right", "Bottom", "Text" };

        // ================= Left Column: ESP Primary Overlays =================
        draw_switch_row( draw, "Master ESP", g_Esp.master, player_l_states[0], ImVec2{ left_x, origin.y + 19.f + 0 * 51.f } );
        draw_switch_row( draw, "Line ESP", g_Esp.lines, player_l_states[1], ImVec2{ left_x, origin.y + 19.f + 1 * 51.f } );
        draw_color_swatch_row( draw, "Line Color", g_Esp.line_color, ImVec2{ left_x, origin.y + 19.f + 2 * 51.f } );
        draw_dropdown_row( draw, "Line Anchor", g_Esp.line_type, anchor_options, 3, ImVec2{ left_x, origin.y + 19.f + 3 * 51.f } );
        draw_switch_row( draw, "Line Logo", g_Esp.credit_overlay, player_l_states[2], ImVec2{ left_x, origin.y + 19.f + 4 * 51.f } );
        draw_switch_row( draw, "Box ESP", g_Esp.box, player_l_states[3], ImVec2{ left_x, origin.y + 19.f + 5 * 51.f } );
        draw_dropdown_row( draw, "Box Style", g_Esp.box_type, box_options, 3, ImVec2{ left_x, origin.y + 19.f + 6 * 51.f } );
        draw_color_swatch_row( draw, "Box Color", g_Esp.box_color, ImVec2{ left_x, origin.y + 19.f + 7 * 51.f } );
        draw_switch_row( draw, "Skeleton ESP", g_Config.esp_skeleton, player_l_states[4], ImVec2{ left_x, origin.y + 19.f + 8 * 51.f } );
        draw_switch_row( draw, "Name ESP", g_Esp.name, player_l_states[5], ImVec2{ left_x, origin.y + 19.f + 9 * 51.f } );
        draw_switch_row( draw, "Distance ESP", g_Esp.distance, player_l_states[6], ImVec2{ left_x, origin.y + 19.f + 10 * 51.f } );
        draw_switch_row( draw, "Moco Marker", g_Esp.moco, player_l_states[7], ImVec2{ left_x, origin.y + 19.f + 11 * 51.f } );

        // ================= Right Column: Status & Markers =================
        draw_switch_row( draw, "Health Bar", g_Esp.health_bar, player_r_states[0], ImVec2{ right_x, origin.y + 19.f + 0 * 51.f } );
        draw_dropdown_row( draw, "Health Style", g_Esp.health_bar_type, health_options, 5, ImVec2{ right_x, origin.y + 19.f + 1 * 51.f } );
        draw_switch_row( draw, "Weapon Icon", g_Esp.gun_icons, player_r_states[1], ImVec2{ right_x, origin.y + 19.f + 2 * 51.f } );
        draw_switch_row( draw, "Weapon Name", g_Esp.weapon_name, player_r_states[2], ImVec2{ right_x, origin.y + 19.f + 3 * 51.f } );
        draw_switch_row( draw, "Level ESP", g_Esp.level, player_r_states[3], ImVec2{ right_x, origin.y + 19.f + 4 * 51.f } );
        draw_switch_row( draw, "Count Enemy", g_Esp.show_enemy_count, player_r_states[4], ImVec2{ right_x, origin.y + 19.f + 5 * 51.f } );
        draw_switch_row( draw, "Connect Chams", g_Esp.connect_chams, player_r_states[5], ImVec2{ right_x, origin.y + 19.f + 6 * 51.f } );
        draw_switch_row( draw, "Chams 3D", g_Esp.chams_3d, player_r_states[6], ImVec2{ right_x, origin.y + 19.f + 7 * 51.f } );
        draw_slider_row( draw, "Range", g_Esp.distance_limit, 20.f, 500.f, "m", player_range_slider, ImVec2{ right_x, origin.y + 19.f + 8 * 51.f } );
    }

    void exploits( )
    {
        const ImVec2 origin = ImGui::GetWindowPos( );
        ImDrawList* draw = ImGui::GetWindowDrawList( );

        const float left_x = origin.x + 175.f;
        const float right_x = origin.x + 546.f;

        // ================= Left Column: Movement & Physics Exploits =================
        draw_switch_row( draw, "Speed Boost", g_Config.speed_boost, exploit_l_states[0], ImVec2{ left_x, origin.y + 19.f + 0 * 51.f } );
        draw_switch_row( draw, "No Gravity Fly", g_Config.no_gravity_fly, exploit_l_states[1], ImVec2{ left_x, origin.y + 19.f + 1 * 51.f } );
        draw_switch_row( draw, "Fly 80x Simple", g_Config.fly_x10, exploit_l_states[2], ImVec2{ left_x, origin.y + 19.f + 2 * 51.f } );
        draw_switch_row( draw, "Back Jump", g_Config.back_jump, exploit_l_states[3], ImVec2{ left_x, origin.y + 19.f + 3 * 51.f } );
        draw_switch_row( draw, "X86 Movement", g_Config.x86_movement, exploit_l_states[4], ImVec2{ left_x, origin.y + 19.f + 4 * 51.f } );

        // ================= Right Column: Tuners & Presets =================
        draw_slider_row( draw, "Speed Multiplier", g_Config.speed_multiplier, 1.0f, 5.0f, "x", exploit_speed_slider, ImVec2{ right_x, origin.y + 19.f + 0 * 51.f } );
        draw_slider_row( draw, "Fly Height", g_Config.fly_height, 15.0f, 100.0f, "ft", exploit_flyh_slider, ImVec2{ right_x, origin.y + 19.f + 1 * 51.f } );
        draw_slider_row( draw, "Fly Speed", g_Config.fly_speed, 1.0f, 50.0f, "/s", exploit_flys_slider, ImVec2{ right_x, origin.y + 19.f + 2 * 51.f } );
        draw_switch_row( draw, "Teleport Peek", g_Config.exploit_teleport, exploit_r_states[0], ImVec2{ right_x, origin.y + 19.f + 3 * 51.f } );
        draw_switch_row( draw, "Fast Duck", g_Config.misc_fastduck, exploit_r_states[1], ImVec2{ right_x, origin.y + 19.f + 4 * 51.f } );
        draw_switch_row( draw, "Auto Strafe", g_Config.misc_autostrafe, exploit_r_states[2], ImVec2{ right_x, origin.y + 19.f + 5 * 51.f } );
        draw_switch_row( draw, "Edge Jump", g_Config.duck_peek_assist, exploit_r_states[3], ImVec2{ right_x, origin.y + 19.f + 6 * 51.f } );
    }

    void keybinds( )
    {
        const ImVec2 origin = ImGui::GetWindowPos( );
        ImDrawList* draw = ImGui::GetWindowDrawList( );

        const float left_x = origin.x + 175.f;
        const float right_x = origin.x + 546.f;

        // Left Column: Key Bindings
        draw_keybind_row( draw, "Aim Key", keybind_cfg.aim_key, keybind_l_states[0], ImVec2{ left_x, origin.y + 19.f + 0 * 51.f } );
        draw_keybind_row( draw, "Silent Aim Key", keybind_cfg.silent_key, keybind_l_states[1], ImVec2{ left_x, origin.y + 19.f + 1 * 51.f } );
        draw_keybind_row( draw, "Triggerbot Key", keybind_cfg.trigger_key, keybind_l_states[2], ImVec2{ left_x, origin.y + 19.f + 2 * 51.f } );
        draw_keybind_row( draw, "Speed Key", keybind_cfg.speed_key, keybind_l_states[3], ImVec2{ left_x, origin.y + 19.f + 3 * 51.f } );
        draw_keybind_row( draw, "Menu Toggle Key", keybind_cfg.menu_key, keybind_l_states[4], ImVec2{ left_x, origin.y + 19.f + 4 * 51.f } );
        draw_keybind_row( draw, "Panic Key", keybind_cfg.panic_key, keybind_l_states[5], ImVec2{ left_x, origin.y + 19.f + 5 * 51.f } );
        draw_keybind_row( draw, "ESP Toggle Key", keybind_cfg.esp_key, keybind_l_states[6], ImVec2{ left_x, origin.y + 19.f + 6 * 51.f } );
        draw_keybind_row( draw, "Fly Key", keybind_cfg.fly_key, keybind_l_states[7], ImVec2{ left_x, origin.y + 19.f + 7 * 51.f } );

        // Right Column: Configuration & Actions
        if ( draw_button_row( draw, "Save Configuration", keybind_r_states[0], ImVec2{ right_x, origin.y + 19.f + 0 * 51.f }, ImVec2{ 361.f, 46.f }, false, "SAVE" ) ) {}
        if ( draw_button_row( draw, "Load Configuration", keybind_r_states[1], ImVec2{ right_x, origin.y + 19.f + 1 * 51.f }, ImVec2{ 361.f, 46.f }, false, "LOAD" ) ) {}
        if ( draw_button_row( draw, "Reset All Defaults", keybind_r_states[2], ImVec2{ right_x, origin.y + 19.f + 2 * 51.f }, ImVec2{ 361.f, 46.f }, false, "RESET" ) ) {}
        if ( draw_button_row( draw, "Copy to Clipboard", keybind_r_states[3], ImVec2{ right_x, origin.y + 19.f + 3 * 51.f }, ImVec2{ 361.f, 46.f }, false, "COPY" ) ) {}
        if ( draw_button_row( draw, "Paste from Clipboard", keybind_r_states[4], ImVec2{ right_x, origin.y + 19.f + 4 * 51.f }, ImVec2{ 361.f, 46.f }, false, "PASTE" ) ) {}
    }

    void system( )
    {
        const ImVec2 origin = ImGui::GetWindowPos( );
        ImDrawList* draw = ImGui::GetWindowDrawList( );

        const float left_x = origin.x + 175.f;
        const float right_x = origin.x + 546.f;

        static const char* const game_versions[] = {
            "FF NORMAL (1.130.1)",
            "Free Fire India",
            "Free Fire MAX"
        };

        const Kernel::Status ks = Kernel::GetStatus();
        const bool kernel_online = ( ks.state == Kernel::State::Connected );
        const bool kernel_busy   = ( ks.state == Kernel::State::Connecting );

        // ================= Left Column: Kernel & Display Controls =================
        draw_dropdown_row_cb( draw, "Game Version", g_Config.game_version, game_versions, 3, ImVec2{ left_x, origin.y + 19.f + 0 * 51.f },
            []( int v ) { Offsets::LoadFF_x32( v ); } );

        const char* kernel_btn_tag = kernel_busy ? "BUSY" : ( kernel_online ? "STOP" : "START" );
        if ( draw_button_row( draw, "Kernel Memory Engine", sys_kernel_btn, ImVec2{ left_x, origin.y + 19.f + 1 * 51.f }, ImVec2{ 361.f, 46.f }, false, kernel_btn_tag ) && !kernel_busy )
        {
            if ( kernel_online )
            {
                Kernel::Stop();
            }
            else
            {
                Offsets::LoadFF_x32( g_Config.game_version );
                Kernel::Start( g_Config.game_version );
            }
        }

        draw_switch_row_cb( draw, "Streamer Mode (OBS)", g_Config.streamer_mode, sys_l_states[0], ImVec2{ left_x, origin.y + 19.f + 2 * 51.f },
            []( bool v ) { Overlay::SetStreamerMode( v ); } );
        draw_switch_row( draw, "DirectX 11 V-Sync", g_Config.vsync, sys_l_states[1], ImVec2{ left_x, origin.y + 19.f + 3 * 51.f } );

        // ================= Right Column: Status & Telemetry =================
        const char* k_label = Kernel::StateLabel( ks.state );
        ImU32 k_col = kernel_online ? IM_COL32( 35, 139, 105, 255 ) : ( kernel_busy ? IM_COL32( 153, 106, 32, 255 ) : theme::text_muted );
        draw_status_row( draw, "Kernel State", k_label, k_col, ImVec2{ right_x, origin.y + 19.f + 0 * 51.f } );

        char pid_buf[32];
        if ( ks.pid != 0 )
            snprintf( pid_buf, sizeof( pid_buf ), "PID: %u", ks.pid );
        else
            snprintf( pid_buf, sizeof( pid_buf ), "None" );
        draw_status_row( draw, "Process PID", pid_buf, theme::text_muted, ImVec2{ right_x, origin.y + 19.f + 1 * 51.f } );

        char cr3_buf[32];
        if ( ks.cr3 != 0 )
            snprintf( cr3_buf, sizeof( cr3_buf ), "0x%llX", (unsigned long long)ks.cr3 );
        else
            snprintf( cr3_buf, sizeof( cr3_buf ), "0x0" );
        draw_status_row( draw, "CR3 Base", cr3_buf, theme::text_muted, ImVec2{ right_x, origin.y + 19.f + 2 * 51.f } );

        char il2cpp_buf[32];
        if ( ks.il2cpp_base != 0 )
            snprintf( il2cpp_buf, sizeof( il2cpp_buf ), "0x%llX", (unsigned long long)ks.il2cpp_base );
        else
            snprintf( il2cpp_buf, sizeof( il2cpp_buf ), "0x0" );
        draw_status_row( draw, "IL2CPP Base", il2cpp_buf, theme::text_muted, ImVec2{ right_x, origin.y + 19.f + 3 * 51.f } );

        draw_status_row( draw, "Target Device", "HD-Player.exe", theme::text_muted, ImVec2{ right_x, origin.y + 19.f + 4 * 51.f } );

        if ( draw_button_row( draw, "Unload Cheat", sys_unload_btn, ImVec2{ right_x, origin.y + 19.f + 5 * 51.f }, ImVec2{ 361.f, 46.f }, false, "EXIT" ) )
        {
            Kernel::Stop();
            Overlay::Stop();
            silkui::close_window();
        }
    }

    void draw( int page )
    {
        switch ( page )
        {
        case 0: combat( ); break;
        case 1: player( ); break;
        case 2: exploits( ); break;
        case 3: keybinds( ); break;
        case 4: system( ); break;
        default: break;
        }
    }
}
