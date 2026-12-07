#pragma once
#include "app/testcase.hpp"
#include "vulkan/context.hpp"
#include <iosfwd>
namespace winding {
void run_ray_query_check(const VulkanContext& context, const std::filesystem::path& shader,
                         const Mesh* mesh, const TestCase* testcase, std::ostream& output);
}
