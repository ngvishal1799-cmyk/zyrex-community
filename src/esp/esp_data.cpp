#include "esp_data.h"
#include "esp_settings.h"
#include "../kernel/kernel_bridge.hpp"
#include "../kernel/offsets.hpp"

#include <Windows.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <mutex>
#include <thread>

namespace EspData {
namespace {

    struct Vec4 {
        float x = 0, y = 0, z = 0, w = 0;
    };

    struct Quat {
        float X = 0, Y = 0, Z = 0, W = 0;
    };

    struct TMatrix {
        Vec4 position;
        Quat rotation;
        Vec4 scale;
    };

    constexpr std::uint32_t kMinValidPtr = 0x10000;
    constexpr std::uint32_t kMaxTransformIndex = 0x10000;

    std::atomic<bool>       s_running{ false };
    std::thread             s_thread;
    std::mutex              s_mutex;
    Snapshot                s_snapshot;

    bool ReadPtr32(std::uint32_t address, std::uint32_t& out) {
        out = 0;
        if (address < kMinValidPtr)
            return false;
        std::uint32_t value = 0;
        if (!Kernel::Read(static_cast<std::uint64_t>(address), value))
            return false;
        out = value;
        return true;
    }

    // Port of D:\ff-india TransformUtils::GetPosition.
    bool GetTransformPosition(std::uint32_t transform, Vec3& pos) {
        pos = Vec3{};
        if (transform < kMinValidPtr)
            return false;

        std::uint32_t transformObj = 0;
        if (!ReadPtr32(transform + 0x8, transformObj) || transformObj < kMinValidPtr)
            return false;

        std::uint32_t indexValue = 0;
        if (!ReadPtr32(transformObj + 0x24, indexValue) || indexValue >= kMaxTransformIndex)
            return false;

        std::uint32_t matrixValue = 0;
        if (!ReadPtr32(transformObj + 0x20, matrixValue) || matrixValue < kMinValidPtr)
            return false;

        std::uint32_t matrixList = 0;
        if (!ReadPtr32(matrixValue + 0x18, matrixList) || matrixList < kMinValidPtr)
            return false;

        std::uint32_t matrixIndices = 0;
        if (!ReadPtr32(matrixValue + 0x1C, matrixIndices) || matrixIndices < kMinValidPtr)
            return false;

        const std::uint32_t firstAddr = indexValue * 0x30u + matrixList;
        if (firstAddr < kMinValidPtr)
            return false;

        Vec3 result{};
        if (!Kernel::Read(static_cast<std::uint64_t>(firstAddr), result))
            return false;

        const std::uint32_t firstIdxAddr = indexValue * 0x4u + matrixIndices;
        if (firstIdxAddr < kMinValidPtr)
            return false;

        int transformIndex = 0;
        if (!Kernel::Read(static_cast<std::uint64_t>(firstIdxAddr), transformIndex))
            return false;

        int tries = 0;
        constexpr int maxTries = 50;

        while (transformIndex >= 0) {
            if (++tries == maxTries)
                break;
            if (static_cast<std::uint32_t>(transformIndex) >= kMaxTransformIndex)
                return false;

            const std::uint32_t matAddr = static_cast<std::uint32_t>(0x30 * transformIndex) + matrixList;
            if (matAddr < kMinValidPtr)
                return false;

            TMatrix tm{};
            if (!Kernel::Read(static_cast<std::uint64_t>(matAddr), tm))
                return false;

            const float rotX = tm.rotation.X;
            const float rotY = tm.rotation.Y;
            const float rotZ = tm.rotation.Z;
            const float rotW = tm.rotation.W;

            const float scaleX = result.X * tm.scale.x;
            const float scaleY = result.Y * tm.scale.y;
            const float scaleZ = result.Z * tm.scale.z;

            result.X = tm.position.x + scaleX +
                (scaleX * ((rotY * rotY * -2.0f) - (rotZ * rotZ * 2.0f))) +
                (scaleY * ((rotW * rotZ * -2.0f) - (rotY * rotX * -2.0f))) +
                (scaleZ * ((rotZ * rotX * 2.0f) - (rotW * rotY * -2.0f)));
            result.Y = tm.position.y + scaleY +
                (scaleX * ((rotX * rotY * 2.0f) - (rotW * rotZ * -2.0f))) +
                (scaleY * ((rotZ * rotZ * -2.0f) - (rotX * rotX * 2.0f))) +
                (scaleZ * ((rotW * rotX * -2.0f) - (rotZ * rotY * -2.0f)));
            result.Z = tm.position.z + scaleZ +
                (scaleX * ((rotW * rotY * -2.0f) - (rotX * rotZ * -2.0f))) +
                (scaleY * ((rotY * rotZ * 2.0f) - (rotW * rotX * -2.0f))) +
                (scaleZ * ((rotX * rotX * -2.0f) - (rotY * rotY * 2.0f)));

            const std::uint32_t nextIdxAddr = static_cast<std::uint32_t>(transformIndex * 0x4) + matrixIndices;
            if (nextIdxAddr < kMinValidPtr)
                break;
            if (!Kernel::Read(static_cast<std::uint64_t>(nextIdxAddr), transformIndex))
                return false;
        }

        if (tries == maxTries)
            return false;

        pos = result;
        return true;
    }

