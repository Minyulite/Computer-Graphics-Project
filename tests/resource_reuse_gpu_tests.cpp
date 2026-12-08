#include "algorithms/paper_robust/paper_robust.hpp"
#include "algorithms/ray_retry/ray_retry.hpp"
#include "vulkan/dispatch_batch.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <iostream>
#include <stdexcept>

namespace {
using namespace winding;
void require(bool ok,const char* why) { if (!ok) throw std::runtime_error(why); }
void same(const BruteForceResult& a,const BruteForceResult& b) {
    require(a.values.size()==b.values.size() && a.dispatches==b.dispatches,"Batching skipped work.");
    for (std::size_t i=0;i<a.values.size();++i)
        require(a.values[i]==b.values[i] || (std::isnan(a.values[i]) && std::isnan(b.values[i])),"Submission grouping changed a winding value.");
}
template<class Result> const BruteForceResult& field(const Result& r) {
    if constexpr (requires { r.field; }) return r.field; else return r;
}
template<class Evaluator,class Options> void exercise(const VulkanContext& context,Evaluator& evaluator,Options options,const std::vector<Vec3>& queries) {
    options.dispatches_per_submit=1; const auto serial=evaluator.evaluate(queries,options);
    options.dispatches_per_submit=64; const auto before=context.memory().snapshot();
    const auto grouped=evaluator.evaluate(queries,options);
    same(field(serial),field(grouped));
    require(field(grouped).workspace_reused && context.memory().snapshot().allocations==before.allocations,"A warm evaluation allocated new VkDeviceMemory.");
    require(field(grouped).submissions<field(serial).submissions,"Grouping did not reduce submissions.");
    if constexpr (requires { serial.diagnostics; })
        require(serial.diagnostics.size()==grouped.diagnostics.size() && std::memcmp(serial.diagnostics.data(),grouped.diagnostics.data(),serial.diagnostics.size()*sizeof(serial.diagnostics[0]))==0,
            "Submission grouping changed diagnostics.");
    for (auto limit:{1U,64U}) {
        options.dispatches_per_submit=limit; unsigned pumps=0; options.keep_going=[&] { return ++pumps<6; };
        bool cancelled=false;
        try { (void)evaluator.evaluate(queries,options); } catch (const BruteForceCancelled&) { cancelled=true; }
        require(cancelled,"Cancellation was not observed."); options.keep_going={};
        same(field(serial),field(evaluator.evaluate(queries,options)));
        require(context.memory().snapshot().allocations==before.allocations,"Cancellation lost the cached workspace.");
    }
    if constexpr(requires { grouped.fallback_ms; }) {
        std::vector<Vec3> tails;
        for (unsigned i=0;i<4097;++i) tails.push_back(queries[i%queries.size()]);
        options.query_batch=873; options.readback_batch=2049;
        const auto large=evaluator.evaluate(tails,options);
        options.readback_batch=127;
        const auto small=evaluator.evaluate(tails,options);
        require(large.field.values.size()==tails.size() && large.diagnostics.size()==small.diagnostics.size() &&
            std::memcmp(large.diagnostics.data(),small.diagnostics.data(),tails.size()*sizeof(large.diagnostics[0]))==0,
            "Partial dispatches overlapped or readback grouping changed corrected diagnostics.");
    }
}
template<class Call> bool throws(Call call) { try { call(); } catch (const std::runtime_error&) { return true; } return false; }
// DispatchBatch in isolation: limits, phase validation, the worst-case
// timestamp count (every record changes phase), interval bookkeeping and reuse
// of the Submission after a batch is abandoned by cancellation.
void dispatch_batch(const VulkanContext& context) {
    Submission submission(context,258); // QueryWorkspace's capacity.
    require(throws([&] { DispatchBatch b(submission,0); }) && throws([&] { DispatchBatch b(submission,257); }),"Invalid dispatch limits were accepted.");
    const auto barrier=[](VkCommandBuffer cmd) {
        memory_barrier(cmd,VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_WRITE_BIT,VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,VK_ACCESS_2_SHADER_READ_BIT);
    };
    const auto start=submission.count();
    {
        DispatchBatch batch(submission,256);
        require(throws([&] { batch.record(8,barrier); }),"An invalid GPU phase was accepted.");
        for (unsigned i=0;i<257;++i) batch.record(i%2,barrier,i%3!=0);
        batch.flush(); batch.flush(); // The second flush has nothing to submit.
        require(batch.submissions==2 && submission.count()-start==2,"257 alternating records at limit 256 must use exactly two submissions.");
        require(batch.dispatches==171,"Dispatch counting ignored the dispatch flag.");
        const double phases=batch.phase_ms[0]+batch.phase_ms[1];
        require(std::isfinite(batch.compute_ms) && batch.compute_ms>=0 && std::abs(phases-batch.compute_ms)<=1e-9*std::max(1.0,batch.compute_ms),
            "Phase intervals do not sum to the submitted GPU time.");
        for (unsigned p=2;p<batch.phase_ms.size();++p) require(batch.phase_ms[p]==0,"Time was attributed to an unused phase.");
    }
    { DispatchBatch abandoned(submission,64); abandoned.record(0,barrier); abandoned.record(1,barrier); } // Cancelled before submission.
    require(submission.count()-start==2,"An abandoned batch was submitted.");
    DispatchBatch after(submission,64); after.record(3,barrier); after.flush();
    require(after.submissions==1 && after.phase_ms[3]==after.compute_ms,"Submission was not reusable after an abandoned batch.");
}
}
int main(int argc,char** argv) {
    winding::ValidationMessages messages;
    try {
        if (argc!=2) throw std::runtime_error("Pass shader directory.");
        {
            ContextOptions setup; setup.validation=true; VulkanContext context(setup,messages);
            const std::filesystem::path shaders(argv[1]);
            dispatch_batch(context);
            Mesh mesh{{{-1,-1,1},{1,-1,1},{1,1,1},{-1,1,1}},{{0,1,2},{0,2,3}}};
            std::vector<Vec3> queries;
            for (unsigned i=0;i<130;++i) queries.push_back(i%3==0 ? Vec3{0,0,0} : i%3==1 ? Vec3{.25,-.2,0} : Vec3{-1,-1,1});
            {
                BruteForceEvaluator eval(context,mesh,shaders/"brute_force_fp32.comp.spv");
                BruteForceOptions o; o.query_batch=16; o.face_batch=1; exercise(context,eval,o,queries);
            }
            require(!context.memory().snapshot().live,"Brute force retained allocations.");
            {
                PaperEvaluator eval(context,mesh,shaders/"paper_base.comp.spv");
                PaperOptions o; o.direction={0,0,1}; o.query_batch=16; o.edge_batch=1; exercise(context,eval,o,queries);
            }
            require(!context.memory().snapshot().live,"Paper base retained allocations.");
            {
                PaperRobustEvaluator eval(context,mesh,shaders/"paper_robust.comp.spv");
                RobustOptions o; o.direction={0,0,1}; o.query_batch=16; o.edge_batch=1; exercise(context,eval,o,queries);
            }
            require(!context.memory().snapshot().live,"Paper correction retained allocations.");
            {
                RayRetryEvaluator eval(context,mesh,shaders/"ray_retry.comp.spv");
                RetryOptions o; o.direction={0,0,1}; o.query_batch=16; o.edge_batch=1; exercise(context,eval,o,queries);
            }
            const auto m=context.memory().snapshot(); require(!m.live && m.allocations==m.frees,"Retry retained allocations.");
        }
        require(!messages.errors && !messages.warnings,"Vulkan validation failed.");
        std::cout<<"DispatchBatch limits, phases, timestamp capacity and abandoned-batch reuse passed. Four cached methods preserve values/diagnostics with fewer submissions; no warm allocations, cancellation recovery and complete teardown passed.\n";
    } catch (const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
