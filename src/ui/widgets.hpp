#pragma once

#ifndef IMGUI_DEFINE_MATH_OPERATORS
#define IMGUI_DEFINE_MATH_OPERATORS
#endif

#include <cstddef>

#include <imgui.h>

#include "silkui/runtime.hpp"

namespace ui::widgets
{
    bool input_text( char* value, std::size_t size );
    bool input_text_2( char* value, std::size_t size );
    bool button( const char* label );
    void draw_switch_visual( ImDrawList* draw, ImVec2 at, ImVec2 size, const silkui::switch_state& state );
    bool toggle( bool& value );
    bool toggle_2( bool& value );
    bool checkbox( bool& value );
    bool input_text_3( char* value, std::size_t size, const char* text );
    bool toggle_3( bool& value );
    bool toggle_4( bool& value );
    bool toggle_5( bool& value );
    bool toggle_6( bool& value );
    bool slider( float& value, float min, float max );

    extern const silkui::child_style card;
    extern const silkui::child_style card_2;
    extern const silkui::child_style card_3;
    extern const silkui::child_style card_4;
    extern const silkui::child_style card_5;
    extern const silkui::child_style card_6;
    extern const silkui::child_style card_7;
    extern const silkui::child_style card_8;
    extern const silkui::child_style card_9;
    extern const silkui::child_style card_10;
    extern const silkui::child_style card_11;

    template < std::size_t size >
    bool input_text( char ( &value )[size] )
    {
        return input_text( value, size );
    }

    template < std::size_t size >
    bool input_text_2( char ( &value )[size] )
    {
        return input_text_2( value, size );
    }

    template < std::size_t size >
    bool input_text_3( char ( &value )[size], const char* text )
    {
        return input_text_3( value, size, text );
    }
}
