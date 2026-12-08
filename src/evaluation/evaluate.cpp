#include "evaluation/evaluate.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <ostream>

namespace winding {
namespace {
using Json=nlohmann::json;
template<class T> Json nullable(const std::optional<T>& value) { return value ? Json(*value) : Json(nullptr); }
std::string path_text(const std::filesystem::path& path) {
    const auto value=path.generic_u8string(); return {reinterpret_cast<const char*>(value.data()),value.size()};
}
Json metric_json(const AccuracyMetrics& m) {
    return {{"total",m.total},{"selected",m.selected},{"excluded",m.excluded},{"finite_pairs",m.finite_pairs},
        {"nonfinite_values",m.nonfinite_values},{"nonfinite_reference",m.nonfinite_reference},{"nonfinite_errors",m.nonfinite_errors},
        {"classification_agreements",m.agreements},{"mae_finite_pairs",nullable(m.mae)},{"max_error_finite_pairs",nullable(m.max_error)},
        {"classification_agreement",nullable(m.agreement)},{"passed",m.passed}};
}
Json counters_json(const WorkCounters& c) {
    const auto fraction=[&](std::uint64_t n)->Json { return c.queries ? Json(double(n)/double(c.queries)) : Json(nullptr); };
    return {{"queries",c.queries},{"warning_queries",c.warnings},{"invalid_values",c.invalid_values},
        {"patch_queries",c.patch_queries},{"patch_fraction",fraction(c.patch_queries)},{"patch_faces",c.patch_faces},{"max_patch_faces",c.max_patch_faces},
        {"retried_queries",c.retried_queries},{"retried_fraction",fraction(c.retried_queries)},{"accepted_retry_queries",c.accepted_retry_queries},
        {"extra_retry_rays",c.extra_retry_rays},{"max_attempts",c.max_attempts},{"exhausted_queries",c.exhausted_queries},
        {"main_rays",nullable(c.main_rays)},{"counted_candidates",nullable(c.counted_candidates)},
        {"fallback_queries",c.fallback_queries},{"fallback_fraction",fraction(c.fallback_queries)},{"fallback_faces",c.fallback_faces}};
}
template<class T> Json timing_json(const T& t) {
    Json j{{"dispatches",t.dispatches},{"upload_ms",t.upload_ms},{"compute_ms",t.compute_ms},{"download_ms",t.download_ms},{"wall_ms",t.wall_ms}};
    if constexpr(requires { t.submissions; }) { j["submissions"]=t.submissions; j["workspace_reused"]=t.workspace_reused; }
    return j;
}
void print_metrics(std::ostream& output,const char* kind,const AccuracyMetrics& m) {
    output<<"  "<<kind<<": "<<m.selected<<" selected, "<<m.excluded<<" excluded, "<<m.finite_pairs<<" finite pairs";
    if (m.mae) output<<", MAE "<<*m.mae<<", max "<<*m.max_error;
    if (m.agreement) output<<", classification "<<100 * *m.agreement<<'%';
    else output<<", classification undefined";
    output<<"; "<<(m.passed ? "PASS" : "FAIL")<<'\n';
}
RetryOptions retry_options(const TestCase& testcase) {
    RetryOptions o; o.direction=testcase.ray_direction;
    if (testcase.retry) {
        o.max_retries=testcase.retry->max_retries; o.directions=testcase.retry->directions;
        o.barycentric_epsilon=static_cast<float>(testcase.retry->barycentric_epsilon);
    }
    return o;
}
void export_result(const VulkanContext& context,const TestCase& testcase,const Mesh& mesh,
    const EvaluationOptions& options,const EvaluationResult& result) {
    const auto& path=*options.output;
    if (!path.parent_path().empty()) std::filesystem::create_directories(path.parent_path());
    std::ofstream csv(path);
    if (!csv) throw std::runtime_error("Cannot create evaluation CSV: "+path_text(path));
    csv<<std::setprecision(17)<<"query_index,x,y,z,distance,excluded,w_reference_fp64";
    if (!result.expected.empty()) csv<<",w_expected";
    for (const auto& m:result.methods) {
        const auto prefix=","+m.method;
        csv<<prefix<<"_w"<<prefix<<"_abs_error"<<prefix<<"_classification_agrees"<<prefix<<"_flags"
           <<prefix<<"_patch_faces"<<prefix<<"_attempts"<<prefix<<"_extra_rays"<<prefix<<"_direction_index"<<prefix<<"_fallback_faces";
    }
    csv<<'\n';
    for (std::size_t i=0;i<result.queries.size();++i) {
        const auto& q=result.queries[i]; const auto ref=result.reference.values[i];
        csv<<i<<','<<q[0]<<','<<q[1]<<','<<q[2]<<','<<result.distances.samples[i].distance<<','<<result.distances.samples[i].excluded<<','<<ref;
        if (!result.expected.empty()) csv<<','<<result.expected[i];
        for (const auto& m:result.methods) {
            const auto value=m.field.values[i]; const bool valid=std::isfinite(value) && std::isfinite(ref);
            const auto error=valid ? std::abs(value-ref) : std::numeric_limits<double>::quiet_NaN();
            const bool agreement=valid && (value>testcase.classification_threshold)==(ref>testcase.classification_threshold);
            std::uint32_t flags=0,patch=0,attempts=0,extra=0,fallback=0; std::optional<std::int64_t> direction;
            if (!m.robust.empty()) { const auto& s=m.robust[i]; flags=s.flags; patch=s.patch_faces; fallback=s.fallback_faces; }
            if (!m.retry.empty()) {
                const auto& s=m.retry[i]; flags=s.flags; attempts=s.attempts; extra=s.attempts-1; fallback=s.fallback_faces;
                direction=s.direction_index==UINT32_MAX ? std::int64_t{-1} : s.direction_index;
            }
            csv<<','<<value<<','<<error<<','<<agreement<<','<<flags<<','<<patch<<','<<attempts<<','<<extra<<',';
            if (direction) csv<<*direction;
            csv<<','<<fallback;
        }
        csv<<'\n';
    }
    csv.close(); if (!csv) throw std::runtime_error("Failed writing evaluation CSV.");
    const auto& device=context.device_info();
    const auto excluded=std::count_if(result.distances.samples.begin(),result.distances.samples.end(),[](const auto& s){ return s.excluded!=0; });
    auto retry=retry_options(testcase);
    Json schedule=Json::array(); schedule.push_back(fp32_coordinates(testcase.ray_direction));
    for (std::uint32_t i=0;i<retry.max_retries && i<retry.directions.size();++i) schedule.push_back(fp32_coordinates(retry.directions[i]));
    Json summary{{"schema_version",1},{"case_id",testcase.id},{"manifest",path_text(testcase.manifest_path)},
        {"mesh",path_text(testcase.mesh_path)},{"vertices",mesh.vertices.size()},{"triangles",mesh.triangles.size()},
        {"query_source",options.slice ? "slice" : "saved_samples"},{"resolution",result.resolution},{"queries",result.queries.size()},
        {"effective_input_precision","float32"},{"reference","Vulkan float64 brute force"},
        {"distance_method","Vulkan float64 exhaustive point-to-triangle minimum"},{"surface_exclusion_distance",testcase.surface_exclusion_distance},
        {"exclusion_rule","distance <= surface_exclusion_distance"},{"mask_computed_before_winding",true},
        {"excluded",excluded},{"eligible",result.queries.size()-static_cast<std::size_t>(excluded)},
        {"classification_rule","w > classification_threshold"},{"classification_threshold",testcase.classification_threshold},
        {"targets",{{"mae_max",target_mae},{"classification_agreement_min",target_agreement},{"all_selected_pairs_must_be_finite",true},{"empty_selection_passes",false}}},
        {"gpu",{{"name",device.name},{"driver",device.driver},{"api",api_version_string(device.api_version)},{"shader_float64",device.shader_float64}}},
        {"distance_timing",timing_json(result.distances)},{"reference_timing",timing_json(result.reference)},
        {"retry_schedule_source",testcase.retry ? "manifest" : "defaults"},{"effective_directions",schedule},
        {"max_retries",retry.max_retries},{"barycentric_epsilon",retry.barycentric_epsilon},
        {"timing_scope","single correctness run; not a warm performance benchmark"},
        {"method_order",testcase.comparison},{"passed",result.passed}};
#ifdef NDEBUG
    summary["build"]="Release";
#else
    summary["build"]="Debug";
#endif
    summary["batch_limits"]={{"brute_force_queries",BruteForceOptions{}.query_batch},{"brute_force_faces",BruteForceOptions{}.face_batch},
        {"distance_queries",64},{"distance_faces",1024},{"ray_queries_requested",PaperOptions{}.query_batch},{"ray_edges",PaperOptions{}.edge_batch},
        {"ray_candidate_cap",65536},{"robust_patch_capacity",64},{"cone_pairs_per_dispatch",262144},{"ray_candidate_work_budget",67108864},
        {"patch_work_budget",16777216},{"readback_queries",PaperOptions{}.readback_batch},
        {"dispatches_per_submit",PaperOptions{}.dispatches_per_submit}};
    summary["methods"]=Json::array();
    for (const auto& m:result.methods) summary["methods"].push_back({{"method",m.method},{"raw",metric_json(m.raw)},
        {"distance_filtered",metric_json(m.filtered)},{"work_all_queries",counters_json(m.all_work)},
        {"work_eligible_queries",counters_json(m.eligible_work)},{"timing",timing_json(m.field)},
        {"separate_setup_wall_ms",m.setup_ms},{"gpu_phases_ms",m.gpu_phases}});
    if (result.expected_raw) summary["reference_vs_saved_expected"]={{"raw",metric_json(*result.expected_raw)},
        {"distance_filtered",metric_json(*result.expected_filtered)}};
    auto summary_path=path; summary_path+=".summary.json";
    std::ofstream report(summary_path);
    if (!report) throw std::runtime_error("Cannot create evaluation JSON: "+path_text(summary_path));
    report<<summary.dump(2)<<'\n'; report.close();
    if (!report) throw std::runtime_error("Failed writing evaluation summary JSON.");
}
}

EvaluationResult evaluate_case(const VulkanContext& context,const TestCase& testcase,const Mesh& mesh,
    std::span<const ExpectedSample> expected,const std::filesystem::path& shaders,const EvaluationOptions& options,std::ostream& output) {
    if (!context.device_info().shader_float64) throw std::runtime_error("Accuracy evaluation requires Vulkan FP64 distance and reference support.");
    if (!std::isfinite(testcase.surface_exclusion_distance) || testcase.surface_exclusion_distance<0 ||
        !std::isfinite(testcase.classification_threshold) || (!options.slice && options.resolution))
        throw std::runtime_error("Invalid evaluation thresholds or resolution without --slice.");
    for (const auto& name:testcase.comparison) if (name!="brute_force" && name!="paper_robust" && name!="ray_retry")
        throw std::runtime_error("Evaluation requires the manifest's research method pair.");
    if (testcase.comparison[0]==testcase.comparison[1]) throw std::runtime_error("Evaluation methods must be distinct.");
    const auto checkpoint=[&] { if (options.keep_going && !options.keep_going()) throw BruteForceCancelled(); };
    checkpoint(); EvaluationResult result;
    if (options.slice) {
        auto slice=testcase.slice; if (options.resolution) slice.resolution=*options.resolution;
        result.resolution=slice.resolution;
        const auto count=std::uint64_t{slice.resolution[0]}*slice.resolution[1];
        VkPhysicalDeviceProperties properties{}; vkGetPhysicalDeviceProperties(context.physical_device(),&properties);
        if (!count || count>UINT32_MAX || (count+80)*16>properties.limits.maxStorageBufferRange)
            throw std::runtime_error("Evaluation slice exceeds storage limits; reduce --resolution.");
        result.queries.reserve(static_cast<std::size_t>(count));
        for (std::uint32_t row=0;row<slice.resolution[1];++row) {
            if (row%16==0) checkpoint();
            for (std::uint32_t column=0;column<slice.resolution[0];++column)
                result.queries.push_back(fp32_coordinates(slice_point(slice,column,row)));
        }
    } else {
        if (expected.empty()) throw std::runtime_error("No evaluation samples; use --slice, optionally with --resolution W H.");
        for (const auto& sample:expected) {
            result.queries.push_back(fp32_coordinates(sample.position)); result.expected.push_back(sample.winding);
            if (result.queries.size()%1024==0) checkpoint();
        }
    }
    output<<std::setprecision(10)<<"\nAccuracy evaluation: "<<testcase.comparison[0]<<" vs "<<testcase.comparison[1]
        <<"; "<<result.queries.size()<<" identical effective FP32 queries.\n"
        <<"Distance-only exclusion: distance <= "<<testcase.surface_exclusion_distance<<" world units; classification: w > "
        <<testcase.classification_threshold<<". Mask computed before winding.\n";
    DistanceOptions distance; distance.exclusion_distance=testcase.surface_exclusion_distance; distance.keep_going=options.keep_going;
    result.distances=surface_distances(context,mesh,result.queries,shaders/"surface_distance.comp.spv",distance);
    const auto& mask=result.distances.samples;
    const auto excluded=std::count_if(mask.begin(),mask.end(),[](const auto& s){ return s.excluded!=0; });
    output<<"Shared mask: "<<excluded<<" excluded, "<<mask.size()-static_cast<std::size_t>(excluded)<<" eligible.\n";
    BruteForceOptions reference; reference.precision=Precision::fp64; reference.keep_going=options.keep_going;
    result.reference=brute_force(context,mesh,result.queries,shaders/"brute_force_fp64.comp.spv",reference);
    if (!result.expected.empty()) {
        result.expected_raw=accuracy_metrics(result.reference.values,result.expected,mask,false,testcase.classification_threshold);
        result.expected_filtered=accuracy_metrics(result.reference.values,result.expected,mask,true,testcase.classification_threshold);
        output<<"Vulkan FP64 versus saved expected values:\n";
        print_metrics(output,"Raw",*result.expected_raw); print_metrics(output,"Distance filtered",*result.expected_filtered);
    }
    result.passed=!result.expected_filtered || result.expected_filtered->passed;
    for (std::size_t i=0;i<2;++i) {
        checkpoint(); auto& m=result.methods[i]; m.method=testcase.comparison[i];
        if (m.method=="brute_force") {
            auto settings=reference; settings.precision=Precision::fp32;
            m.field=brute_force(context,mesh,result.queries,shaders/"brute_force_fp32.comp.spv",settings);
        } else if (m.method=="paper_robust") {
            PaperRobustEvaluator evaluator(context,mesh,shaders/"paper_robust.comp.spv");
            RobustOptions settings; settings.direction=testcase.ray_direction; settings.keep_going=options.keep_going;
            if (testcase.retry) settings.barycentric_epsilon=static_cast<float>(testcase.retry->barycentric_epsilon);
            auto values=evaluator.evaluate(result.queries,settings);
            m.setup_ms=evaluator.statistics().setup_ms; m.field=std::move(values.field); m.robust=std::move(values.diagnostics);
            m.gpu_phases={{"rays",values.ray_ms},{"boundary",values.boundary_ms},{"correction",values.correction_ms},{"fallback",values.fallback_ms}};
        } else {
            RayRetryEvaluator evaluator(context,mesh,shaders/"ray_retry.comp.spv");
            auto settings=retry_options(testcase); settings.keep_going=options.keep_going;
            auto values=evaluator.evaluate(result.queries,settings);
            m.setup_ms=evaluator.statistics().setup_ms; m.field=std::move(values.field); m.retry=std::move(values.diagnostics);
            m.gpu_phases={{"traces_guards",values.trace_ms},{"cones",values.cone_ms},{"decisions",values.decision_ms},{"fallback",values.fallback_ms}};
        }
        m.raw=accuracy_metrics(m.field.values,result.reference.values,mask,false,testcase.classification_threshold);
        m.filtered=accuracy_metrics(m.field.values,result.reference.values,mask,true,testcase.classification_threshold);
        m.all_work=work_counters(m.field.values,mask,false,m.robust,m.retry);
        m.eligible_work=work_counters(m.field.values,mask,true,m.robust,m.retry);
        result.passed=result.passed && m.filtered.passed;
        output<<m.method<<":\n"; print_metrics(output,"Raw",m.raw); print_metrics(output,"Distance filtered",m.filtered);
        const auto& c=m.all_work;
        output<<"  All-query work: "<<c.patch_queries<<" patches, "<<c.retried_queries<<" retried queries, "<<c.extra_retry_rays
            <<" extra rays, "<<c.fallback_queries<<" direct fallbacks, "<<c.invalid_values<<" invalid values.\n";
    }
    if (options.output) {
        export_result(context,testcase,mesh,options,result);
        output<<"Evaluation CSV: "<<path_text(*options.output)<<"\nSummary JSON: "<<path_text(*options.output)<<".summary.json\n";
    }
    output<<"Accuracy evaluation "<<(result.passed ? "PASSED" : "FAILED")<<". This is not a warm speed or memory benchmark.\n";
    return result;
}
} // namespace winding
