#include "vulkan/context.hpp"
#include "vulkan/compute_check.hpp"
#include "app/testcase.hpp"
#include "app/brute_force_run.hpp"
#include "app/heatmap_run.hpp"
#include "app/comparison_run.hpp"
#include "app/ray_query_check.hpp"
#include "evaluation/evaluate.hpp"
#include "evaluation/benchmark.hpp"
#include "visualization/gradient_window.hpp"
#include "visualization/heatmap_window.hpp"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {
void print_help() {
    std::cout << "Usage: winding_lab [--info] [--case PATH] [--compute-check [--elements N]]\n"
                 "                   [--device INDEX] [--validation | --no-validation]\n"
                 "       winding_lab --gradient [--frames N] [--verify-gradient] [--capture image.ppm]\n"
                 "       winding_lab --brute-force --case PATH [--slice [--resolution W H]]\n"
                 "                   [--precision fp32|fp64] [--compare-fp64] [--output values.csv]\n"
                 "       winding_lab --heatmap --case PATH --resolution W H [--compare-fp64]\n"
                 "                   [--frames N] [--capture image.ppm] [--output values.csv]\n"
                 "       winding_lab --heatmap --interactive --case PATH --resolution W H\n"
                 "       winding_lab --ray-query-check [--case PATH]\n"
                 "       winding_lab --paper-base --case PATH [--slice --resolution W H] [--compare-fp64]\n"
                 "       winding_lab --paper-robust --case PATH [--slice --resolution W H] [--compare-fp64]\n"
                 "       winding_lab --ray-retry --case PATH [--slice --resolution W H] [--compare-fp64]\n"
                 "\nInspect inputs, report Vulkan capabilities, or run the selected GPU checkpoint.\n"
                 "  --info           Print the capability report (the default action).\n"
                 "  --case PATH      Load a ready JSON testcase, its OBJ mesh, and optional CSV samples.\n"
                 "  --compute-check  Run the first compute shader and verify GPU buffer readback.\n"
                 "  --elements N     Positive value count for --compute-check (default: 1025).\n"
                 "  --gradient       Display a compute-generated gradient (Windows).\n"
                 "  --frames N       Close the gradient or heatmap window after N frames.\n"
                 "  --hidden         Hide the gradient test window; requires --frames.\n"
                 "  --resize-test    Exercise gradient resizing; requires at least 8 frames.\n"
                 "  --verify-gradient  Read back and validate every gradient image.\n"
                 "  --capture PATH   Save the last GPU window image as PPM; verifies gradient captures.\n"
                 "  --brute-force    Sum triangle solid angles on Vulkan (saved samples by default).\n"
                 "  --slice          Evaluate the full slice instead of saved samples.\n"
                 "  --resolution W H Override slice resolution, preserving its physical extent.\n"
                 "  --precision P    fp32 (default) or fp64, using the same FP32-rounded inputs.\n"
                 "  --compare-fp64   Also run an FP64 reference for the FP32 calculation.\n"
                 "  --output PATH    Export winding CSV, or benchmark JSON with --benchmark.\n"
                 "  --heatmap        Compute a slice once, then display it in a Windows window.\n"
                 "  --viewer         Live 3D mesh/plane, manifest method pair and absolute-difference heatmap.\n"
                 "  --methods A B    Override the viewer/benchmark/evaluation pair: brute_force, paper_base, paper_robust,\n"
                 "                   ray_retry (--evaluate accepts brute_force, paper_robust, and ray_retry).\n"
                 "  --benchmark      Warm cached FP32 methods, alternate order, profile time and isolated memory.\n"
                 "  --warmup N       Benchmark warmup runs per method, 0..10 (default 1).\n"
                 "  --iterations N   Benchmark measured runs per method, 1..100 (default 5).\n"
                 "  --dispatch-limit N  Benchmark command grouping, 1..256 (default 64).\n"
                 "  --profile PATH   Export window GPU/display/update latency and allocation statistics as JSON.\n"
                 "  --error-max X    Fixed positive difference scale for --viewer (default 0.0001).\n"
                 "  --interactive    Add a live FP32 slice-position slider to --heatmap.\n"
                 "  --slider-test    Exercise a live heatmap/viewer, stale cancellation and camera; requires --frames >= 8.\n"
                 "  --ray-query-check  Build BLAS/TLAS and verify all-hit ray traversal (optional case diagnostic).\n"
                 "  --paper-base     Evaluate signed crossings minus boundary cones (uncorrected).\n"
                 "  --paper-robust   Apply the paper's local patch correction and GPU direct fallback.\n"
                 "  --ray-retry      Use bounded ray retries, recomputed cones, and GPU direct fallback.\n"
                 "  --evaluate       Evaluate the manifest's (or --methods) pair with shared distance exclusions and FP64 reference.\n"
                 "                   --output writes all query rows plus PATH.summary.json; failed accuracy returns exit 1.\n"
                 "  --method M       Heatmap method: brute_force (default), paper_base, paper_robust, or ray_retry.\n"
                 "  --device INDEX   Use this enumerated GPU, provided it meets the requirements.\n"
                 "  --validation     Require Khronos and synchronization validation.\n"
                 "  --no-validation  Disable validation explicitly.\n"
                 "  --help           Show this message.\n"
                 "\nValidation defaults to enabled in Debug and disabled in Release.\n";
}

