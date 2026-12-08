#include "algorithms/ray_query/ray_scene.hpp"
#include "algorithms/brute_force/brute_force.hpp"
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
template<class T> T device_function(VkDevice device, const char* name) {
    const auto function = reinterpret_cast<T>(vkGetDeviceProcAddr(device, name));
    if (!function) throw std::runtime_error(std::string("Missing device entry point: ")+name);
    return function;
}
struct AccelerationFunctions {
    PFN_vkCreateAccelerationStructureKHR create;
    PFN_vkDestroyAccelerationStructureKHR destroy;
    PFN_vkGetAccelerationStructureBuildSizesKHR sizes;
    PFN_vkCmdBuildAccelerationStructuresKHR build;
    PFN_vkGetAccelerationStructureDeviceAddressKHR address;
    explicit AccelerationFunctions(VkDevice device)
        : create(device_function<PFN_vkCreateAccelerationStructureKHR>(device,"vkCreateAccelerationStructureKHR")),
          destroy(device_function<PFN_vkDestroyAccelerationStructureKHR>(device,"vkDestroyAccelerationStructureKHR")),
          sizes(device_function<PFN_vkGetAccelerationStructureBuildSizesKHR>(device,"vkGetAccelerationStructureBuildSizesKHR")),
          build(device_function<PFN_vkCmdBuildAccelerationStructuresKHR>(device,"vkCmdBuildAccelerationStructuresKHR")),
          address(device_function<PFN_vkGetAccelerationStructureDeviceAddressKHR>(device,"vkGetAccelerationStructureDeviceAddressKHR")) {}
};
struct AccelerationStorage {
    VkDevice device;
    const AccelerationFunctions& functions;
    Buffer storage;
    VkAccelerationStructureKHR handle{};
    AccelerationStorage(const VulkanContext& context, const AccelerationFunctions& f, VkDeviceSize bytes, VkAccelerationStructureTypeKHR type)
        : device(context.device()), functions(f), storage(context,bytes,
            VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,0,MemoryKind::acceleration) {
        VkAccelerationStructureCreateInfoKHR info{};
        info.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR;
        info.buffer = storage.handle(); info.size = bytes; info.type = type;
        check_result(functions.create(device,&info,nullptr,&handle),"vkCreateAccelerationStructureKHR");
    }
    ~AccelerationStorage() { if (handle) functions.destroy(device,handle,nullptr); }
    VkDeviceAddress address() const {
        VkAccelerationStructureDeviceAddressInfoKHR info{};
        info.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR; info.accelerationStructure = handle;
        const auto result = functions.address(device,&info);
        if (!result) throw std::runtime_error("Acceleration structure has a null address.");
        return result;
    }
    AccelerationStorage(const AccelerationStorage&) = delete;
    AccelerationStorage& operator=(const AccelerationStorage&) = delete;
};
struct Float4 { float x,y,z,w; };
struct GpuRay { Float4 origin_min, direction_max; };
struct TraceParameters { std::uint32_t base,count,limit; float epsilon; };
static_assert(sizeof(Float4)==16 && sizeof(GpuRay)==32 && sizeof(TraceParameters)==16 && sizeof(Triangle)==12);
Float4 pack(const Vec3& input, float fourth = 0) {
    const auto p = fp32_coordinates(input);
    return {static_cast<float>(p[0]),static_cast<float>(p[1]),static_cast<float>(p[2]),fourth};
}
double milliseconds(std::chrono::steady_clock::time_point start) {
    return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
}
struct TracePipeline {
    VkDevice device;
    VkShaderModule shader{};
    VkDescriptorSetLayout descriptor_layout{};
    VkDescriptorPool pool{};
    VkPipelineLayout layout{};
    VkPipeline pipeline{};
    explicit TracePipeline(VkDevice d) : device(d) {}
    ~TracePipeline() {
        if (pipeline) vkDestroyPipeline(device,pipeline,nullptr);
        if (layout) vkDestroyPipelineLayout(device,layout,nullptr);
        if (pool) vkDestroyDescriptorPool(device,pool,nullptr);
        if (descriptor_layout) vkDestroyDescriptorSetLayout(device,descriptor_layout,nullptr);
        if (shader) vkDestroyShaderModule(device,shader,nullptr);
    }
    TracePipeline(const TracePipeline&) = delete;
    TracePipeline& operator=(const TracePipeline&) = delete;
};
} // namespace

