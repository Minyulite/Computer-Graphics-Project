#include "app/comparison_run.hpp"
#include "app/slice_motion.hpp"
#include "visualization/comparison_view.hpp"
#include "visualization/heatmap_window.hpp"
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>

namespace winding {
namespace {
WindingMethod method(const std::string& name) {
    if (name=="brute_force") return WindingMethod::brute_force;
    if (name=="paper_robust") return WindingMethod::paper_robust;
    if (name=="ray_retry") return WindingMethod::ray_retry;
    if (name=="paper_base") return WindingMethod::paper_base;
    throw std::runtime_error("Unknown comparison viewer method.");
}
std::uint32_t label(WindingMethod m) { return m==WindingMethod::brute_force ? 0 : m==WindingMethod::paper_robust ? 1 : m==WindingMethod::ray_retry ? 2 : 3; }
struct Evaluators {
    std::unique_ptr<BruteForceEvaluator> brute;
    std::unique_ptr<PaperEvaluator> base;
    std::unique_ptr<PaperRobustEvaluator> robust;
    std::unique_ptr<RayRetryEvaluator> retry;
};
double difference(double a,double b) {
    return std::isfinite(a) && std::isfinite(b) ? std::abs(a-b) : std::numeric_limits<double>::quiet_NaN();
}
std::uint32_t flags(const WindingRunResult& r,std::size_t i) {
    return !r.robust_diagnostics.empty() ? r.robust_diagnostics[i].flags : !r.retry_diagnostics.empty() ? r.retry_diagnostics[i].flags :
        !r.paper_diagnostics.empty() ? r.paper_diagnostics[i].flags : 0;
}
}
void run_comparison_viewer(ContextOptions options,ValidationMessages& messages,const TestCase& testcase,const Mesh& mesh,
    const std::filesystem::path& shaders,const WindingRunOptions& calculation,const GradientOptions& window,bool slider_test,float error_max,
    const std::optional<std::array<std::string,2>>& selected_methods) {
    const auto names=selected_methods.value_or(testcase.comparison);
    const std::array<WindingMethod,2> methods{method(names[0]),method(names[1])};
    if (methods[0]==methods[1]) throw std::runtime_error("Comparison viewer requires distinct methods.");
    const auto motion=slice_motion(testcase.slice,mesh);
    InteractiveHeatmap live; live.minimum=motion.minimum; live.maximum=motion.maximum; live.exercise_slider=slider_test;
    auto& initial=live.initial;
    initial.geometry=comparison_geometry(mesh,testcase.slice); initial.methods={label(methods[0]),label(methods[1])};
    initial.error_max=error_max; initial.resolution=calculation.resolution.value_or(testcase.slice.resolution);
    initial.physical_extent=testcase.slice.extent;
    const auto count=std::uint64_t{initial.resolution[0]}*initial.resolution[1];
    if (!count || count>2073600) throw std::runtime_error("Comparison preview supports at most 1920 x 1080 queries.");
    initial.values.assign(std::size_t(count)*3,std::numeric_limits<float>::quiet_NaN());
    validate_heatmap(initial);
    std::weak_ptr<Evaluators> cache;
    live.prepare_resources=[&](const VulkanContext& context)->std::shared_ptr<void> {
        auto owner=std::make_shared<Evaluators>();
        for (auto m:methods) {
            if (m==WindingMethod::brute_force) owner->brute=std::make_unique<BruteForceEvaluator>(context,mesh,shaders/"brute_force_fp32.comp.spv");
            if (m==WindingMethod::paper_base) owner->base=std::make_unique<PaperEvaluator>(context,mesh,shaders/"paper_base.comp.spv");
            if (m==WindingMethod::paper_robust) owner->robust=std::make_unique<PaperRobustEvaluator>(context,mesh,shaders/"paper_robust.comp.spv");
            if (m==WindingMethod::ray_retry) owner->retry=std::make_unique<RayRetryEvaluator>(context,mesh,shaders/"ray_retry.comp.spv");
        }
        cache=owner; return owner;
    };
    std::optional<std::array<WindingRunResult,2>> candidate,displayed;
    live.evaluate=[&](const VulkanContext& context,double offset,const std::function<bool()>& pump) {
        auto owner=cache.lock();
        if (!owner) { owner=std::make_shared<Evaluators>(); cache=owner; }
        auto moved=testcase; moved.slice=translated_slice(testcase.slice,motion.normal,offset);
        std::array<WindingRunResult,2> fields;
        for (unsigned i=0;i<2;++i) {
            if (!pump()) throw BruteForceCancelled();
            auto run=calculation; run.method=methods[i]; run.slice=true; run.precision=Precision::fp32;
            run.compare_fp64=false; run.output.reset(); run.quiet=true; run.keep_going=pump;
            if (run.method==WindingMethod::brute_force) {
                if (!owner->brute) owner->brute=std::make_unique<BruteForceEvaluator>(context,mesh,shaders/"brute_force_fp32.comp.spv");
                run.brute_evaluator=owner->brute.get();
            }
            if (run.method==WindingMethod::paper_base) {
                if (!owner->base) owner->base=std::make_unique<PaperEvaluator>(context,mesh,shaders/"paper_base.comp.spv");
                run.paper_evaluator=owner->base.get();
            }
            if (run.method==WindingMethod::paper_robust) {
                if (!owner->robust) owner->robust=std::make_unique<PaperRobustEvaluator>(context,mesh,shaders/"paper_robust.comp.spv");
                run.robust_evaluator=owner->robust.get();
            }
            if (run.method==WindingMethod::ray_retry) {
                if (!owner->retry) owner->retry=std::make_unique<RayRetryEvaluator>(context,mesh,shaders/"ray_retry.comp.spv");
                run.retry_evaluator=owner->retry.get();
            }
            fields[i]=run_winding(context,moved,mesh,{},shaders,run,std::cout);
        }
        if (fields[0].queries!=fields[1].queries) throw std::runtime_error("Comparison methods evaluated different query positions.");
        HeatmapData data; data.geometry=initial.geometry; data.methods=initial.methods; data.error_max=initial.error_max;
        data.resolution=initial.resolution; data.physical_extent=initial.physical_extent;
        data.displayed_offset=offset; data.resource_owner=std::move(owner);
        data.values.reserve(std::size_t(count)*3);
        for (const auto& field:fields) for (double w:field.primary.values) data.values.push_back(float(w));
        for (std::size_t i=0;i<count;++i) data.values.push_back(float(difference(fields[0].primary.values[i],fields[1].primary.values[i])));
        candidate=std::move(fields); return data;
    };
    live.on_display=[&](double offset) {
        displayed=std::move(candidate); candidate.reset();
        std::cout<<"Comparison slice offset "<<offset<<": "<<count<<" shared queries; "<<names[0]<<" / "
            <<names[1]<<" GPU winding "<<(*displayed)[0].primary.compute_ms<<" / "<<(*displayed)[1].primary.compute_ms<<" ms.\n";
    };
    std::cout<<"\nComparison viewer: "<<names[0]<<" vs "<<names[1]<<(selected_methods ? " (viewer override)" : " (manifest)")
        <<"; raw absolute difference |A-B|, scale [0, "<<error_max<<"].\n"
        <<"Drag within MESH to orbit, wheel to zoom, C resets the camera. Bottom slider/arrows move the slice; R/Home resets it.\n"
        <<"The plane and all fields show the same completed slice; the slider thumb shows the requested slice.\n"
        <<"Blue = front-facing mesh, orange = back-facing; green = translucent plane; magenta = invalid field/difference.\n"
        <<"Use --evaluate separately for the FP64 reference and distance-filtered accuracy gates.\n";
    (void)run_interactive_heatmap_window(std::move(options),messages,shaders/"comparison.comp.spv",window,live);
    if (calculation.output && displayed) {
        if (calculation.output->has_parent_path()) std::filesystem::create_directories(calculation.output->parent_path());
        std::ofstream csv(*calculation.output);
        if (!csv) throw std::runtime_error("Cannot create comparison CSV.");
        csv<<std::setprecision(17)<<"query_index,x,y,z,"<<names[0]<<"_w,"<<names[1]<<"_w,abs_difference,"
            <<names[0]<<"_flags,"<<names[1]<<"_flags\n";
        const auto& a=(*displayed)[0]; const auto& b=(*displayed)[1];
        for (std::size_t i=0;i<a.queries.size();++i) {
            const auto& q=a.queries[i]; const auto x=a.primary.values[i],y=b.primary.values[i];
            csv<<i<<','<<q[0]<<','<<q[1]<<','<<q[2]<<','<<x<<','<<y<<','<<difference(x,y)<<','<<flags(a,i)<<','<<flags(b,i)<<'\n';
        }
        csv.close(); if (!csv) throw std::runtime_error("Failed writing comparison CSV.");
        std::cout<<"Last completed comparison slice saved to "<<calculation.output->string()<<'\n';
    }
}
} // namespace winding
