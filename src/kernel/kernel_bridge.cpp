#include "kernel_bridge.hpp"
#include "offsets.hpp"
#include "RuntimeEnvironment.hpp"
#include "gva_memory_bridge.hpp"

#include <atomic>
#include <thread>

namespace Kernel {
namespace {

    std::mutex                   g_StateMutex;
    std::mutex                   g_ApiMutex;
    Status                       g_Status;
    std::thread                  g_Worker;
    std::atomic<bool>            g_StopRequested{ false };
    std::atomic<bool>            g_WorkerRunning{ false };

    externaltest::RuntimeEnvironment g_Runtime;
    externaltest::GvaMemoryBridge    g_Bridge;

    void SetStatus(State state, const std::string& message) {
        std::lock_guard<std::mutex> lock(g_StateMutex);
        g_Status.state = state;
        g_Status.message = message;
    }

    void SetStatusConnected(std::uint32_t pid,
                            std::uint64_t cr3,
                            std::uint64_t il2cpp_base,
                            const std::string& package,
                            int version_index) {
        std::lock_guard<std::mutex> lock(g_StateMutex);
        g_Status.state = State::Connected;
        g_Status.message = "Kernel attached & active";
        g_Status.pid = pid;
        g_Status.cr3 = cr3;
        g_Status.il2cpp_base = il2cpp_base;
        g_Status.package = package;
        g_Status.version_index = version_index;
    }

} // namespace

    const char* StateLabel(State state) {
        switch (state) {
        case State::Idle:       return "OFFLINE";
        case State::Connecting: return "CONNECTING";
        case State::Connected:  return "CONNECTED";
        case State::Failed:     return "FAILED";
        default:                return "UNKNOWN";
        }
    }

    bool Start(int version_index) {
        bool expected = false;
        if (!g_WorkerRunning.compare_exchange_strong(expected, true))
            return false;

        g_StopRequested = false;

        {
            std::lock_guard<std::mutex> lock(g_StateMutex);
            g_Status.state = State::Connecting;
            g_Status.message = "Connecting to emulator...";
            g_Status.version_index = version_index;
            g_Status.package = Offsets::GetPackageForVersion(version_index);
        }

        if (g_Worker.joinable())
            g_Worker.join();

        g_Worker = std::thread([version_index]() {
            Offsets::LoadFF_x32(version_index);

            auto& memory = g_Runtime.Memory();
            auto& maps   = g_Runtime.Maps();

            std::string fail_reason;
            bool connected = false;
            std::uint32_t pid = 0;
            std::uint64_t cr3 = 0;
            std::uint64_t il2cpp_base = 0;

            if (memory.Initialize(true)) {
                if (g_StopRequested.load()) {
                    memory.Shutdown();
                    g_WorkerRunning = false;
                    return;
                }

                const char* selected_package = Offsets::GetPackageForVersion(version_index);
                auto task_opt = maps.FindTargetTask(selected_package, false);
                if (!task_opt.has_value())
                    task_opt = maps.FindTargetTask("com.dts.freefiremax", false);
                if (!task_opt.has_value())
                    task_opt = maps.FindTargetTask("com.garena.game.ffi", false);
                if (!task_opt.has_value())
                    task_opt = maps.FindTargetTask("freefire", false);

                if (task_opt.has_value()) {
                    const auto& task = *task_opt;
                    pid = task.pid;

                    auto task_cr3 = maps.GetTaskCr3(task, false);
                    if (task_cr3.has_value() && *task_cr3 >= 0x1000) {
                        cr3 = *task_cr3;

                        auto il2cpp_maps = maps.GetTaskMaps(task, "libil2cpp.so", false);
                        if (!il2cpp_maps.empty()) {
                            il2cpp_base = il2cpp_maps.front().vm_start;

                            {
                                std::lock_guard<std::mutex> lock(g_ApiMutex);
                                g_Bridge.Attach(&memory, cr3);
                                g_Bridge.ClearTranslationCaches();
                            }
                            Offsets::Il2Cpp = static_cast<std::uintptr_t>(il2cpp_base);
                            connected = true;
                        } else {
                            fail_reason = "libil2cpp.so not found";
                        }
                    } else {
                        fail_reason = "CR3 scan failed";
                    }
                } else {
                    fail_reason = "Game process not found";
                }

                if (!connected)
                    memory.Shutdown();
            } else {
                fail_reason = memory.last_init_error();
                if (fail_reason.empty())
                    fail_reason = "Emulator memory init failed";
            }

            if (connected && !g_StopRequested.load()) {
                SetStatusConnected(pid, cr3, il2cpp_base,
                                   Offsets::GetPackageForVersion(version_index),
                                   version_index);
            } else {
                {
                    std::lock_guard<std::mutex> lock(g_ApiMutex);
                    g_Bridge.Attach(nullptr, 0);
                }
                SetStatus(State::Failed, "Failed: " + fail_reason);
            }

            g_WorkerRunning = false;
        });

        return true;
    }

    void Stop() {
        g_StopRequested = true;

        {
            std::lock_guard<std::mutex> lock(g_ApiMutex);
            g_Bridge.Attach(nullptr, 0);
        }
        Offsets::Il2Cpp = 0;

        if (g_Worker.joinable() && std::this_thread::get_id() != g_Worker.get_id())
            g_Worker.join();

        // If no worker is running any more, release the VM context.
        if (!g_WorkerRunning.load()) {
            g_Runtime.Memory().Shutdown();
        }

        {
            std::lock_guard<std::mutex> lock(g_StateMutex);
            g_Status.state = State::Idle;
            g_Status.message = "Kernel stopped";
            g_Status.pid = 0;
            g_Status.cr3 = 0;
            g_Status.il2cpp_base = 0;
        }
    }

    bool IsConnected() {
        std::lock_guard<std::mutex> lock(g_StateMutex);
        return g_Status.state == State::Connected;
    }

    bool IsBusy() {
        std::lock_guard<std::mutex> lock(g_StateMutex);
        return g_Status.state == State::Connecting;
    }

    Status GetStatus() {
        std::lock_guard<std::mutex> lock(g_StateMutex);
        return g_Status;
    }

    bool Read(std::uint64_t guest_va, void* buffer, std::size_t size) {
        if (buffer == nullptr || size == 0 || guest_va < 0x1000)
            return false;
        std::lock_guard<std::mutex> lock(g_ApiMutex);
        if (!g_Bridge.IsReady())
            return false;
        return g_Bridge.ReadArray(guest_va, buffer, size, false);
    }

    bool Write(std::uint64_t guest_va, const void* buffer, std::size_t size) {
        if (buffer == nullptr || size == 0 || guest_va < 0x1000)
            return false;
        std::lock_guard<std::mutex> lock(g_ApiMutex);
        if (!g_Bridge.IsReady())
            return false;
        return g_Bridge.WriteArray(guest_va, buffer, size, false);
    }

    std::uint64_t ReadPtr(std::uint64_t guest_va) {
        return ReadS<std::uint64_t>(guest_va);
    }

} // namespace Kernel
