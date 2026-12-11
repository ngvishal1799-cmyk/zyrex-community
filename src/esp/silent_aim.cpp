#include "silent_aim.h"

#include "esp_data.h"
#include "esp_settings.h"
#include "../config.h"
#include "../kernel/kernel_bridge.hpp"
#include "../kernel/offsets.hpp"
#include "../overlay.h"

#include <Windows.h>
#include <timeapi.h>

#include <algorithm>
#include <atomic>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <random>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

// ============================================================================
//  Combat worker (FF MAX offset profile)
//
//   * Silent aim  - while the local player is firing, the bullet hit vector is
//                   rewritten to the target bone (reference SilentAim.cpp
//                   method). The camera / aim rotation is never touched, so the
//                   view does not snap - that is what makes it silent.
//   * External Collider - Hip bone pointer swapped with the head bone pointer.
//   * No recoil   - weaponData + WeaponRecoil = 0.
//   * Fast reload - weaponData + NoReload = 1.
//   * Speed boost - currentGame + GameTimer -> FixedDeltaTime scaled 1x-5x.
//
//  All offsets come from Offsets:: which is initialised with the Free Fire MAX
//  profile (LoadFF_x32(kProfileFFMax)) on startup.
// ============================================================================

namespace SilentAim {
namespace {

    std::atomic<bool> s_running{ false };
    std::atomic<int>  s_debug{ 0 };
    std::atomic<bool> s_speed_dirty{ false }; // a speed multiplier is still written
    std::thread       s_thread;

    // Last delta time written by the speed boost (worker thread only). Used so a
    // multiplier change can be applied without re-writing every single tick.
    float s_speed_written = 0.0f;

    // X86 movement state (worker thread only). Mirrors the C# X86Movement class:
    // a smooth internal orientation is slerped towards the wanted yaw and then
    // written to visualState + 0x70.
    std::uint32_t s_visual_state = 0;
    std::uint32_t s_visual_player = 0;
    ULONGLONG     s_visual_at = 0;

    // Pointer chain constants from the C# GetVisualState() implementation.
    constexpr std::uint32_t kVisualLink1  = 0x8;
    constexpr std::uint32_t kVisualLink2  = 0x8;
    constexpr std::uint32_t kVisualLink3  = 0x20;
    constexpr std::uint32_t kVisualRotate = 0x70;

    constexpr int kAimDistance = 150; // metres, same as the reference

    struct Quat {
        float X = 0.0f, Y = 0.0f, Z = 0.0f, W = 1.0f;
    };

    // Smooth X86 movement rotation (worker thread only).
    Quat s_move_rot{};
    bool s_move_active = false;

    // ── Vector / quaternion helpers (reference AimB.hpp + Quaternion.hpp) ──
    float Dot(const EspData::Vec3& a, const EspData::Vec3& b) {
        return a.X * b.X + a.Y * b.Y + a.Z * b.Z;
    }

    float SqrMagnitude(const EspData::Vec3& v) {
        return Dot(v, v);
    }

    EspData::Vec3 Normalized(const EspData::Vec3& v) {
        const float mag = std::sqrt(SqrMagnitude(v));
        if (mag == 0.0f)
            return EspData::Vec3{};
        return EspData::Vec3{ v.X / mag, v.Y / mag, v.Z / mag };
    }

    Quat NormalizedQuat(const Quat& q) {
        const float norm = std::sqrt(q.X * q.X + q.Y * q.Y + q.Z * q.Z + q.W * q.W);
        if (norm == 0.0f)
            return Quat{};
        return Quat{ q.X / norm, q.Y / norm, q.Z / norm, q.W / norm };
    }

    // Quaternion.Slerp from System.Numerics (shortest path, then normalise).
    Quat Slerp(const Quat& a, const Quat& b, float t) {
        float cosom = a.X * b.X + a.Y * b.Y + a.Z * b.Z + a.W * b.W;

        Quat end = b;
        if (cosom < 0.0f) {
            cosom = -cosom;
            end = Quat{ -b.X, -b.Y, -b.Z, -b.W };
        }

        float scale0 = 0.0f;
        float scale1 = 0.0f;
        if (1.0f - cosom > 0.00001f) {
            cosom = std::clamp(cosom, -1.0f, 1.0f);
            const float omega = std::acos(cosom);
            const float sinom = std::sin(omega);
            scale0 = std::sin((1.0f - t) * omega) / sinom;
            scale1 = std::sin(t * omega) / sinom;
        } else {
            scale0 = 1.0f - t;
            scale1 = t;
        }

        return NormalizedQuat(Quat{
            scale0 * a.X + scale1 * end.X,
            scale0 * a.Y + scale1 * end.Y,
            scale0 * a.Z + scale1 * end.Z,
            scale0 * a.W + scale1 * end.W
        });
    }

    // ── Keybinds (Widgets::Toggle popup indices) ──────────────────────────
    int KeyToVk(int index) {
        switch (index) {
        case 1:  return VK_XBUTTON1; // MOUSE4
        case 2:  return VK_XBUTTON2; // MOUSE5
        case 3:  return VK_MENU;     // ALT
        case 4:  return VK_SHIFT;    // SHIFT
        case 5:  return VK_CAPITAL;  // CAPS
        case 6:  return 'F';         // F
        default: return 0;           // None -> always active
        }
    }

    bool KeyHeld(int index) {
        const int vk = KeyToVk(index);
        if (vk == 0)
            return true;
        return (GetAsyncKeyState(vk) & 0x8000) != 0;
    }

    // ── Target helpers ────────────────────────────────────────────────────
    EspData::Vec3 Lerp(const EspData::Vec3& a, const EspData::Vec3& b, float t) {
        return EspData::Vec3{
            a.X + (b.X - a.X) * t,
            a.Y + (b.Y - a.Y) * t,
            a.Z + (b.Z - a.Z) * t
        };
    }

    // Bone selector from the first tab. Head is used when nothing is picked.
    EspData::Vec3 AimPointFrom(const EspData::Vec3& head, const EspData::Vec3& root) {
        const bool any_selected = g_Config.bone_head || g_Config.bone_neck ||
                                  g_Config.bone_chest || g_Config.bone_pelvis ||
                                  g_Config.bone_arms || g_Config.bone_legs;

        if (any_selected && !g_Config.bone_head && !head.IsZero() && !root.IsZero()) {
            if (g_Config.bone_neck)   return Lerp(root, head, 0.85f);
            if (g_Config.bone_chest)  return Lerp(root, head, 0.62f);
            if (g_Config.bone_pelvis) return Lerp(root, head, 0.45f);
            return Lerp(root, head, 0.62f); // arms / legs -> chest
        }

        // Nothing selected (default) or Head ticked -> head bone.
        if (!head.IsZero())
            return head;
        return root;
    }

