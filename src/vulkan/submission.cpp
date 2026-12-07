#include "vulkan/submission.hpp"
#include "vulkan/check.hpp"

namespace winding {
Submission::Submission(const VulkanContext& context) : context_(context) {
    try {
        VkCommandPoolCreateInfo pool{};
        pool.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        pool.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
        pool.queueFamilyIndex = context.device_info().compute_queue->family;
        check_result(vkCreateCommandPool(context.device(), &pool, nullptr, &pool_), "vkCreateCommandPool");
        VkCommandBufferAllocateInfo allocate{};
        allocate.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
        allocate.commandPool = pool_; allocate.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY; allocate.commandBufferCount = 1;
        check_result(vkAllocateCommandBuffers(context.device(), &allocate, &commands_), "vkAllocateCommandBuffers");
        VkFenceCreateInfo fence{}; fence.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        check_result(vkCreateFence(context.device(), &fence, nullptr, &fence_), "vkCreateFence");
        VkQueryPoolCreateInfo queries{};
        queries.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
        queries.queryType = VK_QUERY_TYPE_TIMESTAMP; queries.queryCount = 2;
        check_result(vkCreateQueryPool(context.device(), &queries, nullptr, &timestamps_), "vkCreateQueryPool");
    } catch (...) { cleanup(); throw; }
}
Submission::~Submission() { cleanup(); }
void Submission::cleanup() noexcept {
    if (pending_) (void)vkQueueWaitIdle(context_.compute_queue());
    if (timestamps_) vkDestroyQueryPool(context_.device(), timestamps_, nullptr);
    if (fence_) vkDestroyFence(context_.device(), fence_, nullptr);
    if (pool_) vkDestroyCommandPool(context_.device(), pool_, nullptr);
}
VkCommandBuffer Submission::begin() {
    check_result(vkResetCommandPool(context_.device(), pool_, 0), "vkResetCommandPool");
    check_result(vkResetFences(context_.device(), 1, &fence_), "vkResetFences");
    VkCommandBufferBeginInfo info{};
    info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    check_result(vkBeginCommandBuffer(commands_, &info), "vkBeginCommandBuffer");
    vkCmdResetQueryPool(commands_, timestamps_, 0, 2);
    vkCmdWriteTimestamp2(commands_, VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT, timestamps_, 0);
    return commands_;
}
double Submission::finish() {
    vkCmdWriteTimestamp2(commands_, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, timestamps_, 1);
    check_result(vkEndCommandBuffer(commands_), "vkEndCommandBuffer");
    VkCommandBufferSubmitInfo command{};
    command.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO; command.commandBuffer = commands_;
    VkSubmitInfo2 submit{};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
    submit.commandBufferInfoCount = 1; submit.pCommandBufferInfos = &command;
    pending_ = true;
    check_result(vkQueueSubmit2(context_.compute_queue(), 1, &submit, fence_), "vkQueueSubmit2");
    check_result(vkWaitForFences(context_.device(), 1, &fence_, VK_TRUE, UINT64_MAX), "vkWaitForFences");
    pending_ = false;
    std::uint64_t ticks[2]{};
    check_result(vkGetQueryPoolResults(context_.device(), timestamps_, 0, 2, sizeof(ticks), ticks, sizeof(ticks[0]), VK_QUERY_RESULT_64_BIT), "vkGetQueryPoolResults");
    const auto bits = context_.device_info().compute_queue->timestamp_bits;
    const auto mask = bits == 64 ? ~std::uint64_t{0} : (std::uint64_t{1} << bits)-1;
    return static_cast<double>((ticks[1]-ticks[0]) & mask)*context_.device_info().timestamp_period_ns*1e-6;
}
void memory_barrier(VkCommandBuffer commands, VkPipelineStageFlags2 source, VkAccessFlags2 source_access,
                    VkPipelineStageFlags2 destination, VkAccessFlags2 destination_access) {
    VkMemoryBarrier2 barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
    barrier.srcStageMask = source; barrier.srcAccessMask = source_access;
    barrier.dstStageMask = destination; barrier.dstAccessMask = destination_access;
    VkDependencyInfo info{};
    info.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    info.memoryBarrierCount = 1; info.pMemoryBarriers = &barrier;
    vkCmdPipelineBarrier2(commands, &info);
}
} // namespace winding
