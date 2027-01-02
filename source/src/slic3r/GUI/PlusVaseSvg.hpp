#pragma once
#include "libslic3r/Tesselate.hpp"
#include "libslic3r/ClipperUtils.hpp"
namespace Slic3r::GUI {
// Walk cubic segments in path order, preserving concavities and returns.
inline indexed_triangle_set PlusVaseGeometry::buildSvg(bool preview,bool extrusion)const{
    const int knots=int(contour.size()/6);
    if(knots<2)return {};
    const int resolution=std::min(preview?24:80,(8<<quality)*subdiv);
    std::vector<Vec2d> path;
    auto xy=[&](int k){return Vec2d(contour[k],contour[k+1]);};
    for(int i=0;i<knots;i++){
        int j=(i+1)%knots;
        Vec2d a=xy(i*6),b=xy(i*6+4),c=xy(j*6+2),d=xy(j*6);
        Vec2d edge=d-a;
        auto cross=[&](Vec2d q){return edge.x()*q.y()-edge.y()*q.x();};
        int steps=std::abs(cross(b-a))+std::abs(cross(c-a))<1e-10?1:resolution;
        for(int k=0;k<steps;k++){
            double t=double(k)/steps,u=1-t;
            Vec2d p=u*u*u*a+3*u*u*t*b+3*u*t*t*c+t*t*t*d;
            if(path.empty()||(p-path.back()).norm()>1.e-5)path.push_back(p);
        }
    }
    if(path.size()<3||path.size()>6000)throw std::runtime_error("Simplify the SVG path.");
    // Clean the sampled loop once before lofting. Tiny repeated knots from
    // SVG close-path commands otherwise leave unmatched edges at the caps.
    Polygon sampled;
    for(const auto& p:path)sampled.points.emplace_back(scale_(100.*p.x()),scale_(100.*p.y()));
    sampled.make_counter_clockwise();
    auto loops=sampled.simplify(scale_(.012));
    if(loops.empty())throw std::runtime_error("No closed contour.");
    auto largest=std::max_element(loops.begin(),loops.end(),[](auto& a,auto& b){return std::abs(a.area())<std::abs(b.area());});
    if(!extrusion&&loops.size()>1)for(auto& part:loops)
        if(&part!=&*largest && std::abs(part.area())>.001*std::abs(largest->area()))
            throw std::runtime_error("Intersecting SVG paths.");
    path.clear();
    for(auto& p:largest->points)path.emplace_back(p.cast<double>()*(SCALING_FACTOR/100.));
    indexed_triangle_set mesh;
    const int layers=extrusion?1:std::clamp(std::max(64*subdiv*(1+quality),int(std::abs(twist)/3)),48,preview?100:480);
    Polygon base[2],rim[2];
    auto distances=[](const Polygon& r){
        std::vector<double> dist(1,0.);
        for(size_t k=0;k<r.points.size();k++)
            dist.push_back(dist.back()+(r.points[(k+1)%r.points.size()]-r.points[k]).cast<double>().norm());
        double total=dist.back();
        for(auto& x:dist)x/=total;
        return dist;
    };
    for(int inside=0;inside<=int(hollow);inside++){
        const double z0=inside&&bottom?std::min(floorMM,height*.45):0.;
        std::vector<double> prev;
        int previous=0;
        Vec2d seam=Vec2d::Zero();
        for(int l=0;l<=layers;l++){
            double z=z0+(height-(inside?lidMM:0.)-z0)*l/layers,t=z/height;
            double radius=diameter*.5*(extrusion?1.:radiusAt(t));
            Polygon ring;
            for(const auto& p:path)ring.points.emplace_back(scale_(radius*p.x()),scale_(radius*p.y()));
            ring.make_counter_clockwise();
            if(!l){
                auto clean=union_ex(Polygons{ring});
                if(clean.size()!=1||!clean.front().holes.empty()||std::abs(clean.front().area()-ring.area())>ring.area()*.00001)
                    throw std::runtime_error("Use a non-intersecting SVG contour.");
            }
            if(inside){
                auto inner=offset_ex(ExPolygons{ExPolygon(ring)},-float(scale_(wall)));
                if(inner.size()!=1||!inner.front().holes.empty())
                    throw std::runtime_error("SVG too narrow for this wall. Reduce thickness or enlarge the profile.");
                ring=std::move(inner.front().contour);
                auto distance=[&](const Point& p){return (p.cast<double>()/radius-seam).squaredNorm();};
                if(l){
                    auto first=std::min_element(ring.points.begin(),ring.points.end(),[&](const Point& a,const Point& b){return distance(a)<distance(b);});
                    std::rotate(ring.points.begin(),first,ring.points.end());
                }
                seam=ring.points.front().cast<double>()/radius;
            }
            if(!extrusion&&transform)ring.rotate(twist*t*PI/180.);
            if(!l)base[inside]=ring;
            if(l==layers)rim[inside]=ring;
            int start=int(mesh.vertices.size());
            for(auto& q:ring.points)mesh.vertices.emplace_back(float(q.x()*SCALING_FACTOR),float(q.y()*SCALING_FACTOR),float(z));
            auto dist=distances(ring);
            if(l){
                // Offsets can gain or lose points. Stitch rings by arc length.
                int n=int(prev.size())-1,m=int(dist.size())-1;
                for(int i=0,j=0;i<n||j<m;){
                    int u=previous+i%n,v=start+j%m;
                    if(j==m||(i<n&&prev[i+1]<=dist[j+1])){
                        mesh.indices.emplace_back(u,previous+(i+1)%n,v);++i;
                    }else{
                        mesh.indices.emplace_back(u,start+(j+1)%m,v);++j;
                    }
                    if(inside)std::swap(mesh.indices.back()[1],mesh.indices.back()[2]);
                }
            }
            previous=start;prev=std::move(dist);
        }
    }
    auto cap=[&](Polygon* rings,double z,bool down,bool open){
        ExPolygon face(rings[0]);
        if(open){face.holes.push_back(rings[1]);face.holes.back().make_clockwise();}
        its_merge(mesh,triangulate_expolygon_3d(face,z,down?NORMALS_DOWN:NORMALS_UP));
    };
    cap(base,0,true,hollow&&!bottom);cap(rim,height,false,hollow&&lidMM<=0);
    if(hollow&&lidMM>0)cap(rim+1,height-lidMM,true,false);
    if(hollow&&bottom)cap(base+1,std::min(floorMM,height*.45),false,false);
    its_merge_vertices(mesh);
    if(its_num_open_edges(mesh)||its_volume(mesh)<=0)throw std::runtime_error("Invalid SVG mesh. Check the outline and wall thickness.");
    return mesh;
}
}
