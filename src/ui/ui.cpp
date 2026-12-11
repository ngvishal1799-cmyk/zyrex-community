#include "silkui/silkui.hpp"

#include "ui.hpp"
#include "ui/dictators_bg.hpp"
#include "ui/dictators_assets.hpp"
#include "pages.hpp"
#include "assets.hpp"
#include "theme.hpp"
#include "silkui/runtime.hpp"

#include <array>
#include <cstddef>
#include <cmath>
#include <iterator>
#include <thread>
#include <atomic>
#include <string>
#include <mmsystem.h>

#pragma comment( lib, "winmm.lib" )

#include "auth/skCrypter.h"
#include "auth/keyauth.hpp"
#include "config.h"

namespace ui
{
    namespace
    {
        using namespace silkui;

        selection_state< 5 > nav_main{ 1, 0.f, 136.f };
        const ImVec4 nav_main_slots[5] = {
            ImVec4{ 14.f, 136.f, 136.f, 42.f },
            ImVec4{ 14.f, 184.f, 136.f, 42.f },
            ImVec4{ 14.f, 232.f, 136.f, 42.f },
            ImVec4{ 14.f, 280.f, 136.f, 42.f },
            ImVec4{ 14.f, 328.f, 136.f, 42.f }
        };

        constexpr ImGuiWindowFlags window_flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBackground;

        struct embedded_image
        {
            const unsigned char* data;
            std::size_t size;
        };

        const embedded_image image_sources[] = {
            { assets::picture_detail_bytes, assets::picture_detail_bytes_size },
            { assets::light_gradient_bytes, assets::light_gradient_bytes_size },
            { assets::red_light_behind_top_gradient_bytes, assets::red_light_behind_top_gradient_bytes_size },
            { assets::central_red_haze_gradient_bytes, assets::central_red_haze_gradient_bytes_size },
            { assets::faint_red_emblem_bytes, assets::faint_red_emblem_bytes_size },
            { assets::faint_xiters_wordmark_bytes, assets::faint_xiters_wordmark_bytes_size },
            { assets::panel_gradient_bytes, assets::panel_gradient_bytes_size },
            { assets::picture_detail_2_bytes, assets::picture_detail_2_bytes_size },
            { assets::picture_detail_3_bytes, assets::picture_detail_3_bytes_size },
            { assets::picture_detail_4_bytes, assets::picture_detail_4_bytes_size },
            { assets::picture_detail_5_bytes, assets::picture_detail_5_bytes_size },
            { assets::picture_detail_6_bytes, assets::picture_detail_6_bytes_size },
            { assets::highlight_gradient_bytes, assets::highlight_gradient_bytes_size },
            { assets::player_bytes, assets::player_bytes_size },
            { assets::light_gradient_2_bytes, assets::light_gradient_2_bytes_size },
            { assets::light_gradient_3_bytes, assets::light_gradient_3_bytes_size },
            { assets::light_gradient_4_bytes, assets::light_gradient_4_bytes_size },
            { assets::light_gradient_5_bytes, assets::light_gradient_5_bytes_size },
            { assets::light_gradient_6_bytes, assets::light_gradient_6_bytes_size },
            { assets::light_gradient_7_bytes, assets::light_gradient_7_bytes_size },
            { assets::light_gradient_8_bytes, assets::light_gradient_8_bytes_size },
            { assets::right_red_edge_accent_gradient_bytes, assets::right_red_edge_accent_gradient_bytes_size },
            { assets::line_anchor_chevron_bytes, assets::line_anchor_chevron_bytes_size },
            { assets::name_bytes, assets::name_bytes_size },
            { assets::moco_bytes, assets::moco_bytes_size },
            { assets::teammate_esp_bytes, assets::teammate_esp_bytes_size },
            { assets::ignore_bots_bytes, assets::ignore_bots_bytes_size },
            { assets::glyph_bytes, assets::glyph_bytes_size },
            { assets::shape_bytes, assets::shape_bytes_size },
            { assets::refresh_esp_glyph_bytes, assets::refresh_esp_glyph_bytes_size },
            { assets::refresh_esp_bytes, assets::refresh_esp_bytes_size },
            { assets::imgui_silk_logo_bytes, assets::imgui_silk_logo_bytes_size }
        };

        std::array< c_image, std::size( image_sources ) > images;

        c_blureffect framework_blur_effect;


        void load_images( )
        {
            for ( std::size_t index = 0; index < images.size( ); ++index )
                if ( !images[index].ready( ) )
                    ( void )images[index].load( silkui::app.device, image_sources[index].data, image_sources[index].size );
        }

        bool ensure_framework_blur( )
        {
            if ( framework_blur_effect.ready( ) && framework_blur_effect.matches_display( ImGui::GetIO( ).DisplaySize ) )
                return true;
            return framework_blur_effect.setup( silkui::app.device, silkui::app.device_context, silkui::app.swap_chain );
        }

        const motion_settings design_motion = {
            {
                { 0.280f, curve_ease }, // 0: controls
                { 0.180f, curve_ease }, // 1: hover
                { 0.140f, curve_ease }, // 2: press
                { 0.240f, curve_ease }, // 3: lists
                { 0.300f, curve_ease }, // 4: navigation (tracking pill slide)
                { 0.360f, curve_ease }, // 5: pages
                { 0.300f, curve_ease }  // 6: toasts
            },
            transition_fade, 0.f, 12.f, intro_fade, 0.48f
        };

        const char shader_source_0[] = R"lazyui_hlsl(
        cbuffer lazyui_shader_parameters : register( b0 )
        {
            float2 uResolution; float uTime; float uSpeed;
            float3 uColor1; float uScale;
            float3 uColor2; float uIntensity;
            float3 uColor3; float uAmount;
            float2 uMouse; float uDetail; float uAlpha;
        };

        float3 shade( float2 fragCoord )
        {
            float2 uv = fragCoord / uResolution;
            float time = uTime * uSpeed * 0.18;
            float wave = 0.48 + 0.16 * sin( uv.x * 4.6 + time )
                + 0.045 * sin( uv.x * 10.0 - time * 0.7 );
            float ribbon = exp( -pow( ( uv.y - wave ) * 4.0, 2.0 ) );
            float mist = exp( -pow( ( uv.y - wave - 0.20 ) * 3.5, 2.0 ) );
            float blend = 0.5 + 0.5 * sin( uv.x * 3.2 + time * 0.6 );
            float3 aurora = lerp( uColor1, uColor3, blend );
            float3 color = lerp( uColor2, aurora, ribbon * 0.85 );
            color = lerp( color, uColor1, mist * 0.18 );
            float sheen = exp( -pow( ( uv.y - wave + 0.075 ) * 34.0, 2.0 ) );
            float2 lightCenter = uMouse.x >= 0.0 ? uMouse : float2( 0.73 + 0.09 * sin( time ), 0.78 );
            float2 glowDelta = uv - lightCenter;
            float glow = exp( -dot( glowDelta, glowDelta ) * 8.0 );
            return saturate( lerp( color, float3( 1.0, 1.0, 1.0 ), ( sheen * 0.26 + glow * 0.16 ) * uIntensity ) );
        }

        struct PS_INPUT
        {
            float4 pos : SV_POSITION;
            float4 col : COLOR0;
            float2 uv : TEXCOORD0;
        };

        float4 main( PS_INPUT input ) : SV_Target
        {
            float3 color = shade( float2( input.uv.x * uResolution.x, ( 1.0 - input.uv.y ) * uResolution.y ) );
            return float4( color, 1.0 );
        }
        )lazyui_hlsl";

        std::array< shader_background, 1 > shader_backgrounds{ {
            shader_background{
                shader_source_0,
                {
                    { 0.f, 0.f },
                    0.f,
                    1.0f,
                    { 0.63f, 0.92f, 0.91f },
                    0.9f,
                    { 1.f, 1.f, 1.f },
                    0.35f,
                    { 0.82f, 0.78f, 0.98f },
                    0.f,
                    { -1.f, -1.f },
                    0.5f,
                    1.0f
                },
                false
            }
        } };

        std::array< ImVec2, 36 > particle_positions{ };
        ImVec2 particle_cursor{ 0.5f, 0.5f };
        float particle_cursor_presence = 0.f;
        float particle_time = 0.f;
        bool particles_initialized = false;

