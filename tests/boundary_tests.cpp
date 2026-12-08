#include "mesh/boundary.hpp"
#include <iostream>
#include <stdexcept>
namespace {
void require(bool value,const char* message) { if (!value) throw std::runtime_error(message); }
}
int main() {
    try {
        winding::Mesh mesh{{{0,0,0},{1,0,0},{0,1,0},{0,0,1}},{{0,1,2}}};
        auto boundary=winding::oriented_boundary(mesh);
        require(boundary.edges.size()==3 && boundary.oriented_edges==3,"An open triangle must have three oriented edges.");
        mesh.triangles.push_back({0,1,2});
        boundary=winding::oriented_boundary(mesh);
        require(boundary.edges.size()==3 && boundary.oriented_edges==6,"Repeated faces must preserve multiplicity.");
        for (const auto& edge : boundary.edges) require(edge.multiplicity==2,"Boundary weights were lost.");
        mesh.triangles={{0,1,2},{0,2,1}};
        require(winding::oriented_boundary(mesh).edges.empty(),"Opposite chains must cancel.");
        mesh.triangles={{0,1,2},{0,1,2},{0,2,1}};
        require(winding::oriented_boundary(mesh).oriented_edges==3,"Non-manifold oriented cancellation is incorrect.");
        mesh.triangles={{0,2,1},{0,1,3},{0,3,2},{1,2,3}};
        require(winding::oriented_boundary(mesh).edges.empty(),"A closed tetrahedron must have no boundary.");
        std::swap(mesh.triangles[0][1],mesh.triangles[0][2]);
        boundary=winding::oriented_boundary(mesh);
        require(boundary.edges.size()==3 && boundary.oriented_edges==6,"An orientation defect must retain doubled edges.");
        mesh.triangles={{0,1,0}};
        require(winding::oriented_boundary(mesh).edges.empty(),"A repeated-index triangle should have zero boundary chain.");
        std::cout<<"Oriented boundary, multiplicity, cancellation, and non-manifold checks passed.\n";
        return 0;
    } catch (const std::exception& error) { std::cerr<<error.what()<<'\n'; return 1; }
}
