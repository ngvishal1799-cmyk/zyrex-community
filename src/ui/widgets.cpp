#include "widgets.hpp"

#include "fonts.hpp"
#include "theme.hpp"
#include "silkui/runtime.hpp"

namespace ui::widgets
{
    using namespace silkui;

    namespace
    {
        void draw_rounded_gradient( ImDrawList* draw, ImVec2 at, ImVec2 size, float radius, ImU32 left, ImU32 right )
        {
            if ( !draw || size.x <= 0.f || size.y <= 0.f )
                return;
            const int start = draw->VtxBuffer.Size;
            add_rounded_rect_filled( draw, at, at + size, corner_radii{ radius }, left );
            ImGui::ShadeVertsLinearColorGradientKeepAlpha( draw, start, draw->VtxBuffer.Size, at, at + ImVec2{ size.x, 0.f }, left, right );
        }

        void draw_soft_card( ImDrawList* draw, ImVec2 at, ImVec2 size, float radius = 9.f, bool blur = false )
        {
            if ( !draw || size.x <= 0.f || size.y <= 0.f )
                return;
            radius = ImMin( radius, ImMin( size.x, size.y ) * 0.5f );
            const float glow = ImSaturate( theme::glow );
            const ImU32 halo = mix_color( theme::accent, theme::aurora, 0.4f );
            add_rounded_rect_filled( draw, at + ImVec2{ 0.f, 2.f }, at + size + ImVec2{ 0.f, 2.f }, corner_radii{ radius }, fade( theme::text_muted, 0.025f ) );
            add_rounded_rect_stroke( draw, at - ImVec2{ 2.f, 2.f }, at + size + ImVec2{ 2.f, 2.f }, corner_radii{ radius + 2.f }, fade( halo, 0.035f * glow ), 3.f );
            add_rounded_rect_stroke( draw, at - ImVec2{ 0.5f, 0.5f }, at + size + ImVec2{ 0.5f, 0.5f }, corner_radii{ radius + 0.5f }, fade( halo, 0.08f * glow ), 2.f );
            if ( blur )
                draw_background_blur( draw, at, at + size, corner_radii{ radius }, 12.f );
            const ImU32 fill = blur ? mix_color( theme::card_fill, theme::glass, 0.25f ) : theme::card_fill;
            draw_rounded_gradient( draw, at, size, radius,
                mix_color( fill, theme::accent, 0.025f ),
                mix_color( fill, theme::aurora, 0.04f ) );
            add_rounded_rect_stroke( draw, at + ImVec2{ 0.5f, 0.5f }, at + size - ImVec2{ 0.5f, 0.5f }, corner_radii{ ImMax( 0.f, radius - 0.5f ) }, mix_color( theme::card_border, halo, 0.2f * glow ), 1.f );
            if ( size.x > radius * 2.f && size.y > 2.f )
                draw->AddLine( at + ImVec2{ radius, 1.f }, at + ImVec2{ size.x - radius, 1.f }, fade( theme::shine, 0.42f * glow ), 1.f );
        }
    }

