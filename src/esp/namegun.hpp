#pragma once
// ============================================================================
//  Weapon id -> name / icon table (ported from D:\ff-india
//  modules/EspLines/Visuals/Namegun). Icons are private-use glyphs from the
//  embedded weapon icon font (src/esp/icon_weapon.h) in the 0xE000..0xE204
//  range, drawn with a dedicated 40px ImFont.
// ============================================================================

#include <string>

class Namegun {
public:
    static std::string GetGunName(short gunId);
    static std::string GetGunIcon(short gunId);
    static std::string GetBaseName(const std::string& fullName);
    static bool HasIcon(short gunId);
};
