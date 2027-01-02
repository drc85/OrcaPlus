#pragma once
#include "PlusColorBrushRow.hpp"
#include "PlusStampApply.hpp"

namespace Slic3r::GUI::CreatorBrush {
struct Selector : TriangleSelectorPatch {
    using TriangleSelectorPatch::TriangleSelectorPatch;
    bool selected(int i)const{return !m_triangles[i].is_split()&&m_triangles[i].get_state()==EnforcerBlockerType::ENFORCER;}
    // Orca's cursor/visibility tests identify the connected patch. A touched
    // triangle is just a candidate: the actual footprint is sampled below.
    std::vector<unsigned char> seen;
    std::vector<int> queue;
    template<class Visit>
    void candidates(int seed, int count, const TriangleSelector::Cursor& cursor, int bandWidth, Visit visit) {
        if (bandWidth) {
            // All faces of one loft row span the same Z interval.
            for (int i=0; i<count; i+=bandWidth)
                if (cursor.is_edge_inside_cursor(m_triangles[i], m_vertices))
                    for (int j=i; j<i+bandWidth; ++j) visit(j);
            return;
        }
        seen.assign(count, 0);
        queue.clear();
        queue.push_back(seed);
        seen[seed]=1;
        for (size_t j=0; j<queue.size(); ++j) {
            const int i=queue[j];
            const auto& tri=m_triangles[i];
            if (i!=seed && !cursor.vertices_inside(tri, m_vertices) &&
                !cursor.is_pointer_in_triangle(tri, m_vertices) &&
                !cursor.is_edge_inside_cursor(tri, m_vertices))
                continue;
            visit(i);
            for (int n:m_neighbors[i]) {
                if (n<0 || n>=count || seen[n]) continue;
                seen[n]=1;
                if (cursor.is_facet_visible(n, m_face_normals)) queue.push_back(n);
            }
        }
    }
};
struct Stroke {
    TriangleMesh mesh;
    std::unique_ptr<AABBMesh> ray;
    PlusVaseGeometry::Skin skin;
    Vec2d last=Vec2d::Constant(-1.e6);
    std::unique_ptr<Selector> patch;
    std::vector<unsigned char> samples;
    Vec3f previous=Vec3f::Zero();
    bool joined=false, erasing=false;

    // Scan the loft's two triangle orientations on a 2x2 subpixel grid.
    // Interpolate across the actual facet in 3D, not a projected cylinder.
    // Keep U unwrapped while interpolating, including hard ribs and the seam.
    void raster(int i, const TriangleSelector::Cursor& cursor, PlusMasks::Field& out, bool& changed,
                const std::vector<double>& shift) {
        const int col=(i/2)%skin.n, row=i/2/skin.n;
        const auto& face=mesh.its.indices[i];
        const Vec3f& a=mesh.its.vertices[face[0]];
        const Vec3f& b=mesh.its.vertices[face[1]];
        const Vec3f& c=mesh.its.vertices[face[2]];
        const bool upper=(i&1)!=0;
        const int w=2*out.w, h=2*out.h;
        const double ua=skin.coord(col,row)+shift[row];
        const double ub=skin.coord(col+1,row+int(upper))+shift[row+int(upper)];
        const double uc=skin.coord(col+int(!upper),row+1)+shift[row+1];
        const int start=int(std::ceil(double(row)*h/skin.rows-.5));
        const int end=int(std::ceil(double(row+1)*h/skin.rows-.5));
        for (int y=start; y<end; ++y) {
            const double v=(y+.5)*skin.rows/h-row;
            const double left=(1.-v)*ua+v*uc;
            const double right=upper ? (1.-v)*ua+v*ub : (1.-v)*ub+v*uc;
            if (right<=left) continue;
            const float vf=float(v);
            const Vec3f p=(1.f-vf)*a+vf*c;
            const Vec3f q=upper ? Vec3f((1.f-vf)*a+vf*b) : Vec3f((1.f-vf)*b+vf*c);
            // Equal sample centres on both sides of U=0/1 must round to the same edge.
            constexpr double edgeEpsilon=1.e-8;
            const int x0=int(std::ceil(left*w-.5-edgeEpsilon)), x1=int(std::ceil(right*w-.5-edgeEpsilon));
            for (int x=x0; x<x1; ++x) {
                const int wrapped=(x%w+w)%w;
                const int idx=(out.h-1-y/2)*out.w+wrapped/2;
                // Each sample contributes once across shared edges and every
                // overlapping dab of this stroke, including Shift-erase.
                const unsigned char bit=static_cast<unsigned char>(1u<<((wrapped&1)+2*(y&1)));
                if (samples[idx]&bit) continue;
                const float f=float(((x+.5)/w-left)/(right-left));
                if (!cursor.is_mesh_point_inside(p+f*(q-p))) continue;
                samples[idx]|=bit;
                const int delta=samples[idx]==15 ? 63 : 64;
                auto& value=out.data[idx];
                const int next=std::clamp(int(value)+(erasing?-delta:delta),0,255);
                if (value!=next) {
                    value=static_cast<unsigned char>(next);
                    changed=true;
                }
            }
        }
    }

