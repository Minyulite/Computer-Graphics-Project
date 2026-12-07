#pragma once
#include "vulkan/context.hpp"

namespace winding {
// One synchronous submission at a time; the context and all referenced buffers
// must outlive it. The caller serializes access to the shared Vulkan queue.
class Submission {
public:
    explicit Submission(const VulkanContext& context);
    ~Submission();
    Submission(const Submission&) = delete;
    Submission& operator=(const Submission&) = delete;
    VkCommandBuffer begin();
    double finish(); // GPU milliseconds between timestamp writes.
private:
    void cleanup() noexcept;
    const VulkanContext& context_;
    VkCommandPool pool_{};
    VkCommandBuffer commands_{};
    VkFence fence_{};
    VkQueryPool timestamps_{};
    bool pending_ = false;
};
void memory_barrier(VkCommandBuffer commands, VkPipelineStageFlags2 source, VkAccessFlags2 source_access,
                    VkPipelineStageFlags2 destination, VkAccessFlags2 destination_access);
} // namespace winding
