#include "app/brute_force_run.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <ostream>
#include <stdexcept>
#include <sstream>

namespace winding {
namespace {
const char* name(Precision precision) { return precision == Precision::fp64 ? "FP64" : "FP32"; }
std::filesystem::path shader(const std::filesystem::path& directory, Precision precision) {
    return directory / (precision == Precision::fp64 ? "brute_force_fp64.comp.spv" : "brute_force_fp32.comp.spv");
}
void report(const BruteForceResult& result, Precision precision, std::ostream& output,const char* method="brute force") {
    double minimum = std::numeric_limits<double>::infinity(), maximum = -minimum;
    std::size_t finite = 0;
    for (double w : result.values) if (std::isfinite(w)) { minimum = std::min(minimum, w); maximum = std::max(maximum, w); ++finite; }
    output << std::setprecision(10) << "\nVulkan " << method << ' ' << name(precision) << ": " << result.values.size() << " queries, " << result.dispatches << " dispatches"
           << "\nFinite values: " << finite << ", non-finite values: " << result.values.size() - finite;
    if (finite) output << "\nFinite winding range: [" << minimum << ", " << maximum << ']';
    output << "\nGPU upload + initialization: " << result.upload_ms << " ms"
           << "\nGPU compute (sum of bounded batches): " << result.compute_ms << " ms"
           << "\nGPU download: " << result.download_ms << " ms"
           << "\nJob wall time (setup, packing, submission, waits, readback): " << result.wall_ms << " ms\n";
}
// All pairs contribute to the denominator. Non-finite pairs count as failed
// classifications, and prevent a passing numerical check.
bool compare(std::span<const double> values, std::span<const double> reference, double threshold,
             const char* label, std::ostream& output) {
    double total = 0, maximum = 0;
    std::size_t finite = 0, agreement = 0;
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (!std::isfinite(values[i]) || !std::isfinite(reference[i])) continue;
        const auto error = std::abs(values[i] - reference[i]);
        total += error; maximum = std::max(maximum, error); ++finite;
        if ((values[i] > threshold) == (reference[i] > threshold)) ++agreement;
    }
    output << label << " (raw; no distance exclusions): " << finite << '/' << values.size() << " finite pairs";
    if (finite) output << ", MAE = " << total / static_cast<double>(finite) << ", max error = " << maximum;
    output << ", classification agreement = " << 100.0 * static_cast<double>(agreement) / static_cast<double>(values.size()) << "%\n";
    return finite == values.size() && total / static_cast<double>(finite) <= 1e-4 &&
           static_cast<double>(agreement) / static_cast<double>(values.size()) >= .9999;
}
} // namespace