    EspData::Vec3 AimPoint(const EspData::Player& p) {
        return AimPointFrom(p.head, p.root);
    }

    bool IsValidTarget(const EspData::Player& p) {
        if (!p.is_known || p.is_dead)
            return false;
        if (g_Esp.ignore_bots && p.is_bot)
            return false;
        if (p.distance > kAimDistance)
            return false;
        return !AimPoint(p).IsZero();
    }

    // Closest target to the crosshair inside the Aim Fov circle.
    const EspData::Player* FindTarget(const EspData::Snapshot& snap, int width, int height) {
        if (!snap.has_view || width <= 0 || height <= 0)
            return nullptr;

        const float cx = static_cast<float>(width) * 0.5f;
        const float cy = static_cast<float>(height) * 0.5f;

        // "Aim Fov" slider is always respected (silent aim must never redirect a
        // shot to a random player standing somewhere else on the screen). The
        // General-tab toggle only shows/hides the ring.
        float fov = g_Config.aim_fov;
        if (fov < 10.0f)
            fov = 10.0f;
        const float fov2 = fov * fov;

        const EspData::Player* best = nullptr;
        float best_dist2 = fov2;

        for (const EspData::Player& p : snap.players) {
            if (!IsValidTarget(p))
                continue;

            float sx = 0.0f, sy = 0.0f;
            if (!EspData::WorldToScreen(snap.view, AimPoint(p), width, height, sx, sy))
                continue;
            if (sx < 1.0f || sy < 1.0f || sx > static_cast<float>(width) ||
                sy > static_cast<float>(height))
                continue;

            const float dx = sx - cx;
            const float dy = sy - cy;
            const float d2 = dx * dx + dy * dy;
            if (d2 < best_dist2) {
                best_dist2 = d2;
                best = &p;
            }
        }

        return best;
    }

    // ── Feature implementations ───────────────────────────────────────────
    bool IsFiring(std::uint32_t local_player) {
        bool firing = false;
        return Kernel::Read(static_cast<std::uint64_t>(local_player) +
                                Offsets::SilentLegitIsFiring, firing) && firing;
    }

    bool GetWeaponData(std::uint32_t local_player, std::uint32_t& weapon_data) {
        weapon_data = 0;
        std::uint32_t weapon = 0;
        if (!Kernel::Read(static_cast<std::uint64_t>(local_player) + Offsets::Weapon, weapon) ||
            weapon == 0)
            return false;
        if (!Kernel::Read(static_cast<std::uint64_t>(weapon) + Offsets::WeaponData, weapon_data) ||
            weapon_data == 0)
            return false;
        return true;
    }

    // No recoil + fast reload (zero the recoil float / set the NoReload flag).
    void ApplyWeaponTweaks(std::uint32_t local_player) {
        std::uint32_t weapon_data = 0;
        if (!GetWeaponData(local_player, weapon_data))
            return;

        if (g_Config.aim_no_recoil) {
            float recoil = 0.0f;
            if (Kernel::Read(static_cast<std::uint64_t>(weapon_data) + Offsets::WeaponRecoil,
                             recoil) && recoil != 0.0f) {
                Kernel::Write(static_cast<std::uint64_t>(weapon_data) + Offsets::WeaponRecoil,
                              0.0f);
            }
        }

        if (g_Config.fast_reload) {
            const std::uint8_t no_reload = 1;
            Kernel::Write(static_cast<std::uint64_t>(weapon_data) + Offsets::NoReload, no_reload);
        }
    }

    // ── External Collider ────────────────────────────────────────────────
    // Port of ExternalColliderAimbot: every eligible enemy's Hip bone pointer
    // is replaced with the head bone pointer, so body shots resolve on the
    // head collider. The original pointer is written back as soon as the
    // enemy leaves the snapshot, the match changes or the toggle goes off.
    // Burst shaping: the first bullet of a burst keeps the real hip pointer
    // (body hit); once the first-shot window has elapsed the swap is applied
    // so every following bullet lands on the head. The pointers are restored
    // again when the burst ends.
    // This feature only swaps colliders - it never touches the camera, the
    // bullet vector, AimRotation or any silent-aim field.
    struct ColliderPatch {
        std::uint32_t klass = 0;
        std::uint32_t root = 0;
        std::uint32_t original = 0;
        std::uint32_t applied = 0;
    };

    enum class ColliderBurstState {
        Idle,      // nothing patched, next shot is a first bullet
        FirstShot, // trigger down, body must be hittable
        Head       // rest of the burst resolves on the head collider
    };

    constexpr std::uint64_t kFirstShotBodyMs = 150; // first bullet stays body
    constexpr std::uint64_t kBurstResetMs = 300;    // gap that ends a burst

    std::unordered_map<std::uint32_t, ColliderPatch> s_collider_patches;
    std::uint32_t     s_collider_match = 0;
    ColliderBurstState s_collider_state = ColliderBurstState::Idle;
    std::uint64_t     s_collider_fire_start = 0;
    std::uint64_t     s_collider_last_fire = 0;
    std::atomic<bool> s_collider_dirty{ false }; // restore still pending

    bool IsGamePointer(std::uintptr_t value) {
        return value >= 0x10000 && value < 0xF0000000;
    }

    // Reads a 32-bit pointer field and rejects values that are not pointers.
    bool ReadGamePointer(std::uint64_t address, std::uint32_t& out) {
        out = 0;
        std::uint32_t value = 0;
        if (!Kernel::Read(address, value) || !IsGamePointer(value))
            return false;
        out = value;
        return true;
    }

    std::uintptr_t ColliderSourceOffset() {
        return Offsets::Bones::Head;
    }

    std::uintptr_t ColliderDestOffset() {
        return Offsets::Bones::Hip;
    }

    void RestoreCollider(std::uint32_t entity) {
        auto it = s_collider_patches.find(entity);
        if (it == s_collider_patches.end())
            return;

        const ColliderPatch& patch = it->second;
        const std::uint64_t dest =
            static_cast<std::uint64_t>(entity) + ColliderDestOffset();

        std::uint32_t current = 0;
        if (patch.original != 0 && ReadGamePointer(dest, current) &&
            current == patch.applied) {
            Kernel::Write(dest, patch.original);
        }

        s_collider_patches.erase(it);
        if (s_collider_patches.empty())
            s_collider_dirty.store(false);
    }

