#pragma once
#include "vulkan/context.hpp"
#include <vector>

namespace winding {
// One synchronous submission at a time; the context and all referenced buffers
// must outlive it. The caller serializes access to the shared Vulkan queue.
class Submission {
public:
    explicit Submission(const VulkanContext& context,std::uint32_t timestamp_capacity=2);
    ~Submission();
    Submission(const Submission&) = delete;
    Submission& operator=(const Submission&) = delete;
    VkCommandBuffer begin();
    double finish(); // GPU milliseconds between timestamp writes.
    void mark(); // Delimits a phase within a batched submission.
    const std::vector<double>& intervals() const { return intervals_; }
    std::uint64_t count() const { return submissions_; }
private:
    void cleanup() noexcept;
    const VulkanContext& context_;
    VkCommandPool pool_{};
    VkCommandBuffer commands_{};
    VkFence fence_{};
    VkQueryPool timestamps_{};
    bool pending_ = false;
    std::uint32_t capacity_=2,next_=0;
    std::uint64_t submissions_=0;
    std::vector<double> intervals_;
};
void memory_barrier(VkCommandBuffer commands, VkPipelineStageFlags2 source, VkAccessFlags2 source_access,
                    VkPipelineStageFlags2 destination, VkAccessFlags2 destination_access);
// Complete prior commands, sample, then hold subsequent commands until the
// timestamp completes. Phase durations include this instrumentation overhead.
void timestamp_boundary(VkCommandBuffer commands,VkQueryPool pool,std::uint32_t index);
} // namespace winding
