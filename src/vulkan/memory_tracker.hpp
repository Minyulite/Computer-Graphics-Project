#pragma once
#include <array>
#include <cstdint>
#include <mutex>

namespace winding {
enum class MemoryKind : unsigned { working,input_mesh,acceleration,display,count };
struct MemorySnapshot {
    std::uint64_t live=0,peak=0,device_live=0,device_peak=0,overhead_peak=0,device_overhead_peak=0;
    std::uint64_t allocations=0,frees=0;
    std::array<std::uint64_t,4> by_kind{},device_by_kind{};
};
// Application-owned VkDeviceMemory allocation sizes, not driver-internal or
// swapchain allocations. Input mesh storage is excluded from overhead peaks.
class MemoryTracker {
public:
    void allocate(std::uint64_t bytes,bool device_local,MemoryKind kind);
    void release(std::uint64_t bytes,bool device_local,MemoryKind kind) noexcept;
    MemorySnapshot snapshot() const;
    void reset_peaks();
private:
    mutable std::mutex mutex_;
    MemorySnapshot value_;
};
} // namespace winding
