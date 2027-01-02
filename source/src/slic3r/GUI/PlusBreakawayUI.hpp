#pragma once
#include "libslic3r/PlusBreakaway.hpp"
#include "libslic3r/TriangleMeshSlicer.hpp"
#include "libslic3r/PresetBundle.hpp"
#include "GLModel.hpp"
#include "GLShader.hpp"
#include "ImGuiWrapper.hpp"
#include "GUI_App.hpp"
#include "Plater.hpp"
#include "PlusToolSlider.hpp"

namespace Slic3r::GUI::PlusBreakawayUI {
inline void controls(Breakaway::Settings &s, bool available)
{
    auto *ui = wxGetApp().imgui();
    ui->disabled_begin(!available);
    ImGui::Checkbox("Breakaway", &s.enabled);
    ui->disabled_end();
    if (!available || !s.enabled) return;
    const auto &config = wxGetApp().preset_bundle->prints.get_edited_preset().config;
    const double layer = std::clamp(config.opt_float("layer_height"), .01, 2.);
    const int limit = std::clamp(int(4.0/layer),1,20);
    int layers = std::clamp(int(std::lround(s.height/layer)),1,limit);
    char height[32];
    std::snprintf(height,sizeof height, "%.3g mm",layers*layer);
    plusToolSlider("Interface Height",&layers,1,limit,height);
    s.height=layers*layer;
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%d x %.3g mm",layers,layer);
    plusToolSlider("Dot Count",&s.count,1,400);
    float d=float(s.diameter);
    plusToolSlider("Dot Diameter",&d,.3f,4.f,"%.2f mm");
    s.diameter=std::round(double(d)*100.)*.01;
    int mode=s.outer?0:1;
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Placement");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(std::max(1.f,ImGui::GetContentRegionAvail().x));
    if (ImGui::Combo("##BreakawayPlacement",&mode,"Outer Wall Only\0Entire Top Surface\0")) s.outer=mode==0;
}

inline bool preview(const ModelObject &o, int idx, double z, const Breakaway::Settings &s,
                    const Vec3d &offset=Vec3d::Zero(), bool array=false, double angle_z=0.)
{
    if (!s.enabled || idx<0 || size_t(idx)>=o.instances.size()) return false;
    const auto &pose=o.instances[idx]->get_matrix();
    // Invalidate sections on mesh and transform changes, not on camera motion,
    // a slider change or a new translated/rotated copy of the same stack.
    struct Cache {
        std::string signature;
        ExPolygons contact;
        Breakaway::Settings last;
        GLModel marker;
        bool valid=false;
    };
    static Cache cache;
    std::ostringstream key;
    key << std::setprecision(15) << o.id().id << ' ' << array << ' ' << z << ' ' << pose.matrix();
    for (const auto *v:o.volumes)
        key << ' ' << v->id().id << ' ' << &v->mesh() << ' ' << v->get_matrix().matrix();
    if (cache.signature!=key.str()) {
        cache.signature=key.str();
        cache.last.enabled=false;
        cache.contact.clear();
        const auto bounds=o.instance_bounding_box(idx);
        const double delta=std::min(.01, bounds.size().z()*.01);
        const float lo=float(z-delta), hi=float((array?bounds.min.z():z)+delta);
        const std::vector<float> zs {std::min(lo,hi), std::max(lo,hi)};
        Polygons solids[2], holes[2];
        for (auto *v:o.volumes) {
            if (!v->is_model_part() && !v->is_negative_volume()) continue;
            MeshSlicingParamsEx p;
            p.trafo=pose*v->get_matrix();
            auto slices=slice_mesh_ex(v->mesh().its,zs,p);
            if (slices.size()!=2) continue;
            for (int i=0;i<2;++i)
                polygons_append(v->is_model_part()?solids[i]:holes[i],to_polygons(slices[i]));
        }
        cache.contact=intersection_ex(diff(union_(solids[0]),holes[0]),diff(union_(solids[1]),holes[1]));
    }
    const auto &last=cache.last;
    if (!last.enabled || last.outer!=s.outer || last.diameter!=s.diameter || last.count!=s.count || last.height!=s.height) {
        cache.last=s;
        cache.marker.reset();
        auto dots=Breakaway::distribute(cache.contact,s);
        cache.valid=!dots.empty();
        if (!cache.valid) return false;
        // A single transient GL overlay for all contacts, never a ModelVolume.
        GLModel::Geometry g;
        g.format={GLModel::Geometry::EPrimitiveType::Triangles,GLModel::Geometry::EVertexLayout::P3};
        unsigned base=0;
        constexpr int edges=20;
        for (auto &point:dots) {
            const float x=unscale<float>(point.x()), y=unscale<float>(point.y());
            for(int i=0;i<edges;++i) {
                double a=(2.*PI*i)/edges;
                const float u=x+float(.5*s.diameter*std::cos(a)), v=y+float(.5*s.diameter*std::sin(a));
                g.add_vertex(Vec3f(u,v,float(z)));
                g.add_vertex(Vec3f(u,v,float(z+s.height)));
            }
            for(unsigned i=0;i<edges;++i) {
                const unsigned j=base+i*2, k=base+((i+1)%edges)*2;
                g.add_triangle(j,k,j+1); g.add_triangle(k,k+1,j+1);
                if (i>0 && i+1<edges) {
                    g.add_triangle(base,k,j);
                    g.add_triangle(base+1,j+1,k+1);
                }
            }
            base+=edges*2;
        }
        cache.marker.init_from(std::move(g));
        cache.marker.set_color(ColorRGBA(1.f,.33f,.49f,1.f));
    }
    if (!cache.valid) return false;
    if (auto *shader=wxGetApp().get_shader("flat")) {
        const auto &camera=wxGetApp().plater()->get_camera();
        Transform3d t=Transform3d::Identity();
        t.translate(offset+pose.translation()).rotate(Eigen::AngleAxisd(angle_z,Vec3d::UnitZ())).translate(-pose.translation());
        shader->start_using();
        shader->set_uniform("projection_matrix",camera.get_projection_matrix());
        const Transform3d view=camera.get_view_matrix()*t;
        shader->set_uniform("view_model_matrix",view);
        cache.marker.render();
        shader->stop_using();
    }
    return true;
}
}