    void RestoreAllColliders() {
        for (const auto& entry : s_collider_patches) {
            const ColliderPatch& patch = entry.second;
            if (patch.original == 0)
                continue;

            const std::uint64_t dest =
                static_cast<std::uint64_t>(entry.first) + ColliderDestOffset();

            std::uint32_t current = 0;
            if (ReadGamePointer(dest, current) && current == patch.applied)
                Kernel::Write(dest, patch.original);
        }

        s_collider_patches.clear();
        s_collider_dirty.store(false);
    }

    void ApplyCollider(std::uint32_t entity) {
        const std::uintptr_t source_offset = ColliderSourceOffset();
        const std::uintptr_t dest_offset = ColliderDestOffset();

        std::uint32_t klass = 0;
        ReadGamePointer(static_cast<std::uint64_t>(entity), klass);

        std::uint32_t root = 0;
        ReadGamePointer(static_cast<std::uint64_t>(entity) + Offsets::XPose, root);

        std::uint32_t current = 0;
        if (!ReadGamePointer(static_cast<std::uint64_t>(entity) + dest_offset, current))
            return;

        auto it = s_collider_patches.find(entity);
        if (it != s_collider_patches.end()) {
            const ColliderPatch& patch = it->second;
            // Entity recycled / shadow object rebuilt -> old value is stale.
            if (klass != 0 && root != 0 &&
                (patch.klass != klass || patch.root != root)) {
                s_collider_patches.erase(it);
                it = s_collider_patches.end();
            }
        }

        std::uint32_t source = 0;
        if (!ReadGamePointer(static_cast<std::uint64_t>(entity) + source_offset, source))
            return;

        // The game rewrote the field behind our back -> drop the old patch.
        if (it != s_collider_patches.end()) {
            const ColliderPatch& patch = it->second;
            if (current != patch.applied && current != patch.original) {
                s_collider_patches.erase(it);
                it = s_collider_patches.end();
            }
        }

        if (current == source)
            return;

        const std::uint32_t original =
            (it != s_collider_patches.end()) ? it->second.original : current;

        s_collider_patches[entity] = ColliderPatch{ klass, root, original, source };
        Kernel::Write(static_cast<std::uint64_t>(entity) + dest_offset, source);
        s_collider_dirty.store(true);
    }

    void ApplyExternalCollider(const EspData::Snapshot& snap, bool firing) {
        if (!g_Config.external_collider) {
            if (!s_collider_patches.empty())
                RestoreAllColliders();
            s_collider_match = 0;
            s_collider_state = ColliderBurstState::Idle;
            return;
        }

        if (snap.local_player == 0 || !snap.has_view) {
            if (!s_collider_patches.empty())
                RestoreAllColliders();
            s_collider_match = 0;
            s_collider_state = ColliderBurstState::Idle;
            return;
        }

        // New match / new local player -> old pointers are meaningless.
        if (s_collider_match != snap.local_player) {
            RestoreAllColliders();
            s_collider_match = snap.local_player;
            s_collider_state = ColliderBurstState::Idle;
        }

        const std::uint64_t now = GetTickCount64();

        if (firing) {
            const bool new_burst =
                s_collider_state == ColliderBurstState::Idle ||
                now - s_collider_last_fire > kBurstResetMs;

            if (new_burst) {
                // First bullet of the burst has to hit the real body, so the
                // hip pointers are put back before the shot resolves.
                if (!s_collider_patches.empty())
                    RestoreAllColliders();
                s_collider_state = ColliderBurstState::FirstShot;
                s_collider_fire_start = now;
            }
            s_collider_last_fire = now;

            // First shot is on its way -> the rest of the burst goes to the
            // head collider.
            if (s_collider_state == ColliderBurstState::FirstShot &&
                now - s_collider_fire_start >= kFirstShotBodyMs) {
                s_collider_state = ColliderBurstState::Head;
            }
        } else if (s_collider_state != ColliderBurstState::Idle &&
                   now - s_collider_last_fire > kBurstResetMs) {
            // Burst finished -> body is hittable again for the next burst.
            if (!s_collider_patches.empty())
                RestoreAllColliders();
            s_collider_state = ColliderBurstState::Idle;
        }

        // Body phase (idle or the first bullet): hip keeps its original
        // pointer, so a body shot deals normal body damage.
        if (s_collider_state != ColliderBurstState::Head) {
            if (!s_collider_patches.empty())
                RestoreAllColliders();
            return;
        }

        std::unordered_set<std::uint32_t> eligible;
        eligible.reserve(snap.players.size());

        for (const EspData::Player& p : snap.players) {
            if (!p.is_known || p.is_dead || p.address == 0)
                continue;
            if (p.address == snap.local_player)
                continue;

            eligible.insert(p.address);
            ApplyCollider(p.address);
        }

        // Restore enemies that left the snapshot, died or became ineligible.
        std::vector<std::uint32_t> stale;
        for (const auto& entry : s_collider_patches) {
            if (eligible.find(entry.first) == eligible.end())
                stale.push_back(entry.first);
        }
        for (std::uint32_t address : stale)
            RestoreCollider(address);

        if (s_collider_patches.empty())
            s_collider_dirty.store(false);
    }

    // Speed boost: scale the game's fixed delta time (reference Data.cpp
    // "Speed Int / Speed Timer Boost"). The value is only written while the game
    // sits at the base delta, so the game does not get a write every frame.
    void ApplySpeedBoost(std::uint32_t current_game, bool force_restore = false) {
        constexpr float kBaseDelta = 0.033f;

        const bool on = g_Config.speed_boost && !force_restore;

        // Nothing to do when the feature is off and there is nothing dirty.
        if (!on && !s_speed_dirty.load())
            return;

        if (current_game == 0)
            return;

        std::uint32_t timer = 0;
        if (!Kernel::Read(static_cast<std::uint64_t>(current_game) + Offsets::GameTimer,
                          timer) || timer == 0)
            return;

        float current = kBaseDelta;
        if (!Kernel::Read(static_cast<std::uint64_t>(timer) + Offsets::FixedDeltaTime, current))
            return;

        if (!on) {
            // Disabled: put the game back to its normal tick rate once.
            Kernel::Write(static_cast<std::uint64_t>(timer) + Offsets::FixedDeltaTime,
                          kBaseDelta);
            s_speed_written = 0.0f;
            s_speed_dirty.store(false);
            return;
        }

        float mult = g_Config.speed_multiplier;
        if (mult < 1.0f) mult = 1.0f;
        if (mult > 5.0f) mult = 5.0f;
        const float target = kBaseDelta * mult;

        const bool at_base = std::fabs(current - kBaseDelta) < 0.002f;
        const bool at_ours = s_speed_written > 0.0f &&
                             std::fabs(current - s_speed_written) < 0.002f;

        // Only touch memory while the game is at base speed or still holds our
        // own value - never fight the game's timer (breaks the store / UI).
        if ((at_base || at_ours) && std::fabs(current - target) > 0.0005f) {
            if (Kernel::Write(static_cast<std::uint64_t>(timer) + Offsets::FixedDeltaTime,
                              target)) {
                s_speed_written = target;
                s_speed_dirty.store(true);
            }
        }
    }

