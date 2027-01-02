#pragma once
#include "PlusAreaConnector.hpp"
#include "PlusLiveVase.hpp"
#include "libslic3r/MeshBoolean.hpp"
namespace Slic3r::GUI {
inline std::vector<TriangleMesh> plusSplitRim(const TriangleMesh& mesh,const PlusShapePanel::RimSettings& rim){
    auto box=mesh.bounding_box();
    float z=float(box.min.z()+box.size().z()*rim.level*.01);
    if(z+rim.height+rim.gap>=box.max.z())throw std::runtime_error("Not enough height above connector");
    auto section=slice_mesh_ex(mesh.its,std::vector<float>{z});
    // Remove tiny surface spikes without changing the source mesh. Keep the
    // opening and the shoulder continuous even across fine embossed details.
    auto& band=section.at(0);
    if(band.empty())throw std::runtime_error("Empty cut");
    const auto clean=offset_ex(offset_ex(band,-float(scale_(.10))),float(scale_(.10)));
    if(!clean.empty()&&clean.size()==band.size())band=clean;

    TriangleMesh plug(PlusArea::thinWall(section.at(0),rim.offset,rim.tolerance,.08,rim.height,false));
    TriangleMesh socket(PlusArea::thinWall(section.at(0),rim.offset,rim.tolerance,.1,rim.height+rim.gap,true));
    plug.translate(0,0,z);socket.translate(0,0,z);
    auto lower=mesh.its,upper=mesh.its;
    TriangleMesh half(its_make_cube(box.size().x()+4.,box.size().y()+4.,box.max.z()-z+2.));
    half.translate(box.min.x()-2.,box.min.y()-2.,z);
    MeshBoolean::cgal::minus(lower,half.its);
    TriangleMesh top(mesh);
    MeshBoolean::cgal::intersect(top,half);
    upper=std::move(top.its);
    try{MeshBoolean::cgal::minus(upper,socket.its);}catch(...){throw std::runtime_error("Socket failed");}
    try{MeshBoolean::cgal::plus(lower,plug.its);}catch(...){throw std::runtime_error("Plug failed");}
    std::vector<TriangleMesh> result;
    for(int k=0;k<2;k++){
        auto& m=k?lower:upper;
        if(m.indices.empty()||its_num_open_edges(m)||its_volume(m)<=0)throw std::runtime_error("Invalid thin wall");
        if(!rim.keep[k])continue;
        TriangleMesh piece(std::move(m));
        auto b=piece.bounding_box();
        if(rim.show?!k:rim.place[k]?bool(k):rim.flip[k]){
            Vec3f center=b.center().cast<float>();piece.translate(-center);piece.rotate_x(PI);piece.translate(center);
        }
        auto pos=piece.bounding_box();
        piece.translate(k&&rim.keep[0]?box.size().x()+6:0,0,box.min.z()-pos.min.z());
        result.emplace_back(std::move(piece));
    }
    return result;
}
}
