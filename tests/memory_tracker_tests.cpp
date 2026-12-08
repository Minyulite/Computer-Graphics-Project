#include "vulkan/memory_tracker.hpp"
#include <stdexcept>
#include <iostream>
void require(bool ok) { if (!ok) throw std::runtime_error("Memory accounting mismatch."); }
int main() {
    winding::MemoryTracker tracker;
    using K=winding::MemoryKind;
    tracker.allocate(100,true,K::input_mesh);
    tracker.allocate(30,true,K::acceleration);
    tracker.allocate(20,false,K::working);
    auto m=tracker.snapshot();
    require(m.live==150 && m.peak==150 && m.device_live==130 && m.overhead_peak==50 && m.device_overhead_peak==30);
    tracker.release(30,true,K::acceleration);
    require(tracker.snapshot().device_peak==130);
    tracker.reset_peaks(); m=tracker.snapshot();
    require(m.peak==120 && m.device_peak==100 && m.overhead_peak==20 && m.device_overhead_peak==0);
    tracker.allocate(40,true,K::display); tracker.release(100,true,K::input_mesh);
    tracker.release(20,false,K::working); tracker.release(40,true,K::display);
    m=tracker.snapshot();
    require(m.live==0 && m.device_live==0 && m.allocations==4 && m.frees==4 && m.overhead_peak==60 && m.device_overhead_peak==40);
    for (auto n:m.by_kind) require(n==0);
    std::cout<<"Allocation peaks, input exclusion, heap classification and reset passed.\n";
}