    // ── X86 movement (port of the C# X86Movement class) ───────────────────
    bool RawKeyDown(int vk) {
        return (GetAsyncKeyState(vk) & 0x8000) != 0;
    }

    // localPlayer + Bones::Root -> +0x8 -> +0x8 -> +0x20 = visualState.
    // Cached per local player for one second, exactly like the C# version.
    std::uint32_t ResolveVisualState(std::uint32_t local_player) {
        const ULONGLONG now = GetTickCount64();
        if (s_visual_state != 0 && s_visual_player == local_player &&
            now - s_visual_at < 1000)
            return s_visual_state;

        s_visual_player = local_player;
        s_visual_at = now;
        s_visual_state = 0;

        std::uint32_t root = 0;
        if (!Kernel::Read(static_cast<std::uint64_t>(local_player) + Offsets::Bones::Root,
                          root) || root == 0)
            return 0;

        std::uint32_t t1 = 0;
        if (!Kernel::Read(static_cast<std::uint64_t>(root) + kVisualLink1, t1) || t1 == 0)
            return 0;

        std::uint32_t t2 = 0;
        if (!Kernel::Read(static_cast<std::uint64_t>(t1) + kVisualLink2, t2) || t2 == 0)
            return 0;

        std::uint32_t state = 0;
        if (!Kernel::Read(static_cast<std::uint64_t>(t2) + kVisualLink3, state) ||
            state == 0)
            return 0;

        s_visual_state = state;
        return state;
    }

    // Rewrites the local player's visual orientation from WASD + camera basis,
    // then slerps towards it so the character rotates smoothly.
    void ApplyX86Movement(const EspData::Snapshot& snap) {
        if (!g_Config.x86_movement || !snap.has_view || snap.local_player == 0) {
            s_move_active = false;
            return;
        }

        bool is_dead = false;
        if (Kernel::Read(static_cast<std::uint64_t>(snap.local_player) +
                             Offsets::Player_IsDead, is_dead) && is_dead) {
            s_move_active = false;
            return;
        }

        // Letter keys use their ASCII codes (VK_W & co. are not in winuser.h).
        const bool w = RawKeyDown('W') || RawKeyDown(VK_UP);
        const bool a = RawKeyDown('A') || RawKeyDown(VK_LEFT);
        const bool s = RawKeyDown('S') || RawKeyDown(VK_DOWN);
        const bool d = RawKeyDown('D') || RawKeyDown(VK_RIGHT);

        if (!w && !a && !s && !d) {
            s_move_active = false;
            return;
        }

        const std::uint32_t visual_state = ResolveVisualState(snap.local_player);
        if (visual_state == 0)
            return;

        // View-matrix columns, same vectors the C# code builds:
        //   forward = (M13, M23, M33) -> column 3
        //   right   = (M11, M21, M31) -> column 1
        const EspData::Vec3 fwd_planar{ snap.view.m02, 0.0f, snap.view.m22 };
        const EspData::Vec3 rgt_planar{ snap.view.m00, 0.0f, snap.view.m20 };

        const EspData::Vec3 fwd = SqrMagnitude(fwd_planar) > 0.0001f
                                      ? Normalized(fwd_planar)
                                      : EspData::Vec3{ 0.0f, 0.0f, 1.0f };
        const EspData::Vec3 rgt = SqrMagnitude(rgt_planar) > 0.0001f
                                      ? Normalized(rgt_planar)
                                      : EspData::Vec3{ 1.0f, 0.0f, 0.0f };

        EspData::Vec3 move_dir{};
        if (w) { move_dir.X += fwd.X; move_dir.Z += fwd.Z; }
        if (s) { move_dir.X -= fwd.X; move_dir.Z -= fwd.Z; }
        if (d) { move_dir.X += rgt.X; move_dir.Z += rgt.Z; }
        if (a) { move_dir.X -= rgt.X; move_dir.Z -= rgt.Z; }

        if (SqrMagnitude(move_dir) <= 0.001f) {
            s_move_active = false;
            return;
        }
        move_dir = Normalized(move_dir);

        // Yaw around +Y, like Quaternion.CreateFromAxisAngle(UnitY, yaw).
        const float yaw = std::atan2(move_dir.X, move_dir.Z);
        const float half = yaw * 0.5f;

        Quat target;
        target.X = 0.0f;
        target.Y = std::sin(half);
        target.Z = 0.0f;
        target.W = std::cos(half);

        if (!s_move_active) {
            s_move_rot = target;
            s_move_active = true;
        } else {
            s_move_rot = Slerp(s_move_rot, target, 0.35f);
        }

        Kernel::Write(static_cast<std::uint64_t>(visual_state) + kVisualRotate,
                      s_move_rot);
    }

    // ── Back jump (port of the TELAPARADA BackJump.cpp) ───────────────────
    // GameVarDef only holds static fields, so enabling back jump flips two
    // flags inside the class static-fields block:
    //     EnableAccelerationOnFalling -> false
    //     EnableLowFallingSwapWeapon  -> true
    // Both are restored to true when the toggle is switched off. The block is
    // located with a float fingerprint built from the rotation-sensitivity
    // defaults, so a wrong slot can never trigger a write.
    constexpr std::uint32_t kBjMinValidPtr = 0x10000;
    constexpr std::uint32_t kBjRetryMs     = 3000;
    constexpr std::uint32_t kBjTightWindow = 0x400;
    constexpr std::uint32_t kBjScanRadius  = 0x200000; // window around InitBase
    constexpr std::uint32_t kBjFreshMs     = 250;

    std::uint32_t s_game_var    = 0;
    std::uint32_t s_bj_cursor   = 0;
    ULONGLONG     s_bj_scan_at  = 0;
    ULONGLONG     s_bj_check_at = 0;
    bool          s_bj_dirty    = false;
    bool          s_bj_last     = false;

