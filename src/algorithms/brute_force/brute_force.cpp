#include "algorithms/brute_force/brute_force.hpp"
#include "vulkan/query_workspace.hpp"
#include "vulkan/dispatch_batch.hpp"
#include "vulkan/check.hpp"
#include "vulkan/shader.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <limits>

namespace winding {
namespace {
using Float4=std::array<float,4>;
using Face4=std::array<std::uint32_t,4>;
struct Parameters { std::uint32_t query_base,query_count,face_base,face_count,total_faces; };
static_assert(sizeof(Parameters)==20);
double elapsed(std::chrono::steady_clock::time_point start) {
    return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
}
Float4 pack(const Vec3& input) {
    const auto p=fp32_coordinates(input); return {float(p[0]),float(p[1]),float(p[2]),0};
}
}
Vec3 fp32_coordinates(const Vec3& value) {
    Vec3 rounded{};
    for (std::size_t i=0;i<3;++i) {
        if (!std::isfinite(value[i]) || std::abs(value[i])>std::numeric_limits<float>::max())
            throw std::runtime_error("Coordinate is not representable as finite FP32.");
        rounded[i]=static_cast<float>(value[i]);
    }
    return rounded;
}
struct BruteForceEvaluator::Impl {
    const VulkanContext& context;
    Precision precision;
    bool cooperative=false;
    BruteForceStatistics statistics;
    std::unique_ptr<Buffer> vertices,faces;
    VkShaderModule shader{};
    VkDescriptorSetLayout descriptor_layout{};
    VkDescriptorPool descriptors{};
    VkPipelineLayout layout{};
    VkPipeline pipeline{};
    std::unique_ptr<QueryWorkspace> workspace;
    Impl(const VulkanContext& c,Precision p,bool group):context(c),precision(p),cooperative(group) {
        if (group && p!=Precision::fp32) throw std::runtime_error("Cooperative surface fallback requires FP32.");
    }
    ~Impl() {
        workspace.reset(); const auto device=context.device();
        if (pipeline) vkDestroyPipeline(device,pipeline,nullptr);
        if (layout) vkDestroyPipelineLayout(device,layout,nullptr);
        if (descriptors) vkDestroyDescriptorPool(device,descriptors,nullptr);
        if (descriptor_layout) vkDestroyDescriptorSetLayout(device,descriptor_layout,nullptr);
        if (shader) vkDestroyShaderModule(device,shader,nullptr);
    }
    void initialize(const Mesh& mesh,const std::filesystem::path& path) {
        const auto start=std::chrono::steady_clock::now(); const auto device=context.device();
        if (mesh.vertices.empty() || mesh.triangles.empty() || mesh.vertices.size()>UINT32_MAX || mesh.triangles.size()>UINT32_MAX)
            throw std::runtime_error("Brute force needs nonempty vertices/faces with 32-bit indices.");
        if (precision==Precision::fp64 && !context.device_info().shader_float64) throw std::runtime_error("This device does not support shaderFloat64.");
        VkPhysicalDeviceProperties properties{}; vkGetPhysicalDeviceProperties(context.physical_device(),&properties);
        const VkDeviceSize vertex_bytes=mesh.vertices.size()*sizeof(Float4),face_bytes=mesh.triangles.size()*sizeof(Face4);
        if (std::max(vertex_bytes,face_bytes)>properties.limits.maxStorageBufferRange ||
            properties.limits.maxPerStageDescriptorStorageBuffers<4 || properties.limits.maxDescriptorSetStorageBuffers<4 ||
            properties.limits.maxPushConstantsSize<sizeof(Parameters)) throw std::runtime_error("Brute-force geometry exceeds device limits.");
        std::vector<Float4> packed_vertices; packed_vertices.reserve(mesh.vertices.size());
        for (const auto& v:mesh.vertices) packed_vertices.push_back(pack(v));
        std::vector<Face4> packed_faces; packed_faces.reserve(mesh.triangles.size());
        for (const auto& f:mesh.triangles) {
            for (auto index:f) if (index>=mesh.vertices.size()) throw std::runtime_error("Face index exceeds vertex count.");
            packed_faces.push_back({f[0],f[1],f[2],0});
        }
        constexpr auto usage=VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT;
        const auto kind=cooperative ? MemoryKind::working : MemoryKind::input_mesh;
        vertices=std::make_unique<Buffer>(context,vertex_bytes,usage,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,0,kind);
        faces=std::make_unique<Buffer>(context,face_bytes,usage,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,0,kind);
        Buffer upload(context,vertex_bytes+face_bytes,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        upload.write_bytes(std::as_bytes(std::span(packed_vertices))); upload.write_bytes(std::as_bytes(std::span(packed_faces)),vertex_bytes);
        const auto words=read_spirv(path);
        VkShaderModuleCreateInfo module{}; module.sType=VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
        module.codeSize=words.size()*4; module.pCode=words.data();
        check_result(vkCreateShaderModule(device,&module,nullptr,&shader),"vkCreateShaderModule(brute force)");
        std::array<VkDescriptorSetLayoutBinding,4> bindings{};
        for (std::uint32_t i=0;i<4;++i) bindings[i]={i,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,nullptr};
        VkDescriptorSetLayoutCreateInfo descriptor{}; descriptor.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        descriptor.bindingCount=4; descriptor.pBindings=bindings.data();
        check_result(vkCreateDescriptorSetLayout(device,&descriptor,nullptr,&descriptor_layout),"vkCreateDescriptorSetLayout(brute force)");
        const VkDescriptorPoolSize size{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,4};
        VkDescriptorPoolCreateInfo pool{}; pool.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
        pool.maxSets=1; pool.poolSizeCount=1; pool.pPoolSizes=&size;
        check_result(vkCreateDescriptorPool(device,&pool,nullptr,&descriptors),"vkCreateDescriptorPool(brute force)");
        const VkPushConstantRange push{VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof(Parameters)};
        VkPipelineLayoutCreateInfo info{}; info.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
        info.setLayoutCount=1; info.pSetLayouts=&descriptor_layout; info.pushConstantRangeCount=1; info.pPushConstantRanges=&push;
        check_result(vkCreatePipelineLayout(device,&info,nullptr,&layout),"vkCreatePipelineLayout(brute force)");
        VkComputePipelineCreateInfo create{}; create.sType=VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO; create.layout=layout;
        create.stage.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO; create.stage.stage=VK_SHADER_STAGE_COMPUTE_BIT;
        create.stage.module=shader; create.stage.pName="main";
        check_result(vkCreateComputePipelines(device,VK_NULL_HANDLE,1,&create,nullptr,&pipeline),"vkCreateComputePipelines(brute force)");
        Submission submission(context); const auto cmd=submission.begin();
        const VkBufferCopy v{0,0,vertex_bytes},f{vertex_bytes,0,face_bytes};
        vkCmdCopyBuffer(cmd,upload.handle(),vertices->handle(),1,&v); vkCmdCopyBuffer(cmd,upload.handle(),faces->handle(),1,&f);
        memory_barrier(cmd,VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_READ_BIT);
        statistics.upload_ms=submission.finish(); statistics.vertices=std::uint32_t(mesh.vertices.size()); statistics.triangles=std::uint32_t(mesh.triangles.size());
        statistics.geometry_bytes=vertex_bytes+face_bytes; statistics.setup_ms=elapsed(start);
    }
};
BruteForceEvaluator::BruteForceEvaluator(const VulkanContext& c,const Mesh& mesh,const std::filesystem::path& shader,Precision p,bool cooperative)
    :impl_(std::make_unique<Impl>(c,p,cooperative)) { impl_->initialize(mesh,shader); }
BruteForceEvaluator::~BruteForceEvaluator()=default;
const BruteForceStatistics& BruteForceEvaluator::statistics() const { return impl_->statistics; }
BruteForceResult BruteForceEvaluator::evaluate(std::span<const Vec3> queries,const BruteForceOptions& options) {
    const auto start=std::chrono::steady_clock::now();
    const auto checkpoint=[&] { if (options.keep_going && !options.keep_going()) throw BruteForceCancelled(); };
    checkpoint();
    if (queries.empty() || queries.size()>UINT32_MAX || options.precision!=impl_->precision || !options.query_batch || !options.face_batch ||
        std::uint64_t{options.query_batch}*options.face_batch>262144 || !options.dispatches_per_submit || options.dispatches_per_submit>256)
        throw std::runtime_error("Invalid brute-force inputs, precision or batch limits.");
    const auto& context=impl_->context; const auto device=context.device();
    VkPhysicalDeviceProperties properties{}; vkGetPhysicalDeviceProperties(context.physical_device(),&properties);
    const auto pair_bytes=impl_->precision==Precision::fp64 || impl_->cooperative ? 16U : 8U;
    const VkDeviceSize input_bytes=queries.size()*sizeof(Float4),capacity=((queries.size()+63)/64)*64+16,output_bytes=capacity*pair_bytes;
    if (std::max(input_bytes,output_bytes)>properties.limits.maxStorageBufferRange || properties.limits.maxComputeWorkGroupInvocations<64 ||
        properties.limits.maxComputeWorkGroupSize[0]<64 || (impl_->cooperative ? options.query_batch : (std::uint64_t{options.query_batch}+63)/64)>properties.limits.maxComputeWorkGroupCount[0])
        throw std::runtime_error("Brute-force buffers or batches exceed device limits.");
    std::vector<Float4> points; points.reserve(queries.size());
    for (const auto& q:queries) { points.push_back(pack(q)); if (points.size()%1024==0) checkpoint(); }
    const bool reused=impl_->workspace && impl_->workspace->matches(input_bytes,output_bytes);
    if (!reused) { impl_->workspace.reset(); impl_->workspace=std::make_unique<QueryWorkspace>(context,input_bytes,output_bytes); }
    auto& ws=*impl_->workspace; auto& submission=ws.submission; const auto initial_submissions=submission.count();
    ws.upload.write_bytes(std::as_bytes(std::span(points)));
    check_result(vkResetDescriptorPool(device,impl_->descriptors,0),"vkResetDescriptorPool(brute force)");
    VkDescriptorSetAllocateInfo allocate{}; allocate.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocate.descriptorPool=impl_->descriptors; allocate.descriptorSetCount=1; allocate.pSetLayouts=&impl_->descriptor_layout;
    VkDescriptorSet set{}; check_result(vkAllocateDescriptorSets(device,&allocate,&set),"vkAllocateDescriptorSets(brute force)");
    const VkDescriptorBufferInfo buffers[]{{impl_->vertices->handle(),0,impl_->vertices->size()},{impl_->faces->handle(),0,impl_->faces->size()},
        {ws.gpu_queries.handle(),0,input_bytes},{ws.gpu_output.handle(),0,output_bytes}};
    std::array<VkWriteDescriptorSet,4> writes{};
    for (std::uint32_t i=0;i<4;++i) { auto& w=writes[i]; w.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; w.dstSet=set;
        w.dstBinding=i; w.descriptorCount=1; w.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; w.pBufferInfo=&buffers[i]; }
    vkUpdateDescriptorSets(device,4,writes.data(),0,nullptr);
    DispatchBatch work(submission,options.dispatches_per_submit);
    checkpoint(); work.record(6,[&](VkCommandBuffer cmd) {
        const VkBufferCopy copy{0,0,input_bytes}; vkCmdCopyBuffer(cmd,ws.upload.handle(),ws.gpu_queries.handle(),1,&copy);
        vkCmdFillBuffer(cmd,ws.gpu_output.handle(),0,VK_WHOLE_SIZE,0xcdcdcdcdU);
        memory_barrier(cmd,VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_READ_BIT|VK_ACCESS_2_SHADER_WRITE_BIT);
    },false);
    for (std::size_t q=0;q<queries.size();) {
        const auto count=std::uint32_t(std::min<std::size_t>(options.query_batch,queries.size()-q));
        for (std::uint32_t f=0;f<impl_->statistics.triangles;) {
            checkpoint(); const auto n=std::min(options.face_batch,impl_->statistics.triangles-f);
            work.record(0,[&](VkCommandBuffer cmd) {
                memory_barrier(cmd,VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_WRITE_BIT,VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_READ_BIT|VK_ACCESS_2_SHADER_WRITE_BIT);
                vkCmdBindPipeline(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,impl_->pipeline);
                vkCmdBindDescriptorSets(cmd,VK_PIPELINE_BIND_POINT_COMPUTE,impl_->layout,0,1,&set,0,nullptr);
                const Parameters p{std::uint32_t(q),count,f,n,impl_->statistics.triangles};
                vkCmdPushConstants(cmd,impl_->layout,VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof(p),&p); vkCmdDispatch(cmd,impl_->cooperative ? count : (count+63)/64,1,1);
            }); f+=n;
        } q+=count;
    }
    checkpoint(); work.record(7,[&](VkCommandBuffer cmd) {
        memory_barrier(cmd,VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT|VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_SHADER_WRITE_BIT|VK_ACCESS_2_TRANSFER_WRITE_BIT,
            VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_READ_BIT);
        const VkBufferCopy copy{0,0,output_bytes}; vkCmdCopyBuffer(cmd,ws.gpu_output.handle(),ws.download.handle(),1,&copy);
        memory_barrier(cmd,VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_2_HOST_BIT,VK_ACCESS_2_HOST_READ_BIT);
    },false); work.flush();
    const auto* bytes=static_cast<const std::byte*>(ws.download.map_for_read());
    BruteForceResult result; result.values.resize(queries.size());
    if (impl_->cooperative) result.direct_states.resize(queries.size());
    for (std::size_t i=0;i<queries.size();++i) {
        if (impl_->precision==Precision::fp64) std::memcpy(&result.values[i],bytes+i*pair_bytes,sizeof(double));
        else {
            float value; std::memcpy(&value,bytes+i*pair_bytes+(impl_->cooperative ? 8 : 0),sizeof(float)); result.values[i]=value;
            if (impl_->cooperative) std::memcpy(result.direct_states[i].data(),bytes+i*pair_bytes,8);
        }
    }
    for (VkDeviceSize i=queries.size()*pair_bytes;i<output_bytes;i+=4) {
        std::uint32_t word; std::memcpy(&word,bytes+i,4);
        if (word!=0xcdcdcdcdU) throw std::runtime_error("Brute-force shader overwrote an output guard.");
    }
    result.compute_ms=work.phase_ms[0]; result.upload_ms=work.phase_ms[6]; result.download_ms=work.phase_ms[7];
    result.dispatches=work.dispatches; result.submissions=submission.count()-initial_submissions; result.workspace_reused=reused;
    result.wall_ms=elapsed(start); return result;
}
BruteForceResult brute_force(const VulkanContext& context,const Mesh& mesh,std::span<const Vec3> queries,const std::filesystem::path& shader,const BruteForceOptions& options) {
    const auto start=std::chrono::steady_clock::now();
    if (options.keep_going && !options.keep_going()) throw BruteForceCancelled();
    BruteForceEvaluator evaluator(context,mesh,shader,options.precision);
    auto result=evaluator.evaluate(queries,options); result.wall_ms=elapsed(start); return result;
}
} // namespace winding