std::filesystem::path executable_directory(const char* argument_zero) {
#ifdef _WIN32
    (void)argument_zero;
    std::vector<wchar_t> name(512);
    for (;;) {
        const auto length = GetModuleFileNameW(nullptr, name.data(), static_cast<DWORD>(name.size()));
        if (length == 0) throw std::runtime_error("Cannot locate the running executable.");
        if (length < name.size()) return std::filesystem::path(std::wstring(name.data(), length)).parent_path();
        if (name.size() >= 32768) throw std::runtime_error("Executable path exceeds the supported Windows path length.");
        name.resize(name.size() * 2);
    }
#else
    std::error_code error;
    const auto executable = std::filesystem::read_symlink("/proc/self/exe", error);
    if (!error) return executable.parent_path();
    return std::filesystem::absolute(argument_zero).parent_path();
#endif
}
} // namespace

int main(int argc, char** argv) {
    winding::ValidationMessages messages;
    try {
        winding::ContextOptions options;
        std::optional<std::filesystem::path> case_path;
        bool compute_check = false;
        std::optional<std::uint32_t> elements;
        bool gradient = false;
        winding::GradientOptions gradient_options;
        bool brute_force = false, precision_specified = false, heatmap = false;
        bool interactive = false, slider_test = false, viewer=false,error_specified=false;
        float error_max=1e-4f;
        bool benchmark=false,benchmark_options=false;
        winding::BenchmarkOptions benchmark_run;
        std::optional<std::array<std::string,2>> viewer_methods;
        bool ray_query_check = false, evaluation=false, evaluation_passed=true;
        bool paper_base=false, paper_robust=false, ray_retry=false, method_specified=false;
        winding::WindingRunOptions brute_options;
#ifdef NDEBUG
        options.validation = false;
#endif
        for (int i = 1; i < argc; ++i) {
            const std::string_view argument(argv[i]);
            if (argument == "--help" || argument == "-h") { print_help(); return EXIT_SUCCESS; }
            if (argument == "--info") continue;
            if (argument == "--compute-check") { compute_check = true; continue; }
            if (argument == "--gradient") { gradient = true; continue; }
            if (argument == "--brute-force") { brute_force = true; continue; }
            if (argument == "--heatmap") { heatmap = true; continue; }
            if (argument == "--viewer") { viewer=true; continue; }
            if (argument == "--benchmark") { benchmark=true; continue; }
            if (argument == "--warmup" || argument=="--iterations" || argument=="--dispatch-limit") {
                if (++i==argc) throw std::runtime_error("Benchmark count option requires an integer.");
                std::uint32_t n=0; const std::string_view value(argv[i]);
                const auto [end,error]=std::from_chars(value.data(),value.data()+value.size(),n);
                if (error!=std::errc{} || end!=value.data()+value.size() ||
                    (argument=="--warmup" ? n>10 : argument=="--iterations" ? !n || n>100 : !n || n>256))
                    throw std::runtime_error("Invalid benchmark count or dispatch limit.");
                if (argument=="--warmup") benchmark_run.warmups=n;
                else if (argument=="--iterations") benchmark_run.iterations=n;
                else benchmark_run.dispatches_per_submit=n;
                benchmark_options=true; continue;
            }
            if (argument=="--profile") {
                if (++i==argc || std::string_view(argv[i]).starts_with("--")) throw std::runtime_error("--profile requires a JSON path.");
                gradient_options.profile=argv[i]; continue;
            }
            if (argument == "--methods") {
                if (viewer_methods) throw std::runtime_error("Specify --methods only once.");
                std::array<std::string,2> names;
                for (auto& name:names) {
                    if (++i==argc) throw std::runtime_error("--methods requires two method names.");
                    name=argv[i];
                    if (name!="brute_force" && name!="paper_base" && name!="paper_robust" && name!="ray_retry")
                        throw std::runtime_error("--methods accepts brute_force, paper_base, paper_robust, or ray_retry.");
                }
                if (names[0]==names[1]) throw std::runtime_error("--methods requires two distinct methods.");
                viewer_methods=std::move(names); continue;
            }
            if (argument == "--error-max") {
                if (++i==argc) throw std::runtime_error("--error-max requires a positive finite FP32 number.");
                const std::string_view value(argv[i]);
                const auto [end,error]=std::from_chars(value.data(),value.data()+value.size(),error_max);
                if (error!=std::errc{} || end!=value.data()+value.size() || !std::isnormal(error_max) || error_max<=0)
                    throw std::runtime_error("--error-max requires a positive finite FP32 number in the normal range.");
                error_specified=true; continue;
            }
            if (argument == "--interactive") { interactive = true; continue; }
            if (argument == "--slider-test") { slider_test = true; continue; }
            if (argument == "--ray-query-check") { ray_query_check = true; continue; }
            if (argument == "--paper-base") { paper_base=true; continue; }
            if (argument == "--paper-robust") { paper_robust=true; continue; }
            if (argument == "--ray-retry") { ray_retry=true; continue; }
            if (argument == "--evaluate") { evaluation=true; continue; }
            if (argument == "--method") {
                if (++i==argc) throw std::runtime_error("--method requires brute_force, paper_base, paper_robust, or ray_retry.");
                const std::string_view method(argv[i]);
                if (method=="brute_force") brute_options.method=winding::WindingMethod::brute_force;
                else if (method=="paper_base") brute_options.method=winding::WindingMethod::paper_base;
                else if (method=="paper_robust") brute_options.method=winding::WindingMethod::paper_robust;
                else if (method=="ray_retry") brute_options.method=winding::WindingMethod::ray_retry;
                else throw std::runtime_error("--method requires brute_force, paper_base, paper_robust, or ray_retry.");
                method_specified=true; continue;
            }
            if (argument == "--slice") { brute_options.slice = true; continue; }
            if (argument == "--compare-fp64") { brute_options.compare_fp64 = true; continue; }
            if (argument == "--precision") {
                if (++i == argc) throw std::runtime_error("--precision requires fp32 or fp64.");
                const std::string_view precision(argv[i]);
                if (precision == "fp32") brute_options.precision = winding::Precision::fp32;
                else if (precision == "fp64") brute_options.precision = winding::Precision::fp64;
                else throw std::runtime_error("--precision requires fp32 or fp64.");
                precision_specified = true;
                continue;
            }
            if (argument == "--output") {
                if (++i == argc || std::string_view(argv[i]).starts_with("--")) throw std::runtime_error("--output requires a path.");
                brute_options.output = argv[i];
                continue;
            }
            if (argument == "--resolution") {
                std::array<std::uint32_t, 2> resolution{};
                for (auto& dimension : resolution) {
                    if (++i == argc) throw std::runtime_error("--resolution requires two positive 32-bit integers.");
                    const std::string_view value(argv[i]);
                    const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), dimension);
                    if (error != std::errc{} || end != value.data() + value.size() || dimension == 0) throw std::runtime_error("--resolution requires two positive 32-bit integers.");
                }
                brute_options.resolution = resolution;
                continue;
            }
            if (argument == "--hidden") { gradient_options.hidden = true; continue; }
            if (argument == "--resize-test") { gradient_options.resize_test = true; continue; }
            if (argument == "--verify-gradient") { gradient_options.verify = true; continue; }
            if (argument == "--frames") {
                if (++i == argc) throw std::runtime_error("--frames requires a positive 32-bit integer.");
                const std::string_view value(argv[i]);
                const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), gradient_options.frames);
                if (error != std::errc{} || end != value.data() + value.size() || gradient_options.frames == 0) {
                    throw std::runtime_error("--frames requires a positive 32-bit integer.");
                }
                continue;
            }
            if (argument == "--capture") {
                if (++i == argc || std::string_view(argv[i]).starts_with("--")) throw std::runtime_error("--capture requires an image path.");
                gradient_options.capture = argv[i];
                continue;
            }
            if (argument == "--elements") {
                if (++i == argc) throw std::runtime_error("--elements requires a positive 32-bit integer.");
                if (elements) throw std::runtime_error("Specify --elements only once.");
                const std::string_view value(argv[i]);
                std::uint32_t count = 0;
                const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), count);
                if (error != std::errc{} || end != value.data() + value.size() || count == 0) {
                    throw std::runtime_error("--elements requires a positive 32-bit integer.");
                }
                elements = count;
                continue;
            }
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
        if (elements && !compute_check) throw std::runtime_error("--elements requires --compute-check.");
        if (viewer_methods && !viewer && !benchmark && !evaluation) throw std::runtime_error("--methods requires --viewer, --benchmark, or --evaluate.");
        if (viewer_methods && evaluation && std::find(viewer_methods->begin(),viewer_methods->end(),"paper_base")!=viewer_methods->end())
            throw std::runtime_error("--evaluate compares brute_force, paper_robust, and ray_retry; paper_base is uncorrected and has no accuracy target.");
        if (benchmark_options && !benchmark) throw std::runtime_error("Benchmark settings require --benchmark.");
        if (error_specified && !viewer) throw std::runtime_error("--error-max requires --viewer.");
        if ((viewer || benchmark) && (precision_specified || brute_options.compare_fp64))
            throw std::runtime_error("--viewer/--benchmark use FP32 methods; run --evaluate separately for FP64 accuracy.");
        if (evaluation && (precision_specified || brute_options.compare_fp64))
            throw std::runtime_error("--evaluate fixes both methods to FP32 and the reference to FP64; omit --precision/--compare-fp64.");
        if (method_specified && !heatmap) throw std::runtime_error("--method requires --heatmap; use --paper-base, --paper-robust, or --ray-retry for terminal evaluation.");
        if (paper_base) brute_options.method=winding::WindingMethod::paper_base;
        if (paper_robust) brute_options.method=winding::WindingMethod::paper_robust;
        if (ray_retry) brute_options.method=winding::WindingMethod::ray_retry;
        if (brute_options.method!=winding::WindingMethod::brute_force && brute_options.precision!=winding::Precision::fp32)
            throw std::runtime_error("Ray methods use FP32; add --compare-fp64 for a brute-force reference.");
        if (interactive && !heatmap && !viewer) throw std::runtime_error("--interactive requires --heatmap or --viewer.");
        if (interactive && (brute_options.precision != winding::Precision::fp32 || brute_options.compare_fp64)) throw std::runtime_error("Interactive preview uses FP32. Run FP64 comparisons separately with the static heatmap or brute-force modes.");
        if (slider_test && ((!interactive && !viewer) || gradient_options.frames < 8)) throw std::runtime_error("--slider-test requires --interactive or --viewer and --frames of at least 8.");
        const bool terminal_winding=brute_force || paper_base || paper_robust || ray_retry;
        if (static_cast<int>(gradient) + static_cast<int>(compute_check) + static_cast<int>(terminal_winding) + static_cast<int>(heatmap) + static_cast<int>(ray_query_check) + static_cast<int>(evaluation) + static_cast<int>(viewer) + static_cast<int>(benchmark)>1 ||
            static_cast<int>(brute_force)+static_cast<int>(paper_base)+static_cast<int>(paper_robust)+static_cast<int>(ray_retry)>1)
            throw std::runtime_error("Choose one execution mode: --gradient, --compute-check, --brute-force, --paper-base, --paper-robust, --ray-retry, --heatmap, --evaluate, --viewer, --benchmark, or --ray-query-check.");
        if (!terminal_winding && !heatmap && !evaluation && !viewer && !benchmark && (brute_options.slice || brute_options.resolution || brute_options.compare_fp64 || brute_options.output || precision_specified)) throw std::runtime_error("Winding calculation options require a winding execution mode, --heatmap, --viewer, --benchmark, or --evaluate.");
        if ((terminal_winding || heatmap || evaluation || viewer || benchmark) && !case_path) throw std::runtime_error("Winding calculation requires --case PATH.");
        if (heatmap || viewer || benchmark) {
            if (!brute_options.resolution) throw std::runtime_error("--heatmap/--viewer/--benchmark requires an explicit --resolution W H; start with 64 36.");
            brute_options.slice = true;
            if (gradient_options.verify) throw std::runtime_error("--verify-gradient requires --gradient.");
        }
        if (brute_options.resolution && !brute_options.slice) throw std::runtime_error("--resolution requires --slice.");
        if (brute_options.compare_fp64 && brute_options.precision == winding::Precision::fp64) throw std::runtime_error("--compare-fp64 requires --precision fp32 (the default).");
        if (!gradient && !heatmap && !viewer && (gradient_options.frames || gradient_options.hidden || gradient_options.resize_test || gradient_options.verify || gradient_options.capture || gradient_options.profile)) {
            throw std::runtime_error("Window options require --gradient, --heatmap, or --viewer.");
        }
        if (gradient_options.hidden && !gradient_options.frames) throw std::runtime_error("--hidden requires --frames so the test terminates.");
        if (gradient_options.resize_test && gradient_options.frames < 8) throw std::runtime_error("--resize-test requires --frames of at least 8.");
        // Validate input before Vulkan startup so bad files fail without acquiring a device.
        std::optional<winding::TestCase> testcase;
        std::optional<winding::Mesh> mesh;
        std::vector<winding::ExpectedSample> expected;
        if (case_path) {
            testcase = winding::load_case(*case_path);
            if (evaluation && viewer_methods) testcase->comparison=*viewer_methods; // Experiment override of the manifest pair.
            mesh = winding::load_obj(testcase->mesh_path);
            const auto stats = winding::analyze_mesh(*mesh);
            std::optional<std::size_t> expected_count;
            if (testcase->expected_samples_path) {
                expected = winding::load_expected_samples(*testcase->expected_samples_path);
                expected_count = expected.size();
            }
            winding::print_case_report(std::cout, *testcase, *mesh, stats, expected_count);
            if ((terminal_winding || evaluation) && !brute_options.slice && expected.empty()) throw std::runtime_error("This case has no saved samples; use --slice, optionally with --resolution W H.");
        }
        if (gradient) {
            winding::run_gradient_window(options, messages, executable_directory(argv[0]) / "shaders/gradient.comp.spv", gradient_options);
        } else if (viewer) {
            winding::run_comparison_viewer(options,messages,*testcase,*mesh,executable_directory(argv[0])/"shaders",brute_options,gradient_options,slider_test,error_max,viewer_methods);
        } else if (heatmap) {
            const auto shader_directory = executable_directory(argv[0]) / "shaders";
            winding::run_winding_heatmap(options, messages, *testcase, *mesh, expected, shader_directory,
                                         brute_options, gradient_options, interactive, slider_test);
        } else {
            winding::VulkanContext context(options, messages);
            context.print_report(std::cout);
            if (compute_check) {
                const auto shader = executable_directory(argv[0]) / "shaders/compute_check.comp.spv";
                winding::run_compute_check(context, shader, elements.value_or(1025), std::cout);
            }
            if (terminal_winding) (void)winding::run_winding(context, *testcase, *mesh, expected, executable_directory(argv[0]) / "shaders", brute_options, std::cout);
            if (benchmark) {
                benchmark_run.resolution=*brute_options.resolution; benchmark_run.methods=viewer_methods; benchmark_run.output=brute_options.output;
                winding::benchmark_case(context,*testcase,*mesh,executable_directory(argv[0])/"shaders",benchmark_run,std::cout);
            }
            if (evaluation) {
                winding::EvaluationOptions run; run.slice=brute_options.slice; run.resolution=brute_options.resolution; run.output=brute_options.output;
                evaluation_passed=winding::evaluate_case(context,*testcase,*mesh,expected,executable_directory(argv[0])/"shaders",run,std::cout).passed;
            }
            if (ray_query_check) winding::run_ray_query_check(context, executable_directory(argv[0]) / "shaders/intersections.comp.spv",
                mesh ? &*mesh : nullptr, testcase ? &*testcase : nullptr, std::cout);
        } // Destroy Vulkan objects before checking cleanup diagnostics.
        std::cout << "\nShutdown complete. Validation errors: " << messages.errors.load()
                  << ", warnings: " << messages.warnings.load() << '\n';
        return messages.errors.load() == 0 && evaluation_passed ? EXIT_SUCCESS : EXIT_FAILURE;
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
