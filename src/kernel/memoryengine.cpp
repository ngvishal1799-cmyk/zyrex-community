#include "memoryengine.hpp"

namespace externaltest {
namespace {

ModuleInfo ConvertModuleInfo(const mem::c_module_info& source) {
    ModuleInfo info{};
    info.name = source.name;
    info.path = source.path;
    info.base = source.base;
    info.size = source.size;
    return info;
}

AutoVmInfo ConvertVmInfo(const mem::c_vm_info& source) {
    AutoVmInfo info{};
    info.pvm = source.pvm;
    info.pvcpu0 = source.pvcpu_0;
    info.cpu_count = source.cpu_count;
    info.read_counter = source.read_counter;
    info.region_size = source.region_size;
    return info;
}

}  // namespace

MemoryEngine::MemoryEngine() : impl_(std::make_unique<mem::c_memory_engine>()) {
}

MemoryEngine::~MemoryEngine() = default;

bool MemoryEngine::Initialize(bool verbose) {
    last_init_error_.clear();
    if (impl_->initialize(verbose)) {
        RefreshCachedInfo();
        return true;
    }

    RefreshCachedInfo();
    if (!impl_->last_error().empty()) {
        last_init_error_ = impl_->last_error();
    } else {
        last_init_error_ = "Initialization failed";
    }
    return false;
}

void MemoryEngine::Shutdown() {
    impl_->shutdown();
    RefreshCachedInfo();
    last_init_error_.clear();
}

bool MemoryEngine::IsInitialized() const {
    return impl_->is_initialized();
}

const std::string& MemoryEngine::last_init_error() const {
    return last_init_error_;
}

HANDLE MemoryEngine::process() const {
    return impl_->process();
}

DWORD MemoryEngine::process_id() const {
    return impl_->process_id();
}

const ModuleInfo& MemoryEngine::module() const {
    return module_cache_;
}

const AutoVmInfo& MemoryEngine::auto_vm() const {
    return auto_vm_cache_;
}

std::uint64_t MemoryEngine::pvm() const {
    return impl_->pvm();
}

std::uint64_t MemoryEngine::pvcpu() const {
    return impl_->pvcpu();
}

void MemoryEngine::ClearRuntimeCaches() {
    impl_->clear_runtime_caches();
}

std::optional<TranslationResult> MemoryEngine::ResolveGuestPhysical(std::uint64_t guest_phys, bool verbose) {
    const auto result = impl_->resolve_guest_physical(guest_phys, verbose);
    if (!result.has_value()) {
        return std::nullopt;
    }

    TranslationResult out{};
    out.translated_phys = result->guest_physical;
    out.host_ptr = result->host_pointer;
    return out;
}

bool MemoryEngine::ReadGuestPhysicalBytes(std::uint64_t guest_phys, void* buffer, std::size_t size, bool verbose) {
    return impl_->read_guest_physical(guest_phys, buffer, size, verbose);
}

bool MemoryEngine::WriteGuestPhysicalBytes(std::uint64_t guest_phys, const void* buffer, std::size_t size, bool verbose) {
    return impl_->write_guest_physical(guest_phys, buffer, size, verbose);
}

bool MemoryEngine::ReadGuestKernelBytes(std::uint64_t kernel_va, void* buffer, std::size_t size, bool verbose) {
    return impl_->read_guest_kernel(kernel_va, buffer, size, verbose);
}

bool MemoryEngine::WriteGuestKernelBytes(std::uint64_t kernel_va, const void* buffer, std::size_t size, bool verbose) {
    return impl_->write_guest_kernel(kernel_va, buffer, size, verbose);
}

std::optional<std::string> MemoryEngine::ReadGuestKernelCStringBounded(std::uint64_t kernel_va,
                                                                       std::size_t max_chars,
                                                                       bool verbose) {
    return impl_->read_guest_kernel_c_string(kernel_va, max_chars, verbose);
}

std::optional<std::string> MemoryEngine::ReadGuestKernelString(std::uint64_t kernel_va,
                                                               std::size_t size,
                                                               bool verbose) {
    return impl_->read_guest_kernel_string(kernel_va, size, verbose);
}

std::optional<std::uint64_t> MemoryEngine::ReadMmCr3Exact(std::uint64_t mm_va, bool verbose) {
    return impl_->read_mm_cr3(mm_va, verbose);
}

std::optional<std::uint64_t> MemoryEngine::TranslateGuestVa64ByCr3(std::uint64_t guest_cr3,
                                                                   std::uint64_t guest_va,
                                                                   bool verbose) {
    return impl_->translate_guest_va(guest_cr3, guest_va, verbose);
}

bool MemoryEngine::ReadGuestUserBytesByCr3(std::uint64_t guest_cr3,
                                           std::uint64_t guest_va,
                                           void* buffer,
                                           std::size_t size,
                                           bool verbose) {
    return impl_->read_guest_user(guest_cr3, guest_va, buffer, size, verbose);
}

bool MemoryEngine::WriteGuestUserBytesByCr3(std::uint64_t guest_cr3,
                                            std::uint64_t guest_va,
                                            const void* buffer,
                                            std::size_t size,
                                            bool verbose) {
    return impl_->write_guest_user(guest_cr3, guest_va, buffer, size, verbose);
}

std::optional<std::string> MemoryEngine::ReadGuestUserCStringByCr3(std::uint64_t guest_cr3,
                                                                   std::uint64_t guest_va,
                                                                   std::size_t max_chars,
                                                                   bool verbose) {
    return impl_->read_guest_user_c_string(guest_cr3, guest_va, max_chars, verbose);
}

bool MemoryEngine::ReadGVA(std::uint64_t guest_cr3,
                           std::uint64_t guest_va,
                           void* buffer,
                           std::size_t size,
                           bool verbose) {
    return impl_->read_gva(guest_cr3, guest_va, buffer, size, verbose);
}

bool MemoryEngine::WriteGVA(std::uint64_t guest_cr3,
                            std::uint64_t guest_va,
                            const void* buffer,
                            std::size_t size,
                            bool verbose) {
    return impl_->write_gva(guest_cr3, guest_va, buffer, size, verbose);
}

mem::c_memory_engine& MemoryEngine::impl() {
    return *impl_;
}

const mem::c_memory_engine& MemoryEngine::impl() const {
    return *impl_;
}

void MemoryEngine::RefreshCachedInfo() {
    module_cache_ = ConvertModuleInfo(impl_->module());
    auto_vm_cache_ = ConvertVmInfo(impl_->vm_info());
}

}  // namespace externaltest
