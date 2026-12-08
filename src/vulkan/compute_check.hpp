#pragma once

#include "vulkan/context.hpp"

#include <filesystem>
#include <iosfwd>

namespace winding {

void run_compute_check(const VulkanContext& context, const std::filesystem::path& shader_path,
                       std::uint32_t count, std::ostream& output);

} // namespace winding