struct RayScene::Impl {
    const VulkanContext& context;
    AccelerationFunctions functions;
    RaySceneStatistics statistics;
    std::unique_ptr<Buffer> geometry_vertices, geometry_indices;
    // Reverse destruction destroys the TLAS before the BLAS it references.
    std::unique_ptr<AccelerationStorage> blas, top;
    explicit Impl(const VulkanContext& c) : context(c), functions(c.device()) {}

    void build(const Mesh& mesh,MemoryKind kind) {
        const auto start = std::chrono::steady_clock::now();
        if (mesh.vertices.empty() || mesh.triangles.empty() || mesh.vertices.size()>UINT32_MAX || mesh.triangles.size()>UINT32_MAX)
            throw std::runtime_error("Ray scene needs nonempty geometry with 32-bit indices.");
        VkPhysicalDeviceAccelerationStructurePropertiesKHR acceleration{};
        acceleration.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_PROPERTIES_KHR;
        VkPhysicalDeviceProperties2 properties{};
        properties.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2; properties.pNext = &acceleration;
        vkGetPhysicalDeviceProperties2(context.physical_device(),&properties);
        if (mesh.triangles.size()>acceleration.maxPrimitiveCount || !acceleration.maxGeometryCount || !acceleration.maxInstanceCount ||
            !acceleration.maxPerStageDescriptorAccelerationStructures || !acceleration.maxDescriptorSetAccelerationStructures)
            throw std::runtime_error("Ray scene exceeds acceleration-structure limits.");
        VkFormatProperties format{};
        vkGetPhysicalDeviceFormatProperties(context.physical_device(),VK_FORMAT_R32G32B32_SFLOAT,&format);
        if (!(format.bufferFeatures & VK_FORMAT_FEATURE_ACCELERATION_STRUCTURE_VERTEX_BUFFER_BIT_KHR))
            throw std::runtime_error("FP32 triangle vertex format is unavailable for acceleration structures.");
        const auto alignment = acceleration.minAccelerationStructureScratchOffsetAlignment;
        if (!alignment || (alignment & (alignment-1))) throw std::runtime_error("Invalid acceleration scratch alignment.");
        statistics.vertices = static_cast<std::uint32_t>(mesh.vertices.size());
        statistics.triangles = static_cast<std::uint32_t>(mesh.triangles.size());
        std::vector<Float4> vertices; vertices.reserve(mesh.vertices.size());
        for (const auto& p : mesh.vertices) vertices.push_back(pack(p));
        for (const auto& f : mesh.triangles) for (auto i : f) if (i>=vertices.size()) throw std::runtime_error("Ray scene index exceeds vertex count.");
        const VkDeviceSize vertex_bytes = vertices.size()*sizeof(Float4), index_bytes = mesh.triangles.size()*sizeof(Triangle);
        constexpr VkBufferUsageFlags input_usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT |
                                                   VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR;
        geometry_vertices=std::make_unique<Buffer>(context,vertex_bytes,input_usage,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,0,kind);
        geometry_indices=std::make_unique<Buffer>(context,index_bytes,input_usage,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,0,kind);
        auto& gpu_vertices=*geometry_vertices; auto& gpu_indices=*geometry_indices;
        statistics.geometry_bytes=vertex_bytes+index_bytes;
        Buffer gpu_instance(context,sizeof(VkAccelerationStructureInstanceKHR),input_usage,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        if (gpu_instance.device_address()%16) throw std::runtime_error("Acceleration instance address is not 16-byte aligned.");
        VkAccelerationStructureGeometryKHR triangles{};
        triangles.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR;
        triangles.geometryType = VK_GEOMETRY_TYPE_TRIANGLES_KHR;
        triangles.flags = VK_GEOMETRY_NO_DUPLICATE_ANY_HIT_INVOCATION_BIT_KHR; // Non-opaque geometry.
        auto& triangle_data = triangles.geometry.triangles;
        triangle_data.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR;
        triangle_data.vertexFormat = VK_FORMAT_R32G32B32_SFLOAT; triangle_data.vertexStride = sizeof(Float4);
        triangle_data.vertexData.deviceAddress = gpu_vertices.device_address(); triangle_data.maxVertex = statistics.vertices-1;
        triangle_data.indexType = VK_INDEX_TYPE_UINT32; triangle_data.indexData.deviceAddress = gpu_indices.device_address();
        VkAccelerationStructureBuildGeometryInfoKHR bottom_build{};
        bottom_build.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR;
        bottom_build.type = VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR;
        bottom_build.flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR;
        bottom_build.mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR;
        bottom_build.geometryCount = 1; bottom_build.pGeometries = &triangles;
        VkAccelerationStructureBuildSizesInfoKHR bottom_size{};
        bottom_size.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR;
        functions.sizes(context.device(),VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR,&bottom_build,&statistics.triangles,&bottom_size);
        blas = std::make_unique<AccelerationStorage>(context,functions,bottom_size.accelerationStructureSize,bottom_build.type);

        VkAccelerationStructureInstanceKHR instance{};
        for (int i=0;i<3;++i) instance.transform.matrix[i][i] = 1;
        instance.mask = 0xff; instance.flags = VK_GEOMETRY_INSTANCE_TRIANGLE_FACING_CULL_DISABLE_BIT_KHR;
        instance.accelerationStructureReference = blas->address();
        VkAccelerationStructureGeometryKHR instances{};
        instances.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR; instances.geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR;
        instances.geometry.instances.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR;
        instances.geometry.instances.data.deviceAddress = gpu_instance.device_address();
        VkAccelerationStructureBuildGeometryInfoKHR top_build{};
        top_build.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR;
        top_build.type = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR; top_build.flags = bottom_build.flags;
        top_build.mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR; top_build.geometryCount = 1; top_build.pGeometries = &instances;
        VkAccelerationStructureBuildSizesInfoKHR top_size{};
        top_size.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR;
        const std::uint32_t one = 1;
        functions.sizes(context.device(),VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR,&top_build,&one,&top_size);
        top = std::make_unique<AccelerationStorage>(context,functions,top_size.accelerationStructureSize,top_build.type);
        statistics.storage_bytes = bottom_size.accelerationStructureSize+top_size.accelerationStructureSize;
        const VkDeviceSize scratch_size = std::max(bottom_size.buildScratchSize,top_size.buildScratchSize);
        Buffer scratch(context,std::max<VkDeviceSize>(1,scratch_size)+alignment-1,
            VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        const auto base = scratch.device_address();
        const auto aligned = (base+alignment-1) & ~(VkDeviceAddress{alignment}-1);
        if (aligned-base+scratch_size>scratch.size()) throw std::runtime_error("Aligned scratch range exceeds its buffer.");
        statistics.scratch_bytes = scratch.size();
        const auto instance_offset = (vertex_bytes+index_bytes+15) & ~VkDeviceSize{15};
        Buffer upload(context,instance_offset+sizeof(instance),VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                      VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        upload.write_bytes(std::as_bytes(std::span(vertices)));
        upload.write_bytes(std::as_bytes(std::span(mesh.triangles)),vertex_bytes);
        upload.write_bytes(std::as_bytes(std::span(&instance,1)),instance_offset);
        statistics.temporary_bytes = sizeof(instance)+scratch.size()+upload.size();
        // Construct after every referenced buffer, so exception cleanup waits
        // for pending commands before any buffer or AS storage can be released.
        Submission submission(context);
        auto commands = submission.begin();
        const VkBufferCopy vertex_copy{0,0,vertex_bytes}, index_copy{vertex_bytes,0,index_bytes}, instance_copy{instance_offset,0,sizeof(instance)};
        vkCmdCopyBuffer(commands,upload.handle(),gpu_vertices.handle(),1,&vertex_copy);
        vkCmdCopyBuffer(commands,upload.handle(),gpu_indices.handle(),1,&index_copy);
        vkCmdCopyBuffer(commands,upload.handle(),gpu_instance.handle(),1,&instance_copy);
        memory_barrier(commands,VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT,
                        VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,VK_ACCESS_2_SHADER_READ_BIT);
        statistics.upload_ms = submission.finish();
        bottom_build.dstAccelerationStructure = blas->handle; bottom_build.scratchData.deviceAddress = aligned;
        const VkAccelerationStructureBuildRangeInfoKHR bottom_range{statistics.triangles,0,0,0};
        const auto* bottom_ranges = &bottom_range;
        commands = submission.begin();
        functions.build(commands,1,&bottom_build,&bottom_ranges);
        memory_barrier(commands,VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,VK_ACCESS_2_ACCELERATION_STRUCTURE_WRITE_BIT_KHR,
                        VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,VK_ACCESS_2_ACCELERATION_STRUCTURE_READ_BIT_KHR | VK_ACCESS_2_ACCELERATION_STRUCTURE_WRITE_BIT_KHR);
        statistics.blas_ms = submission.finish();
        top_build.dstAccelerationStructure = top->handle; top_build.scratchData.deviceAddress = aligned;
        const VkAccelerationStructureBuildRangeInfoKHR top_range{1,0,0,0};
        const auto* top_ranges = &top_range;
        commands = submission.begin();
        functions.build(commands,1,&top_build,&top_ranges);
        memory_barrier(commands,VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,VK_ACCESS_2_ACCELERATION_STRUCTURE_WRITE_BIT_KHR,
                        VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_ACCELERATION_STRUCTURE_READ_BIT_KHR);
        statistics.tlas_ms = submission.finish();
        statistics.wall_ms = milliseconds(start);
        // Completed AS builds are self-contained except for TLAS -> BLAS.
    }
};

RayScene::RayScene(const VulkanContext& context, const Mesh& mesh,MemoryKind kind) : impl_(std::make_unique<Impl>(context)) { impl_->build(mesh,kind); }
RayScene::~RayScene() = default;
const RaySceneStatistics& RayScene::statistics() const { return impl_->statistics; }
VkAccelerationStructureKHR RayScene::tlas() const { return impl_->top->handle; }
VkDescriptorBufferInfo RayScene::vertex_data() const { return {impl_->geometry_vertices->handle(),0,impl_->geometry_vertices->size()}; }
VkDescriptorBufferInfo RayScene::index_data() const { return {impl_->geometry_indices->handle(),0,impl_->geometry_indices->size()}; }

RayQueryResult RayScene::trace(std::span<const Ray> rays, const std::filesystem::path& shader_path, const RayQueryOptions& options) const {
    const auto start = std::chrono::steady_clock::now();
    const auto& context = impl_->context;
    const auto device = context.device();
    if (rays.empty() || rays.size()>UINT32_MAX) throw std::runtime_error("Ray queries require a nonempty 32-bit query count.");
    if (!options.query_batch || options.query_batch>4096 || !options.candidate_limit || options.candidate_limit>262144 ||
        !std::isfinite(options.barycentric_epsilon) || options.barycentric_epsilon<0 || options.barycentric_epsilon>1.0f/3)
        throw std::runtime_error("Invalid ray-query batch, candidate limit, or barycentric epsilon.");
    const auto batch = std::min(options.query_batch,262144/std::min(statistics().triangles,options.candidate_limit));
    const auto capacity = ((rays.size()+63)/64)*64+16;
    const VkDeviceSize input_bytes = rays.size()*sizeof(GpuRay), output_bytes = capacity*sizeof(RayHit);
    VkPhysicalDeviceProperties properties{};
    vkGetPhysicalDeviceProperties(context.physical_device(),&properties);
    if (std::max(input_bytes,output_bytes)>properties.limits.maxStorageBufferRange || properties.limits.maxComputeWorkGroupInvocations<64 ||
        properties.limits.maxComputeWorkGroupSize[0]<64 || (batch+63)/64>properties.limits.maxComputeWorkGroupCount[0])
        throw std::runtime_error("Ray-query buffers or workgroups exceed device limits.");
    std::vector<GpuRay> packed; packed.reserve(rays.size());
    for (const auto& ray : rays) {
        if (!std::isfinite(ray.t_min) || !std::isfinite(ray.t_max) || ray.t_min<0 || ray.t_max<=ray.t_min)
            throw std::runtime_error("Ray interval must be finite with 0 <= t_min < t_max.");
        const auto origin = pack(ray.origin,ray.t_min), direction = pack(ray.direction,ray.t_max);
        if (direction.x==0 && direction.y==0 && direction.z==0) throw std::runtime_error("Ray direction becomes zero in FP32.");
        packed.push_back({origin,direction});
    }
    const auto words = read_spirv(shader_path);
    Buffer gpu_rays(context,input_bytes,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    Buffer gpu_output(context,output_bytes,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    Buffer upload(context,input_bytes,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    Buffer download(context,output_bytes,VK_BUFFER_USAGE_TRANSFER_DST_BIT,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,VK_MEMORY_PROPERTY_HOST_COHERENT_BIT | VK_MEMORY_PROPERTY_HOST_CACHED_BIT);
    upload.write_bytes(std::as_bytes(std::span(packed)));
    TracePipeline pipeline(device);
    VkShaderModuleCreateInfo shader{};
    shader.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO; shader.codeSize = words.size()*4; shader.pCode = words.data();
    check_result(vkCreateShaderModule(device,&shader,nullptr,&pipeline.shader),"vkCreateShaderModule(ray query)");
    const std::array<VkDescriptorSetLayoutBinding,3> bindings{{
        {0,VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR,1,VK_SHADER_STAGE_COMPUTE_BIT,nullptr},
        {1,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,nullptr},
        {2,VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,1,VK_SHADER_STAGE_COMPUTE_BIT,nullptr}}};
    VkDescriptorSetLayoutCreateInfo descriptor_layout{};
    descriptor_layout.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO; descriptor_layout.bindingCount = 3; descriptor_layout.pBindings = bindings.data();
    check_result(vkCreateDescriptorSetLayout(device,&descriptor_layout,nullptr,&pipeline.descriptor_layout),"vkCreateDescriptorSetLayout(ray query)");
    const VkDescriptorPoolSize sizes[]{{VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR,1},{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,2}};
    VkDescriptorPoolCreateInfo pool{};
    pool.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO; pool.maxSets = 1; pool.poolSizeCount = 2; pool.pPoolSizes = sizes;
    check_result(vkCreateDescriptorPool(device,&pool,nullptr,&pipeline.pool),"vkCreateDescriptorPool(ray query)");
    VkDescriptorSetAllocateInfo allocate{};
    allocate.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO; allocate.descriptorPool = pipeline.pool;
    allocate.descriptorSetCount = 1; allocate.pSetLayouts = &pipeline.descriptor_layout;
    VkDescriptorSet descriptor{};
    check_result(vkAllocateDescriptorSets(device,&allocate,&descriptor),"vkAllocateDescriptorSets(ray query)");
    const auto scene = tlas();
    VkWriteDescriptorSetAccelerationStructureKHR acceleration{};
    acceleration.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR; acceleration.accelerationStructureCount = 1; acceleration.pAccelerationStructures = &scene;
    const VkDescriptorBufferInfo buffers[]{{gpu_rays.handle(),0,input_bytes},{gpu_output.handle(),0,output_bytes}};
    std::array<VkWriteDescriptorSet,3> writes{};
    for (std::uint32_t i=0;i<3;++i) {
        auto& w = writes[i]; w.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; w.dstSet = descriptor; w.dstBinding = i; w.descriptorCount = 1;
        w.descriptorType = i==0 ? VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR : VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        if (i) w.pBufferInfo = &buffers[i-1]; else w.pNext = &acceleration;
    }
    vkUpdateDescriptorSets(device,3,writes.data(),0,nullptr);
    const VkPushConstantRange push{VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof(TraceParameters)};
    VkPipelineLayoutCreateInfo layout{};
    layout.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO; layout.setLayoutCount = 1; layout.pSetLayouts = &pipeline.descriptor_layout;
    layout.pushConstantRangeCount = 1; layout.pPushConstantRanges = &push;
    check_result(vkCreatePipelineLayout(device,&layout,nullptr,&pipeline.layout),"vkCreatePipelineLayout(ray query)");
    VkComputePipelineCreateInfo create{};
    create.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO; create.layout = pipeline.layout;
    create.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO; create.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
    create.stage.module = pipeline.shader; create.stage.pName = "main";
    check_result(vkCreateComputePipelines(device,VK_NULL_HANDLE,1,&create,nullptr,&pipeline.pipeline),"vkCreateComputePipelines(ray query)");
    Submission submission(context);
    RayQueryResult result;
    auto commands = submission.begin();
    const VkBufferCopy input_copy{0,0,input_bytes};
    vkCmdCopyBuffer(commands,upload.handle(),gpu_rays.handle(),1,&input_copy);
    vkCmdFillBuffer(commands,gpu_output.handle(),0,VK_WHOLE_SIZE,0xcdcdcdcdU);
    memory_barrier(commands,VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_READ_BIT | VK_ACCESS_2_SHADER_WRITE_BIT);
    memory_barrier(commands,VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,VK_ACCESS_2_ACCELERATION_STRUCTURE_WRITE_BIT_KHR,
                    VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_ACCELERATION_STRUCTURE_READ_BIT_KHR);
    result.upload_ms = submission.finish();
    for (std::size_t base=0;base<rays.size();) {
        const auto count = static_cast<std::uint32_t>(std::min<std::size_t>(batch,rays.size()-base));
        commands = submission.begin();
        memory_barrier(commands,VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_WRITE_BIT,
                        VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_WRITE_BIT);
        vkCmdBindPipeline(commands,VK_PIPELINE_BIND_POINT_COMPUTE,pipeline.pipeline);
        vkCmdBindDescriptorSets(commands,VK_PIPELINE_BIND_POINT_COMPUTE,pipeline.layout,0,1,&descriptor,0,nullptr);
        const TraceParameters parameters{static_cast<std::uint32_t>(base),count,options.candidate_limit,options.barycentric_epsilon};
        vkCmdPushConstants(commands,pipeline.layout,VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof(parameters),&parameters);
        vkCmdDispatch(commands,(count+63)/64,1,1);
        result.compute_ms += submission.finish(); ++result.dispatches; base += count;
    }
    commands = submission.begin();
    memory_barrier(commands,VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
                    VK_ACCESS_2_SHADER_WRITE_BIT | VK_ACCESS_2_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_READ_BIT);
    const VkBufferCopy output_copy{0,0,output_bytes};
    vkCmdCopyBuffer(commands,gpu_output.handle(),download.handle(),1,&output_copy);
    memory_barrier(commands,VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,VK_ACCESS_2_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_2_HOST_BIT,VK_ACCESS_2_HOST_READ_BIT);
    result.download_ms = submission.finish();
    const auto* bytes = static_cast<const std::byte*>(download.map_for_read());
    result.hits.resize(rays.size());
    std::memcpy(result.hits.data(),bytes,result.hits.size()*sizeof(RayHit));
    for (std::size_t i=rays.size()*sizeof(RayHit);i<output_bytes;i+=4) {
        std::uint32_t word; std::memcpy(&word,bytes+i,4);
        if (word!=0xcdcdcdcdU) throw std::runtime_error("Ray-query shader overwrote an output guard.");
    }
    for (std::size_t i=0;i<rays.size();++i) {
        const auto& h = result.hits[i];
        if (h.intersections>options.candidate_limit || h.front_faces+h.back_faces!=h.intersections || h.near_edge>h.intersections ||
            h.reserved0 || h.reserved1 || (h.flags & ~3U)) throw std::runtime_error("Invalid ray-query readback counters.");
        if (h.intersections) {
            if (h.nearest_primitive>=statistics().triangles || !std::isfinite(h.nearest_t) || !std::isfinite(h.nearest_u) ||
                !std::isfinite(h.nearest_v) || !std::isfinite(h.minimum_barycentric) || h.nearest_t<rays[i].t_min || h.nearest_t>rays[i].t_max)
                throw std::runtime_error("Invalid nearest ray-query intersection.");
        } else if (h.nearest_primitive!=UINT32_MAX || !std::isinf(h.nearest_t) || h.nearest_t<0) throw std::runtime_error("Invalid ray-query miss marker.");
    }
    result.wall_ms = milliseconds(start);
    return result;
}
} // namespace winding
