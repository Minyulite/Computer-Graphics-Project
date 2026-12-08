#include "vulkan/compute_check.hpp"
#include "vulkan/buffer.hpp"
#include "vulkan/check.hpp"
#include "vulkan/shader.hpp"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <limits>
#include <ostream>

namespace winding {
namespace {
constexpr std::uint32_t local_size = 64;
constexpr std::uint32_t guard_words = 16;
constexpr std::uint32_t sentinel = 0xCDCDCDCDU;

// Created after the buffers, so pending work is finished before their destructors
// run even when submission, waiting, or readback throws an exception.
struct ComputeResources {
    VkDevice device;
    VkQueue queue;
    ComputeResources(VkDevice device_handle, VkQueue queue_handle) : device(device_handle), queue(queue_handle) {}
    ComputeResources(const ComputeResources&) = delete;
    ComputeResources& operator=(const ComputeResources&) = delete;
    VkShaderModule shader = VK_NULL_HANDLE;
    VkDescriptorSetLayout descriptor_layout = VK_NULL_HANDLE;
    VkDescriptorPool descriptor_pool = VK_NULL_HANDLE;
    VkPipelineLayout pipeline_layout = VK_NULL_HANDLE;
    VkPipeline pipeline = VK_NULL_HANDLE;
    VkCommandPool command_pool = VK_NULL_HANDLE;
    VkFence fence = VK_NULL_HANDLE;
    bool pending = false;

