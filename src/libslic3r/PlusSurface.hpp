#pragma once
#include "libslic3r/Model.hpp"
#include <sstream>
#include <locale>
namespace Slic3r::PlusSurface {
// Own private annotations without modifying the project or sharing annotation IDs.
struct Snapshot {
    Model storage;
    ModelVolume* owner=storage.add_object()->add_volume(TriangleMesh(),ModelVolumeType::MODEL_PART,false);
    FacetsAnnotation& paint=owner->fuzzy_skin_facets;
    const FacetsAnnotation& empty=owner->seam_facets;
};
// Fingerprint ordered triangle corners relative to the first vertex. 3MF may
// recenter a volume or weld vertices. Neither operation changes facet order.
inline uint64_t signature(const ModelVolume& part){
    const auto& m=part.mesh().its;
    uint64_t hash=14695981039346656037ull;
    if(m.indices.empty())return 0;
    Vec3d origin=m.vertices[m.indices.front()[0]].cast<double>();
    for(auto& tri:m.indices)for(int j=0;j<3;++j){
        auto v=m.vertices[tri[j]].cast<double>();
        for(int i=0;i<3;++i){
            hash^=uint64_t(std::llround((v[i]-origin[i])*1000));
            hash*=1099511628211ull;
        }
    }
    return hash;
}
inline std::string bind(const Model& model,const ModelVolume& part,const FacetsAnnotation& paint){
    if(paint.empty())return {};
    for(size_t oi=0;oi<model.objects.size();++oi){
        auto* obj=model.objects[oi];
        for(size_t vi=0;vi<obj->volumes.size();++vi)if(obj->volumes[vi]==&part){
            std::ostringstream s;s.imbue(std::locale::classic());
            s<<"F1 "<<oi<<" "<<vi<<" "<<signature(part)<<" "<<part.mesh().its.indices.size()<<" ";
            for(const auto& item:paint.get_data().triangles_to_split)
                s<<item.triangle_idx<<" "<<paint.get_triangle_as_string(item.triangle_idx)<<" ";
            return s.str();
        }
    }
    return {};
}
// Object and volume positions in F1 are hints: removing another part, adding a
// modifier or undoing an edit can move a painted part within the same project.
// Facet indices are safe only on the same ordered triangle mesh.
inline const ModelVolume* locate(const Model& model,size_t oi,size_t vi,uint64_t sig,size_t n){
    auto matches=[&](const ModelVolume* v){
        return v && v->is_model_part() && v->mesh().its.indices.size()==n && signature(*v)==sig;
    };
    const ModelVolume* hint=nullptr;
    if(oi<model.objects.size() && vi<model.objects[oi]->volumes.size()){
        hint=model.objects[oi]->volumes[vi];
        if(matches(hint))return hint;
    }
    const ModelVolume* found=nullptr;
    for(const auto* obj:model.objects)for(const auto* v:obj->volumes){
        if(v==hint || !matches(v))continue;
        if(found)return nullptr; // ambiguous copies, never guess
        found=v;
    }
    return found;
}
inline const ModelVolume* resolve(const Model& model,const std::string& value,FacetsAnnotation& paint){
    if(value.size()>32000000)return nullptr;
    std::istringstream s(value);s.imbue(std::locale::classic());
    size_t oi,vi,n;uint64_t sig;std::string ver;
    if(!(s>>ver>>oi>>vi>>sig>>n)||ver!="F1"||!n)return nullptr;
    const auto* part=locate(model,oi,vi,sig,n);
    if(!part)return nullptr;
    int prev=-1;
    std::string code;
    while((s>>std::ws).peek()!=EOF){
        int idx;
        if(!(s>>idx>>code)||idx<=prev||size_t(idx)>=n||code.empty()||code.size()>4000000)return nullptr;
        int depth=0,children[64]={1};
        for(auto it=code.rbegin();it!=code.rend();++it){
            if(depth<0||!((*it>='0'&&*it<='9')||(*it>='A'&&*it<='F')))return nullptr;
            int c=*it<='9'?*it-'0':*it-'A'+10;
            --children[depth];
            if(c&3){
                if(depth>=62||((c&3)!=3&&c>=12))return nullptr;
                children[++depth]=1+(c&3);
            }else if(c!=0&&c!=4)return nullptr;
            while(depth>=0&&!children[depth])--depth;
        }
        if(depth!=-1)return nullptr;
        paint.set_triangle_from_string(idx,code);
        prev=idx;
    }
    return paint.empty()?nullptr:part;
}
inline std::string placement(const std::string& value){
    auto sep=value.find('|');return sep==std::string::npos?std::string():value.substr(sep+1);
}
}
