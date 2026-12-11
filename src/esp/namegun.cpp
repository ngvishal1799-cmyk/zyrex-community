#include "namegun.hpp"

#include <unordered_map>

namespace {
    // Keys are the game ids adjusted with +25000 for negative values, exactly
    // like the original Namegun implementation.
    const std::unordered_map<int, const char*>& Table() {
        static const std::unordered_map<int, const char*> table = {
            // Specials
            { 6016,  "CALL AIRDROP" },
            { 10006, "DROP TRUCK" },
            { 9476,  "Mini Healing Drone" },
            { 9479,  "Mini Healing Drone (1 USE)" },
            { 21001, "Care Pistol" },
            { 21002, "M590" },

            // Rifles
            { 0,   "AK47" },
            { 2,   "M4A1" },
            { 80,  "M4A1-I" },
            { 81,  "M4A1-II" },
            { 82,  "M4A1-III" },
            { 6,   "AK47" },
            { 11,  "M14" },
            { 63,  "M14-I" },
            { 126, "M14-II" },
            { 127, "M14-III" },
            { 12,  "SCAR" },
            { 178, "SCAR-I" },
            { 179, "SCAR-II" },
            { 180, "SCAR-III" },
            { 14,  "GROZA" },
            { 70,  "GROZA-X" },
            { 24,  "FAMAS" },
            { 67,  "FAMAS-I" },
            { 130, "FAMAS-II" },
            { 131, "FAMAS-III" },
            { 28,  "XM8" },
            { 33,  "AN94" },
            { 39,  "Plasma" },
            { 46,  "AUG" },
            { 193, "AUG-I" },
            { 194, "AUG-II" },
            { 195, "AUG-III" },
            { 47,  "PARAFAL" },
            { 57,  "SNIPER" },
            { 73,  "G36-ASSAULT" },
            { 74,  "G36-RANGE" },

            // Marksman rifles
            { 18, "SKS" },
            { 26, "SVD" },
            { 72, "SVD-Y" },
            { 48, "Woodpecker" },
            { 89, "AC80" },

            // Machine guns
            { 19, "M249" },
            { 71, "M249-X" },
            { 30, "M60" },
            { 61, "M60-I" },
            { 122, "M60-II" },
            { 123, "M60-III" },
            { 54, "Kord" },

            // SMG
            { 7,  "UMP" },
            { 8,  "MP5" },
            { 60, "MP5-I" },
            { 120, "MP5-II" },
            { 121, "MP5-III" },
            { 13, "VSS" },
            { 62, "VSS-I" },
            { 124, "VSS-II" },
            { 125, "VSS-III" },
            { 15, "MP40" },
            { 32, "P90" },
            { 35, "CG15" },
            { 43, "THOMPSO" },
            { 49, "Vector" },
            { 69, "DOUBLE-VECTOR" },
            { 88, "MAC10" },
            { 228, "MAC10-I" },
            { 229, "MAC10-II" },
            { 230, "MAC10-III" },
            { 150, "Bisao" },

            // Shotguns
            { 5,  "M1014" },
            { 184, "M1014-I" },
            { 185, "M1014-II" },
            { 186, "M1014-III" },
            { 29, "SPAS12" },
            { 41, "M1887" },
            { 119, "M1887-X" },
            { 50, "MAG-7" },
            { 86, "CARGA EXTRA" },
            { 181, "Trogon-Shotgun" },
            { 182, "Trogon-Grenade" },

            // Snipers
            { 4,  "AWM" },
            { 65, "AWM-Y" },
            { 21, "Kar98K" },
            { 64, "Kar98K-I" },
            { 128, "Kar98K-II" },
            { 129, "Kar98K-III" },
            { 45, "M82B" },
            { 75, "M24" },
            { 78, "FP DE CURA" },
            { 197, "VSK94" },

            // Pistols
            { 3,  "USP" },
            { 56, "USP-2" },
            { 9,  "Desert Eagle" },
            { 10, "G18" },
            { 20, "M1873" },
            { 25, "M500" },
            { 55, "M1917" },
            { 58, "MINI UZI" },
            { 93, "Healing Gun" },

            // Melee
            { 16, "PAN" },
            { 17, "MACHETE" },
            { 27, "Bastao" },
            { 34, "Katana" },
            { 51, "Scythe" },
            { 53, "FF Knife" },
            { 1,  "Fist" },

            // Grenades
            { 601, "Grenade" },
            { 603, "Smoke Grenade" },
            { 1201, "Gel Wall" },
            { 1204, "Gel Wall" },
            { 602, "Flash Grenade" },
            { 608, "Freeze Bomb" },

            // Others
            { 23, "M79" },
            { 36, "RGS-50" },
            { 196, "FGL-24" },
            { 100, "Flamethrower" },
            { 99, "Shield Gun" },
            { 617, "Gel Breaker" },
            { 1401, "Landmines" },
            { 1006, "Mini Drone" },
            { 1015, "Supply Crate" },
        };
        return table;
    }