    bool BjValidPtr(std::uint32_t v) {
        return v >= kBjMinValidPtr && v != 0xFFFFFFFFu;
    }

    bool BjFloatEq(float a, float b) {
        if (a != a || b != b) // NaN guard
            return false;
        const float d = std::fabs(a - b);
        return d <= 0.01f * (b > 1.0f ? b : 1.0f);
    }

    bool BjFullFingerprint(std::uint32_t gv) {
        if (!BjValidPtr(gv))
            return false;
        if (!BjFloatEq(Kernel::ReadS<float>(static_cast<std::uint64_t>(gv) +
                                            Offsets::GameVarRotSensMin), 15.0f))
            return false;
        if (!BjFloatEq(Kernel::ReadS<float>(static_cast<std::uint64_t>(gv) +
                                            Offsets::GameVarRotSensMax), 35.0f))
            return false;
        if (!BjFloatEq(Kernel::ReadS<float>(static_cast<std::uint64_t>(gv) +
                                            Offsets::GameVarAimRotSensMin), 10.0f))
            return false;
        if (!BjFloatEq(Kernel::ReadS<float>(static_cast<std::uint64_t>(gv) +
                                            Offsets::GameVarAimRotSensMax), 20.0f))
            return false;
        return true;
    }

    bool BjLightFingerprint(std::uint32_t gv) {
        if (!BjValidPtr(gv))
            return false;
        return BjFloatEq(Kernel::ReadS<float>(static_cast<std::uint64_t>(gv) +
                                              Offsets::GameVarRotSensMin), 15.0f) &&
               BjFloatEq(Kernel::ReadS<float>(static_cast<std::uint64_t>(gv) +
                                              Offsets::GameVarRotSensMax), 35.0f);
    }

    // TypeInfo slot -> static fields. Three dereference layouts are accepted:
    //   A: *(slot) = ti                -> ti + StaticClass
    //   B: *(slot) = p, *(p) = ti      -> ti + StaticClass
    //   C: same as B, then first field of the static-fields block
    bool BjResolveSlot(std::uint32_t slot, std::uint32_t& out_gv) {
        const std::uint32_t ti = Kernel::ReadS<std::uint32_t>(slot);
        if (!BjValidPtr(ti))
            return false;

        const std::uint32_t sf =
            Kernel::ReadS<std::uint32_t>(static_cast<std::uint64_t>(ti) + Offsets::StaticClass);
        if (BjFullFingerprint(sf)) {
            out_gv = sf;
            return true;
        }

        const std::uint32_t klass = Kernel::ReadS<std::uint32_t>(ti);
        if (!BjValidPtr(klass))
            return false;

        const std::uint32_t sf2 = Kernel::ReadS<std::uint32_t>(
            static_cast<std::uint64_t>(klass) + Offsets::StaticClass);
        if (BjFullFingerprint(sf2)) {
            out_gv = sf2;
            return true;
        }

        const std::uint32_t first = Kernel::ReadS<std::uint32_t>(sf2);
        if (BjFullFingerprint(first)) {
            out_gv = first;
            return true;
        }
        return false;
    }

    void BjScan(std::uint32_t init_base) {
        std::uint32_t gv = 0;

        // 1) Direct TypeInfo slot from the offset profile.
        if (Offsets::GameVarDefTypeInfo != 0)
            BjResolveSlot(static_cast<std::uint32_t>(Offsets::GameVarDefTypeInfo), gv);

        // 2) Tight window around InitBase (the reference TELAPARADA scan).
        for (std::uint32_t d = 0; gv == 0 && d <= kBjTightWindow; d += 4) {
            BjResolveSlot(static_cast<std::uint32_t>(init_base + d), gv);
            if (gv == 0 && d != 0)
                BjResolveSlot(static_cast<std::uint32_t>(init_base - d), gv);
        }

        // 3) Known absolute TypeInfo slots from the reference project.
        static constexpr std::uint32_t kSlots[] = {
            0xABFF414, 0xABFF734, 0xABFF3B8, 0xABFF6D8
        };
        for (std::uint32_t slot : kSlots) {
            if (gv == 0)
                BjResolveSlot(slot, gv);
        }

        // 4) Incremental wide sweep. Budgeted to ~20 ms per attempt so a scan
        //    never blocks the 1 ms combat worker; the cursor resumes next time.
        if (gv == 0 && s_bj_cursor <= kBjScanRadius) {
            const ULONGLONG deadline = GetTickCount64() + 20;
            std::uint32_t d = s_bj_cursor;
            for (; d <= kBjScanRadius && gv == 0; d += 4) {
                if ((d & 0xFFC) == 0 && GetTickCount64() > deadline)
                    break;
                BjResolveSlot(static_cast<std::uint32_t>(init_base + d), gv);
                if (gv == 0 && d <= init_base)
                    BjResolveSlot(static_cast<std::uint32_t>(init_base - d), gv);
            }
            s_bj_cursor = d;
        }

        if (gv != 0)
            s_game_var = gv;
    }

    void ApplyBackJump(bool force_restore = false) {
        const bool enabled = g_Config.back_jump && !force_restore;

        if (!enabled && !s_bj_dirty && !s_bj_last)
            return;

        const ULONGLONG now = GetTickCount64();

        // Drop the cached pointer as soon as the fingerprint stops matching.
        if (s_game_var != 0 && now - s_bj_check_at >= kBjFreshMs) {
            s_bj_check_at = now;
            if (!BjLightFingerprint(s_game_var)) {
                s_game_var = 0;
                s_bj_cursor = 0;
            }
        }

        if (s_game_var == 0 && now - s_bj_scan_at >= kBjRetryMs) {
            s_bj_scan_at = now;
            BjScan(static_cast<std::uint32_t>(Offsets::InitBase));
        }

        if (s_game_var == 0) {
            s_bj_last = enabled;
            return;
        }

        // Never write through a pointer that stopped matching.
        if (!BjLightFingerprint(s_game_var)) {
            s_game_var = 0;
            s_bj_last = enabled;
            return;
        }

        if (enabled) {
            const bool accel = Kernel::ReadS<bool>(
                static_cast<std::uint64_t>(s_game_var) + Offsets::EnableAccelerationOnFalling);
            const bool swap = Kernel::ReadS<bool>(
                static_cast<std::uint64_t>(s_game_var) + Offsets::EnableLowFallingSwapWeapon);

            if (accel || !swap) {
                Kernel::Write(static_cast<std::uint64_t>(s_game_var) +
                                  Offsets::EnableAccelerationOnFalling, false);
                Kernel::Write(static_cast<std::uint64_t>(s_game_var) +
                                  Offsets::EnableLowFallingSwapWeapon, true);
                s_bj_dirty = true;
            }
        } else if (s_bj_last || s_bj_dirty) {
            // Disabled: restore the vanilla falling behaviour.
            Kernel::Write(static_cast<std::uint64_t>(s_game_var) +
                              Offsets::EnableAccelerationOnFalling, true);
            Kernel::Write(static_cast<std::uint64_t>(s_game_var) +
                              Offsets::EnableLowFallingSwapWeapon, true);
            s_bj_dirty = false;
        }

        s_bj_last = enabled;
    }