    void draw_switch_visual( ImDrawList* draw, ImVec2 at, ImVec2 size, const silkui::switch_state& state )
    {
        if ( !draw || size.x <= 4.f || size.y <= 4.f )
            return;
        const float anim = ImSaturate( state.anim );
        const float amount = anim * anim * ( 3.f - 2.f * anim );
        const float hovered = ImSaturate( state.hover );
        const float hover = hovered * hovered * ( 3.f - 2.f * hovered );
        const float glow = ImSaturate( theme::glow );
        const float height = ImMin( size.x, size.y );
        const float track_height = height * 0.66f;
        const float radius = track_height * 0.5f;
        const ImVec2 track_at = at + ImVec2{ 0.5f, ( size.y - track_height ) * 0.5f };
        const ImVec2 track_size{ size.x - 1.f, track_height };
        const ImVec2 track_end = track_at + track_size;
        const ImU32 orbit = mix_color( theme::accent, theme::aurora, 0.35f );
        const float radiance = glow * ( 0.25f + amount * 0.6f + hover * 0.15f );

        add_rounded_rect_stroke( draw, track_at - ImVec2{ 1.5f, 1.5f }, track_end + ImVec2{ 1.5f, 1.5f }, corner_radii{ radius + 1.5f }, fade( orbit, 0.055f * radiance ), 3.f );
        add_rounded_rect_stroke( draw, track_at - ImVec2{ 0.5f, 0.5f }, track_end + ImVec2{ 0.5f, 0.5f }, corner_radii{ radius + 0.5f }, fade( orbit, 0.16f * radiance ), 2.f );
        const ImU32 left = mix_color( mix_color( theme::surface_3, theme::accent, amount ), theme::shine, hover * 0.07f );
        const ImU32 right = mix_color( mix_color( theme::surface_5, theme::aurora, amount ), theme::shine, hover * 0.07f );
        draw_rounded_gradient( draw, track_at, track_size, radius, left, right );
        add_rounded_rect_stroke( draw, track_at + ImVec2{ 0.5f, 0.5f }, track_end - ImVec2{ 0.5f, 0.5f }, corner_radii{ ImMax( 0.f, radius - 0.5f ) }, mix_color( theme::card_border, orbit, amount * 0.7f + hover * 0.15f ), 1.f );
        if ( track_size.x > radius * 2.f )
            draw->AddLine( track_at + ImVec2{ radius, 1.f }, track_at + ImVec2{ track_size.x - radius, 1.f }, fade( theme::shine, 0.16f + glow * 0.2f + hover * 0.1f ), 1.f );

        const float knob_radius = height * 0.42f;
        const float inset = knob_radius + ImMax( 0.75f, height * 0.045f );
        const ImVec2 center = at + ImVec2{ inset + ImMax( 0.f, size.x - inset * 2.f ) * amount, size.y * 0.5f };
        draw->AddCircleFilled( center + ImVec2{ 0.f, height * 0.055f }, knob_radius + 0.5f, fade( theme::text_muted, 0.18f ), 24 );
        draw->AddCircle( center, knob_radius + 1.f, fade( orbit, 0.2f * radiance ), 24, 1.5f );
        draw->AddCircleFilled( center, knob_radius, theme::knob, 24 );
        draw->AddCircle( center, knob_radius - 0.5f, fade( orbit, 0.18f + amount * 0.18f + hover * 0.1f ), 24, 1.f );
        draw->PathArcTo( center, knob_radius - 1.f, IM_PI * 1.12f, IM_PI * 1.88f, 12 );
        draw->PathStroke( fade( theme::shine, 0.75f ), 0, ImMax( 0.75f, height * 0.04f ) );

        const float mark_radius = knob_radius * 0.24f;
        draw->AddLine( center - ImVec2{ knob_radius * 0.3f, 0.f }, center + ImVec2{ knob_radius * 0.3f, 0.f }, fade( mix_color( theme::icon_subtle, orbit, 0.55f ), 1.f - amount ), ImMax( 1.f, height * 0.055f ) );
        draw->AddCircleFilled( center, mark_radius, fade( theme::accent, amount ), 16 );
        draw->AddCircleFilled( center - ImVec2{ mark_radius * 0.25f, mark_radius * 0.25f }, mark_radius * 0.3f, fade( theme::shine, amount * 0.65f ), 12 );
    }

    bool input_text( char* value, std::size_t size )
    {
        ImDrawList* draw = ImGui::GetWindowDrawList( );
        const ImVec2 at = ImGui::GetCursorScreenPos( );
        field_state& state = field_for( value );
        const float width = row_width( 0.f );
        add_rounded_rect_filled( draw, at + ImVec2{ 0.f, 35.72f }, at + ImVec2{ width, 82.72f }, corner_radii{ 2.f }, mix_color( theme::surface_2, theme::surface_7, ImMax( state.focus, state.hover * 0.5f ) ) );
        add_rounded_rect_stroke( draw, at + ImVec2{ 0.5f, 36.22f }, at + ImVec2{ width - 0.5f, 82.22f }, corner_radii{ 1.5f }, theme::border_red, 1.f );
        const bool changed = edit_field( state, value, size, fonts::rubik_light_500_12, at + ImVec2{ 20.f, 63.54f }, width - 40.f, at + ImVec2{ 0.f, 35.72f }, at + ImVec2{ width, 82.72f }, theme::text_7, false );
        item( ImVec2{ width, 82.72f } );
        return changed;
    }

    bool input_text_2( char* value, std::size_t size )
    {
        ImDrawList* draw = ImGui::GetWindowDrawList( );
        const ImVec2 at = ImGui::GetCursorScreenPos( );
        field_state& state = field_for( value );
        const float width = row_width( 0.f );
        add_rounded_rect_filled( draw, at + ImVec2{ 0.f, 35.36f }, at + ImVec2{ width, 82.36f }, corner_radii{ 2.f }, mix_color( theme::surface_5, theme::fill_red_6, ImMax( state.focus, state.hover * 0.5f ) ) );
        add_rounded_rect_stroke( draw, at + ImVec2{ 0.5f, 35.86f }, at + ImVec2{ width - 0.5f, 81.86f }, corner_radii{ 1.5f }, theme::surface_2, 1.f );
        const bool changed = edit_field( state, value, size, fonts::rubik_light_500_12_5, at + ImVec2{ 19.f, 63.36f }, width - 38.f, at + ImVec2{ 0.f, 35.36f }, at + ImVec2{ width, 82.36f }, theme::text_9, false );
        item( ImVec2{ width, 82.36f } );
        return changed;
    }

