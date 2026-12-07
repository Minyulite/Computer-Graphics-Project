#include "mesh/robust_topology.hpp"
#include <iostream>
#include <stdexcept>

namespace {
void require(bool value,const char* message) { if (!value) throw std::runtime_error(message); }
void verify(const winding::Mesh& mesh) {
    const auto t=winding::robust_topology(mesh);
    for (std::size_t v=0;v<mesh.vertices.size();++v) {
        unsigned count=0;
        for (const auto& face : mesh.triangles) for (auto id : face) if (id==v) ++count;
        require(t.words[v+1]-t.words[v]==count,"Vertex incidence count is wrong.");
        for (auto i=t.words[v];i<t.words[v+1];++i) {
            require(t.words[i]<mesh.triangles.size(),"Incidence face ID is out of range.");
            const auto& f=mesh.triangles[t.words[i]];
            require(f[0]==v || f[1]==v || f[2]==v,"Vertex incidence refers to an unrelated face.");
        }
    }
    for (const auto& edge : t.boundary.edges) {
        int count=0;
        const auto offset=edge.padding;
        for (unsigned j=0;j<t.words[offset];++j) {
            const auto primitive=t.words[offset+1+2*j];
            const bool positive=t.words[offset+2+2*j]!=0;
            const auto& f=mesh.triangles[primitive]; bool found=false;
            for (unsigned k=0;k<3;++k) if (f[k]==(positive?edge.from:edge.to) && f[(k+1)%3]==(positive?edge.to:edge.from)) {
                found=true; require(t.words[t.face_edges_offset+3*primitive+k]<t.boundary.edges.size(),"Missing boundary record reference.");
            }
            require(found,"Signed edge incidence has wrong orientation."); count+=positive?1:-1;
        }
        require(count==int(edge.multiplicity),"Signed edge uses do not reconstruct the original boundary.");
    }
}
}
int main() {
    try {
        winding::Mesh mesh{{{0,0,0},{1,0,0},{0,1,0},{0,0,1}},{{0,1,2}}}; verify(mesh);
        mesh.triangles={{0,1,2},{0,1,2},{0,2,1}}; verify(mesh);
        mesh.triangles={{0,1,2},{0,2,1}}; verify(mesh);
        require(winding::robust_topology(mesh).boundary.edges.empty(),"Opposite faces did not cancel.");
        mesh.triangles={{0,2,1},{0,1,3},{0,3,2},{1,2,3}}; verify(mesh);
        require(winding::robust_topology(mesh).boundary.edges.empty(),"Closed tetrahedron has a boundary.");
        mesh.triangles={{0,1,0}}; verify(mesh);
        std::cout<<"Robust vertex/edge incidence, multiplicity, cancellation, non-manifold, and repeated-index checks passed.\n";
        return 0;
    } catch (const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
