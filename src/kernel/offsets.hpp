#pragma once
// ============================================================================
//  Free Fire / Free Fire MAX offset profiles
//  Ported from D:\ff-india (modules/EspLines/Offsets.hpp + OffsetLoader.hpp)
//  Default profile: 3 = Free Fire MAX (com.dts.freefiremax)
// ============================================================================

#include <cstdint>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

struct VersionOffsetData {
    std::string id;
    std::string name;
    std::string label;
    std::string created;
    std::unordered_map<std::string, std::uintptr_t> values;
    std::unordered_map<std::string, std::uintptr_t> bones;
};

class Offsets {
public:
    // Profile indexes (fixed, same order as the original project).
    static constexpr int kProfilePrimary   = 0; // FF NORMAL (1.130.1)
    static constexpr int kProfileIndia     = 1; // Free Fire India
    static constexpr int kProfileFFMax     = 2; // Free Fire MAX  <-- default
    static constexpr int kDefaultVersionIndex = kProfileFFMax;

    // ── Dynamic version state ─────────────────────────────────────────────
    static inline std::vector<VersionOffsetData> LoadedVersions;
    static inline std::vector<std::string> VersionDisplayNames;
    static inline std::vector<const char*> VersionCStrs;
    static inline int ActiveVersionIndex = kDefaultVersionIndex;
    static inline bool IsOffsetsLoaded = false;
    static inline std::string LastFetchError;
    static inline std::mutex OffsetMutex;

    // ── IL2CPP base (filled after kernel connect) ─────────────────────────
    static inline std::uintptr_t Il2Cpp = 0x0;

    // ── Primary game singleton pointers ───────────────────────────────────
    static inline std::uintptr_t InitBase  = 0xA4632F0;
    static inline std::uintptr_t InitBase2 = 0xA4632F0;
    static inline std::uintptr_t StaticClass = 0x5C;

    // ── Match / game session ──────────────────────────────────────────────
    static inline std::uintptr_t CurrentMatch = 0x50;
    static inline std::uintptr_t MatchStatus = 0x8C;
    static inline std::uintptr_t LocalPlayer = 0x94;
    static inline std::uintptr_t DictionaryEntities = 0x68;

    // ── Player base & data ────────────────────────────────────────────────
    static inline std::uintptr_t Player_IsDead = 0x50;
    static inline std::uintptr_t Player_Name = 0x324;
    static inline std::uintptr_t Player_Data = 0x48;
    static inline std::uintptr_t ShadowState = 0x1A70;
    static inline std::uintptr_t Player_ShadowBase = 0x1A70;
    static inline std::uintptr_t XPose = 0x78;
    static inline std::uintptr_t Player_IsFemale = 0x7D8;
    static inline std::uintptr_t LevelUp = 0x18CC;
    static inline std::uintptr_t m_PlayerID = 0x268;
    static inline std::uintptr_t m_IsLocalPlayer = 0x94;

    // ── Avatar & visibility ───────────────────────────────────────────────
    static inline std::uintptr_t AvatarManager = 0x50C;
    static inline std::uintptr_t Avatar = 0xA8;
    static inline std::uintptr_t Avatar_IsVisible = 0x95;
    static inline std::uintptr_t Avatar_Data = 0x14;
    static inline std::uintptr_t Avatar_Data_IsTeam = 0x59;

    // ── Camera & aim ──────────────────────────────────────────────────────
    static inline std::uintptr_t FollowCamera = 0x49C;
    static inline std::uintptr_t Camera = 0x18;
    static inline std::uintptr_t AimRotation = 0x448;
    static inline std::uintptr_t AuxAimRotation = 0x410;
    static inline std::uintptr_t IsAuxAiming = 0x430;
    static inline std::uintptr_t NeedLerpAuxAiming = 0x432;
    static inline std::uintptr_t MainCameraTransform = 0x290;
    static inline std::uintptr_t Lock2X = 0x46C;
    static inline std::uintptr_t RightcameraOffset = 0x64;
    static inline std::uintptr_t FOVcameraoffset = 0x44;
    static inline std::uintptr_t Backcameraoffset = 0x40;
    static inline std::uintptr_t Upcameraoffset = 0x68;
    static inline std::uintptr_t Phase1CameraEulerAnglesY = 0x48;