        void draw_cursor_particles( ImDrawList* draw, ImVec2 origin, ImVec2 size )
        {
            const ImGuiIO& io = ImGui::GetIO( );
            const float dt = ImMin( io.DeltaTime, 0.05f );
            const float easing = 1.f - std::exp( -dt * 6.f );
            particle_time += dt;
            const bool cursor_inside = ImGui::IsMousePosValid( )
                && io.MousePos.x >= origin.x && io.MousePos.x <= origin.x + size.x
                && io.MousePos.y >= origin.y && io.MousePos.y <= origin.y + size.y;
            particle_cursor_presence += ( ( cursor_inside ? 1.f : 0.f ) - particle_cursor_presence ) * easing;
            if ( cursor_inside )
            {
                const ImVec2 target{ ( io.MousePos.x - origin.x ) / size.x, ( io.MousePos.y - origin.y ) / size.y };
                particle_cursor += ( target - particle_cursor ) * easing;
            }

            draw->PushClipRect( origin, origin + size, true );
            for ( std::size_t index = 0; index < particle_positions.size( ); ++index )
            {
                const float seed = static_cast< float >( index );
                ImVec2 target{
                    0.04f + std::fmod( seed * 0.618034f + 0.13f, 1.f ) * 0.92f,
                    0.04f + std::fmod( seed * 0.414214f + 0.31f, 1.f ) * 0.92f
                };
                target.x += std::sin( particle_time * 0.24f + seed * 2.1f ) * 0.014f;
                target.y += std::cos( particle_time * 0.19f + seed * 1.7f ) * 0.018f;
                const ImVec2 delta{ ( particle_cursor.x - target.x ) * size.x, ( particle_cursor.y - target.y ) * size.y };
                const float proximity = std::exp( -( delta.x * delta.x + delta.y * delta.y ) / ( 150.f * 150.f ) ) * particle_cursor_presence;
                target.x += ( delta.x * proximity * 0.13f + ( particle_cursor.x - 0.5f ) * 12.f * particle_cursor_presence ) / size.x;
                target.y += ( delta.y * proximity * 0.13f + ( particle_cursor.y - 0.5f ) * 12.f * particle_cursor_presence ) / size.y;
                const ImVec2 margin{ ( theme::rounding + 10.f ) / size.x, ( theme::rounding + 10.f ) / size.y };
                target.x = ImClamp( target.x, margin.x, 1.f - margin.x );
                target.y = ImClamp( target.y, margin.y, 1.f - margin.y );
                if ( !particles_initialized )
                    particle_positions[index] = target;
                else
                    particle_positions[index] += ( target - particle_positions[index] ) * easing;
            }
            for ( std::size_t index = 0; index < particle_positions.size( ); ++index )
            {
                const float seed = static_cast< float >( index );
                const ImVec2 position = origin + ImVec2{ particle_positions[index].x * size.x, particle_positions[index].y * size.y };
                const ImVec2 cursor = origin + ImVec2{ particle_cursor.x * size.x, particle_cursor.y * size.y };
                const ImVec2 delta = position - cursor;
                const float proximity = std::exp( -( delta.x * delta.x + delta.y * delta.y ) / 22500.f ) * particle_cursor_presence;
                const float radius = 1.6f + std::fmod( seed * 0.37f, 1.f );
                const ImU32 color = mix_color( theme::accent, theme::aurora, std::fmod( seed * 0.29f, 1.f ) );
                draw->AddCircleFilled( position, radius * 4.f, fade( color, ( 0.035f + proximity * 0.055f ) * theme::glow ), 16 );
                draw->AddQuadFilled( position - ImVec2{ radius, 0.f }, position - ImVec2{ 0.f, radius }, position + ImVec2{ radius, 0.f }, position + ImVec2{ 0.f, radius }, fade( color, 0.30f + proximity * 0.25f ) );
                draw->AddLine( position - ImVec2{ 8.f, 3.f }, position - ImVec2{ 2.f, 0.75f }, fade( color, 0.10f + proximity * 0.10f ), 1.f );
                int links = 0;
                for ( std::size_t other = index + 1; other < particle_positions.size( ) && links < 2; ++other )
                {
                    const ImVec2 next = origin + ImVec2{ particle_positions[other].x * size.x, particle_positions[other].y * size.y };
                    const ImVec2 separation = next - position;
                    const float distance_squared = separation.x * separation.x + separation.y * separation.y;
                    if ( distance_squared < 105.f * 105.f )
                    {
                        draw->AddLine( position, next, fade( color, ( 1.f - distance_squared / 11025.f ) * ( 0.10f + proximity * 0.15f ) ), 1.f );
                        ++links;
                    }
                }
            }
            draw->PopClipRect( );
            particles_initialized = true;
        }

        void draw_minimize_button( ImDrawList* draw, ImVec2 at )
        {
            const ImVec2 size{ 28.f, 24.f };
            button_state& state = button_for( "##minimize_window" );
            const bool clicked = update_button( state, at, at + size );
            add_rounded_rect_filled( draw, at, at + size, corner_radii{ 7.f }, mix_color( theme::glass, theme::surface_7, state.hover ) );
            add_rounded_rect_stroke( draw, at + ImVec2{ 0.5f, 0.5f }, at + size - ImVec2{ 0.5f, 0.5f }, corner_radii{ 6.5f }, mix_color( theme::border, theme::accent, state.hover * 0.5f ), 1.f );
            draw->AddLine( at + ImVec2{ 8.f, 14.f }, at + ImVec2{ 20.f, 14.f }, theme::text_muted, 1.8f );
            if ( ImGui::IsMouseHoveringRect( at, at + size ) )
            {
                ImGui::SetMouseCursor( ImGuiMouseCursor_Hand );
                ImGui::SetTooltip( "Minimize" );
            }
            if ( clicked )
                minimize_window( );
        }

        bool theme_popup_was_open = false;

        void draw_theme_controls( ImDrawList* draw, ImVec2 origin, bool main_screen )
        {
            const ImVec2 at = origin + ( main_screen ? ImVec2{ 22.f, 491.f } : ImVec2{ login_width - 78.f, 14.f } );
            const ImVec2 size = main_screen ? ImVec2{ 120.f, 30.f } : ImVec2{ 28.f, 24.f };
            button_state& state = button_for( "##theme_button" );
            const bool clicked = update_button( state, at, at + size );
            add_rounded_rect_filled( draw, at, at + size, corner_radii{ 8.f }, mix_color( theme::surface_5, theme::surface_7, state.hover ) );
            add_rounded_rect_stroke( draw, at + ImVec2{ 0.5f, 0.5f }, at + size - ImVec2{ 0.5f, 0.5f }, corner_radii{ 7.5f }, theme::border, 1.f );
            const ImVec2 center = at + ImVec2{ 14.f, size.y * 0.5f };
            draw->AddCircle( center, 6.f, theme::text_muted, 20, 1.f );
            draw->AddCircleFilled( center + ImVec2{ -2.f, -2.f }, 2.f, theme::accent, 12 );
            draw->AddCircleFilled( center + ImVec2{ 2.f, 2.f }, 2.f, theme::aurora, 12 );
            if ( main_screen )
                draw_text( draw, fonts::rubik_light_500_11_5, at + ImVec2{ 29.f, 8.f }, theme::text, "Theme colours" );
            if ( clicked )
                ImGui::OpenPopup( "##theme_panel" );

            ImGui::PushStyleColor( ImGuiCol_Text, theme::text );
            ImGui::PushStyleColor( ImGuiCol_PopupBg, theme::surface_2 );
            ImGui::PushStyleColor( ImGuiCol_Border, theme::border );
            ImGui::PushStyleColor( ImGuiCol_FrameBg, theme::surface_5 );
            ImGui::PushStyleColor( ImGuiCol_FrameBgHovered, theme::surface_7 );
            ImGui::PushStyleColor( ImGuiCol_FrameBgActive, theme::surface_26 );
            ImGui::PushStyleColor( ImGuiCol_Button, theme::surface_5 );
            ImGui::PushStyleColor( ImGuiCol_ButtonHovered, theme::surface_7 );
            ImGui::PushStyleColor( ImGuiCol_ButtonActive, theme::surface_26 );
            ImGui::PushStyleColor( ImGuiCol_SliderGrab, theme::accent );
            ImGui::PushStyleColor( ImGuiCol_SliderGrabActive, theme::aurora );
            ImGui::PushStyleColor( ImGuiCol_Header, theme::surface_7 );
            ImGui::PushStyleColor( ImGuiCol_HeaderHovered, theme::surface_26 );
            ImGui::PushStyleColor( ImGuiCol_HeaderActive, theme::accent );
            ImGui::PushStyleColor( ImGuiCol_CheckMark, theme::accent );
            ImGui::PushStyleColor( ImGuiCol_Separator, theme::border );
            ImGui::PushStyleColor( ImGuiCol_TextSelectedBg, fade( theme::accent, 0.30f ) );
            ImGui::PushStyleVar( ImGuiStyleVar_WindowPadding, ImVec2{ 16.f, 16.f } );
            ImGui::PushStyleVar( ImGuiStyleVar_PopupRounding, 16.f );
            ImGui::PushStyleVar( ImGuiStyleVar_FrameRounding, 6.f );
            ImGui::PushStyleVar( ImGuiStyleVar_FramePadding, ImVec2{ 8.f, 5.f } );
            ImGui::PushStyleVar( ImGuiStyleVar_ItemSpacing, ImVec2{ 8.f, 9.f } );
            ImGui::PushStyleVar( ImGuiStyleVar_PopupBorderSize, 1.f );
#if IMGUI_VERSION_NUM >= 19200
            ImGui::PushFont( slot_font( fonts::rubik_light_500_13 ), slot_font_size( fonts::rubik_light_500_13 ) );
#else
            ImGui::PushFont( slot_font( fonts::rubik_light_500_13 ) );
#endif
            ImGui::SetNextWindowPos( origin + ( main_screen ? ImVec2{ 172.f, 300.f } : ImVec2{ 50.f, 72.f } ), ImGuiCond_Appearing );
            ImGui::SetNextWindowSize( ImVec2{ 332.f, 0.f } );
            if ( ImGui::BeginPopup( "##theme_panel", ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings ) )
            {
                pointer.popup_open = true;
                ImGui::TextUnformatted( "THEME STUDIO" );
                ImGui::TextWrapped( "Live colours for the whole interface." );
                ImGui::Separator( );
                const char* names[] = { "Mint", "Violet", "Night" };
                const float primary[][3] = { { 0.12f, 0.62f, 0.46f }, { 0.55f, 0.34f, 0.88f }, { 0.26f, 0.78f, 0.91f } };
                const float secondary[][3] = { { 0.22f, 0.62f, 0.88f }, { 0.88f, 0.38f, 0.66f }, { 0.66f, 0.42f, 0.96f } };
                const float backgrounds[][3] = { { 0.92f, 0.98f, 0.95f }, { 0.96f, 0.94f, 0.99f }, { 0.065f, 0.085f, 0.14f } };
                for ( int index = 0; index < 3; ++index )
                {
                    if ( index )
                        ImGui::SameLine( );
                    if ( ImGui::Button( names[index], ImVec2{ 94.f, 28.f } ) )
                    {
                        for ( int channel = 0; channel < 3; ++channel )
                        {
                            theme::primary_rgb[channel] = primary[index][channel];
                            theme::secondary_rgb[channel] = secondary[index][channel];
                            theme::background_rgb[channel] = backgrounds[index][channel];
                        }
                    }
                }
                constexpr ImGuiColorEditFlags color_flags = ImGuiColorEditFlags_NoAlpha | ImGuiColorEditFlags_NoOptions | ImGuiColorEditFlags_DisplayRGB | ImGuiColorEditFlags_Uint8 | ImGuiColorEditFlags_InputRGB;
                ImGui::SetNextItemWidth( 192.f );
                ImGui::ColorEdit3( "Primary", theme::primary_rgb, color_flags );
                ImGui::SetNextItemWidth( 192.f );
                ImGui::ColorEdit3( "Secondary", theme::secondary_rgb, color_flags );
                ImGui::SetNextItemWidth( 192.f );
                ImGui::ColorEdit3( "Background", theme::background_rgb, color_flags );
                ImGui::SetNextItemWidth( 192.f );
                ImGui::SliderFloat( "Shine", &theme::glow, 0.f, 1.f, "%.2f" );
                ImGui::Separator( );
                if ( ImGui::Button( "Reset", ImVec2{ 146.f, 28.f } ) )
                    theme::reset( );
                ImGui::SameLine( );
                if ( ImGui::Button( "Done", ImVec2{ 146.f, 28.f } ) )
                    ImGui::CloseCurrentPopup( );
                if ( ImGui::IsKeyPressed( ImGuiKey_Escape ) )
                    ImGui::CloseCurrentPopup( );
                theme::apply( );
                ImGui::EndPopup( );
            }
            theme_popup_was_open = ImGui::IsPopupOpen( "##theme_panel" );
            ImGui::PopFont( );
            ImGui::PopStyleVar( 6 );
            ImGui::PopStyleColor( 17 );
        }

