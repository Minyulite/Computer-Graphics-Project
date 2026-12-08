#pragma once
#include "vulkan/submission.hpp"
#include <array>

namespace winding {
// Groups bounded dispatches, retaining explicit phase barriers and timestamps.
// Destruction discards any recorded but unsubmitted work (e.g. cancellation).
class DispatchBatch {
public:
    DispatchBatch(Submission& submission,std::uint32_t limit):submission_(submission),limit_(limit) {
        if (!limit || limit>256) throw std::runtime_error("Dispatch submission limit must be 1..256.");
    }
    template<class Record> void record(unsigned phase,Record record,bool dispatch=true) {
        if (phase>=phase_ms.size()) throw std::runtime_error("Invalid GPU phase.");
        if (!open_) { commands_=submission_.begin(); phases_={phase}; open_=true; }
        else if (phases_.back()!=phase) { submission_.mark(); phases_.push_back(phase); }
        record(commands_); if (dispatch) ++dispatches; ++pending_;
        if (pending_==limit_) flush();
    }
    void flush() {
        if (!open_) return;
        compute_ms+=submission_.finish(); ++submissions;
        const auto& ms=submission_.intervals();
        if (ms.size()!=phases_.size()) throw std::runtime_error("GPU phase timestamp counts disagree.");
        for (std::size_t i=0;i<ms.size();++i) phase_ms[phases_[i]]+=ms[i];
        open_=false; pending_=0;
    }
    std::array<double,8> phase_ms{};
    double compute_ms=0;
    std::uint64_t dispatches=0,submissions=0;
private:
    Submission& submission_;
    std::uint32_t limit_,pending_=0;
    bool open_=false;
    VkCommandBuffer commands_{};
    std::vector<unsigned> phases_;
};
} // namespace winding
