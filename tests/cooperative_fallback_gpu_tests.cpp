#include "algorithms/brute_force/brute_force.hpp"
#include <cmath>
#include <random>
#include <numbers>
#include <iostream>
namespace {
using namespace winding;
void require(bool ok) { if (!ok) throw std::runtime_error("Cooperative fallback mismatch."); }
Vec3 sub(Vec3 a,Vec3 b) { return {a[0]-b[0],a[1]-b[1],a[2]-b[2]}; }
double dot(Vec3 a,Vec3 b) { return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]; }
Vec3 cross(Vec3 a,Vec3 b) { return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]}; }
double oracle(const Mesh& mesh,Vec3 q) {
    double sum=0;
    for (auto f:mesh.triangles) {
        auto a=sub(fp32_coordinates(mesh.vertices[f[0]]),q),b=sub(fp32_coordinates(mesh.vertices[f[1]]),q),c=sub(fp32_coordinates(mesh.vertices[f[2]]),q);
        double la=std::sqrt(dot(a,a)),lb=std::sqrt(dot(b,b)),lc=std::sqrt(dot(c,c));
        sum+=2*std::atan2(dot(a,cross(b,c)),la*lb*lc+dot(a,b)*lc+dot(b,c)*la+dot(c,a)*lb);
    }
    return sum/(4*std::numbers::pi);
}
}
int main(int argc,char** argv) {
    winding::ValidationMessages messages;
    try {
        if (argc!=2) throw std::runtime_error("Pass shader directory.");
        {
            ContextOptions o; o.validation=true; VulkanContext context(o,messages);
            Mesh mesh; std::mt19937 generator(81039); std::uniform_real_distribution<double> random(-2,2);
            for (unsigned f=0;f<131;++f) {
                for (unsigned j=0;j<3;++j) mesh.vertices.push_back({random(generator),random(generator),random(generator)});
                mesh.triangles.push_back({3*f,3*f+1,3*f+2});
            }
            std::vector<Vec3> q;
            for (unsigned i=0;i<67;++i) q.push_back(fp32_coordinates({random(generator),random(generator),random(generator)}));
            BruteForceEvaluator eval(context,mesh,std::filesystem::path(argv[1])/"direct_fallback.comp.spv",Precision::fp32,true);
            BruteForceOptions options; options.query_batch=31; options.face_batch=17;
            const auto a=eval.evaluate(q,options);
            options.query_batch=64; options.face_batch=128;
            const auto b=eval.evaluate(q,options);
            require(a.direct_states==b.direct_states && a.values==b.values && b.workspace_reused);
            for (unsigned i=0;i<q.size();++i) require(std::abs(a.values[i]-oracle(mesh,q[i]))<2e-5);
            Mesh triangle{{{0,0,0},{1,0,0},{0,1,0}},{{0,1,2}}};
            BruteForceEvaluator surface(context,triangle,std::filesystem::path(argv[1])/"direct_fallback.comp.spv",Precision::fp32,true);
            const auto invalid=surface.evaluate(std::vector<Vec3>{{0,0,0},{.25,.25,0},{2,2,0}});
            require(std::isnan(invalid.values[0]) && std::isnan(invalid.values[1]) && invalid.values[2]==0);
        }
        require(!messages.errors && !messages.warnings);
        std::cout<<"Cooperative fallback preserves face-order Kahan states across partial face/query tiles, matches an independent CPU oracle, and retains surface NaNs.\n";
    } catch (const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