        void update_native_shape( )
        {
            if ( !silkui::app.window || ::IsIconic( silkui::app.window ) )
                return;
            RECT bounds{ };
            ::GetClientRect( silkui::app.window, &bounds );
            static HWND shaped_window = nullptr;
            static int width = 0;
            static int height = 0;
            if ( bounds.right <= 0 || bounds.bottom <= 0 || ( shaped_window == silkui::app.window && width == bounds.right && height == bounds.bottom ) )
                return;
            const int diameter = static_cast< int >( theme::rounding * 2.f );
            HRGN region = ::CreateRoundRectRgn( 0, 0, bounds.right + 1, bounds.bottom + 1, diameter, diameter );
            if ( region && ::SetWindowRgn( silkui::app.window, region, FALSE ) )
            {
                shaped_window = silkui::app.window;
                width = bounds.right;
                height = bounds.bottom;
            }
            else if ( region )
                ::DeleteObject( region );
        }

        void update_controls( ImVec2 origin )
        {
            update_selection( nav_main, vars.page, nav_main_slots, origin, true, 184.f, 136.f );
        }

        void draw_sidebar( ImDrawList* draw, ImVec2 origin )
        {
            const ImVec2 sidebar_min = origin + ImVec2{ 8.f, 8.f };
            const ImVec2 sidebar_max = origin + ImVec2{ 160.f, theme::frame_height - 8.f };
            const int sidebar_vertices = draw->VtxBuffer.Size;
            add_rounded_rect_filled( draw, sidebar_min, sidebar_max, corner_radii{ 14.f }, theme::glass );
            ImGui::ShadeVertsLinearColorGradientKeepAlpha( draw, sidebar_vertices, draw->VtxBuffer.Size, sidebar_min, ImVec2{ sidebar_min.x, sidebar_max.y }, theme::surface, mix_color( theme::surface, theme::aurora, 0.065f ) );
            add_rounded_rect_stroke( draw, sidebar_min + ImVec2{ 0.5f, 0.5f }, sidebar_max - ImVec2{ 0.5f, 0.5f }, corner_radii{ 13.5f }, fade( theme::shine, 0.25f + theme::glow * 0.4f ), 1.f );

            const ImVec2 brand_center = origin + ImVec2{ 82.f, 44.f };
            draw->AddCircleFilled( brand_center, 24.f, fade( theme::accent, theme::glow * 0.075f ), 32 );
            draw->AddCircleFilled( brand_center, 18.f, theme::surface_7 );
            draw->AddCircle( brand_center, 18.f, theme::border, 32, 1.f );
            draw->AddLine( brand_center + ImVec2{ -6.f, -7.f }, brand_center + ImVec2{ 7.f, -7.f }, theme::accent, 2.5f );
            draw->AddLine( brand_center + ImVec2{ 7.f, -7.f }, brand_center + ImVec2{ -6.f, 7.f }, theme::aurora, 2.5f );
            draw->AddLine( brand_center + ImVec2{ -6.f, 7.f }, brand_center + ImVec2{ 7.f, 7.f }, theme::accent, 2.5f );
            draw_text( draw, fonts::rubik_light_700_12_5, origin + ImVec2{ 82.f, 71.f }, IM_COL32( 255, 45, 45, 255 ), "DICTATORS", align_center );
            draw_text( draw, fonts::rubik_light_500_11_5, origin + ImVec2{ 82.f, 91.f }, IM_COL32( 15, 15, 18, 255 ), "GHOST ARMY", align_center );
            draw_text( draw, fonts::rubik_light_500_11_5, origin + ImVec2{ 22.f, 116.f }, theme::text_faint, "WORKSPACE" );

            const ImVec2 pill_min = origin + ImVec2{ 14.f, 184.f + nav_main.slide };
            const ImVec2 pill_max = pill_min + ImVec2{ 136.f, 42.f };
            const int pill_vertices = draw->VtxBuffer.Size;
            add_rounded_rect_filled( draw, pill_min, pill_max, corner_radii{ 10.f }, theme::surface_7 );
            ImGui::ShadeVertsLinearColorGradientKeepAlpha( draw, pill_vertices, draw->VtxBuffer.Size, pill_min, ImVec2{ pill_max.x, pill_min.y }, theme::surface_7, mix_color( theme::surface, theme::aurora, 0.13f ) );
            add_rounded_rect_stroke( draw, pill_min + ImVec2{ 0.5f, 0.5f }, pill_max - ImVec2{ 0.5f, 0.5f }, corner_radii{ 9.5f }, theme::border, 1.f );
            add_rounded_rect_filled( draw, pill_min + ImVec2{ 0.f, 12.f }, pill_min + ImVec2{ 3.f, 30.f }, corner_radii{ 1.5f }, theme::accent );

            const char* labels[] = { "Combat", "Player", "Exploits", "Keybinds", "System" };
            const char* glyphs[] = { icons::swords_glyph, icons::person_outline_rounded_glyph, icons::skull_line_glyph, icons::keyboard_line_glyph, icons::settings_filled_glyph };
            for ( int index = 0; index < 5; ++index )
            {
                const ImVec2 at = origin + ImVec2{ nav_main_slots[index].x, nav_main_slots[index].y };
                draw_icon_glyph( draw, at + ImVec2{ 11.f, 13.f }, selection_tint( nav_main, index, theme::icon_subtle, theme::accent, theme::aurora ), glyphs[index] );
                draw_text( draw, fonts::rubik_light_500_13, at + ImVec2{ 34.f, 13.f }, selection_tint( nav_main, index, theme::text_muted, theme::text, theme::text_red ), labels[index] );
            }

            draw_text( draw, fonts::rubik_light_600_12_5, origin + ImVec2{ 22.f, 411.f }, theme::text_subtle, "Make it yours." );
            draw_text( draw, fonts::rubik_light_500_11_5, origin + ImVec2{ 22.f, 435.f }, theme::text_muted, "Live colours. Soft glow." );
            const float footer_y = theme::frame_height - 102.f;
            draw->AddLine( origin + ImVec2{ 22.f, footer_y }, origin + ImVec2{ 142.f, footer_y }, theme::border, 1.f );
            add_rounded_rect_filled( draw, origin + ImVec2{ 22.f, footer_y + 21.f }, origin + ImVec2{ 76.f, footer_y + 45.f }, corner_radii{ 6.f }, theme::surface_5 );
            draw_text( draw, fonts::rubik_light_600_12_5, origin + ImVec2{ 49.f, footer_y + 25.f }, theme::accent, "INS", align_center );
            draw_text( draw, fonts::rubik_light_500_11_5, origin + ImVec2{ 86.f, footer_y + 26.f }, theme::text_muted, "Hide UI" );
            draw_text( draw, fonts::rubik_light_500_11_5, origin + ImVec2{ 82.f, footer_y + 62.f }, theme::text_faint, "PERSONAL EDITION", align_center );
        }

