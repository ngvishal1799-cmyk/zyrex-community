#pragma once

#ifndef IMGUI_DEFINE_MATH_OPERATORS
#define IMGUI_DEFINE_MATH_OPERATORS
#endif

#include <imgui.h>

namespace ui
{
    struct text_glyph
    {
        unsigned int codepoint;
        float x;
        float baseline;
    };

    bool load_fonts( );
    void reset_fonts( );
    bool fonts_ready( );

    void draw_glyph_run( ImDrawList* draw, int slot, ImVec2 origin, ImU32 color, const text_glyph* glyphs, int count );

    template < int count >
    void draw_glyph_run( ImDrawList* draw, int slot, ImVec2 origin, ImU32 color, const text_glyph ( &glyphs )[count] )
    {
        draw_glyph_run( draw, slot, origin, color, glyphs, count );
    }

    struct glyph_text
    {
        const text_glyph* glyphs;
        int count;

        template < int length >
        constexpr glyph_text( const text_glyph ( &table )[length] ) : glyphs( table ), count( length ) { }
    };

    inline void draw_glyph_run( ImDrawList* draw, int slot, ImVec2 origin, ImU32 color, glyph_text text )
    {
        draw_glyph_run( draw, slot, origin, color, text.glyphs, text.count );
    }

    enum text_align : int
    {
        align_left,
        align_center,
        align_right
    };

    void draw_text( ImDrawList* draw, int slot, ImVec2 position, ImU32 color, const char* text, int align = align_left );

    void draw_text_box( ImDrawList* draw, int slot, ImVec2 min, ImVec2 max, int horizontal, int vertical, ImU32 color, const char* text );
    void draw_text_line( ImDrawList* draw, int slot, ImVec2 anchor, int align, ImU32 color, const char* text );
    void draw_icon_glyph( ImDrawList* draw, ImVec2 position, ImU32 color, const char* glyph );

    ImFont* slot_font( int slot );
    float slot_font_size( int slot );
    float slot_font_ascent( int slot );

    namespace fonts
    {
        inline constexpr int inter_500_12_5 = 0;
        inline constexpr int inter_500_14_5 = 1;
        inline constexpr int rubik_light_500_11_5 = 2;
        inline constexpr int rubik_light_500_12 = 3;
        inline constexpr int rubik_light_500_12_5 = 4;
        inline constexpr int rubik_light_500_13 = 5;
        inline constexpr int rubik_light_500_14_5 = 6;
        inline constexpr int rubik_light_500_15_5 = 7;
        inline constexpr int rubik_light_600_12_5 = 8;
        inline constexpr int rubik_light_700_12_5 = 9;
        inline constexpr int roboto_500_13_5 = 10;
        inline constexpr int roboto_500_14 = 11;
        inline constexpr int inter_700_12_5 = 12;
        inline constexpr int roboto_600_13_5 = 13;
    }

    namespace icons
    {
        extern const char swords_glyph[];
        extern const char person_outline_rounded_glyph[];
        extern const char skull_line_glyph[];
        extern const char keyboard_line_glyph[];
        extern const char settings_filled_glyph[];
        extern const char circle_dot_glyph[];
        extern const char line_flow_diagonal_up_right_24_regular_glyph[];
    }
}
