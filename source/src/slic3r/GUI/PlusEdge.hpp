#pragma once
#include "PlusNotice.hpp"
#include "libslic3r/MeshBoolean.hpp"
#include <deque>
#include <map>
#include <set>
#include <wx/dialog.h>
#include <wx/button.h>
#include <wx/stattext.h>
#include <unordered_map>

namespace Slic3r::GUI::PlusEdge {
struct Segment {
    int a,b;
    Vec3d n,m;
    bool inner;
    Segment reversed() const { return {b,a,m,n,inner}; }
};
using Chain=std::deque<Segment>;

inline std::vector<Segment> detect(const indexed_triangle_set& mesh){
    std::vector<Segment> edges;
    auto adj=its_face_neighbors(mesh);
    auto normals=its_face_normals(mesh);
    for(int i=0;i<int(adj.size());++i)for(int j=0;j<3;++j){
        int k=adj[i][j];
        if(k<=i)continue;
        Vec3d n=normals[i].cast<double>(),m=normals[k].cast<double>();
        if(!n.allFinite()||!m.allFinite()||std::abs(n.dot(m))>.008727)continue;
        int a=mesh.indices[i][j],b=mesh.indices[i][(j+1)%3];
        Vec3d dir=(mesh.vertices[b]-mesh.vertices[a]).cast<double>();
        if(dir.squaredNorm()<1.e-12 || std::abs(n.cross(m).dot(dir.normalized()))<.9999)continue;
        edges.push_back({a,b,n,m,n.cross(m).dot(dir)<0});
    }
    return edges;
}

inline auto adjacency(const std::vector<Segment>& edges){
    std::unordered_multimap<int,int> links;
    for(int i=0;i<int(edges.size());++i){
        links.emplace(edges[i].a,i);links.emplace(edges[i].b,i);
    }
    return links;
}
inline Chain traceEdge(const std::vector<Segment>& edges,int seed,const std::unordered_multimap<int,int>& links,std::vector<bool>& used){
    Chain path{edges[seed]};
    used[seed]=true;
    for(bool reverse:{false,true}){
        while(path.front().a!=path.back().b){
            Segment last=reverse?path.front().reversed():path.back();
            auto range=links.equal_range(last.b);
            int next=-1;
            for(auto it=range.first;it!=range.second;++it){
                int index=it->second;
                if(used[index])continue;
                Segment s=edges[index];
                if(s.a!=last.b)s=s.reversed();
                if(s.inner!=last.inner||s.n.dot(last.n)<.86||s.m.dot(last.m)<.86)continue;
                if(next>=0){next=-1;break;}
                next=index;
            }
            if(next<0)break;
            used[next]=true;
            auto s=edges[next];if(s.a!=last.b)s=s.reversed();
            if(reverse)path.push_front(s.reversed());else path.push_back(s);
        }
    }
    return path;
}
inline Chain follow(const std::vector<Segment>& edges,int seed){
    std::vector<bool> used(edges.size());
    return traceEdge(edges,seed,adjacency(edges),used);
}

// Sweep a closed cutting profile. On an inside corner the same profile fills the gap.
inline indexed_triangle_set sweep(const indexed_triangle_set& mesh,const Chain& path,double size,int steps){
    indexed_triangle_set out;
    if(path.empty()||size<=0||steps<1)return out;
    bool loop=path.front().a==path.back().b,inside=path.front().inner;
    const int count=int(path.size()),stride=steps+4;
    if(count>200000/stride)return out;
    double eps=std::min(.03,size*.08);
    for(int i=0;i<count+int(!loop);++i){
        auto& prev=path[i?i-1:loop?count-1:0];
        auto& next=path[i==count?count-1:i];
        Vec3d anchor=mesh.vertices[i==count?prev.b:next.a].cast<double>();
        auto blend=[](const Vec3d& u,const Vec3d& v)->Vec3d{
            return (u+v)/std::max(.01,1.+u.dot(v));
        };
        Vec3d x=blend(prev.n,next.n),y=blend(prev.m,next.m);
        if(!inside){x=-x;y=-y;}
        if(!loop&&!inside&&(i==0||i==count)){
            Vec3d tangent=(mesh.vertices[next.b]-mesh.vertices[next.a]).cast<double>().normalized();
            anchor+=tangent*(i?eps:-eps);
        }
        auto vertex=[&](double u,double v){out.vertices.push_back((anchor+x*u+y*v).cast<float>());};
        vertex(-eps,-eps);vertex(size,-eps);
        for(int k=0;k<=steps;++k){
            double angle=1.5707963267948966*k/steps;
            vertex(size*(1.-std::sin(angle)),size*(1.-std::cos(angle)));
        }
        vertex(-eps,size);
    }
    for(int i=0;i<count;++i){
        int first=i*stride,last=(loop&&i+1==count)?0:first+stride;
        for(int j=0;j<stride;j++){
            int k=(j+1)%stride;
            out.indices.emplace_back(first+j,first+k,last+k);
            out.indices.emplace_back(first+j,last+k,last+j);
        }
    }
    if(!loop)for(int j=1;j+1<stride;++j){
        int end=count*stride;
        out.indices.emplace_back(0,j+1,j);
        out.indices.emplace_back(end,end+j,end+j+1);
    }
    if(its_volume(out)<0)for(auto& tri:out.indices)std::swap(tri[0],tri[1]);
    return out;
}


// Preserve the original cap and wall triangulation on continuous rims.
// Split each rim vertex into two boundaries and join them with a profile.
inline indexed_triangle_set rim(const indexed_triangle_set& src,const Chain& path,double width,int steps){
    indexed_triangle_set out=src;
    int count=int(path.size()),stride=steps+1;
    auto profile=sweep(src,path,width,steps);
    if(profile.vertices.empty())return {};
    int base=int(out.vertices.size());
    std::unordered_map<int,int> row;
    for(int i=0;i<count;++i){
        if(!row.emplace(path[i].a,i).second)return {};
        for(int j=0;j<=steps;++j)out.vertices.push_back(profile.vertices[i*(steps+4)+2+j]);
    }
    for(int i=0;i<int(src.indices.size());++i){
        bool changed=false;
        for(int j=0;j<3;++j){
            auto it=row.find(src.indices[i][j]);
            if(it==row.end())continue;
            int k=it->second;
            auto normal=its_face_normal(src,i).cast<double>().eval();
            const auto& prev=path[(k+count-1)%count];
            double n=std::max(normal.dot(path[k].n),normal.dot(prev.n));
            double m=std::max(normal.dot(path[k].m),normal.dot(prev.m));
            if(std::max(n,m)<.98)return {};
            out.indices[i][j]=base+k*stride+(n>m?steps:0);
            changed=true;
        }
        if(changed && !(its_face_normal(src,i).dot(its_face_normal(out,i))>.5f))return {};
    }
    for(int i=0;i<count;++i){
        int a=base+i*stride,b=base+((i+1)%count)*stride;
        for(int j=0;j<steps;++j){
            out.indices.emplace_back(a+j,b+j,b+j+1);
            out.indices.emplace_back(a+j,b+j+1,a+j+1);
        }
    }
    its_compactify_vertices(out);
    return out;
}

inline double edgeVolume(const indexed_triangle_set& m){
    if(m.vertices.empty())return 0.;
    const Vec3d origin=m.vertices.front().cast<double>();
    double v=0.;
    for(auto& face:m.indices){
        Vec3d a=m.vertices[face[0]].cast<double>()-origin;
        Vec3d b=m.vertices[face[1]].cast<double>()-origin;
        Vec3d c=m.vertices[face[2]].cast<double>()-origin;
        v+=a.dot(b.cross(c));
    }
    return v/6.;
}


// Replace the local triangle fan at the end of a straight edge with the
// ordered boundary of its new profile. No near-tangent Boolean intersections.
inline bool cap(indexed_triangle_set& m,std::vector<int> polygon,const Vec3d& n){
    if(polygon.size()<3||polygon.size()>512)return false;
    auto turn=[&](int i,int j,int k){
        Vec3d a=m.vertices[i].cast<double>();
        return n.dot((m.vertices[j].cast<double>()-a).cross(m.vertices[k].cast<double>()-a));
    };
    while(polygon.size()>=3){
        int count=int(polygon.size()),best=-1;
        double area=1.e-13;
        for(int i=0;i<count;++i){
            int a=polygon[(i+count-1)%count],b=polygon[i],c=polygon[(i+1)%count];
            double t=turn(a,b,c);
            if(t<=area)continue;
            bool clear=true;
            for(int p:polygon)if(p!=a&&p!=b&&p!=c&&turn(a,b,p)>=-1.e-13&&turn(b,c,p)>=-1.e-13&&turn(c,a,p)>=-1.e-13){
                clear=false;break;
            }
            if(clear){area=t;best=i;}
        }
        if(best<0)return false;
        m.indices.emplace_back(polygon[(best+count-1)%count],polygon[best],polygon[(best+1)%count]);
        polygon.erase(polygon.begin()+best);
    }
    return true;
}

inline indexed_triangle_set straight(const indexed_triangle_set& src,const Chain& path,double width,int steps){
    const int first=path.front().a,last=path.back().b,count=int(path.size()),stride=steps+1;
    const auto& start=path.front();
    for(auto& seg:path)if(seg.n.dot(start.n)<.999999||seg.m.dot(start.m)<.999999)return {};
    Vec3d axis=(src.vertices[last]-src.vertices[first]).cast<double>().normalized();
    if(count+1>200000/stride)return {};
    indexed_triangle_set out;
    out.vertices=src.vertices;
    int base=int(out.vertices.size());
    std::unordered_map<int,int> rows;
    for(int i=0;i<=count;++i){
        rows[i==count?last:path[i].a]=base+i*stride;
        Vec3d anchor=src.vertices[i==count?last:path[i].a].cast<double>();
        double side=start.inner?width:-width;
        for(int j=0;j<=steps;++j){
            double angle=1.5707963267948966*j/steps;
            out.vertices.push_back((anchor+side*((1.-std::sin(angle))*start.n+(1.-std::cos(angle))*start.m)).cast<float>());
        }
    }
    std::map<int,int> boundary[2];
    for(int i=0;i<int(src.indices.size());++i){
        auto tri=src.indices[i];
        bool skip=false;
        for(int j=0;j<3;++j){
            int id=tri[j];
            auto it=rows.find(id);if(it==rows.end())continue;
            Vec3d n=its_face_normal(src,i).cast<double>();
            if(n.dot(start.n)>.99999)tri[j]=it->second+steps;
            else if(n.dot(start.m)>.99999)tri[j]=it->second;
            else{
                int end=id==last?1:0;
                if((id!=first&&id!=last)||n.dot(axis)*(end?1.:-1.)<.99999)return {};
                boundary[end][tri[(j+1)%3]]=tri[(j+2)%3];
                skip=true;break;
            }
        }
        if(!skip){
            out.indices.push_back(tri);
            if(tri!=src.indices[i] && !(its_face_normal(src,i).dot(its_face_normal(out,int(out.indices.size())-1))>.5f))return {};
        }
    }
    for(int i=0;i<count;++i)for(int j=0;j<steps;++j){
        int a=base+i*stride+j,b=a+stride;
        out.indices.emplace_back(a,b,b+1);
        out.indices.emplace_back(a,b+1,a+1);
    }
    for(int end:{0,1}){
        auto& next=boundary[end];if(next.empty())return {};
        std::set<int> dest;
        for(auto pair:next)dest.insert(pair.second);
        std::vector<int> polygon;
        for(auto pair:next)if(!dest.count(pair.first))polygon.push_back(pair.first);
        if(polygon.size()!=1)return {};
        while(next.count(polygon.back())){
            polygon.push_back(next.at(polygon.back()));
            if(polygon.size()>next.size()+1)return {};
        }
        if(polygon.size()!=next.size()+1)return {};
        // End boundary of the swept strip runs from j=0 to j=steps;
        // the adjacent cap must run in the opposite direction.
        for(int j=0;j<=steps;++j)polygon.push_back(base+end*count*stride+(end?steps-j:j));
        if(!cap(out,polygon,axis*(end?1.:-1.)))return {};
    }
    its_compactify_vertices(out);
    return out;
}
inline bool validChange(indexed_triangle_set& m,double original,bool inner){
    if(m.indices.empty())return false;
    its_merge_vertices(m);its_remove_degenerate_faces(m);its_compactify_vertices(m);
    if(m.indices.empty()||its_num_open_edges(m)||its_number_of_patches(m)!=1)return false;
    const double change=edgeVolume(m)-original;
    return (inner?change:-change)>1.e-7 && !MeshBoolean::cgal::does_self_intersect(TriangleMesh(m));
}

inline indexed_triangle_set buildEdge(const TriangleMesh& solid,const Chain& path,double width,int steps){
    if(path.empty())return {};
    const double original=edgeVolume(solid.its);
    const bool inner=path.front().inner;
    const bool closed=path.front().a==path.back().b;
    auto direct=closed?rim(solid.its,path,width,steps):straight(solid.its,path,width,steps);
    if(validChange(direct,original,inner))return direct;
    if(closed)return {};
    // Complex endpoints need a Boolean operation. Use an edge-local coordinate
    // system to avoid losing small features to the object's bed position.
    Vec3d origin=solid.its.vertices[path.front().a].cast<double>();
    Matrix3d axes;
    axes.col(0)=path.front().n;
    axes.col(2)=path.front().n.cross(path.front().m).normalized();
    axes.col(1)=axes.col(2).cross(axes.col(0));
    auto local=solid.its;
    for(auto& p:local.vertices){
        Vec3d point=axes.transpose()*(p.cast<double>()-origin);
        for(int i=0;i<3;++i)if(std::abs(point[i])<.00002)point[i]=0.;
        p=point.cast<float>();
    }
    auto segments=path;
    for(auto& seg:segments){
        seg.n=axes.transpose()*seg.n;seg.m=axes.transpose()*seg.m;
        for(auto* n:{&seg.n,&seg.m})for(int i=0;i<3;++i)if(std::abs((*n)[i])<.000002)(*n)[i]=0.;
    }
    auto cut=sweep(local,segments,width,steps);
    if(cut.indices.empty()||its_num_open_edges(cut))return {};
    TriangleMesh cutter(std::move(cut)),result(std::move(local));
    if(MeshBoolean::cgal::does_self_intersect(cutter)||MeshBoolean::cgal::does_self_intersect(result))return {};
    if(inner)MeshBoolean::cgal::plus(result,cutter);
    else MeshBoolean::cgal::minus(result,cutter);
    for(auto& p:result.its.vertices)p=(origin+axes*p.cast<double>()).cast<float>();
    if(validChange(result.its,original,inner))return std::move(result.its);
    return {};
}

// Build shared octants at three-way corners. A single segment gives a flat chamfer.
inline indexed_triangle_set roundedBox(const Vec3d& center,const Vec3d& half,double width,int n){
    indexed_triangle_set out;
    if(n<1||width<=0||width>=half.minCoeff())return out;
    const Vec3d core=half-Vec3d::Constant(width);
    std::map<std::array<int,4>,int> ids;
    auto vertex=[&](int corner,int i,int j){
        auto key=std::array<int,4>{corner,i,j,n-i-j};
        auto entry=ids.emplace(key,int(out.vertices.size()));
        if(entry.second){
            Vec3d dir,sign;
            for(int k=0;k<3;++k){
                sign[k]=(corner>>k)&1?1.:-1.;
                dir[k]=std::sin(key[k+1]*1.5707963267948966/n);
            }
            out.vertices.emplace_back((center+sign.cwiseProduct(core+width*dir.normalized())).cast<float>());
        }
        return entry.first->second;
    };
    auto tri=[&](int a,int b,int c){
        const auto& v=out.vertices;
        if((v[b]-v[a]).cross(v[c]-v[a]).dot(v[a]-center.cast<float>())<0)std::swap(b,c);
        out.indices.emplace_back(a,b,c);
    };
    auto quad=[&](int a,int b,int c,int d){tri(a,b,c);tri(c,d,a);};
    for(int s=0;s<8;++s){
        for(int i=0;i<n;++i)for(int j=0;j<n-i;++j){
            tri(vertex(s,i,j),vertex(s,i+1,j),vertex(s,i,j+1));
            if(i+j+2<=n)tri(vertex(s,i+1,j),vertex(s,i+1,j+1),vertex(s,i,j+1));
        }
        for(int k=0;k<3;++k){
            int axis=1<<k,u=1<<((k+1)%3),v=1<<((k+2)%3);
            auto face=[&](int t){return vertex(t,k==0?n:0,k==1?n:0);};
            if(!(s&(u|v)))quad(face(s),face(s|u),face(s|u|v),face(s|v));
            auto strip=[&](int t,int i){return vertex(t,k==0?0:i,k==1?0:k==0?i:n-i);};
            if(!(s&axis))for(int i=0;i<n;++i)
                quad(strip(s,i),strip(s,i+1),strip(s|axis,i+1),strip(s|axis,i));
        }
    }
    return out;
}

// Construct a convex box with any subset of its original edges rounded.
// One incident edge ends in a planar arc, two meet on the bisector,
// and three share a spherical octant. Build the hull in local coordinates.
inline indexed_triangle_set partialBox(const Vec3d& half,double radius,int n,const std::array<unsigned,8>& incident){
    std::vector<Vec3f> points;
    if(n<1||radius<=0||radius>=half.minCoeff())return {};
    for(int s=0;s<8;++s){
        const unsigned mask=incident[s];
        Vec3d sign;
        for(int k=0;k<3;++k)sign[k]=(s&(1<<k))?1.:-1.;
        auto put=[&](const Vec3d& dir){
            Vec3d p=half-Vec3d::Constant(radius)+radius*dir;
            points.emplace_back(sign.cwiseProduct(p).cast<float>());
        };
        if(!mask){put(Vec3d::Ones());continue;}
        auto sine=[&](int i){return std::sin(i*1.5707963267948966/n);};
        if(mask==7){
            for(int i=0;i<=n;++i)for(int j=0;j<=n-i;++j)
                put(Vec3d(sine(i),sine(j),sine(n-i-j)).normalized());
        }else{
            const bool single=(mask&(mask-1))==0;
            int k=0;
            while(k<3 && bool(mask&(1u<<k))!=single)++k;
            if(k==3)return {};
            for(int i=0;i<=n;++i){
                Vec3d dir;
                dir[k]=single?1.:sine(i);
                dir[(k+1)%3]=single?sine(i):sine(n-i);
                dir[(k+2)%3]=sine(n-i);
                put(dir);
            }
        }
    }
    return its_convex_hull(points);
}

struct Projection {
    Matrix4d matrix;
    Vec4i32 viewport;
    explicit Projection(const Camera& cam):matrix(cam.get_projection_matrix().matrix()*cam.get_view_matrix().matrix()),viewport(cam.get_viewport().data()){}
    Vec2d operator()(const Vec3d& v)const{
        Vec4d p=matrix*Vec4d(v.x(),v.y(),v.z(),1.);
        if(p.w()<=1.e-10)return Vec2d(-1.e6,-1.e6);
        return Vec2d(viewport[0]+viewport[2]*(1.+p.x()/p.w())*.5,
                     viewport[3]*(1.-p.y()/p.w())*.5-viewport[1]);
    }
};
}
#include "PlusCylinderThread.hpp"
namespace Slic3r::GUI::PlusEdge {
struct Editor {
    bool threading=false,roundWall=false;
    PlusThreads::Cylinder cylinder;
    PlusThreads::Profile profile;
    float length=10;
    void selectThread(){
        roundWall=cylinder.fit(world.its,path);
        if(roundWall)length=float(std::min(cylinder.span,double(profile.pitch)*10));
    }
    bool pairMode=false;
    int objectIndex=-1;
    bool matchBlank=true;
    float mateDiameter=0;
    std::unique_ptr<Editor> mate;
    std::string pickHint;
    bool current(){
        Transform3d tr;
        auto* v=target(wxGetApp().plater(),tr);
        return roundWall&&matches(v,tr)&&!v->is_any_painted();
    }
    void pickThread(Vec2d pixel,double tolerance,int hovered){
        auto* pl=wxGetApp().plater();
        if(!pl||pending)return;
        const bool second=pairMode&&roundWall;
        auto candidate=std::make_unique<Editor>();
        candidate->threading=true;
        candidate->objectIndex=hovered>=0?hovered:pl->get_selection().get_object_idx();
        candidate->pick(pixel,tolerance);
        if(!candidate->roundWall||candidate->owner->is_any_painted()){
            pickHint="Click the circular rim of a single unpainted cylinder or hole.";
            return;
        }
        if(second&&candidate->cylinder.bore==cylinder.bore){
            pickHint=cylinder.bore?"Pick an outside rim for the shaft.":"Pick the inside rim of the hole.";
            return;
        }
        pickHint.clear();
        previewKey.clear();showThread=false;
        if(second){
            mate=std::move(candidate);
            length=std::min(length,float(mate->cylinder.span));
        }else{
            // Discard the picking index before moving the mesh it references.
            candidate->raycaster.reset();
            clear();
            objectIndex=candidate->objectIndex;
            owner=candidate->owner;vertices=candidate->vertices;pose=candidate->pose;
            world=std::move(candidate->world);path=std::move(candidate->path);
            cylinder=std::move(candidate->cylinder);roundWall=true;
            length=float(std::min(cylinder.span,double(profile.pitch)*10));
            mateDiameter=float(cylinder.radius*2);
        }
    }
    PlusThreads::Fit dimensions()const{
        using PlusThreads::Fit;
        if(!pairMode&&!matchBlank)return {cylinder.radius-(cylinder.bore?0.:profile.depth),profile.depth,profile.tolerance};
        return Fit::fromBlanks(2*cylinder.radius,mate?2*mate->cylinder.radius:mateDiameter,profile);
    }
    bool threadPanel(float scale){
        if(roundWall&&!current()){clear();pickHint="The model changed. Pick the rim again.";}
        if(mate&&!mate->current()){mate.reset();pickHint="The second model changed. Pick its rim again.";}
        if(ImGui::RadioButton("Single",!pairMode)){pairMode=false;mate.reset();pickHint.clear();}
        ImGui::SameLine();
        if(ImGui::RadioButton("Pair",pairMode)){pairMode=true;pickHint.clear();}
        if(roundWall){
            ImGui::SameLine();
            if(ImGui::SmallButton("Clear picks"))clear();
        }
        if(!pickHint.empty())ImGui::TextWrapped("%s",pickHint.c_str());
        if(!roundWall)ImGui::TextWrapped(pairMode?"Pick the shaft and hole rims in either order.":"Click a circular rim on a hole or cylinder.");
        else{
            ImGui::Text("%s blank   /   %.3f mm",cylinder.bore?"Hole":"Shaft",2*cylinder.radius);
            if(pairMode){
                if(mate)ImGui::Text("%s blank   /   %.3f mm",mate->cylinder.bore?"Hole":"Shaft",2*mate->cylinder.radius);
                else ImGui::TextDisabled("%s",cylinder.bore?"Now pick the shaft rim.":"Now pick the hole rim.");
            }else{
                ImGui::Checkbox("Match other blank",&matchBlank);
                if(matchBlank){
                    ImGui::TextUnformatted(cylinder.bore?"Shaft diameter before threading (mm)":"Hole diameter before threading (mm)");
                    ImGui::SetNextItemWidth(-1);
                    ImGui::InputFloat("##mate",&mateDiameter,.1f,1.f,"%.3f");
                }
            }
            float span=float(mate?std::min(cylinder.span,mate->cylinder.span):cylinder.span);
            length=std::clamp(length,.9f,span);
            plusToolSlider("Length",&length,.9f,span,"%.2f mm",ImGuiSliderFlags_AlwaysClamp);
        }
        PlusThreads::profiles(profile);
        plusToolSlider("Pitch",&profile.pitch,.6f,25.f,"%.2f mm",ImGuiSliderFlags_AlwaysClamp);
        plusToolSlider("Thread depth",&profile.depth,.1f,7.5f,"%.2f mm",ImGuiSliderFlags_AlwaysClamp);
        plusToolSlider("Crest width",&profile.crest,.1f,.5f,"%.2f pitch",ImGuiSliderFlags_AlwaysClamp);
        plusToolSlider("Chamfer",&profile.chamfer,0.f,10.f,"%.2f mm",ImGuiSliderFlags_AlwaysClamp);
        plusToolSlider("Radial tolerance",&profile.tolerance,0.f,.8f,"%.2f mm",ImGuiSliderFlags_AlwaysClamp);
        if(ImGui::IsItemHovered())ImGui::SetTooltip("Clearance per side. Applied once to the pair.");
        if(pairMode||cylinder.bore)ImGui::Checkbox("Align when tight",&profile.align);
        plusToolSlider("Angle trim",&profile.trim,-180.f,180.f,"%.1f deg",ImGuiSliderFlags_AlwaysClamp);
        if(!roundWall)return false;
        const double turns=length/profile.pitch;
        if(turns<1.5||turns>60){ImGui::TextWrapped("Adjust length or pitch to get 1.5 to 60 turns.");return false;}
        if(pairMode&&!mate){previewThread(cylinder,cylinder.radius,scale);return false;}
        if(!pairMode&&matchBlank&&(!(mateDiameter>0)||!std::isfinite(mateDiameter))){
            ImGui::TextWrapped("Enter a positive diameter.");return false;
        }
        auto fit=dimensions();
        if(fit.root<=.01||profile.depth>=.45*(fit.root+profile.depth)||profile.tolerance>=profile.depth){
            ImGui::TextWrapped("Use less tolerance than depth and a larger core diameter.");return false;
        }
        auto valid=[&](const PlusThreads::Cylinder& cy){
            return profile.depth<.45*cy.radius&&cy.start.size()*std::ceil(20*turns)<=1000000&&
                std::abs((fit.root+profile.depth*.5)-cy.radius)<=profile.depth*2;
        };
        if(!valid(cylinder)||(mate&&!valid(mate->cylinder))){
            ImGui::TextWrapped("Check blank diameters, depth and length. Use similarly sized circular rims.");return false;
        }
        ImGui::Separator();
        ImGui::TextDisabled("Minor / major diameter (mm)");
        ImGui::Text("Shaft   %.3f / %.3f",2*fit.minor(false),2*fit.major(false));
        ImGui::Text("Hole     %.3f / %.3f",2*fit.minor(true),2*fit.major(true));
        if(!updateThreadPreview(!pairMode&&!matchBlank?-1.:fit.root)){
            ImGui::TextWrapped("Cannot preview this thread. Check the rim and dimensions.");
            return false;
        }
        return true;
    }
    std::unique_ptr<GLModel> liveThread;
    std::vector<double> previewKey;
    bool showThread=false;
    bool updateThreadPreview(double root){
        const bool both=mate&&mate->owner==owner;
        std::vector<double> key{root,length,profile.pitch,profile.depth,profile.crest,profile.chamfer,
            profile.tolerance,profile.trim,double(profile.align),double(path.front().a),double(path.front().b),
            mate?double(mate->path.front().a):-1.,mate?double(mate->path.front().b):-1.,double(both)};
        if(key!=previewKey||(mate&&!both&&!mate->liveThread)){
            previewKey=key;liveThread.reset();
            auto build=[&](Editor& ed){
                auto mesh=ed.cylinder.cut(ed.world.its,profile,length,root);
                if(mesh.indices.empty())return false;
                if(both){
                    PlusThreads::Cylinder other;
                    if(!other.fit(mesh,mate->path)||other.bore==cylinder.bore)return false;
                    mesh=other.cut(mesh,profile,length,root);
                }
                if(mesh.indices.empty())return false;
                ed.liveThread=std::make_unique<GLModel>();
                ed.liveThread->init_from(mesh);
                ed.liveThread->set_color(ed.cylinder.bore?ColorRGBA(.19f,.81f,.79f,1):ColorRGBA(1.f,.57f,.32f,1));
                return true;
            };
            try{
                if(!build(*this)||(mate&&!both&&!build(*mate)))liveThread.reset();
            }catch(...){liveThread.reset();}
        }
        showThread=bool(liveThread);
        return showThread;
    }
    void previewThread(const PlusThreads::Cylinder& cy,double radial,float scale)const{
        double turns=length/profile.pitch;
        Projection project(wxGetApp().plater()->get_camera());
        auto* dl=ImGui::GetBackgroundDrawList();
        ImVec2 last;
        int n=int(std::ceil(turns*72));
        for(int i=0;i<=n;++i){
            double z=length*i/n;
            double phase=cy.bore&&profile.align?profile.tolerance/profile.depth*(.46-.5*profile.crest):0;
            double a=2*PI*(z/profile.pitch-phase-profile.trim/360.);
            auto p=project(cy.center+cy.axis*z+radial*(cy.x*std::cos(a)+cy.y*std::sin(a)));
            ImVec2 cur(float(p.x()),float(p.y()));
            if(i)dl->AddLine(last,cur,cy.bore?IM_COL32(255,101,145,230):IM_COL32(255,170,75,235),1.6f*scale);
            last=cur;
        }
    }
    TriangleMesh world;
    std::vector<Segment> edges;
    Chain path;
    std::vector<Chain> picks;
    size_t segmentCount()const{
        size_t count=0;for(auto& c:picks)count+=c.size();return count;
    }
    void clearEdges(){picks.clear();path.clear();}
    void allEdges(){
        clearEdges();
        auto links=adjacency(edges);
        std::vector<bool> used(edges.size());
        for(int i=0;i<int(edges.size());++i)if(!used[i])picks.push_back(traceEdge(edges,i,links,used));
        if(!picks.empty())path=picks.front();
    }
    indexed_triangle_set combined(int n)const{
        if(picks.size()<2)return buildEdge(world,path,width,n);
        if((picks.size()==12&&segmentCount()==edges.size()) || (edges.size()==12 && segmentCount()==picks.size())){
            Eigen::Matrix3d axes;
            axes.col(0)=path.front().n.normalized();
            axes.col(2)=axes.col(0).cross(path.front().m).normalized();
            axes.col(1)=axes.col(2).cross(axes.col(0));
            Eigen::AlignedBox3d bounds;
            for(auto& p:world.its.vertices)bounds.extend((axes.transpose()*p.cast<double>()).eval());
            double volume=edgeVolume(world.its);
            if(std::abs(volume-bounds.sizes().prod())<volume*1.e-5){
                const bool all=picks.size()==12;
                std::array<unsigned,8> incident{};
                for(const auto& chain:picks){
                    const auto& edge=chain.front();
                    auto corner=[&](int id){
                        Vec3d p=axes.transpose()*world.its.vertices[id].cast<double>()-bounds.center();
                        return int(p.x()>0)+2*int(p.y()>0)+4*int(p.z()>0);
                    };
                    const int a=corner(edge.a),b=corner(edge.b);
                    incident[a]|=a^b;incident[b]|=a^b;
                }
                auto box=all?roundedBox(Vec3d::Zero(),bounds.sizes()*.5,width,n):
                             partialBox(bounds.sizes()*.5,width,n,incident);
                for(auto& v:box.vertices)v=(axes*(v.cast<double>()+bounds.center())).cast<float>().eval();
                if(validChange(box,volume,false))return box;
                if(all)return {};
            }
        }
        TriangleMesh result=world;
        for(auto& chain:picks){
            auto cut=sweep(world.its,chain,width,n);
            if(cut.indices.empty()||its_num_open_edges(cut))return {};
            TriangleMesh cutter(std::move(cut));
            if(MeshBoolean::cgal::does_self_intersect(cutter))return {};
            const double before=edgeVolume(result.its);
            if(chain.front().inner)MeshBoolean::cgal::plus(result,cutter);
            else MeshBoolean::cgal::minus(result,cutter);
            if(!validChange(result.its,before,chain.front().inner))return {};
        }
        return std::move(result.its);
    }
    std::unique_ptr<AABBMesh> raycaster;
    const ModelVolume* owner=nullptr;
    const void* vertices=nullptr;
    Transform3d pose=Transform3d::Identity();
    float width=1.f;
    int steps=12,style=0;
    bool pending=false;
    void reset(){showThread=false;liveThread.reset();previewKey.clear();mate.reset();pickHint.clear();matchBlank=true;profile={};roundWall=false;cylinder={};clearEdges();width=1.f;steps=12;style=0;}
    void clear(){
        showThread=false;liveThread.reset();previewKey.clear();mate.reset();pickHint.clear();roundWall=false;cylinder={};raycaster.reset();owner=nullptr;vertices=nullptr;world=TriangleMesh();
        clearEdges();std::vector<Segment>().swap(edges);
    }
    ModelVolume* target(Plater* pl,Transform3d& tr){
        if(!pl)return nullptr;
        int idx=threading?objectIndex:pl->get_selection().get_object_idx();
        if(idx<0||idx>=int(pl->model().objects.size()))return nullptr;
        auto obj=pl->model().objects[idx];
        if(obj->instances.size()!=1)return nullptr;
        ModelVolume* v=nullptr;
        for(auto* candidate:obj->volumes)if(candidate->is_model_part()){
            if(v)return nullptr;
            v=candidate;
        }
        if(!v)return nullptr;
        tr=obj->instances.front()->get_matrix()*v->get_matrix();
        return v;
    }
    bool matches(ModelVolume* v,const Transform3d& tr)const{
        return v && v==owner && vertices==v->mesh().its.vertices.data() && pose.matrix().isApprox(tr.matrix());
    }
    bool prepare(){
        Transform3d tr;
        auto* v=target(wxGetApp().plater(),tr);
        if(matches(v,tr))return true;
        clear();
        if(!v || v->mesh().its.indices.empty())return false;
        world=v->mesh();world.transform(tr,true);
        if(its_volume(world.its)<0)world.flip_triangles();
        edges=detect(world.its);
        raycaster=std::make_unique<AABBMesh>(world,true);
        pose=tr;owner=v;vertices=v->mesh().its.vertices.data();return true;
    }
    void pick(Vec2d pixel,double tolerance){
        if(!prepare())return;
        auto& cam=wxGetApp().plater()->get_camera();
        auto& mesh=world.its;
        Projection project(cam);
        int found=-1;
        double best=tolerance*tolerance;
        for(int i=0;i<int(edges.size());++i){
            auto& e=edges[i];
            Vec3d a=mesh.vertices[e.a].cast<double>(),b=mesh.vertices[e.b].cast<double>();
            auto p=project(a),q=project(b);
            Vec2d start(p.x(),p.y()),dir(q.x()-p.x(),q.y()-p.y());
            if(dir.squaredNorm()<1.e-6)continue;
            double u=std::clamp((pixel-start).dot(dir)/dir.squaredNorm(),0.,1.);
            Vec2d at=start+u*dir;
            double dist=(pixel-at).squaredNorm();
            if(dist>=best)continue;
            Vec3d origin,ray;
            MeshRaycaster::line_from_mouse_pos(at,Transform3d::Identity(),cam,origin,ray);
            if(ray.squaredNorm()<1.e-12)continue;
            ray.normalize();
            auto hit=raycaster->query_ray_hit(origin,ray);
            Vec3d delta=b-a,side=delta-ray*delta.dot(ray);
            double t=std::clamp((origin-a).dot(side)/std::max(1.e-14,side.squaredNorm()),0.,1.);
            if(hit.is_hit() && (a+t*delta-hit.position()).dot(ray)>std::max(.05,2./cam.get_zoom()))continue;
            best=dist;found=i;
        }
        if(threading){path=found<0?Chain{}:follow(edges,found);selectThread();return;}
        if(found<0)return;
        auto& hit=edges[found];
        auto it=std::find_if(picks.begin(),picks.end(),[&](const Chain& c){
            return std::any_of(c.begin(),c.end(),[&](const Segment& s){
                return (s.a==hit.a&&s.b==hit.b)||(s.a==hit.b&&s.b==hit.a);
            });
        });
        if(it==picks.end())picks.push_back(follow(edges,found));else picks.erase(it);
        path=picks.empty()?Chain{}:picks.front();
    }
    indexed_triangle_set tool()const{return sweep(world.its,path,width,style?steps:1);}
    void preview(float scale){
        for(const auto& chain:picks)previewChain(scale,chain);
    }
    void previewChain(float scale,const Chain& path){
        if(path.empty())return;
        auto& cam=wxGetApp().plater()->get_camera();
        auto* dl=ImGui::GetBackgroundDrawList();
        Projection project(cam);
        auto point=[&](const Vec3f& v){
            Vec3d p=v.cast<double>();auto projected=project(p);
            return ImVec2(float(projected.x()),float(projected.y()));
        };
        auto shape=sweep(world.its,path,width,style?steps:1);
        int stride=(style?steps:1)+4;
        if(shape.vertices.empty())return;
        const bool loop=path.front().a==path.back().b;
        const int rows=int(shape.vertices.size())/stride;
        // Limit samples along long rims, never across the profile: all subdivisions stay visible.
        const int step=std::max(1,(rows*(stride-2)+9999)/10000);
        std::vector<ImVec2> line;
        line.reserve(rows/step+2);
        for(int j=1;j<=stride-2;++j){
            line.clear();
            auto sample=[&](int i){
                if(j==1){
                    int id=i==int(path.size())?path.back().b:path[i].a;
                    line.push_back(point(world.its.vertices[id]));
                }else line.push_back(point(shape.vertices[i*stride+j]));
            };
            for(int i=0;i<rows;i+=step)sample(i);
            if(!loop&&(rows-1)%step)sample(rows-1);
            const bool border=j==2||j==stride-2;
            auto color=j==1?IM_COL32(255,131,67,255):border?IM_COL32(255,223,135,255):IM_COL32(255,192,103,185);
            dl->AddPolyline(line.data(),int(line.size()),color,loop?ImDrawFlags_Closed:0,
                            scale*(j==1?2.f:border?1.6f:1.f));
        }
        auto section=[&](int i){
            line.clear();
            for(int j=2;j<=stride-2;++j)line.push_back(point(shape.vertices[i*stride+j]));
            dl->AddPolyline(line.data(),int(line.size()),IM_COL32(255,220,128,220),0,scale);
        };
        int interval=std::max(1,(rows+19)/20);
        for(int i=0;i<rows;i+=interval)section(i);
        if(!loop&&(rows-1)%interval)section(rows-1);
    }
    void report(const wxString& message){
        auto* pl=wxGetApp().plater();
        if(!pl)return;
        plusNotice(message,threading?"Thread":style?"Edge / Round":"Edge / Chamfer",wxOK,pl);
    }
    wxString applyThread(){
        auto* pl=wxGetApp().plater();
        if(!pl||!current()||(pairMode&&(!mate||!mate->current())))return "Pick the circular rims again.";
        const auto fit=dimensions();
        const bool legacy=!pairMode&&!matchBlank;
        const double root=legacy?-1.:fit.root;
        if(!std::isfinite(fit.root)||fit.root<=.01||profile.tolerance>=profile.depth)return "Check diameter, thread depth and clearance.";
        struct Change {size_t idx;ModelVolume* volume;TriangleMesh mesh;};
        std::vector<Change> staged;
        auto build=[&](Editor& ed,bool both){
            Transform3d tr;
            auto* part=ed.target(pl,tr);
            if(!ed.matches(part,tr)||part->is_any_painted())return false;
            const auto& original=ed.world;
            if(its_num_open_edges(original.its)||MeshBoolean::cgal::does_self_intersect(original))return false;
            auto mesh=ed.cylinder.cut(original.its,profile,length,root);
            if(mesh.indices.empty())return false;
            if(both){
                // The first pass preserves all original vertex IDs. Re-find
                // the other strip after faces have been replaced.
                PlusThreads::Cylinder other;
                if(!other.fit(mesh,mate->path)||other.bore==ed.cylinder.bore)return false;
                mesh=other.cut(mesh,profile,length,root);
                if(mesh.indices.empty())return false;
            }
            its_merge_vertices(mesh);its_remove_degenerate_faces(mesh);its_compactify_vertices(mesh);
            if(mesh.indices.empty()||its_num_open_edges(mesh)||its_number_of_patches(mesh)!=its_number_of_patches(original.its)
                ||!(its_volume(mesh)>0))return false;
            TriangleMesh result(std::move(mesh));
            if(MeshBoolean::cgal::does_self_intersect(result))return false;
            result.transform(tr.inverse(),true);
            staged.push_back({size_t(ed.objectIndex),part,std::move(result)});
            return true;
        };
        try{
            wxBusyCursor busy;
            const bool both=mate&&mate->owner==owner;
            if(!build(*this,both)||(mate&&!both&&!build(*mate,false)))
                return "The thread would leave an invalid wall. Check the diameters, depth and length. No changes were applied.";
        }catch(const std::exception&){return "Thread generation failed. Check both rims and the wall thickness.";}
        std::vector<size_t> indices;
        Plater::TakeSnapshot snapshot(pl,pairMode?"Thread pair":"Thread");
        for(auto& change:staged){
            auto* part=change.volume;
            part->reset_extra_facets();part->set_mesh(std::move(change.mesh));part->set_new_unique_id();
            part->calculate_convex_hull();part->invalidate_convex_hull_2d();
            auto* obj=pl->model().objects[change.idx];
            obj->sync_painted_modifiers();obj->invalidate_bounding_box();
            indices.push_back(change.idx);
        }
        pl->changed_objects(indices);
        return {};
    }
    wxString apply(){
        if(threading)return applyThread();
        auto* pl=wxGetApp().plater();
        Transform3d tr;
        auto* vol=target(pl,tr);
        if(!matches(vol,tr)||path.empty()||vol->is_any_painted())return "Select an edge on a single unpainted solid.";
        int idx=pl->get_selection().get_object_idx();
        const wxString error=style?
            "This radius and segment count did not produce a valid mesh. Try a different radius, fewer segments or another edge.":
            "This width did not produce a valid mesh. Try a different width or another edge.";
        try{
            wxBusyCursor busy;
            if(its_num_open_edges(world.its))return "The model has open edges. Repair the mesh before continuing.";
            if(MeshBoolean::cgal::does_self_intersect(world))return "The model has intersecting faces. Repair the mesh before continuing.";
            auto mesh=combined(style?steps:1);
            if(mesh.indices.empty())return error;
            TriangleMesh result(std::move(mesh));
            result.transform(tr.inverse(),true);
            Model temp;auto* copy=temp.add_object(*pl->model().objects[idx]);
            const auto& volumes=pl->model().objects[idx]->volumes;
            auto* part=copy->volumes.at(std::find(volumes.begin(),volumes.end(),vol)-volumes.begin());
            part->reset_extra_facets();part->set_mesh(std::move(result));part->calculate_convex_hull();
            copy->sync_painted_modifiers();
            copy->invalidate_bounding_box();
            Plater::TakeSnapshot snapshot(pl,style?"Round edge":"Chamfer edge");
            pl->apply_cut_object_to_model(idx,temp.objects);
            return {};
        }catch(const std::exception&){return error;}
    }
};
static Editor editor;
}