        void play_snake_hiss( )
        {
            static std::vector< unsigned char > wav;
            if ( wav.empty( ) )
            {
                const int sr = 22050;
                const int samples = sr / 6; // ~166ms crisp snake hiss
                wav.resize( 44 + samples * 2 );
                auto put32 = [&]( int off, uint32_t v ) { std::memcpy( &wav[off], &v, 4 ); };
                auto put16 = [&]( int off, uint16_t v ) { std::memcpy( &wav[off], &v, 2 ); };
                std::memcpy( &wav[0], "RIFF", 4 ); put32( 4, 36 + samples * 2 );
                std::memcpy( &wav[8], "WAVEfmt ", 8 ); put32( 16, 16 );
                put16( 20, 1 ); put16( 22, 1 ); put32( 24, sr ); put32( 28, sr * 2 );
                put16( 32, 2 ); put16( 34, 16 );
                std::memcpy( &wav[36], "data", 4 ); put32( 40, samples * 2 );
                uint32_t rng = 0x51A4E001;
                float prev = 0.f;
                for ( int i = 0; i < samples; ++i )
                {
                    rng = rng * 1664525u + 1013904223u;
                    const float n = ( static_cast< float >( ( rng >> 16 ) & 0xFFFF ) / 32768.f - 1.f );
                    const float hp = n - prev * 0.85f; // high-pass hiss
                    prev = n;
                    const float env = std::sin( 3.14159f * static_cast< float >( i ) / samples );
                    const int16_t pcm = static_cast< int16_t >( std::clamp( hp * env * 0.7f, -1.f, 1.f ) * 22000.f );
                    put16( 44 + i * 2, static_cast< uint16_t >( pcm ) );
                }
            }
            ::PlaySoundA( reinterpret_cast< LPCSTR >( wav.data( ) ), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT | SND_NOSTOP );
        }

        void play_h2r_rev_sound( )
        {
            static std::vector< unsigned char > wav;
            if ( wav.empty( ) )
            {
                const int sr = 22050;
                const int samples = sr * 2; // 2.0s aggressive H2R rev + turbo whine + backfire
                wav.resize( 44 + samples * 2 );
                auto put32 = [&]( int off, uint32_t v ) { std::memcpy( &wav[off], &v, 4 ); };
                auto put16 = [&]( int off, uint16_t v ) { std::memcpy( &wav[off], &v, 2 ); };
                std::memcpy( &wav[0], "RIFF", 4 ); put32( 4, 36 + samples * 2 );
                std::memcpy( &wav[8], "WAVEfmt ", 8 ); put32( 16, 16 );
                put16( 20, 1 ); put16( 22, 1 ); put32( 24, sr ); put32( 28, sr * 2 );
                put16( 32, 2 ); put16( 34, 16 );
                std::memcpy( &wav[36], "data", 4 ); put32( 40, samples * 2 );
                uint32_t rng = 0x48325200;
                float phase = 0.f, turbo_phase = 0.f;
                for ( int i = 0; i < samples; ++i )
                {
                    const float u = static_cast< float >( i ) / samples;
                    const float rpm = ( u < 0.65f ) ? ( 95.f + 290.f * ( u / 0.65f ) ) : ( 385.f - 220.f * ( ( u - 0.65f ) / 0.35f ) );
                    phase += 2.f * 3.14159f * rpm / sr;
                    turbo_phase += 2.f * 3.14159f * ( rpm * 4.5f ) / sr;
                    const float engine = std::tanh( 2.2f * std::sin( phase ) + 0.8f * std::sin( phase * 2.f ) );
                    const float turbo = 0.25f * std::sin( turbo_phase );
                    rng = rng * 1664525u + 1013904223u;
                    const float n = ( static_cast< float >( ( rng >> 16 ) & 0xFFFF ) / 32768.f - 1.f );
                    const float backfire = ( u > 0.68f && u < 0.82f ) ? ( n * 0.9f * std::exp( -( u - 0.68f ) * 22.f ) ) : 0.f;
                    const float env = std::min( u * 10.f, 1.f ) * std::min( ( 1.f - u ) * 6.f, 1.f );
                    const int16_t pcm = static_cast< int16_t >( std::clamp( ( engine * 0.65f + turbo + backfire ) * env, -1.f, 1.f ) * 24000.f );
                    put16( 44 + i * 2, static_cast< uint16_t >( pcm ) );
                }
            }
            ::PlaySoundA( reinterpret_cast< LPCSTR >( wav.data( ) ), nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT );
        }

