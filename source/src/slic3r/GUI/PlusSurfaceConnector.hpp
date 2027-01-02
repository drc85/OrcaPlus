#pragma once
#include "libslic3r/AABBMesh.hpp"
#include "libslic3r/MeshBoolean.hpp"
#include "PlusAreaConnector.hpp"
namespace Slic3r::GUI::PlusArea {
// Work on the actual shared interface, in mm. Both mates use the same distance
// field. A ramp measured from the open rim produces an inset tapered key.
inline indexed_triangle_set seam(const TriangleMesh& solid,const AABBMesh& original,const Transform3d& world){
    indexed_triangle_set s;
    for(const auto& f:solid.its.indices){
        auto& v=solid.its.vertices;
        Vec3d mid=(v[f[0]].cast<double>()+v[f[1]].cast<double>()+v[f[2]].cast<double>())/3.;
        if(original.squared_distance(mid)<1.e-10)continue;
        int n=int(s.vertices.size());
        for(int i=0;i<3;i++)s.vertices.push_back((world*v[f[i]].cast<double>()).cast<float>());
        if(world.linear().determinant()<0)s.indices.emplace_back(n,n+2,n+1);
        else s.indices.emplace_back(n,n+1,n+2);
    }
    if(s.indices.empty())throw std::runtime_error("No interface");
    its_merge_vertices(s);
    return s;
}
struct Skin{
    struct V{Vec3d p,n;double d;};
    std::vector<std::pair<Vec3d,Vec3d>> edges;
    std::vector<V> vertices;
    std::vector<Eigen::Vector3i> faces;
    struct Node{
        Vec3d lo,hi;
        size_t first,last;
        int left=-1,right=-1;
    };
    std::vector<Node> tree;
    int build(size_t first,size_t last){
        int id=int(tree.size());
        Vec3d lo=edges[first].first,hi=lo;
        for(size_t i=first;i<last;i++){
            auto& e=edges[i];lo=lo.cwiseMin(e.first).cwiseMin(e.first+e.second);
            hi=hi.cwiseMax(e.first).cwiseMax(e.first+e.second);
        }
        tree.push_back({lo,hi,first,last});
        if(last-first>10){
            int axis; (hi-lo).maxCoeff(&axis);
            auto mid=(first+last)/2;
            std::nth_element(edges.begin()+first,edges.begin()+mid,edges.begin()+last,[axis](auto& a,auto& b){
                return 2*a.first[axis]+a.second[axis]<2*b.first[axis]+b.second[axis];
            });
            int l=build(first,mid),r=build(mid,last);tree[id].left=l;tree[id].right=r;
        }
        return id;
    }
    void nearest(int id,const Vec3d& p,double& d)const{
        auto& node=tree[id];
        if(node.left>=0){
            auto bound=[&](int k){return (p-p.cwiseMax(tree[k].lo).cwiseMin(tree[k].hi)).squaredNorm();};
            int a=node.left,b=node.right;
            if(bound(a)>bound(b))std::swap(a,b);
            if(bound(a)<d)nearest(a,p,d);
            if(bound(b)<d)nearest(b,p,d);
        }else for(size_t i=node.first;i<node.last;i++){
            auto& edge=edges[i];Vec3d r=p-edge.first;
            double t=std::clamp(r.dot(edge.second)/edge.second.squaredNorm(),0.,1.);
            d=std::min(d,(r-t*edge.second).squaredNorm());
        }
    }
    double distance(const Vec3d& p)const{
        double d=1.e30;nearest(0,p,d);return std::sqrt(d);
    }
    Skin(const indexed_triangle_set& m,double band,double max_step=2.){
        const auto adjacent=its_face_neighbors(m);
        for(auto& p:m.vertices)vertices.push_back({p.cast<double>(),Vec3d::Zero(),0.});
        for(size_t i=0;i<m.indices.size();++i){
            auto f=m.indices[i];
            for(int j=0;j<3;++j){
                auto& a=vertices[f[j]];Vec3d u=vertices[f[(j+1)%3]].p-a.p,v=vertices[f[(j+2)%3]].p-a.p;
                if(u.squaredNorm()<1.e-16)throw std::runtime_error("Zero edge");
                if(adjacent[i][j]<0)edges.emplace_back(a.p,u);
                Vec3d normal=u.cross(v);
                if(normal.norm()>1.e-12)a.n+=normal.normalized()*std::atan2(normal.norm(),u.dot(v));
            }
            faces.push_back(f);
        }
        if(edges.empty()||vertices.size()>180000)throw std::runtime_error("Complex rim");
        build(0,edges.size());
        // For a single-valued surface a common insertion direction avoids
        // folds in a normal extrusion. Closed wraps follow local normals.
        Vec3d axis=Vec3d::Zero();
        for(auto f:faces)axis+=(vertices[f[1]].p-vertices[f[0]].p).cross(vertices[f[2]].p-vertices[f[0]].p);
        bool axial=axis.norm()>1.e-6;axis.normalize();
        for(auto f:faces)if(axial){
            Vec3d n=(vertices[f[1]].p-vertices[f[0]].p).cross(vertices[f[2]].p-vertices[f[0]].p);
            if(n.dot(axis)<.12*n.norm())axial=false;
        }
        for(auto& a:vertices){if(axial)a.n=axis;else a.n.normalize();a.d=distance(a.p);}
        // Split shared edges consistently, concentrating samples along the rim.
        for(int round=0;round<12;++round){
            std::map<std::pair<int,int>,int> mids;
            std::vector<Eigen::Vector3i> refined;
            for(auto f:faces){
                int mid[3]={-1,-1,-1},count=0,last=0;
                for(int j=0;j<3;++j){
                    int a=f[j],b=f[(j+1)%3];if(a>b)std::swap(a,b);
                    const auto& u=vertices[a];const auto& v=vertices[b];double len=(u.p-v.p).norm();
                    if(len<=std::min(max_step,std::clamp(band*.6,.5,2.))||std::min(u.d,v.d)>band+len)continue;
                    auto it=mids.emplace(std::make_pair(a,b),int(vertices.size()));
                    if(it.second){
                        if(vertices.size()>180000)throw std::runtime_error("Complex interface");
                        Vec3d p=(u.p+v.p)*.5,n=(u.n+v.n).normalized();
                        vertices.push_back({p,n,distance(p)});
                    }
                    mid[j]=it.first->second;last=j;++count;
                }
                if(count==0)refined.push_back(f);
                else if(count==3){
                    for(int j=0;j<3;++j)refined.emplace_back(f[j],mid[j],mid[(j+2)%3]);
                    refined.emplace_back(mid[0],mid[1],mid[2]);
                }else if(count==1){
                    int j=last;
                    refined.emplace_back(f[j],mid[j],f[(j+2)%3]);
                    refined.emplace_back(mid[j],f[(j+1)%3],f[(j+2)%3]);
                }else{
                    int j=0;while(mid[j]>=0)++j;
                    int a=f[j],b=f[(j+1)%3],c=f[(j+2)%3],x=mid[(j+1)%3],y=mid[(j+2)%3];
                    refined.emplace_back(a,b,x);refined.emplace_back(a,x,y);refined.emplace_back(y,x,c);
                }
            }
            faces.swap(refined);if(mids.empty())break;
        }
    }
    TriangleMesh solid(double offset,double taper,double height,double back)const{
        if(!std::isfinite(offset)||height<=0)throw std::runtime_error("Invalid offset");
        indexed_triangle_set mesh;
        auto tri=[&](Vec3d a,Vec3d b,Vec3d c){
            if((b-a).cross(c-a).squaredNorm()<1.e-18)return;
            int k=int(mesh.vertices.size());
            mesh.vertices.push_back(a.cast<float>());mesh.vertices.push_back(b.cast<float>());mesh.vertices.push_back(c.cast<float>());
            mesh.indices.emplace_back(k,k+1,k+2);
        };
        auto clip=[](const std::vector<V>& src,double d,bool above){
            std::vector<V> out;
            for(size_t i=0;i<src.size();++i){
                auto a=src[i],b=src[(i+1)%src.size()];
                if(above?a.d>=d:a.d<=d)out.push_back(a);
                if((a.d<d&&b.d>d)||(a.d>d&&b.d<d)){
                    if(a.d>b.d)std::swap(a,b);
                    double t=(d-a.d)/(b.d-a.d);
                    out.push_back({a.p+t*(b.p-a.p),(a.n+t*(b.n-a.n)).normalized(),d});
                }
            }
            return out;
        };
        // A negative offset moves the start of the taper past the rim.
        // Clip the key to the real interface and close it at its new rim height.
        const double inner=offset+std::max(.015,taper);
        if (inner <= 0.) throw std::runtime_error("Taper exhausted");
        auto top=[&](const V& v)->Vec3d{
            const double start=offset<=0. ? 0. : -back;
            return v.p+v.n*(start+(height-start)*std::clamp((v.d-offset)/(inner-offset),0.,1.));
        };
        if(offset<=0.){
            // Only close boundary edges, not diagonals between two rim vertices.
            std::set<std::pair<int,int>> rim;
            for(const auto& f:faces)for(int j=0;j<3;++j){
                int a=f[j], b=f[(j+1)%3];
                if(!rim.erase({b,a}))rim.emplace(a,b);
            }
            for(const auto& edge:rim){
                const V& a=vertices[edge.first];
                const V& b=vertices[edge.second];
                const Vec3d bottomA=a.p-back*a.n, bottomB=b.p-back*b.n;
                const Vec3d topA=offset==0. ? a.p : top(a), topB=offset==0. ? b.p : top(b);
                tri(topB,topA,bottomA);tri(topB,bottomA,bottomB);
            }
        }
        for(auto f:faces){
            auto base=clip({vertices[f[0]],vertices[f[1]],vertices[f[2]]},offset,true);
            if(base.size()<3)continue;
            for(auto poly:{clip(base,inner,false),clip(base,inner,true)}){
                if(poly.size()<3)continue;
                for(size_t i=2;i<poly.size();++i){
                    auto& a=poly[0];auto& b=poly[i-1];auto& c=poly[i];
                    tri(top(a),top(b),top(c));tri(c.p-back*c.n,b.p-back*b.n,a.p-back*a.n);
                }
            }
        }
        if(mesh.indices.empty())throw std::runtime_error("Small surface");
        its_merge_vertices(mesh);
        if(its_num_open_edges(mesh)||its_volume(mesh)<=0)throw std::runtime_error("Open surface");
        TriangleMesh result(std::move(mesh));
        if(MeshBoolean::cgal::does_self_intersect(result))throw std::runtime_error("Folded surface");
        return result;
    }
};
// Split uses a single tapered interface for the insert and its matching recess.
// The percentage is measured against the usable distance from rim to centre.
struct SplitSurface {
    float depth=2.f, taper=8.f, offset=0.f, clearance=.1f, gap=.1f;

