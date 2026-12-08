#include "vulkan/memory_tracker.hpp"
#include <algorithm>
#include <cassert>

namespace winding {
void MemoryTracker::allocate(std::uint64_t bytes,bool local,MemoryKind kind) {
    std::lock_guard lock(mutex_); auto& v=value_; const auto k=unsigned(kind);
    assert(k<v.by_kind.size()); v.live+=bytes; v.by_kind[k]+=bytes; ++v.allocations;
    if (local) { v.device_live+=bytes; v.device_by_kind[k]+=bytes; }
    v.peak=std::max(v.peak,v.live); v.device_peak=std::max(v.device_peak,v.device_live);
    v.overhead_peak=std::max(v.overhead_peak,v.live-v.by_kind[unsigned(MemoryKind::input_mesh)]);
    v.device_overhead_peak=std::max(v.device_overhead_peak,v.device_live-v.device_by_kind[unsigned(MemoryKind::input_mesh)]);
}
void MemoryTracker::release(std::uint64_t bytes,bool local,MemoryKind kind) noexcept {
    std::lock_guard lock(mutex_); auto& v=value_; const auto k=unsigned(kind);
    assert(k<v.by_kind.size() && v.by_kind[k]>=bytes && v.live>=bytes);
    v.live-=bytes; v.by_kind[k]-=bytes; ++v.frees;
    if (local) { assert(v.device_live>=bytes && v.device_by_kind[k]>=bytes); v.device_live-=bytes; v.device_by_kind[k]-=bytes; }
}
MemorySnapshot MemoryTracker::snapshot() const { std::lock_guard lock(mutex_); return value_; }
void MemoryTracker::reset_peaks() {
    std::lock_guard lock(mutex_); auto& v=value_; v.peak=v.live; v.device_peak=v.device_live;
    v.overhead_peak=v.live-v.by_kind[unsigned(MemoryKind::input_mesh)];
    v.device_overhead_peak=v.device_live-v.device_by_kind[unsigned(MemoryKind::input_mesh)];
}
} // namespace winding
