#pragma once
#include "vulkan/buffer.hpp"
#include "vulkan/submission.hpp"
#include <memory>

namespace winding {
// Exact-size reusable job buffers. The submission is destroyed first, ensuring
// pending GPU work completes before its referenced storage can be released.
struct QueryWorkspace {
    Buffer gpu_queries,gpu_output,upload,download;
    std::unique_ptr<Buffer> scratch,gpu_directions;
    VkDeviceSize input_bytes,output_bytes,scratch_bytes,direction_bytes;
    Submission submission;
    QueryWorkspace(const VulkanContext& context,VkDeviceSize input,VkDeviceSize output,VkDeviceSize temporary=0,VkDeviceSize directions=0)
        :gpu_queries(context,input,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT),
        gpu_output(context,output,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT|VK_BUFFER_USAGE_TRANSFER_SRC_BIT,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT),
        upload(context,input+directions,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,VK_MEMORY_PROPERTY_HOST_COHERENT_BIT),
        download(context,output+temporary,VK_BUFFER_USAGE_TRANSFER_DST_BIT,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,VK_MEMORY_PROPERTY_HOST_COHERENT_BIT|VK_MEMORY_PROPERTY_HOST_CACHED_BIT),
        input_bytes(input),output_bytes(output),scratch_bytes(temporary),direction_bytes(directions),submission(context,258) {
        if (temporary) scratch=std::make_unique<Buffer>(context,temporary,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT|VK_BUFFER_USAGE_TRANSFER_SRC_BIT,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        if (directions) gpu_directions=std::make_unique<Buffer>(context,directions,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    }
    bool matches(VkDeviceSize input,VkDeviceSize output,VkDeviceSize temporary=0,VkDeviceSize directions=0) const {
        return input==input_bytes && output==output_bytes && temporary==scratch_bytes && directions==direction_bytes;
    }
};
} // namespace winding