    // ── Weapon & shooting ─────────────────────────────────────────────────
    static inline std::uintptr_t Weapon = 0x43C;
    static inline std::uintptr_t WeaponData = 0x58;
    static inline std::uintptr_t WeaponRecoil = 0xC;
    static inline std::uintptr_t WeaponOnHand = 0x54;
    static inline std::uintptr_t Weapon_ItemId = 0x494;
    static inline std::uintptr_t ViewMatrix = 0xE8;
    static inline std::uintptr_t IsClientBot = 0x32C;
    static inline std::uintptr_t ColliderHECFNHJKOMN = 0x4F0;
    static inline std::uintptr_t ColliderINICDNFOFJB = 0x54;
    static inline std::uintptr_t Vida = 0x10;
    static inline std::uintptr_t isFiring = 0x594;
    static inline std::uintptr_t sAim1 = 0x594;
    static inline std::uintptr_t arma = 0x38;
    static inline std::uintptr_t tiro = 0x2C;
    static inline std::uintptr_t telepneu = 0x0;
    static inline std::uintptr_t GhostMode = 0x38;
    static inline std::uintptr_t NoReload = 0xC1;
    static inline std::uintptr_t NoReload2 = 0xC1;
    static inline std::uintptr_t EAimAssistMode = 0x438;
    static inline std::uintptr_t m_AimAssist = 0x438;
    static inline std::uintptr_t m_TargetHeuristic = 0xC;
    static inline std::uintptr_t m_Entity = 0xC;

    // ── Silent aim ────────────────────────────────────────────────────────
    static inline std::uintptr_t SilentLegitIsFiring = 0x594;
    static inline std::uintptr_t SilentLegitWeaponInfo = 0x9D8;
    static inline std::uintptr_t SilentLegitGunTip = 0x38;
    static inline std::uintptr_t SilentLegitBulletHit = 0x2C;

    // ── Force aim offsets ─────────────────────────────────────────────────
    static inline std::uintptr_t LocalPlayerIsFiring = 0x594;
    static inline std::uintptr_t LocalPlayerAttributes = 0x508;
    static inline std::uintptr_t InstantAimRotation = 0x131C;
    static inline std::uintptr_t RotationCallCounter = 0x5A8;
    static inline std::uintptr_t HeadColliderAlt = 0x18;
    static inline std::uintptr_t LockedAimingCollider = 0x54;
    static inline std::uintptr_t sAim2 = 0x9D8;
    static inline std::uintptr_t sAim3 = 0x38;
    static inline std::uintptr_t sAim4 = 0x2C;
    static inline std::uintptr_t FireIntervalScaleTwo = 0x18C;
    static inline std::uintptr_t Player_SecondaryWeapon = 0x3F8;
    static inline std::uintptr_t Weapon_IsSighting = 0x5CC;

    // ── Loot ESP offsets ──────────────────────────────────────────────────
    static inline std::uintptr_t LevelObjectManager = 0x60;
    static inline std::uintptr_t LevelObjectManagerAlt = 0x64;
    static inline std::uintptr_t LootTransformComponent = 0x3C;
    static inline std::uintptr_t LootPickupList = 0xDC;
    static inline std::uintptr_t LootPickupListAlt = 0xC4;
    static inline std::uintptr_t LPEIEILIKGC = 0x540;
    static inline std::uintptr_t PlayerAttributes = 0x508;
    static inline std::uintptr_t GameTimer = 0x10;
    static inline std::uintptr_t FixedDeltaTime = 0x24;
    static inline std::uintptr_t GameVariables = 0xB0;
    static inline std::uintptr_t CurrentObserver = 0xB4;
    static inline std::uintptr_t ObserverPlayer = 0x28;

