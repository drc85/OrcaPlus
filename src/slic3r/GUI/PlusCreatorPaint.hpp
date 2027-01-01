#pragma once
#include "PlusVaseGeometry.hpp"
#include "libslic3r/Model.hpp"

namespace Slic3r::GUI::PlusCreatorPaint {

// Interpolate the brush field on the cylinder. Keep imported mask transforms
// and repeated cells on the normal mask sampling path.
inline double sample(const PlusMasks::Field& f,double u,double t)
{
    u-=std::floor(u);
    if(f.array || f.rotation!=0 || f.scale!=1 || f.x!=0 || f.y!=0)
        return f.sample(u,1.-t);
    double x=u*f.w-.5,y=std::clamp((1.-t)*f.h-.5,0.,double(f.h-1));
    int left=int(std::floor(x)),top=int(y);
    x-=left;
    if(left<0)left+=f.w;
    const int right=(left+1==f.w)?0:left+1;
    auto row=[&](int j){return (1-x)*f.data[j*f.w+left]+x*f.data[j*f.w+right];};
    double value=((1-(y-top))*row(top)+(y-top)*row(std::min(top+1,f.h-1)))/255.;
    return f.invert?1.-value:value;
}

inline bool covered(const PlusMasks::Field& field,double u,double t,double transition)
{
    double value=sample(field,u,t);
    if(transition!=0){
        const double a=.01*transition;
        value=(4*value+sample(field,u-a,t)+sample(field,u+a,t)+
                sample(field,u,t-a)+sample(field,u,t+a))/8;
    }
    return value*255>=field.threshold;
}

// A node is a leaf channel (0, 1, 2), or a four-way split (3). The postorder
// layout follows TriangleSelector::perform_split, case 3. UV coordinates stay
// unwrapped until sampling so the closing strip never cuts across the design.
using Tree=std::vector<unsigned char>;
struct UV { double u,t; unsigned char channel; };
template<class Sample>
inline void visit(const indexed_triangle_set& mesh,const PlusVaseGeometry::Skin& skin,
                  Sample channel,Tree& tree,int face)
{
    const int i=(face/2)%skin.n,j=face/(2*skin.n);
    auto point=[&](double u,double t)->UV{return {u,t,channel(u-std::floor(u),t)};};
    auto corner=[&](int x,int y){return point(skin.coord(x,y),double(y)/skin.rows);};
    const auto a=corner(i,j),b=corner(i+1,j+1);
    const auto c=corner(i+1-(face&1),j+(face&1));
    const auto& idx=mesh.indices[face];
    const auto& v=mesh.vertices;
    const float longest=std::max({(v[idx[0]]-v[idx[1]]).squaredNorm(),
                                  (v[idx[1]]-v[idx[2]]).squaredNorm(),
                                  (v[idx[2]]-v[idx[0]]).squaredNorm()});
    auto mid=[&](UV l,UV r){return point(.5*(l.u+r.u),.5*(l.t+r.t));};
    auto split=[&](auto&& self,UV p,UV q,UV r,float edge2,int depth)->void{
        const auto center=point((p.u+q.u+r.u)/3.,(p.t+q.t+r.t)/3.);
        if(edge2<=.10f*.10f||depth>=8){
            tree.push_back(center.channel);
            return;
        }
        const auto pq=mid(p,q),qr=mid(q,r),rp=mid(r,p);
        const auto k=center.channel;
        if(p.channel==k && q.channel==k && r.channel==k &&
           pq.channel==k && qr.channel==k && rp.channel==k &&
           (edge2<=9.f || depth>=3)){
            tree.push_back(k);
            return;
        }
        const size_t start=tree.size();
        self(self,p,pq,rp,edge2*.25f,depth+1);
        self(self,pq,q,qr,edge2*.25f,depth+1);
        self(self,qr,r,rp,edge2*.25f,depth+1);
        self(self,pq,qr,rp,edge2*.25f,depth+1);
        if(tree.size()==start+4 && tree[start]==tree[start+1] &&
           tree[start]==tree[start+2] && tree[start]==tree[start+3])
            tree.resize(start+1);
        else tree.push_back(3);
    };
    tree.clear();
    if(face&1)split(split,a,b,c,longest,0);
    else split(split,a,c,b,longest,0);
}

// Write native 3MF annotations on the original exterior face IDs. The solid
// remains watertight and the inner wall and caps receive no brush strokes.
inline void annotate(FacetsAnnotation& out,const indexed_triangle_set& mesh,
                     const PlusVaseGeometry::Skin& skin,const PlusVaseGeometry& shape,
                     const PlusMasks::Field& field,int id,int filament,double transition=0)
{
    const size_t faces=size_t(2)*skin.n*skin.rows;
    if(!field.valid()||!faces||faces>mesh.indices.size()||filament<1||
       filament>int(EnforcerBlockerType::ExtruderMax)||filament>33)return;
    constexpr char hex[]="0123456789ABCDEF";
    std::string ink;
    if(filament<3)ink=hex[filament*4];
    else if(filament<18)ink=std::string(1,hex[filament-3])+"C";
    else ink=std::string(1,hex[filament-18])+"FC";
    auto channel=[&](double u,double t)->unsigned char{
        return covered(field,shape.maskCoordinate(u,t,id),t,transition)?1:0;
    };
    Tree tree;
    std::string code;
    for(int face=0;face<int(faces);++face){
        visit(mesh,skin,channel,tree,face);
        if(tree.back()==0)continue;
        code.clear();
        for(auto node:tree){
            if(node==1)code+=ink;
            else code+=node==3?'3':'0';
        }
        out.set_triangle_from_string(face,code);
    }
}

// Subdivide only the displayed paint boundaries. Match the original shading
// by interpolating the unpainted vertex normals on every child triangle.
inline void preview(indexed_triangle_set& mesh,std::vector<Vec3f>& normals,
                    const PlusVaseGeometry::Skin& skin,const PlusVaseGeometry& shape,
                    bool color,bool mask,size_t& first,size_t& maskStart)
{
    const size_t faces=size_t(2)*skin.n*skin.rows;
    if(!faces||faces>mesh.indices.size()||(!color&&!mask))return;
    auto channel=[&](double u,double t)->unsigned char{
        double q=shape.maskCoordinate(u,t,8);
        if(mask&&covered(shape.ink.field,q,t,shape.ink.transition))return 2;
        if(color&&covered(shape.material.field,q,t,shape.material.transition))return 1;
        return 0;
    };
    std::array<decltype(mesh.indices),3> batch;
    batch[0].reserve(mesh.indices.size());
    auto middle=[&](int a,int b){
        const int idx=int(mesh.vertices.size());
        const Vec3f p=.5f*(mesh.vertices[a]+mesh.vertices[b]);
        mesh.vertices.push_back(p);
        if(!normals.empty()){
            const Vec3f n=.5f*(normals[a]+normals[b]);
            normals.push_back(n);
        }
        return idx;
    };
    Tree tree;
    auto draw=[&](auto&& self,int a,int b,int c)->void{
        const int node=tree.back();tree.pop_back();
        if(node!=3){batch[node].emplace_back(a,b,c);return;}
        const int ab=middle(a,b),bc=middle(b,c),ca=middle(c,a);
        self(self,ab,bc,ca);
        self(self,bc,c,ca);
        self(self,ab,b,bc);
        self(self,a,ab,ca);
    };
    for(int face=0;face<int(faces);++face){
        visit(mesh,skin,channel,tree,face);
        const auto& f=mesh.indices[face];
        draw(draw,f[0],f[1],f[2]);
    }
    batch[0].insert(batch[0].end(),mesh.indices.begin()+faces,mesh.indices.end());
    first=batch[0].size();
    maskStart=first+batch[1].size();
    mesh.indices.clear();
    mesh.indices.reserve(maskStart+batch[2].size());
    for(const auto& group:batch)mesh.indices.insert(mesh.indices.end(),group.begin(),group.end());
}

}