    bool GetNodePosition(std::uint32_t nodeTransform, Vec3& out) {
        out = Vec3{};
        if (nodeTransform < kMinValidPtr)
            return false;

        std::uint32_t transformValue = 0;
        if (!ReadPtr32(nodeTransform + 0x8, transformValue) || transformValue < kMinValidPtr)
            return false;

        return GetTransformPosition(transformValue, out);
    }

    std::string ReadUtf16String(std::uint32_t address, int chars) {
        if (address < kMinValidPtr || chars <= 0)
            return {};

        std::vector<wchar_t> buffer(static_cast<std::size_t>(chars), L'\0');
        if (!Kernel::Read(static_cast<std::uint64_t>(address), buffer.data(),
                          buffer.size() * sizeof(wchar_t)))
            return {};

        buffer.back() = L'\0';

        int len = WideCharToMultiByte(CP_UTF8, 0, buffer.data(), -1, nullptr, 0, nullptr, nullptr);
        if (len <= 1)
            return {};

        std::string out(static_cast<std::size_t>(len), '\0');
        WideCharToMultiByte(CP_UTF8, 0, buffer.data(), -1, out.data(), len, nullptr, nullptr);
        if (!out.empty() && out.back() == '\0')
            out.pop_back();

        // Strip leftover control characters.
        for (char& c : out) {
            if (c == '\r' || c == '\n')
                c = ' ';
        }
        return out;
    }

    bool ReadBone(std::uint32_t entity, std::uintptr_t offset, Vec3& out) {
        out = Vec3{};
        std::uint32_t bonePtr = 0;
        if (!ReadPtr32(entity + static_cast<std::uint32_t>(offset), bonePtr) || bonePtr < kMinValidPtr)
            return false;
        return GetNodePosition(bonePtr, out);
    }

