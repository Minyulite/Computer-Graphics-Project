#include "algorithms/paper_base/paper_base.hpp"
#include "vulkan/buffer.hpp"
#include "vulkan/check.hpp"
#include "vulkan/shader.hpp"
#include "vulkan/submission.hpp"
#include "vulkan/query_workspace.hpp"
#include "vulkan/dispatch_batch.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <limits>

namespace winding {
namespace {
struct Parameters {
    std::array<float,4> direction;
    std::uint32_t base,count,edge_base,edge_count,total_edges,candidate_limit;
    float t_max,epsilon;
};
static_assert(sizeof(Parameters)==48);
using GpuPoint=std::array<float,4>;
double elapsed(std::chrono::steady_clock::time_point start) {
    return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
}
}
struct PaperEvaluator::Impl {
    const VulkanContext& context;
    OrientedBoundary boundary;
    RayScene scene;
    PaperStatistics statistics;
    Vec3 center{};
    double radius=0;
    std::unique_ptr<Buffer> edges;
    VkShaderModule shader{};
    VkDescriptorSetLayout descriptor_layout{};
    VkDescriptorPool descriptors{};
    VkPipelineLayout layout{};
    VkPipeline pipeline{};
    std::unique_ptr<QueryWorkspace> workspace;
    Impl(const VulkanContext& c,const Mesh& mesh) : context(c),boundary(oriented_boundary(mesh)),scene(c,mesh) {
        statistics.scene=scene.statistics(); statistics.oriented_edges=boundary.oriented_edges;
        statistics.edge_records=boundary.edges.size(); statistics.boundary_ms=boundary.wall_ms;
        auto minimum=fp32_coordinates(mesh.vertices.front()), maximum=minimum;
        for (const auto& vertex : mesh.vertices) {
            const auto p=fp32_coordinates(vertex);
            for (std::size_t j=0;j<3;++j) { minimum[j]=std::min(minimum[j],p[j]); maximum[j]=std::max(maximum[j],p[j]); }
        }
        for (std::size_t j=0;j<3;++j) center[j]=minimum[j]+(maximum[j]-minimum[j])*.5;
        radius=std::hypot(maximum[0]-minimum[0],maximum[1]-minimum[1],maximum[2]-minimum[2])*.5;
    }
    ~Impl() {
        workspace.reset();
        const auto device=context.device();
        if (pipeline) vkDestroyPipeline(device,pipeline,nullptr);
        if (layout) vkDestroyPipelineLayout(device,layout,nullptr);
        if (descriptors) vkDestroyDescriptorPool(device,descriptors,nullptr);
        if (descriptor_layout) vkDestroyDescriptorSetLayout(device,descriptor_layout,nullptr);
        if (shader) vkDestroyShaderModule(device,shader,nullptr);
    }
    void initialize(const std::filesystem::path& path) {
        VkPhysicalDeviceProperties properties{};
        vkGetPhysicalDeviceProperties(context.physical_device(),&properties);
        const VkDeviceSize edge_bytes=std::max<std::size_t>(1,boundary.edges.size())*sizeof(BoundaryEdge);
        if (boundary.edges.size()>UINT32_MAX || edge_bytes>properties.limits.maxStorageBufferRange ||
            scene.vertex_data().range>properties.limits.maxStorageBufferRange || properties.limits.maxPerStageDescriptorStorageBuffers<4)
            throw std::runtime_error("Paper-base geometry exceeds storage-buffer limits.");
        const auto words=read_spirv(path);
        const auto device=context.device();
        edges=std::make_unique<Buffer>(context,edge_bytes,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        Buffer upload(context,edge_bytes,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        const BoundaryEdge empty{};
        if (boundary.edges.empty()) upload.write_bytes(std::as_bytes(std::span(&empty,1)));
        else upload.write_bytes(std::as_bytes(std::span(boundary.edges)));
        VkShaderModuleCreateInfo module{};
        module.sType=VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO; module.codeSize=words.size()*4; module.pCode=words.data();
        check_result(vkCreateShaderModule(device,&module,nullptr,&shader),"vkCreateShaderModule(paper base)");
        std::array<VkDescriptorSetLayoutBinding,5> bindings{};
        for (std::uint32_t i=0;i<bindings.size();++i)
            bindings[i]={i,i==0 ? VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR : VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,nullptr};
        VkDescriptorSetLayoutCreateInfo descriptor{};
        descriptor.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO; descriptor.bindingCount=5; descriptor.pBindings=bindings.data();
        check_result(vkCreateDescriptorSetLayout(device,&descriptor,nullptr,&descriptor_layout),"vkCreateDescriptorSetLayout(paper base)");
        const VkDescriptorPoolSize sizes[]{{VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR,1},{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,4}};
        VkDescriptorPoolCreateInfo pool{};
        pool.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO; pool.maxSets=1; pool.poolSizeCount=2; pool.pPoolSizes=sizes;
        check_result(vkCreateDescriptorPool(device,&pool,nullptr,&descriptors),"vkCreateDescriptorPool(paper base)");
        const VkPushConstantRange push{VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof(Parameters)};
        VkPipelineLayoutCreateInfo pipeline_layout{};
        pipeline_layout.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO; pipeline_layout.setLayoutCount=1; pipeline_layout.pSetLayouts=&descriptor_layout;
        pipeline_layout.pushConstantRangeCount=1; pipeline_layout.pPushConstantRanges=&push;
        check_result(vkCreatePipelineLayout(device,&pipeline_layout,nullptr,&layout),"vkCreatePipelineLayout(paper base)");
        VkComputePipelineCreateInfo create{};
        create.sType=VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO; create.layout=layout;
        create.stage.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO; create.stage.stage=VK_SHADER_STAGE_COMPUTE_BIT;
        create.stage.module=shader; create.stage.pName="main";
        check_result(vkCreateComputePipelines(device,VK_NULL_HANDLE,1,&create,nullptr,&pipeline),"vkCreateComputePipelines(paper base)");
        Submission submission(context);
        const auto commands=submission.begin();
        const VkBufferCopy copy{0,0,edge_bytes};
        vkCmdCopyBuffer(commands,upload.handle(),edges->handle(),1,&copy);
        memory_barrier(commands,VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT,
                       VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_READ_BIT);
        statistics.edge_upload_ms=submission.finish();
    }
};

PaperEvaluator::PaperEvaluator(const VulkanContext& context,const Mesh& mesh,const std::filesystem::path& shader) {
    const auto start=std::chrono::steady_clock::now();
    impl_=std::make_unique<Impl>(context,mesh);
    impl_->initialize(shader); impl_->statistics.setup_ms=elapsed(start);
}
PaperEvaluator::~PaperEvaluator()=default;
const PaperStatistics& PaperEvaluator::statistics() const { return impl_->statistics; }

PaperResult PaperEvaluator::evaluate(std::span<const Vec3> queries,const PaperOptions& options) {
    const auto start=std::chrono::steady_clock::now();
    const auto checkpoint=[&] { if (options.keep_going && !options.keep_going()) throw BruteForceCancelled(); };
    checkpoint();
    if (queries.empty() || queries.size()>UINT32_MAX || !options.query_batch || options.query_batch>4096 || !options.edge_batch ||
        options.edge_batch>262144 || !options.candidate_limit || options.candidate_limit>262144 ||
        !std::isfinite(options.barycentric_epsilon) || options.barycentric_epsilon<0 || options.barycentric_epsilon>1.0f/3 ||
        !options.dispatches_per_submit || options.dispatches_per_submit>256)
        throw std::runtime_error("Invalid paper-base query count, batch, candidate limit, or epsilon.");
    const auto& context=impl_->context;
    const auto device=context.device();
    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(context.physical_device(),&properties);
    const auto capacity=((queries.size()+63)/64)*64+16;
    const VkDeviceSize input_bytes=queries.size()*sizeof(GpuPoint), output_bytes=capacity*sizeof(PaperSample);
    if (std::max(input_bytes,output_bytes)>properties.limits.maxStorageBufferRange)
        throw std::runtime_error("Paper-base query buffers exceed device limits.");
    const auto direction=fp32_coordinates(options.direction);
    const double length=std::hypot(direction[0],direction[1],direction[2]);
    if (!length) throw std::runtime_error("Paper-base ray direction becomes zero in FP32.");
    // Same adaptive tiling as paper_robust/ray_retry: keep the query batch large
    // and shrink the edge tile to bound cone work at 262,144 query/edge pairs.
    const auto batch=std::min({options.query_batch,
        67108864/std::min(impl_->statistics.scene.triangles,options.candidate_limit),std::uint32_t(queries.size())});
    const auto edge_batch=std::min(options.edge_batch,262144/batch);
    if (properties.limits.maxComputeWorkGroupInvocations<64 || properties.limits.maxComputeWorkGroupSize[0]<64 ||
        (batch+63)/64>properties.limits.maxComputeWorkGroupCount[0]) throw std::runtime_error("Paper-base workgroups exceed device limits.");
    std::vector<GpuPoint> points; points.reserve(queries.size());
    double maximum_distance=0;
    for (const auto& query : queries) {
        const auto q=fp32_coordinates(query);
        points.push_back({static_cast<float>(q[0]),static_cast<float>(q[1]),static_cast<float>(q[2]),0});
        const auto dx=q[0]-impl_->center[0],dy=q[1]-impl_->center[1],dz=q[2]-impl_->center[2];
        maximum_distance=std::max(maximum_distance,dx*dx+dy*dy+dz*dz);
        if (points.size()%256==0) checkpoint();
    }
    maximum_distance=std::sqrt(maximum_distance);
    const double reach=(maximum_distance+impl_->radius+std::max(1.0,impl_->radius*.01))/length;
    if (!std::isfinite(reach) || reach>std::numeric_limits<float>::max() || reach<std::numeric_limits<float>::min())
        throw std::runtime_error("Paper-base ray range is not representable in FP32.");
    const auto ray_max=static_cast<float>(reach);
    checkpoint();
    const bool reused=impl_->workspace && impl_->workspace->matches(input_bytes,output_bytes);
    if (!reused) { impl_->workspace.reset(); impl_->workspace=std::make_unique<QueryWorkspace>(context,input_bytes,output_bytes); }
    auto& ws=*impl_->workspace;
    auto& gpu_queries=ws.gpu_queries; auto& gpu_output=ws.gpu_output; auto& upload=ws.upload; auto& download=ws.download;
    upload.write_bytes(std::as_bytes(std::span(points)));
    // Previous evaluations have completed their submissions before returning.
    check_result(vkResetDescriptorPool(device,impl_->descriptors,0),"vkResetDescriptorPool(paper base)");
    VkDescriptorSetAllocateInfo allocate{};
    allocate.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO; allocate.descriptorPool=impl_->descriptors;
    allocate.descriptorSetCount=1; allocate.pSetLayouts=&impl_->descriptor_layout;
    VkDescriptorSet descriptor{};
    check_result(vkAllocateDescriptorSets(device,&allocate,&descriptor),"vkAllocateDescriptorSets(paper base)");
    const auto tlas=impl_->scene.tlas();
    VkWriteDescriptorSetAccelerationStructureKHR acceleration{};
    acceleration.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR; acceleration.accelerationStructureCount=1;
    acceleration.pAccelerationStructures=&tlas;
    const VkDescriptorBufferInfo buffers[]{impl_->scene.vertex_data(),{impl_->edges->handle(),0,impl_->edges->size()},
                                         {gpu_queries.handle(),0,input_bytes},{gpu_output.handle(),0,output_bytes}};
    std::array<VkWriteDescriptorSet,5> writes{};
    for (std::uint32_t i=0;i<writes.size();++i) {
        auto& w=writes[i]; w.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; w.dstSet=descriptor; w.dstBinding=i; w.descriptorCount=1;
        w.descriptorType=i==0 ? VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR : VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        if (i) w.pBufferInfo=&buffers[i-1]; else w.pNext=&acceleration;
    }
    vkUpdateDescriptorSets(device,5,writes.data(),0,nullptr);
    auto& submission=ws.submission; const auto initial_submissions=submission.count();
    DispatchBatch work(submission,options.dispatches_per_submit);
    PaperResult result;
    result.field.workspace_reused=reused;
    auto commands=submission.begin();
    const VkBufferCopy input_copy{0,0,input_bytes};
    vkCmdCopyBuffer(commands,upload.handle(),gpu_queries.handle(),1,&input_copy);
    vkCmdFillBuffer(commands,gpu_output.handle(),0,VK_WHOLE_SIZE,0xcdcdcdcdU);
    memory_barrier(commands,VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT,
                   VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_READ_BIT | VK_ACCESS_2_SHADER_WRITE_BIT);
    memory_barrier(commands,VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,VK_ACCESS_2_ACCELERATION_STRUCTURE_WRITE_BIT_KHR,
                   VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_ACCELERATION_STRUCTURE_READ_BIT_KHR);
    result.field.upload_ms=submission.finish();
    const auto edges=static_cast<std::uint32_t>(impl_->boundary.edges.size());
    for (std::size_t base=0;base<queries.size();) {
        const auto count=static_cast<std::uint32_t>(std::min<std::size_t>(batch,queries.size()-base));
        std::uint32_t edge_base=0;
        do {
            checkpoint();
            const auto edge_count=std::min(edge_batch,edges-edge_base);
            work.record(0,[&](VkCommandBuffer cmd) {
            memory_barrier(cmd,VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_WRITE_BIT,
                           VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_READ_BIT | VK_ACCESS_2_SHADER_WRITE_BIT);
            vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,impl_->pipeline);
            vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,impl_->layout,0,1,&descriptor,0,nullptr);
            const Parameters p{{static_cast<float>(direction[0]),static_cast<float>(direction[1]),static_cast<float>(direction[2]),0},
                static_cast<std::uint32_t>(base),count,edge_base,edge_count,edges,options.candidate_limit,ray_max,options.barycentric_epsilon};
            vkCmdPushConstants(cmd,impl_->layout,VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof(p),&p);
            vkCmdDispatch(cmd,(count+63)/64,1,1);
            });
            edge_base+=edge_count;
        } while (edge_base<edges);
        base+=count;
    }
    checkpoint();
    work.flush();
    commands=submission.begin();
    memory_barrier(commands,VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
        VK_ACCESS_2_SHADER_WRITE_BIT | VK_ACCESS_2_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_READ_BIT);
    const VkBufferCopy output_copy{0,0,output_bytes};
    vkCmdCopyBuffer(commands,gpu_output.handle(),download.handle(),1,&output_copy);
    memory_barrier(commands,VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_2_HOST_BIT,VK_ACCESS_2_HOST_READ_BIT);
    result.field.download_ms=submission.finish();
    const auto* bytes=static_cast<const std::byte*>(download.map_for_read());
    result.diagnostics.resize(queries.size()); result.field.values.reserve(queries.size());
    std::memcpy(result.diagnostics.data(),bytes,queries.size()*sizeof(PaperSample));
    for (std::size_t i=queries.size()*sizeof(PaperSample);i<output_bytes;i+=4) {
        std::uint32_t word; std::memcpy(&word,bytes+i,4);
        if (word!=0xcdcdcdcdU) throw std::runtime_error("Paper-base shader overwrote an output guard.");
    }
    for (const auto& sample : result.diagnostics) {
        if (sample.back_hits+sample.front_hits>options.candidate_limit || sample.near_edge_hits>sample.back_hits+sample.front_hits || (sample.flags & ~31U))
            throw std::runtime_error("Invalid paper-base diagnostic readback.");
        result.field.values.push_back(sample.value);
    }
    result.field.compute_ms=work.compute_ms; result.field.dispatches=work.dispatches;
    result.field.submissions=submission.count()-initial_submissions; result.field.wall_ms=elapsed(start);
    return result;
}
} // namespace winding