    template<class Pick>
    bool brush(const PlusVaseGeometry& shape, PlusMasks::Field& field, wchar_t tool, float radius,
               float height, const Vec2d& pixel, const Vec3f& eye, double zoom, Pick pick) {
        const bool erase=ImGui::GetIO().KeyShift;
        if (erase!=erasing) {
            joined=false;
            erasing=erase;
            samples.clear();
        }
        const double distance=(pixel-last).norm();
        if (joined && distance<.25) return false;
        const bool band=tool==ImGui::HeightRangeIcon;
        // Recast intermediate points along rapid drags on curved surfaces.
        // Capsules bridge adjacent hits, but a miss breaks the stroke.
        const int steps=joined ? std::clamp(int(std::ceil(distance/std::max(5.,(band?height:radius)*zoom))),1,64) : 1;
        const Vec2d from=last;
        last=pixel;
        bool changed=false;
        PlusMasks::Field flat;
        PlusMasks::Field* dest=nullptr;
        std::vector<double> shift;
        for (int s=1; s<=steps; ++s) {
            auto hit=s==steps ? pick(pixel) : pick(from+(pixel-from)*(double(s)/steps));
            if (!hit.is_hit() || hit.face()>=2*skin.n*skin.rows) {
                joined=false;
                continue;
            }
            if (!patch) patch=std::make_unique<Selector>(mesh);
            if (!dest) {
                // Use about eight texels/mm within the existing UV1 size limit.
                // Flatten transformed imports only once, on an actual edit.
                const int w=std::clamp(std::max({field.w,skin.n*3,int(std::ceil(8.*PI*shape.diameter))}),512,2048);
                const int h=std::clamp(std::max({field.h,skin.rows*3,int(std::ceil(8.*shape.height))}),256,2048);
                dest=&field;
                if (field.w!=w || field.h!=h || !field.valid() || field.invert || field.array ||
                    field.scale!=1 || field.x!=0 || field.y!=0 || field.rotation!=0) {
                    flat.w=w; flat.h=h; flat.threshold=field.threshold;
                    flat.data.resize(size_t(w)*h);
                    if (field.valid() && (field.invert || std::any_of(field.data.begin(),field.data.end(),[](unsigned char v){return v!=0;})))
                        for (int y=0; y<h; ++y) for (int x=0; x<w; ++x)
                            flat.data[y*w+x]=static_cast<unsigned char>(std::lround(255*field.sample((x+.5)/w,(y+.5)/h)));
                    dest=&flat;
                }
                samples.resize(size_t(w)*h,0);
                shift.resize(skin.rows+1);
                for (int j=0; j<=skin.rows; ++j) {
                    shift[j]=shape.maskCoordinate(0.,double(j)/skin.rows,8);
                    if (j) shift[j]-=std::round(shift[j]-shift[j-1]);
                }
            }
            const Vec3f p=hit.position().template cast<float>();
            const auto type=tool==ImGui::SphereButtonIcon ? TriangleSelector::SPHERE : TriangleSelector::CIRCLE;
            const Transform3d tr=Transform3d::Identity();
            const TriangleSelector::ClippingPlane clip;
            std::unique_ptr<TriangleSelector::Cursor> cur;
            if (band) {
                const float z0=joined ? std::min(p.z(),previous.z()) : p.z();
                const float span=joined ? std::abs(p.z()-previous.z()) : 0.f;
                cur=TriangleSelector::SinglePointCursor::cursor_factory(z0,eye,height+span,tr,clip);
            } else if (joined && (p-previous).squaredNorm()>1.e-10f &&
                       (p-previous).cross(eye-p).squaredNorm()>1.e-12f) {
                cur=TriangleSelector::DoublePointCursor::cursor_factory(p,previous,eye,radius,type,tr,clip);
            } else {
                cur=TriangleSelector::SinglePointCursor::cursor_factory(p,eye,radius,type,tr,clip);
            }
            patch->candidates(hit.face(),2*skin.n*skin.rows,*cur,band ? 2*skin.n : 0,[&](int i) {
                raster(i,*cur,*dest,changed,shift);
            });
            previous=p;
            joined=true;
        }
        if (changed) {
            if (dest==&flat) field=std::move(flat);
            field.surface.clear();
        }
        return changed;
    }