    bool ReadEntity(std::uint32_t entity, const Vec3& mainPos, Player& player) {
        player = Player{};
        player.address = entity;

        if (!Kernel::Read(static_cast<std::uint64_t>(entity + Offsets::Player_IsDead), player.is_dead))
            return false;
        if (player.is_dead)
            return false;

        Kernel::Read(static_cast<std::uint64_t>(entity + Offsets::IsClientBot), player.is_bot);

        player.is_known = true;
        std::uint32_t avatarManager = 0;
        if (ReadPtr32(entity + static_cast<std::uint32_t>(Offsets::AvatarManager), avatarManager) &&
            avatarManager != 0) {
            std::uint32_t avatar = 0;
            if (ReadPtr32(avatarManager + static_cast<std::uint32_t>(Offsets::Avatar), avatar) &&
                avatar != 0) {
                std::uint32_t avatarData = 0;
                if (ReadPtr32(avatar + static_cast<std::uint32_t>(Offsets::Avatar_Data), avatarData) &&
                    avatarData != 0) {
                    bool is_team = false;
                    Kernel::Read(static_cast<std::uint64_t>(avatarData + Offsets::Avatar_Data_IsTeam), is_team);
                    if (is_team) {
                        player.is_known = false;
                        return false;
                    }
                }
                Kernel::Read(static_cast<std::uint64_t>(avatar + Offsets::Avatar_IsVisible), player.is_visible);
            }
        }

        // Pose / knocked check.
        std::uint32_t shadowBase = 0;
        if (ReadPtr32(entity + static_cast<std::uint32_t>(Offsets::ShadowState), shadowBase) &&
            shadowBase != 0) {
            int pose = 0;
            if (Kernel::Read(static_cast<std::uint64_t>(shadowBase + Offsets::XPose), pose)) {
                if (pose == 8) // Knocked
                    return false;
            }
        }

        // Health chain.
        std::uint32_t dataPool = 0;
        if (ReadPtr32(entity + static_cast<std::uint32_t>(Offsets::Player_Data), dataPool) &&
            dataPool != 0) {
            std::uint32_t poolObj = 0;
            if (ReadPtr32(dataPool + 0x8, poolObj) && poolObj != 0) {
                std::uint32_t weaponPool = 0;
                if (ReadPtr32(poolObj + 0x20, weaponPool) && weaponPool != 0)
                    Kernel::Read(static_cast<std::uint64_t>(weaponPool + 0x10), player.weapon_id);

                std::uint32_t healthPool = 0;
                if (ReadPtr32(poolObj + 0x10, healthPool) && healthPool != 0)
                    Kernel::Read(static_cast<std::uint64_t>(healthPool + 0x10), player.health);
            }
        }

        if (player.health <= 0)
            player.health = 100; // health offset can lag / fail on some builds

        ReadBone(entity, Offsets::Bones::Head, player.head);
        ReadBone(entity, Offsets::Bones::Root, player.root);

        // Fallbacks so ESP still shows when one bone is missing.
        Vec3 target{};
        if (!player.head.IsZero())
            target = player.head;
        else if (!player.root.IsZero())
            target = player.root;

        if (!target.IsZero() && !mainPos.IsZero()) {
            const float dx = target.X - mainPos.X;
            const float dy = target.Y - mainPos.Y;
            const float dz = target.Z - mainPos.Z;
            player.distance = static_cast<int>(std::sqrt(dx * dx + dy * dy + dz * dz) + 0.5f);
        }

        Kernel::Read(static_cast<std::uint64_t>(entity + Offsets::Player_IsFemale), player.is_female);

        std::uint32_t nameAddr = 0;
        if (ReadPtr32(entity + static_cast<std::uint32_t>(Offsets::Player_Name), nameAddr) &&
            nameAddr != 0) {
            player.name = ReadUtf16String(nameAddr + 0xC, 64);
        }

        std::uint32_t profileInfo = 0;
        if (ReadPtr32(entity + static_cast<std::uint32_t>(Offsets::LevelUp), profileInfo) &&
            profileInfo != 0) {
            Kernel::Read(static_cast<std::uint64_t>(profileInfo + 0x14), player.level);
        }

        return !player.head.IsZero() || !player.root.IsZero();
    }

