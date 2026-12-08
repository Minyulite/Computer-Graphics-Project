#include "evaluation/metrics.hpp"
#include <cmath>
#include <iostream>
#include <limits>

namespace {
void require(bool condition,const char* message) { if (!condition) throw std::runtime_error(message); }
}
int main() {
    try {
        using namespace winding;
        const auto nan=std::numeric_limits<double>::quiet_NaN();
        std::vector<double> values{nan,1,0},reference{nan,1,0};
        std::vector<DistanceSample> mask{{0,1,0},{1,0,0},{2,0,0}};
        const auto raw=accuracy_metrics(values,reference,mask,false,.5);
        const auto filtered=accuracy_metrics(values,reference,mask,true,.5);
        require(!raw.passed && raw.selected==3 && raw.finite_pairs==2 && raw.agreements==2 && raw.nonfinite_values==1 &&
            raw.nonfinite_reference==1 && std::abs(*raw.agreement-2./3)<1e-15,"Raw invalid pairs were hidden.");
        require(filtered.passed && filtered.selected==2 && filtered.excluded==1 && *filtered.mae==0,"Distance-only exclusion failed.");
        values[1]=nan;
        require(!accuracy_metrics(values,reference,mask,true,.5).passed,"Invalid eligible query passed.");
        values={.5,.500001,0}; reference=values;
        auto m=accuracy_metrics(values,reference,mask,false,.5);
        require(m.passed && m.agreements==3,"Threshold ties do not follow strict greater-than.");
        reference[0]=.500001;
        require(!accuracy_metrics(values,reference,mask,false,.5).passed,"Classification failure was ignored.");
        for (auto& s:mask) s.excluded=1;
        m=accuracy_metrics(values,reference,mask,true,.5);
        require(!m.passed && !m.mae && !m.max_error && !m.agreement && m.selected==0,"Empty eligible set passed or has defined metrics.");
        values.assign(10000,0); reference=values; mask.assign(10000,DistanceSample{1,0,0});
        values[0]=1; m=accuracy_metrics(values,reference,mask,true,.5);
        require(m.passed && *m.mae==1e-4 && *m.agreement==.9999,"Inclusive accuracy targets are incorrect.");
        values[1]=1; require(!accuracy_metrics(values,reference,mask,true,.5).passed,"Below-target classification passed.");
        values={1e308}; reference={-1e308}; mask={{1,0,0}};
        m=accuracy_metrics(values,reference,mask,true,.5);
        require(!m.passed && m.nonfinite_errors==1 && !m.mae,"Overflowed error was accepted.");
        bool rejected=false;
        try { (void)accuracy_metrics(values,reference,{},true,.5); } catch (const std::runtime_error&) { rejected=true; }
        require(rejected,"Mismatched masks accepted.");

        values={nan,1,0}; mask={{0,1,0},{1,0,0},{2,0,0}};
        std::vector<RobustSample> robust(3); robust[0].flags=64; robust[0].fallback_faces=20;
        robust[1].flags=8|32; robust[1].patch_faces=6;
        auto work=work_counters(values,mask,false,robust);
        require(work.queries==3 && work.fallback_queries==1 && work.fallback_faces==20 && work.invalid_values==1 &&
            work.patch_queries==1 && work.patch_faces==6 && work.max_patch_faces==6 && !work.main_rays,"Raw patch counters are wrong.");
        work=work_counters(values,mask,true,robust);
        require(work.queries==2 && work.fallback_queries==0 && work.patch_queries==1 && work.invalid_values==0,"Filtered work uses a different mask.");
        std::vector<RetrySample> retry(3);
        retry[0].attempts=1; retry[0].flags=64; retry[0].fallback_faces=20;
        retry[1].attempts=2; retry[1].flags=8|32|1024; retry[1].total_candidates=3;
        retry[2].attempts=3; retry[2].flags=8|64|128|1024; retry[2].fallback_faces=20; retry[2].total_candidates=6;
        work=work_counters(values,mask,false,{},retry);
        require(work.retried_queries==2 && work.accepted_retry_queries==1 && work.extra_retry_rays==3 && work.main_rays==6 &&
            work.counted_candidates==9 && work.fallback_queries==2 && work.exhausted_queries==1 && work.max_attempts==3,"Retry counters mix path meanings.");
        work=work_counters(values,mask,true,{},retry);
        require(work.main_rays==5 && work.queries==2 && work.fallback_faces==20,"Eligible retry totals are wrong.");
        std::cout<<"Distance-mask denominators, invalid/empty failures, inclusive targets, threshold ties and method work counters passed.\n";
        return 0;
    } catch (const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
