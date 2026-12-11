#pragma once
// ============================================================================
//  Kernel bridge (ADB / BlueStacks VM attach)
//  Ported from D:\ff-india: the same kernel task-walk + CR3 + libil2cpp
//  discovery flow that powers the "ADB Connect" switch there.
// ============================================================================

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <type_traits>

namespace Kernel {

    enum class State {
        Idle = 0,
        Connecting,
        Connected,
        Failed
    };

    struct Status {
        State state = State::Idle;
        std::string message = "Kernel offline";
        std::string package = "com.dts.freefiremax";
        std::string device = "BlueStacks (HD-Player.exe)";
        std::uint32_t pid = 0;
        std::uint64_t cr3 = 0;
        std::uint64_t il2cpp_base = 0;
        int version_index = 3; // Free Fire MAX
    };

    // Start connecting on a worker thread. Safe to call every frame.
    bool Start(int version_index = 3);
    // Disconnect and release the emulator memory context.
    void Stop();

    bool IsConnected();
    bool IsBusy();

    Status GetStatus();

    // Guest virtual address access (uses the attached game CR3).
    bool Read(std::uint64_t guest_va, void* buffer, std::size_t size);
    bool Write(std::uint64_t guest_va, const void* buffer, std::size_t size);

    template <typename T>
    bool Read(std::uint64_t guest_va, T& out_value) {
        static_assert(std::is_trivially_copyable_v<T>, "Kernel::Read requires a POD-like type");
        return Read(guest_va, &out_value, sizeof(T));
    }

    template <typename T>
    T ReadS(std::uint64_t guest_va) {
        static_assert(std::is_trivially_copyable_v<T>, "Kernel::ReadS requires a POD-like type");
        T value{};
        Read(guest_va, &value, sizeof(T));
        return value;
    }

    template <typename T>
    bool Write(std::uint64_t guest_va, const T& value) {
        static_assert(std::is_trivially_copyable_v<T>, "Kernel::Write requires a POD-like type");
        return Write(guest_va, &value, sizeof(T));
    }

    // Convenience read of a guest pointer.
    std::uint64_t ReadPtr(std::uint64_t guest_va);

    // Last status text without copying the whole struct.
    const char* StateLabel(State state);

} // namespace Kernel