        void draw_3d_fx_and_weapon_cursor( ImDrawList* draw, ImVec2 origin, ImVec2 size )
        {
            const float t = static_cast< float >( ImGui::GetTime( ) );
            draw->PushClipRect( origin, origin + size, true );

            // Continuous 3D rotating crimson wireframe cube in background
            const ImVec2 center = origin + ImVec2{ size.x * 0.78f, size.y * 0.52f };
            const float ax = t * 1.15f, ay = t * 1.55f;
            const float cx = std::cos( ax ), sx = std::sin( ax );
            const float cy = std::cos( ay ), sy = std::sin( ay );
            const float r = 64.f;
            ImVec2 proj[8];
            for ( int i = 0; i < 8; ++i )
            {
                float x = ( i & 1 ) ? r : -r;
                float y = ( i & 2 ) ? r : -r;
                float z = ( i & 4 ) ? r : -r;
                float y1 = y * cx - z * sx, z1 = y * sx + z * cx;
                float x2 = x * cy + z1 * sy, z2 = -x * sy + z1 * cy;
                float scale = 260.f / ( 260.f + z2 );
                proj[i] = center + ImVec2{ x2 * scale, y1 * scale };
            }
            const int edges[12][2] = { {0,1},{1,3},{3,2},{2,0},{4,5},{5,7},{7,6},{6,4},{0,4},{1,5},{2,6},{3,7} };
            for ( const auto& e : edges )
                draw->AddLine( proj[e[0]], proj[e[1]], IM_COL32( 255, 45, 45, 70 ), 1.6f );

            draw->PopClipRect( );

            // Every 30 seconds: Ninja H2R rev + 14 rotating DICTATORS voice lines
            static float next_rev_time = 2.0f;
            static int voice_idx = 0;
            if ( t >= next_rev_time )
            {
                static const char* voice_lines[] = {
                    "DICTATORS ON TOP",
                    "SILENT AIM DEVELOPER VISHAL X DICTATORS",
                    "DICTATORS GHOST ARMY ACTIVATED",
                    "WELCOME TO DICTATORS PREMIUM EDITION",
                    "DICTATORS KERNEL ENGINE ONLINE",
                    "VISHAL X DICTATORS UNSTOPPABLE",
                    "DICTATORS DOMINATION MODE ENGAGED",
                    "NO MERCY ONLY DICTATORS",
                    "DICTATORS SILENT AIM READY",
                    "BOW DOWN TO DICTATORS",
                    "DICTATORS SYSTEM AT FULL POWER",
                    "GHOST ARMY BY VISHAL X DICTATORS",
                    "DICTATORS PRECISION LOCKED",
                    "DICTATORS FOREVER ON TOP"
                };
                const char* line = voice_lines[voice_idx % 14];
                voice_idx = ( voice_idx + 1 ) % 14;
                play_h2r_rev_sound( );
                std::thread( [line]()
                {
                    ::Sleep( 1800 );
                    std::string cmd = std::string( "powershell -WindowStyle Hidden -Command \"Add-Type -AssemblyName System.Speech; (New-Object System.Speech.Synthesis.SpeechSynthesizer).Speak('" ) + line + "')\"";
                    ::WinExec( cmd.c_str( ), SW_HIDE );
                } ).detach( );
                next_rev_time = t + 30.0f;
            }

            // Load embedded Cobra texture once
            static c_image cobra_img;
            if ( !cobra_img.ready( ) && silkui::app.device )
                ( void )cobra_img.load( silkui::app.device, cobra_snake_png, sizeof( cobra_snake_png ) );

            // Snake hiss + 3D burst on any left click
            static float click_burst = 0.f;
            static ImVec2 click_pos{};
            if ( ImGui::IsMouseClicked( ImGuiMouseButton_Left ) )
            {
                play_snake_hiss( );
                click_burst = 1.0f;
                click_pos = ImGui::GetMousePos( );
            }
            if ( click_burst > 0.f )
            {
                click_burst = std::max( 0.f, click_burst - ImGui::GetIO( ).DeltaTime * 2.8f );
                ImDrawList* fg_burst = ImGui::GetForegroundDrawList( );
                const float br = ( 1.f - click_burst ) * 48.f + 8.f;
                const int ba = static_cast< int >( click_burst * 220.f );
                fg_burst->AddCircle( click_pos, br, IM_COL32( 255, 35, 40, ba ), 24, 2.0f );
                fg_burst->AddQuad(
                    click_pos + ImVec2{ 0.f, -br }, click_pos + ImVec2{ br, 0.f },
                    click_pos + ImVec2{ 0.f, br }, click_pos + ImVec2{ -br, 0.f },
                    IM_COL32( 255, 90, 90, ba ), 1.5f );
            }

            // Animated S-waving Cobra snake body + uploaded Cobra head at cursor hotspot
            ImGui::SetMouseCursor( ImGuiMouseCursor_None );
            ImDrawList* fg = ImGui::GetForegroundDrawList( );
            const ImVec2 m = ImGui::GetMousePos( );

            static std::vector< ImVec2 > snake_pts;
            if ( snake_pts.empty( ) )
                snake_pts.assign( 36, m );
            snake_pts[0] = m;
            for ( size_t i = 1; i < snake_pts.size( ); ++i )
            {
                const ImVec2 diff = snake_pts[i - 1] - snake_pts[i];
                const float dist = std::hypot( diff.x, diff.y );
                if ( dist > 6.0f )
                    snake_pts[i] += diff * ( 1.0f - 6.0f / dist ) * 0.65f;
            }
            for ( size_t i = snake_pts.size( ) - 1; i >= 1; --i )
            {
                const float frac = 1.f - static_cast< float >( i ) / static_cast< float >( snake_pts.size( ) );
                const ImVec2 dir = snake_pts[i - 1] - snake_pts[i];
                const float len = std::max( 0.001f, std::hypot( dir.x, dir.y ) );
                const ImVec2 perp{ -dir.y / len, dir.x / len };
                const float wave = std::sin( t * 9.0f - static_cast< float >( i ) * 0.45f ) * ( 4.5f * ( 1.f - frac * 0.5f ) );
                const ImVec2 p = snake_pts[i] + perp * wave;
                const float r_seg = 2.0f + frac * 7.0f;
                // Red outer glow + Red & Black scales
                fg->AddCircleFilled( p, r_seg + 2.5f, IM_COL32( 255, 25, 30, static_cast< int >( frac * 95.f ) ), 14 );
                const ImU32 scale_col = ( i % 2 == 0 ) ? IM_COL32( 16, 16, 18, 245 ) : IM_COL32( 220, 25, 30, 245 );
                fg->AddCircleFilled( p, r_seg, scale_col, 14 );
            }
            if ( cobra_img.ready( ) )
                fg->AddImage( cobra_img, m - ImVec2{ 18.f, 18.f }, m + ImVec2{ 34.f, 34.f }, ImVec2{ 0.f, 0.f }, ImVec2{ 1.f, 1.f }, IM_COL32( 255, 65, 65, 255 ) );

            // Bottom-right UI Scale (- / +) buttons for clean proportional resizing
            if ( silkui::app.window )
            {
                static float ui_scale = 1.0f;
                auto apply_scale = [&]( float next_scale )
                {
                    ui_scale = std::clamp( next_scale, 0.75f, 1.35f );
                    ImGui::GetIO( ).FontGlobalScale = ui_scale;
                    const int nw = static_cast< int >( theme::frame_width * ui_scale );
                    const int nh = static_cast< int >( theme::frame_height * ui_scale );
                    ::SetWindowPos( silkui::app.window, nullptr, 0, 0, nw, nh, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE );
                };

                const ImVec2 minus_min = origin + size - ImVec2{ 62.f, 30.f };
                const ImVec2 plus_min  = origin + size - ImVec2{ 32.f, 30.f };
                draw->AddRectFilled( minus_min, minus_min + ImVec2{ 24.f, 22.f }, IM_COL32( 18, 18, 22, 220 ), 5.f );
                draw->AddRect( minus_min, minus_min + ImVec2{ 24.f, 22.f }, IM_COL32( 220, 30, 35, 220 ), 5.f );
                draw->AddText( minus_min + ImVec2{ 9.f, 3.f }, IM_COL32( 255, 50, 55, 255 ), "-" );

                draw->AddRectFilled( plus_min, plus_min + ImVec2{ 24.f, 22.f }, IM_COL32( 18, 18, 22, 220 ), 5.f );
                draw->AddRect( plus_min, plus_min + ImVec2{ 24.f, 22.f }, IM_COL32( 220, 30, 35, 220 ), 5.f );
                draw->AddText( plus_min + ImVec2{ 8.f, 3.f }, IM_COL32( 255, 50, 55, 255 ), "+" );

                ImGui::SetCursorScreenPos( minus_min );
                if ( ImGui::InvisibleButton( "##ui_scale_minus", ImVec2{ 24.f, 22.f } ) )
                    apply_scale( ui_scale - 0.10f );
                ImGui::SetCursorScreenPos( plus_min );
                if ( ImGui::InvisibleButton( "##ui_scale_plus", ImVec2{ 24.f, 22.f } ) )
                    apply_scale( ui_scale + 0.10f );
            }
        }

        void draw_3d_cube_frame( ImDrawList* draw, ImVec2 origin, ImVec2 size )
        {
            const float d = 14.f;
            const ImVec2 br = origin + size;
            const ImVec2 tr{ br.x, origin.y };
            const ImVec2 bl{ origin.x, br.y };
            // 3D extruded right & bottom cube faces
            draw->AddQuadFilled( tr, tr + ImVec2{ d, d }, br + ImVec2{ d, d }, br, IM_COL32( 35, 8, 12, 235 ) );
            draw->AddQuadFilled( bl, br, br + ImVec2{ d, d }, bl + ImVec2{ d, d }, IM_COL32( 22, 5, 8, 240 ) );
            // 3D glowing crimson cube edges
            const ImU32 edge = IM_COL32( 255, 38, 44, 210 );
            draw->AddRect( origin, br, edge, 0.f, 0, 1.8f );
            draw->AddLine( tr, tr + ImVec2{ d, d }, edge, 1.5f );
            draw->AddLine( br, br + ImVec2{ d, d }, edge, 1.5f );
            draw->AddLine( bl, bl + ImVec2{ d, d }, edge, 1.5f );
            draw->AddLine( tr + ImVec2{ d, d }, br + ImVec2{ d, d }, edge, 1.5f );
            draw->AddLine( bl + ImVec2{ d, d }, br + ImVec2{ d, d }, edge, 1.5f );
        }

        void draw_red_shimmer_bg( ImDrawList* draw, ImVec2 origin, ImVec2 size )
        {
            static c_image bg_img;
            if ( !bg_img.ready( ) && silkui::app.device )
                ( void )bg_img.load( silkui::app.device, dictators_bg_jpg, sizeof( dictators_bg_jpg ) );

            if ( bg_img.ready( ) )
            {
                const float t = static_cast< float >( ImGui::GetTime( ) );
                // Fast, smooth curtain wave + shimmer pulse
                const float wave_u = 0.035f * std::sin( t * 2.4f );
                const float wave_v = 0.025f * std::cos( t * 1.9f );
                const ImVec2 uv0{ 0.04f + wave_u, 0.03f + wave_v };
                const ImVec2 uv1{ 0.96f + wave_u, 0.97f + wave_v };

                const float pulse = 0.88f + 0.12f * std::sin( t * 3.8f );
                const int c = static_cast< int >( 255.f * pulse );
                draw->AddImageRounded( bg_img, origin, origin + size, uv0, uv1, IM_COL32( 255, c, c, 255 ), theme::rounding );

                // Fast diagonal shimmer light sweep across the curtain
                draw->PushClipRect( origin, origin + size, true );
                const float cycle = std::fmod( t * 0.95f, 1.3f );
                if ( cycle < 1.0f )
                {
                    const float sweep_x = origin.x - size.y * 0.6f + cycle * ( size.x + size.y * 1.4f );
                    const float x0 = sweep_x;
                    const float x1 = sweep_x + size.y * 0.75f;
                    draw->AddQuadFilled(
                        ImVec2{ x0 - 48.f, origin.y }, ImVec2{ x0 + 48.f, origin.y },
                        ImVec2{ x1 + 48.f, origin.y + size.y }, ImVec2{ x1 - 48.f, origin.y + size.y },
                        IM_COL32( 255, 90, 80, 28 ) );
                    draw->AddQuadFilled(
                        ImVec2{ x0 - 16.f, origin.y }, ImVec2{ x0 + 16.f, origin.y },
                        ImVec2{ x1 + 16.f, origin.y + size.y }, ImVec2{ x1 - 16.f, origin.y + size.y },
                        IM_COL32( 255, 180, 170, 42 ) );
                }
                draw->PopClipRect( );
            }
        }

        void draw_frame( ImDrawList* draw, ImVec2 origin )
        {
            const ImVec2 size{ theme::frame_width, theme::frame_height };
            add_rounded_rect_filled( draw, origin, origin + size, corner_radii{ theme::rounding }, IM_COL32( 6, 4, 6, 255 ) );
            draw_red_shimmer_bg( draw, origin, size );
            draw_3d_cube_frame( draw, origin, size );
            draw_3d_fx_and_weapon_cursor( draw, origin, size );
            draw_cursor_particles( draw, origin, size );

            draw->PushClipRect( origin, origin + size, true );
                for ( int page = 0; page < 5; ++page )
                    if ( begin_page( nav_main, page ) )
                    {
                        pages::draw( page );
                        end_page( );
                    }
                draw_sidebar( draw, origin );
            draw->PopClipRect( );
        }

        enum class flow_phase
        {
            login,
            loading,
            aurora_transition,
            main_menu
        };

