#include "algorithms/paper_base/paper_base.hpp"
#include "app/testcase.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <numbers>
#include <stdexcept>

namespace {
using winding::Mesh;
using winding::Vec3;
void require(bool value,const char* message) {
    if (!value) throw std::runtime_error(message);
}
Vec3 add(const Vec3& a,const Vec3& b) { return {a[0]+b[0],a[1]+b[1],a[2]+b[2]}; }
Vec3 sub(const Vec3& a,const Vec3& b) { return {a[0]-b[0],a[1]-b[1],a[2]-b[2]}; }
Vec3 mul(const Vec3& a,double s) { return {a[0]*s,a[1]*s,a[2]*s}; }
double dot(const Vec3& a,const Vec3& b) { return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]; }
Vec3 cross(const Vec3& a,const Vec3& b) {
    return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};
}
Vec3 unit(const Vec3& a) { return mul(a,1/std::sqrt(dot(a,a))); }
Mesh effective(Mesh mesh) {
    for (auto& vertex : mesh.vertices) vertex=winding::fp32_coordinates(vertex);
    return mesh;
}
// Independent surface-triangle oracle, using double unnormalized determinants
// and std::atan2. It does not use the cone rearrangement under test.
double reference(const Mesh& mesh,const Vec3& input) {
    const auto q=winding::fp32_coordinates(input);
    double sum=0;
    for (const auto& f : mesh.triangles) {
        const auto a=sub(mesh.vertices[f[0]],q),b=sub(mesh.vertices[f[1]],q),c=sub(mesh.vertices[f[2]],q);
        const double la=std::sqrt(dot(a,a)),lb=std::sqrt(dot(b,b)),lc=std::sqrt(dot(c,c));
        sum+=2*std::atan2(dot(a,cross(b,c)),la*lb*lc+dot(a,b)*lc+dot(b,c)*la+dot(c,a)*lb);
    }
    return sum/(4*std::numbers::pi);
}
void matches(double value,double expected,double tolerance=3e-6) {
    if (!std::isfinite(value) || !std::isfinite(expected) || std::abs(value-expected)>tolerance)
        throw std::runtime_error("Cone precision regression: "+std::to_string(value)+" versus "+std::to_string(expected));
}
}

int main(int argc,char** argv) {
    winding::ValidationMessages messages;
    try {
        if (argc!=3) throw std::runtime_error("Pass paper-base shader and repository paths.");
        {
            winding::ContextOptions context_options; context_options.validation=true;
            winding::VulkanContext context(context_options,messages);
            const std::filesystem::path shader(argv[1]),root(argv[2]);
            // Very thin cone triangles with endpoints almost opposite the
            // apex. Exercise oblique/non-unit rays and multiple scene scales.
            for (const Vec3& direction : {Vec3{1,0,0},Vec3{.37,.53,.71},Vec3{-.37,.53,-.71}}) {
                const auto r=unit(winding::fp32_coordinates(direction));
                const auto u=unit(cross(r,{0,0,1})),v=unit(cross(r,u));
                for (double scale : {.001,1.,1000.}) {
                    const double h=.002*scale;
                    const auto origin=mul(Vec3{5,-7,3},scale);
                    const auto ahead=add(origin,mul(r,16*scale));
                    auto mesh=effective(Mesh{{add(ahead,mul(add(u,v),h)),
                        add(ahead,add(mul(u,2*h),mul(v,h))),
                        add(ahead,add(mul(u,h),mul(v,2*h)))},{{0,1,2}}});
                    const std::vector<Vec3> queries{origin,add(origin,mul(add(u,v),1.25*h)),
                                                  add(origin,mul(add(u,v),-.5*h))};
                    winding::PaperOptions options; options.direction=direction;
                    options.edge_batch=1; options.query_batch=2;
                    winding::PaperEvaluator evaluator(context,mesh,shader);
                    for (double factor : {1.,-1.,8.}) {
                        options.direction=mul(direction,factor);
                        const auto result=evaluator.evaluate(queries,options);
                        for (std::size_t i=0;i<queries.size();++i) matches(result.field.values[i],reference(mesh,queries[i]),1e-6);
                    }
                    std::swap(mesh.triangles[0][1],mesh.triangles[0][2]);
                    winding::PaperEvaluator reversed(context,mesh,shader);
                    const auto result=reversed.evaluate(queries,options);
                    for (std::size_t i=0;i<queries.size();++i) matches(result.field.values[i],reference(mesh,queries[i]),1e-6);
                }
            }

            const auto testcase=winding::load_case(root/"testcases/03-high-boundary/case.json");
            const auto mesh=effective(winding::load_obj(testcase.mesh_path));
            const auto expected=winding::load_expected_samples(*testcase.expected_samples_path);
            std::vector<Vec3> queries;
            for (const auto& sample : expected) queries.push_back(sample.position);
            winding::PaperEvaluator unwelded(context,mesh,shader);
            require(unwelded.statistics().oriented_edges==57600 && unwelded.statistics().edge_records==57600,
                    "Precision fix changed the indexed boundary workload.");
            winding::PaperOptions options; options.direction=testcase.ray_direction;
            const auto result=unwelded.evaluate(queries,options);
            require(expected.size()==240,"Unexpected unwelded precision fixture size.");
            // This exact ray/vertex configuration still needs the original
            // robustness correction. Do not turn a singular cap into zero.
            require((result.diagnostics[0].flags&4) && std::isnan(result.field.values[0]),
                    "The unresolved exact singularity was concealed.");
            matches(reference(mesh,queries[0]),expected[0].winding,1e-10);
            double largest=0;
            for (std::size_t i=1;i<queries.size();++i) {
                const auto oracle=reference(mesh,queries[i]);
                matches(oracle,expected[i].winding,1e-10);
                matches(result.field.values[i],oracle,1e-6);
                largest=std::max(largest,std::abs(result.field.values[i]-oracle));
            }
            std::cout<<"Unwelded: 239 finite samples match the independent oracle; max error "<<largest
                     <<". One exact singularity remains explicitly invalid.\n";

            const auto open_case=winding::load_case(root/"testcases/03-high-boundary/variants/soup-shrink-0.7/case.json");
            const auto open_mesh=effective(winding::load_obj(open_case.mesh_path));
            winding::PaperEvaluator open(context,open_mesh,shader);
            // Include the two largest previously observed finite errors, plus
            // nearby fractional and outside queries. No distance exclusion.
            queries={{-4.49,1.8,.6},{-5.29,1,.6},{-5.69,-3.4,.6},
                     {-5.29,-3.4,.6},{.51,0,.6},{1,1,.6},{0,-1,.6},{3,2,.6}};
            const auto open_result=open.evaluate(queries,options);
            for (std::size_t i=0;i<queries.size();++i) matches(open_result.field.values[i],reference(open_mesh,queries[i]),2e-6);
        }
        require(messages.errors.load()==0 && messages.warnings.load()==0,"Vulkan validation reported errors/warnings.");
        std::cout<<"FP32 cone precision, thin/oblique/scaled/reversed inputs, and real-case regressions passed; zero validation errors/warnings.\n";
        return 0;
    } catch (const std::exception& error) { std::cerr<<error.what()<<'\n'; return 1; }
}