    // ── GameVarDef (back jump / falling flags) ────────────────────────────
    // GameVarDefTypeInfo is an absolute il2cpp slot that holds the class
    // TypeInfo. 0 = let the worker scan for it at runtime.
    static inline std::uintptr_t GameVarDefTypeInfo = 0xA66541C;
    static inline std::uintptr_t EnableAccelerationOnFalling = 0x291B;
    static inline std::uintptr_t EnableLowFallingSwapWeapon = 0x2C65;
    static inline std::uintptr_t GameVarRotSensMin = 0xFD4;
    static inline std::uintptr_t GameVarRotSensMax = 0xFD8;
    static inline std::uintptr_t GameVarAimRotSensMin = 0xFDC;
    static inline std::uintptr_t GameVarAimRotSensMax = 0xFE0;

    // ── Skin / cloth changer ──────────────────────────────────────────────
    static inline std::uintptr_t WeaponSkinMap = 0x18D8;
    static inline std::uintptr_t WardrobeClass = 0xA987F88;
    static inline std::uintptr_t WardrobeClass2 = 0xA987C68;

    // ── Bone transforms ───────────────────────────────────────────────────
    class Bones {
    public:
        static inline std::uintptr_t Head = 0x4A4;
        static inline std::uintptr_t RightEye = 0x4B0;
        static inline std::uintptr_t Root = 0x4B8;
        static inline std::uintptr_t RootBone = 0x4BC;
        static inline std::uintptr_t Hip = 0x4A8;
        static inline std::uintptr_t Spine = 0x4AC;
        static inline std::uintptr_t Neck = 0x4AC;
        static inline std::uintptr_t Groin = 0x4B4;
        static inline std::uintptr_t LeftAnkle = 0x4C0;
        static inline std::uintptr_t RightAnkle = 0x4C4;
        static inline std::uintptr_t LeftFoot = 0x4C8;
        static inline std::uintptr_t RightFoot = 0x4CC;
        static inline std::uintptr_t LeftShoulder = 0x4D8;
        static inline std::uintptr_t RightShoulder = 0x4DC;
        static inline std::uintptr_t LeftHand = 0x4D0;
        static inline std::uintptr_t RightHand = 0x4A0;
        static inline std::uintptr_t LeftElbow = 0x4EC;
        static inline std::uintptr_t RightElbow = 0x4E8;
        static inline std::uintptr_t LeftWrist = 0x4E4;
        static inline std::uintptr_t RightWrist = 0x4E0;
        static inline std::uintptr_t LeftWristJoint = LeftWrist;
        static inline std::uintptr_t HeadCollider = 0x4F0;
        static inline std::uintptr_t Breast = 0x4B0;
        static inline std::uintptr_t m_SpineBone = 0x600;
        static inline std::uintptr_t m_ShoulderBone = 0x604;
        static inline std::uintptr_t m_RightLegBone = 0x608;
        static inline std::uintptr_t m_HeadBone = 0x60C;
        static inline std::uintptr_t m_HipsBone = 0x67C;
        static inline std::uintptr_t m_BoneLeftWeapon = 0x614;
    };