    // ── Up player (port of the C# UpPlayer class, lift variant) ───────────
    // While the trigger is held, every visible enemy inside the aim FOV is
    // lifted straight up by the height picked in View & Screen (0.1 .. 5.0,
    // good for 3-4 floors). The first position read is remembered as the
    // anchor, so the write is "anchor + height" and never accumulates.
    // Same pointer chain as the C# code (root +0x8 -> +0x8 -> +0x20), but the
    // position sits at +0x60 in this build (the reference used +0x80).
    constexpr std::uint32_t kUpChain1   = 0x8;
    constexpr std::uint32_t kUpChain2   = 0x8;
    constexpr std::uint32_t kUpChain3   = 0x20;
    constexpr std::uint32_t kUpPosition = 0x60;
    constexpr float         kUpFov      = 1500.0f;
    constexpr float         kUpMaxLift  = 5.0f;

    struct UpAnchor {
        std::uint32_t address = 0;
        float         y = 0.0f;
    };

    std::vector<UpAnchor> s_up_anchors;
    std::uint32_t         s_up_match = 0;

    std::uint32_t ResolveUpTransform(std::uint32_t entity) {
        std::uint32_t root = 0;
        if (!Kernel::Read(static_cast<std::uint64_t>(entity) + Offsets::Bones::Root, root) ||
            root == 0)
            return 0;

        std::uint32_t t1 = 0;
        if (!Kernel::Read(static_cast<std::uint64_t>(root) + kUpChain1, t1) || t1 == 0)
            return 0;

        std::uint32_t t2 = 0;
        if (!Kernel::Read(static_cast<std::uint64_t>(t1) + kUpChain2, t2) || t2 == 0)
            return 0;

        std::uint32_t transform = 0;
        if (!Kernel::Read(static_cast<std::uint64_t>(t2) + kUpChain3, transform) ||
            transform == 0)
            return 0;

        return transform;
    }

    void ApplyUpPlayer(const EspData::Snapshot& snap, int width, int height, bool firing) {
        const bool active = g_Config.up_player && firing && snap.has_view &&
                            snap.local_player != 0;

        if (!active) {
            // Let the game drop everyone back down once we stop firing.
            s_up_anchors.clear();
            s_up_match = 0;
            return;
        }

        // New match / new local player -> old anchors are meaningless.
        if (s_up_match != snap.local_player) {
            s_up_anchors.clear();
            s_up_match = snap.local_player;
        }

        float lift = g_Config.up_player_height;
        if (lift < 0.1f) lift = 0.1f;
        if (lift > kUpMaxLift) lift = kUpMaxLift;

        const float cx = static_cast<float>(width) * 0.5f;
        const float cy = static_cast<float>(height) * 0.5f;
        const float fov2 = kUpFov * kUpFov;

        for (const EspData::Player& p : snap.players) {
            if (!p.is_known || p.is_dead || p.address == 0)
                continue;
            if (p.address == snap.local_player)
                continue;

            // Knocked players lie almost flat (same check the ESP renderer uses).
            const float body_height = std::fabs(p.head.Y - p.root.Y);
            if (body_height > 0.01f && body_height < 0.75f)
                continue;

            float sx = 0.0f, sy = 0.0f;
            if (!EspData::WorldToScreen(snap.view, p.head, width, height, sx, sy))
                continue;
            if (sx < 1.0f || sy < 1.0f)
                continue;

            const float dx = sx - cx;
            const float dy = sy - cy;
            if (dx * dx + dy * dy > fov2)
                continue;

            const std::uint32_t transform = ResolveUpTransform(p.address);
            if (transform == 0)
                continue;

            EspData::Vec3 pos{};
            if (!Kernel::Read(static_cast<std::uint64_t>(transform) + kUpPosition, pos))
                continue;

            // Find (or create) this player's ground anchor.
            UpAnchor* anchor = nullptr;
            for (UpAnchor& a : s_up_anchors) {
                if (a.address == p.address) {
                    anchor = &a;
                    break;
                }
            }
            if (anchor == nullptr) {
                s_up_anchors.push_back(UpAnchor{ p.address, pos.Y });
                anchor = &s_up_anchors.back();
            } else if (std::fabs(pos.Y - anchor->y) > kUpMaxLift + 1.0f) {
                // Respawn / big teleport: take the new position as the anchor.
                anchor->y = pos.Y;
            }

            // Hold the enemy exactly "height" units above the ground anchor.
            const float target = anchor->y + lift;
            if (std::fabs(pos.Y - target) < 0.01f)
                continue;

            pos.Y = target;
            Kernel::Write(static_cast<std::uint64_t>(transform) + kUpPosition, pos);
        }

        // Drop anchors of players that left the snapshot.
        for (std::size_t i = 0; i < s_up_anchors.size();) {
            bool found = false;
            for (const EspData::Player& p : snap.players) {
                if (p.address == s_up_anchors[i].address) {
                    found = true;
                    break;
                }
            }
            if (found)
                ++i;
            else
                s_up_anchors.erase(s_up_anchors.begin() + static_cast<std::ptrdiff_t>(i));
        }
    }

    // ── No gravity fly / Fly x10 ─────────────────────────────────────────
    // The local player's transform is resolved with the exact same chain the
    // X86 movement / Up Player code uses (Bones::Root -> +0x8 -> +0x8 ->
    // +0x20) and the position lives at transform + 0x60. Writing that Vec3
    // every tick cancels gravity, so the character hovers.
    //   * No Gravity Fly : Y is held, Space / Ctrl move it up / down.
    //   * Fly x10        : holds the player fly_height feet above the take-off
    //                      point (Space / Ctrl still override temporarily).
    // Horizontal movement is left to the game, only Y is rewritten.
    constexpr float kFeetToUnits    = 0.3048f; // 1 ft = 0.3048 m (Unity units)
    constexpr float kFlyMaxLift     = 60.0f;   // safety ceiling above anchor
    constexpr float kFlyMaxDt       = 0.05f;   // clamp long stalls / debugger
    constexpr float kFlyResyncUnits = 8.0f;    // bigger jump = respawn/teleport
    constexpr std::uint64_t kFlySessionGapMs = 250;