    bool button( const char* label )
    {
        ImDrawList* draw = ImGui::GetWindowDrawList( );
        const ImVec2 at = ImGui::GetCursorScreenPos( );
        button_state& state = button_for( label );
        const bool changed = update_button( state, at, at + ImVec2{ 375.f, 47.f } );
        const float tint = 0.08f + ImSaturate( state.hover ) * 0.05f + ImSaturate( state.press ) * 0.07f;
        draw_rounded_gradient( draw, at, ImVec2{ 375.f, 47.f }, 9.f, mix_color( theme::surface, theme::accent, tint ), mix_color( theme::surface, theme::aurora, tint ) );
        add_rounded_rect_stroke( draw, at + ImVec2{ 0.5f, 0.5f }, at + ImVec2{ 374.5f, 46.5f }, corner_radii{ 8.5f }, mix_color( theme::border, theme::accent, ImSaturate( state.hover ) * 0.3f ), 1.f );
        if ( label )
        {
            const char* label_end = ImGui::FindRenderedTextEnd( label );
            if ( label_end != label )
            {
                ImFont* font = slot_font( fonts::inter_500_14_5 );
                const float font_size = font ? slot_font_size( fonts::inter_500_14_5 ) : ImGui::GetFontSize( );
                if ( !font )
                    font = ImGui::GetFont( );
                const ImVec2 measured = font->CalcTextSizeA( font_size, FLT_MAX, 0.f, label, label_end );
                const ImVec2 position = at + ( ImVec2{ 375.f, 47.f } - measured ) * 0.5f;
                draw->PushClipRect( at, at + ImVec2{ 375.f, 47.f }, true );
                draw->AddText( font, font_size, position, theme::text, label, label_end );
                draw->PopClipRect( );
            }
        }
        item( ImVec2{ 375.f, 47.f } );
        return changed;
    }

    bool toggle( bool& value )
    {
        ImDrawList* draw = ImGui::GetWindowDrawList( );
        const ImVec2 at = ImGui::GetCursorScreenPos( );
        switch_state& state = switch_for( value );
        const bool changed = update_switch( state, value, at + ImVec2{ -4.f, -4.f }, at + ImVec2{ 103.2888f, 19.1645f } );
        draw_switch_visual( draw, at, ImVec2{ 25.7f, 14.f }, state );
        item( ImVec2{ 99.2888f, 15.1645f } );
        return changed;
    }

    bool toggle_2( bool& value )
    {
        ImDrawList* draw = ImGui::GetWindowDrawList( );
        const ImVec2 at = ImGui::GetCursorScreenPos( );
        switch_state& state = switch_for( value );
        const bool changed = update_switch( state, value, at + ImVec2{ -4.f, -4.f }, at + ImVec2{ 144.7262f, 20.3003f } );
        draw_switch_visual( draw, at, ImVec2{ 25.67f, 14.f }, state );
        item( ImVec2{ 140.7262f, 16.3003f } );
        return changed;
    }

    bool checkbox( bool& value )
    {
        ImDrawList* draw = ImGui::GetWindowDrawList( );
        const ImVec2 at = ImGui::GetCursorScreenPos( );
        switch_state& state = switch_for( value );
        const bool changed = update_switch( state, value, at + ImVec2{ -4.f, -2.f }, at + ImVec2{ 335.2f, 22.f } );
        const float amount = ImSaturate( state.anim );
        const ImU32 off = mix_color( theme::surface_3, theme::surface, ImSaturate( state.hover ) * 0.15f );
        draw_rounded_gradient( draw, at + ImVec2{ 311.2f, 0.f }, ImVec2{ 20.f, 20.f }, 5.f, mix_color( off, theme::accent, amount ), mix_color( off, theme::aurora, amount ) );
        add_rounded_rect_stroke( draw, at + ImVec2{ 311.7f, 0.5f }, at + ImVec2{ 330.7f, 19.5f }, corner_radii{ 4.5f }, mix_color( theme::border, theme::accent, amount * 0.45f ), 1.f );
        ImGui::RenderCheckMark( draw, at + ImVec2{ 315.2f, 4.f }, fade( theme::surface, amount ), 12.f );
        item( ImVec2{ 331.2f, 20.f } );
        return changed;
    }

