#include "visualization/heatmap_window.hpp"
#include <cmath>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <nlohmann/json.hpp>

namespace {
void require(bool condition, const char* message) { if (!condition) throw std::runtime_error(message); }
struct Image {
    unsigned width{}, height{};
    std::vector<unsigned char> rgb;
    explicit Image(const std::filesystem::path& path) {
        std::ifstream file(path, std::ios::binary);
        std::string magic; unsigned maximum{};
        file >> magic >> width >> height >> maximum;
        require(magic == "P6" && maximum == 255 && file.get() == '\n', "Capture is not RGB8 PPM.");
        rgb.resize(std::size_t{width} * height * 3);
        file.read(reinterpret_cast<char*>(rgb.data()), static_cast<std::streamsize>(rgb.size()));
        require(bool(file) && file.peek() == std::char_traits<char>::eof(), "Capture has an incorrect byte count.");
    }
    void pixel(unsigned x, unsigned y, std::array<int, 3> expected, int tolerance = 1) const {
        require(x < width && y < height, "Pixel probe is outside capture.");
        for (unsigned channel = 0; channel < 3; ++channel) {
            if (std::abs(int(rgb[(std::size_t{y}*width+x)*3+channel]) - expected[channel]) > tolerance) {
                throw std::runtime_error("Heatmap color or orientation mismatch at " + std::to_string(x) + "," + std::to_string(y));
            }
        }
    }
};
template<class Call> void rejects(Call call) {
    try { call(); } catch (const std::exception&) { return; }
    throw std::runtime_error("Invalid heatmap metadata was accepted.");
}
} // namespace

int main(int argc, char** argv) {
    winding::ValidationMessages messages;
    try {
        if (argc != 3) throw std::runtime_error("Pass a shader path and capture directory.");
        const std::filesystem::path directory(argv[2]);
        winding::HeatmapData data;
        data.resolution = {2, 2};
        data.physical_extent = {2, 1};
        data.comparison = true;
        data.values = {0, .5f, 1, std::numeric_limits<float>::quiet_NaN(),
                       -1, 2, std::numeric_limits<float>::infinity(), .5f};
        unsigned preparations = 0;
        winding::ContextOptions options;
        options.validation = true;
        winding::GradientOptions window;
        window.frames = 12; window.hidden = true; window.resize_test = true;
        window.capture = directory / "comparison.ppm";
        winding::run_heatmap_window(options, messages, argv[1], window, [&](const auto&) { ++preparations; return data; });
        require(preparations == 1, "Window resizing reran the field calculation.");
        const Image pair(*window.capture);
        require(pair.width == 1120 && pair.height == 630, "Resize capture has incorrect dimensions.");
        // A physical 2:1 slice occupies 528 x 264 pixels in each pane. Probe
        // the centers of its four source cells, without reading layout internals.
        const std::array<int, 3> purple{68, 1, 84}, teal{33, 145, 141}, yellow{253, 231, 37}, magenta{255, 0, 255}, background{14,17,22};
        pair.pixel(148, 243, yellow); pair.pixel(412, 243, magenta);
        pair.pixel(148, 375, purple); pair.pixel(412, 375, teal);
        pair.pixel(708, 243, magenta); pair.pixel(972, 243, teal);
        pair.pixel(708, 375, purple); pair.pixel(972, 375, yellow);
        pair.pixel(148, 100, background); pair.pixel(0, 0, background);
        pair.pixel(16, 596, purple, 2); pair.pixel(543, 596, yellow, 2);

        // A separate FP64-labelled panel also works without a second field.
        data.resolution = {1,1}; data.physical_extent = {1,1};
        data.comparison = false; data.primary_fp64 = true; data.values = {.5f};
        window.frames = 2; window.resize_test = false; window.capture = directory / "single.ppm";
        winding::run_heatmap_window(options, messages, argv[1], window, [&](const auto&) { ++preparations; return data; });
        const Image single(*window.capture);
        require(single.width == 960 && single.height == 540, "Single-field capture size is incorrect.");
        single.pixel(480,270,teal); single.pixel(50,270,background);
        const auto tiny = winding::heatmap_parameters(data, {1,1});
        require(tiny.plot_width == 1 && tiny.plot_height == 1, "Tiny window layout is invalid.");
        data.ready=false;
        require(winding::heatmap_parameters(data,{960,540}).primary_fp64==0x80000001U,"Loading metadata lost the numerical method label.");
        data.values={std::numeric_limits<float>::quiet_NaN()};
        window.capture=directory/"loading.ppm"; window.profile=directory/"loading.profile.json";
        winding::run_heatmap_window(options,messages,argv[1],window,[&](const auto&) { return data; });
        const Image loading(*window.capture);
        loading.pixel(310,200,{41,46,56},2);
        std::ifstream profile_file(*window.profile); const auto profile=nlohmann::json::parse(profile_file);
        require(profile.at("frames")==2 && profile.at("timed_frames")==2 && profile.at("capture_readback_enabled").get<bool>(),"Frame profile did not time all submitted frames.");
        require(profile.at("display_compute_mean_ms").get<double>()>0 && profile.at("tracked_device_local_peak_bytes").get<std::uint64_t>()>0 &&
            profile.at("estimated_current_swapchain_image_bytes").get<std::uint64_t>()>0,"Frame profile omitted GPU time or memory.");
        data.resolution[0] = 0;
        rejects([&] { winding::validate_heatmap(data); });
        data.resolution = {2,2};
        rejects([&] { winding::validate_heatmap(data); });
        data.resolution = {1,1}; data.physical_extent[0] = 0;
        rejects([&] { winding::validate_heatmap(data); });
        require(messages.errors.load() == 0 && messages.warnings.load() == 0, "Vulkan validation reported errors/warnings.");
        std::cout << "Heatmap palette, clipping, non-finite markers, orientation, aspect, resize, capture, and single-panel checks passed; zero validation errors/warnings.\n";
        return 0;
    } catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