    std::uint32_t s_fly_match = 0;
    bool          s_fly_active = false;
    float         s_fly_anchor = 0.0f; // ground Y captured on activation
    float         s_fly_y = 0.0f;      // altitude we keep writing back
    std::uint64_t s_fly_last_tick = 0;

    void ResetFlyState() {
        s_fly_match = 0;
        s_fly_active = false;
        s_fly_anchor = 0.0f;
        s_fly_y = 0.0f;
        s_fly_last_tick = 0;
    }

    bool ReadFlyPosition(std::uint32_t transform, EspData::Vec3& pos) {
        pos = EspData::Vec3{};
        if (transform == 0)
            return false;
        if (!Kernel::Read(static_cast<std::uint64_t>(transform) + kUpPosition, pos))
            return false;
        return std::isfinite(pos.X) && std::isfinite(pos.Y) && std::isfinite(pos.Z);
    }

    void ApplyFly(const EspData::Snapshot& snap) {
        const bool enabled = g_Config.no_gravity_fly || g_Config.fly_x10;
        if (!enabled || snap.local_player == 0 || !snap.has_view) {
            ResetFlyState();
            return;
        }

        bool is_dead = false;
        if (Kernel::Read(static_cast<std::uint64_t>(snap.local_player) +
                             Offsets::Player_IsDead,
                         is_dead) && is_dead) {
            ResetFlyState();
            return;
        }

        // New match / new local player -> old altitude is meaningless.
        if (s_fly_match != snap.local_player) {
            ResetFlyState();
            s_fly_match = snap.local_player;
        }

        const std::uint32_t transform = ResolveUpTransform(snap.local_player);
        if (transform == 0)
            return;

        EspData::Vec3 pos{};
        if (!ReadFlyPosition(transform, pos))
            return;

        const std::uint64_t now = GetTickCount64();

        // Worker was not ticking for a while -> the previous session is stale,
        // re-capture the take-off point instead of teleporting the player.
        if (s_fly_active &&
            (s_fly_last_tick == 0 || now - s_fly_last_tick > kFlySessionGapMs)) {
            s_fly_active = false;
        }

        float dt = 0.0f;
        if (s_fly_active && now > s_fly_last_tick)
            dt = static_cast<float>(now - s_fly_last_tick) * 0.001f;
        if (dt > kFlyMaxDt)
            dt = kFlyMaxDt;
        s_fly_last_tick = now;

        if (!s_fly_active) {
            s_fly_anchor = pos.Y;
            s_fly_y = pos.Y;
            s_fly_active = true;
        }

        // Respawn / real teleport: follow the game instead of snapping back.
        if (std::fabs(pos.Y - s_fly_y) > kFlyResyncUnits) {
            s_fly_anchor = pos.Y;
            s_fly_y = pos.Y;
        }

        float speed = g_Config.fly_speed;
        if (speed < 1.0f) speed = 1.0f;
        if (speed > 50.0f) speed = 50.0f;

        const bool up = RawKeyDown(VK_SPACE);
        const bool down = RawKeyDown(VK_CONTROL);

        float height = g_Config.fly_height * kFeetToUnits;
        if (height < 0.5f) height = 0.5f;
        if (height > kFlyMaxLift) height = kFlyMaxLift;

        if (up && !down) {
            s_fly_y += speed * dt;
        } else if (down && !up) {
            s_fly_y -= speed * dt;
        } else if (g_Config.fly_x10) {
            // No vertical key held -> hold the configured altitude.
            s_fly_y = s_fly_anchor + height;
        }
        // No Gravity Fly without Fly x10 and without keys -> hold altitude.

        // Stairs / slopes / jump pads: follow the game when it raises us, so
        // the fly loop can never glue the player into the ground.
        if (pos.Y > s_fly_y) {
            s_fly_y = pos.Y;
            if (!up && !down && g_Config.fly_x10 &&
                s_fly_y > s_fly_anchor + height) {
                s_fly_anchor = s_fly_y - height;
            }
        }

        if (s_fly_y < s_fly_anchor)
            s_fly_y = s_fly_anchor;
        if (s_fly_y > s_fly_anchor + kFlyMaxLift)
            s_fly_y = s_fly_anchor + kFlyMaxLift;

        if (std::fabs(pos.Y - s_fly_y) < 0.001f)
            return;

        pos.Y = s_fly_y;
        Kernel::Write(static_cast<std::uint64_t>(transform) + kUpPosition, pos);
    }


    // Silent aim: rewrite the bullet hit vector while the local player fires.
    // NOTE: the camera / aim rotation is intentionally NOT touched here - that is
    // what makes it "silent".
    bool PushFrameUpdate(const EspData::Snapshot& snap, const EspData::Player& target) {
        std::uint32_t weapon_data = 0;
        if (!Kernel::Read(static_cast<std::uint64_t>(snap.local_player) +
                              Offsets::SilentLegitWeaponInfo, weapon_data) || weapon_data == 0)
            return false;

        EspData::Vec3 gun_tip{};
        if (!Kernel::Read(static_cast<std::uint64_t>(weapon_data) + Offsets::SilentLegitGunTip,
                          gun_tip))
            return false;

        // Fresh bones - never aim at an 8 ms old snapshot while the enemy runs.
        EspData::Vec3 head = target.head;
        EspData::Vec3 root = target.root;
        EspData::Vec3 live_head{}, live_root{};
        if (EspData::GetLiveBones(target.address, live_head, live_root)) {
            if (!live_head.IsZero()) head = live_head;
            if (!live_root.IsZero()) root = live_root;
        }

        const EspData::Vec3 bone = AimPointFrom(head, root);
        if (bone.IsZero())
            return false;

        // No jitter: exact bone position, every tick.
        const EspData::Vec3 delta{
            bone.X - gun_tip.X,
            bone.Y - gun_tip.Y,
            bone.Z - gun_tip.Z
        };

        return Kernel::Write(static_cast<std::uint64_t>(weapon_data) + Offsets::SilentLegitBulletHit,
                             delta);
    }

