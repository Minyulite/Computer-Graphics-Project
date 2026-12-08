#pragma once
#include "evaluation/evaluate.hpp"

namespace winding {
struct BenchmarkOptions {
    std::array<std::uint32_t,2> resolution{64,36};
    std::optional<std::array<std::string,2>> methods;
    std::uint32_t warmups=1,iterations=5,dispatches_per_submit=64;
    std::optional<std::filesystem::path> output;
};
// Same FP32 query set for both methods. No distance/reference work is inserted
// into the timed region. Memory is profiled separately with one method alive.
void benchmark_case(const VulkanContext& context,const TestCase& testcase,const Mesh& mesh,
    const std::filesystem::path& shaders,const BenchmarkOptions& options,std::ostream& output);
} // namespace winding