        flow_phase current_phase = flow_phase::login;
        float phase_timer = 0.f;
        char username_input[64] = "";
        char password_input[64] = "";
        bool auth_error = false;
        float auth_error_timer = 0.f;
        float auth_shake_timer = 0.f;

        // KeyAuth credentials (patchable template slots)
        static const char ka_name_slot[48]    = "ZYREX_KANAME_PAD_0000000000000000000000000000000";
        static const char ka_ownerid_slot[48] = "ZYREX_KAOWNER_PAD_000000000000000000000000000000";
        static const char ka_version_slot[32] = "ZYREX_KAVER_PAD_0000000000000000";
        static const char brand_slot[48]      = "ZYREX_BRAND_PAD_00000000000000000000000000000000";
        static const char sub_slot[48]        = "ZYREX_SUB_PAD_0000000000000000000000000000000000";

        std::string ka_name    = ka_name_slot;
        std::string ka_ownerid = ka_ownerid_slot;
        std::string ka_version = ka_version_slot;
        std::string ka_url     = skCrypt("https://keyauth.win/api/1.3/").decrypt();
        std::string ka_path    = skCrypt("").decrypt();

        KeyAuth::api KeyAuthApp( ka_name, ka_ownerid, ka_version, ka_url, ka_path );

        std::atomic<bool> is_authenticating{ false };
        std::atomic<bool> auth_success_pending{ false };
        std::atomic<bool> auth_failure_pending{ false };
        std::string auth_status_message;
        bool keyauth_init_started = false;

