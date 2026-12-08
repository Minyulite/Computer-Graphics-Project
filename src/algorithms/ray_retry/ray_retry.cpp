#include "algorithms/ray_retry/ray_retry.hpp"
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
    std::uint32_t base,count,tile_base,tile_count;
    std::uint32_t total_edges,total_faces,phase,attempt;
    std::uint32_t max_retries,candidate_limit;
    float epsilon,proximity;
    std::uint32_t slot_base=0;
    std::uint32_t slot_end=0;
};
static_assert(sizeof(Parameters)==56);
using GpuPoint=std::array<float,4>;
double elapsed(std::chrono::steady_clock::time_point start) {
    return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
}
}
struct RayRetryEvaluator::Impl {
    const VulkanContext& context;
    OrientedBoundary boundary;
    RayScene scene;
    PaperStatistics statistics;
    Vec3 center{};
    double radius=0,coordinate_scale=0;
    std::unique_ptr<Buffer> edges;
    VkShaderModule shader{};
    VkDescriptorSetLayout descriptor_layout{};
    VkDescriptorPool descriptors{};
    VkPipelineLayout layout{};
    std::array<VkPipeline,3> pipelines{};
    std::unique_ptr<QueryWorkspace> workspace;
    std::unique_ptr<BruteForceEvaluator> fallback;
    Impl(const VulkanContext& c,const Mesh& mesh) : context(c),boundary(oriented_boundary(mesh)),scene(c,mesh) {
        statistics.scene=scene.statistics(); statistics.oriented_edges=boundary.oriented_edges;
        statistics.edge_records=boundary.edges.size(); statistics.boundary_ms=boundary.wall_ms;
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
        const VkDeviceSize bytes=std::max<std::size_t>(1,boundary.edges.size())*sizeof(BoundaryEdge);
        if (boundary.edges.size()>UINT32_MAX || std::max({bytes,scene.vertex_data().range,scene.index_data().range})>
            properties.limits.maxStorageBufferRange || properties.limits.maxPerStageDescriptorStorageBuffers<6 ||
            properties.limits.maxDescriptorSetStorageBuffers<6 || properties.limits.maxPushConstantsSize<sizeof(Parameters))
            throw std::runtime_error("Ray-retry geometry/descriptors exceed device limits.");
        edges=std::make_unique<Buffer>(context,bytes,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        Buffer upload(context,bytes,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        const BoundaryEdge empty{};
        if (boundary.edges.empty()) upload.write_bytes(std::as_bytes(std::span(&empty,1)));
        else upload.write_bytes(std::as_bytes(std::span(boundary.edges)));
        const auto words=read_spirv(path);
        VkShaderModuleCreateInfo module{}; module.sType=VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        module.codeSize=words.size()*4; module.pCode=words.data();
        check_result(vkCreateShaderModule(device,&module,nullptr,&shader),"vkCreateShaderModule(ray retry)");
        std::array<VkDescriptorSetLayoutBinding,7> bindings{};
        for (std::uint32_t i=0;i<bindings.size();++i)
            bindings[i]={i,i==0?VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR:VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,nullptr};
        VkDescriptorSetLayoutCreateInfo descriptor{}; descriptor.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        descriptor.bindingCount=7; descriptor.pBindings=bindings.data();
        check_result(vkCreateDescriptorSetLayout(device,&descriptor,nullptr,&descriptor_layout),"vkCreateDescriptorSetLayout(ray retry)");
        const VkDescriptorPoolSize sizes[]{{VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR,1},{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,6}};
        VkDescriptorPoolCreateInfo pool{}; pool.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        pool.maxSets=1; pool.poolSizeCount=2; pool.pPoolSizes=sizes;
        check_result(vkCreateDescriptorPool(device,&pool,nullptr,&descriptors),"vkCreateDescriptorPool(ray retry)");
        const VkPushConstantRange push{VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof(Parameters)};
        VkPipelineLayoutCreateInfo pipeline_layout{}; pipeline_layout.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        pipeline_layout.setLayoutCount=1; pipeline_layout.pSetLayouts=&descriptor_layout;
        pipeline_layout.pushConstantRangeCount=1; pipeline_layout.pPushConstantRanges=&push;
        check_result(vkCreatePipelineLayout(device,&pipeline_layout,nullptr,&layout),"vkCreatePipelineLayout(ray retry)");
        VkComputePipelineCreateInfo create{}; create.sType=VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO; create.layout=layout;
        create.stage.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO; create.stage.stage=VK_SHADER_STAGE_COMPUTE_BIT;
        create.stage.module=shader; create.stage.pName="main";
        const VkSpecializationMapEntry entry{0,0,sizeof(std::uint32_t)};
        for (std::uint32_t phase=0;phase<pipelines.size();++phase) {
            const VkSpecializationInfo specialization{1,&entry,sizeof(phase),&phase}; create.stage.pSpecializationInfo=&specialization;
            check_result(vkCreateComputePipelines(device,VK_NULL_HANDLE,1,&create,nullptr,&pipelines[phase]),"vkCreateComputePipelines(ray retry phase)");
        }
        Submission submission(context); const auto commands=submission.begin();
        const VkBufferCopy copy{0,0,bytes}; vkCmdCopyBuffer(commands,upload.handle(),edges->handle(),1,&copy);
        memory_barrier(commands,VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT,
                       VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_READ_BIT);
        statistics.edge_upload_ms=submission.finish();
    }
};
RayRetryEvaluator::RayRetryEvaluator(const VulkanContext& context,const Mesh& mesh,const std::filesystem::path& shader) {
    const auto start=std::chrono::steady_clock::now();
    impl_=std::make_unique<Impl>(context,mesh); impl_->initialize(shader);
    impl_->fallback=std::make_unique<BruteForceEvaluator>(context,mesh,shader.parent_path()/"direct_fallback.comp.spv",Precision::fp32,true);
    impl_->statistics.setup_ms=elapsed(start);
}
RayRetryEvaluator::~RayRetryEvaluator()=default;
const PaperStatistics& RayRetryEvaluator::statistics() const { return impl_->statistics; }

RetryResult RayRetryEvaluator::evaluate(std::span<const Vec3> queries,const RetryOptions& options) {
    const auto start=std::chrono::steady_clock::now();
    const auto checkpoint=[&] { if (options.keep_going && !options.keep_going()) throw BruteForceCancelled(); };
    checkpoint();
    if (queries.empty() || queries.size()>UINT32_MAX || !options.query_batch || options.query_batch>4096 ||
        !options.edge_batch || options.edge_batch>262144 || !options.candidate_limit || options.candidate_limit>262144 ||
        options.max_retries>8 || options.max_retries>options.directions.size() || !options.dispatches_per_submit || options.dispatches_per_submit>256 ||
        !std::isfinite(options.barycentric_epsilon) || options.barycentric_epsilon<0 || options.barycentric_epsilon>1.f/3 ||
        !std::isfinite(options.proximity_epsilon) || options.proximity_epsilon< -1)
        throw std::runtime_error("Invalid ray-retry counts, budgets, or thresholds (maximum 8 retry directions).");
    const auto& context=impl_->context; const auto device=context.device();
    VkPhysicalDeviceProperties properties{}; vkGetPhysicalDeviceProperties(context.physical_device(),&properties);
    const auto triangles=impl_->statistics.scene.triangles;
    if (!options.readback_batch || options.readback_batch>65536) throw std::runtime_error("Readback batch must be 1..65536.");
    const auto batch=std::min(options.readback_batch,std::uint32_t(queries.size()));
    const auto dispatch_queries=std::min({options.query_batch,67108864/std::min(triangles,options.candidate_limit),batch});
    const auto edge_batch=std::min(options.edge_batch,262144/dispatch_queries);
    if (properties.limits.maxComputeWorkGroupInvocations<64 || properties.limits.maxComputeWorkGroupSize[0]<64 ||
        (batch+63)/64>properties.limits.maxComputeWorkGroupCount[0]) throw std::runtime_error("Ray-retry workgroups exceed device limits.");
    const VkDeviceSize input_bytes=queries.size()*sizeof(GpuPoint),direction_bytes=(options.max_retries+1)*sizeof(GpuPoint);
    const auto capacity=((batch+63)/64)*64+16;
    const VkDeviceSize output_bytes=capacity*sizeof(RetrySample);
    if (std::max(input_bytes,output_bytes)>properties.limits.maxStorageBufferRange)
        throw std::runtime_error("Ray-retry query buffers exceed storage-buffer limits.");
    std::vector<GpuPoint> points; points.reserve(queries.size());
    double maximum_distance=0;
    for (const auto& query : queries) {
        const auto q=fp32_coordinates(query);
        points.push_back({static_cast<float>(q[0]),static_cast<float>(q[1]),static_cast<float>(q[2]),0});
        const auto dx=q[0]-impl_->center[0],dy=q[1]-impl_->center[1],dz=q[2]-impl_->center[2];
        maximum_distance=std::max(maximum_distance,dx*dx+dy*dy+dz*dz);
        if (points.size()%256==0) checkpoint();
    }
    std::vector<GpuPoint> schedule;
    maximum_distance=std::sqrt(maximum_distance);
    for (std::uint32_t i=0;i<=options.max_retries;++i) {
        const auto d=fp32_coordinates(i==0?options.direction:options.directions[i-1]);
        const auto norm=std::hypot(d[0],d[1],d[2]);
        if (!norm || norm>std::sqrt(std::numeric_limits<float>::max()) || norm<std::sqrt(std::numeric_limits<float>::min()))
            throw std::runtime_error("Ray-retry direction norm is not representable for FP32 proximity checks.");
        const auto reach=(maximum_distance+impl_->radius+std::max(1.,impl_->radius*.01))/norm;
        if (!std::isfinite(reach) || reach>std::numeric_limits<float>::max() || reach<std::numeric_limits<float>::min())
            throw std::runtime_error("Ray-retry ray range is not representable in FP32.");
        schedule.push_back({static_cast<float>(d[0]),static_cast<float>(d[1]),static_cast<float>(d[2]),static_cast<float>(reach)});
    }
    const auto proximity=options.proximity_epsilon<0 ? static_cast<float>(32*std::numeric_limits<float>::epsilon()*
        std::max(impl_->radius,impl_->coordinate_scale)):options.proximity_epsilon;
    if (!std::isfinite(proximity)) throw std::runtime_error("Ray-retry proximity threshold overflow.");
    checkpoint();
    const bool reused=impl_->workspace && impl_->workspace->matches(input_bytes,output_bytes,0,144);
    if (!reused) { impl_->workspace.reset(); impl_->workspace=std::make_unique<QueryWorkspace>(context,input_bytes,output_bytes,0,144); }
    auto& ws=*impl_->workspace;
    auto& gpu_queries=ws.gpu_queries; auto& gpu_directions=*ws.gpu_directions; auto& gpu_output=ws.gpu_output;
    auto& upload=ws.upload; auto& download=ws.download;
    upload.write_bytes(std::as_bytes(std::span(points))); upload.write_bytes(std::as_bytes(std::span(schedule)),input_bytes);
    check_result(vkResetDescriptorPool(device,impl_->descriptors,0),"vkResetDescriptorPool(ray retry)");
    VkDescriptorSetAllocateInfo allocate{}; allocate.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocate.descriptorPool=impl_->descriptors; allocate.descriptorSetCount=1; allocate.pSetLayouts=&impl_->descriptor_layout;
    VkDescriptorSet descriptor{}; check_result(vkAllocateDescriptorSets(device,&allocate,&descriptor),"vkAllocateDescriptorSets(ray retry)");
    const auto tlas=impl_->scene.tlas();
    VkWriteDescriptorSetAccelerationStructureKHR acceleration{};
    acceleration.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR; acceleration.accelerationStructureCount=1;
    acceleration.pAccelerationStructures=&tlas;
    const VkDescriptorBufferInfo buffers[]{impl_->scene.vertex_data(),impl_->scene.index_data(),{impl_->edges->handle(),0,impl_->edges->size()},
        {gpu_queries.handle(),0,input_bytes},{gpu_output.handle(),0,output_bytes},{gpu_directions.handle(),0,direction_bytes}};
    std::array<VkWriteDescriptorSet,7> writes{};
    for (std::uint32_t i=0;i<writes.size();++i) {
        auto& w=writes[i]; w.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; w.dstSet=descriptor; w.dstBinding=i; w.descriptorCount=1;
        w.descriptorType=i==0?VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR:VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        if (i) w.pBufferInfo=&buffers[i-1]; else w.pNext=&acceleration;
    }
    vkUpdateDescriptorSets(device,7,writes.data(),0,nullptr);
    auto& submission=ws.submission; const auto initial_submissions=submission.count();
    DispatchBatch work(submission,options.dispatches_per_submit);
    RetryResult result; result.field.values.reserve(queries.size()); result.diagnostics.reserve(queries.size());
    result.field.workspace_reused=reused;
    auto commands=submission.begin();
    const VkBufferCopy input_copy{0,0,input_bytes},direction_copy{input_bytes,0,direction_bytes};
    vkCmdCopyBuffer(commands,upload.handle(),gpu_queries.handle(),1,&input_copy);
    vkCmdCopyBuffer(commands,upload.handle(),gpu_directions.handle(),1,&direction_copy);
    memory_barrier(commands,VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_READ_BIT);
    memory_barrier(commands,VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,VK_ACCESS_2_ACCELERATION_STRUCTURE_WRITE_BIT_KHR,
                   VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_ACCELERATION_STRUCTURE_READ_BIT_KHR);
    result.field.upload_ms=submission.finish();
    const auto edge_count=static_cast<std::uint32_t>(impl_->boundary.edges.size());
    for (std::size_t base=0;base<queries.size();) {
        const auto count=static_cast<std::uint32_t>(std::min<std::size_t>(batch,queries.size()-base));
        checkpoint(); work.record(6,[&](VkCommandBuffer cmd) {
            vkCmdFillBuffer(cmd,gpu_output.handle(),0,VK_WHOLE_SIZE,0xcdcdcdcdU);
            memory_barrier(cmd,VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT,
                           VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_READ_BIT|VK_ACCESS_2_SHADER_WRITE_BIT);
        },false);
        const auto dispatch=[&](std::uint32_t phase,std::uint32_t attempt,std::uint32_t tile_base=0,std::uint32_t tile_count=0) {
            for (std::uint32_t slot=0;slot<count;slot+=dispatch_queries) {
            const auto lanes=std::min(dispatch_queries,count-slot);
            checkpoint(); work.record(phase,[&](VkCommandBuffer cmd) {
            if (slot==0) memory_barrier(cmd,VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_WRITE_BIT,
                           VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_READ_BIT|VK_ACCESS_2_SHADER_WRITE_BIT);
            vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,impl_->pipelines[phase]);
            vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,impl_->layout,0,1,&descriptor,0,nullptr);
            const Parameters p{static_cast<std::uint32_t>(base),count,tile_base,tile_count,edge_count,triangles,phase,attempt,
                options.max_retries,options.candidate_limit,options.barycentric_epsilon,proximity,slot,slot+lanes};
            vkCmdPushConstants(cmd,impl_->layout,VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof(p),&p);
            vkCmdDispatch(cmd,(lanes+63)/64,1,1);
            });
            }
        };
        const auto read_results=[&] {
            checkpoint(); work.record(7,[&](VkCommandBuffer cmd) {
                memory_barrier(cmd,VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT|VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
                               VK_ACCESS_2_SHADER_WRITE_BIT|VK_ACCESS_2_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_READ_BIT);
                const VkBufferCopy output_copy{0,0,output_bytes}; vkCmdCopyBuffer(cmd,gpu_output.handle(),download.handle(),1,&output_copy);
                memory_barrier(cmd,VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_2_HOST_BIT,VK_ACCESS_2_HOST_READ_BIT);
            },false);
            work.flush(); return static_cast<const std::byte*>(download.map_for_read());
        };
        const std::byte* bytes=nullptr;
        for (std::uint32_t attempt=0;attempt<=options.max_retries;++attempt) {
            dispatch(0,attempt);
            for (std::uint32_t first=0;first<edge_count;) { const auto n=std::min(edge_batch,edge_count-first); dispatch(1,attempt,first,n); first+=n; }
            dispatch(2,attempt);
            bytes=read_results(); bool pending=false;
            for (std::uint32_t i=0;i<count;++i) {
                RetrySample s; std::memcpy(&s,bytes+i*sizeof(s),sizeof(s));
                if (s.direction_index==UINT32_MAX && !(s.flags&64U)) { pending=true; break; }
            }
            if (!pending) break;
        }
        for (VkDeviceSize i=count*sizeof(RetrySample);i<output_bytes;i+=4) {
            std::uint32_t word; std::memcpy(&word,bytes+i,4);
            if (word!=0xcdcdcdcdU) throw std::runtime_error("Ray-retry shader overwrote an output guard.");
        }
        for (std::uint32_t i=0;i<count;++i) {
            RetrySample s; std::memcpy(&s,bytes+i*sizeof(RetrySample),sizeof(s));
            const auto hits=s.back_hits+s.front_hits; const bool direct=(s.flags&64U)!=0;
            if (!s.attempts || s.attempts>options.max_retries+1 || hits>options.candidate_limit || s.near_edge_hits>hits ||
                s.total_candidates<hits || s.total_candidates>s.attempts*options.candidate_limit || (s.flags&~1535U) ||
                (s.attempt_flags&~31U) || (s.primary_flags&~31U) || (s.warning_flags&~31U) || (s.flags&31U)!=s.warning_flags ||
                (direct ? s.direction_index!=UINT32_MAX || s.fallback_faces!=0 :
                    s.direction_index!=s.attempts-1 || s.fallback_faces!=0 || s.attempt_flags!=0) ||
                ((s.flags&1024U)!=0)!=(s.attempts>1) || ((s.flags&32U)!=0)!=(!direct && s.attempts>1) ||
                ((s.flags&128U)!=0 && !direct) || (!std::isfinite(s.value) && !(s.flags&(256U|64U))))
                throw std::runtime_error("Invalid ray-retry diagnostic readback.");
            result.diagnostics.push_back(s); result.field.values.push_back(s.value);
        }
        base+=count;
    }
    for (unsigned i=0;i<6;++i) result.field.compute_ms+=work.phase_ms[i];
    result.field.upload_ms+=work.phase_ms[6]; result.field.download_ms=work.phase_ms[7]; result.field.dispatches=work.dispatches;
    result.field.submissions=submission.count()-initial_submissions;
    result.trace_ms=work.phase_ms[0]; result.cone_ms=work.phase_ms[1]; result.decision_ms=work.phase_ms[2]; result.fallback_ms=work.phase_ms[3];
    resolve_surface_fallback(*impl_->fallback,queries,result,options);
    result.field.wall_ms=elapsed(start); return result;
}
} // namespace winding
