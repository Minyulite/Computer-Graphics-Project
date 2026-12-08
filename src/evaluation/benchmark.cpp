#include "evaluation/benchmark.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <numeric>
#include <sstream>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace winding {
namespace {
using Json=nlohmann::json;
double elapsed(std::chrono::steady_clock::time_point start) { return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count(); }
std::optional<double> cpu_clock() {
#ifdef _WIN32
    FILETIME created,exited,kernel,user;
    if (!GetProcessTimes(GetCurrentProcess(),&created,&exited,&kernel,&user)) return {};
    const auto ticks=[](FILETIME t) { return (std::uint64_t(t.dwHighDateTime)<<32)|t.dwLowDateTime; };
    return double(ticks(kernel)+ticks(user))*.0001;
#else
    const auto t=std::clock(); if (t==std::clock_t(-1)) return {};
    return double(t)*1000/CLOCKS_PER_SEC;
#endif
}
Json distribution(std::vector<double> x) {
    if (x.empty()) return nullptr;
    std::sort(x.begin(),x.end());
    return {{"min",x.front()},{"median",x.size()%2 ? x[x.size()/2] : (x[x.size()/2-1]+x[x.size()/2])*.5},
        {"mean",std::accumulate(x.begin(),x.end(),0.)/x.size()},{"p95",x[std::size_t(std::ceil(.95*x.size()))-1]},{"max",x.back()}};
}
std::string fingerprint(std::span<const double> values) {
    std::uint64_t h=14695981039346656037ULL;
    for (double value:values) { h^=std::isnan(value) ? 0x7ff8000000000000ULL : std::bit_cast<std::uint64_t>(value); h*=1099511628211ULL; }
    std::ostringstream text; text<<std::hex<<std::setw(16)<<std::setfill('0')<<h; return text.str();
}
Json memory_json(const MemorySnapshot& m) {
    return {{"live_bytes",m.live},{"peak_bytes",m.peak},{"device_local_live_bytes",m.device_live},{"device_local_peak_bytes",m.device_peak},
        {"peak_overhead_excluding_input_mesh_bytes",m.overhead_peak},{"device_local_peak_overhead_excluding_input_mesh_bytes",m.device_overhead_peak},
        {"live_by_kind_bytes",{{"working",m.by_kind[0]},{"input_mesh",m.by_kind[1]},{"acceleration",m.by_kind[2]},{"display",m.by_kind[3]}}},
        {"allocation_calls",m.allocations},{"free_calls",m.frees}};
}
Json counters_json(const WorkCounters& c) {
    return {{"queries",c.queries},{"warnings",c.warnings},{"invalid",c.invalid_values},{"patch_queries",c.patch_queries},{"patch_faces",c.patch_faces},
        {"retried_queries",c.retried_queries},{"extra_retry_rays",c.extra_retry_rays},{"accepted_retry_queries",c.accepted_retry_queries},
        {"exhausted_queries",c.exhausted_queries},{"fallback_queries",c.fallback_queries},{"fallback_faces",c.fallback_faces}};
}
struct Run { BruteForceResult field; WorkCounters work; std::map<std::string,double> phases; };
struct CachedMethod {
    std::string name;
    const TestCase& testcase;
    std::uint32_t submit_limit;
    std::unique_ptr<BruteForceEvaluator> brute;
    std::unique_ptr<PaperEvaluator> base;
    std::unique_ptr<PaperRobustEvaluator> robust;
    std::unique_ptr<RayRetryEvaluator> retry;
    double setup_ms=0;
    CachedMethod(const VulkanContext& context,const TestCase& tc,const Mesh& mesh,const std::filesystem::path& shaders,std::string id,std::uint32_t limit)
        :name(std::move(id)),testcase(tc),submit_limit(limit) {
        const auto start=std::chrono::steady_clock::now();
        if (name=="brute_force") brute=std::make_unique<BruteForceEvaluator>(context,mesh,shaders/"brute_force_fp32.comp.spv");
        else if (name=="paper_base") base=std::make_unique<PaperEvaluator>(context,mesh,shaders/"paper_base.comp.spv");
        else if (name=="paper_robust") robust=std::make_unique<PaperRobustEvaluator>(context,mesh,shaders/"paper_robust.comp.spv");
        else if (name=="ray_retry") retry=std::make_unique<RayRetryEvaluator>(context,mesh,shaders/"ray_retry.comp.spv");
        else throw std::runtime_error("Unknown benchmark method.");
        setup_ms=elapsed(start);
    }
    Run run(std::span<const Vec3> queries) {
        PaperOptions settings; settings.direction=testcase.ray_direction; settings.dispatches_per_submit=submit_limit;
        if (testcase.retry) settings.barycentric_epsilon=float(testcase.retry->barycentric_epsilon);
        Run result;
        if (brute) {
            BruteForceOptions o; o.dispatches_per_submit=submit_limit; result.field=brute->evaluate(queries,o);
            result.work=work_counters(result.field.values,{},false);
        } else if (base) {
            auto r=base->evaluate(queries,settings); result.field=std::move(r.field); result.work=work_counters(result.field.values,{},false);
            for (const auto& d:r.diagnostics) if (d.flags&31U) ++result.work.warnings;
        } else if (robust) {
            RobustOptions o; static_cast<PaperOptions&>(o)=settings;
            auto r=robust->evaluate(queries,o); result.field=std::move(r.field);
            result.work=work_counters(result.field.values,{},false,r.diagnostics);
            result.phases={{"rays",r.ray_ms},{"boundary",r.boundary_ms},{"correction",r.correction_ms},{"fallback",r.fallback_ms}};
        } else {
            RetryOptions o; static_cast<PaperOptions&>(o)=settings;
            if (testcase.retry) { o.max_retries=testcase.retry->max_retries; o.directions=testcase.retry->directions; }
            auto r=retry->evaluate(queries,o); result.field=std::move(r.field);
            result.work=work_counters(result.field.values,{},false,{},r.diagnostics);
            result.phases={{"traces_guards",r.trace_ms},{"cones",r.cone_ms},{"decisions",r.decision_ms},{"fallback",r.fallback_ms}};
        }
        return result;
    }
};
}
void benchmark_case(const VulkanContext& context,const TestCase& testcase,const Mesh& mesh,const std::filesystem::path& shaders,
    const BenchmarkOptions& options,std::ostream& output) {
    if (!options.resolution[0] || !options.resolution[1] || options.warmups>10 || !options.iterations || options.iterations>100 ||
        !options.dispatches_per_submit || options.dispatches_per_submit>256) throw std::runtime_error("Invalid benchmark settings.");
    const auto names=options.methods.value_or(testcase.comparison);
    if (names[0]==names[1]) throw std::runtime_error("Benchmark needs two distinct methods.");
    const auto count=std::uint64_t(options.resolution[0])*options.resolution[1];
    VkPhysicalDeviceProperties properties{}; vkGetPhysicalDeviceProperties(context.physical_device(),&properties);
    if (count>UINT32_MAX || (count+80)*32>properties.limits.maxStorageBufferRange)
        throw std::runtime_error("Benchmark resolution exceeds storage limits.");
    const auto generation_start=std::chrono::steady_clock::now();
    auto slice=testcase.slice; slice.resolution=options.resolution;
    std::vector<Vec3> queries; queries.reserve(std::size_t(count));
    for (std::uint32_t row=0;row<slice.resolution[1];++row) for (std::uint32_t column=0;column<slice.resolution[0];++column)
        queries.push_back(fp32_coordinates(slice_point(slice,column,row)));
    const auto generation_ms=elapsed(generation_start);
    const auto baseline=context.memory().snapshot();
    if (baseline.live) throw std::runtime_error("Benchmark requires an otherwise empty tracked-resource context.");
    std::array<std::unique_ptr<CachedMethod>,2> methods;
    for (unsigned i=0;i<2;++i) methods[i]=std::make_unique<CachedMethod>(context,testcase,mesh,shaders,names[i],options.dispatches_per_submit);
    Json report{{"schema_version",1},{"case_id",testcase.id},{"methods",Json::array()},{"queries",count},{"resolution",options.resolution},
        {"effective_input_precision","float32"},{"query_generation_wall_ms",generation_ms},{"warmups",options.warmups},{"iterations",options.iterations},
        {"manifest",testcase.manifest_path.generic_string()},{"mesh",testcase.mesh_path.generic_string()},
        {"slice",{{"origin",slice.origin},{"axis_u",slice.axis_u},{"axis_v",slice.axis_v},{"extent",slice.extent}}},{"ray_direction",testcase.ray_direction},
        {"order","alternating AB/BA after warmups"},{"validation",context.validation_enabled()},{"accuracy_gate_evaluated",false},
        {"gpu_compute_target_ms",16.6},{"memory_target_bytes",256000000},{"memory_scope","application-owned VkDeviceMemory; excludes driver-private and swapchain allocations"},
        {"gpu",{{"name",context.device_info().name},{"driver",context.device_info().driver},{"api",api_version_string(context.device_info().api_version)}}},
        {"batch_limits",{{"dispatches_per_submit",options.dispatches_per_submit},{"brute_queries",BruteForceOptions{}.query_batch},{"brute_faces",BruteForceOptions{}.face_batch},
            {"ray_queries_requested",PaperOptions{}.query_batch},{"readback_queries",PaperOptions{}.readback_batch},
            {"ray_edge_tile_max",PaperOptions{}.edge_batch},{"cone_pairs_per_dispatch",262144},{"ray_candidate_work_budget",67108864},{"patch_work_budget",16777216}}}};
#ifdef NDEBUG
    report["build"]="Release";
#else
    report["build"]="Debug";
#endif
    std::array<Json,2> samples{Json::array(),Json::array()};
    std::array<std::vector<double>,2> gpu,wall,cpu;
    std::array<std::string,2> first_hash;
    std::array<bool,2> identical{true,true};
    output<<"\nBenchmark: "<<names[0]<<" / "<<names[1]<<", "<<count<<" identical queries; warmups "<<options.warmups<<", iterations "<<options.iterations<<".\n"<<std::flush;
    for (std::uint32_t pass=0;pass<options.warmups+options.iterations;++pass) {
        const bool measured=pass>=options.warmups;
        const unsigned first=measured ? (pass-options.warmups)%2 : pass%2;
        for (unsigned j=0;j<2;++j) {
            const auto i=(first+j)%2; const auto before=context.memory().snapshot();
            const auto cpu_start=cpu_clock(); const auto start=std::chrono::steady_clock::now();
            auto r=methods[i]->run(queries); const auto run_ms=elapsed(start); const auto cpu_end=cpu_clock();
            if (!measured) continue;
            const auto hash=fingerprint(r.field.values);
            if (first_hash[i].empty()) first_hash[i]=hash; else if (first_hash[i]!=hash) identical[i]=false;
            Json item{{"iteration",pass-options.warmups},{"position_in_order",j},{"gpu_compute_ms",r.field.compute_ms},
                {"gpu_upload_ms",r.field.upload_ms},{"gpu_download_ms",r.field.download_ms},{"evaluation_wall_ms",r.field.wall_ms},
                {"run_wall_ms",run_ms},{"cpu_process_ms",nullptr},{"dispatches",r.field.dispatches},{"submissions",r.field.submissions},
                {"workspace_reused",r.field.workspace_reused},{"allocation_calls",context.memory().snapshot().allocations-before.allocations},
                {"fingerprint",hash},{"work",counters_json(r.work)},{"gpu_phases_ms",r.phases}};
            if (cpu_start && cpu_end) { const auto ms=*cpu_end-*cpu_start; item["cpu_process_ms"]=ms; cpu[i].push_back(ms); }
            gpu[i].push_back(r.field.compute_ms); wall[i].push_back(run_ms); samples[i].push_back(std::move(item));
            output<<"  "<<names[i]<<" run "<<pass-options.warmups+1<<": GPU "<<r.field.compute_ms<<" ms, wall "<<run_ms<<" ms, "<<r.field.submissions<<" submissions.\n"<<std::flush;
        }
    }
    report["paired_cache_memory"]=memory_json(context.memory().snapshot());
    std::array<double,2> setup{methods[0]->setup_ms,methods[1]->setup_ms};
    methods={};
    if (context.memory().snapshot().live!=baseline.live) throw std::runtime_error("Benchmark caches retained Vulkan allocations after teardown.");
    for (unsigned i=0;i<2;++i) {
        const auto memory_before=context.memory().snapshot(); context.memory().reset_peaks(); MemorySnapshot memory;
        { CachedMethod isolated(context,testcase,mesh,shaders,names[i],options.dispatches_per_submit); (void)isolated.run(queries); memory=context.memory().snapshot(); }
        const auto memory_after=context.memory().snapshot();
        if (memory_after.live!=baseline.live) throw std::runtime_error("Isolated memory profile retained Vulkan allocations.");
        memory.allocations=memory_after.allocations-memory_before.allocations; memory.frees=memory_after.frees-memory_before.frees;
        auto summary=distribution(gpu[i]);
        report["methods"].push_back({{"method",names[i]},{"setup_wall_ms",setup[i]},{"samples",samples[i]},
            {"gpu_compute_ms",summary},{"run_wall_ms",distribution(wall[i])},{"cpu_process_ms",distribution(cpu[i])},{"repeat_values_identical",identical[i]},
            {"isolated_memory",memory_json(memory)},{"all_profiled_allocations_released",true},{"tracked_device_overhead_target_met",memory.device_overhead_peak<=256000000},
            {"gpu_compute_target_met",summary.at("mean").get<double>()<=16.6}});
        output<<names[i]<<": mean GPU "<<summary.at("mean")<<" ms; tracked isolated device-local overhead "<<memory.device_overhead_peak<<" bytes.\n";
    }
    const auto a=report["methods"][0]["gpu_compute_ms"]["mean"].get<double>(),b=report["methods"][1]["gpu_compute_ms"]["mean"].get<double>();
    report["first_to_second_mean_gpu_ratio"]=b>0 ? Json(a/b) : Json(nullptr);
    report["paired_mean_gpu_compute_ms"]=a+b;
    if (options.output) {
        if (options.output->has_parent_path()) std::filesystem::create_directories(options.output->parent_path());
        std::ofstream file(*options.output); if (!file) throw std::runtime_error("Cannot create benchmark JSON.");
        file<<report.dump(2)<<'\n'; file.close(); if (!file) throw std::runtime_error("Failed writing benchmark JSON.");
        output<<"Benchmark JSON: "<<options.output->string()<<'\n';
    }
    output<<"Timing and tracked allocation targets are separate from accuracy. Use --evaluate for reference-based numerical gates.\n";
}
} // namespace winding
