#pragma once

#include "vulkan/context.hpp"
#include <filesystem>

namespace winding {
struct GradientOptions {
    std::uint32_t frames = 0; // Zero means interactive: run until close or Escape.
    bool hidden = false;
    bool resize_test = false;
    bool verify = false;
    std::optional<std::filesystem::path> capture;
    std::optional<std::filesystem::path> profile;
};

void run_gradient_window(ContextOptions options, ValidationMessages& messages,
                         const std::filesystem::path& shader_path, const GradientOptions& gradient);
} // namespace winding