        void draw_login_screen( ImDrawList* draw, ImVec2 origin )
        {
            if ( g_Config.is_logged_in )
            {
                current_phase = flow_phase::main_menu;
                resize_to_main_window( );
                return;
            }

            const float dt = ImGui::GetIO( ).DeltaTime > 0.0001f ? ImGui::GetIO( ).DeltaTime : 1.f / 60.f;
            if ( auth_error_timer > 0.f )
                auth_error_timer -= dt;
            if ( auth_shake_timer > 0.f )
                auth_shake_timer -= dt;

            // Initialize KeyAuth connection asynchronously once on startup
            if ( !keyauth_init_started )
            {
                keyauth_init_started = true;
                std::thread( []()
                {
                    KeyAuthApp.init();
                } ).detach();
            }

            // Handle asynchronous authentication results
            if ( auth_success_pending.exchange( false ) )
            {
                auth_error = false;
                g_Config.is_logged_in = true;
                ::PlaySoundW( MAKEINTRESOURCEW( 201 ), ::GetModuleHandleW( nullptr ), SND_RESOURCE | SND_ASYNC | SND_NODEFAULT );
                current_phase = flow_phase::loading;
                phase_timer = 0.f;
            }
            if ( auth_failure_pending.exchange( false ) )
            {
                auth_error = true;
                auth_error_timer = 4.5f;
                auth_shake_timer = 0.35f;
            }

            const ImVec2 panel_size{ login_width, login_height };
            add_rounded_rect_filled( draw, origin, origin + panel_size, corner_radii{ theme::rounding }, IM_COL32( 6, 4, 6, 255 ) );
            draw_red_shimmer_bg( draw, origin, panel_size );
            draw_3d_cube_frame( draw, origin, panel_size );
            draw_3d_fx_and_weapon_cursor( draw, origin, panel_size );
            draw_cursor_particles( draw, origin, panel_size );
            add_rounded_rect_stroke( draw, origin + ImVec2{ 0.5f, 0.5f }, origin + panel_size - ImVec2{ 0.5f, 0.5f }, corner_radii{ theme::rounding - 0.5f }, theme::surface, 1.f );

            const ImVec2 mark = origin + ImVec2{ 46.f, 46.f };
            add_rounded_rect_filled( draw, mark - ImVec2{ 16.f, 16.f }, mark + ImVec2{ 16.f, 16.f }, corner_radii{ 10.f }, theme::glass );
            add_rounded_rect_stroke( draw, mark - ImVec2{ 15.5f, 15.5f }, mark + ImVec2{ 15.5f, 15.5f }, corner_radii{ 9.5f }, theme::border, 1.f );
            draw->AddLine( mark + ImVec2{ -6.f, -7.f }, mark + ImVec2{ 7.f, -7.f }, theme::accent, 2.5f );
            draw->AddLine( mark + ImVec2{ 7.f, -7.f }, mark + ImVec2{ -6.f, 7.f }, theme::aurora, 2.5f );
            draw->AddLine( mark + ImVec2{ -6.f, 7.f }, mark + ImVec2{ 7.f, 7.f }, theme::accent, 2.5f );
            draw_text( draw, fonts::rubik_light_700_12_5, origin + ImVec2{ 74.f, 32.f }, IM_COL32( 255, 45, 45, 255 ), "DICTATORS" );
            draw_text( draw, fonts::rubik_light_500_11_5, origin + ImVec2{ 74.f, 50.f }, IM_COL32( 15, 15, 18, 255 ), "GHOST ARMY" );
            draw_text( draw, fonts::rubik_light_600_12_5, origin + ImVec2{ 34.f, 86.f }, theme::text_red, "YOUR PERSONAL WORKSPACE" );
            ImFont* heading_font = slot_font( fonts::inter_700_12_5 );
            draw->AddText( heading_font, 27.f, origin + ImVec2{ 32.f, 108.f }, theme::text, "One key away." );
            draw_text( draw, fonts::rubik_light_500_12, origin + ImVec2{ 34.f, 147.f }, theme::text_muted, "A little brilliance. All your settings." );
            draw_text( draw, fonts::rubik_light_500_11_5, origin + ImVec2{ 34.f, 169.f }, theme::text_faint, "Sign in to make it yours." );

            const ImVec2 jewel = origin + ImVec2{ 350.f, 133.f };
            const float orbit_angle = static_cast< float >( ImGui::GetTime( ) ) * 0.24f;
            draw->AddCircleFilled( jewel, 52.f, fade( theme::aurora, theme::glow * 0.045f ), 64 );
            draw->AddCircle( jewel, 48.f, fade( theme::accent, 0.15f ), 64, 1.f );
            draw->AddCircle( jewel, 35.f, fade( theme::aurora, 0.22f ), 48, 1.f );
            const ImVec2 orbit = jewel + ImVec2{ std::cos( orbit_angle ) * 48.f, std::sin( orbit_angle ) * 48.f };
            draw->AddCircleFilled( orbit, 6.f, fade( theme::accent, theme::glow * 0.12f ), 20 );
            draw->AddCircleFilled( orbit, 2.5f, theme::accent, 16 );
            draw->AddQuadFilled( jewel - ImVec2{ 21.f, 0.f }, jewel - ImVec2{ 0.f, 27.f }, jewel + ImVec2{ 21.f, 0.f }, jewel + ImVec2{ 0.f, 27.f }, theme::surface_7 );
            draw->AddTriangleFilled( jewel - ImVec2{ 21.f, 0.f }, jewel - ImVec2{ 0.f, 27.f }, jewel, fade( theme::shine, 0.75f ) );
            draw->AddTriangleFilled( jewel, jewel + ImVec2{ 21.f, 0.f }, jewel + ImVec2{ 0.f, 27.f }, fade( theme::aurora, 0.25f ) );
            draw->AddQuad( jewel - ImVec2{ 21.f, 0.f }, jewel - ImVec2{ 0.f, 27.f }, jewel + ImVec2{ 21.f, 0.f }, jewel + ImVec2{ 0.f, 27.f }, fade( theme::accent, 0.5f ), 1.f );

            const ImVec2 form_min = origin + ImVec2{ 22.f, 200.f };
            const ImVec2 form_max = origin + ImVec2{ panel_size.x - 22.f, 400.f };
            add_rounded_rect_filled( draw, form_min + ImVec2{ 0.f, 5.f }, form_max + ImVec2{ 0.f, 5.f }, corner_radii{ 18.f }, fade( theme::accent, 0.055f ) );
            add_rounded_rect_filled( draw, form_min, form_max, corner_radii{ 18.f }, theme::glass );
            add_rounded_rect_stroke( draw, form_min + ImVec2{ 0.5f, 0.5f }, form_max - ImVec2{ 0.5f, 0.5f }, corner_radii{ 17.5f }, theme::card_border, 1.f );
            draw->AddLine( form_min + ImVec2{ 18.f, 1.f }, ImVec2{ form_max.x - 18.f, form_min.y + 1.f }, fade( theme::shine, theme::glow * 0.8f ), 1.f );

            const float card_w = panel_size.x - 68.f;
            const float card_h = 48.f;
            float card_x = origin.x + ( panel_size.x - card_w ) * 0.5f;
            if ( auth_shake_timer > 0.f )
                card_x += sinf( auth_shake_timer * 45.f ) * ( auth_shake_timer / 0.35f ) * 5.f;
            draw_text( draw, fonts::rubik_light_600_12_5, origin + ImVec2{ 34.f, 211.f }, theme::text_subtle, "LICENSE KEY" );
            const ImVec2 card_min{ card_x, origin.y + 236.f };
            const ImVec2 card_max = card_min + ImVec2{ card_w, card_h };
            const ImU32 card_border = ( auth_error && auth_error_timer > 0.f ) ? theme::danger : theme::border;
            add_rounded_rect_filled( draw, card_min, card_max, corner_radii{ 10.f }, theme::glass );
            add_rounded_rect_stroke( draw, card_min + ImVec2{ 0.5f, 0.5f }, card_max - ImVec2{ 0.5f, 0.5f }, corner_radii{ 9.5f }, card_border, 1.f );
            const ImVec2 key_head = card_min + ImVec2{ 24.f, 21.f };
            draw->AddCircle( key_head, 5.f, theme::accent, 20, 1.8f );
            draw->AddLine( key_head + ImVec2{ -3.5f, 3.5f }, key_head + ImVec2{ -10.f, 10.f }, theme::accent, 2.f );
            draw->AddLine( key_head + ImVec2{ -8.f, 8.f }, key_head + ImVec2{ -5.f, 11.f }, theme::accent, 2.f );

            ImGui::SetCursorScreenPos( card_min + ImVec2{ 44.f, 15.f } );
            ImGui::PushStyleColor( ImGuiCol_FrameBg, ImVec4{ 0.f, 0.f, 0.f, 0.f } );
            ImGui::PushStyleColor( ImGuiCol_Border, ImVec4{ 0.f, 0.f, 0.f, 0.f } );
            ImGui::PushStyleColor( ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4( theme::text ) );
            ImGui::PushStyleColor( ImGuiCol_TextDisabled, ImGui::ColorConvertU32ToFloat4( theme::text_faint ) );
            ImGui::PushStyleColor( ImGuiCol_TextSelectedBg, fade( theme::accent, 0.30f ) );
            ImGui::PushStyleVar( ImGuiStyleVar_FramePadding, ImVec2{ 0.f, 0.f } );
#if IMGUI_VERSION_NUM >= 19200
            ImGui::PushFont( slot_font( fonts::rubik_light_500_13 ), slot_font_size( fonts::rubik_light_500_13 ) );
#else
            ImGui::PushFont( slot_font( fonts::rubik_light_500_13 ) );
#endif
            ImGui::SetNextItemWidth( ( card_w - 68.f ) * 0.5f );
            const bool user_enter = ImGui::InputTextWithHint( "##username_field", "Username", username_input, sizeof( username_input ), ImGuiInputTextFlags_EnterReturnsTrue );
            ImGui::SameLine( 0.f, 10.f );
            ImGui::SetNextItemWidth( ( card_w - 68.f ) * 0.5f );
            const bool pass_enter = ImGui::InputTextWithHint( "##password_field", "Password", password_input, sizeof( password_input ), ImGuiInputTextFlags_Password | ImGuiInputTextFlags_EnterReturnsTrue );
            const bool input_enter = user_enter || pass_enter;
            ImGui::PopFont( );
            ImGui::PopStyleVar( );
            ImGui::PopStyleColor( 5 );

            const ImVec2 btn_min = origin + ImVec2{ 34.f, 300.f };
            const ImVec2 btn_max = btn_min + ImVec2{ card_w, card_h };
            ImGui::SetCursorScreenPos( btn_min );
            const bool btn_clicked = ImGui::InvisibleButton( "##authorize_submit_btn", ImVec2{ card_w, card_h } );
            const bool btn_hovered = ImGui::IsItemHovered( );
            const bool btn_active = ImGui::IsItemActive( );
            if ( btn_hovered )
                ImGui::SetMouseCursor( ImGuiMouseCursor_Hand );
            const float button_tint = btn_active ? 0.35f : btn_hovered ? 0.28f : 0.20f;
            const ImU32 btn_bg = mix_color( theme::surface, theme::accent, button_tint );
            const ImU32 btn_end = mix_color( theme::surface, theme::aurora, button_tint );
            add_rounded_rect_filled( draw, btn_min + ImVec2{ 0.f, 3.f }, btn_max + ImVec2{ 0.f, 3.f }, corner_radii{ 10.f }, fade( theme::accent, 0.10f ) );
            const int button_vertices = draw->VtxBuffer.Size;
            add_rounded_rect_filled( draw, btn_min, btn_max, corner_radii{ 10.f }, btn_bg );
            ImGui::ShadeVertsLinearColorGradientKeepAlpha( draw, button_vertices, draw->VtxBuffer.Size, btn_min, btn_min + ImVec2{ card_w, 0.f }, btn_bg, btn_end );
            add_rounded_rect_stroke( draw, btn_min + ImVec2{ 0.5f, 0.5f }, btn_max - ImVec2{ 0.5f, 0.5f }, corner_radii{ 9.5f }, btn_hovered ? theme::accent : theme::border, 1.f );
            draw->AddLine( btn_min + ImVec2{ 11.f, 1.f }, ImVec2{ btn_max.x - 11.f, btn_min.y + 1.f }, fade( theme::shine, theme::glow * 0.7f ), 1.f );
            const char* btn_label = is_authenticating.load() ? "Authorizing..." : "Enter workspace";
            draw_text_box( draw, fonts::rubik_light_600_12_5, btn_min, btn_max, 1, 1, theme::text, btn_label );
            const ImVec2 arrow = btn_min + ImVec2{ card_w - 24.f, 24.f };
            draw->AddLine( arrow - ImVec2{ 6.f, 0.f }, arrow + ImVec2{ 5.f, 0.f }, theme::accent, 1.8f );
            draw->AddLine( arrow + ImVec2{ 1.f, -4.f }, arrow + ImVec2{ 5.f, 0.f }, theme::accent, 1.8f );
            draw->AddLine( arrow + ImVec2{ 5.f, 0.f }, arrow + ImVec2{ 1.f, 4.f }, theme::accent, 1.8f );

            if ( auth_error && auth_error_timer > 0.f )
            {
                const char* display_err = auth_status_message.empty() ? "Invalid license key. Please try again." : auth_status_message.c_str();
                draw_text_box( draw, fonts::rubik_light_500_11_5, origin + ImVec2{ 34.f, 359.f }, origin + ImVec2{ panel_size.x - 34.f, 401.f }, 1, 0, fade( theme::danger, ImMin( 1.f, auth_error_timer ) ), display_err );
            }
            else
            {
                draw->AddCircleFilled( origin + ImVec2{ 43.f, 376.f }, 3.f, theme::accent, 16 );
                draw_text( draw, fonts::rubik_light_500_11_5, origin + ImVec2{ 54.f, 369.f }, theme::text_muted, "LICENSE ACCESS" );
                draw_text( draw, fonts::rubik_light_500_11_5, origin + ImVec2{ panel_size.x - 34.f, 369.f }, theme::text_muted, "YOUR COLOURS", align_right );
            }
            draw_text( draw, fonts::rubik_light_500_11_5, origin + ImVec2{ panel_size.x * 0.5f, 421.f }, theme::text_muted, "INSERT  /  Hide or show interface", align_center );

            // Real KeyAuth Authentication Trigger
            if ( ( btn_clicked || input_enter ) && !is_authenticating.load() )
            {
                std::string user_str = username_input;
                std::string pass_str = password_input;
                while ( !user_str.empty() && ( user_str.front() == ' ' || user_str.front() == '\t' ) ) user_str.erase( user_str.begin() );
                while ( !user_str.empty() && ( user_str.back() == ' ' || user_str.back() == '\t' || user_str.back() == '\r' || user_str.back() == '\n' ) ) user_str.pop_back();

                if ( user_str.empty() || pass_str.empty() )
                {
                    auth_error = true;
                    auth_status_message = "Please enter username & password!";
                    auth_error_timer = 4.0f;
                    auth_shake_timer = 0.35f;
                }
                else
                {
                    is_authenticating.store( true );
                    auth_error = false;

                    // Asynchronous verification to prevent UI freezes
                    std::thread( [user_str, pass_str]()
                    {
                        KeyAuthApp.login( user_str, pass_str );
                        if ( KeyAuthApp.response.success )
                        {
                            auth_success_pending.store( true );
                        }
                        else
                        {
                            auth_status_message = KeyAuthApp.response.message.empty() ?
                                "Invalid license key or server error." : KeyAuthApp.response.message;
                            auth_failure_pending.store( true );
                        }
                        is_authenticating.store( false );
                    } ).detach();
                }
            }
        }

