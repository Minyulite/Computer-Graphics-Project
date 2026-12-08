#include "visualization/heatmap_window.hpp"
#include "algorithms/brute_force/brute_force.hpp"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string_view>

namespace {
void require(bool value, const char* message) { if (!value) throw std::runtime_error(message); }
HWND own_window() {
    HWND result = nullptr;
    EnumThreadWindows(GetCurrentThreadId(), [](HWND window, LPARAM target) -> BOOL {
        wchar_t name[128]{};
        GetClassNameW(window, name, 128);
        if (std::wstring_view(name) != L"WindingGradientWindow") return TRUE;
        *reinterpret_cast<HWND*>(target) = window;
        return FALSE;
    }, reinterpret_cast<LPARAM>(&result));
    if (!result) throw std::runtime_error("Cannot locate this test's window.");
    return result;
}
}
int main(int argc, char** argv) {
    winding::ValidationMessages messages;
    try {
        if (argc != 3) throw std::runtime_error("Pass shader and capture paths.");
        winding::ContextOptions context; context.validation = true;
        winding::GradientOptions window;
        window.frames = 12; window.hidden = true; window.resize_test = true; window.capture = argv[2];
        winding::InteractiveHeatmap live;
        live.minimum = -1; live.maximum = 1; live.exercise_slider = true;
        live.initial.resolution = {2,2}; live.initial.physical_extent = {2,1};
        live.initial.values.assign(4, std::numeric_limits<float>::quiet_NaN());
        std::vector<double> displayed;
        unsigned attempts = 0;
        live.evaluate = [&](const auto&, double offset, const auto& pump) {
            ++attempts;
            for (int i = 0; i < 4; ++i) if (!pump()) throw winding::BruteForceCancelled();
            auto next = live.initial;
            next.values.assign(4, static_cast<float>((offset+1)/2));
            return next;
        };
        live.on_display = [&](double offset) { displayed.push_back(offset); };
        const auto statistics = winding::run_interactive_heatmap_window(context, messages, argv[1], window, live);
        require(attempts == 3 && statistics.completed == 2 && statistics.cancelled == 1, "Slider failed to coalesce or discard stale work.");
        require(displayed == std::vector<double>({0,1}), "A stale field replaced the latest requested slice.");
        std::ifstream ppm(argv[2], std::ios::binary);
        std::string magic; unsigned width{}, height{}, maximum{};
        ppm >> magic >> width >> height >> maximum;
        require(magic == "P6" && width == 1120 && height == 630 && maximum == 255 && ppm.get() == '\n', "Slider capture has incorrect dimensions.");
        std::vector<unsigned char> pixels(std::size_t{width}*height*3);
        ppm.read(reinterpret_cast<char*>(pixels.data()), static_cast<std::streamsize>(pixels.size()));
        require(bool(ppm), "Slider capture is truncated.");
        const auto probe = [&](unsigned x, unsigned y, std::array<int,3> rgb) {
            for (unsigned c = 0; c < 3; ++c) require(std::abs(int(pixels[(std::size_t{y}*width+x)*3+c])-rgb[c]) <= 1, "Slider image contains stale data or an incorrect handle.");
        };
        probe(560,300,{253,231,37}); // Latest field is 1, not the initial 0.5.
        probe(1095,606,{242,242,242}); // Thumb follows the new request.
        probe(560,606,{89,99,115});

        // Keyboard changes, reset, then close while evaluating: all requests
        // are cancelled, and the application exits without publishing a field.
        window.capture.reset(); window.resize_test = false; live.exercise_slider = false;
        unsigned action = 0;
        live.evaluate = [&](const auto&, double, const auto& pump) -> winding::HeatmapData {
            const HWND handle = own_window();
            ++action;
            if (action == 1) SendMessageW(handle, WM_KEYDOWN, VK_RIGHT, 0);
            else if (action == 2) SendMessageW(handle, WM_KEYDOWN, 'R', 0);
            else SendMessageW(handle, WM_CLOSE, 0, 0);
            require(!pump(), "Changed or closed requests were not cancelled.");
            throw winding::BruteForceCancelled();
        };
        live.on_display = {};
        const auto closed = winding::run_interactive_heatmap_window(context, messages, argv[1], window, live);
        require(action == 3 && closed.completed == 0 && closed.cancelled == 3, "Close-during-calculation or keyboard reset failed.");
        require(messages.errors.load() == 0 && messages.warnings.load() == 0, "Validation errors/warnings occurred.");
        std::cout << "Interactive mouse, keyboard, reset, cancellation, latest-field capture, resize, and close checks passed; zero validation errors/warnings.\n";
        return 0;
    } catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
