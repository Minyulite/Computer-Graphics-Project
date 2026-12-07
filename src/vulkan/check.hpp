#pragma once

#include <vulkan/vulkan.h>
#include <stdexcept>
#include <string>

namespace winding {
inline void check_result(VkResult result, const char* operation) {
    if (result != VK_SUCCESS) {
        throw std::runtime_error(std::string(operation) + " failed (VkResult " + std::to_string(result) + ").");
    }
}
} // namespace winding