    bool input_text_3( char* value, std::size_t size, const char* text )
    {
        ImDrawList* draw = ImGui::GetWindowDrawList( );
        const ImVec2 at = ImGui::GetCursorScreenPos( );
        field_state& state = field_for( value );
        const float width = row_width( 0.f );
        add_rounded_rect_filled( draw, at, at + ImVec2{ width, 43.f }, corner_radii{ 3.f }, mix_color( theme::surface_9, theme::fill_red_9, ImMax( state.focus, state.hover * 0.5f ) ) );
        add_rounded_rect_stroke( draw, at + ImVec2{ 0.5f, 0.5f }, at + ImVec2{ width - 0.5f, 42.5f }, corner_radii{ 2.5f }, theme::background, 1.f );
        const bool changed = edit_field( state, value, size, fonts::rubik_light_500_11_5, at + ImVec2{ 9.42f, 27.86f }, width - 14.13f, at, at + ImVec2{ width, 43.f }, theme::text_red, false );
        if ( !state.touched ) draw_text( draw, fonts::rubik_light_500_11_5, at + ImVec2{ 9.42f, 17.11f }, theme::text_red, text );
        draw_image( draw, 22, at + ImVec2{ width - 30.f, 19.f }, at + ImVec2{ width - 23.f, 24.f } );
        item( ImVec2{ width, 43.f } );
        return changed;
    }

    bool toggle_3( bool& value )
    {
        ImDrawList* draw = ImGui::GetWindowDrawList( );
        const ImVec2 at = ImGui::GetCursorScreenPos( );
        switch_state& state = switch_for( value );
        const bool changed = update_switch( state, value, at + ImVec2{ -4.f, -4.f }, at + ImVec2{ 31.f, 19.42f } );
        draw_switch_visual( draw, at, ImVec2{ 27.f, 15.42f }, state );
        item( ImVec2{ 27.f, 15.42f } );
        return changed;
    }

    bool toggle_4( bool& value )
    {
        ImDrawList* draw = ImGui::GetWindowDrawList( );
        const ImVec2 at = ImGui::GetCursorScreenPos( );
        switch_state& state = switch_for( value );
        const bool changed = update_switch( state, value, at + ImVec2{ -4.f, -4.f }, at + ImVec2{ 31.f, 19.f } );
        draw_switch_visual( draw, at, ImVec2{ 27.f, 15.f }, state );
        item( ImVec2{ 27.f, 15.f } );
        return changed;
    }

    bool toggle_5( bool& value )
    {
        ImDrawList* draw = ImGui::GetWindowDrawList( );
        const ImVec2 at = ImGui::GetCursorScreenPos( );
        switch_state& state = switch_for( value );
        const bool changed = update_switch( state, value, at + ImVec2{ -4.f, -4.f }, at + ImVec2{ 31.f, 19.f } );
        draw_switch_visual( draw, at, ImVec2{ 27.f, 15.f }, state );
        item( ImVec2{ 27.f, 15.f } );
        return changed;
    }

    bool toggle_6( bool& value )
    {
        ImDrawList* draw = ImGui::GetWindowDrawList( );
        const ImVec2 at = ImGui::GetCursorScreenPos( );
        switch_state& state = switch_for( value );
        const bool changed = update_switch( state, value, at + ImVec2{ -4.f, -4.f }, at + ImVec2{ 31.f, 19.f } );
        draw_switch_visual( draw, at, ImVec2{ 27.f, 15.f }, state );
        item( ImVec2{ 27.f, 16.f } );
        return changed;
    }

    bool slider( float& value, float min, float max )
    {
        ImDrawList* draw = ImGui::GetWindowDrawList( );
        const ImVec2 at = ImGui::GetCursorScreenPos( );
        slider_state& state = slider_for( value, min, max );
        const float width = row_width( 0.f );
        const bool changed = update_slider( state, value, min, max, at + ImVec2{ 0.f, -7.f }, at + ImVec2{ width, 13.f }, at + ImVec2{ -6.f, -7.f }, at + ImVec2{ width + 6.f, 13.f } );
        add_rounded_rect_filled( draw, at, at + ImVec2{ width, 4.f }, corner_radii{ 2.f }, theme::surface_32 );
        add_rounded_rect_filled( draw, at + ImVec2{ 1.f, 0.44f }, at + ImVec2{ 1.f + ImMax( 0.f, -1.f + width * state.shown ), 6.f }, corner_radii{ 2.f }, mix_color( theme::fill_red_10, theme::fill_red_11, state.hover ) );
        add_ellipse_filled( draw, at + ImVec2{ width - 45.105f, 3.23f }, ImVec2{ 1.895f, 1.23f }, theme::knob );
        add_ellipse_stroke( draw, at + ImVec2{ width - 45.105f, 3.23f }, ImVec2{ 1.395f, 0.73f }, fade( theme::card_border, 0.6f ), 1.f );
        add_rounded_rect_stroke( draw, at + ImVec2{ 0.5f, 0.5f }, at + ImVec2{ width - 0.5f, 3.5f }, corner_radii{ 1.5f }, theme::border_3, 1.f );
        item( ImVec2{ width, 6.f } );
        return changed;
    }

