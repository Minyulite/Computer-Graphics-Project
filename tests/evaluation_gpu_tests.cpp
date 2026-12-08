#include "evaluation/evaluate.hpp"
#include <nlohmann/json.hpp>
#include <fstream>
#include <iostream>
#include <sstream>

namespace {
void require(bool condition,const char* message) { if (!condition) throw std::runtime_error(message); }
}
int main(int argc,char** argv) {
    winding::ValidationMessages messages;
    try {
        if (argc!=3) throw std::runtime_error("Pass shader and export directories.");
        {
            winding::VulkanContext context({},messages);
            winding::Mesh tetra{{{0,0,0},{1,0,0},{0,1,0},{0,0,1}},{{0,2,1},{0,1,3},{0,3,2},{1,2,3}}};
            winding::TestCase testcase; testcase.id="evaluation-fixture";
            testcase.comparison={"paper_robust","ray_retry"}; testcase.ray_direction={0,0,1};
            testcase.surface_exclusion_distance=.01;
            std::vector<winding::ExpectedSample> expected{{{.125,.125,.125},1},{{2,2,2},0},{{.25,.25,0},1}};
            winding::EvaluationOptions options; options.output=std::filesystem::path(argv[2])/"surface.csv";
            std::ostringstream output;
            auto r=winding::evaluate_case(context,testcase,tetra,expected,argv[1],options,output);
            require(r.passed && r.distances.samples[2].excluded==1 && r.expected_filtered->passed && !r.expected_raw->passed,
                "Surface reference invalidity was concealed or filtered evaluation failed.");
            for (const auto& m:r.methods)
                require(!m.raw.passed && m.filtered.passed && m.filtered.selected==2 && m.all_work.invalid_values==1 &&
                    m.eligible_work.invalid_values==0,"Methods do not share mask/raw-invalid semantics.");
            auto report_path=*options.output; report_path+=".summary.json";
            std::ifstream file(report_path); nlohmann::json report; file>>report;
            require(report.at("passed")==true && report.at("queries")==3 && report.at("eligible")==2 &&
                report.at("excluded")==1 && report.at("methods").size()==2,"Exported evaluation summary counts are wrong.");
            std::ifstream csv(*options.output); std::string line; unsigned lines=0;
            while (std::getline(csv,line)) ++lines;
            require(lines==4,"Excluded rows were removed from the CSV.");
            // An empty eligible set must still export a failed report, with
            // null metrics rather than fabricated perfect agreement.
            testcase.surface_exclusion_distance=100; options.output=std::filesystem::path(argv[2])/"empty.csv";
            r=winding::evaluate_case(context,testcase,tetra,expected,argv[1],options,output);
            require(!r.passed && r.methods[0].filtered.selected==0 && !r.methods[0].filtered.mae,"Empty eligible set passed.");
            report_path=*options.output; report_path+=".summary.json"; file.close(); file.open(report_path); file>>report;
            require(report.at("passed")==false && report.at("methods")[0].at("distance_filtered").at("classification_agreement").is_null(),
                "Undefined empty metrics were not exported as null.");
            testcase.surface_exclusion_distance=.01; expected[0].winding=0;
            options.output=std::filesystem::path(argv[2])/"bad-expected.csv";
            r=winding::evaluate_case(context,testcase,tetra,expected,argv[1],options,output);
            require(!r.passed && !r.expected_filtered->passed && r.methods[0].filtered.passed,
                "Disagreement with saved expected values did not fail evaluation.");
        }
        require(messages.errors.load()==0 && messages.warnings.load()==0,"Vulkan evaluation validation messages occurred.");
        std::cout<<"Shared mask, raw/filtered invalids, saved reference gate, CSV retention, failure reports and JSON nulls passed.\n";
        return 0;
    } catch (const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