WindingRunResult run_winding(const VulkanContext& context, const TestCase& testcase, const Mesh& mesh,
                     std::span<const ExpectedSample> expected, const std::filesystem::path& shader_directory,
                     const WindingRunOptions& options, std::ostream& requested_output) {
    std::ostringstream discarded;
    std::ostream& output = options.quiet ? discarded : requested_output;
    const auto checkpoint = [&] { if (options.keep_going && !options.keep_going()) throw BruteForceCancelled(); };
    checkpoint();
    const bool paper=options.method==WindingMethod::paper_base;
    const bool robust=options.method==WindingMethod::paper_robust;
    const bool retry=options.method==WindingMethod::ray_retry;
    const char* label=retry ? "Ray-retry" : robust ? "Paper-robust" : paper ? "Paper-base" : "Brute-force";
    if ((paper || robust || retry) && options.precision!=Precision::fp32) throw std::runtime_error("Ray methods use FP32; use --compare-fp64 for their brute-force reference.");
    if ((options.precision == Precision::fp64 || options.compare_fp64) && !context.device_info().shader_float64) {
        throw std::runtime_error("FP64 was requested, but this device does not support shaderFloat64.");
    }
    WindingRunResult result;
    auto& queries = result.queries;
    if (options.slice) {
        auto slice = testcase.slice;
        if (options.resolution) slice.resolution = *options.resolution;
        result.resolution = slice.resolution;
        const auto count = std::uint64_t{slice.resolution[0]} * slice.resolution[1];
        VkPhysicalDeviceProperties properties{};
        vkGetPhysicalDeviceProperties(context.physical_device(), &properties);
        if (count > UINT32_MAX || (count + 80) * 16 > properties.limits.maxStorageBufferRange) {
            throw std::runtime_error("Slice resolution exceeds the storage-buffer limit; use --resolution W H.");
        }
        queries.reserve(static_cast<std::size_t>(count));
        for (std::uint32_t row = 0; row < slice.resolution[1]; ++row) {
            if (row % 16 == 0) checkpoint();
            for (std::uint32_t column = 0; column < slice.resolution[0]; ++column)
                queries.push_back(fp32_coordinates(slice_point(slice, column, row)));
        }
        output << '\n' << label << " slice: " << slice.resolution[0] << " x " << slice.resolution[1]
               << " (same physical extent and slice axes as the manifest).\n";
    } else {
        if (expected.empty()) throw std::runtime_error("No saved expected samples; choose --slice, optionally with --resolution W H.");
        queries.reserve(expected.size());
        for (const auto& sample : expected) queries.push_back(fp32_coordinates(sample.position));
        output << '\n' << label << " saved samples: " << queries.size() << '\n';
    }
    output << "Effective coordinates: vertices and queries rounded to FP32; FP64 promotes those same inputs.\n"
           << "This is a correctness checkpoint; these timings are not an interactive frame benchmark.\n"
           << "Near-surface distance exclusion is not implemented yet (manifest distance: " << testcase.surface_exclusion_distance << ").\n" << std::flush;
    BruteForceOptions compute_options;
    compute_options.precision = options.precision;
    compute_options.keep_going = options.keep_going;
    auto& primary = result.primary;
    if (retry) {
        std::unique_ptr<RayRetryEvaluator> temporary;
        auto* evaluator=options.retry_evaluator;
        if (!evaluator) { temporary=std::make_unique<RayRetryEvaluator>(context,mesh,shader_directory/"ray_retry.comp.spv"); evaluator=temporary.get(); }
        RetryOptions computation; computation.direction=testcase.ray_direction; computation.keep_going=options.keep_going;
        if (testcase.retry) {
            computation.max_retries=testcase.retry->max_retries; computation.directions=testcase.retry->directions;
            computation.barycentric_epsilon=static_cast<float>(testcase.retry->barycentric_epsilon);
        }
        const auto& stats=evaluator->statistics();
        output<<"Ray-retry: bounded direction changes with a fresh cone per accepted attempt and direct GPU fallback.\n"
              <<"Boundary: "<<stats.edge_records<<" records, |B| = "<<stats.oriented_edges<<"; CPU extraction: "<<stats.boundary_ms<<" ms\n"
              <<"GPU BLAS/TLAS builds: "<<stats.scene.blas_ms<<" / "<<stats.scene.tlas_ms
              <<" ms; edge upload: "<<stats.edge_upload_ms<<" ms; total setup wall: "<<stats.setup_ms<<" ms\n"
              <<(testcase.retry ? "Manifest" : "Default")<<" retry schedule: up to "<<computation.max_retries
              <<" retries, barycentric epsilon "<<computation.barycentric_epsilon<<".\n";
        output<<std::setprecision(std::numeric_limits<float>::max_digits10);
        for (std::size_t i=0;i<=computation.max_retries && i<=computation.directions.size();++i) {
            const auto d=fp32_coordinates(i==0?computation.direction:computation.directions[i-1]);
            output<<"  Effective direction "<<i<<": ["<<d[0]<<", "<<d[1]<<", "<<d[2]<<"]\n";
        }
        auto calculated=evaluator->evaluate(queries,computation);
        primary=std::move(calculated.field); result.retry_diagnostics=std::move(calculated.diagnostics);
        std::size_t retried=0,accepted_retry=0,exhausted=0,fallback=0,invalid=0;
        std::uint64_t rays=0,candidates=0; std::uint32_t largest=0;
        for (const auto& d : result.retry_diagnostics) {
            rays+=d.attempts; candidates+=d.total_candidates; largest=std::max(largest,d.attempts);
            if (d.attempts>1) ++retried;
            if (d.flags&32U) ++accepted_retry;
            if (d.flags&128U) ++exhausted;
            if (d.flags&64U) ++fallback;
            if (d.flags&256U) ++invalid;
        }
        output<<"Queries retried: "<<retried<<"; accepted after retry: "<<accepted_retry<<"; retry budgets exhausted: "<<exhausted
              <<"; direct fallbacks: "<<fallback<<"; invalid final values: "<<invalid<<"\n"
              <<"Main rays actually traced: "<<rays<<"; extra retry rays: "<<rays-queries.size()<<"; maximum attempts: "<<largest
              <<"; counted candidates: "<<candidates<<"\n"
              <<"GPU phases (including empty-pass overhead): traces/guards "<<calculated.trace_ms<<" ms, cones "<<calculated.cone_ms
              <<" ms, decisions "<<calculated.decision_ms<<" ms, direct fallback passes "<<calculated.fallback_ms<<" ms\n"
              <<"Warnings are retained as history. No local auxiliary patches are used.\n";
    } else if (robust) {
        std::unique_ptr<PaperRobustEvaluator> temporary;
        auto* evaluator=options.robust_evaluator;
        if (!evaluator) { temporary=std::make_unique<PaperRobustEvaluator>(context,mesh,shader_directory/"paper_robust.comp.spv"); evaluator=temporary.get(); }
        const auto& stats=evaluator->statistics();
        output<<"Paper-robust: local auxiliary patches, common-cone cancellation, and direct GPU fallback.\n"
              <<"Boundary: "<<stats.edge_records<<" records, |B| = "<<stats.oriented_edges
              <<"; CPU topology: "<<stats.topology_ms<<" ms; metadata: "<<stats.topology_bytes<<" bytes\n"
              <<"GPU BLAS/TLAS builds: "<<stats.scene.blas_ms<<" / "<<stats.scene.tlas_ms
              <<" ms; metadata upload: "<<stats.upload_ms<<" ms; total setup wall: "<<stats.setup_ms<<" ms\n";
        RobustOptions computation; computation.direction=testcase.ray_direction; computation.keep_going=options.keep_going;
        if (testcase.retry) computation.barycentric_epsilon=static_cast<float>(testcase.retry->barycentric_epsilon);
        auto calculated=evaluator->evaluate(queries,computation);
        primary=std::move(calculated.field); result.robust_diagnostics=std::move(calculated.diagnostics);
        std::size_t patched=0,fallback=0,invalid=0,cancelled_cones=0;
        std::uint32_t largest_patch=0;
        for (const auto& item : result.robust_diagnostics) {
            if (item.flags&32U) ++patched;
            if (item.flags&64U) ++fallback;
            if (item.flags&256U) ++invalid;
            if (item.flags&1024U) ++cancelled_cones;
            largest_patch=std::max(largest_patch,item.patch_faces);
        }
        output<<"Local patches: "<<patched<<"; largest patch: "<<largest_patch<<" faces; common-cone cancellations: "<<cancelled_cones
              <<"; direct fallbacks: "<<fallback<<"; invalid final values: "<<invalid<<"\n"
              <<"GPU phases (including dispatch overhead): initial rays "<<calculated.ray_ms<<" ms, boundaries "<<calculated.boundary_ms
              <<" ms, correction "<<calculated.correction_ms<<" ms, fallback passes "<<calculated.fallback_ms<<" ms\n"
              <<"Warning bits are retained even when corrected. No ray retries are enabled.\n";
    } else if (paper) {
        std::unique_ptr<PaperEvaluator> temporary;
        auto* evaluator=options.paper_evaluator;
        if (!evaluator) { temporary=std::make_unique<PaperEvaluator>(context,mesh,shader_directory/"paper_base.comp.spv"); evaluator=temporary.get(); }
        const auto& statistics=evaluator->statistics();
        output<<"Paper-base (uncorrected): signed ray crossings minus the boundary-cone contribution.\n"
              <<"Boundary: "<<statistics.edge_records<<" records, oriented multiplicity |B| = "<<statistics.oriented_edges
              <<"; CPU extraction: "<<statistics.boundary_ms<<" ms\n"
              <<"GPU BLAS/TLAS builds: "<<statistics.scene.blas_ms<<" / "<<statistics.scene.tlas_ms
              <<" ms; edge upload: "<<statistics.edge_upload_ms<<" ms; total setup wall: "<<statistics.setup_ms<<" ms\n";
        PaperOptions paper_options;
        paper_options.direction=testcase.ray_direction; paper_options.keep_going=options.keep_going;
        if (testcase.retry) paper_options.barycentric_epsilon=static_cast<float>(testcase.retry->barycentric_epsilon);
        auto calculated=evaluator->evaluate(queries,paper_options);
        primary=std::move(calculated.field); result.paper_diagnostics=std::move(calculated.diagnostics);
        std::size_t warnings=0, invalid=0;
        for (const auto& item : result.paper_diagnostics) {
            if (item.flags&8U) ++warnings;
            if (item.flags & ~8U) ++invalid;
        }
        output<<"Paper-base diagnostic samples: "<<warnings<<" with near-edge ray warnings, "<<invalid<<" with invalid/truncated/surface flags.\n"
              <<"Local correction is disabled in paper_base; use paper_robust to apply it. Warning values remain raw.\n";
    } else {
        output<<"Batch limits: "<<compute_options.query_batch<<" queries x "<<compute_options.face_batch<<" faces; each query still sums every face.\n";
        primary=options.brute_evaluator ? options.brute_evaluator->evaluate(queries,compute_options) :
            brute_force(context,mesh,queries,shader(shader_directory,options.precision),compute_options);
    }
    report(primary, options.precision, output,retry ? "ray_retry" : robust ? "paper_robust" : paper ? "paper_base (uncorrected)" : "brute force");
    bool samples_passed = true;
    std::vector<double> reference;
    if (!options.slice) {
        reference.reserve(expected.size());
        for (const auto& sample : expected) reference.push_back(sample.winding);
        samples_passed = compare(primary.values, reference, testcase.classification_threshold, "Saved expected samples", output);
        output << "Saved-sample check " << (samples_passed ? "PASSED" : "FAILED") << ".\n";
    }
    auto& fp64 = result.fp64;
    if (options.compare_fp64) {
        compute_options.precision = Precision::fp64;
        fp64 = brute_force(context, mesh, queries, shader(shader_directory, Precision::fp64), compute_options);
        report(*fp64, Precision::fp64, output);
        if (!options.slice) {
            const bool fp64_passed = compare(fp64->values, reference, testcase.classification_threshold, "FP64 versus saved expected samples", output);
            samples_passed = samples_passed && fp64_passed;
            output << "FP64 saved-sample check " << (fp64_passed ? "PASSED" : "FAILED") << ".\n";
        }
        // Diagnostic only: slices can contain surface queries. Do not hide them
        // or turn this raw comparison into the final experiment's accuracy gate.
        (void)compare(primary.values, fp64->values, testcase.classification_threshold, retry ? "Ray-retry versus FP64 brute force" : robust ? "Paper-robust versus FP64 brute force" : paper ? "Paper-base versus FP64 brute force" : "FP32 versus FP64", output);
    }
    if (options.output) {
        write_winding_csv(*options.output, result);
        output << "Winding values saved to " << options.output->string() << '\n';
    }
    if (!samples_passed) throw std::runtime_error("Saved-sample validation failed; inspect the reported raw errors.");
    return result;
}