    // Populate the embedded profiles exactly once (thread-safe).
    static bool BuildProfiles() {
        {
            std::lock_guard<std::mutex> lock(OffsetMutex);
            if (IsOffsetsLoaded)
                return true;

            LoadedVersions.clear();
        VersionDisplayNames.clear();
        VersionCStrs.clear();

        VersionOffsetData base;
        base.id = "com.dts.freefireth"; // Free Fire (normal)
        base.name = "FF NORMAL";
        base.label = "FF NORMAL";
        base.created = "2026-08-24";
        base.values = {
            {"Il2Cpp", 0x0},
            {"InitBase", 0xA33ED84},
            {"InitBase2", 0xA33ED84},
            {"StaticClass", 0x5C},
            {"CurrentMatch", 0x50},
            {"MatchStatus", 0x8C},
            {"LocalPlayer", 0x94},
            {"DictionaryEntities", 0x68},
            {"Player_IsDead", 0x50},
            {"Player_Name", 0x31C},
            {"Player_Data", 0x48},
            {"ShadowState", 0x1A60},
            {"Player_ShadowBase", 0x1A60},
            {"XPose", 0x78},
            {"Player_IsFemale", 0x7D8},
            {"LevelUp", 0x18CC},
            {"m_PlayerID", 0x268},
            {"m_IsLocalPlayer", 0x94},
            {"AvatarManager", 0x504},
            {"Avatar", 0xA8},
            {"Avatar_IsVisible", 0x95},
            {"Avatar_Data", 0x14},
            {"Avatar_Data_IsTeam", 0x59},
            {"FollowCamera", 0x494},
            {"Camera", 0x18},
            {"AimRotation", 0x440},
            {"AuxAimRotation", 0x410},
            {"IsAuxAiming", 0x430},
            {"NeedLerpAuxAiming", 0x432},
            {"MainCameraTransform", 0x28C},
            {"Lock2X", 0x46C},
            {"RightcameraOffset", 0x64},
            {"FOVcameraoffset", 0x44},
            {"Backcameraoffset", 0x40},
            {"Upcameraoffset", 0x68},
            {"Phase1CameraEulerAnglesY", 0x48},
            {"Weapon", 0x434},
            {"WeaponData", 0x58},
            {"WeaponRecoil", 0xC},
            {"WeaponOnHand", 0x54},
            {"Weapon_ItemId", 0x494},
            {"ViewMatrix", 0xE8},
            {"IsClientBot", 0x324},
            {"ColliderHECFNHJKOMN", 0x4E8},
            {"ColliderINICDNFOFJB", 0x54},
            {"Vida", 0x10},
            {"isFiring", 0x58C},
            {"sAim1", 0x58C},
            {"arma", 0x38},
            {"tiro", 0x2C},
            {"telepneu", 0x0},
            {"GhostMode", 0x38},
            {"NoReload", 0xC1},
            {"NoReload2", 0xC1},
            {"EAimAssistMode", 0x438},
            {"m_AimAssist", 0x438},
            {"m_TargetHeuristic", 0xC},
            {"m_Entity", 0xC},
            {"SilentLegitIsFiring", 0x58C},
            {"SilentLegitWeaponInfo", 0x9D0},
            {"SilentLegitGunTip", 0x38},
            {"SilentLegitBulletHit", 0x2C},
            {"LocalPlayerIsFiring", 0x58C},
            {"LocalPlayerAttributes", 0x500},
            {"InstantAimRotation", 0x131C},
            {"RotationCallCounter", 0x5A8},
            {"HeadColliderAlt", 0x18},
            {"LockedAimingCollider", 0x54},
            {"sAim2", 0x9D0},
            {"sAim3", 0x38},
            {"sAim4", 0x2C},
            {"FireIntervalScaleTwo", 0x18C},
            {"Player_SecondaryWeapon", 0x3F8},
            {"Weapon_IsSighting", 0x5CC},
            {"LevelObjectManager", 0x60},
            {"LevelObjectManagerAlt", 0x64},
            {"LootPickupList", 0xDC},
            {"LootPickupListAlt", 0xC4},
            {"LootTransformComponent", 0x3C},
            {"LPEIEILIKGC", 0x540},
            {"PlayerAttributes", 0x500},
            {"GameTimer", 0x10},
            {"FixedDeltaTime", 0x24},
            {"GameVariables", 0xB0},
            {"CurrentObserver", 0xB4},
            {"ObserverPlayer", 0x28},
            {"GameVarDefTypeInfo", 0x0},
            {"EnableAccelerationOnFalling", 0x28F3},
            {"EnableLowFallingSwapWeapon", 0x2C3D},
            {"GameVarRotSensMin", 0xF0C},
            {"GameVarRotSensMax", 0xF10},
            {"GameVarAimRotSensMin", 0xF14},
            {"GameVarAimRotSensMax", 0xF18},
            {"WeaponSkinMap", 0x18D8},
            {"WardrobeClass", 0xA987F88},
            {"WardrobeClass2", 0xA987C68}
        };
        base.bones = {
            {"Head", 0x49C}, {"Spine", 0x4A4}, {"Neck", 0x4A4}, {"Breast", 0x4A8},
            {"RightShoulder", 0x4D4}, {"LeftShoulder", 0x4D0},
            {"RightElbow", 0x4E0}, {"LeftElbow", 0x4E4},
            {"RightWrist", 0x4D8}, {"LeftWrist", 0x4DC},
            {"RightHand", 0x498}, {"LeftHand", 0x4C8},
            {"Hip", 0x4A0}, {"Groin", 0x4AC},
            {"RightAnkle", 0x4BC}, {"LeftAnkle", 0x4B8},
            {"RightFoot", 0x4C4}, {"LeftFoot", 0x4C0},
            {"Root", 0x4B0}, {"RootBone", 0x4B0},
            {"HeadCollider", 0x4E8},
            {"m_SpineBone", 0x600}, {"m_ShoulderBone", 0x604},
            {"m_RightLegBone", 0x608}, {"m_HeadBone", 0x60C},
            {"m_HipsBone", 0x67C}, {"m_BoneLeftWeapon", 0x614}
        };
        LoadedVersions.push_back(base);

        VersionOffsetData india;
        india.id = "com.garena.game.ffi";
        india.name = "Free Fire India";
        india.label = "India";
        india.created = "2026-10-28";
        india.values = base.values;
        india.values["InitBase"] = 0xA33ED84;
        india.values["InitBase2"] = 0xA33ED84;
        india.bones = base.bones;
        LoadedVersions.push_back(india);

        VersionOffsetData ffmax;
        ffmax.id = "com.dts.freefiremax";
        ffmax.name = "Free Fire MAX";
        ffmax.label = "FF MAX";
        ffmax.created = "2026-11-10";
        ffmax.values = base.values;
        ffmax.values["InitBase"] = 0xA4632F0;
        ffmax.values["InitBase2"] = 0xA4632F0;
        ffmax.values["Player_Name"] = 0x324;
        ffmax.values["Player_ShadowBase"] = 0x1A70;
        ffmax.values["ShadowState"] = 0x1A70;
        ffmax.values["AvatarManager"] = 0x50C;
        ffmax.values["FollowCamera"] = 0x49C;
        ffmax.values["AimRotation"] = 0x448;
        ffmax.values["MainCameraTransform"] = 0x290;
        ffmax.values["Weapon"] = 0x43C;
        ffmax.values["LocalPlayerAttributes"] = 0x508;
        ffmax.values["PlayerAttributes"] = 0x508;
        ffmax.values["IsClientBot"] = 0x32C;
        ffmax.values["isFiring"] = 0x594;
        ffmax.values["LocalPlayerIsFiring"] = 0x594;
        ffmax.values["sAim1"] = 0x594;
        ffmax.values["sAim2"] = 0x9D8;
        ffmax.values["SilentLegitIsFiring"] = 0x594;
        ffmax.values["SilentLegitWeaponInfo"] = 0x9D8;
        ffmax.values["ColliderHECFNHJKOMN"] = 0x4F0;

        // GameVarDef (back jump) - Free Fire MAX v7a dump / SILK fingerprints.
        ffmax.values["GameVarDefTypeInfo"] = 0xA66541C;
        ffmax.values["EnableAccelerationOnFalling"] = 0x291B;
        ffmax.values["EnableLowFallingSwapWeapon"] = 0x2C65;
        ffmax.values["GameVarRotSensMin"] = 0xFD4;
        ffmax.values["GameVarRotSensMax"] = 0xFD8;
        ffmax.values["GameVarAimRotSensMin"] = 0xFDC;
        ffmax.values["GameVarAimRotSensMax"] = 0xFE0;

        ffmax.bones = base.bones;
        ffmax.bones["Head"] = 0x4A4;
        ffmax.bones["Neck"] = 0x4AC;
        ffmax.bones["Spine"] = 0x4AC;
        ffmax.bones["RightEye"] = 0x4B0;
        ffmax.bones["RightShoulder"] = 0x4DC;
        ffmax.bones["LeftShoulder"] = 0x4D8;
        ffmax.bones["RightElbow"] = 0x4E8;
        ffmax.bones["LeftElbow"] = 0x4EC;
        ffmax.bones["RightWrist"] = 0x4E0;
        ffmax.bones["LeftWrist"] = 0x4E4;
        ffmax.bones["RightHand"] = 0x4A0;
        ffmax.bones["LeftHand"] = 0x4D0;
        ffmax.bones["Hip"] = 0x4A8;
        ffmax.bones["Groin"] = 0x4B4;
        ffmax.bones["RightAnkle"] = 0x4C4;
        ffmax.bones["LeftAnkle"] = 0x4C0;
        ffmax.bones["RightFoot"] = 0x4CC;
        ffmax.bones["LeftFoot"] = 0x4C8;
        ffmax.bones["Root"] = 0x4B8;
        ffmax.bones["RootBone"] = 0x4BC;
        ffmax.bones["HeadCollider"] = 0x4F0;
        LoadedVersions.push_back(ffmax);

        VersionDisplayNames.push_back("FF NORMAL");
        VersionDisplayNames.push_back(india.name);
        VersionDisplayNames.push_back(ffmax.name);

        for (const auto& str : VersionDisplayNames) {
            VersionCStrs.push_back(str.c_str());
        }

        IsOffsetsLoaded = true;
        LastFetchError.clear();
        }

        // Default = Free Fire MAX.
        ApplyProfile(kDefaultVersionIndex);
        return true;
    }

