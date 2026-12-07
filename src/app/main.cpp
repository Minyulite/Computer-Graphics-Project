#include "vulkan/context.hpp"
#include "app/testcase.hpp"

#include <charconv>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string_view>

namespace {
void print_help() {
    std::cout << "Usage: winding_lab [--info] [--case PATH] [--device INDEX] [--validation | --no-validation]\n"
                 "\nInitializes Vulkan, reports GPU capabilities, and exits. No shaders run yet.\n"
                 "  --info           Print the capability report (the default action).\n"
                 "  --case PATH      Load a ready JSON testcase, its OBJ mesh, and optional CSV samples.\n"
                 "  --device INDEX   Use this enumerated GPU, provided it meets the requirements.\n"
                 "  --validation     Require Khronos and synchronization validation.\n"
                 "  --no-validation  Disable validation explicitly.\n"
                 "  --help           Show this message.\n"
                 "\nValidation defaults to enabled in Debug and disabled in Release.\n";
}
} // namespace

int main(int argc, char** argv) {
    winding::ValidationMessages messages;
    try {
        winding::ContextOptions options;
        std::optional<std::filesystem::path> case_path;
#ifdef NDEBUG
        options.validation = false;
#endif
        for (int i = 1; i < argc; ++i) {
            const std::string_view argument(argv[i]);
            if (argument == "--help" || argument == "-h") { print_help(); return EXIT_SUCCESS; }
            if (argument == "--info") continue;
            if (argument == "--validation") { options.validation = true; continue; }
            if (argument == "--no-validation") { options.validation = false; continue; }
            if (argument == "--case") {
                if (++i == argc || std::string_view(argv[i]).starts_with("--")) throw std::runtime_error("--case requires a manifest path.");
                if (case_path) throw std::runtime_error("Specify --case only once.");
                case_path = argv[i];
                continue;
            }
            if (argument == "--device") {
                if (++i == argc) throw std::runtime_error("--device requires a non-negative GPU index.");
                const std::string_view value(argv[i]);
                std::size_t index = 0;
                const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), index);
                if (error != std::errc{} || end != value.data() + value.size()) {
                    throw std::runtime_error("--device requires a non-negative integer.");
                }
                options.device_index = index;
                continue;
            }
            throw std::runtime_error("Unknown argument: " + std::string(argument) + ". Use --help for usage.");
        }
        // Validate input before Vulkan startup so bad files fail without acquiring a device.
        if (case_path) {
            const auto testcase = winding::load_case(*case_path);
            const auto mesh = winding::load_obj(testcase.mesh_path);
            const auto stats = winding::analyze_mesh(mesh);
            std::optional<std::size_t> expected_count;
            if (testcase.expected_samples_path) expected_count = winding::load_expected_samples(*testcase.expected_samples_path).size();
            winding::print_case_report(std::cout, testcase, mesh, stats, expected_count);
        }
        {
            winding::VulkanContext context(options, messages);
            context.print_report(std::cout);
        } // Destroy Vulkan objects before checking cleanup diagnostics.
        std::cout << "\nShutdown complete. Validation errors: " << messages.errors.load()
                  << ", warnings: " << messages.warnings.load() << '\n';
        return messages.errors.load() == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
