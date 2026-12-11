#include "kernel_structs.hpp"

#include <algorithm>
#include <cctype>
#include <iomanip>
#include <sstream>

namespace externaltest {

static_assert(sizeof(void*) == 8, "Build ExternalSdk as x64.");
static_assert(offsetof(GuestVmAreaStruct, vm_flags) == 0x50, "GuestVmAreaStruct.vm_flags offset mismatch");
static_assert(offsetof(GuestVmAreaStruct, vm_pgoff) == 0x98, "GuestVmAreaStruct.vm_pgoff offset mismatch");
static_assert(offsetof(GuestVmAreaStruct, vm_file) == 0xA0, "GuestVmAreaStruct.vm_file offset mismatch");

std::string Hex(std::uint64_t value) {
    return utility::hex(value);
}

std::string HexLower(std::uint64_t value, std::size_t min_width) {
    return utility::hex_lower(value, min_width);
}

std::string ToLowerAscii(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return value;
}

std::size_t BoundedStrLen(const char* text, std::size_t limit) {
    return utility::bounded_str_len(text, limit);
}

std::string SanitizeGuestString(std::string value) {
    return utility::sanitize_guest_string(std::move(value));
}

std::string BasenameFromPath(std::string_view path) {
    if (path.empty()) {
        return {};
    }
    const auto pos = path.find_last_of("/\\");
    if (pos == std::string_view::npos) {
        return std::string(path);
    }
    if (pos + 1 >= path.size()) {
        return {};
    }
    return std::string(path.substr(pos + 1));
}

bool EqualsCaseInsensitive(std::string_view left, std::string_view right) {
    return utility::equals_case_insensitive(left, right);
}

bool ContainsCaseInsensitive(std::string_view haystack, std::string_view needle) {
    return utility::contains_case_insensitive(haystack, needle);
}

bool MatchesTaskCommFilter(std::string_view task_comm, std::string_view wanted_process_name) {
    return utility::matches_task_name(task_comm, wanted_process_name);
}

bool MatchesLibraryFilter(std::string_view library_name, std::string_view wanted_library_name) {
    return utility::matches_library_name(library_name, wanted_library_name);
}

bool MapRecordMatchesFilter(const MapRecord& record, std::string_view wanted_library_name) {
    if (wanted_library_name.empty()) {
        return true;
    }
    return MatchesLibraryFilter(record.name, wanted_library_name) ||
           MatchesLibraryFilter(record.path, wanted_library_name);
}

std::string FormatVmPerms(std::uint64_t vm_flags) {
    std::string perms = "----";
    if ((vm_flags & 0x1ULL) != 0) {
        perms[0] = 'r';
    }
    if ((vm_flags & 0x2ULL) != 0) {
        perms[1] = 'w';
    }
    if ((vm_flags & 0x4ULL) != 0) {
        perms[2] = 'x';
    }
    perms[3] = (vm_flags & 0x8ULL) != 0 ? 's' : 'p';
    return perms;
}

std::uint64_t VmPgoffBytes(std::uint64_t vm_pgoff) {
    return vm_pgoff << 12;
}

std::string DisplayMapName(const MapRecord& record) {
    if (!record.path.empty()) {
        return record.path;
    }
    if (!record.name.empty()) {
        return record.name;
    }
    if (record.file_backed) {
        return "[unnamed_file_map]";
    }
    if ((record.vm_flags & 0x100ULL) != 0) {
        return "[stack]";
    }
    return "[anonymous]";
}

std::string FormatMapsLine(const MapRecord& record) {
    std::ostringstream out;
    out << HexLower(record.vm_start)
        << "-" << HexLower(record.vm_end)
        << " " << FormatVmPerms(record.vm_flags)
        << " " << HexLower(VmPgoffBytes(record.vm_pgoff), 8)
        << " 00:00 "
        << std::dec << record.inode
        << " " << DisplayMapName(record);
    return out.str();
}

bool TryConvertKernelVirtualToPhysical(std::uint64_t kernel_va, std::uint64_t& out_phys) {
    return utility::try_convert_kernel_virtual_to_physical(kernel_va, out_phys);
}

bool IsLikelyGuestKernelPointer(std::uint64_t value) {
    return utility::is_likely_guest_kernel_pointer(value);
}

}  // namespace externaltest
