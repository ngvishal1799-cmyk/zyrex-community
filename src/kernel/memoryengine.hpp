#pragma once

#include "memory_platform.hpp"

#include <windows.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>

namespace externaltest {

struct ModuleInfo {
    std::wstring name;
    std::wstring path;
    std::uint64_t base = 0;
    std::uint32_t size = 0;
};

struct AutoVmInfo {
    std::uint64_t pvm = 0;
    std::uint64_t pvcpu0 = 0;
    std::uint32_t cpu_count = 0;
    std::uint64_t read_counter = 0;
    std::uint64_t region_size = 0;
};

struct TranslationResult {
    std::uint64_t translated_phys = 0;
    std::uint64_t host_ptr = 0;
};

class MemoryEngine {
public:
    MemoryEngine();
    ~MemoryEngine();

    MemoryEngine(const MemoryEngine&) = delete;
    MemoryEngine& operator=(const MemoryEngine&) = delete;

    bool Initialize(bool verbose = false);
    void Shutdown();
    bool IsInitialized() const;
    const std::string& last_init_error() const;

    HANDLE process() const;
    DWORD process_id() const;
    const ModuleInfo& module() const;
    const AutoVmInfo& auto_vm() const;
    std::uint64_t pvm() const;
    std::uint64_t pvcpu() const;
    void ClearRuntimeCaches();

    std::optional<TranslationResult> ResolveGuestPhysical(std::uint64_t guest_phys, bool verbose = false);
    bool ReadGuestPhysicalBytes(std::uint64_t guest_phys, void* buffer, std::size_t size, bool verbose = false);
    bool WriteGuestPhysicalBytes(std::uint64_t guest_phys, const void* buffer, std::size_t size, bool verbose = false);
    bool ReadGuestKernelBytes(std::uint64_t kernel_va, void* buffer, std::size_t size, bool verbose = false);
    bool WriteGuestKernelBytes(std::uint64_t kernel_va, const void* buffer, std::size_t size, bool verbose = false);
    std::optional<std::string> ReadGuestKernelCStringBounded(std::uint64_t kernel_va,
                                                             std::size_t max_chars,
                                                             bool verbose = false);
    std::optional<std::string> ReadGuestKernelString(std::uint64_t kernel_va,
                                                     std::size_t size,
                                                     bool verbose = false);
    std::optional<std::uint64_t> ReadMmCr3Exact(std::uint64_t mm_va, bool verbose = false);
    std::optional<std::uint64_t> TranslateGuestVa64ByCr3(std::uint64_t guest_cr3,
                                                         std::uint64_t guest_va,
                                                         bool verbose = false);
    bool ReadGuestUserBytesByCr3(std::uint64_t guest_cr3,
                                 std::uint64_t guest_va,
                                 void* buffer,
                                 std::size_t size,
                                 bool verbose = false);
    bool WriteGuestUserBytesByCr3(std::uint64_t guest_cr3,
                                  std::uint64_t guest_va,
                                  const void* buffer,
                                  std::size_t size,
                                  bool verbose = false);
    std::optional<std::string> ReadGuestUserCStringByCr3(std::uint64_t guest_cr3,
                                                         std::uint64_t guest_va,
                                                         std::size_t max_chars,
                                                         bool verbose = false);
    bool ReadGVA(std::uint64_t guest_cr3,
                 std::uint64_t guest_va,
                 void* buffer,
                 std::size_t size,
                 bool verbose = false);
    bool WriteGVA(std::uint64_t guest_cr3,
                  std::uint64_t guest_va,
                  const void* buffer,
                  std::size_t size,
                  bool verbose = false);

    template <typename T>
    bool ReadGuestPhysicalObject(std::uint64_t guest_phys, T& out_value, bool verbose = false) {
        static_assert(std::is_trivially_copyable_v<T>, "ReadGuestPhysicalObject requires a POD-like type");
        return ReadGuestPhysicalBytes(guest_phys, &out_value, sizeof(T), verbose);
    }

    template <typename T>
    bool ReadGuestKernelObject(std::uint64_t kernel_va, T& out_value, bool verbose = false) {
        static_assert(std::is_trivially_copyable_v<T>, "ReadGuestKernelObject requires a POD-like type");
        return ReadGuestKernelBytes(kernel_va, &out_value, sizeof(T), verbose);
    }

    template <typename T>
    bool ReadGuestUserObjectByCr3(std::uint64_t guest_cr3, std::uint64_t guest_va, T& out_value, bool verbose = false) {
        static_assert(std::is_trivially_copyable_v<T>, "ReadGuestUserObjectByCr3 requires a POD-like type");
        return ReadGuestUserBytesByCr3(guest_cr3, guest_va, &out_value, sizeof(T), verbose);
    }

    template <typename T>
    bool WriteGuestUserObjectByCr3(std::uint64_t guest_cr3, std::uint64_t guest_va, const T& value, bool verbose = false) {
        static_assert(std::is_trivially_copyable_v<T>, "WriteGuestUserObjectByCr3 requires a POD-like type");
        return WriteGuestUserBytesByCr3(guest_cr3, guest_va, &value, sizeof(T), verbose);
    }

    template <typename T>
    bool ReadGVA(std::uint64_t guest_cr3, std::uint64_t guest_va, T& out_value, bool verbose = false) {
        static_assert(std::is_trivially_copyable_v<T>, "ReadGVA requires a POD-like type");
        return ReadGVA(guest_cr3, guest_va, &out_value, sizeof(T), verbose);
    }

    template <typename T>
    bool WriteGVA(std::uint64_t guest_cr3, std::uint64_t guest_va, const T& value, bool verbose = false) {
        static_assert(std::is_trivially_copyable_v<T>, "WriteGVA requires a POD-like type");
        return WriteGVA(guest_cr3, guest_va, &value, sizeof(T), verbose);
    }

    mem::c_memory_engine& impl();
    const mem::c_memory_engine& impl() const;

private:
    void RefreshCachedInfo();

    std::unique_ptr<mem::c_memory_engine> impl_;
    ModuleInfo module_cache_{};
    AutoVmInfo auto_vm_cache_{};
    std::string last_init_error_{};
};

}  // namespace externaltest