    void WorkOnce() {
        Snapshot frame;
        frame.local_player = 0;

        // Publishes whatever we managed to read on EVERY exit path. Previously
        // the last match frame stayed in memory forever, which is why the ESP
        // kept drawing over the lobby after the match ended.
        struct Publisher {
            Snapshot& frame;
            bool done = false;
            explicit Publisher(Snapshot& f) : frame(f) {}
            ~Publisher() { Flush(); }
            void Flush() {
                if (done)
                    return;
                done = true;
                std::lock_guard<std::mutex> lock(s_mutex);
                frame.updated_ms = GetTickCount64();
                s_snapshot = frame;
            }
        } publish(frame);

        if (!Kernel::IsConnected() || Offsets::Il2Cpp == 0)
            return;

        std::uint32_t gameFacade = 0;
        std::uint32_t baseGameFacade = 0;

        if (Kernel::Read(static_cast<std::uint64_t>(Offsets::Il2Cpp + Offsets::InitBase), baseGameFacade) &&
            baseGameFacade != 0) {
            ReadPtr32(baseGameFacade, gameFacade);
        }
        if (!gameFacade &&
            Kernel::Read(static_cast<std::uint64_t>(Offsets::Il2Cpp + Offsets::InitBase2), baseGameFacade) &&
            baseGameFacade != 0) {
            ReadPtr32(baseGameFacade, gameFacade);
        }
        if (!gameFacade)
            return;

        std::uint32_t staticGameFacade = 0;
        if (!ReadPtr32(gameFacade + static_cast<std::uint32_t>(Offsets::StaticClass), staticGameFacade) ||
            !staticGameFacade)
            return;

        std::uint32_t currentGame = 0;
        if (!ReadPtr32(staticGameFacade, currentGame) || !currentGame)
            return;

        frame.current_game = currentGame;

        std::uint32_t currentMatch = 0;
        if (!ReadPtr32(currentGame + static_cast<std::uint32_t>(Offsets::CurrentMatch), currentMatch) ||
            !currentMatch)
            return;

        std::uint32_t localPlayer = 0;
        if (!ReadPtr32(currentMatch + static_cast<std::uint32_t>(Offsets::LocalPlayer), localPlayer) ||
            !localPlayer)
            return;

        frame.local_player = localPlayer;

        std::uint32_t mainTransform = 0;
        Vec3 mainPos{};
        if (ReadPtr32(localPlayer + static_cast<std::uint32_t>(Offsets::MainCameraTransform), mainTransform))
            GetTransformPosition(mainTransform, mainPos);

        frame.main_camera = mainPos;

        std::uint32_t followCamera = 0;
        std::uint32_t camera = 0;
        std::uint32_t cameraBase = 0;
        if (ReadPtr32(localPlayer + static_cast<std::uint32_t>(Offsets::FollowCamera), followCamera) &&
            followCamera != 0 &&
            ReadPtr32(followCamera + static_cast<std::uint32_t>(Offsets::Camera), camera) &&
            camera != 0) {
            ReadPtr32(camera + 0x8, cameraBase);
        }

        if (cameraBase) {
            Mat4 view{};
            if (Kernel::Read(static_cast<std::uint64_t>(cameraBase + Offsets::ViewMatrix), view)) {
                frame.view = view;
                frame.has_view = true;
            }
        }

        std::uint32_t dictionary = 0;
        if (!ReadPtr32(currentGame + static_cast<std::uint32_t>(Offsets::DictionaryEntities), dictionary) ||
            !dictionary)
            return;

        std::uint32_t count = 0;
        if (!ReadPtr32(dictionary + 0x10, count) || count == 0 || count > 10000)
            return;
        if (count > 300)
            count = 300;

        std::uint32_t entries = 0;
        if (!ReadPtr32(dictionary + 0xC, entries) || !entries)
            return;

        frame.players.reserve(count);
        const std::uint32_t start = entries + 0x10;

        for (std::uint32_t i = 0; i < count; ++i) {
            const std::uint32_t entry = start + i * 0x10;
            std::uint32_t entity = 0;
            if (!ReadPtr32(entry + 0xC, entity) || !entity || entity == localPlayer)
                continue;

            Player player;
            if (ReadEntity(entity, mainPos, player)) {
                if (player.name.empty())
                    player.name = "BOT";
                frame.players.push_back(std::move(player));
            }
        }

        {
            publish.Flush();
        }
    }

    void WorkerLoop() {
        while (s_running.load()) {
            WorkOnce();
            std::this_thread::sleep_for(std::chrono::milliseconds(8));
        }
    }

} // namespace

    void Start() {
        if (s_running.exchange(true))
            return;
        if (s_thread.joinable())
            s_thread.join();
        s_thread = std::thread(WorkerLoop);
    }

    void Stop() {
        s_running = false;
        if (s_thread.joinable() &&
            std::this_thread::get_id() != s_thread.get_id()) {
            s_thread.join();
        }
        std::lock_guard<std::mutex> lock(s_mutex);
        s_snapshot = Snapshot{};
    }

    bool IsRunning() {
        return s_running.load();
    }

    void GetSnapshot(Snapshot& out) {
        std::lock_guard<std::mutex> lock(s_mutex);
        out = s_snapshot;
    }

    bool GetLiveBones(std::uint32_t entity, Vec3& head, Vec3& root) {
        head = Vec3{};
        root = Vec3{};
        if (entity < kMinValidPtr)
            return false;

        const bool ok_head = ReadBone(entity, Offsets::Bones::Head, head);
        const bool ok_root = ReadBone(entity, Offsets::Bones::Root, root);
        return ok_head || ok_root;
    }

    bool WorldToScreen(const Mat4& view, const Vec3& pos, int width, int height,
                       float& out_x, float& out_y) {
        out_x = -1.0f;
        out_y = -1.0f;

        if (width <= 0 || height <= 0)
            return false;

        const float v9  = (pos.X * view.m00) + (pos.Y * view.m10) + (pos.Z * view.m20) + view.m30;
        const float v10 = (pos.X * view.m01) + (pos.Y * view.m11) + (pos.Z * view.m21) + view.m31;
        const float v12 = (pos.X * view.m03) + (pos.Y * view.m13) + (pos.Z * view.m23) + view.m33;

        if (v12 < 0.01f)
            return false;

        const float halfW = static_cast<float>(width) * 0.5f;
        const float halfH = static_cast<float>(height) * 0.5f;

        out_x = halfW + (halfW * v9) / v12;
        out_y = halfH - (halfH * v10) / v12;
        return true;
    }

} // namespace EspData
