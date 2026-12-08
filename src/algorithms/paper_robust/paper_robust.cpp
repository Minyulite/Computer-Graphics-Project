#include "algorithms/paper_robust/paper_robust.hpp"
#include "mesh/robust_topology.hpp"
#include "vulkan/buffer.hpp"
#include "vulkan/check.hpp"
#include "vulkan/shader.hpp"
#include "vulkan/submission.hpp"
#include "vulkan/query_workspace.hpp"
#include "vulkan/dispatch_batch.hpp"
#include "algorithms/brute_force/surface_fallback.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <limits>

namespace winding {
namespace {
struct Parameters {
    std::array<float,4> direction;
    std::uint32_t base,count,tile_base,tile_count;
    std::uint32_t total_edges,total_faces,phase,patch_capacity;
    std::uint32_t face_edges_offset,candidate_limit;
    float t_max,epsilon,proximity;
    std::uint32_t reserved0=0,reserved1=0,reserved2=0;
};
static_assert(sizeof(Parameters)==80);
using GpuPoint=std::array<float,4>;
double elapsed(std::chrono::steady_clock::time_point start) {
    return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
}
}
struct PaperRobustEvaluator::Impl {
    const VulkanContext& context;
    RobustTopology topology;
    RayScene scene;
    RobustStatistics statistics;
    Vec3 center{};
    double radius=0,coordinate_scale=0;
    std::unique_ptr<Buffer> edges,metadata;
    VkShaderModule shader{};
    VkDescriptorSetLayout descriptor_layout{};
    VkDescriptorPool descriptors{};
    VkPipelineLayout layout{};
    std::array<VkPipeline,5> pipelines{};
    std::unique_ptr<QueryWorkspace> workspace;
    std::unique_ptr<BruteForceEvaluator> fallback;
    Impl(const VulkanContext& c,const Mesh& mesh) : context(c),topology(robust_topology(mesh)),scene(c,mesh) {
        statistics.scene=scene.statistics(); statistics.oriented_edges=topology.boundary.oriented_edges;
        statistics.edge_records=topology.boundary.edges.size(); statistics.topology_ms=topology.wall_ms;
        auto minimum=fp32_coordinates(mesh.vertices.front()),maximum=minimum;
        for (const auto& vertex : mesh.vertices) {
            const auto q=fp32_coordinates(vertex);
            for (unsigned j=0;j<3;++j) {
                minimum[j]=std::min(minimum[j],q[j]); maximum[j]=std::max(maximum[j],q[j]);
                coordinate_scale=std::max(coordinate_scale,std::abs(q[j]));
            }
        }
        for (unsigned j=0;j<3;++j) center[j]=minimum[j]+(maximum[j]-minimum[j])*.5;
        radius=std::hypot(maximum[0]-minimum[0],maximum[1]-minimum[1],maximum[2]-minimum[2])*.5;
    }
    ~Impl() {
        workspace.reset();
        const auto device=context.device();
        for (auto pipeline:pipelines) if (pipeline) vkDestroyPipeline(device,pipeline,nullptr);
        if (layout) vkDestroyPipelineLayout(device,layout,nullptr);
        if (descriptors) vkDestroyDescriptorPool(device,descriptors,nullptr);
        if (descriptor_layout) vkDestroyDescriptorSetLayout(device,descriptor_layout,nullptr);
        if (shader) vkDestroyShaderModule(device,shader,nullptr);
    }
    void initialize(const std::filesystem::path& path) {
        const auto device=context.device();
        VkPhysicalDeviceProperties properties{}; vkGetPhysicalDeviceProperties(context.physical_device(),&properties);
        statistics.boundary_bytes=std::max<std::size_t>(1,topology.boundary.edges.size())*sizeof(BoundaryEdge);
        statistics.topology_bytes=topology.words.size()*sizeof(std::uint32_t);
        if (std::max({statistics.boundary_bytes,statistics.topology_bytes,scene.vertex_data().range,scene.index_data().range})>
            properties.limits.maxStorageBufferRange || properties.limits.maxPerStageDescriptorStorageBuffers<7 ||
            properties.limits.maxDescriptorSetStorageBuffers<7 || properties.limits.maxPushConstantsSize<sizeof(Parameters))
            throw std::runtime_error("Paper-robust metadata/descriptors exceed device limits.");
        edges=std::make_unique<Buffer>(context,statistics.boundary_bytes,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        metadata=std::make_unique<Buffer>(context,statistics.topology_bytes,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        Buffer upload(context,statistics.boundary_bytes+statistics.topology_bytes,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                      VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        const BoundaryEdge empty{};
        if (topology.boundary.edges.empty()) upload.write_bytes(std::as_bytes(std::span(&empty,1)));
        else upload.write_bytes(std::as_bytes(std::span(topology.boundary.edges)));
        upload.write_bytes(std::as_bytes(std::span(topology.words)),statistics.boundary_bytes);
        const auto words=read_spirv(path);
        VkShaderModuleCreateInfo module{}; module.sType=VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        module.codeSize=words.size()*4; module.pCode=words.data();
        check_result(vkCreateShaderModule(device,&module,nullptr,&shader),"vkCreateShaderModule(paper robust)");
        std::array<VkDescriptorSetLayoutBinding,8> bindings{};
        for (std::uint32_t i=0;i<bindings.size();++i)
            bindings[i]={i,i==0?VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR:VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,nullptr};
        VkDescriptorSetLayoutCreateInfo descriptor{}; descriptor.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        descriptor.bindingCount=8; descriptor.pBindings=bindings.data();
        check_result(vkCreateDescriptorSetLayout(device,&descriptor,nullptr,&descriptor_layout),"vkCreateDescriptorSetLayout(paper robust)");
        const VkDescriptorPoolSize sizes[]{{VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR,1},{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,7}};
        VkDescriptorPoolCreateInfo pool{}; pool.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        pool.maxSets=1; pool.poolSizeCount=2; pool.pPoolSizes=sizes;
        check_result(vkCreateDescriptorPool(device,&pool,nullptr,&descriptors),"vkCreateDescriptorPool(paper robust)");
        const VkPushConstantRange push{VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof(Parameters)};
        VkPipelineLayoutCreateInfo pipeline_layout{}; pipeline_layout.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        pipeline_layout.setLayoutCount=1; pipeline_layout.pSetLayouts=&descriptor_layout;
        pipeline_layout.pushConstantRangeCount=1; pipeline_layout.pPushConstantRanges=&push;
        check_result(vkCreatePipelineLayout(device,&pipeline_layout,nullptr,&layout),"vkCreatePipelineLayout(paper robust)");
        VkComputePipelineCreateInfo create{}; create.sType=VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO; create.layout=layout;
        create.stage.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO; create.stage.stage=VK_SHADER_STAGE_COMPUTE_BIT;
        create.stage.module=shader; create.stage.pName="main";
        const VkSpecializationMapEntry entry{0,0,sizeof(std::uint32_t)};
        for (std::uint32_t phase=0;phase<pipelines.size();++phase) {
            const VkSpecializationInfo specialization{1,&entry,sizeof(phase),&phase}; create.stage.pSpecializationInfo=&specialization;
            check_result(vkCreateComputePipelines(device,VK_NULL_HANDLE,1,&create,nullptr,&pipelines[phase]),"vkCreateComputePipelines(paper robust phase)");
        }
        Submission submission(context);
        const auto commands=submission.begin();
        const VkBufferCopy boundary_copy{0,0,statistics.boundary_bytes},topology_copy{statistics.boundary_bytes,0,statistics.topology_bytes};
        vkCmdCopyBuffer(commands,upload.handle(),edges->handle(),1,&boundary_copy);
        vkCmdCopyBuffer(commands,upload.handle(),metadata->handle(),1,&topology_copy);
        memory_barrier(commands,VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT,
                       VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_READ_BIT);
        statistics.upload_ms=submission.finish();
    }
};
PaperRobustEvaluator::PaperRobustEvaluator(const VulkanContext& context,const Mesh& mesh,const std::filesystem::path& shader) {
    const auto start=std::chrono::steady_clock::now();
    impl_=std::make_unique<Impl>(context,mesh); impl_->initialize(shader);
    impl_->fallback=std::make_unique<BruteForceEvaluator>(context,mesh,shader.parent_path()/"direct_fallback.comp.spv",Precision::fp32,true);
    impl_->statistics.setup_ms=elapsed(start);
}
PaperRobustEvaluator::~PaperRobustEvaluator()=default;
const RobustStatistics& PaperRobustEvaluator::statistics() const { return impl_->statistics; }

RobustResult PaperRobustEvaluator::evaluate(std::span<const Vec3> queries,const RobustOptions& options) {
    const auto start=std::chrono::steady_clock::now();
    const auto checkpoint=[&] { if (options.keep_going && !options.keep_going()) throw BruteForceCancelled(); };
    checkpoint();
    if (queries.empty() || queries.size()>UINT32_MAX || !options.query_batch || options.query_batch>4096 ||
        !options.edge_batch || options.edge_batch>262144 || !options.candidate_limit || options.candidate_limit>262144 ||
        !options.patch_capacity || options.patch_capacity>256 || !std::isfinite(options.barycentric_epsilon) ||
        options.barycentric_epsilon<0 || options.barycentric_epsilon>1.f/3 || !std::isfinite(options.proximity_epsilon) ||
        options.proximity_epsilon< -1 || !options.dispatches_per_submit || options.dispatches_per_submit>256)
        throw std::runtime_error("Invalid paper-robust query count, budgets, or thresholds.");
    const auto& context=impl_->context; const auto device=context.device();
    VkPhysicalDeviceProperties properties{}; vkGetPhysicalDeviceProperties(context.physical_device(),&properties);
    const auto direction=fp32_coordinates(options.direction);
    const double direction_length=std::hypot(direction[0],direction[1],direction[2]);
    if (!direction_length || direction_length>std::sqrt(std::numeric_limits<float>::max()) ||
        direction_length<std::sqrt(std::numeric_limits<float>::min()))
        throw std::runtime_error("Paper-robust ray norm is not representable for FP32 proximity checks.");
    const auto triangles=impl_->statistics.scene.triangles;
    if (!options.readback_batch || options.readback_batch>65536) throw std::runtime_error("Readback batch must be 1..65536.");
    const auto batch=std::min(options.readback_batch,std::uint32_t(queries.size()));
    const auto dispatch_queries=std::min({options.query_batch,67108864/std::min(triangles,options.candidate_limit),batch});
    const auto patch_queries=std::min(dispatch_queries,16777216/(3*options.patch_capacity*options.patch_capacity));
    const auto edge_batch=std::min(options.edge_batch,262144/dispatch_queries);
    if (properties.limits.maxComputeWorkGroupInvocations<64 || properties.limits.maxComputeWorkGroupSize[0]<64 ||
        (batch+63)/64>properties.limits.maxComputeWorkGroupCount[0]) throw std::runtime_error("Paper-robust workgroups exceed device limits.");
    const VkDeviceSize input_bytes=queries.size()*sizeof(GpuPoint);
    const auto capacity=((batch+63)/64)*64+16;
    const VkDeviceSize output_bytes=capacity*sizeof(RobustSample),scratch_bytes=(std::uint64_t{batch}*options.patch_capacity+16)*4;
    if (std::max({input_bytes,output_bytes,scratch_bytes})>properties.limits.maxStorageBufferRange)
        throw std::runtime_error("Paper-robust query buffers exceed storage-buffer limits.");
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
    const auto reach=(maximum_distance+impl_->radius+std::max(1.,impl_->radius*.01))/direction_length;
    if (!std::isfinite(reach) || reach>std::numeric_limits<float>::max() || reach<std::numeric_limits<float>::min())
        throw std::runtime_error("Paper-robust ray range is not representable in FP32.");
    const auto proximity=options.proximity_epsilon<0 ? static_cast<float>(32*std::numeric_limits<float>::epsilon()*
        std::max(impl_->radius,impl_->coordinate_scale)):options.proximity_epsilon;
    if (!std::isfinite(proximity)) throw std::runtime_error("Paper-robust proximity threshold overflow.");
    checkpoint();
    const bool reused=impl_->workspace && impl_->workspace->matches(input_bytes,output_bytes,scratch_bytes);
    if (!reused) { impl_->workspace.reset(); impl_->workspace=std::make_unique<QueryWorkspace>(context,input_bytes,output_bytes,scratch_bytes); }
    auto& ws=*impl_->workspace;
    auto& gpu_queries=ws.gpu_queries; auto& gpu_output=ws.gpu_output; auto& scratch=*ws.scratch;
    auto& upload=ws.upload; auto& download=ws.download;
    upload.write_bytes(std::as_bytes(std::span(points)));
    check_result(vkResetDescriptorPool(device,impl_->descriptors,0),"vkResetDescriptorPool(paper robust)");
    VkDescriptorSetAllocateInfo allocate{}; allocate.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocate.descriptorPool=impl_->descriptors; allocate.descriptorSetCount=1; allocate.pSetLayouts=&impl_->descriptor_layout;
    VkDescriptorSet descriptor{};
    check_result(vkAllocateDescriptorSets(device,&allocate,&descriptor),"vkAllocateDescriptorSets(paper robust)");
    const auto tlas=impl_->scene.tlas();
    VkWriteDescriptorSetAccelerationStructureKHR acceleration{};
    acceleration.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR; acceleration.accelerationStructureCount=1;
    acceleration.pAccelerationStructures=&tlas;
    const VkDescriptorBufferInfo buffers[]{impl_->scene.vertex_data(),impl_->scene.index_data(),
        {impl_->edges->handle(),0,impl_->edges->size()},{impl_->metadata->handle(),0,impl_->metadata->size()},
        {gpu_queries.handle(),0,input_bytes},{gpu_output.handle(),0,output_bytes},{scratch.handle(),0,scratch_bytes}};
    std::array<VkWriteDescriptorSet,8> writes{};
    for (std::uint32_t i=0;i<writes.size();++i) {
        auto& w=writes[i]; w.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; w.dstSet=descriptor; w.dstBinding=i; w.descriptorCount=1;
        w.descriptorType=i==0?VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR:VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        if (i) w.pBufferInfo=&buffers[i-1]; else w.pNext=&acceleration;
    }
    vkUpdateDescriptorSets(device,8,writes.data(),0,nullptr);
    auto& submission=ws.submission; const auto initial_submissions=submission.count();
    DispatchBatch work(submission,options.dispatches_per_submit);
    RobustResult result; result.field.values.reserve(queries.size()); result.diagnostics.reserve(queries.size());
    result.field.workspace_reused=reused;
    auto commands=submission.begin();
    const VkBufferCopy input_copy{0,0,input_bytes};
    vkCmdCopyBuffer(commands,upload.handle(),gpu_queries.handle(),1,&input_copy);
    memory_barrier(commands,VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT,
                   VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_READ_BIT);
    memory_barrier(commands,VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,VK_ACCESS_2_ACCELERATION_STRUCTURE_WRITE_BIT_KHR,
                   VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_ACCELERATION_STRUCTURE_READ_BIT_KHR);
    result.field.upload_ms=submission.finish();
    const auto edge_count=static_cast<std::uint32_t>(impl_->topology.boundary.edges.size());
    for (std::size_t base=0;base<queries.size();) {
        const auto count=static_cast<std::uint32_t>(std::min<std::size_t>(batch,queries.size()-base));
        checkpoint(); work.record(6,[&](VkCommandBuffer cmd) {
            vkCmdFillBuffer(cmd,gpu_output.handle(),0,VK_WHOLE_SIZE,0xcdcdcdcdU);
            vkCmdFillBuffer(cmd,scratch.handle(),0,VK_WHOLE_SIZE,0xcdcdcdcdU);
            memory_barrier(cmd,VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT,
                           VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_READ_BIT|VK_ACCESS_2_SHADER_WRITE_BIT);
        },false);
        const auto dispatch=[&](std::uint32_t phase,std::uint32_t tile_base=0,std::uint32_t tile_count=0) {
            const auto tile_queries=phase==2 ? patch_queries:dispatch_queries;
            for (std::uint32_t slot=0;slot<count;slot+=tile_queries) {
            const auto lanes=std::min(tile_queries,count-slot);
            checkpoint(); work.record(phase,[&](VkCommandBuffer cmd) {
            if (slot==0) memory_barrier(cmd,VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_WRITE_BIT,
                           VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_READ_BIT|VK_ACCESS_2_SHADER_WRITE_BIT);
            vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,impl_->pipelines[phase]);
            vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,impl_->layout,0,1,&descriptor,0,nullptr);
            const Parameters p{{static_cast<float>(direction[0]),static_cast<float>(direction[1]),static_cast<float>(direction[2]),0},
                static_cast<std::uint32_t>(base),count,tile_base,tile_count,edge_count,triangles,phase,options.patch_capacity,
                impl_->topology.face_edges_offset,options.candidate_limit,static_cast<float>(reach),options.barycentric_epsilon,proximity,slot,slot+lanes};
            vkCmdPushConstants(cmd,impl_->layout,VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof(p),&p);
            vkCmdDispatch(cmd,(lanes+63)/64,1,1);
            });
            }
        };
        dispatch(0);
        for (std::uint32_t first=0;first<edge_count;) { const auto n=std::min(edge_batch,edge_count-first); dispatch(1,first,n); first+=n; }
        dispatch(2);
        for (std::uint32_t first=0;first<edge_count;) { const auto n=std::min(edge_batch,edge_count-first); dispatch(3,first,n); first+=n; }
        dispatch(4);
        const auto read_results=[&] {
            checkpoint(); work.record(7,[&](VkCommandBuffer cmd) {
                memory_barrier(cmd,VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT|VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
                               VK_ACCESS_2_SHADER_WRITE_BIT|VK_ACCESS_2_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_READ_BIT);
                const auto guard_start=VkDeviceSize(count)*options.patch_capacity*4;
                const VkBufferCopy output_copy{0,0,output_bytes},scratch_copy{guard_start,output_bytes+guard_start,scratch_bytes-guard_start};
                vkCmdCopyBuffer(cmd,gpu_output.handle(),download.handle(),1,&output_copy);
                vkCmdCopyBuffer(cmd,scratch.handle(),download.handle(),1,&scratch_copy);
                memory_barrier(cmd,VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_2_HOST_BIT,VK_ACCESS_2_HOST_READ_BIT);
            },false);
            work.flush(); return static_cast<const std::byte*>(download.map_for_read());
        };
        const auto* bytes=read_results();
        const auto verify=[&](VkDeviceSize first,VkDeviceSize last) {
            for (auto i=first;i<last;i+=4) { std::uint32_t word; std::memcpy(&word,bytes+i,4);
                if (word!=0xcdcdcdcdU) throw std::runtime_error("Paper-robust shader overwrote a result or scratch guard."); }
        };
        verify(count*sizeof(RobustSample),output_bytes);
        verify(output_bytes+std::uint64_t{count}*options.patch_capacity*4,output_bytes+scratch_bytes);
        for (std::uint32_t i=0;i<count;++i) {
            RobustSample sample; std::memcpy(&sample,bytes+i*sizeof(RobustSample),sizeof(sample));
            if (sample.back_hits+sample.front_hits>options.candidate_limit || sample.near_edge_hits>sample.back_hits+sample.front_hits ||
                sample.patch_faces>options.patch_capacity || (sample.flags&~2047U) ||
                (sample.fallback_faces && sample.fallback_faces!=triangles) ||
                (!std::isfinite(sample.value) && !(sample.flags&(256U|64U))))
                throw std::runtime_error("Invalid paper-robust diagnostic readback.");
            result.diagnostics.push_back(sample); result.field.values.push_back(sample.value);
        }
        base+=count;
    }
    for (unsigned i=0;i<6;++i) result.field.compute_ms+=work.phase_ms[i];
    result.field.upload_ms+=work.phase_ms[6]; result.field.download_ms=work.phase_ms[7]; result.field.dispatches=work.dispatches;
    result.field.submissions=submission.count()-initial_submissions;
    result.ray_ms=work.phase_ms[0]; result.boundary_ms=work.phase_ms[1]+work.phase_ms[3];
    result.correction_ms=work.phase_ms[2]+work.phase_ms[4]; result.fallback_ms=work.phase_ms[5];
    resolve_surface_fallback(*impl_->fallback,queries,result,options);
    result.field.wall_ms=elapsed(start); return result;
}
} // namespace winding