    void draw_card( ImDrawList* draw, ImVec2 at, ImVec2 size, const char*, const char*, float )
    {
        draw_soft_card( draw, at, size, 9.f, true );
    }

    const child_style card{ draw_card, { 0.f, 0.f }, 0.f, 0.f };

    void draw_card_2( ImDrawList* draw, ImVec2 at, ImVec2 size, const char*, const char*, float )
    {
        draw_soft_card( draw, at, size, 9.f, true );
    }

    const child_style card_2{ draw_card_2, { 0.f, 0.f }, 0.f, 0.f };

    void draw_card_3( ImDrawList* draw, ImVec2 at, ImVec2 size, const char*, const char*, float )
    {
        draw_soft_card( draw, at, size );
    }

    const child_style card_3{ draw_card_3, { 0.f, 0.f }, 0.f, 0.f };

    void draw_card_4( ImDrawList* draw, ImVec2 at, ImVec2 size, const char*, const char*, float )
    {
        draw_soft_card( draw, at, size );
    }

    const child_style card_4{ draw_card_4, { 0.f, 0.f }, 0.f, 0.f };

    void draw_card_5( ImDrawList* draw, ImVec2 at, ImVec2 size, const char*, const char*, float )
    {
        draw_soft_card( draw, at, size );
    }

    const child_style card_5{ draw_card_5, { 0.f, 0.f }, 0.f, 0.f };

    void draw_card_6( ImDrawList* draw, ImVec2 at, ImVec2 size, const char*, const char*, float )
    {
        draw_soft_card( draw, at, size );
    }

    const child_style card_6{ draw_card_6, { 0.f, 0.f }, 0.f, 0.f };

    void draw_card_7( ImDrawList* draw, ImVec2 at, ImVec2 size, const char*, const char*, float )
    {
        draw_soft_card( draw, at, size );
    }

    const child_style card_7{ draw_card_7, { 0.f, 0.f }, 0.f, 0.f };

    void draw_card_8( ImDrawList* draw, ImVec2 at, ImVec2 size, const char*, const char*, float )
    {
        if ( !draw || size.x <= 0.f || size.y <= 0.f )
            return;
        draw_soft_card( draw, at, size, 7.64f );
        if ( size.x >= 13.f && size.y >= 15.f )
        {
            const ImVec2 center = at + ImVec2{ 8.f, 8.28f };
            add_ellipse_filled( draw, center + ImVec2{ 0.f, 0.65f }, ImVec2{ 4.5f, 6.f }, fade( theme::accent, 0.12f ) );
            add_ellipse_filled( draw, center, ImVec2{ 4.5f, 6.f }, theme::surface_35 );
            add_ellipse_stroke( draw, center, ImVec2{ 4.f, 5.5f }, fade( theme::border, 0.75f ), 1.f );
        }
    }

    const child_style card_8{ draw_card_8, { 0.f, 0.f }, 0.f, 0.f };

    void draw_card_9( ImDrawList* draw, ImVec2 at, ImVec2 size, const char*, const char*, float )
    {
        draw_soft_card( draw, at, size );
    }

    const child_style card_9{ draw_card_9, { 0.f, 0.f }, 0.f, 0.f };

    void draw_card_10( ImDrawList* draw, ImVec2 at, ImVec2 size, const char*, const char*, float )
    {
        draw_soft_card( draw, at, size );
    }

    const child_style card_10{ draw_card_10, { 0.f, 0.f }, 0.f, 0.f };

    void draw_card_11( ImDrawList* draw, ImVec2 at, ImVec2 size, const char*, const char*, float )
    {
        draw_soft_card( draw, at, size );
    }

    const child_style card_11{ draw_card_11, { 0.f, 0.f }, 0.f, 0.f };
}
