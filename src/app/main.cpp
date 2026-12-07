#include "vulkan/context.hpp"

#include <charconv>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {
void print_help() {
    std::cout << "Usage: winding_lab [--info] [--device INDEX] [--validation | --no-validation]\n"
                 "\nInitializes Vulkan, reports GPU capabilities, and exits. No shaders run yet.\n"
                 "  --info           Print the capability report (the default action).\n"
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
#ifdef NDEBUG
        options.validation = false;
#endif
        for (int i = 1; i < argc; ++i) {
            const std::string_view argument(argv[i]);
            if (argument == "--help" || argument == "-h") { print_help(); return EXIT_SUCCESS; }
            if (argument == "--info") continue;
            if (argument == "--validation") { options.validation = true; continue; }
            if (argument == "--no-validation") { options.validation = false; continue; }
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
