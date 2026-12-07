#include "algorithms/brute_force/brute_force.hpp"
#include "vulkan/buffer.hpp"
#include "vulkan/check.hpp"
#include "vulkan/shader.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <limits>
#include <stdexcept>

namespace winding {
namespace {
constexpr std::uint32_t local_size = 64, guard_pairs = 16;
constexpr std::uint32_t sentinel = 0xcdcdcdcdU;
struct Float4 { float x, y, z, padding; };
struct Face4 { std::uint32_t a, b, c, padding; };
struct Parameters { std::uint32_t query_base, query_count, face_base, face_count, total_faces; };
static_assert(sizeof(Float4) == 16 && sizeof(Face4) == 16 && sizeof(Parameters) == 20);

// Construct after all buffers: on exceptions, finish pending commands before
// their storage is released. Each submission is bounded and waited explicitly.
struct Job {
    VkDevice device;
    VkQueue queue;
    VkShaderModule shader{};
    VkDescriptorSetLayout descriptor_layout{};
    VkDescriptorPool descriptors{};
    VkPipelineLayout layout{};
    VkPipeline pipeline{};
    VkCommandPool pool{};
    VkCommandBuffer commands{};
    VkFence fence{};
    VkQueryPool timestamps{};
    bool pending = false;
    Job(VkDevice d, VkQueue q) : device(d), queue(q) {}
    Job(const Job&) = delete;
    Job& operator=(const Job&) = delete;
    ~Job() {
        if (pending) (void)vkQueueWaitIdle(queue);
        if (timestamps) vkDestroyQueryPool(device, timestamps, nullptr);
        if (fence) vkDestroyFence(device, fence, nullptr);
        if (pool) vkDestroyCommandPool(device, pool, nullptr);
        if (pipeline) vkDestroyPipeline(device, pipeline, nullptr);
        if (layout) vkDestroyPipelineLayout(device, layout, nullptr);
        if (descriptors) vkDestroyDescriptorPool(device, descriptors, nullptr);
        if (descriptor_layout) vkDestroyDescriptorSetLayout(device, descriptor_layout, nullptr);
        if (shader) vkDestroyShaderModule(device, shader, nullptr);
    }
    void begin() {
        check_result(vkResetCommandPool(device, pool, 0), "vkResetCommandPool");
        check_result(vkResetFences(device, 1, &fence), "vkResetFences");
        VkCommandBufferBeginInfo info{};
        info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
        info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        check_result(vkBeginCommandBuffer(commands, &info), "vkBeginCommandBuffer");
        vkCmdResetQueryPool(commands, timestamps, 0, 2);
        vkCmdWriteTimestamp2(commands, VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT, timestamps, 0);
    }
    double finish(const DeviceInfo& info) {
        vkCmdWriteTimestamp2(commands, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, timestamps, 1);
        check_result(vkEndCommandBuffer(commands), "vkEndCommandBuffer");
        VkCommandBufferSubmitInfo command{};
        command.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO;
        command.commandBuffer = commands;
        VkSubmitInfo2 submit{};
        submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2;
        submit.commandBufferInfoCount = 1;
        submit.pCommandBufferInfos = &command;
        pending = true;
        check_result(vkQueueSubmit2(queue, 1, &submit, fence), "vkQueueSubmit2");
        check_result(vkWaitForFences(device, 1, &fence, VK_TRUE, std::numeric_limits<std::uint64_t>::max()), "vkWaitForFences");
        pending = false;
        std::uint64_t ticks[2]{};
        check_result(vkGetQueryPoolResults(device, timestamps, 0, 2, sizeof(ticks), ticks, sizeof(ticks[0]),
                                          VK_QUERY_RESULT_64_BIT), "vkGetQueryPoolResults");
        const auto bits = info.compute_queue->timestamp_bits;
        const auto mask = bits == 64 ? ~std::uint64_t{0} : (std::uint64_t{1} << bits) - 1;
        return static_cast<double>((ticks[1] - ticks[0]) & mask) * info.timestamp_period_ns * 1e-6;
    }
};

void barrier(VkCommandBuffer commands, VkPipelineStageFlags2 source, VkAccessFlags2 source_access,
             VkPipelineStageFlags2 destination, VkAccessFlags2 destination_access) {
    VkMemoryBarrier2 memory{};
    memory.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
    memory.srcStageMask = source; memory.srcAccessMask = source_access;
    memory.dstStageMask = destination; memory.dstAccessMask = destination_access;
    VkDependencyInfo dependency{};
    dependency.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    dependency.memoryBarrierCount = 1; dependency.pMemoryBarriers = &memory;
    vkCmdPipelineBarrier2(commands, &dependency);
}

Float4 pack(const Vec3& input) {
    const auto p = fp32_coordinates(input);
    return {static_cast<float>(p[0]), static_cast<float>(p[1]), static_cast<float>(p[2]), 0};
}
} // namespace

Vec3 fp32_coordinates(const Vec3& value) {
    Vec3 rounded{};
    for (std::size_t i = 0; i < 3; ++i) {
        if (!std::isfinite(value[i]) || std::abs(value[i]) > std::numeric_limits<float>::max()) {
            throw std::runtime_error("Coordinate is not representable as finite FP32.");
        }
        rounded[i] = static_cast<float>(value[i]);
    }
    return rounded;
}

BruteForceResult brute_force(const VulkanContext& context, const Mesh& mesh, std::span<const Vec3> queries,
                             const std::filesystem::path& shader_path, const BruteForceOptions& options) {
    const auto start = std::chrono::steady_clock::now();
    const auto checkpoint = [&] { if (options.keep_going && !options.keep_going()) throw BruteForceCancelled(); };
    checkpoint();
    if (mesh.vertices.empty() || mesh.triangles.empty() || queries.empty()) throw std::runtime_error("Brute force needs vertices, faces, and queries.");
    if (mesh.vertices.size() > UINT32_MAX || mesh.triangles.size() > UINT32_MAX || queries.size() > UINT32_MAX) {
        throw std::runtime_error("Brute-force input exceeds 32-bit indexing.");
    }
    if (!options.query_batch || !options.face_batch || std::uint64_t{options.query_batch} * options.face_batch > 262144) {
        throw std::runtime_error("Brute-force batches must be positive and contain at most 262144 query/face pairs.");
    }
    if (options.precision == Precision::fp64 && !context.device_info().shader_float64) throw std::runtime_error("This device does not support shaderFloat64.");
    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(context.physical_device(), &properties);
    const auto& limits = properties.limits;
    const VkDeviceSize vertex_bytes = mesh.vertices.size() * sizeof(Float4);
    const VkDeviceSize face_bytes = mesh.triangles.size() * sizeof(Face4);
    const VkDeviceSize query_bytes = queries.size() * sizeof(Float4);
    const VkDeviceSize pair_bytes = options.precision == Precision::fp64 ? 16 : 8;
    const VkDeviceSize capacity = ((queries.size() + local_size - 1) / local_size) * local_size + guard_pairs;
    const VkDeviceSize output_bytes = capacity * pair_bytes;
    if (std::max({vertex_bytes, face_bytes, query_bytes, output_bytes}) > limits.maxStorageBufferRange ||
        limits.maxComputeWorkGroupInvocations < local_size || limits.maxComputeWorkGroupSize[0] < local_size ||
        (std::uint64_t{options.query_batch} + local_size - 1) / local_size > limits.maxComputeWorkGroupCount[0]) {
        throw std::runtime_error("Brute-force buffers or batches exceed device limits; reduce the resolution or mesh size.");
    }
    std::vector<Float4> vertices; vertices.reserve(mesh.vertices.size());
    for (const auto& v : mesh.vertices) {
        vertices.push_back(pack(v));
        if (vertices.size() % 1024 == 0) checkpoint();
    }
    std::vector<Face4> faces; faces.reserve(mesh.triangles.size());
    for (const auto& f : mesh.triangles) {
        for (auto i : f) if (i >= vertices.size()) throw std::runtime_error("Face index exceeds vertex count.");
        faces.push_back({f[0], f[1], f[2], 0});
        if (faces.size() % 1024 == 0) checkpoint();
    }
    std::vector<Float4> points; points.reserve(queries.size());
    for (const auto& q : queries) {
        points.push_back(pack(q));
        if (points.size() % 1024 == 0) checkpoint();
    }
    checkpoint();
    const auto words = read_spirv(shader_path);
    const auto device = context.device();
    constexpr auto input_usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    Buffer gpu_vertices(context, vertex_bytes, input_usage, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    Buffer gpu_faces(context, face_bytes, input_usage, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    Buffer gpu_queries(context, query_bytes, input_usage, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    Buffer gpu_output(context, output_bytes, input_usage | VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    Buffer upload(context, vertex_bytes + face_bytes + query_bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                  VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT, VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    Buffer readback(context, output_bytes, VK_BUFFER_USAGE_TRANSFER_DST_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,
                    VK_MEMORY_PROPERTY_HOST_COHERENT_BIT | VK_MEMORY_PROPERTY_HOST_CACHED_BIT);
    upload.write_bytes(std::as_bytes(std::span(vertices)), 0);
    upload.write_bytes(std::as_bytes(std::span(faces)), vertex_bytes);
    upload.write_bytes(std::as_bytes(std::span(points)), vertex_bytes + face_bytes);
    Job job(device, context.compute_queue());
    VkShaderModuleCreateInfo shader{};
    shader.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    shader.codeSize = words.size() * sizeof(std::uint32_t); shader.pCode = words.data();
    check_result(vkCreateShaderModule(device, &shader, nullptr, &job.shader), "vkCreateShaderModule");
    std::array<VkDescriptorSetLayoutBinding, 4> bindings{};
    for (std::uint32_t i = 0; i < bindings.size(); ++i) bindings[i] = {i, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_COMPUTE_BIT, nullptr};
    VkDescriptorSetLayoutCreateInfo descriptor_layout{};
    descriptor_layout.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    descriptor_layout.bindingCount = static_cast<std::uint32_t>(bindings.size()); descriptor_layout.pBindings = bindings.data();
    check_result(vkCreateDescriptorSetLayout(device, &descriptor_layout, nullptr, &job.descriptor_layout), "vkCreateDescriptorSetLayout");
    const VkDescriptorPoolSize pool_size{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 4};
    VkDescriptorPoolCreateInfo pool{};
    pool.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    pool.maxSets = 1; pool.poolSizeCount = 1; pool.pPoolSizes = &pool_size;
    check_result(vkCreateDescriptorPool(device, &pool, nullptr, &job.descriptors), "vkCreateDescriptorPool");
    VkDescriptorSetAllocateInfo set_info{};
    set_info.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    set_info.descriptorPool = job.descriptors; set_info.descriptorSetCount = 1; set_info.pSetLayouts = &job.descriptor_layout;
    VkDescriptorSet descriptor{};
    check_result(vkAllocateDescriptorSets(device, &set_info, &descriptor), "vkAllocateDescriptorSets");
    const std::array<VkDescriptorBufferInfo, 4> buffer_info{{
        {gpu_vertices.handle(), 0, vertex_bytes}, {gpu_faces.handle(), 0, face_bytes},
        {gpu_queries.handle(), 0, query_bytes}, {gpu_output.handle(), 0, output_bytes}}};
    std::array<VkWriteDescriptorSet, 4> writes{};
    for (std::uint32_t i = 0; i < writes.size(); ++i) {
        writes[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[i].dstSet = descriptor; writes[i].dstBinding = i; writes[i].descriptorCount = 1;
        writes[i].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; writes[i].pBufferInfo = &buffer_info[i];
    }
    vkUpdateDescriptorSets(device, static_cast<std::uint32_t>(writes.size()), writes.data(), 0, nullptr);
    const VkPushConstantRange parameters{VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(Parameters)};
    VkPipelineLayoutCreateInfo layout{};
    layout.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    layout.setLayoutCount = 1; layout.pSetLayouts = &job.descriptor_layout;
    layout.pushConstantRangeCount = 1; layout.pPushConstantRanges = &parameters;
    check_result(vkCreatePipelineLayout(device, &layout, nullptr, &job.layout), "vkCreatePipelineLayout");
    VkComputePipelineCreateInfo pipeline{};
    pipeline.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    pipeline.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    pipeline.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT; pipeline.stage.module = job.shader; pipeline.stage.pName = "main";
    pipeline.layout = job.layout;
    check_result(vkCreateComputePipelines(device, VK_NULL_HANDLE, 1, &pipeline, nullptr, &job.pipeline), "vkCreateComputePipelines");
    VkCommandPoolCreateInfo command_pool{};
    command_pool.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    command_pool.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT; command_pool.queueFamilyIndex = context.device_info().compute_queue->family;
    check_result(vkCreateCommandPool(device, &command_pool, nullptr, &job.pool), "vkCreateCommandPool");
    VkCommandBufferAllocateInfo commands{};
    commands.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    commands.commandPool = job.pool; commands.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY; commands.commandBufferCount = 1;
    check_result(vkAllocateCommandBuffers(device, &commands, &job.commands), "vkAllocateCommandBuffers");
    VkFenceCreateInfo fence{}; fence.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    check_result(vkCreateFence(device, &fence, nullptr, &job.fence), "vkCreateFence");
    VkQueryPoolCreateInfo timestamps{};
    timestamps.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO; timestamps.queryType = VK_QUERY_TYPE_TIMESTAMP; timestamps.queryCount = 2;
    check_result(vkCreateQueryPool(device, &timestamps, nullptr, &job.timestamps), "vkCreateQueryPool");

    BruteForceResult result;
    job.begin();
    const VkBufferCopy vertex_copy{0, 0, vertex_bytes}, face_copy{vertex_bytes, 0, face_bytes}, query_copy{vertex_bytes + face_bytes, 0, query_bytes};
    vkCmdCopyBuffer(job.commands, upload.handle(), gpu_vertices.handle(), 1, &vertex_copy);
    vkCmdCopyBuffer(job.commands, upload.handle(), gpu_faces.handle(), 1, &face_copy);
    vkCmdCopyBuffer(job.commands, upload.handle(), gpu_queries.handle(), 1, &query_copy);
    vkCmdFillBuffer(job.commands, gpu_output.handle(), 0, VK_WHOLE_SIZE, sentinel);
    barrier(job.commands, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
            VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_READ_BIT | VK_ACCESS_2_SHADER_WRITE_BIT);
    result.upload_ms = job.finish(context.device_info());
    checkpoint();
    for (std::size_t q = 0; q < queries.size();) {
        const auto query_count = static_cast<std::uint32_t>(std::min<std::size_t>(options.query_batch, queries.size() - q));
        for (std::size_t f = 0; f < faces.size();) {
            checkpoint();
            const auto face_count = static_cast<std::uint32_t>(std::min<std::size_t>(options.face_batch, faces.size() - f));
            job.begin();
            barrier(job.commands, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_WRITE_BIT,
                    VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_READ_BIT | VK_ACCESS_2_SHADER_WRITE_BIT);
            vkCmdBindPipeline(job.commands, VK_PIPELINE_BIND_POINT_COMPUTE, job.pipeline);
            vkCmdBindDescriptorSets(job.commands, VK_PIPELINE_BIND_POINT_COMPUTE, job.layout, 0, 1, &descriptor, 0, nullptr);
            const Parameters p{static_cast<std::uint32_t>(q), query_count, static_cast<std::uint32_t>(f), face_count, static_cast<std::uint32_t>(faces.size())};
            vkCmdPushConstants(job.commands, job.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(p), &p);
            vkCmdDispatch(job.commands, (query_count + local_size - 1) / local_size, 1, 1);
            result.compute_ms += job.finish(context.device_info());
            ++result.dispatches; f += face_count;
        }
        q += query_count;
    }
    checkpoint();
    job.begin();
    // The padding is still from the transfer fill, so make both writers visible.
    barrier(job.commands, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
            VK_ACCESS_2_SHADER_WRITE_BIT | VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
    const VkBufferCopy download{0, 0, output_bytes};
    vkCmdCopyBuffer(job.commands, gpu_output.handle(), readback.handle(), 1, &download);
    barrier(job.commands, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_HOST_BIT, VK_ACCESS_2_HOST_READ_BIT);
    result.download_ms = job.finish(context.device_info());
    const auto* data = static_cast<const std::byte*>(readback.map_for_read());
    result.values.resize(queries.size());
    for (std::size_t i = 0; i < queries.size(); ++i) {
        if (options.precision == Precision::fp64) std::memcpy(&result.values[i], data + i * pair_bytes, sizeof(double));
        else { float value; std::memcpy(&value, data + i * pair_bytes, sizeof(value)); result.values[i] = value; }
    }
    for (VkDeviceSize i = queries.size() * pair_bytes; i < output_bytes; i += sizeof(sentinel)) {
        std::uint32_t word; std::memcpy(&word, data + i, sizeof(word));
        if (word != sentinel) throw std::runtime_error("Brute-force shader overwrote an output guard.");
    }
    result.wall_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    return result;
}
} // namespace winding
