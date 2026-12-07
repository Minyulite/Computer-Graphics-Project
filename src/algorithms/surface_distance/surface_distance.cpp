#include "algorithms/surface_distance/surface_distance.hpp"
#include "vulkan/buffer.hpp"
#include "vulkan/check.hpp"
#include "vulkan/shader.hpp"
#include "vulkan/submission.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>

namespace winding {
namespace {
using Float4=std::array<float,4>;
using Face4=std::array<std::uint32_t,4>;
struct Parameters {
    std::uint32_t query_base,query_count,face_base,face_count;
    double epsilon;
    std::uint32_t total_faces,padding;
};
static_assert(sizeof(Parameters)==32);
struct Pipeline {
    VkDevice device;
    VkShaderModule shader{};
    VkDescriptorSetLayout descriptor_layout{};
    VkDescriptorPool descriptors{};
    VkPipelineLayout layout{};
    VkPipeline pipeline{};
    explicit Pipeline(VkDevice d):device(d) {}
    Pipeline(const Pipeline&)=delete;
    ~Pipeline() {
        if (pipeline) vkDestroyPipeline(device,pipeline,nullptr);
        if (layout) vkDestroyPipelineLayout(device,layout,nullptr);
        if (descriptors) vkDestroyDescriptorPool(device,descriptors,nullptr);
        if (descriptor_layout) vkDestroyDescriptorSetLayout(device,descriptor_layout,nullptr);
        if (shader) vkDestroyShaderModule(device,shader,nullptr);
    }
};
Float4 pack(const Vec3& value) {
    const auto v=fp32_coordinates(value);
    return {static_cast<float>(v[0]),static_cast<float>(v[1]),static_cast<float>(v[2]),0};
}
}
DistanceResult surface_distances(const VulkanContext& context,const Mesh& mesh,std::span<const Vec3> queries,
    const std::filesystem::path& shader_path,const DistanceOptions& options) {
    const auto start=std::chrono::steady_clock::now();
    const auto checkpoint=[&] { if (options.keep_going && !options.keep_going()) throw BruteForceCancelled(); };
    checkpoint();
    if (!context.device_info().shader_float64) throw std::runtime_error("Surface-distance evaluation requires shaderFloat64.");
    if (mesh.vertices.empty() || mesh.triangles.empty() || queries.empty() || mesh.vertices.size()>UINT32_MAX ||
        mesh.triangles.size()>UINT32_MAX || queries.size()>UINT32_MAX || !options.query_batch || !options.face_batch ||
        std::uint64_t{options.query_batch}*options.face_batch>262144 ||
        !std::isfinite(options.exclusion_distance) || options.exclusion_distance<0)
        throw std::runtime_error("Invalid surface-distance inputs, batches or exclusion distance.");
    VkPhysicalDeviceProperties properties{}; vkGetPhysicalDeviceProperties(context.physical_device(),&properties);
    const auto& limits=properties.limits;
    const VkDeviceSize vertex_bytes=mesh.vertices.size()*sizeof(Float4),face_bytes=mesh.triangles.size()*sizeof(Face4);
    const VkDeviceSize query_bytes=queries.size()*sizeof(Float4),capacity=((queries.size()+63)/64)*64+16;
    const VkDeviceSize output_bytes=capacity*sizeof(DistanceSample);
    if (std::max({vertex_bytes,face_bytes,query_bytes,output_bytes})>limits.maxStorageBufferRange ||
        limits.maxComputeWorkGroupInvocations<64 || limits.maxComputeWorkGroupSize[0]<64 ||
        (std::uint64_t{options.query_batch}+63)/64>limits.maxComputeWorkGroupCount[0] ||
        limits.maxPerStageDescriptorStorageBuffers<4 || limits.maxDescriptorSetStorageBuffers<4 ||
        limits.maxPushConstantsSize<sizeof(Parameters))
        throw std::runtime_error("Surface-distance buffers or batches exceed device limits.");
    std::vector<Float4> vertices,points; std::vector<Face4> faces;
    vertices.reserve(mesh.vertices.size()); points.reserve(queries.size()); faces.reserve(mesh.triangles.size());
    for (const auto& v:mesh.vertices) { vertices.push_back(pack(v)); if (vertices.size()%1024==0) checkpoint(); }
    for (const auto& f:mesh.triangles) {
        for (auto index:f) if (index>=vertices.size()) throw std::runtime_error("Surface-distance face index exceeds vertex count.");
        faces.push_back({f[0],f[1],f[2],0}); if (faces.size()%1024==0) checkpoint();
    }
    for (const auto& q:queries) { points.push_back(pack(q)); if (points.size()%1024==0) checkpoint(); }
    checkpoint();
    constexpr auto usage=VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    Buffer gpu_vertices(context,vertex_bytes,usage,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    Buffer gpu_faces(context,face_bytes,usage,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    Buffer gpu_queries(context,query_bytes,usage,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    Buffer gpu_output(context,output_bytes,usage|VK_BUFFER_USAGE_TRANSFER_SRC_BIT,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    Buffer upload(context,vertex_bytes+face_bytes+query_bytes,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    Buffer readback(context,output_bytes,VK_BUFFER_USAGE_TRANSFER_DST_BIT,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,VK_MEMORY_PROPERTY_HOST_COHERENT_BIT|VK_MEMORY_PROPERTY_HOST_CACHED_BIT);
    upload.write_bytes(std::as_bytes(std::span(vertices)));
    upload.write_bytes(std::as_bytes(std::span(faces)),vertex_bytes);
    upload.write_bytes(std::as_bytes(std::span(points)),vertex_bytes+face_bytes);
    Pipeline job(context.device());
    const auto words=read_spirv(shader_path);
    VkShaderModuleCreateInfo module{}; module.sType=VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    module.codeSize=words.size()*4; module.pCode=words.data();
    check_result(vkCreateShaderModule(job.device,&module,nullptr,&job.shader),"vkCreateShaderModule(distance)");
    std::array<VkDescriptorSetLayoutBinding,4> bindings{};
    for (std::uint32_t i=0;i<4;++i) bindings[i]={i,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,nullptr};
    VkDescriptorSetLayoutCreateInfo descriptor{}; descriptor.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    descriptor.bindingCount=4; descriptor.pBindings=bindings.data();
    check_result(vkCreateDescriptorSetLayout(job.device,&descriptor,nullptr,&job.descriptor_layout),"vkCreateDescriptorSetLayout(distance)");
    const VkDescriptorPoolSize size{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,4};
    VkDescriptorPoolCreateInfo pool{}; pool.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    pool.maxSets=1; pool.poolSizeCount=1; pool.pPoolSizes=&size;
    check_result(vkCreateDescriptorPool(job.device,&pool,nullptr,&job.descriptors),"vkCreateDescriptorPool(distance)");
    VkDescriptorSetAllocateInfo allocate{}; allocate.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocate.descriptorPool=job.descriptors; allocate.descriptorSetCount=1; allocate.pSetLayouts=&job.descriptor_layout;
    VkDescriptorSet set{};
    check_result(vkAllocateDescriptorSets(job.device,&allocate,&set),"vkAllocateDescriptorSets(distance)");
    const VkDescriptorBufferInfo buffers[]{{gpu_vertices.handle(),0,vertex_bytes},{gpu_faces.handle(),0,face_bytes},
        {gpu_queries.handle(),0,query_bytes},{gpu_output.handle(),0,output_bytes}};
    std::array<VkWriteDescriptorSet,4> writes{};
    for (std::uint32_t i=0;i<4;++i) {
        auto& w=writes[i]; w.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; w.dstSet=set; w.dstBinding=i;
        w.descriptorCount=1; w.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; w.pBufferInfo=&buffers[i];
    }
    vkUpdateDescriptorSets(job.device,4,writes.data(),0,nullptr);
    const VkPushConstantRange push{VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof(Parameters)};
    VkPipelineLayoutCreateInfo layout{}; layout.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    layout.setLayoutCount=1; layout.pSetLayouts=&job.descriptor_layout; layout.pushConstantRangeCount=1; layout.pPushConstantRanges=&push;
    check_result(vkCreatePipelineLayout(job.device,&layout,nullptr,&job.layout),"vkCreatePipelineLayout(distance)");
    VkComputePipelineCreateInfo pipeline{}; pipeline.sType=VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    pipeline.layout=job.layout; pipeline.stage.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    pipeline.stage.stage=VK_SHADER_STAGE_COMPUTE_BIT; pipeline.stage.module=job.shader; pipeline.stage.pName="main";
    check_result(vkCreateComputePipelines(job.device,VK_NULL_HANDLE,1,&pipeline,nullptr,&job.pipeline),"vkCreateComputePipelines(distance)");
    Submission submission(context); DistanceResult result;
    auto commands=submission.begin();
    const VkBufferCopy vertex_copy{0,0,vertex_bytes},face_copy{vertex_bytes,0,face_bytes},query_copy{vertex_bytes+face_bytes,0,query_bytes};
    vkCmdCopyBuffer(commands,upload.handle(),gpu_vertices.handle(),1,&vertex_copy);
    vkCmdCopyBuffer(commands,upload.handle(),gpu_faces.handle(),1,&face_copy);
    vkCmdCopyBuffer(commands,upload.handle(),gpu_queries.handle(),1,&query_copy);
    vkCmdFillBuffer(commands,gpu_output.handle(),0,VK_WHOLE_SIZE,0xcdcdcdcdU);
    memory_barrier(commands,VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT,
        VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_READ_BIT|VK_ACCESS_2_SHADER_WRITE_BIT);
    result.upload_ms=submission.finish();
    for (std::size_t q=0;q<queries.size();) {
        const auto count=static_cast<std::uint32_t>(std::min<std::size_t>(options.query_batch,queries.size()-q));
        for (std::size_t f=0;f<faces.size();) {
            checkpoint(); commands=submission.begin();
            memory_barrier(commands,VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_WRITE_BIT,
                VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_READ_BIT|VK_ACCESS_2_SHADER_WRITE_BIT);
            const auto n=static_cast<std::uint32_t>(std::min<std::size_t>(options.face_batch,faces.size()-f));
            const Parameters p{static_cast<std::uint32_t>(q),count,static_cast<std::uint32_t>(f),n,options.exclusion_distance,
                static_cast<std::uint32_t>(faces.size()),0};
            vkCmdBindPipeline(commands,VK_PIPELINE_BIND_POINT_COMPUTE,job.pipeline);
            vkCmdBindDescriptorSets(commands,VK_PIPELINE_BIND_POINT_COMPUTE,job.layout,0,1,&set,0,nullptr);
            vkCmdPushConstants(commands,job.layout,VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof(p),&p);
            vkCmdDispatch(commands,(count+63)/64,1,1);
            result.compute_ms+=submission.finish(); ++result.dispatches; f+=n;
        }
        q+=count;
    }
    checkpoint(); commands=submission.begin();
    memory_barrier(commands,VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT|VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
        VK_ACCESS_2_SHADER_WRITE_BIT|VK_ACCESS_2_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_READ_BIT);
    const VkBufferCopy copy{0,0,output_bytes}; vkCmdCopyBuffer(commands,gpu_output.handle(),readback.handle(),1,&copy);
    memory_barrier(commands,VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_2_HOST_BIT,VK_ACCESS_2_HOST_READ_BIT);
    result.download_ms=submission.finish();
    const auto* bytes=static_cast<const std::byte*>(readback.map_for_read());
    for (VkDeviceSize i=queries.size()*sizeof(DistanceSample);i<output_bytes;i+=4) {
        std::uint32_t word; std::memcpy(&word,bytes+i,4);
        if (word!=0xcdcdcdcdU) throw std::runtime_error("Surface-distance shader overwrote an output guard.");
    }
    result.samples.resize(queries.size()); std::memcpy(result.samples.data(),bytes,queries.size()*sizeof(DistanceSample));
    for (const auto& s:result.samples)
        if (s.flags || !std::isfinite(s.distance) || s.distance<0 || s.excluded>1 ||
            static_cast<bool>(s.excluded)!=(s.distance<=options.exclusion_distance))
            throw std::runtime_error("Invalid surface-distance readback; exclusion mask cannot be trusted.");
    result.wall_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    return result;
}
} // namespace winding
