#pragma once
#include "libslic3r/Tesselate.hpp"
#include "libslic3r/ClipperUtils.hpp"
#include "libslic3r/TriangleMeshSlicer.hpp"
#include <stdexcept>
namespace Slic3r::GUI::PlusArea {
inline ExPolygons cap(const indexed_triangle_set& m,const Transform3d& local){
    Polygons faces;
    for(const auto& f:m.indices){
        Polygon p;
        for(int i=0;i<3;++i){
            Vec3d v=local*m.vertices[f[i]].cast<double>();
            if(std::abs(v.z())>.002)break;
            p.points.emplace_back(scale_(v.x()),scale_(v.y()));
        }
        if(p.points.size()!=3||std::abs(p.area())<1.)continue;
        p.make_counter_clockwise();faces.emplace_back(std::move(p));
    }
    return faces.empty()?ExPolygons{}:union_ex(faces);
}
inline indexed_triangle_set loft(const ExPolygons& section,double inset,double taper,double back,double front){
    if(section.empty()||inset<=0||front<=0||back<0||taper<0)throw std::runtime_error("Invalid area");
    const auto base=offset_ex(section,-float(scale_(inset)));
    if(base.empty())throw std::runtime_error("Offset too large");
    indexed_triangle_set mesh;
    for(const auto& part:base){
        auto top=part;
        auto wall=[&](const Polygon& a,Polygon& b){
            const int n=int(a.points.size());
            auto point=[&](int i)->Vec2d{return a.points[i%n].cast<double>()*SCALING_FACTOR;};
            for(int i=0;i<n;++i){
                Vec2d p=point(i),u=(p-point(i+n-1)).normalized(),v=(point(i+1)-p).normalized();
                double denom=1.+u.dot(v);
                if(denom<.005)throw std::runtime_error("Sharp tip");
                Vec2d q=p+Vec2d(-u.y()-v.y(),u.x()+v.x())*(taper/denom);
                b.points[i]=Point(scale_(q.x()),scale_(q.y()));
            }
            int start=int(mesh.vertices.size());
            for(int i=0;i<n;++i){
                auto p=point(i);Vec2d q=b.points[i].cast<double>()*SCALING_FACTOR;
                if((point(i+1)-p).dot((b.points[(i+1)%n]-b.points[i]).cast<double>())<=0)
                    throw std::runtime_error("Taper too large");
                mesh.vertices.emplace_back(float(p.x()),float(p.y()),float(-back));
                mesh.vertices.emplace_back(float(q.x()),float(q.y()),float(front));
                int j=start+2*i,k=start+2*((i+1)%n);
                mesh.indices.emplace_back(j,k,k+1);mesh.indices.emplace_back(j,k+1,j+1);
            }
        };
        wall(part.contour,top.contour);
        for(size_t h=0;h<part.holes.size();++h)wall(part.holes[h],top.holes[h]);
        if(top.area()<=0||!diff_ex(ExPolygons{top},ExPolygons{part}).empty())throw std::runtime_error("Invalid loft");
        its_merge(mesh,triangulate_expolygon_3d(part,-back,NORMALS_DOWN));
        its_merge(mesh,triangulate_expolygon_3d(top,front,NORMALS_UP));
    }
    its_merge_vertices(mesh);
    if(its_num_open_edges(mesh)||its_volume(mesh)<=0)throw std::runtime_error("Invalid connector");
    return mesh;
}
}

namespace Slic3r::GUI::PlusArea {
inline indexed_triangle_set thinWall(const ExPolygons& section,double shoulder,double tolerance,double back,double front,bool socket){
    ExPolygons bands;
    for(const auto& part:section){
        if(part.holes.empty())throw std::runtime_error("Hollow section required");
        // Preserve the outer shoulder. Extend the socket through the inner edge
        // so the subtraction leaves no membrane against the cavity.
        auto core=offset_ex(Polygons{part.contour},-float(scale_(shoulder+(socket?0.:tolerance))));
        auto stock=offset_ex(ExPolygons{part},float(scale_(socket?.12:-.015)));
        auto rim=intersection_ex(stock,core);
        if(rim.size()!=1 || rim.front().holes.size()!=part.holes.size() ||
           offset_ex(rim,-float(scale_(.18))).empty())throw std::runtime_error("Rim too narrow");
        // The socket cutter extends into empty space, avoiding slivers on round inner walls.
        if(socket)rim.front().holes.clear();
        bands.push_back(std::move(rim.front()));
    }
    return loft(bands,.005,0.,back,front);
}
}
