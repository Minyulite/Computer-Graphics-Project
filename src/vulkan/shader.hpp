#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <vector>

namespace winding {
inline std::vector<std::uint32_t> read_spirv(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input) throw std::runtime_error("Cannot open compiled shader: " + path.string() +
        ". Rebuild the application and keep its shaders directory beside the executable.");
    const std::streamoff bytes = input.tellg();
    if (bytes < 20 || bytes % 4 != 0) throw std::runtime_error("Invalid SPIR-V file size: " + path.string());
    std::vector<std::uint32_t> words(static_cast<std::size_t>(bytes) / 4);
    input.seekg(0);
    if (!input.read(reinterpret_cast<char*>(words.data()), bytes)) throw std::runtime_error("Cannot read shader: " + path.string());
    if (words.front() != 0x07230203U) throw std::runtime_error("Invalid SPIR-V magic number: " + path.string());
    return words;
}
} // namespace winding
