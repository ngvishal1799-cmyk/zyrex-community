#pragma once

#include "memory_platform.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace externaltest {

using GuestListHead = kernel::c_guest_list_head;
using GuestQstr = kernel::c_guest_qstr;
using GuestPath = kernel::c_guest_path;
using GuestVfsMount = kernel::c_guest_vfs_mount;
using GuestMount = kernel::c_guest_mount;
using GuestDentry = kernel::c_guest_dentry;
using GuestFile = kernel::c_guest_file;
using GuestInode = kernel::c_guest_inode;
using GuestMmStruct = kernel::c_guest_mm_struct;
using GuestTaskStruct = kernel::c_guest_task_struct;

struct GuestVmAreaStruct {
    std::uint64_t vm_start = 0;
    std::uint64_t vm_end = 0;
    std::uint64_t vm_next = 0;
    std::uint8_t pad0[0x38]{};
    std::uint64_t vm_flags = 0;
    std::uint8_t pad1[0x40]{};
    std::uint64_t vm_pgoff = 0;
    std::uint64_t vm_file = 0;
};

struct MapRecord {
    std::string name;
    std::string path;
    std::uint64_t vm_start = 0;
    std::uint64_t vm_end = 0;
    std::uint64_t vm_flags = 0;
    std::uint64_t vm_pgoff = 0;
    std::uint64_t vm_file = 0;
    std::uint64_t inode = 0;
    bool file_backed = false;
};

struct ExactFileNameInfo {
    bool file_read_ok = false;
    bool dentry_read_ok = false;
    std::string leaf_name;
    std::string full_path;
    std::uint64_t file_mnt = 0;
    std::uint64_t file_dentry = 0;
    std::uint64_t file_inode = 0;
    std::uint64_t inode = 0;
};

struct TaskSnapshot {
    std::uint64_t task_va = 0;
    std::uint64_t tasks_next = 0;
    std::uint64_t tasks_prev = 0;
    std::uint64_t mm = 0;
    std::uint64_t active_mm = 0;
    std::uint32_t pid = 0;
    std::uint32_t tgid = 0;
    std::string comm;
    std::string cmdline;
};

inline constexpr std::uint64_t kInitTaskGuestVa = kernel::k_init_task;
inline constexpr std::uint64_t kLinuxDirectMapBase = offsets::linux_direct_map_base;
inline constexpr std::uint64_t kLinuxDirectMapEnd = offsets::linux_direct_map_end;
inline constexpr std::uint64_t kLinuxLegacyDirectMapBase = offsets::linux_legacy_direct_map_base;
inline constexpr std::uint64_t kLinuxLegacyDirectMapEnd = offsets::linux_legacy_direct_map_end;
inline constexpr std::uint64_t kLinuxKernelImageBase = offsets::linux_kernel_image_base;
inline constexpr std::uint64_t kLinuxKernelImageEnd = offsets::linux_kernel_image_end;

std::string Hex(std::uint64_t value);
std::string HexLower(std::uint64_t value, std::size_t min_width = 0);
std::string ToLowerAscii(std::string value);
std::size_t BoundedStrLen(const char* text, std::size_t limit);
std::string SanitizeGuestString(std::string value);
std::string BasenameFromPath(std::string_view path);
bool EqualsCaseInsensitive(std::string_view left, std::string_view right);
bool ContainsCaseInsensitive(std::string_view haystack, std::string_view needle);
bool MatchesTaskCommFilter(std::string_view task_comm, std::string_view wanted_process_name);
bool MatchesLibraryFilter(std::string_view library_name, std::string_view wanted_library_name);
bool MapRecordMatchesFilter(const MapRecord& record, std::string_view wanted_library_name);
std::string FormatVmPerms(std::uint64_t vm_flags);
std::uint64_t VmPgoffBytes(std::uint64_t vm_pgoff);
std::string DisplayMapName(const MapRecord& record);
std::string FormatMapsLine(const MapRecord& record);
bool TryConvertKernelVirtualToPhysical(std::uint64_t kernel_va, std::uint64_t& out_phys);
bool IsLikelyGuestKernelPointer(std::uint64_t value);

}  // namespace externaltest