    static bool LoadFF_x32(int versionIndex = kDefaultVersionIndex) {
        if (!IsOffsetsLoaded)
            BuildProfiles();
        return ApplyProfile(versionIndex);
    }

    static int GetVersionCount() {
        if (!IsOffsetsLoaded)
            BuildProfiles();
        return static_cast<int>(LoadedVersions.size());
    }

    static const char** GetVersionComboNames() {
        if (!IsOffsetsLoaded)
            BuildProfiles();
        return VersionCStrs.empty() ? nullptr : VersionCStrs.data();
    }

    // Android package that the kernel bridge must attach to.
    static const char* GetPackageForVersion(int versionIndex) {
        if (!IsOffsetsLoaded)
            BuildProfiles();
        if (versionIndex >= 0 && versionIndex < static_cast<int>(LoadedVersions.size())) {
            const std::string& id = LoadedVersions[versionIndex].id;
            if (id.rfind("com.", 0) == 0)
                return id.c_str();
        }
        return "com.dts.freefiremax";
    }

    static const char* GetDisplayName(int versionIndex) {
        if (!IsOffsetsLoaded)
            BuildProfiles();
        if (versionIndex >= 0 && versionIndex < static_cast<int>(VersionDisplayNames.size()))
            return VersionDisplayNames[versionIndex].c_str();
        return "Free Fire MAX (FF MAX)";
    }

private:
    static bool ApplyProfile(int versionIndex) {
        std::lock_guard<std::mutex> lock(OffsetMutex);
        if (LoadedVersions.empty())
            return false;

        if (versionIndex < 0 || versionIndex >= static_cast<int>(LoadedVersions.size()))
            versionIndex = kDefaultVersionIndex;

        ActiveVersionIndex = versionIndex;
        const auto& m = LoadedVersions[versionIndex].values;
        const auto& b = LoadedVersions[versionIndex].bones;

        auto getVal = [&](const char* key, std::uintptr_t def) -> std::uintptr_t {
            auto it = m.find(key);
            return (it != m.end()) ? it->second : def;
        };
        auto getBone = [&](const char* key, std::uintptr_t def) -> std::uintptr_t {
            auto it = b.find(key);
            return (it != b.end()) ? it->second : def;
        };

        Il2Cpp = getVal("Il2Cpp", 0x0);

        InitBase  = getVal("InitBase", 0xA4632F0);
        InitBase2 = getVal("InitBase2", 0xA4632F0);
        StaticClass = getVal("StaticClass", 0x5C);

        CurrentMatch       = getVal("CurrentMatch", 0x50);
        MatchStatus        = getVal("MatchStatus", 0x8C);
        LocalPlayer        = getVal("LocalPlayer", 0x94);
        DictionaryEntities = getVal("DictionaryEntities", 0x68);

        Player_IsDead     = getVal("Player_IsDead", 0x50);
        Player_Name       = getVal("Player_Name", 0x324);
        Player_Data       = getVal("Player_Data", 0x48);
        ShadowState       = getVal("ShadowState", 0x1A70);
        Player_ShadowBase = getVal("Player_ShadowBase", 0x1A70);
        XPose             = getVal("XPose", 0x78);
        Player_IsFemale   = getVal("Player_IsFemale", 0x7D8);
        LevelUp           = getVal("LevelUp", 0x18CC);
        m_PlayerID        = getVal("m_PlayerID", 0x268);
        m_IsLocalPlayer   = getVal("m_IsLocalPlayer", 0x94);

        AvatarManager      = getVal("AvatarManager", 0x50C);
        Avatar             = getVal("Avatar", 0xA8);
        Avatar_IsVisible   = getVal("Avatar_IsVisible", 0x95);
        Avatar_Data        = getVal("Avatar_Data", 0x14);
        Avatar_Data_IsTeam = getVal("Avatar_Data_IsTeam", 0x59);

        FollowCamera        = getVal("FollowCamera", 0x49C);
        Camera              = getVal("Camera", 0x18);
        AimRotation         = getVal("AimRotation", 0x448);
        AuxAimRotation      = getVal("AuxAimRotation", 0x410);
        IsAuxAiming         = getVal("IsAuxAiming", 0x430);
        NeedLerpAuxAiming   = getVal("NeedLerpAuxAiming", 0x432);
        MainCameraTransform = getVal("MainCameraTransform", 0x290);
        Lock2X              = getVal("Lock2X", 0x46C);
        RightcameraOffset         = getVal("RightcameraOffset", 0x64);
        FOVcameraoffset           = getVal("FOVcameraoffset", 0x44);
        Backcameraoffset          = getVal("Backcameraoffset", 0x40);
        Upcameraoffset            = getVal("Upcameraoffset", 0x68);
        Phase1CameraEulerAnglesY  = getVal("Phase1CameraEulerAnglesY", 0x48);

        Weapon              = getVal("Weapon", 0x43C);
        WeaponData          = getVal("WeaponData", 0x58);
        WeaponRecoil        = getVal("WeaponRecoil", 0xC);
        WeaponOnHand        = getVal("WeaponOnHand", 0x54);
        Weapon_ItemId       = getVal("Weapon_ItemId", 0x494);
        ViewMatrix          = getVal("ViewMatrix", 0xE8);
        IsClientBot         = getVal("IsClientBot", 0x32C);
        ColliderHECFNHJKOMN = getVal("ColliderHECFNHJKOMN", 0x4F0);
        ColliderINICDNFOFJB = getVal("ColliderINICDNFOFJB", 0x54);
        Vida                = getVal("Vida", 0x10);
        isFiring            = getVal("isFiring", 0x594);
        sAim1               = getVal("sAim1", 0x594);
        arma               = getVal("arma", 0x38);
        tiro               = getVal("tiro", 0x2C);
        telepneu            = getVal("telepneu", 0x0);
        GhostMode          = getVal("GhostMode", 0x38);
        NoReload           = getVal("NoReload", 0xC1);
        NoReload2          = getVal("NoReload2", 0xC1);
        EAimAssistMode     = getVal("EAimAssistMode", 0x438);
        m_AimAssist        = getVal("m_AimAssist", 0x438);
        m_TargetHeuristic  = getVal("m_TargetHeuristic", 0xC);
        m_Entity           = getVal("m_Entity", 0xC);

        LocalPlayerIsFiring    = getVal("LocalPlayerIsFiring", 0x594);
        LocalPlayerAttributes  = getVal("LocalPlayerAttributes", 0x508);
        InstantAimRotation     = getVal("InstantAimRotation", 0x131C);
        RotationCallCounter    = getVal("RotationCallCounter", 0x5A8);
        HeadColliderAlt        = getVal("HeadColliderAlt", 0x18);
        LockedAimingCollider   = getVal("LockedAimingCollider", 0x54);
        sAim2                  = getVal("sAim2", 0x9D8);
        sAim3                  = getVal("sAim3", 0x38);
        sAim4                  = getVal("sAim4", 0x2C);
        SilentLegitIsFiring    = getVal("SilentLegitIsFiring", isFiring);
        SilentLegitWeaponInfo  = getVal("SilentLegitWeaponInfo", sAim2);
        SilentLegitGunTip      = getVal("SilentLegitGunTip", 0x38);
        SilentLegitBulletHit   = getVal("SilentLegitBulletHit", 0x2C);
        FireIntervalScaleTwo   = getVal("FireIntervalScaleTwo", 0x18C);
        Player_SecondaryWeapon = getVal("Player_SecondaryWeapon", 0x3F8);
        Weapon_IsSighting      = getVal("Weapon_IsSighting", 0x5CC);

        LevelObjectManager     = getVal("LevelObjectManager", 0x60);
        LevelObjectManagerAlt  = getVal("LevelObjectManagerAlt", 0x64);
        LootPickupList         = getVal("LootPickupList", 0xDC);
        LootPickupListAlt      = getVal("LootPickupListAlt", 0xC4);
        LootTransformComponent = getVal("LootTransformComponent", 0x3C);
        LPEIEILIKGC            = getVal("LPEIEILIKGC", 0x540);
        PlayerAttributes       = getVal("PlayerAttributes", 0x508);
        GameTimer              = getVal("GameTimer", 0x10);
        FixedDeltaTime         = getVal("FixedDeltaTime", 0x24);
        GameVariables          = getVal("GameVariables", 0xB0);
        CurrentObserver        = getVal("CurrentObserver", 0xB4);
        ObserverPlayer         = getVal("ObserverPlayer", 0x28);

        GameVarDefTypeInfo        = getVal("GameVarDefTypeInfo", 0xA66541C);
        EnableAccelerationOnFalling = getVal("EnableAccelerationOnFalling", 0x291B);
        EnableLowFallingSwapWeapon  = getVal("EnableLowFallingSwapWeapon", 0x2C65);
        GameVarRotSensMin           = getVal("GameVarRotSensMin", 0xFD4);
        GameVarRotSensMax           = getVal("GameVarRotSensMax", 0xFD8);
        GameVarAimRotSensMin        = getVal("GameVarAimRotSensMin", 0xFDC);
        GameVarAimRotSensMax        = getVal("GameVarAimRotSensMax", 0xFE0);

        WeaponSkinMap  = getVal("WeaponSkinMap", 0x18D8);
        WardrobeClass  = getVal("WardrobeClass", 0xA987F88);
        WardrobeClass2 = getVal("WardrobeClass2", 0xA987C68);

        Bones::Head          = getBone("Head", 0x4A4);
        Bones::RightEye      = getBone("RightEye", 0x4B0);
        Bones::Spine         = getBone("Spine", 0x4AC);
        Bones::Neck          = getBone("Neck", 0x4AC);
        Bones::Breast        = getBone("Breast", 0x4B0);
        Bones::RightShoulder = getBone("RightShoulder", 0x4DC);
        Bones::LeftShoulder  = getBone("LeftShoulder", 0x4D8);
        Bones::RightElbow    = getBone("RightElbow", 0x4E8);
        Bones::LeftElbow     = getBone("LeftElbow", 0x4EC);
        Bones::RightWrist    = getBone("RightWrist", 0x4E0);
        Bones::LeftWrist     = getBone("LeftWrist", 0x4E4);
        Bones::RightHand     = getBone("RightHand", 0x4A0);
        Bones::LeftHand      = getBone("LeftHand", 0x4D0);
        Bones::Hip           = getBone("Hip", 0x4A8);
        Bones::Groin         = getBone("Groin", 0x4B4);
        Bones::RightAnkle    = getBone("RightAnkle", 0x4C4);
        Bones::LeftAnkle     = getBone("LeftAnkle", 0x4C0);
        Bones::RightFoot     = getBone("RightFoot", 0x4CC);
        Bones::LeftFoot      = getBone("LeftFoot", 0x4C8);
        Bones::Root          = getBone("Root", 0x4B8);
        Bones::RootBone      = getBone("RootBone", 0x4BC);
        Bones::HeadCollider  = getBone("HeadCollider", 0x4F0);
        Bones::m_SpineBone      = getBone("m_SpineBone", 0x600);
        Bones::m_ShoulderBone   = getBone("m_ShoulderBone", 0x604);
        Bones::m_RightLegBone   = getBone("m_RightLegBone", 0x608);
        Bones::m_HeadBone       = getBone("m_HeadBone", 0x60C);
        Bones::m_HipsBone       = getBone("m_HipsBone", 0x67C);
        Bones::m_BoneLeftWeapon = getBone("m_BoneLeftWeapon", 0x614);

        return true;
    }
};
