#include "evaluation/benchmark.hpp"
#include <nlohmann/json.hpp>
#include <fstream>
#include <sstream>
#include <iostream>
#include <cmath>
#include <stdexcept>
void require(bool ok,const char* why) { if (!ok) throw std::runtime_error(why); }
int main(int argc,char** argv) {
    using namespace winding;
    ValidationMessages messages;
    try {
        if (argc!=3) throw std::runtime_error("Pass shaders and result directory.");
        {
            ContextOptions setup; setup.validation=true; VulkanContext context(setup,messages);
            Mesh mesh{{{1,0,0},{0,1,0},{0,0,1}},{{0,1,2}}};
            TestCase tc; tc.id="benchmark-regression"; tc.comparison={"brute_force","ray_retry"};
            tc.ray_direction={1,0,0}; tc.slice={{0,0,0},{1,0,0},{0,1,0},{2,2},{9,5}};
            BenchmarkOptions o; o.resolution={9,5}; o.iterations=3; o.output=std::filesystem::path(argv[2])/"benchmark.json";
            std::ostringstream log; benchmark_case(context,tc,mesh,argv[1],o,log);
            std::ifstream file(*o.output); const auto report=nlohmann::json::parse(file);
            require(report.at("queries")==45 && !report.at("accuracy_gate_evaluated").get<bool>(),"Benchmark query or accuracy metadata wrong.");
            for (unsigned method=0;method<2;++method) {
                const auto& m=report.at("methods").at(method); const auto& samples=m.at("samples");
                require(samples.size()==3 && m.at("repeat_values_identical").get<bool>(),"Benchmark omitted runs or changed values.");
                double sum=0;
                for (unsigned i=0;i<3;++i) {
                    const auto& s=samples[i]; sum+=s.at("gpu_compute_ms").get<double>();
                    require(s.at("iteration")==i && s.at("position_in_order")==((method+i)%2),"Benchmark did not alternate AB/BA.");
                    require(s.at("allocation_calls")==0 && s.at("workspace_reused").get<bool>(),"Warm benchmark allocated a workspace.");
                    require(s.at("work").at("queries")==45 && s.at("run_wall_ms").get<double>()>=0,"Missing work or time.");
                }
                require(std::abs(m.at("gpu_compute_ms").at("mean").get<double>()-sum/3)<1e-10,"Benchmark summary disagrees with samples.");
                const auto& memory=m.at("isolated_memory");
                require(memory.at("peak_bytes").get<std::uint64_t>()>0 && memory.at("allocation_calls")==memory.at("free_calls") &&
                    m.at("all_profiled_allocations_released").get<bool>(),"Isolated allocation pass was incomplete.");
            }
            require(!context.memory().snapshot().live,"Benchmark leaked allocations.");
        }
        require(!messages.errors && !messages.warnings,"Benchmark validation errors/warnings.");
        std::cout<<"Warm benchmark ordering, summaries, counters and isolated memory teardown passed.\n";
    } catch (const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