        void draw_loading_screen( ImDrawList* draw, ImVec2 origin )
        {
            const float dt = ImGui::GetIO( ).DeltaTime > 0.0001f ? ImGui::GetIO( ).DeltaTime : 1.f / 60.f;
            phase_timer += dt;

            const ImVec2 panel_size{ login_width, login_height };
            add_rounded_rect_filled( draw, origin, origin + panel_size, corner_radii{ theme::rounding }, IM_COL32( 6, 4, 6, 255 ) );
            draw_red_shimmer_bg( draw, origin, panel_size );
            draw_3d_cube_frame( draw, origin, panel_size );
            draw_3d_fx_and_weapon_cursor( draw, origin, panel_size );
            draw_cursor_particles( draw, origin, panel_size );
            add_rounded_rect_stroke( draw, origin + ImVec2{ 0.5f, 0.5f }, origin + panel_size - ImVec2{ 0.5f, 0.5f }, corner_radii{ theme::rounding - 0.5f }, theme::surface, 1.f );
            draw_text( draw, fonts::rubik_light_600_12_5, origin + ImVec2{ panel_size.x * 0.5f, panel_size.y * 0.5f + 58.f }, theme::text_muted, "Preparing your workspace...", align_center );
            const ImVec2 center = origin + ImVec2{ panel_size.x * 0.5f, panel_size.y * 0.5f };
            const float radius = 35.f;
            const float base_angle = phase_timer * 4.6f;
            const float arc_len = 4.4f;

            draw->AddCircle( center, radius, fade( theme::accent, 0.14f ), 48, 12.f );

            // Segmented arc gradient with glowing head and tapering fading tail
            constexpr int seg_count = 36;
            for ( int i = 0; i < seg_count; ++i )
            {
                const float t0 = static_cast< float >( i ) / static_cast< float >( seg_count );
                const float t1 = static_cast< float >( i + 1 ) / static_cast< float >( seg_count );
                const float a0 = ( base_angle - arc_len ) + t0 * arc_len;
                const float a1 = ( base_angle - arc_len ) + t1 * arc_len;

                const float alpha_factor = powf( t1, 2.2f );
                const ImU32 seg_color = fade( mix_color( theme::aurora, theme::accent, t1 ), alpha_factor );

                draw->PathArcTo( center, radius, a0, a1, 2 );
                draw->PathStroke( seg_color, false, 5.5f );
            }

            // Glowing head cap
            const ImVec2 head_pos = center + ImVec2{ cosf( base_angle ), sinf( base_angle ) } * radius;
            draw->AddCircleFilled( head_pos, 4.5f, theme::accent );
            draw->AddCircleFilled( head_pos, 10.f, fade( theme::accent, theme::glow * 0.24f ) );

            // Non-infinite realistic duration (~1.9s)
            if ( phase_timer >= 1.9f )
            {
                current_phase = flow_phase::aurora_transition;
                phase_timer = 0.f;
            }
        }

        void draw_aurora_transition( ImDrawList* draw, ImVec2 origin )
        {
            const float dt = ImGui::GetIO( ).DeltaTime > 0.0001f ? ImGui::GetIO( ).DeltaTime : 1.f / 60.f;
            phase_timer += dt;

            const ImVec2 panel_size{ login_width, login_height };
            add_rounded_rect_filled( draw, origin, origin + panel_size, corner_radii{ theme::rounding }, theme::background );
            add_rounded_rect_stroke( draw, origin + ImVec2{ 0.5f, 0.5f }, origin + panel_size - ImVec2{ 0.5f, 0.5f }, corner_radii{ theme::rounding - 0.5f }, theme::surface, 1.f );
            if ( phase_timer >= 0.45f )
            {
                current_phase = flow_phase::main_menu;
                phase_timer = 0.f;
                resize_to_main_window( );
            }
        }
    }

    void resize_to_main_window( )
    {
        if ( !silkui::app.window || !::IsWindow( silkui::app.window ) )
            return;

        const int screen_w = ::GetSystemMetrics( SM_CXSCREEN );
        const int screen_h = ::GetSystemMetrics( SM_CYSCREEN );
        const int main_w = static_cast< int >( theme::frame_width );
        const int main_h = static_cast< int >( theme::frame_height );

        RECT cur_rect{ };
        ::GetWindowRect( silkui::app.window, &cur_rect );
        const int cur_cx = cur_rect.left + ( cur_rect.right - cur_rect.left ) / 2;
        const int cur_cy = cur_rect.top + ( cur_rect.bottom - cur_rect.top ) / 2;

        int new_x = cur_cx - main_w / 2;
        int new_y = cur_cy - main_h / 2;

        if ( new_x < 0 ) new_x = 0;
        if ( new_y < 0 ) new_y = 0;
        if ( new_x + main_w > screen_w ) new_x = screen_w - main_w;
        if ( new_y + main_h > screen_h ) new_y = screen_h - main_h;

        ::SetWindowPos( silkui::app.window, nullptr, new_x, new_y, main_w, main_h, SWP_NOZORDER | SWP_NOACTIVATE );
    }

    bool is_in_main_menu( )
    {
        return current_phase == flow_phase::main_menu;
    }

    void set_main_menu( )
    {
        current_phase = flow_phase::main_menu;
        resize_to_main_window( );
    }

    ImVec2 frame_size( )
    {
        if ( current_phase == flow_phase::main_menu )
            return ImVec2{ theme::frame_width, theme::frame_height };
        return ImVec2{ login_width, login_height };
    }

    void render( )
    {
        theme::apply( );
        update_native_shape( );
        for ( int channel = 0; channel < 3; ++channel )
        {
            shader_backgrounds[0].parameters.color1[channel] = theme::background_rgb[channel] + ( theme::primary_rgb[channel] - theme::background_rgb[channel] ) * 0.24f;
            shader_backgrounds[0].parameters.color2[channel] = theme::background_rgb[channel];
            shader_backgrounds[0].parameters.color3[channel] = theme::background_rgb[channel] + ( theme::secondary_rgb[channel] - theme::background_rgb[channel] ) * 0.24f;
        }
        shader_backgrounds[0].parameters.intensity = theme::glow;
        shader_backgrounds[0].interactive = true;
        motion = design_motion;
        load_images( );
        set_graphics( silkui::app.device, silkui::app.swap_chain );

        const ImVec2 size = frame_size( );
        ImGui::SetNextWindowPos( ImVec2{ 0.f, 0.f } );
        ImGui::SetNextWindowSize( size );
        ImGui::PushStyleVar( ImGuiStyleVar_WindowPadding, ImVec2{ 0.f, 0.f } );
        ImGui::PushStyleVar( ImGuiStyleVar_WindowBorderSize, 0.f );
        ImGui::PushStyleVar( ImGuiStyleVar_WindowRounding, 0.f );
        ImGui::Begin( "Player settings", nullptr, window_flags );
        ImDrawList* draw = ImGui::GetWindowDrawList( );
        const ImVec2 origin = ImVec2{ 0.f, 0.f };

        begin_pointer_frame( );
        ImGuiIO& io = ImGui::GetIO( );
        const bool mouse_clicked = io.MouseClicked[0];
        const bool mouse_released = io.MouseReleased[0];
        const bool block_controls = theme_popup_was_open || ImGui::IsPopupOpen( "##theme_panel" );
        // Draw-list controls do not inherit ImGui's popup input blocking.
        if ( block_controls )
        {
            pointer.hovered = false;
            pointer.clicked = false;
            pointer.released = false;
            io.MouseClicked[0] = false;
            io.MouseReleased[0] = false;
        }

        switch ( current_phase )
        {
        case flow_phase::login:
            draw_login_screen( draw, origin );
            break;
        case flow_phase::loading:
            draw_loading_screen( draw, origin );
            break;
        case flow_phase::aurora_transition:
            draw_aurora_transition( draw, origin );
            break;
        case flow_phase::main_menu:
        {
            const float dt = ImGui::GetIO( ).DeltaTime > 0.0001f ? ImGui::GetIO( ).DeltaTime : 1.f / 60.f;
            phase_timer += dt;

            const int intro_start = draw->VtxBuffer.Size;
            update_controls( origin );
            draw_frame( draw, origin );
            ( void )play_intro( draw, intro_start, origin + frame_size( ) * 0.5f );

            if ( phase_timer < 0.35f )
            {
                const float fade = 1.f - ( phase_timer / 0.35f );
                add_rounded_rect_filled( draw, origin, origin + size, corner_radii{ theme::rounding }, silkui::fade( theme::background, fade ) );
            }
            break;
        }
        }

        io.MouseClicked[0] = mouse_clicked;
        io.MouseReleased[0] = mouse_released;
        add_rounded_rect_stroke( draw, origin + ImVec2{ 1.f, 1.f }, origin + size - ImVec2{ 1.f, 1.f }, corner_radii{ theme::rounding - 1.f }, fade( theme::shine, 0.28f + theme::glow * 0.45f ), 1.5f );
        add_rounded_rect_stroke( draw, origin + ImVec2{ 2.5f, 2.5f }, origin + size - ImVec2{ 2.5f, 2.5f }, corner_radii{ theme::rounding - 2.5f }, fade( mix_color( theme::accent, theme::aurora, 0.5f ), theme::glow * 0.16f ), 1.f );
        draw_minimize_button( draw, origin + ( current_phase == flow_phase::main_menu
            ? ImVec2{ 118.f, 14.f } : ImVec2{ login_width - 44.f, 14.f } ) );
        draw_theme_controls( draw, origin, current_phase == flow_phase::main_menu );
        update_window_drag( pointer.claimed || pointer.popup_open || block_controls, true );
        ImGui::End( );
        ImGui::PopStyleVar( 3 );
    }
}

bool silkui::image_texture( std::size_t index, texture_handle& texture )
{
    if ( index >= ui::images.size( ) || !ui::images[index].ready( ) )
        return false;
    texture = ui::images[index];
    return true;
}

void silkui::framework_blur( ImDrawList* draw, ImVec2 min, ImVec2 max, const corner_radii& radii )
{
    if ( ui::ensure_framework_blur( ) )
        ui::framework_blur_effect.draw( draw, min, max, radii.top_left, radii.top_right, radii.bottom_right, radii.bottom_left );
}

void silkui::close_window( )
{
    ::PostMessageW( silkui::app.window, WM_CLOSE, 0, 0 );
}

void silkui::minimize_window( )
{
    ::ShowWindow( silkui::app.window, SW_MINIMIZE );
}

void silkui::resize_window( ImVec2 )
{
}