    bool begin(const PlusVaseGeometry& shape){
        if(!shape.supportsFacets())return false;
        try{
            mesh=TriangleMesh(shape.build(true,&skin));
            if(!skin.n||!skin.rows||size_t(2*skin.n*skin.rows)>mesh.its.indices.size())return false;
            ray=std::make_unique<AABBMesh>(mesh,true);
            return true;
        }catch(const std::exception&){return false;}
    }
    bool paint(PlusVaseGeometry& shape,PlusMasks::Field& field,wchar_t tool,float radius,float height,float angle,bool gap,const Vec2d& pixel){
        auto* pl=wxGetApp().plater();
        auto* plate=pl->get_partplate_list().get_curr_plate();
        if(!plate||!ray)return false;
        auto& cam=pl->get_camera();

        const Vec3d center=plate->get_center_origin();
        auto pick=[&](const Vec2d& pos){
            Vec3d origin,dir;
            MeshRaycaster::line_from_mouse_pos(pos,Transform3d::Identity(),cam,origin,dir);
            return ray->query_ray_hit(origin-center,dir.normalized());
        };
        if(!gap&&!PlusStamp::active(&field)&&
           (tool==ImGui::CircleButtonIcon||tool==ImGui::SphereButtonIcon||tool==ImGui::HeightRangeIcon)) {
            return brush(shape,field,tool,radius,height,pixel,(cam.get_position()-center).cast<float>(),cam.get_zoom(),pick);
        }
        if(!gap&&(pixel-last).norm()<1.5)return false;
        last=pixel;
        auto hit=pick(pixel);
        if(!gap&&(!hit.is_hit()||hit.face()>=2*skin.n*skin.rows))return false;
        if(!gap&&PlusStamp::active(&field)){
            skin.visit([&](int i,double u,double t){
                if(i==hit.face()){
                    PlusStamp::creatorX=float(shape.maskCoordinate(u,t,8));PlusStamp::creatorY=float(1-t);
                    PlusStamp::creatorClick=true;
                }
            });
            return false;
        }
        Selector selection(mesh);
        using E=EnforcerBlockerType;
        const E state=ImGui::GetIO().KeyShift?E::NONE:E::ENFORCER;
        std::vector<unsigned char> before(2*skin.n*skin.rows);
        skin.visit([&](int i,double u,double t){
            if(field.sample(shape.maskCoordinate(u,t,8),1-t)*255>=field.threshold){
                selection.set_facet(i,E::ENFORCER);before[i]=1;
            }
        });
        if(gap){
            selection.update_triangles_per_patch();selection.update_selector_triangles();
        }else{
            const Vec3f p=hit.position().cast<float>();
            TriangleSelector::ClippingPlane clip;
            if(tool==ImGui::TriangleButtonIcon)selection.set_facet(hit.face(),state);
            else if(tool==ImGui::FillButtonIcon){
                selection.bucket_fill_select_triangles(p,hit.face(),clip,angle,true,true);
                selection.seed_fill_apply_on_triangles(state);
            }
        }
        // Project only modified preview facets into the loft's own coordinates.
        bool changed=false;
        PlusMasks::Field out;
        auto prepare=[&]{
            out.threshold=field.threshold;
            out.w=std::clamp(std::max(field.w,skin.n*3),512,2048);
            out.h=std::clamp(std::max(field.h,skin.rows*3),256,2048);
            out.data.reserve(size_t(out.w)*out.h);
            for(int y=0;y<out.h;++y)for(int x=0;x<out.w;++x)
                out.data.push_back((unsigned char)(255*field.sample((x+.5)/out.w,(y+.5)/out.h)));
        };
        skin.visit([&](int i,double u,double t){
            const bool now=selection.selected(i);
            if(now==bool(before[i]))return;
            if(!changed){prepare();changed=true;}
            int col=(i/2)%skin.n,row=i/2/skin.n;
            double lo=skin.coord(col,row),hi=skin.coord(col+1,row+1);
            double third=skin.coord(col+(i%2==0),row+(i%2));
            int nx=std::max(2,int(std::ceil((std::max({lo,hi,third})-std::min({lo,hi,third}))*out.w)));
            int ny=std::max(2,(out.h+skin.rows-1)/skin.rows);
            auto mark=[&](double s,double z){
                double k=shape.maskCoordinate(s-std::floor(s),z,8);
                int x=std::clamp(int(k*out.w),0,out.w-1),y=std::clamp(int((1-z)*out.h),0,out.h-1);
                out.data[y*out.w+x]=now?255:0;
            };
            for(int y=0;y<ny;++y)for(int x=0;x<nx;++x){
                double a=(x+.5)/nx,b=(y+.5)/ny;
                if((i%2==0&&a<b)||(i%2&&a>=b))continue;
                mark(lo*(1-std::max(a,b))+hi*std::min(a,b)+third*std::abs(a-b),(row+b)/skin.rows);
            }
            mark(u,t);
        });
        if(changed)field=std::move(out);
        return changed;
    }
};
static std::unique_ptr<Stroke> stroke;
static bool colorView=false,editing=false,panelOpen=false;
static bool pendingPress=false;
static Vec2d pressPixel=Vec2d::Zero();
static wchar_t tool=ImGui::CircleButtonIcon;
static float radius=3,height=2,angle=30;
}