void write_winding_csv(const std::filesystem::path& path, const WindingRunResult& result) {
    if (result.queries.size() != result.primary.values.size() ||
        (result.fp64 && result.fp64->values.size() != result.queries.size())) throw std::runtime_error("CSV query/value counts disagree.");
    std::ofstream csv(path);
    if (!csv) throw std::runtime_error("Cannot create output CSV: " + path.string());
    const bool paper=!result.paper_diagnostics.empty();
    const bool robust=!result.robust_diagnostics.empty();
    const bool retry=!result.retry_diagnostics.empty();
    if (paper && result.paper_diagnostics.size()!=result.queries.size()) throw std::runtime_error("CSV paper diagnostic counts disagree.");
    if ((paper && robust) || (robust && result.robust_diagnostics.size()!=result.queries.size())) throw std::runtime_error("CSV robust diagnostic counts disagree.");
    if ((retry && (paper || robust)) || (retry && result.retry_diagnostics.size()!=result.queries.size())) throw std::runtime_error("CSV retry diagnostic counts disagree.");
    csv << std::setprecision(17) << "x,y,z,w" << (result.fp64 ? ",w_fp64" : "")
        << (paper || robust ? ",paper_flags,back_hits,front_hits,near_edge_hits" : "")
        << (robust ? ",patch_faces,retained_back_hits,retained_front_hits,fallback_faces,auxiliary_winding" : "")
        << (retry ? ",retry_flags,primary_flags,last_flags,attempts,retries,direction_index,total_candidates,fallback_faces,last_back_hits,last_front_hits,last_near_edge_hits" : "")<<'\n';
    for (std::size_t i = 0; i < result.queries.size(); ++i) {
        const auto& q = result.queries[i];
        csv << q[0] << ',' << q[1] << ',' << q[2] << ',' << result.primary.values[i];
        if (result.fp64) csv << ',' << result.fp64->values[i];
        if (paper) {
            const auto& d=result.paper_diagnostics[i];
            csv<<','<<d.flags<<','<<d.back_hits<<','<<d.front_hits<<','<<d.near_edge_hits;
        }
        if (robust) {
            const auto& d=result.robust_diagnostics[i];
            csv<<','<<d.flags<<','<<d.back_hits<<','<<d.front_hits<<','<<d.near_edge_hits
               <<','<<d.patch_faces<<','<<d.retained_back_hits<<','<<d.retained_front_hits<<','<<d.fallback_faces<<','<<d.auxiliary_winding;
        }
        if (retry) {
            const auto& d=result.retry_diagnostics[i];
            const auto direction=d.direction_index==UINT32_MAX?std::int64_t{-1}:d.direction_index;
            csv<<','<<d.flags<<','<<d.primary_flags<<','<<d.attempt_flags<<','<<d.attempts<<','<<d.attempts-1<<','<<direction
               <<','<<d.total_candidates<<','<<d.fallback_faces<<','<<d.back_hits<<','<<d.front_hits<<','<<d.near_edge_hits;
        }
        csv << '\n';
    }
    csv.close();
    if (!csv) throw std::runtime_error("Failed writing output CSV.");
}
} // namespace winding