    // Second half of silent aim removed on purpose: rotating the aim here made
    // Silent Aim feel exactly like Aimbot Rage (visible camera snap). Silent aim
    // must only rewrite the bullet direction, never the camera.

    // Returns true while the local player is firing (worker then spins without
    // sleeping so the rewrite always lands on the firing frame).
    bool WorkOnce() {
        if (!Kernel::IsConnected() || Offsets::Il2Cpp == 0) {
            s_debug.store(0);
            return false;
        }

        int state = 1; // worker ticked

        int width = Overlay::ScreenWidth();
        int height = Overlay::ScreenHeight();
        if (width <= 0 || height <= 0) {
            width = GetSystemMetrics(SM_CXSCREEN);
            height = GetSystemMetrics(SM_CYSCREEN);
        }

        // While the trigger is held this loop spins without sleeping, so the
        // (string-heavy) snapshot copy is throttled to ~4 ms and the per-tick
        // work stays at a handful of kernel reads.
        static EspData::Snapshot s_cached;
        static ULONGLONG s_cached_at = 0;
        const ULONGLONG now_ms = GetTickCount64();
        if (now_ms - s_cached_at >= 4 || s_cached.local_player == 0) {
            EspData::GetSnapshot(s_cached);
            s_cached_at = now_ms;
        }
        const EspData::Snapshot& snap = s_cached;

        // Back jump only flips global GameVarDef flags, so it does not depend
        // on the snapshot and also runs while leaving a match (restore path).
        if (g_Config.back_jump || s_bj_dirty || s_bj_last)
            ApplyBackJump();

        if (snap.local_player == 0) {
            // Not in a match. If a speed multiplier is still pending, put the
            // timer back once while the old game pointer can still be read, then
            // drop the flag so the worker can go idle again.
            if (s_speed_dirty.load()) {
                ApplySpeedBoost(snap.current_game, /*force_restore=*/true);
                s_speed_dirty.store(false);
            }
            // A collider patch must never survive a match / lobby transition.
            if (s_collider_dirty.load())
                RestoreAllColliders();
            s_collider_state = ColliderBurstState::Idle;
            ResetFlyState();
            s_move_active = false;
            s_visual_state = 0;
            s_debug.store(state);
            return false;
        }

        if (snap.updated_ms == 0 ||
            (GetTickCount64() - snap.updated_ms > 400)) {
            // Stale entity data -> put the collider back instead of locking a
            // position that no longer exists.
            if (s_collider_dirty.load())
                RestoreAllColliders();
            s_collider_state = ColliderBurstState::Idle;
            ResetFlyState();
            s_debug.store(state);
            return false;
        }

        // Speed boost is independent of the aim features.
        if (g_Config.speed_boost || s_speed_dirty.load())
            ApplySpeedBoost(snap.current_game);

        // X86 movement rewrites the local visual orientation from WASD.
        if (g_Config.x86_movement)
            ApplyX86Movement(snap);

        // No gravity fly / Fly x10 shares the same transform chain.
        ApplyFly(snap);

        // Read the firing flag once and share it with every feature.
        const bool firing = IsFiring(snap.local_player);
        if (firing)
            state |= 4;

        // Up player shakes enemy positions while the trigger is held.
        if (g_Config.up_player)
            ApplyUpPlayer(snap, width, height, firing);

        // Per-shot hitchance gate (100% = never skip a shot).
        static bool s_was_firing = false;
        static std::uint32_t s_lcg = 0x9E3779B9u;
        const bool shot_started = firing && !s_was_firing;
        s_was_firing = firing;

        bool allow_shot = true;
        if (shot_started && g_Config.hitchance < 99.99f) {
            s_lcg = s_lcg * 1664525u + 1013904223u;
            const float roll = static_cast<float>(s_lcg >> 8) / 16777216.0f * 100.0f;
            allow_shot = roll <= g_Config.hitchance;
        }

        static bool s_skip_shot = false;
        if (shot_started)
            s_skip_shot = !allow_shot;

        if (g_Config.aim_no_recoil || g_Config.fast_reload)
            ApplyWeaponTweaks(snap.local_player);

        const EspData::Player* target = FindTarget(snap, width, height);
        if (target != nullptr)
            state |= 2;

        // External Collider works on every eligible enemy, not only the
        // current target, and must run once more after the toggle goes off to
        // restore the original bone pointers.
        if (g_Config.external_collider || s_collider_dirty.load())
            ApplyExternalCollider(snap, firing);

        if (g_Config.silent_aim && firing && !s_skip_shot && target != nullptr &&
            KeyHeld(g_Config.silent_key)) {
            if (PushFrameUpdate(snap, *target))
                state |= 8;
        }

        s_debug.store(state);
        return firing;
    }

    bool WantsWork() {
        return g_Config.silent_aim || g_Config.external_collider ||
               g_Config.aim_no_recoil || g_Config.fast_reload ||
               g_Config.speed_boost || g_Config.x86_movement ||
               g_Config.no_gravity_fly || g_Config.fly_x10 ||
               g_Config.back_jump || s_bj_dirty || s_bj_last ||
               g_Config.up_player ||
               s_speed_dirty.load() || s_collider_dirty.load();
    }

    void WorkerLoop() {
        while (s_running.load()) {
            if (!WantsWork()) {
                s_debug.store(0);
                std::this_thread::sleep_for(std::chrono::milliseconds(4));
                continue;
            }

            bool firing = false;
            try {
                firing = WorkOnce();
            } catch (...) {
                // A bad read/write must never take the worker down.
            }

            // While the trigger is held, spin without sleeping so the bullet
            // rewrite is always in memory on the exact firing frame.
            if (firing)
                std::this_thread::yield();
            else
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        s_debug.store(0);
    }

} // namespace

    void Start() {
        if (s_running.exchange(true))
            return;
        if (s_thread.joinable())
            s_thread.join();
        // 1 ms timer resolution so the 1 ms movement tick is accurate.
        timeBeginPeriod(1);
        s_thread = std::thread(WorkerLoop);
    }

    void Stop() {
        s_running = false;
        if (s_thread.joinable() &&
            std::this_thread::get_id() != s_thread.get_id()) {
            s_thread.join();
        }
        timeEndPeriod(1);
    }

    bool IsRunning() {
        return s_running.load();
    }

    bool NeedsRestore() {
        return s_speed_dirty.load() || s_bj_dirty || s_bj_last ||
               s_collider_dirty.load();
    }

    int DebugState() {
        return s_debug.load();
    }

} // namespace SilentAim