    std::pair<TriangleMesh,TriangleMesh> tools(const indexed_triangle_set& surface, const Transform3d& world, double max_step=2.) const {
        Skin field(surface, std::max(0.f, offset) + depth, max_step);
        double radius=0.;
        for (const auto& v : field.vertices) radius=std::max(radius,v.d);
        const double plugOffset=double(offset)+clearance;
        if (radius<=plugOffset || radius<=0.)
            throw std::runtime_error("Reduce edge offset or side clearance.");
        const double ramp=std::max(.015,(radius-plugOffset)*taper*.01);
        if (offset < 0.f && (taper <= 0.f || offset + ramp <= .001))
            throw std::runtime_error("Expansion exceeds the available taper.");
        auto plug=field.solid(plugOffset,ramp,depth,.08);
        auto recess=field.solid(offset,ramp,depth+gap,.08);
        const Transform3d inverse=world.inverse();
        plug.transform(inverse,true);
        recess.transform(inverse,true);
        return {std::move(plug),std::move(recess)};
    }

    TriangleMesh extract(TriangleMesh& body, indexed_triangle_set patch, const Transform3d& world) const {
        // Work near the painted region. Plate coordinates lose precision on
        // narrow triangles and the insertion depth must not set the XY resolution.
        if (patch.indices.empty()) return {};
        Transform3d local = world;
        local.translation() = -(world.linear() * patch.vertices[patch.indices.front()[0]].cast<double>());
        double span = 0.;
        for (auto& p : patch.vertices) {
            p = (local * p.cast<double>()).cast<float>().eval();
            span = std::max(span, double(p.norm()));
        }
        // Painted faces point out of the model. Extrude into it, also on mirrored instances.
        if(world.linear().determinant()>0)its_flip_triangles(patch);
        auto pair=tools(patch,local,std::clamp(span / 12., .05, .4));
        TriangleMesh insert=body;
        MeshBoolean::cgal::intersect(insert,pair.first);
        MeshBoolean::cgal::minus(body,pair.second);
        return insert;
    }
};

inline void attach(TriangleMesh& male,TriangleMesh& female,const TriangleMesh& original,const Transform3d& world,double inset,double taper,double depth,double clearance,double gap,const SplitSurface* split=nullptr){
    AABBMesh source(original);
    auto surface=seam(male,source,world);
    TriangleMesh peg,socket;
    if(split){
        auto pair=split->tools(surface,world);
        peg=std::move(pair.first);
        socket=std::move(pair.second);
    }else{
        Skin field(surface,inset+taper);
        peg=field.solid(inset,taper,depth,.08);
        socket=field.solid(inset-clearance,taper,depth+gap,.12);
        auto inv=world.inverse();peg.transform(inv,true);socket.transform(inv,true);
    }
    auto probe=socket;MeshBoolean::cgal::minus(probe,original);
    if(!probe.empty()){
        if(!split || split->offset>0.f)throw std::runtime_error("Breakthrough");
        // On a flush rim the 0.08 mm boolean overlap may extend past the
        // original shell. Reject any actual breakthrough away from the seam.
        TriangleMesh seamMesh(surface);
        AABBMesh interfaceMesh(seamMesh);
        for(const auto& v:probe.its.vertices)
            if(interfaceMesh.squared_distance(world*v.cast<double>())>.081*.081)
                throw std::runtime_error("Breakthrough");
    }
    double a=its_volume(male.its),b=its_volume(female.its);
    if(split && split->offset<=0.f && split->clearance==0.f){
        // At a flush rim the plug can touch the original boundary. Try a
        // clipped union, then the equivalent complement for coincident edges.
        try{
            auto clipped=peg;
            if(!probe.empty())MeshBoolean::cgal::intersect(clipped,original);
            auto joined=male;
            MeshBoolean::cgal::plus(joined,clipped);
            if(joined.empty() || its_num_open_edges(joined.its) || its_volume(joined.its)<=a)
                throw std::runtime_error("Invalid flush union");
            male=std::move(joined);
        }catch(const std::exception&){
            auto remainder=female;
            MeshBoolean::cgal::minus(remainder,peg);
            male=original;
            MeshBoolean::cgal::minus(male,remainder);
        }
    }else MeshBoolean::cgal::plus(male,peg);
    MeshBoolean::cgal::minus(female,socket);
    if(male.empty()||female.empty()||its_num_open_edges(male.its)||its_num_open_edges(female.its)||
       its_volume(male.its)<=a||its_volume(female.its)>=b)throw std::runtime_error("Invalid join");
}
}

namespace Slic3r::GUI::PlusArea {
// A flush socket can have faces exactly coincident with the outer shell.
// Retry from pristine halves on numerical failure, keeping the fit unchanged.
inline void attachPath(TriangleMesh& male,TriangleMesh& female,const TriangleMesh& original,const Transform3d& world,const SplitSurface& settings){
    auto join=[&](TriangleMesh& a,TriangleMesh& b,const SplitSurface& p){
        attach(a,b,original,world,0.,0.,p.depth,p.clearance,p.gap,&p);
    };
    if(settings.offset!=0.f){join(male,female,settings);return;}
    try{
        TriangleMesh a=male,b=female;
        join(a,b,settings);
        male=std::move(a);female=std::move(b);
    }catch(const std::exception&){
        auto retry=settings;retry.offset=.002f;
        join(male,female,retry);
    }
}
}