    // Private-use glyphs of the embedded weapon icon font, exactly the ids and
    // codepoints used by ff-india's Namegun::Init().
    const std::unordered_map<int, const char*>& IconTable() {
        static const std::unordered_map<int, const char*> table = {
            // Specials
            { 21001, "\ue066" }, { 21002, "\ue084" },

            // Rifles
            { 0,   "\ue074" },
            { 2,   "\ue075" },
            { 80,  "\ue075" }, { 81,  "\ue075" }, { 82,  "\ue075" },
            { 6,   "\ue074" },
            { 11,  "\ue079" },
            { 63,  "\ue079" }, { 126, "\ue079" }, { 127, "\ue079" },
            { 12,  "\ue078" },
            { 178, "\ue078" }, { 179, "\ue078" }, { 180, "\ue078" },
            { 14,  "\ue07b" },
            { 70,  "\ue07b" },
            { 24,  "\ue07a" },
            { 67,  "\ue07a" }, { 130, "\ue07a" }, { 131, "\ue07a" },
            { 28,  "\ue077" },
            { 33,  "\ue07d" },
            { 39,  "\ue07c" },
            { 46,  "\ue076" },
            { 193, "\ue076" }, { 194, "\ue076" }, { 195, "\ue076" },
            { 47,  "\ue07f" },
            { 57,  "\ue07e" },
            { 73,  "\ue087" }, { 74,  "\ue087" },

            // Marksman rifles
            { 18, "\ue071" },
            { 26, "\ue070" },
            { 72, "\ue070" },
            { 48, "\ue073" },
            { 89, "\ue072" },

            // Machine guns
            { 19, "\ue06f" },
            { 71, "\ue06f" },
            { 30, "\ue06e" },
            { 61, "\ue06e" }, { 122, "\ue06e" }, { 123, "\ue06e" },

            // SMG
            { 7,  "\ue063" },
            { 8,  "\ue061" },
            { 60, "\ue061" }, { 120, "\ue061" }, { 121, "\ue061" },
            { 13, "\ue065" },
            { 62, "\ue065" }, { 124, "\ue065" }, { 125, "\ue065" },
            { 15, "\ue064" },
            { 32, "\ue069" },
            { 35, "\ue067" },
            { 43, "\ue06b" },
            { 49, "\ue06a" },
            { 69, "\ue088" },
            { 88, "\ue06d" },
            { 228, "\ue06d" }, { 229, "\ue06d" }, { 230, "\ue06d" },
            { 150, "\ue06c" },

            // Shotguns
            { 5,  "\ue059" },
            { 184, "\ue059" }, { 185, "\ue059" }, { 186, "\ue059" },
            { 29, "\ue05a" },
            { 41, "\ue05d" },
            { 119, "\ue05d" },
            { 50, "\ue05b" },
            { 86, "\ue05f" },
            { 181, "\ue05e" }, { 182, "\ue05e" },

            // Snipers
            { 4,  "\ue04f" },
            { 65, "\ue04f" },
            { 21, "\ue050" },
            { 64, "\ue050" }, { 128, "\ue050" }, { 129, "\ue050" },
            { 45, "\ue053" },
            { 75, "\ue054" },
            { 197, "\ue056" },

            // Pistols
            { 3,  "\ue04e" },
            { 56, "\ue060" },
            { 9,  "\ue051" },
            { 10, "\ue052" },
            { 20, "\ue057" },
            { 25, "\ue058" },
            { 55, "\ue05c" },
            { 58, "\ue062" },
            { 93, "\ue066" },

            // Melee
            { 16, "\ue04a" },
            { 17, "\ue04b" },
            { 27, "\ue04c" },
            { 34, "\ue04d" },
            { 51, "\ue04d" },
            { 53, "\ue085" },
            { 1,  "\ue005" },

            // Grenades
            { 601, "\ue080" },
            { 603, "\ue086" },
            { 1201, "\ue081" }, { 1204, "\ue081" },
            { 602, "\ue082" },
            { 608, "\ue083" },

            // Others
            { 100, "\ue068" },
        };
        return table;
    }
} // namespace

std::string Namegun::GetGunName(short gunId) {
    const int adjustedId = (gunId < 0) ? static_cast<int>(gunId) + 25000 : static_cast<int>(gunId);

    const auto& table = Table();
    const auto it = table.find(adjustedId);
    if (it != table.end())
        return it->second;

    return "ID: " + std::to_string(static_cast<int>(gunId));
}

std::string Namegun::GetGunIcon(short gunId) {
    const int adjustedId = (gunId < 0) ? static_cast<int>(gunId) + 25000 : static_cast<int>(gunId);

    const auto& icons = IconTable();
    const auto it = icons.find(adjustedId);
    if (it != icons.end() && it->second && it->second[0] != '\0')
        return it->second;

    return "";
}

std::string Namegun::GetBaseName(const std::string& fullName) {
    const size_t dashPos = fullName.find_last_of('-');
    if (dashPos != std::string::npos) {
        const std::string suffix = fullName.substr(dashPos + 1);
        if (suffix == "I" || suffix == "II" || suffix == "III" ||
            suffix == "X" || suffix == "Y" || suffix == "2") {
            return fullName.substr(0, dashPos);
        }
    }
    return fullName;
}

bool Namegun::HasIcon(short gunId) {
    const int adjustedId = (gunId < 0) ? static_cast<int>(gunId) + 25000 : static_cast<int>(gunId);
    const auto& icons = IconTable();
    const auto it = icons.find(adjustedId);
    return it != icons.end() && it->second && it->second[0] != '\0';
}