    ~ComputeResources() {
        if (pending) (void)vkQueueWaitIdle(queue);
        if (fence) vkDestroyFence(device, fence, nullptr);
        if (command_pool) vkDestroyCommandPool(device, command_pool, nullptr);
        if (pipeline) vkDestroyPipeline(device, pipeline, nullptr);
        if (pipeline_layout) vkDestroyPipelineLayout(device, pipeline_layout, nullptr);
        if (descriptor_pool) vkDestroyDescriptorPool(device, descriptor_pool, nullptr);
        if (descriptor_layout) vkDestroyDescriptorSetLayout(device, descriptor_layout, nullptr);
        if (shader) vkDestroyShaderModule(device, shader, nullptr);
    }
};

void buffer_barrier(VkCommandBuffer commands, const Buffer& buffer, VkPipelineStageFlags2 source_stage,
                    VkAccessFlags2 source_access, VkPipelineStageFlags2 destination_stage, VkAccessFlags2 destination_access) {
    VkBufferMemoryBarrier2 barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER_2;
    barrier.srcStageMask = source_stage;
    barrier.srcAccessMask = source_access;
    barrier.dstStageMask = destination_stage;
    barrier.dstAccessMask = destination_access;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.buffer = buffer.handle();
    barrier.offset = 0;
    barrier.size = VK_WHOLE_SIZE;
    VkDependencyInfo dependency{};
    dependency.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    dependency.bufferMemoryBarrierCount = 1;
    dependency.pBufferMemoryBarriers = &barrier;
    vkCmdPipelineBarrier2(commands, &dependency);
}
} // namespace

void run_compute_check(const VulkanContext& context, const std::filesystem::path& shader_path,
                       std::uint32_t count, std::ostream& output) {
    if (count == 0) throw std::runtime_error("Compute element count must be positive.");
    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(context.physical_device(), &properties);
    const auto& limits = properties.limits;
    const std::uint64_t groups = (std::uint64_t{count} + local_size - 1) / local_size;
    const std::uint64_t capacity = groups * local_size + guard_words;
    const VkDeviceSize bytes = capacity * sizeof(std::uint32_t);
    if (limits.maxComputeWorkGroupInvocations < local_size || limits.maxComputeWorkGroupSize[0] < local_size ||
        groups > limits.maxComputeWorkGroupCount[0] || bytes > limits.maxStorageBufferRange) {
        throw std::runtime_error("Compute check exceeds the selected GPU's dispatch or storage-buffer limits.");
    }
    const auto words = read_spirv(shader_path);
    Buffer gpu(context, bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
               VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    Buffer readback(context, bytes, VK_BUFFER_USAGE_TRANSFER_DST_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,
                    VK_MEMORY_PROPERTY_HOST_COHERENT_BIT | VK_MEMORY_PROPERTY_HOST_CACHED_BIT);
    ComputeResources resources{context.device(), context.compute_queue()};
    const auto device = context.device();
    VkShaderModuleCreateInfo shader{};
    shader.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    shader.codeSize = words.size() * sizeof(std::uint32_t);
    shader.pCode = words.data();
    check_result(vkCreateShaderModule(device, &shader, nullptr, &resources.shader), "vkCreateShaderModule");

    VkDescriptorSetLayoutBinding binding{};
    binding.binding = 0;
    binding.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    binding.descriptorCount = 1;
    binding.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
    VkDescriptorSetLayoutCreateInfo descriptor_layout{};
    descriptor_layout.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    descriptor_layout.bindingCount = 1;
    descriptor_layout.pBindings = &binding;
    check_result(vkCreateDescriptorSetLayout(device, &descriptor_layout, nullptr, &resources.descriptor_layout), "vkCreateDescriptorSetLayout");
    const VkDescriptorPoolSize pool_size{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1};
    VkDescriptorPoolCreateInfo pool{};
    pool.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    pool.maxSets = 1;
    pool.poolSizeCount = 1;
    pool.pPoolSizes = &pool_size;
    check_result(vkCreateDescriptorPool(device, &pool, nullptr, &resources.descriptor_pool), "vkCreateDescriptorPool");
    VkDescriptorSetAllocateInfo allocate_set{};
    allocate_set.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocate_set.descriptorPool = resources.descriptor_pool;
    allocate_set.descriptorSetCount = 1;
    allocate_set.pSetLayouts = &resources.descriptor_layout;
    VkDescriptorSet descriptor = VK_NULL_HANDLE;
    check_result(vkAllocateDescriptorSets(device, &allocate_set, &descriptor), "vkAllocateDescriptorSets");
    const VkDescriptorBufferInfo buffer_info{gpu.handle(), 0, bytes};
    VkWriteDescriptorSet write{};
    write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    write.dstSet = descriptor;
    write.dstBinding = 0;
    write.descriptorCount = 1;
    write.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    write.pBufferInfo = &buffer_info;
    vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);

    const VkPushConstantRange parameters{VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(count)};
    VkPipelineLayoutCreateInfo layout{};
    layout.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    layout.setLayoutCount = 1;
    layout.pSetLayouts = &resources.descriptor_layout;
    layout.pushConstantRangeCount = 1;
    layout.pPushConstantRanges = &parameters;
    check_result(vkCreatePipelineLayout(device, &layout, nullptr, &resources.pipeline_layout), "vkCreatePipelineLayout");
    VkComputePipelineCreateInfo pipeline{};
    pipeline.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    pipeline.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    pipeline.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    pipeline.stage.module = resources.shader;
    pipeline.stage.pName = "main";
    pipeline.layout = resources.pipeline_layout;
    check_result(vkCreateComputePipelines(device, VK_NULL_HANDLE, 1, &pipeline, nullptr, &resources.pipeline), "vkCreateComputePipelines");

    VkCommandPoolCreateInfo command_pool{};
    command_pool.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    command_pool.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
    command_pool.queueFamilyIndex = context.device_info().compute_queue->family;
    check_result(vkCreateCommandPool(device, &command_pool, nullptr, &resources.command_pool), "vkCreateCommandPool");
    VkCommandBufferAllocateInfo allocate_commands{};
    allocate_commands.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocate_commands.commandPool = resources.command_pool;
    allocate_commands.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocate_commands.commandBufferCount = 1;
    VkCommandBuffer commands = VK_NULL_HANDLE;
    check_result(vkAllocateCommandBuffers(device, &allocate_commands, &commands), "vkAllocateCommandBuffers");
    VkFenceCreateInfo fence{};
    fence.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    check_result(vkCreateFence(device, &fence, nullptr, &resources.fence), "vkCreateFence");
    VkCommandBufferBeginInfo begin{};
    begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    check_result(vkBeginCommandBuffer(commands, &begin), "vkBeginCommandBuffer");

    vkCmdFillBuffer(commands, gpu.handle(), 0, VK_WHOLE_SIZE, sentinel);
    buffer_barrier(commands, gpu, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                   VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_WRITE_BIT);
    vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_COMPUTE, resources.pipeline);
    vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_COMPUTE, resources.pipeline_layout, 0, 1, &descriptor, 0, nullptr);
    vkCmdPushConstants(commands, resources.pipeline_layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(count), &count);
    vkCmdDispatch(commands, static_cast<std::uint32_t>(groups), 1, 1);
    // Include transfer writes: the guard region still contains the initial fill.
    buffer_barrier(commands, gpu, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                   VK_ACCESS_2_TRANSFER_WRITE_BIT | VK_ACCESS_2_SHADER_WRITE_BIT,
                   VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
    const VkBufferCopy copy{0, 0, bytes};
    vkCmdCopyBuffer(commands, gpu.handle(), readback.handle(), 1, &copy);
    buffer_barrier(commands, readback, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                   VK_PIPELINE_STAGE_2_HOST_BIT, VK_ACCESS_2_HOST_READ_BIT);
    check_result(vkEndCommandBuffer(commands), "vkEndCommandBuffer");

    VkCommandBufferSubmitInfo command_submit{};
    command_submit.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
    command_submit.commandBuffer = commands;
    VkSubmitInfo2 submit{};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
    submit.commandBufferInfoCount = 1;
    submit.pCommandBufferInfos = &command_submit;
    resources.pending = true;
    check_result(vkQueueSubmit2(context.compute_queue(), 1, &submit, resources.fence), "vkQueueSubmit2");
    check_result(vkWaitForFences(device, 1, &resources.fence, VK_TRUE, std::numeric_limits<std::uint64_t>::max()), "vkWaitForFences");
    resources.pending = false;

    std::vector<std::uint32_t> values(static_cast<std::size_t>(capacity));
    std::memcpy(values.data(), readback.map_for_read(), static_cast<std::size_t>(bytes));
    for (std::uint32_t i = 0; i < count; ++i) {
        const std::uint32_t expected = 3U * i + 7U;
        if (values[i] != expected) throw std::runtime_error("Compute mismatch at index " + std::to_string(i) +
            ": expected " + std::to_string(expected) + ", received " + std::to_string(values[i]));
    }
    for (std::size_t i = count; i < values.size(); ++i) {
        if (values[i] != sentinel) throw std::runtime_error("Compute shader overwrote a guard value at index " + std::to_string(i));
    }
    output << "\nCompute check shader: " << shader_path.string()
           << "\nDispatch: " << groups << " workgroups x " << local_size << " invocations"
           << "\nRequested values: " << count << ", untouched guard values: " << capacity - count
           << "\nReadback memory: " << (readback.coherent() ? "host-coherent" : "non-coherent, explicitly invalidated")
           << "\nFirst values:";
    for (std::uint32_t i = 0; i < std::min(count, 8U); ++i) output << ' ' << values[i];
    output << "\nLast value: " << values[count - 1]
           << "\nCompute check PASSED: all requested values match; guard values are unchanged.\n";
}

} // namespace winding
