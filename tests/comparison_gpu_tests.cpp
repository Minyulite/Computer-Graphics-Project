#include "visualization/comparison_view.hpp"
#include "visualization/heatmap_window.hpp"
#include "algorithms/brute_force/brute_force.hpp"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <fstream>
#include <cmath>
#include <iostream>
#include <limits>
#include <string_view>

namespace {
void require(bool condition,const char* message) { if (!condition) throw std::runtime_error(message); }
struct Image {
    unsigned width=0,height=0; std::vector<unsigned char> pixels;
    explicit Image(const std::filesystem::path& path) {
        std::ifstream file(path,std::ios::binary); std::string magic; unsigned maximum;
        file>>magic>>width>>height>>maximum;
        require(magic=="P6" && maximum==255 && file.get()=='\n',"Invalid comparison PPM.");
        pixels.resize(std::size_t(width)*height*3); file.read(reinterpret_cast<char*>(pixels.data()),std::streamsize(pixels.size()));
        require(bool(file),"Truncated comparison PPM.");
    }
    void probe(unsigned x,unsigned y,const std::array<int,3>& rgb) const {
        for (unsigned c=0;c<3;++c) require(std::abs(int(pixels[(std::size_t(y)*width+x)*3+c])-rgb[c])<=2,"Comparison field/color/orientation mismatch.");
    }
};
HWND own_window() {
    HWND result=nullptr;
    EnumThreadWindows(GetCurrentThreadId(),[](HWND handle,LPARAM target)->BOOL {
        wchar_t name[128]{}; GetClassNameW(handle,name,128);
        if (std::wstring_view(name)!=L"WindingGradientWindow") return TRUE;
        *reinterpret_cast<HWND*>(target)=handle; return FALSE;
    },reinterpret_cast<LPARAM>(&result));
    require(result!=nullptr,"Cannot locate comparison test window."); return result;
}
}
int main(int argc,char** argv) {
    winding::ValidationMessages messages;
    try {
        if (argc!=3) throw std::runtime_error("Pass comparison shader and capture directory.");
        using namespace winding;
        Mesh mesh{{{0,0,0},{1,0,0},{0,1,0},{0,0,1}},{{0,2,1},{0,1,3},{0,3,2},{1,2,3}}};
        Slice slice{{.25,.25,.3},{1,0,0},{0,1,0},{2,1},{2,2}};
        HeatmapData data; data.geometry=comparison_geometry(mesh,slice); data.methods={3,2}; data.error_max=1;
        data.resolution={2,2}; data.physical_extent={2,1};
        const auto nan=std::numeric_limits<float>::quiet_NaN();
        data.values={0,.5f,1,nan, .25f,1,0,.5f, .25f,.5f,1,nan};
        const std::filesystem::path directory(argv[2]); GradientOptions window;
        window.hidden=true; window.frames=2; window.capture=directory/"fields.ppm";
        run_heatmap_window({},messages,argv[1],window,[&](const auto&){return data;});
        const Image image(*window.capture); const auto l=comparison_layout(image.width,image.height,data.physical_extent);
        const std::array<std::array<std::array<int,3>,4>,3> colors{{
            {{{68,1,84},{33,145,141},{253,231,37},{255,0,255}}},
            {{{50,73,112},{253,231,37},{68,1,84},{33,145,141}}},
            {{{71,26,18},{133,38,14},{255,64,5},{255,0,255}}}}};
        // First B value .25 has the winding palette's low/middle midpoint.
        for (unsigned pane=0;pane<3;++pane) for (unsigned row=0;row<2;++row) for (unsigned column=0;column<2;++column) {
            const auto& r=l.plots[pane]; image.probe(r.x+(2*column+1)*r.width/4,r.y+(3-2*row)*r.height/4,colors[pane][row*2+column]);
        }
        unsigned blue=0,green=0;
        for (unsigned y=l.mesh.y;y<l.mesh.y+l.mesh.height;++y) for (unsigned x=l.mesh.x;x<l.mesh.x+l.mesh.width;++x) {
            const auto i=(std::size_t(y)*image.width+x)*3; const int r=image.pixels[i],g=image.pixels[i+1],b=image.pixels[i+2];
            if (b>g+15 && g>r+15) ++blue;
            if (g>r+10 && g>b+10) ++green;
        }
        require(blue>100 && green>100,"3D mesh or translucent plane is absent.");
        window.frames=12; window.resize_test=true; window.capture=directory/"live.ppm";
        InteractiveHeatmap live; live.initial=data; live.minimum=-1; live.maximum=1; live.exercise_slider=true;
        unsigned attempts=0;
        live.evaluate=[&](const auto&,double offset,const auto& pump) {
            ++attempts;
            if (attempts==1) {
                const auto handle=own_window(); RECT client{}; GetClientRect(handle,&client);
                const auto rect=comparison_layout(client.right,client.bottom,data.physical_extent).mesh;
                int x=int(rect.x+rect.width/2),y=int(rect.y+rect.height/2);
                SendMessageW(handle,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,y));
                SendMessageW(handle,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(x+20,y+10));
                SendMessageW(handle,WM_LBUTTONUP,0,MAKELPARAM(x+20,y+10));
                POINT point{x,y}; ClientToScreen(handle,&point);
                SendMessageW(handle,WM_MOUSEWHEEL,MAKEWPARAM(0,120),MAKELPARAM(point.x,point.y));
                SendMessageW(handle,WM_KEYDOWN,'C',0);
                require(pump(),"Camera input invalidated a winding calculation.");
            }
            for (unsigned i=0;i<4;++i) if (!pump()) throw BruteForceCancelled();
            auto next=data; next.displayed_offset=offset; return next;
        };
        const auto result=run_interactive_heatmap_window({},messages,argv[1],window,live);
        require(result.completed==2 && result.cancelled==1 && result.displayed_offset==1 && result.camera_changes>=5,
            "Comparison input, atomic/latest slice or independent camera failed.");
        require(attempts==3,"Camera caused unnecessary winding recomputation.");
        require(messages.errors.load()==0 && messages.warnings.load()==0,"Vulkan comparison validation messages occurred.");
        std::cout<<"Method/difference colors and orientation, invalid markers, 3D mesh/plane, independent camera, resize and latest-slice cancellation passed.\n";
        return 0;
    } catch (const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
