#pragma once
// ============================================================================
//  ESP data worker - reads Free Fire / FF MAX entity data through the kernel
//  bridge. Ported from D:\ff-india (Data.cpp + TMatrix/WordToScreen).
// ============================================================================

#include <cstdint>
#include <string>
#include <vector>

namespace EspData {

    struct Vec3 {
        float X = 0.0f;
        float Y = 0.0f;
        float Z = 0.0f;

        bool IsZero() const {
            return X == 0.0f && Y == 0.0f && Z == 0.0f;
        }
    };

    // Same layout as the game's view matrix (row-major, direct memory read).
    struct Mat4 {
        float m00 = 0, m01 = 0, m02 = 0, m03 = 0;
        float m10 = 0, m11 = 0, m12 = 0, m13 = 0;
        float m20 = 0, m21 = 0, m22 = 0, m23 = 0;
        float m30 = 0, m31 = 0, m32 = 0, m33 = 0;
    };

    struct Player {
        std::uint32_t address = 0;
        std::string name;
        bool is_dead = false;
        bool is_bot = false;
        bool is_female = false;
        bool is_visible = false;
        bool is_known = false;
        int level = 0;
        short health = 0;
        short weapon_id = 0;
        int distance = 0;
        Vec3 head;
        Vec3 root;
    };

    struct Snapshot {
        std::vector<Player> players;
        Mat4 view;
        bool has_view = false;
        std::uint32_t local_player = 0;
        std::uint32_t current_game = 0; // StaticGameFacade -> CurrentGame
        Vec3 main_camera;
        int screen_width = 0;
        int screen_height = 0;
        // Tick count of the last successful publish. 0 = never published.
        std::uint64_t updated_ms = 0;
    };

    void Start();
    void Stop();
    bool IsRunning();

    // Thread-safe copy of the latest frame.
    void GetSnapshot(Snapshot& out);

    // Fresh bone positions straight from memory (used by the aim worker so the
    // bullet delta is never computed from an 8 ms old snapshot).
    bool GetLiveBones(std::uint32_t entity, Vec3& head, Vec3& root);

    // World -> screen using the game view matrix (returns false when behind camera).
    bool WorldToScreen(const Mat4& view, const Vec3& pos, int width, int height,
                       float& out_x, float& out_y);

} // namespace EspData
