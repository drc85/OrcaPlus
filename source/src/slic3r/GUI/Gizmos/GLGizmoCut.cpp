#include "../PlusStampScroll.hpp"
#include "PlusStrokeSmoothing.hpp"
#include "../OrcaPlusToolPanel.hpp"
#include "GLGizmoCut.hpp"
#include "PlusColorSplit.hpp"
#include <wx/filedlg.h>
#include <wx/file.h>
#include <wx/filename.h>
#include <wx/image.h>
#include "../PlusSvgLibrary.hpp"
#include "nanosvg/nanosvg.h"
#include "nanosvg/nanosvgrast.h"
#include "libslic3r/MeshBoolean.hpp"
#include "libslic3r/Emboss.hpp"
#include "libslic3r/CutSurface.hpp"
#include "libslic3r/Tesselate.hpp"
#include "libslic3r/IntersectionPoints.hpp"
#include "libslic3r/PlusSurfaceSplit.hpp"
#include <atomic>
#include <future>
#include "slic3r/GUI/SyntheticInput.hpp"
#include "slic3r/GUI/GLCanvas3D.hpp"
#include "slic3r/GUI/GUI_Colors.hpp"

#include <cmath>
#include <cstddef>
#include <Standard_Real.hxx>
#include <cereal/archives/binary.hpp>
#include <cassert>
#include <cstdlib>
#include <functional>
#include <Eigen/Geometry>
#include <boost/log/trivial.hpp>
#include <glad/gl.h>

#include <algorithm>
#include "libslic3r/Color.hpp"
#include "libslic3r/libslic3r.h"
#include <string>
#include "slic3r/GUI/GLModel.hpp"
#include "slic3r/GUI/OpenGLManager.hpp"
#include "libslic3r/Point.hpp"
#include <utility>
#include "slic3r/GUI/Gizmos/GLGizmoBase.hpp"
#include "libslic3r/Model.hpp"
#include "libslic3r/BoundingBox.hpp"
#include "libslic3r/Geometry.hpp"
#include <wx/intl.h>
#include <imgui.h>
#include <vector>
#include "slic3r/GUI/GUI.hpp"
#include "slic3r/GUI/SceneRaycaster.hpp"
#include <memory>
#include <optional>
#include "slic3r/GUI/3DScene.hpp"
#include "libslic3r/Config.hpp"
#include "libslic3r/Line.hpp"
#include <wx/string.h>
#include <wx/utils.h>
#include "libslic3r/TriangleMesh.hpp"
#include "slic3r/GUI/MeshUtils.hpp"
#include "libslic3r/CutUtils.hpp"
#include "libslic3r/AABBMesh.hpp"
#include <wx/busycursor.h>
#include <sstream>
#include <ios>
#include <iomanip>
#include "libslic3r/ObjectID.hpp"
#include <wx/debug.h>
#include "libslic3r/Utils.hpp"
#include "libslic3r/enum_bitmask.hpp"
#include "slic3r/GUI/Widgets/ProgressDialog.hpp"
#include "slic3r/GUI/GUI_Utils.hpp"
#include <wx/progdlg.h>
#include "slic3r/GUI/Gizmos/GLGizmosCommon.hpp"

#include "slic3r/GUI/GUI_App.hpp"
#include "slic3r/GUI/PlusNotice.hpp"
#include "slic3r/GUI/Shortcuts.hpp"
#include "slic3r/GUI/Plater.hpp"
#include "slic3r/GUI/Gizmos/GizmoObjectManipulation.hpp"
#include "slic3r/GUI/format.hpp"
#include "slic3r/Utils/UndoRedo.hpp"
#include "libslic3r/AppConfig.hpp"
#include "GLGizmoUtils.hpp"
#include "../PlusPointDelete.hpp"
#include "../PlusCurveEdit.hpp"
#include "../PlusSurfaceConnector.hpp"
#include "libslic3r/Tesselate.hpp"
#include "libslic3r/ClipperUtils.hpp"

#include "imgui/imgui_internal.h"
#include "slic3r/GUI/MsgDialog.hpp"
#include "FixModelByCgal.hpp"
#include "slic3r/GUI/Camera.hpp"
#include "slic3r/GUI/GLSelectionRectangle.hpp"
#include "slic3r/GUI/GLShader.hpp"
#include "slic3r/GUI/GUI_ObjectList.hpp"
#include "slic3r/GUI/Gizmos/GLGizmosManager.hpp"
#include "slic3r/GUI/I18N.hpp"
#include "slic3r/GUI/ImGuiWrapper.hpp"
#include "slic3r/GUI/PartPlate.hpp"
#include "slic3r/GUI/Selection.hpp"
#include <wx/defs.h>

#include "libslic3r/TriangleSelector.hpp"
#include <set>
#include "slic3r/GUI/PlusThread.hpp"
#include <wx/file.h>

#include "../PlusToolSlider.hpp"

#include "../PlusStampApply.hpp"
#include "../PlusThreadProfiles.hpp"

#include "../PlusMaskUI.hpp"
#include "PlusMaskOffset.hpp"
#include "PlusMaskThumbnail.hpp"
#include "../PlusBreakawayUI.hpp"
namespace Slic3r {
namespace GUI {

// PLUS view-aligned cutters. Handles use viewport pixels, the solid uses volume coordinates.
namespace {
struct PlusShapeCut {
    Breakaway::Settings breakaway;
    bool breakaway_ready = false;

    bool accepts_breakaway(const ModelObject *object, const Transform3d &plane) const
    {
        if (!object || areaEnabled || !object->cut_connectors.empty() || Breakaway::has(*object) ||
            std::hypot(plane(0, 2), plane(1, 2)) > 1e-7 || wxGetApp().plater()->printer_technology() != ptFFF)
            return false;
        // KeepAsParts leaves modifiers intact. Raising just the solid above
        // a modifier that spans the interface would change the printed shape.
        return std::all_of(object->volumes.begin(), object->volumes.end(), [](const ModelVolume *v) {
            return v->is_model_part() && !v->is_cut_connector();
        });
    }

    int mode=0,drag=-1;
    int grooveGrip=-1;
    double grooveStart=0;
    Vec2d grooveDown=Vec2d::Zero();
    Vec2d groovePosition(const Vec3d& center,int axis,float scale,float width,float depth)const{
        auto& cam=wxGetApp().plater()->get_camera();
        Vec2d p=screen(center,cam);
        p.x()+=scale*48.+width*cam.get_zoom()*.5;
        p.y()+=scale*36.+depth*cam.get_zoom()*.5;
        if(axis==0)p.y()-=scale*23.;else p.x()-=scale*23.;
        return p;
    }
    bool fixedMode=false;
    int depthMode=0;
    float startOffset=0,cutDepth=5,sectionAngle=0;
    std::optional<Vec3d> faceOrigin;
    std::optional<Camera> projection;
    void showCutTarget(GLCanvas3D& canvas)const{
        auto& sel=canvas.get_selection();
        int i=sel.get_object_idx();
        auto& objects=wxGetApp().plater()->model().objects;
        if((!supportedShape()&&!PlusToolPanel::splitActive)||i<0||size_t(i)>=objects.size()){canvas.toggle_model_objects_visibility(true);return;}
        canvas.toggle_model_objects_visibility(false);
        canvas.toggle_model_objects_visibility(true,objects[i],sel.get_instance_idx());
    }
    bool supportedShape()const{return (mode>=1&&mode<=4)||mode==6;}
    bool onFace()const{return supportedShape()&&fixedMode;}
    bool limited()const{return supportedShape()&&(fixedMode||projection.has_value())&&depthMode==1;}
    const Camera& cutCamera()const{return supportedShape()&&projection?*projection:wxGetApp().plater()->get_camera();}
    bool inspecting()const{
        const Camera& cam=wxGetApp().plater()->get_camera();
        return projection&&supportedShape()&&(!projection->get_view_matrix().matrix().isApprox(cam.get_view_matrix().matrix(),1.e-6)||
            !projection->get_projection_matrix().matrix().isApprox(cam.get_projection_matrix().matrix(),1.e-6));
    }
    void interval(double& lo,double& hi)const{
        if(!limited()){lo-=1;hi+=1;return;}
        lo=(onFace()&&faceOrigin?cutCamera().get_dir_forward().dot(*faceOrigin):lo)+startOffset;
        hi=lo+cutDepth;
    }
    bool pickSurface(const Vec2d& p){
        auto* pl=wxGetApp().plater();
        int id=pl->get_selection().get_object_idx();
        if(id<0||size_t(id)>=pl->model().objects.size())return false;
        auto* obj=pl->model().objects[id];
        if(obj->volumes.size()!=1||obj->instances.size()!=1)return false;
        auto* part=obj->volumes.front();
        Transform3d pose=obj->instances.front()->get_matrix()*part->get_matrix();
        auto& cam=pl->get_camera();
        Vec3f hit,n;
        MeshRaycaster ray(part->mesh());
        if(!ray.closest_hit(p,pose,cam,hit,n))return false;
        Vec3d normal=(pose.linear().inverse().transpose()*n.cast<double>()).normalized();
        if(!normal.allFinite())return false;
        if(normal.dot(cam.get_dir_forward())>0)normal=-normal;
        faceOrigin=pose*hit.cast<double>();
        Vec3d up=std::abs(normal.z())>.99?Vec3d::UnitY():Vec3d::UnitZ();
        double dist=cam.get_distance();
        cam.set_type(Camera::EType::Ortho);
        cam.look_at(*faceOrigin+dist*normal,*faceOrigin,up);
        warning.clear();
        return true;
    }
    void volumePreview()const{
        auto* pl=wxGetApp().plater();
        int id=pl->get_selection().get_object_idx();
        if(id<0||size_t(id)>=pl->model().objects.size())return;
        auto* obj=pl->model().objects[id];
        if(obj->volumes.size()!=1||obj->instances.size()!=1||points.size()<3)return;
        auto* part=obj->volumes.front();
        const auto& cam=cutCamera();const auto& current=pl->get_camera();
        Vec3d normal=cam.get_dir_forward();
        Transform3d pose=obj->instances.front()->get_matrix()*part->get_matrix();
        double lo=1e30,hi=-1e30;
        for(auto& v:part->mesh().its.vertices){
            double z=normal.dot(pose*v.cast<double>());lo=std::min(lo,z);hi=std::max(hi,z);
        }
        interval(lo,hi);
        auto* dl=ImGui::GetBackgroundDrawList();
        std::vector<ImVec2> corners;
        for(double z:{lo,hi})for(auto& p:points){
            Vec3d o,d;MeshRaycaster::line_from_mouse_pos(p,Transform3d::Identity(),cam,o,d);
            double den=normal.dot(d);if(std::abs(den)<1.e-10)return;
            Vec2d q=screen(o+d*((z-normal.dot(o))/den),current);
            if(!q.allFinite())return;
            corners.emplace_back(float(q.x()),float(q.y()));
        }
        int n=int(points.size());
        for(int i=0;i<n;++i){
            int j=(i+1)%n;
            auto col=IM_COL32(255,154,75,220);
            {
                dl->AddTriangleFilled(corners[i],corners[j],corners[j+n],IM_COL32(255,154,75,25));
                dl->AddTriangleFilled(corners[i],corners[j+n],corners[i+n],IM_COL32(255,154,75,25));
                if(i%std::max(1,n/12)==0)dl->AddLine(corners[i],corners[i+n],col);
                dl->AddLine(corners[i+n],corners[j+n],col,1.5f);
            }
            dl->AddLine(corners[i],corners[j],col,1.5f);
        }
    }
    void shapeControls(GLCanvas3D& canvas){
        auto* pl=wxGetApp().plater();
        auto& cam=pl->get_camera();
        float span=(ImGui::GetContentRegionAvail().x-2.f)*.5f;
        for(int i=0;i<2;++i){
            if(i)ImGui::SameLine(0,2);
            bool active=fixedMode==bool(i);
            ImGui::PushStyleColor(ImGuiCol_Button,active?IM_COL32(255,154,116,255):IM_COL32(65,65,72,255));
            ImGui::PushStyleColor(ImGuiCol_Text,active?IM_COL32(30,30,34,255):IM_COL32_WHITE);
            if(ImGui::Button(i?"Face Based":"View Based",{span,0})&&!active){
                clear();fixedMode=i!=0;
                if(fixedMode)cam.set_type(Camera::EType::Ortho);
                canvas.set_as_dirty();
            }
            ImGui::PopStyleColor(2);
        }
        if(onFace()){
            if(!faceOrigin)ImGui::TextWrapped("Click the model to define the cutting plane.");
            else if(ImGui::Button("Pick another face"))clear();
        }else{
            static const char* labels[]={"Free","Front","Top","Side"};
            static const char* views[]={nullptr,"front","top","right"};
            for(int i=0;i<4;++i){
                if(i)ImGui::SameLine();
                ImGui::PushItemFlag(ImGuiItemFlags_Disabled,projection.has_value());
                if(projection)ImGui::PushStyleVar(ImGuiStyleVar_Alpha,.45f);
                if(ImGui::Button(labels[i])){
                    if(i)pl->select_view(views[i]);
                    else projection.reset();
                    canvas.set_as_dirty();
                }
                if(projection)ImGui::PopStyleVar();
                ImGui::PopItemFlag();
            }
            ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Button,projection?IM_COL32(222,55,70,255):IM_COL32(152,45,57,255));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered,IM_COL32(242,75,84,255));
            if(ImGui::Button(projection?"Unlock":"Lock")){
                if(projection){cam=*projection;projection.reset();}
                else projection=cam;
                lastRays.clear();pins.clear();areaEnabled=false;
                canvas.set_as_dirty();
            }
            ImGui::PopStyleColor(2);
            if(ImGui::IsItemHovered())ImGui::SetTooltip("%s",projection?"Return to the drawing view and release the contour.":"Fix the contour to this view while orbiting the model.");
        }
        if(projection){
            if(ImGui::Button("Edit contour")){cam=*projection;canvas.set_as_dirty();}
        }
        if(fixedMode||projection){
        ImGui::SetNextItemWidth(-1);
        if(ImGui::Combo("##depthMode",&depthMode,"Through All\0Limited Depth\0")){lastRays.clear();pins.clear();areaEnabled=false;canvas.set_as_dirty();}
        if(limited()){
            ImGui::TextDisabled(onFace()?"From picked surface":"From front of model");
            bool depthChanged=plusToolSlider("Start offset",&startOffset,-200.f,200.f,"%.2f mm",ImGuiSliderFlags_AlwaysClamp);
            depthChanged|=plusToolSlider("Cut depth",&cutDepth,.01f,500.f,"%.2f mm",ImGuiSliderFlags_AlwaysClamp);
            if(depthChanged)canvas.set_as_dirty();
        }
        }
        if(!points.empty()&&projection){
            double mm=1./std::max(.0001,double(projection->get_zoom()));
            Vec2d mid=center(),lo=points.front(),hi=lo;
            for(auto& p:points){lo=lo.cwiseMin(p);hi=hi.cwiseMax(p);}
            Vec2d size=(hi-lo)*mm;
            float w=float(size.x()),h=float(size.y()),old=sectionAngle;
            float x=float((mid.x()-projection->get_viewport()[2]*.5)*mm);
            float y=float((mid.y()-projection->get_viewport()[3]*.5)*mm);
            float x0=x,y0=y;
            bool change=plusToolSlider("Offset X",&x,-500.f,500.f,"%.2f mm");
            change|=plusToolSlider("Offset Y",&y,-500.f,500.f,"%.2f mm");
            change|=plusToolSlider("Width",&w,.1f,600.f,"%.2f mm",ImGuiSliderFlags_AlwaysClamp);
            change|=plusToolSlider("Height",&h,.1f,600.f,"%.2f mm",ImGuiSliderFlags_AlwaysClamp);
            change|=plusToolSlider("Angle",&sectionAngle,-180.f,180.f,"%.1f deg");
            if(change&&size.minCoeff()>1.e-6){
                Eigen::Matrix2d m=Eigen::Rotation2Dd((sectionAngle-old)*PI/180.).toRotationMatrix()*Vec2d(w/size.x(),h/size.y()).asDiagonal();
                Vec2d shift=mid+Vec2d(x-x0,y-y0)/mm;
                for(auto& p:points)p=shift+m*(p-mid);
                for(auto& n:nodes){n.p=shift+m*(n.p-mid);n.in=m*n.in;n.out=m*n.out;}
                canvas.set_as_dirty();
            }
        }

    }

    Vec2d start=Vec2d::Zero(),last=Vec2d::Zero();
    std::vector<Vec2d> points;
    std::string warning;
    Vec2d center() const {
        Vec2d c=Vec2d::Zero();for(const auto& p:points)c+=p;
        return c/double(points.size());
    }
    bool square=false,fromCenter=false,asParts=false;
    bool keep[2]={true,true},flip[2]={},place[2]={},showCuts=false;
    int face=0;
    bool addPin=false;
    bool areaEnabled=false;
    struct Pin {int edge;double t;float diameter,depth,clearance,level;int shape=3;
        CutConnectorType type=CutConnectorType::Plug;
        int style=0;
        float angle=0.f,depthGap=.1f,bulge=.15f,space=.3f;
        bool plugInside=true;
        Vec3d worldPoint=Vec3d::Zero();
        bool threaded=false,pyramid=false,areaFace=false,thinWalls=false;
        float inset=1.f,loft=.35f,pyramidAngle=10.f;
        std::shared_ptr<const indexed_triangle_set> facePlug,faceHole;
        bool alignThread=true;
        float phaseDegrees=0.f;
        float pitch=1.5f,threadDepth=.38f,crest=.24f,chamfer=.35f;
        std::shared_ptr<const indexed_triangle_set> custom;
        std::string sourceName;
        bool special()const{return type==CutConnectorType::Plug&&(threaded||custom||pyramid||areaFace);}

    };
    std::vector<Pin> pins;
    Pin options{0,.5,2.5f,3.f,0.f,50.f};
    std::vector<Pin> planePins;
    bool pickingSTL=false,selectAsset=false;
    std::shared_ptr<indexed_triangle_set> imported;
    std::string importedName;
    void chooseSTL(wxString path={});
    static indexed_triangle_set pyramidMesh(double r,double h,double angle){
        indexed_triangle_set m;
        for(int z:{0,1}){
            float d=float(std::max(.03*r,r*.70710678118-z*h*std::tan(angle*PI/180.)));
            m.vertices.emplace_back(-d,-d,float(z*h));m.vertices.emplace_back(d,-d,float(z*h));
            m.vertices.emplace_back(d,d,float(z*h));m.vertices.emplace_back(-d,d,float(z*h));
        }
        m.indices.emplace_back(0,2,1);m.indices.emplace_back(0,3,2);
        m.indices.emplace_back(4,5,6);m.indices.emplace_back(4,6,7);
        for(int i=0;i<4;i++){int j=(i+1)%4;m.indices.emplace_back(i,j,j+4);m.indices.emplace_back(i,j+4,i+4);}
        return m;
    }
    static indexed_triangle_set unitPin(const Pin& q,double r,double h,double shift,bool hole){
        if(q.areaFace&&q.facePlug&&q.faceHole)return hole?*q.faceHole:*q.facePlug;
        if(q.custom){
            auto mesh=*q.custom;for(auto& pt:mesh.vertices)pt.z()-=.5f;return mesh;
        }
        auto mesh=(q.pyramid||q.areaFace)?pyramidMesh(r,h,q.pyramidAngle):plusThread(r,h,q.pitch,std::min(double(q.threadDepth),.44*double(q.diameter)*.5),q.crest,q.chamfer,shift,hole,q.clearance,q.phaseDegrees,q.alignThread);
        for(auto& pt:mesh.vertices){pt.x()/=float(r);pt.y()/=float(r);pt.z()=pt.z()/float(h)-.5f;}
        return mesh;
    }
    Vec2d pointAt(const Pin& pin) const {
        return points[pin.edge]*(1.-pin.t)+points[(pin.edge+1)%points.size()]*pin.t;
    }
    struct Knot {Vec2d p,in,out;bool smooth=false;};
    std::vector<Knot> nodes;
    int node=-1,handle=0;
    bool nodeMoving=false;
    std::vector<Vec3d> knotWorld;
    void sampleNodes(bool edit=true){
        if(nodes.size()<3)return;
        points.clear();pins.clear();selectedPin=-1;face=0;
        for(size_t i=0;i<nodes.size();++i){
            auto& a=nodes[i];auto& b=nodes[(i+1)%nodes.size()];
            int count=a.smooth||b.smooth?std::clamp(int((b.p-a.p).norm()/6.),3,24):1;
            for(int j=0;j<count;++j){
                double t=double(j)/count,u=1.-t;
                Vec2d p=u*u*u*a.p+3*u*u*t*(a.p+a.out)+3*u*t*t*(b.p+b.in)+t*t*t*b.p;
                if(points.empty()||(points.back()-p).norm()>.11)points.push_back(p);
            }
        }
        if(mode==5){
            surface.clear();pathVisible=true;
            if(edit){
                knotWorld.clear();
                for(auto& n:nodes){Vec3d pt;if(!trace(n.p,pt)){pathVisible=false;return;}knotWorld.push_back(pt);}
            }
            for(size_t i=0;i<points.size();++i){
                auto& p=points[i];auto& q=points[(i+1)%points.size()];
                int count=std::clamp(int((q-p).norm()/2.),1,1024);
                for(int j=0;j<count;++j){Vec3d pt;if(!trace(p+(q-p)*(double(j)/count),pt)){pathVisible=false;return;}surface.push_back(pt);}
            }
        }
    }
    void beginNodes(){
        if(!nodes.empty())return;
        for(size_t i=0;i<points.size();i+=mode==2?18:1){
            auto p=points[i];Vec2d h=Vec2d::Zero();
            if(mode==2&&points.size()==72)h=(points[(i+18)%72]-center())*.5522847498;
            nodes.push_back({p,-h,h,mode==2});
        }
    }
    void changeNode(int action){
        if(node<0||node>=int(nodes.size()))return;
        if(action==2){
            if(nodes.size()<=3){warning="At least three points are required.";return;}
            nodes.erase(nodes.begin()+node);node=-1;
        }else{
            auto& n=nodes[node];n.smooth=action==1;
            n.in.setZero();n.out.setZero();
            if(n.smooth){
                auto& prev=nodes[(node+nodes.size()-1)%nodes.size()].p;
                auto& next=nodes[(node+1)%nodes.size()].p;
                if((next-prev).norm()>1.e-6){
                    n.out=(next-prev).normalized()*std::min((next-n.p).norm(),(n.p-prev).norm())*.33;n.in=-n.out;
                }
            }
        }
        sampleNodes();
    }
    bool nodeMouse(const wxMouseEvent& e,const Vec2d& p){
        if(mode==5 && smoothPath&&closed&&ringAxis<0)return false;
        if(mode==5 && (!closed||ringAxis>=0)){
            if(e.RightDown()&&anchors.size()==points.size()&&(!closed||anchors.size()>3)){
                for(size_t i=0;i<points.size();++i)if((points[i]-p).norm()<7){
                    Vec3d hit;
                    if(!trace(p,hit)||(hit-anchors[i]).norm()>1.)continue;
                    if(ringKnots.size()==anchors.size())ringKnots.erase(ringKnots.begin()+i);
                    ringSelection=-1;anchors.erase(anchors.begin()+i);editAnchor=-1;surface.clear();points.clear();
                    pins.clear();selectedPin=-1;ringAxis=-1;updatePath();return true;
                }
            }
            return false;
        }
        if(e.LeftUp()&&nodeMoving){nodeMoving=false;handle=0;return true;}
        if(nodeMoving&&e.Dragging()&&e.LeftIsDown()&&node>=0){
            auto& n=nodes[node];
            if(handle==0)n.p=p;
            else{
                auto& h=handle==1?n.out:n.in;h=p-n.p;
                if(!e.AltDown()){if(handle==1)n.in=-h;else n.out=-h;}
            }
            sampleNodes();return true;
        }
        if(mode!=5&&e.LeftDown()&&node>=0&&node<int(nodes.size())&&nodes.size()>3&&(nodes[node].p+Vec2d(17,-17)-p).norm()<10){
            nodeMoving=false;changeNode(2);return true;
        }
        if(!e.LeftDown()&&!e.LeftDClick()&&!e.RightDown())return false;
        if(e.LeftDown()&&std::none_of(nodes.begin(),nodes.end(),[&](const auto& n){return (n.p-p).norm()<7;})){
            for(int i=0;i<int(nodes.size());++i)if(nodes[i].smooth)
                for(int k:{1,-1})if((nodes[i].p+(k==1?nodes[i].out:nodes[i].in)-p).norm()<6){
                    node=i;handle=k;nodeMoving=true;return true;
                }
        }
        if(nodes.empty()&&points.size()>=3){
            for(size_t i=0;i<points.size();i+=mode==2?18:1)
                if((points[i]-p).norm()<7){beginNodes();break;}
        }
        for(int i=0;i<int(nodes.size());++i)if((nodes[i].p-p).norm()<7){
            node=i;handle=0;nodeMoving=false;
            if(e.RightDown()||e.ShiftDown())changeNode(2);
            else if(e.LeftDClick())changeNode(nodes[i].smooth?0:1);
            else nodeMoving=true;
            return true;
        }
        if(e.LeftDown()&&points.size()>=3&&(mode!=5||(closed&&ringAxis<0&&!smoothPath))&&(eraseAt()-p).norm()>12){
            bool fresh=nodes.empty();
            beginNodes();
            Slic3r::GUI::PlusCurve::Path v;
            for(const auto& n:nodes)Slic3r::GUI::PlusCurve::append(v,n.p,n.p+n.in,n.p+n.out);
            int added=Slic3r::GUI::PlusCurve::insert(v,p,5.);
            if(added>=0){
                nodes.clear();
                for(int i=0;i<int(v.size());i+=6){
                    Vec2d a=Slic3r::GUI::PlusCurve::at(v,i);
                    nodes.push_back({a,Slic3r::GUI::PlusCurve::at(v,i+2)-a,Slic3r::GUI::PlusCurve::at(v,i+4)-a,Slic3r::GUI::PlusCurve::curved(v,i)});
                }
                node=added;handle=0;nodeMoving=true;sampleNodes();return true;
            }
            if(fresh)nodes.clear();
        }
        return false;
    }
    void clear(){edit=OutlineDrag{};projection.reset();sectionAngle=0;faceOrigin.reset();PlusStamp::off(this);ringKnots.clear();ringSelection=-1;areaEnabled=false;options.areaFace=false;localDisc=false;knotWorld.clear();nodes.clear();node=-1;handle=0;nodeMoving=false;ringAxis=-1;anchors.clear();surface.clear();editAnchor=-1;closed=false;pathVisible=true;points.clear();pins.clear();selectedPin=-1;face=0;drag=-1;warning.clear();}
    double area() const {
        double a=0;
        for(size_t i=0;i<points.size();++i){
            auto& p=points[i];auto& q=points[(i+1)%points.size()];
            a+=p.x()*q.y()-p.y()*q.x();
        }
        return a*.5;
    }
    static double cross(const Vec2d& a,const Vec2d& b,const Vec2d& c){
        return (b.x()-a.x())*(c.y()-a.y())-(b.y()-a.y())*(c.x()-a.x());
    }
    bool triangulate(std::vector<Eigen::Vector3i>& out) const {
        int n=int(points.size());
        if(n<3 || area()<4)return false;
        std::vector<int> ring;
        for(int i=0;i<n;++i){
            ring.push_back(i);
            auto& a=points[i];auto& b=points[(i+1)%n];
            if((a-b).squaredNorm()<.01)return false;
            for(int j=i+2;j<n;++j){
                if(i==0 && j==n-1)continue;
                auto& c=points[j];auto& d=points[(j+1)%n];
                if(std::max(a.x(),b.x())<std::min(c.x(),d.x()) || std::max(c.x(),d.x())<std::min(a.x(),b.x()) ||
                   std::max(a.y(),b.y())<std::min(c.y(),d.y()) || std::max(c.y(),d.y())<std::min(a.y(),b.y()))continue;
                if(cross(a,b,c)*cross(a,b,d)<=0 && cross(c,d,a)*cross(c,d,b)<=0)return false;
            }
        }
        while(ring.size()>2){
            bool found=false;int count=int(ring.size());
            for(int j=0;j<count;++j){
                int a=ring[(j+count-1)%count],b=ring[j],c=ring[(j+1)%count];
                if(cross(points[a],points[b],points[c])<1e-5)continue;
                bool blocked=false;
                for(int k:ring)if(k!=a && k!=b && k!=c &&
                    cross(points[a],points[b],points[k])>=0 && cross(points[b],points[c],points[k])>=0 &&
                    cross(points[c],points[a],points[k])>=0){blocked=true;break;}
                if(blocked)continue;
                out.emplace_back(a,b,c);ring.erase(ring.begin()+j);found=true;break;
            }
            if(!found)return false;
        }
        return true;
    }
    bool valid() const {if(mode==5 && closed && ringAxis>=0)return true;std::vector<Eigen::Vector3i> out;return triangulate(out);}
    void make(const Vec2d& p) {
        if(mode==4){
            if(points.empty())points.push_back(start);
            if((points.back()-p).norm()>6 && points.size()<512){
                if(points.size()>1 && std::abs(cross(points[points.size()-2],points.back(),p))<1)
                    points.back()=p;
                else points.push_back(p);
            }
            return;
        }
        points.clear();
        Vec2d delta=p-start;
        if(mode<3 && square){
            double r=delta.cwiseAbs().maxCoeff();
            delta=Vec2d(std::copysign(r,delta.x()),std::copysign(r,delta.y()));
        }
        Vec2d mid=start;
        if(!fromCenter && mode!=3){mid+=delta*.5;delta*=.5;}
        Vec2d half=delta.cwiseAbs();
        if(mode==1){
            for(auto sign:{Vec2d(-1,-1),Vec2d(1,-1),Vec2d(1,1),Vec2d(-1,1)})
                points.push_back(mid+half.cwiseProduct(sign));
        }else {
            int n=mode==2?72:6;
            if(mode==3)half=Vec2d::Constant(delta.norm());
            for(int i=0;i<n;++i){
                double a=6.283185307179586*i/n;
                points.push_back(mid+half.cwiseProduct(Vec2d(std::cos(a),std::sin(a))));
            }
        }
    }
    std::optional<Camera> cutView;
    std::unique_ptr<GLModel> bodies[2],cuts[2];
    std::unique_ptr<GLModel> outlines[2];
    int visibleSide=1;

    Vec3d reference=Vec3d::Zero(),lastView=Vec3d::Zero();
    static TriangleMesh connectorSolid(const Pin& pin,double radius,double height,double back=0,bool socket=false){
        if(pin.type==CutConnectorType::Plug&&pin.pyramid)return TriangleMesh(pyramidMesh(radius,height,pin.pyramidAngle));
        if(pin.type==CutConnectorType::Plug&&pin.custom){
            auto mesh=*pin.custom;
            for(auto& v:mesh.vertices){v.x()*=float(radius);v.y()*=float(radius);v.z()*=float(height);}
            return TriangleMesh(std::move(mesh));
        }
        if(pin.type==CutConnectorType::Plug&&pin.threaded)
            return TriangleMesh(plusThread(radius,height,pin.pitch,pin.threadDepth,pin.crest,pin.chamfer,back,socket,pin.clearance,pin.phaseDegrees,pin.alignThread));
        if(pin.type==CutConnectorType::Snap)
            return TriangleMesh(its_make_snap(radius,height,pin.space,pin.bulge));
        if(pin.type==CutConnectorType::Plug && pin.style==int(CutConnectorStyle::Frustum))
            return TriangleMesh(its_make_frustum(radius,height,2.*PI/sides(pin.shape)));
        return make_cylinder(radius,height,2.*PI/sides(pin.shape));
    }
    static Transform3d connectorPose(const Pin& pin,const Vec3d& axis,const Vec3d& at,double below){
        Transform3d tf=Transform3d::Identity();
        tf.linear()=Eigen::Quaterniond::FromTwoVectors(Vec3d::UnitZ(),axis).toRotationMatrix()*
                    Eigen::AngleAxisd(-pin.angle,Vec3d::UnitZ()).toRotationMatrix();
        tf.translation()=at-axis*below;return tf;
    }
    std::unique_ptr<MeshRaycaster> pickers[2];
    std::vector<Vec3d> axes;
    double nearDepth=0,farDepth=0;
    bool movingPin=false;
    Vec2d eraseAt() const {
        Vec2d upper=points.front();
        for(auto& pt:points){upper.x()=std::max(upper.x(),pt.x());upper.y()=std::min(upper.y(),pt.y());}
        upper.x()=std::min(upper.x()+18.,double(ImGui::GetIO().DisplaySize.x)-12.);
        upper.y()=std::max(upper.y()-17.,15.);
        return upper;
    }
    Vec2d cutAt() const {
        auto a=eraseAt();a.x()+=a.x()>70.?-41.:41.;return a;
    }
    bool readyForQuickCut() const {
        return !inspecting() && !addPin && mode>0 && mode<7 && !points.empty() && drag!=-2 &&
               (keep[0]||keep[1]) && (mode!=5 || (closed&&pathVisible)) && valid();
    }
    bool insideShape(const Vec2d& p) const {
        if(points.size()<3)return false;
        bool inside=false;
        for(size_t i=0,j=points.size()-1;i<points.size();j=i++){
            const auto& a=points[i];const auto& b=points[j];
            if((a.y()>p.y())!=(b.y()>p.y()) && p.x()<a.x()+(p.y()-a.y())*(b.x()-a.x())/(b.y()-a.y()))inside=!inside;
        }
        return inside;
    }
    static int sides(int shape){return shape==0?3:shape==1?4:shape==2?6:48;}
    Vec3d pinPoint(const Pin& pin) const {
        if(ringAxis>=0)return pin.worldPoint;
        Vec3d o,d;
        MeshRaycaster::line_from_mouse_pos(pointAt(pin),Transform3d::Identity(),*cutView,o,d);
        Vec3d normal=cutView->get_dir_forward();
        double z=nearDepth+(farDepth-nearDepth)*pin.level*.01;
        return o+d*((z-normal.dot(o))/normal.dot(d));
    }
    static Vec2d screen(const Vec3d& p,const Camera& cam){
        Eigen::Vector4d q=cam.get_projection_matrix().matrix()*cam.get_view_matrix().matrix()*p.homogeneous();
        const auto& vp=cam.get_viewport();
        return Vec2d((1+q.x()/q.w())*vp[2]*.5,(1-q.y()/q.w())*vp[3]*.5);
    }
    static void activePin(const Vec3d& world,const Camera& cam){
        Vec2d q=screen(world,cam);if(!q.allFinite())return;
        ImVec2 p(float(q.x()),float(q.y()));
        auto* dl=ImGui::GetBackgroundDrawList();
        dl->AddCircle(p,7.f,IM_COL32(10,30,30,220),24,4.f);
        dl->AddCircle(p,7.f,IM_COL32(0,255,235,255),24,2.f);
        dl->AddCircleFilled(p,2.f,IM_COL32(0,255,235,255));
    }
    bool placePin(const wxMouseEvent& e,const Vec2d& p){
        if(!pickers[visibleSide] || !cutView)return true;
        if(e.LeftUp()){movingPin=false;return true;}
        if(!e.LeftDown() && !(movingPin && e.Dragging() && e.LeftIsDown()))return false;
        auto& cam=wxGetApp().plater()->get_camera();
        if(e.LeftDown()){
            for(int i=0;i<int(pins.size());++i)if((screen(pinPoint(pins[i]),cam)-p).norm()<12){
                selectedPin=i;movingPin=true;return true;
            }
        }
        Vec3f hit,norm;
        if(!pickers[visibleSide]->closest_hit(p,Transform3d::Identity(),cam,hit,norm))return true;
        Vec3d world=hit.cast<double>();
        Vec2d q=screen(world,*cutView);
        Pin pin=movingPin && selectedPin>=0?pins[selectedPin]:options;
        double best=1.e30;
        if(ringAxis>=0){
            Vec3d center=pathMatrix*ringCenter;
            for(int i=0;i<int(surface.size());++i){
                Vec3d a=surface[i]-center,b=surface[(i+1)%surface.size()]-center,q=world-center;
                Vec3d n=a.cross(b);double den=n.squaredNorm();if(den<1e-14)continue;
                double u=q.cross(b).dot(n)/den,v=a.cross(q).dot(n)/den;
                if(u>=-1e-5 && v>=-1e-5 && u+v<=1.00001 && (q-u*a-v*b).norm()<.005){
                    best=0;pin.edge=i;pin.worldPoint=world;break;
                }
            }
        }else for(int i=0;i<int(points.size());++i){
            Vec2d v=points[(i+1)%points.size()]-points[i];
            double t=std::clamp((q-points[i]).dot(v)/v.squaredNorm(),0.,1.);
            double dist=(q-points[i]-t*v).norm();
            if(dist<best){best=dist;pin.edge=i;pin.t=t;}
        }
        if(best>.2 || pin.edge<0 || size_t(pin.edge)>=axes.size() || std::abs(axes[pin.edge].dot(norm.cast<double>()))<(mode==5&&smoothPath?.90:.98)){
            warning="Click on a cut face. Rotate with right mouse.";return true;
        }
        pin.level=float(100.*(world.dot(cutView->get_dir_forward())-nearDepth)/(farDepth-nearDepth));
        if(e.LeftDown()){selectedPin=int(pins.size());pins.push_back(pin);movingPin=true;}
        else if(selectedPin>=0)pins[selectedPin]=pin;
        warning.clear();return true;
    }
    void endPreview(GLCanvas3D& canvas, bool closing=false){
        if(cutView)wxGetApp().plater()->get_camera()=*cutView;
        if(PlusToolPanel::splitActive && !closing) showCutTarget(canvas);
        else canvas.toggle_model_objects_visibility(true);
        cutView.reset();for(int k:{0,1}){bodies[k].reset();outlines[k].reset();cuts[k].reset();pickers[k].reset();}axes.clear();movingPin=false;addPin=false;
        canvas.set_as_dirty();canvas.request_extra_frame();
    }
    std::vector<Vec2d> stencil;
    float stencilWidth=180.f;
    void importShape(const wxString& file){
        wxFileName fn(file);
        if(fn.GetSize().GetValue()>12000000){warning="Image exceeds 12 MB.";return;}
        wxImage im;
        if(file.Lower().EndsWith(".svg")){
            wxFile f(file);
            wxString xml;
            if(!f.IsOpened() || !f.ReadAll(&xml)){warning="Cannot read SVG.";return;}
            std::string data=xml.ToStdString(wxConvUTF8);
            std::unique_ptr<NSVGimage,decltype(&nsvgDelete)> svg(nsvgParse(data.data(),"px",96.f),nsvgDelete);
            if(!svg || !(svg->width>0 && svg->height>0)){warning="Invalid SVG.";return;}
            float scale=400.f/std::max(svg->width,svg->height);
            int w=std::max(1,int(std::ceil(svg->width*scale))),h=std::max(1,int(std::ceil(svg->height*scale)));
            std::vector<unsigned char> buf(w*h*4);
            auto* raster=nsvgCreateRasterizer();if(!raster)return;
            nsvgRasterize(raster,svg.get(),0,0,scale,buf.data(),w,h,4*w);nsvgDeleteRasterizer(raster);
            im.Create(w,h);im.InitAlpha();
            for(int i=0;i<w*h;++i){std::copy_n(buf.data()+4*i,3,im.GetData()+3*i);im.GetAlpha()[i]=buf[4*i+3];}
        }else if(!im.LoadFile(file)){warning="Cannot read image.";return;}
        if(!im.IsOk())return;
        double scale=400./std::max(im.GetWidth(),im.GetHeight());
        if(scale<1)im.Rescale(std::max(1,int(im.GetWidth()*scale)),std::max(1,int(im.GetHeight()*scale)),wxIMAGE_QUALITY_HIGH);
        int w=im.GetWidth(),h=im.GetHeight(),stride=w+1;
        // A transparent silhouette may use a light fill, e.g. a white SVG logo.
        bool alphaCut=false,darkPixels=false;
        for(int i=0;i<w*h;++i){
            if(im.HasAlpha()&&im.GetAlpha()[i]<128){alphaCut=true;continue;}
            auto* p=im.GetData()+3*i;if(int(p[0])+p[1]+p[2]<384)darkPixels=true;
        }
        auto black=[&](int x,int y){return x>=0 && y>=0 && x<w && y<h && (!im.HasAlpha() || im.GetAlpha(x,y)>=128) &&
            ((alphaCut&&!darkPixels)||(int(im.GetRed(x,y))+im.GetGreen(x,y)+im.GetBlue(x,y))<384);};
        std::map<int,int> edges;
        bool simple=true;
        auto edge=[&](int a,int b){if(!edges.emplace(a,b).second)simple=false;};
        for(int y=0;y<h;++y)for(int x=0;x<w;++x)if(black(x,y)){
            int a=y*stride+x,b=a+1,c=b+stride,d=a+stride;
            if(!black(x,y-1))edge(a,b);
            if(!black(x+1,y))edge(b,c);
            if(!black(x,y+1))edge(c,d);
            if(!black(x-1,y))edge(d,a);
        }
        if(!simple || edges.empty()){warning="Use one filled black outline.";return;}
        int first=edges.begin()->first,k=first;
        std::vector<Vec2d> path;
        do{
            auto it=edges.find(k);if(it==edges.end()){warning="Open outline.";return;}
            Vec2d p(k%stride,k/stride);
            if(path.size()>1 && cross(path[path.size()-2],path.back(),p)==0)path.back()=p;
            else path.push_back(p);
            k=it->second;edges.erase(it);
        }while(k!=first);
        if(!edges.empty() || path.size()<3 || path.size()>8000){warning="Use one solid shape without holes.";return;}
        Vec2d low=path[0],high=low;
        for(auto& q:path){low=low.cwiseMin(q);high=high.cwiseMax(q);}
        for(double eps:{.82,1.3,2.1}){
            bool changed=true;
            while(changed && path.size()>3){
                changed=false;
                for(int i=int(path.size())-1;i>=0 && path.size()>3;--i){
                    auto& a=path[(i+path.size()-1)%path.size()];auto& b=path[(i+1)%path.size()];
                    if(std::abs(cross(a,b,path[i]))<eps*(b-a).norm() && (path[i]-a).dot(path[i]-b)<=0){
                        path.erase(path.begin()+i);changed=true;
                    }
                }
            }
            if(path.size()<=256)break;
        }
        if(path.size()>512){warning="Simplify the outline first.";return;}
        auto view=projection;auto origin=faceOrigin;
        clear();projection=std::move(view);faceOrigin=origin;stencil.clear();
        for(auto& q:path)stencil.push_back((q-(low+high)*.5)/(high-low).maxCoeff());
        auto size=wxGetApp().plater()->get_current_canvas3D()->get_canvas_size();
        for(auto& q:stencil)points.push_back(Vec2d(size.get_width()*.5,size.get_height()*.5)+q*double(stencilWidth));
        if(!valid()){clear();warning="Outline too complex or self-intersecting.";}else beginNodes();
    }
    // A previous planar cut can store plugs and sockets as separate volumes.
    // Resolve only these on a working copy. Leave the live model intact until Apply.
    std::shared_ptr<Model> prepared;
    ModelObject* preparedSource=nullptr;
    ModelObject* pathBody(ModelObject* src){
        if(!src||mode!=5||src->volumes.size()<2)return src;
        if(preparedSource==src)return prepared?prepared->objects.front():nullptr;
        prepared.reset();preparedSource=src;
        if(!src->volumes.front()->is_model_part())return nullptr;
        for(size_t i=1;i<src->volumes.size();++i)
            if(!src->volumes[i]->is_cut_connector())return nullptr;
        try{
            auto tmp=std::make_shared<Model>();
            auto* copy=tmp->add_object(*src);
            auto* body=copy->volumes.front();
            TriangleMesh mesh=body->mesh();
            for(size_t i=1;i<copy->volumes.size();++i){
                auto* v=copy->volumes[i];TriangleMesh pin=v->mesh();
                pin.transform(body->get_matrix().inverse()*v->get_matrix(),true);
                if(v->is_negative_volume())MeshBoolean::cgal::minus(mesh,pin);
                else MeshBoolean::cgal::plus(mesh,pin);
            }
            if(mesh.empty()||its_num_open_edges(mesh.its))return nullptr;
            auto paint=body->save_painting();
            copy->delete_connectors();copy->cut_connectors.clear();copy->invalidate_cut();
            body->set_mesh(std::move(mesh));body->restore_painting(paint);body->calculate_convex_hull();
            copy->invalidate_bounding_box();prepared=tmp;return copy;
        }catch(...){return nullptr;}
    }
    std::shared_ptr<MeshRaycaster> pathRay;
    Transform3d pathMatrix=Transform3d::Identity();
    std::vector<Vec3d> anchors,surface;
    bool closed=false;
    int editAnchor=-1;
    bool pathVisible=true;
    // Unwrap a box's four side faces into one continuous strip. An edge
    // crossing is inserted at its exact perimeter coordinate, in mesh space.
    Vec3d boxLo=Vec3d::Zero(),boxHi=Vec3d::Zero(),ringCenter=Vec3d::Zero();
    bool smoothPath=false,localDisc=false;
    float smoothAmount=.55f;
    int ringAxis=-1;
    struct RingKnot { bool curved=false; float incoming=0, outgoing=0; };
    std::vector<RingKnot> ringKnots;
    int ringSelection=-1;
    double elevation(int i,int j,double a,double b,double t,bool reverse=false) const {
        if(ringKnots.size()!=anchors.size())return a+(b-a)*t;
        const auto& start=ringKnots[reverse?anchors.size()-1-i:i];
        const auto& end=ringKnots[reverse?anchors.size()-1-j:j];
        double c=start.curved?a+(reverse?start.incoming:start.outgoing):a+(b-a)/3.;
        double d=end.curved?b+(reverse?end.outgoing:end.incoming):b+(a-b)/3.;
        double u=1-t;
        return u*u*u*a+3*u*u*t*c+3*u*t*t*d+t*t*t*b;
    }
    bool boxMesh=false;
    Vec3d massCenter=Vec3d::Zero();
    void detectBox(const indexed_triangle_set& mesh){
        boxMesh=false;
        if(mesh.vertices.empty())return;
        boxLo=boxHi=mesh.vertices.front().cast<double>();
        for(const auto& v:mesh.vertices){
            boxLo=boxLo.cwiseMin(v.cast<double>());boxHi=boxHi.cwiseMax(v.cast<double>());
        }
        massCenter=(boxHi+boxLo)*.5;
        if((boxHi-boxLo).minCoeff()<.001)return;
        double total=0.;Vec3d moment=Vec3d::Zero();
        for(const auto& f:mesh.indices){
            Vec3d a=mesh.vertices[f[0]].cast<double>()-massCenter;
            Vec3d b=mesh.vertices[f[1]].cast<double>()-massCenter;
            Vec3d c=mesh.vertices[f[2]].cast<double>()-massCenter;
            double v=a.dot(b.cross(c));moment+=v*(a+b+c);total+=v;
        }
        if(std::abs(total)>1e-8)massCenter+=moment/(4.*total);
        for(const auto& f:mesh.indices){
            bool faceOnBox=false;
            for(int k=0;k<3;++k)for(double limit:{boxLo[k],boxHi[k]}){
                bool on=true;
                for(int j=0;j<3;++j)on &= std::abs(mesh.vertices[f[j]][k]-limit)<1e-5;
                faceOnBox|=on;
            }
            if(!faceOnBox)return;
        }
        double volume=(boxHi-boxLo).prod();
        boxMesh=std::abs(std::abs(its_volume(mesh))-volume)<1e-4*volume;
    }
    bool unwrapBox(){
        if(!boxMesh || anchors.size()<2)return false;
        const auto inverse=pathMatrix.inverse();
        for(int axis:{2,1,0}){
            int u=(axis+1)%3,v=(axis+2)%3;
            double w=boxHi[u]-boxLo[u],h=boxHi[v]-boxLo[v],length=2*(w+h);
            std::vector<double> dist,z;
            for(auto& a:anchors){
                Vec3d q=inverse*a;
                if(q[axis]<=boxLo[axis]+1e-5 || q[axis]>=boxHi[axis]-1e-5)break;
                double x=q[u]-boxLo[u],y=q[v]-boxLo[v];
                if(std::abs(y)<1e-3)dist.push_back(x);
                else if(std::abs(x-w)<1e-3)dist.push_back(w+y);
                else if(std::abs(y-h)<1e-3)dist.push_back(2*w+h-x);
                else if(std::abs(x)<1e-3)dist.push_back(length-y);
                else break;
                z.push_back(q[axis]);
            }
            if(dist.size()!=anchors.size())continue;
            std::vector<Vec3d> line;
            double total=0,travel=0;
            bool vertical=false;
            for(size_t i=0;i<anchors.size();++i){
                line.push_back(anchors[i]);
                size_t j=(i+1)%anchors.size();
                if(!closed && j==0)break;
                const double step=std::remainder(dist[j]-dist[i],length);
                total+=step;travel+=std::abs(step);
                if(std::abs(step)<1.e-5){vertical=true;continue;}
                std::vector<std::pair<double,Vec3d>> edges;
                for(int k=0;k<4;++k){
                    const double corners[]={0.,w,w+h,2*w+h};
                    double t=std::remainder(corners[k]-dist[i],length)/step;
                    if(t<=1e-6 || t>=1-1e-6)continue;
                    Vec3d q=boxLo;q[axis]=smoothPath?z[i]+t*(z[j]-z[i]):elevation(int(i),int(j),z[i],z[j],t);
                    if(k==1||k==2)q[u]=boxHi[u];
                    if(k>=2)q[v]=boxHi[v];
                    edges.emplace_back(t,pathMatrix*q);
                }
                if(closed && !smoothPath && ringKnots.size()==anchors.size() && (ringKnots[i].curved||ringKnots[j].curved)){
                    for(int k=1;k<24;++k){
                        double t=k/24.,s=std::fmod(dist[i]+step*t+length,length);
                        if(std::min({s,std::abs(s-w),std::abs(s-w-h),std::abs(s-2*w-h),length-s})<1.e-4)continue;
                        Vec3d q=boxLo;q[axis]=elevation(int(i),int(j),z[i],z[j],t);
                        if(q[axis]<=boxLo[axis]||q[axis]>=boxHi[axis])return false;
                        q[u]+=std::clamp(std::min(s,2*w+h-s),0.,w);
                        q[v]+=std::clamp(std::min(s-w,length-s),0.,h);
                        edges.emplace_back(t,pathMatrix*q);
                    }
                }
                std::sort(edges.begin(),edges.end(),[](auto& a,auto& b){return a.first<b.first;});
                for(auto& e:edges)line.push_back(e.second);
            }
            if(closed && (vertical || std::abs(std::abs(total)-length)>1e-4 || std::abs(travel-length)>1e-4))continue;
            if(closed){
                if(total<0)std::reverse(line.begin(),line.end());
                if(smoothPath){
                    // Filter elevation around the unwrapped perimeter. Keep the four corners exact.
                    for(auto& q:line)q=inverse*q;
                    for(int pass=0;pass<2;++pass){
                        auto old=line;
                        for(size_t i=0;i<line.size();++i){
                            auto& a=old[(i+old.size()-1)%old.size()];auto& b=old[i];auto& c=old[(i+1)%old.size()];
                            double l=std::hypot(a[u]-b[u],a[v]-b[v]),r=std::hypot(c[u]-b[u],c[v]-b[v]);
                            if(l+r>.0001)line[i][axis]+=.45*smoothAmount*((r*a[axis]+l*c[axis])/(l+r)-b[axis]);
                        }
                    }
                    std::vector<Vec3d> curve;
                    for(size_t i=0;i<line.size();++i){
                        auto& a=line[i];auto& b=line[(i+1)%line.size()];
                        int count=std::clamp(int(std::ceil((b-a).norm()/2.)),1,64);
                        for(int k=0;k<count;++k){
                            double t=double(k)/count;
                            Vec3d q=a+t*(b-a);
                            q[axis]=a[axis]+(b[axis]-a[axis])*t*t*(3.-2.*t);
                            curve.push_back(pathMatrix*q);
                        }
                    }
                    line.swap(curve);
                }
                ringAxis=axis;ringCenter=(boxHi+boxLo)*.5;
                
            }
            surface=std::move(line);return true;
        }
        return false;
    }
    // Fit a local loop frame so that a sleeve or neck can be cut independently
    // of the model's principal axes. Cast from the loop centre to the first skin.
    bool wrapSurface(){
        // A cluster of anchors at a corner can pull the mean outside the loop kernel.
        for(int origin=0;origin<3;++origin)if(wrapFrom(origin))return true;
        return false;
    }
    bool wrapFrom(int frameOrigin){
        if(!closed||anchors.size()<3||!pathRay)return false;
        int n=int(anchors.size());
        Vec3d center=Vec3d::Zero(),normal=Vec3d::Zero();
        std::vector<Vec3d> pts;
        for(auto& a:anchors){pts.push_back(pathMatrix.inverse()*a);center+=pts.back();}
        center/=n;
        for(int i=0;i<n;++i)normal+=(pts[i]-center).cross(pts[(i+1)%n]-center);
        if(normal.norm()<1.e-6)return false;
        normal.normalize();
        if(frameOrigin){
            Vec3d lo=pts.front(),hi=pts.front();
            for(auto& p:pts){lo=lo.cwiseMin(p);hi=hi.cwiseMax(p);}
            Vec3d shift=(frameOrigin==1?Vec3d((lo+hi)*.5):massCenter)-center;
            center+=shift-normal*normal.dot(shift);
        }
        int axis=0;normal.cwiseAbs().maxCoeff(&axis);
        const bool reverseLoop=normal[axis]<0;
        if(reverseLoop){normal=-normal;std::reverse(pts.begin(),pts.end());}
        Vec3d u=normal.unitOrthogonal(),v=normal.cross(u);
        std::vector<double> angles,z,steps;
        for(auto& p:pts){
            Vec3d q=p-center;
            angles.push_back(std::atan2(q.dot(v),q.dot(u)));z.push_back(q.dot(normal));
        }
        double sum=0.;
        for(int i=0;i<n;i++){
            double d=std::remainder(angles[(i+1)%n]-angles[i],2.*PI);
            if(d<1.e-5||d>PI-.001)return false;
            steps.push_back(d);sum+=d;
        }
        if(std::abs(sum-2*PI)>1.e-5)return false;
        // A periodic, distance-weighted filter damps isolated zigzags without
        // replacing the overall slope and broader elevations with a plane.
        if(smoothPath){
            for(int pass=0;pass<2;pass++){
                auto prev=z;
                for(int i=0;i<n;i++){
                    int l=(i+n-1)%n,r=(i+1)%n;
                    double target=(prev[l]*steps[i]+prev[r]*steps[l])/(steps[l]+steps[i]);
                    z[i]+=.45*smoothAmount*(target-z[i]);
                }
            }
        }
        auto slope=[&](int i){
            int l=(i+n-1)%n,r=(i+1)%n;
            double a=(z[i]-z[l])/steps[l],b=(z[r]-z[i])/steps[i];
            return a*b<=0?0.:2*a*b/(a+b);
        };
        std::vector<Vec3d> curve;
        for(int i=0;i<n;i++){
            int j=(i+1)%n;
            int samples=std::max(1,int(std::ceil(steps[i]*36.)));
            for(int k=0;k<samples;k++){
                double t=double(k)/samples,a=angles[i]+steps[i]*t,b=1.-t;
                double h=elevation(i,j,z[i],z[j],t,reverseLoop);
                if(smoothPath)h=b*b*(1+2*t)*z[i]+t*t*(1+2*b)*z[j]+steps[i]*t*b*(b*slope(i)-t*slope(j));
                Vec3d ray=std::cos(a)*u+std::sin(a)*v,origin=center+h*normal;
                auto hit=pathRay->get_aabb_mesh().query_ray_hit(origin,ray);
                if(!hit.is_hit()||hit.distance()<.001||hit.normal().dot(ray)<=0.){
                    double reach=(boxHi-boxLo).norm()+1.;
                    auto outer=pathRay->get_aabb_mesh().query_ray_hit(origin+reach*ray,-ray);
                    if(!outer.is_hit() || outer.distance()>=reach || outer.normal().dot(ray)<=0.)return false;
                    Vec3d target=origin+(reach-outer.distance())*ray;
                    if(!k&&!smoothPath&&(target-pts[i]).norm()>.3)return false;
                    curve.push_back(pathMatrix*target);continue;
                }
                Vec3d q=origin+hit.distance()*ray;
                if(!k&&!smoothPath){
                    if((q-pts[i]).norm()>std::max(.3,.015*(pts[i]-center).norm()))return false;
                    q=pts[i];
                }
                if(!k&&smoothPath&&(q-pts[i]).norm()>std::max(.1,.5*(pts[i]-center).norm()))return false;
                curve.push_back(pathMatrix*q);
            }
        }
        ringCenter=center;ringAxis=axis;surface.swap(curve);localDisc=true;return true;
    }
    indexed_triangle_set openDisc()const{
        indexed_triangle_set mesh;mesh.vertices.push_back(ringCenter.cast<float>());
        for(int i=0;i<int(surface.size());++i){
            Vec3d r=pathMatrix.inverse()*surface[i]-ringCenter;
            mesh.vertices.push_back((ringCenter+r+std::min(.2,.03*r.norm())*r.normalized()).cast<float>());
            mesh.indices.emplace_back(0,i+1,(i+1)%int(surface.size())+1);
        }
        // Avoid radial spokes exactly coincident with an existing mesh edge.
        for(size_t j=1;j<mesh.vertices.size();++j){
            auto& q=mesh.vertices[j];
            q+=.013f*(mesh.vertices[j%(mesh.vertices.size()-1)+1]-q);
        }
        return mesh;
    }
    Vec3d ringNormal(int i)const{
        auto center=pathMatrix*ringCenter;
        Vec3d n=(surface[i]-center).cross(surface[(i+1)%surface.size()]-center).normalized();
        if(n.dot(pathMatrix.linear().col(ringAxis))<0)n=-n;
        return n;
    }
    indexed_triangle_set boxCutter()const{
        indexed_triangle_set mesh;
        const int count=int(surface.size());
        Vec3d base=ringCenter;base[ringAxis]=boxLo[ringAxis]-1.;
        mesh.vertices.push_back(ringCenter.cast<float>());mesh.vertices.push_back(base.cast<float>());
        auto inverse=pathMatrix.inverse();
        for(const auto& p:surface){
            Vec3d q=ringCenter+1.01*(inverse*p-ringCenter);
            mesh.vertices.push_back(q.cast<float>());
            q[ringAxis]=base[ringAxis];mesh.vertices.push_back(q.cast<float>());
        }
        for(int i=0;i<count;++i){
            int a=2+2*i,b=2+2*((i+1)%count);
            mesh.indices.emplace_back(0,a,b);mesh.indices.emplace_back(1,b+1,a+1);
            mesh.indices.emplace_back(a,a+1,b+1);mesh.indices.emplace_back(a,b+1,b);
        }
        return mesh;
    }
    bool trace(const Vec2d& p,Vec3d& world){
        if(!pathRay)return false;
        Vec3f hit,n;
        auto& camera=wxGetApp().plater()->get_camera();
        if(!pathRay->closest_hit(p,pathMatrix,camera,hit,n)){
            bool found=false;
            for(double radius:{.35,.8,1.5,2.5}){
                for(int j=0;j<8;++j){
                    double angle=j*PI/4;
                    if(pathRay->closest_hit(p+radius*Vec2d(cos(angle),sin(angle)),pathMatrix,camera,hit,n)){found=true;break;}
                }
                if(found)break;
            }
            if(!found)return false;
        }
        world=pathMatrix*hit.cast<double>();return true;
    }
    void updatePath(){
        if(!nodes.empty()){
            if(knotWorld.empty()&&pathVisible)knotWorld=anchors;
            if(knotWorld.size()!=nodes.size())return;
            auto& view=wxGetApp().plater()->get_camera();
            bool moved=false;
            for(size_t i=0;i<nodes.size();++i){
                Vec2d p=screen(knotWorld[i],view);
                if((p-nodes[i].p).norm()>.01){nodes[i].p=p;moved=true;}
            }
            if(moved){
                sampleNodes(false);
                for(size_t i=0;i<nodes.size();++i){Vec3d pt;if(!trace(nodes[i].p,pt)||(pt-knotWorld[i]).norm()>.3){pathVisible=false;break;}}
            }
            return;
        }
        if(addPin || anchors.empty())return;
        auto& cam=wxGetApp().plater()->get_camera();
        std::vector<Vec2d> next;
        for(auto& a:anchors)next.push_back(screen(a,cam));
        if(next==points && pathVisible && !surface.empty())return;
        points=next;surface.clear();pathVisible=true;ringAxis=-1;
        localDisc=false;
        if(closed&&smoothPath){
            if(unwrapBox()||wrapSurface())return;
            // A visible, non-wrapping outline is smoothed in screen space
            // and then sampled back onto the surface for the cut.
            for(auto& a:anchors){
                Vec3d p;
                if(!trace(screen(a,cam),p)||(a-p).norm()>.3){pathVisible=false;return;}
            }
            for(int pass=0;pass<3;++pass){
                auto prev=points;points.clear();
                double t=.24*smoothAmount;
                for(size_t i=0;i<prev.size();++i){
                    auto& a=prev[i];auto& b=prev[(i+1)%prev.size()];
                    points.push_back((1-t)*a+t*b);points.push_back(t*a+(1-t)*b);
                }
            }
            // Short edges created by smoothing otherwise fail triangulate's minimum length.
            std::vector<Vec2d> clean;
            for(const auto& q:points)if(clean.empty()||(q-clean.back()).norm()>.15)clean.push_back(q);
            while(clean.size()>1&&(clean.back()-clean.front()).norm()<=.15)clean.pop_back();
            points.swap(clean);
            if(points.size()<3){pathVisible=false;return;}
        }else if(unwrapBox()||wrapSurface())return;
        for(int i=0;i<int(points.size());++i){
            if(!closed && i==int(points.size())-1){surface.push_back(anchors.back());break;}
            int j=(i+1)%points.size();
            int steps=int(std::clamp((points[j]-points[i]).norm()/2.,1.,1024.));
            for(int k=0;k<steps;++k){
                Vec3d hit;
                if(k==0 && !smoothPath){surface.push_back(anchors[i]);continue;}
                if(!trace(points[i]+(points[j]-points[i])*(double(k)/steps),hit)){pathVisible=false;return;}
                surface.push_back(hit);
            }
        }
    }
    bool pathMouse(const wxMouseEvent& e,const Vec2d& p){
        if(e.LeftUp()){editAnchor=-1;return true;}
        if(!e.LeftDown()&&!e.LeftDClick() && !(editAnchor>=0 && e.Dragging() && e.LeftIsDown()))return false;
        if(e.LeftDown()||e.LeftDClick()){
            if(!points.empty() && (eraseAt()-p).norm()<12){clear();return true;}
            for(int i=0;i<int(std::min(points.size(),anchors.size()));++i)if((points[i]-p).norm()<8){
                Vec3d visible;
                if(!trace(points[i],visible) || (anchors[i]-visible).norm()>.3){
                    if(i!=0 || closed || anchors.size()<3 || !trace(p,visible) || (anchors[0]-visible).norm()>1.)continue;
                }
                if(!closed && !i && anchors.size()>=3){
                    if(area()<0)std::reverse(anchors.begin(),anchors.end());editAnchor=-1;
                    closed=true;surface.clear();updatePath();
                }else {
                    editAnchor=i;
                    if(closed && ringAxis>=0 && !smoothPath){
                        ringSelection=i;ringKnots.resize(anchors.size());
                        if(e.LeftDClick()){
                            ringKnots[i].curved=!ringKnots[i].curved;
                            surface.clear();updatePath();
                        }
                    }
                }
                return true;
            }
            if(closed && ringAxis>=0 && !smoothPath && e.LeftDown() && anchors.size()<256 && surface.size()>=3){
                // Match the visible, sampled segment, including rings whose winding was reversed.
                const auto& camera=wxGetApp().plater()->get_camera();
                const int n=int(surface.size()),m=int(anchors.size());
                int edge=-1;double best=5.;Vec3d hit;
                for(int i=0;i<n;++i){
                    Vec2d a=screen(surface[i],camera),b=screen(surface[(i+1)%n],camera),d=b-a;
                    double t=std::clamp((p-a).dot(d)/std::max(d.squaredNorm(),1.e-10),0.,1.);
                    Vec2d q=a+t*d;double dist=(q-p).norm();
                    if(dist>=best)continue;
                    Vec3d visible;
                    if(!trace(q,visible))continue;
                    Vec3d ab=surface[(i+1)%n]-surface[i];
                    double u=std::clamp((visible-surface[i]).dot(ab)/std::max(ab.squaredNorm(),1.e-10),0.,1.);
                    if((visible-surface[i]-u*ab).norm()>.3)continue;
                    edge=i;best=dist;hit=visible;
                }
                if(edge>=0){
                    auto adjacent=[&](int pos,int step){
                        for(int k=0;k<n;++k,pos=(pos+step+n)%n)
                            for(int j=0;j<m;++j)if((anchors[j]-surface[pos]).squaredNorm()<1.e-8)return j;
                        return -1;
                    };
                    int a=adjacent(edge,-1),b=adjacent((edge+1)%n,1);
                    if(a>=0&&b>=0&&((a+1)%m==b||(b+1)%m==a)){
                        int at=(a+1)%m==b?a+1:b+1;
                        ringKnots.resize(m);
                        anchors.insert(anchors.begin()+at,hit);ringKnots.insert(ringKnots.begin()+at,RingKnot{});
                        ringSelection=editAnchor=at;surface.clear();pins.clear();selectedPin=-1;face=0;
                        updatePath();
                        if(ringAxis<0||!pathVisible){
                            anchors.erase(anchors.begin()+at);ringKnots.erase(ringKnots.begin()+at);
                            ringSelection=editAnchor=-1;surface.clear();updatePath();
                        }
                    }
                }
            }
            if(closed || anchors.size()>=256)return true;
        }
        Vec3d world;
        if(!trace(p,world)){warning="Pick a point on the model.";return true;}
        pins.clear();selectedPin=-1;face=0;
        if(editAnchor>=0)anchors[editAnchor]=world;
        else anchors.push_back(world);
        warning.clear();surface.clear();updatePath();return true;
    }
    int paintTool=0,ortho=0,fillStyle=0;
    float planeTolerance=.1f;
    bool planeConnected=true;
    Vec2d startPaint=Vec2d::Zero();
    std::optional<Vec2d> stroke_tip;
    bool smooth_brush() const
    {
        return mode == 8 && (paintTool == 0 || paintTool == 3) &&
               PlusStroke::settings.enabled() && !PlusStamp::active(this);
    }
    float fillAngle=25.f;
    PlusMasks::Bleed maskBleed{false};
    bool splitConnectors=false;
    PlusArea::SplitSurface splitSurface;
    PlusArea::SplitSurface colorFit{.6f, 0.f, 0.f, 0.f, 0.f};

    // Close the selected skin directly along its border, without recess or clearance.
    static TriangleMesh separateSkin(TriangleMesh& body,indexed_triangle_set skin){
        its_merge_vertices(skin);
        std::set<std::pair<int,int>> border;
        for(auto f:skin.indices)for(int j=0;j<3;++j){
            int a=f[j],b=f[(j+1)%3];
            if(!border.erase({a,b}))border.emplace(b,a);
        }
        if(!border.empty()){
            std::map<int,int> next;
            for(auto edge:border)if(!next.emplace(edge).second)return {};
            std::vector<int> ring;
            int id=next.begin()->first;
            do{
                auto it=next.find(id);
                if(it==next.end())return {};
                ring.push_back(id);id=it->second;next.erase(it);
            }while(id!=ring.front());
            if(!next.empty()||ring.size()<3||ring.size()>8192)return {};
            const Vec3d origin=skin.vertices[id].cast<double>();
            auto v=[&](int i)->Vec3d{return skin.vertices[i].cast<double>()-origin;};
            Vec3d n=Vec3d::Zero();
            for(auto edge:border)n+=v(edge.first).cross(v(edge.second));
            if(n.norm()<1e-8)return {};
            n.normalize();
            auto turn=[&](int a,int b,int c){return n.dot((v(b)-v(a)).cross(v(c)-v(a)));};
            while(ring.size()>=3){
                bool found=false;
                for(size_t i=0;i<ring.size();++i){
                    int a=ring[(i+ring.size()-1)%ring.size()],b=ring[i],c=ring[(i+1)%ring.size()];
                    if(turn(a,b,c)<=1e-10)continue;
                    bool blocked=false;
                    for(int t:ring)if(t!=a&&t!=b&&t!=c&&turn(a,b,t)>=-1e-10&&turn(b,c,t)>=-1e-10&&turn(c,a,t)>=-1e-10){blocked=true;break;}
                    if(blocked)continue;
                    skin.indices.emplace_back(a,b,c);ring.erase(ring.begin()+i);found=true;break;
                }
                if(!found)return {};
            }
        }
        if(its_num_open_edges(skin)||its_volume(skin)<=1e-6)return {};
        TriangleMesh tool(std::move(skin));
        if(MeshBoolean::cgal::does_self_intersect(tool))return {};
        return MeshBoolean::cgal::split_surface(body,tool);
    }
    float radius=2.f;
    int slot=-1;
    int selectedIsland=-1;
    PlusColorSplit::Profile selectedProfile;
    PlusColorSplit::Settings colorSplit;
    indexed_triangle_set patch;
    std::shared_ptr<GLModel> patchModel;
    std::vector<indexed_triangle_set> paint;
    std::vector<int> slots;
    bool allIslands=false;
    bool invert=false,erase=false;
    std::shared_ptr<TriangleSelector> brush;
    std::set<int> colors;
    bool flatPatch()const{
        if(patch.indices.empty())return false;
        const auto n=its_face_normal(patch,0);
        const auto p=patch.vertices[patch.indices.front()[0]];
        for(auto& v:patch.vertices)if(std::abs(n.dot(v-p))>.002)return false;
        return true;
    }
    bool allowThread()const{
        if(mode>=7)return flatPatch();
        if(mode==2||mode==5)return false;
        if(mode==6&&points.size()>8)return false;
        return std::none_of(nodes.begin(),nodes.end(),[](auto& n){return n.smooth;});
    }
    void applyColors(){
        indexed_triangle_set mesh;
        for(int k:slots)if((colors.count(k)!=0)!=invert)its_merge(mesh,paint[k]);
        if(invert&&!paint.empty()&&!paint[0].indices.empty())its_merge(mesh,paint[0]);
        showPatch(std::move(mesh),!invert&&colors.size()==1?*colors.begin():-1);
    }
    void chooseColor(int k,bool extend){
        if(!extend)colors.clear();
        if(!colors.erase(k))colors.insert(k);
        applyColors();
    }
    void showPatch(indexed_triangle_set mesh,int color){
        wxGetApp().plater()->get_view3D_canvas3D()->request_extra_frame();
        selectedIsland=-1;slot=color;patch=std::move(mesh);warning.clear();
        patchModel.reset();
        if(patch.indices.empty()){warning="No connected area here.";return;}
        patchModel=std::make_shared<GLModel>();patchModel->init_from(patch);
    }
    void regionPick(const Vec2d& p,bool shift){
        if(!pathRay)return;
        auto& cam=wxGetApp().plater()->get_camera();
        Vec3f hit,n;size_t id=0;
        if (!pathRay->closest_hit(p,pathMatrix,cam,hit,n,nullptr,&id)) {
            stroke_tip.reset();
            return;
        }
        auto* pl=wxGetApp().plater();int idObj=pl->get_selection().get_object_idx();if(idObj<0 || size_t(idObj)>=pl->model().objects.size())return;auto* obj=pl->model().objects[idObj];
        auto* vol=obj->volumes.front();
        if(mode==8 && (PlusStamp::active(this)||!(paintTool==1&&fillStyle==3))){
            if(!brush)brush=std::make_shared<TriangleSelector>(vol->mesh(),.28f);
            TriangleSelector::ClippingPlane clip;
            const Vec3f camera=(pathMatrix.inverse()*cam.get_position()).cast<float>();
            auto tf=pathMatrix;tf.translation().setZero();
            if(PlusStamp::active(this)){
                if(!PlusStamp::apply(*brush,hit,camera,radius,pathMatrix,clip,EnforcerBlockerType((erase||shift)?0:1)))return;
            }else if(paintTool==1&&fillStyle==1){
                brush->coplanar_paint_triangles(int(id),tf,clip,planeTolerance,planeConnected,0.f,Vec3f::UnitZ(),EnforcerBlockerType((erase||shift)?0:1));
            }else if(paintTool==1||paintTool==2){
                brush->bucket_fill_select_triangles(hit,int(id),clip,paintTool==1&&fillStyle==0?fillAngle:-1.f,paintTool==1,true);
                brush->seed_fill_apply_on_triangles(EnforcerBlockerType((erase||shift)?0:1));
            }else{
            auto cursor=TriangleSelector::SinglePointCursor::cursor_factory(hit,camera,radius,paintTool==3?TriangleSelector::CursorType::CIRCLE:TriangleSelector::CursorType::SPHERE,pathMatrix,clip);
            brush->select_patch(int(id),std::move(cursor),EnforcerBlockerType((erase||shift)?0:1),tf,true);
            }
            showPatch(brush->get_facets_strict(EnforcerBlockerType(invert?0:1)),-1);
            return;
        }
        if(mode==7 || (mode==8&&paintTool==1&&fillStyle==3)){
            double best=1.e30;int which=-1;
            for(int k:slots){
                AABBMesh tree(paint[k]);int f;Vec3d closestPoint;
                double d=tree.squared_distance(hit.cast<double>(),f,closestPoint);
                if(d<best){best=d;which=k;}
            }
            if(which<0 || best>1.e-5){warning="Click a painted region.";return;}
            if(mode==8){
                if(erase){colors.erase(which);applyColors();}
                else chooseColor(which,shift);
                return;
            }
            if(allIslands||shift||invert){chooseColor(which,shift);return;}
            colors={which};
            auto parts=its_split(paint[which]);
            for(size_t i=0;i<parts.size();++i){
                auto& island=parts[i];
                AABBMesh tree(island);
                if(tree.squared_distance(hit.cast<double>())<1.e-5){
                    selectedProfile=PlusColorSplit::measure(island,its_face_neighbors(island),pathMatrix);
                    showPatch(std::move(island),which);
                    selectedIsland=int(i);
                    return;
                }
            }
            applyColors();
        }
    }
    void orient_result(ModelObject& piece, int k, const Vec3d& cut_normal) const {
        auto* instance = piece.instances.front();
        auto tf = instance->get_transformation();
        Matrix3d rot = Eigen::AngleAxisd(PI, Vec3d::UnitX()).toRotationMatrix();
        if ((place[k] || showCuts) && cut_normal.squaredNorm()>1.e-12)
            rot = Eigen::Quaterniond::FromTwoVectors(cut_normal, Vec3d(0.,0.,showCuts?1.:-1.)).toRotationMatrix();
        Transform3d mat = instance->get_matrix();
        mat.linear() = rot * mat.linear().eval();
        tf.set_matrix(mat);
        instance->set_transformation(tf);
        piece.invalidate_bounding_box();
        piece.ensure_on_bed();
    }
    // A flat stroke may contain thousands of tiny, partly collinear triangles
    // after mask expansion and border repair. Only its perimeter is needed for
    // the cutter. Rebuild both caps from the same rings, including any holes.
    static ExPolygons paintOutline(const indexed_triangle_set& face,
                                                   const std::vector<Vec3i32>& adjacent,
                                                   const PlusColorSplit::Profile& profile,
                                                   const Transform3d& world, Transform3d& frame, bool flat)
    {
        if (face.indices.empty() || profile.projected <= 1.e-8) return {};
        const Vec3d origin = face.vertices[face.indices.front()[0]].cast<double>();
        const Vec3d normal = profile.axis;
        const Vec3d x = normal.unitOrthogonal();
        Vec3d y = normal.cross(x);
        if (world.linear().determinant() < 0.) y = -y;
        std::multimap<int, int> rim;
        for (size_t i = 0; i < face.indices.size(); ++i)
            for (int j = 0; j < 3; ++j)
                if (adjacent[i][j] < 0)
                    rim.emplace(face.indices[i][j], face.indices[i][(j+1)%3]);
        Polygons loops;
        while (!rim.empty()) {
            const int start = rim.begin()->first;
            int current = start;
            Polygon loop;
            do {
                auto it = rim.find(current);
                if (it == rim.end()) return {};
                const Vec3d p = world.linear() * (face.vertices[current].cast<double>() - origin);
                if ((flat && std::abs(p.dot(normal)) > .0001) || p.norm() > 2000.) return {};
                loop.points.emplace_back(Point::new_scale(x.dot(p), y.dot(p)));
                current = it->second;
                rim.erase(it);
            } while (current != start);
            if (loop.points.size() < 3) return {};
            loops.emplace_back(std::move(loop));
        }
        if (loops.empty()) return {};
        const auto outline = expolygons_simplify(union_ex(loops), scale_(.001));
        if (outline.empty()) return {};

        const Matrix3d inv = world.linear().inverse();
        frame = Transform3d::Identity();
        frame.linear().col(0) = inv * x * SCALING_FACTOR;
        frame.linear().col(1) = inv * y * SCALING_FACTOR;
        frame.linear().col(2) = inv * normal;
        frame.translation() = origin;
        return outline;
    }

    static indexed_triangle_set planarPaintCutter(const indexed_triangle_set& face,
                                                   const std::vector<Vec3i32>& adjacent,
                                                   const PlusColorSplit::Profile& profile,
                                                   const Transform3d& world, double depth, double inset = 0.,
                                                   double taper = 0., double taper_depth = 0.)
    {
        if (profile.projected < profile.area * (1. - 1.e-9)) return {};
        Transform3d frame;
        auto outline = paintOutline(face, adjacent, profile, world, frame, true);
        if (outline.empty()) return {};
        const Point center = outline.front().contour.centroid();
        if (inset != 0.) {
            outline = expolygons_simplify(offset_ex(outline, float(scale_(-inset)), jtRound, scale_(.005)), scale_(.001));
            if (outline.empty()) return {};
        }
        // ProjectZ winds its first cap downwards and extrudes towards positive Z.
        frame.translation() -= depth * frame.linear().col(2);
        // Taper both tools about the same center, at the same rate. The extra
        // depth of the socket must not change the slope or shift its opening.
        struct Draft : Slic3r::Emboss::ProjectZ {
            Vec2d center;
            double slope;
            Draft(double height, const Point& pivot, double rate)
                : ProjectZ(height), center(pivot.cast<double>()), slope(rate) {}
            std::pair<Vec3d, Vec3d> create_front_back(const Point& p) const override {
                auto ends = ProjectZ::create_front_back(p);
                const Vec2d delta = (p.cast<double>() - center) * slope;
                ends.first.head<2>() -= delta * (m_depth - .01);
                ends.second.head<2>() += delta * .01;
                return ends;
            }
        };
        const double slope = taper_depth > 0. ? taper * .01 / taper_depth : 0.;
        if (slope * depth >= 1.) return {};
        Slic3r::Emboss::ProjectTransform projection(std::make_unique<Draft>(depth + .01, center, slope), frame);
        auto extrude = [&](const ExPolygons& rings) -> indexed_triangle_set {
            // Emboss triangulation requires unique vertices and no crossing or
            // touching constraints (including a hole touching a contour edge).
            if (rings.size() != 1 || !get_intersections(rings).empty() ||
                !collect_duplicates(to_points(rings)).empty()) return {};
            const double area = rings.front().area() * SCALING_FACTOR * SCALING_FACTOR;
            if (inset == 0. && std::abs(area - profile.area) > .001 * profile.area) return {};
            if (slope > 0.) {
                // Refuse to turn a concavity or a hole into a retaining undercut.
                auto inner = rings;
                if (!inner.front().holes.empty()) return {};
                for (auto& p : inner.front().contour.points)
                    p = (p.cast<double>() - (p.cast<double>() - center.cast<double>()) * (slope * depth)).cast<coord_t>();
                if (!diff_ex(inner, rings).empty()) return {};
            }
            auto tool = Slic3r::Emboss::polygons2model(rings, projection);
            if (tool.indices.empty() || its_num_open_edges(tool) || its_volume(tool) <= 1.e-6) return {};
            return tool;
        };
        auto exact = extrude(outline);
        if (!exact.indices.empty() || inset != 0.) return exact;
        // A repaired brush stroke can leave one-triangle pinholes touching the
        // rim. Only retry a failed cap, and limit the change to 0.1% of its area.
        return extrude(expolygons_simplify(closing_ex(outline, float(scale_(.015))), scale_(.001)));
    }

    // Extrude the painted triangles inward without filling holes in the mask.
    static TriangleMesh splitSurfacePaint(TriangleMesh& body, const indexed_triangle_set& face,
                                          const std::vector<Vec3i32>& adjacent, const PlusColorSplit::Profile& profile,
                                          const Transform3d& world, double depth)
    {
        if (profile.closed) return {};
        auto flat = planarPaintCutter(face, adjacent, profile, world, depth);
        if (!flat.indices.empty()) {
            TriangleMesh cutter(std::move(flat));
            if (!MeshBoolean::cgal::does_self_intersect(cutter)) {
                try {
                    auto part = MeshBoolean::cgal::split_surface(body, cutter);
                    if (!part.empty()) return part;
                } catch (const Slic3r::RuntimeError&) {
                    // The boolean commits only on success. Retry the original
                    // triangles if an edge rounded onto the body's boundary.
                }
            }
        }
        const int n = int(face.vertices.size());
        const auto steps = PlusColorSplit::surface_steps(face, profile, world);
        if (steps.empty()) return {};
        indexed_triangle_set tool;
        tool.vertices.reserve(2 * n);
        for (double offset : { .01, -depth })
            for (int i = 0; i < n; ++i)
                tool.vertices.emplace_back((face.vertices[i].cast<double>() + steps[i] * offset).cast<float>());
        for (size_t i = 0; i < face.indices.size(); ++i) {
            const auto& f = face.indices[i];
            tool.indices.push_back(f);
            tool.indices.emplace_back(n+f[2], n+f[1], n+f[0]);
            for (int j = 0; j < 3; ++j) if (adjacent[i][j] < 0) {
                const int a = f[j], b = f[(j+1)%3];
                tool.indices.emplace_back(b, a, n+a);
                tool.indices.emplace_back(b, n+a, n+b);
            }
        }
        if (its_num_open_edges(tool) || its_volume(tool) <= 1.e-6) return {};
        TriangleMesh cutter(std::move(tool));
        if (MeshBoolean::cgal::does_self_intersect(cutter)) return {};
        return MeshBoolean::cgal::split_surface(body, cutter);
    }

    // A flat marking has no volume to cap at the rim. Project it through the
    // body for a full cut, or to the requested pocket depth for an insert.
    static TriangleMesh fittedInsert(TriangleMesh& body, indexed_triangle_set& face,
                                     const std::vector<Vec3i32>& adjacent, const PlusColorSplit::Profile& profile,
                                     const Transform3d& world, PlusArea::SplitSurface fit, bool through)
    {
        const bool flat = profile.projected >= profile.area * (1. - 1.e-9);
        if (through) {
            double back = 0.;
            const Vec3d origin = face.vertices[face.indices.front()[0]].cast<double>();
            for (const Vec3f& v : body.its.vertices)
                back = std::max(back, profile.axis.dot(world.linear() * (origin - v.cast<double>())));
            fit.depth = float(back + .05);
            fit.gap = 0.f;
        }

        if (flat) {
            auto cutter = [&](double depth, double inset) {
                return planarPaintCutter(face, adjacent, profile, world, depth, inset, fit.taper, fit.depth + fit.gap);
            };
            auto part = cutter(fit.depth, double(fit.offset) + fit.clearance);
            if (!part.indices.empty()) {
                TriangleMesh plug(std::move(part));
                if (fit.clearance == 0.f && fit.gap == 0.f)
                    return MeshBoolean::cgal::split_surface(body, plug);
                auto recess = cutter(fit.depth + fit.gap, fit.offset);
                if (!recess.indices.empty()) {
                    TriangleMesh insert = body;
                    MeshBoolean::cgal::intersect(insert, plug);
                    if (insert.empty()) return {};
                    TriangleMesh tool(std::move(recess));
                    MeshBoolean::cgal::minus(body, tool);
                    return insert;
                }
            }
            if (fit.taper == 0.f) return {};
        }

        if (flat || fit.offset < 0.f) {
            // Build a new rim in the plane perpendicular to the insertion axis.
            // Reproject curved markings onto the original surface, preserving holes.
            Transform3d frame;
            auto outline = paintOutline(face, adjacent, profile, world, frame, flat);
            if (outline.empty()) return {};
            if (fit.offset != 0.f)
                outline = expolygons_simplify(offset_ex(outline, float(scale_(-fit.offset)), jtRound, scale_(.005)), scale_(.001));
            if (outline.size() != 1 || !get_intersections(outline).empty() ||
                !collect_duplicates(to_points(outline)).empty()) return {};
            indexed_triangle_set rebuilt;
            if (flat) {
                its_merge(rebuilt, triangulate_expolygons_3d(outline, 0., NORMALS_UP));
                its_merge_vertices(rebuilt);
                frame.linear().leftCols<2>() /= SCALING_FACTOR;
                for (Vec3f& v : rebuilt.vertices)
                    v = (frame * v.cast<double>()).cast<float>().eval();
            } else {
                if (profile.projected < .25 * profile.area) return {};
                double extent = 1. - fit.offset;
                for (const Vec3f& v : face.vertices)
                    extent = std::max(extent, std::abs(profile.axis.dot(world.linear() *
                        (v.cast<double>() - frame.translation()))) + 1. - fit.offset);
                const Vec3d reach = frame.linear().col(2) * extent;
                frame.translation() += reach;
                Slic3r::Emboss::OrthoProject projection(frame, -2. * reach);
                rebuilt = Slic3r::cut_surface(outline, {body.its}, projection, .5f);
            }
            if (rebuilt.indices.empty()) return {};
            fit.offset = 0.f;
            return fit.extract(body, std::move(rebuilt), world);
        }
        return fit.extract(body, std::move(face), world);
    }

    struct SplitPiece {
        TriangleMesh insert;
        Vec3d axis = Vec3d::Zero();
    };
    static std::string cutColor(TriangleMesh& base, const indexed_triangle_set& region, SplitPiece& out,
                                const Transform3d& world, const PlusArea::SplitSurface* connector,
                                const PlusColorSplit::Settings* rules, int color, int selected,
                                const std::atomic<bool>& cancel)
    {
        auto islands = its_split(region);
        if (islands.empty()) return "No painted faces found.";
        if (islands.size() > 64) return "More than 64 separate regions. Split a smaller selection.";
        double largest_area = 0.;
        for (size_t i = 0; i < islands.size(); ++i) {
            if (cancel.load()) return "Auto Split cancelled.";
            auto& piece = islands[i];
            const auto adjacent = its_face_neighbors(piece);
            const auto profile = PlusColorSplit::measure(piece, adjacent, world);
            const int island = selected >= 0 ? selected : int(i);
            const auto region_name = "Region " + std::to_string(island + 1) + " - ";
            if (profile.area < 5.e-7) return region_name + "No usable painted surface.";
            if (!rules && profile.projected < .08 * profile.area)
                return "This region wraps around the model. Select a smaller area facing one direction.";
            if (profile.area > largest_area) { largest_area = profile.area; out.axis = profile.axis; }
            const bool surface = rules && rules->resolve(color, island, profile) == PlusColorSplit::Method::Surface;
            TriangleMesh cut;
            const bool through = rules && !surface && !profile.closed && profile.projected >= profile.area * (1. - 1.e-9);
            const bool fit_surface = connector && (surface || through || !rules);
            try {
                if (fit_surface) {
                    if (surface && connector->taper == 0.f && connector->offset == 0.f &&
                        connector->clearance == 0.f && connector->gap == 0.f)
                        cut = splitSurfacePaint(base, piece, adjacent, profile, world, connector->depth);
                    else
                        cut = fittedInsert(base, piece, adjacent, profile, world, *connector, through);
                } else {
                    cut = separateSkin(base, std::move(piece));
                }
            } catch (const std::exception&) {
                return region_name + (fit_surface ? "Cannot form this insert. Reduce edge offset, taper or tolerance." :
                                                   "Cannot close this rim. Try Surface.");
            }
            if (base.empty() || cut.empty()) {
                if (fit_surface && connector->offset + connector->clearance > 0.f) {
                    const long hundredths = std::lround(200. * (connector->offset + connector->clearance));
                    return region_name + "No usable outline. This fit needs a width greater than " +
                        std::to_string(hundredths / 100) + "." + (hundredths % 100 < 10 ? "0" : "") +
                        std::to_string(hundredths % 100) + " mm. Reduce Edge offset or Tolerance.";
                }
                if (fit_surface) return region_name + "Cannot form this insert. Check the outline, taper and depth.";
                if (rules) return region_name + "Full cut needs a protruding part with a closed rim. Try Surface.";
                return "Select a protrusion with one closed border or enable Connectors.";
            }
            if (its_num_open_edges(cut.its) || its_num_open_edges(base.its) ||
                its_volume(cut.its) <= 0. || its_volume(base.its) <= 0.)
                return region_name + "Open cut. Try a different region.";
            if (i == 0) out.insert = std::move(cut);
            else out.insert.merge(cut);
        }
        return {};
    }
    bool separate(GLCanvas3D& canvas,bool all=false){
        auto* pl=wxGetApp().plater();
        int id=canvas.get_selection().get_object_idx();
        if(id<0 || size_t(id)>=pl->model().objects.size() || (!all && patch.indices.empty()))return false;
        auto* obj=pathBody(pl->model().objects[id]);
        if(!obj||obj->volumes.size()!=1 || obj->instances.size()!=1 || (!obj->is_cut() && !obj->cut_connectors.empty())){
            warning="Use one part and one instance without pending connectors.";return false;
        }
        auto* vol=obj->volumes.front();
        if(vol->is_texture_displacement_painted() || vol->has_texture_uv() || !vol->is_model_part()){
            warning="Use one model part without UV or displacement textures.";return false;
        }
        if (all && (asParts || !keep[0] || !keep[1])) {
            warning = "Select Objects and keep both pieces for Auto Split."; return false;
        }
        warning.clear();
        wxBusyCursor busy;
        Model results;
        int workingColor = 0;
        try {
            // The dialog can process paint events. Only the worker touches the
            // temporary geometry, and it never accesses the live model or GUI.
            const auto source = vol->get_mesh_shared_ptr();
            const auto stamp = vol->mmu_segmentation_facets.timestamp();
            const auto session = pathRay;
            const auto transform = pathMatrix;
            const bool by_color = mode == 7;
            const auto connector = by_color ? colorFit : splitSurface;
            const bool useConnectors = by_color || splitConnectors;
            // Capture the settings before the modal progress dialog starts processing events.
            const auto splitRules = colorSplit;
            const bool adaptive = by_color;
            const int picked = all ? -1 : selectedIsland;
            auto current = [&] {
                return !all || (wxGetApp().plater() == pl && pl->canvas3D() == &canvas &&
                    PlusToolPanel::splitActive && mode == 7 && pathRay == session &&
                    canvas.get_selection().get_object_idx() == id && size_t(id) < pl->model().objects.size() &&
                    pl->model().objects[id] == obj && obj->volumes.size() == 1 && obj->volumes.front() == vol &&
                    vol->get_mesh_shared_ptr() == source && vol->mmu_segmentation_facets.timestamp() == stamp &&
                    obj->instances.size() == 1 &&
                    (obj->instances.front()->get_matrix()*vol->get_matrix()).matrix().isApprox(transform.matrix()));
            };
            std::vector<int> targets = all ? slots : std::vector<int>{slot};
            int bodyColor = 0;
            if (all && !paint.empty() && !paint.front().indices.empty()) {
                // A stroke in the object's own filament belongs to the same body as
                // the unpainted triangles. It must not be extracted as a second part.
                const int base_slot = std::max(1, vol->extruder_id());
                targets.erase(std::remove(targets.begin(), targets.end(), base_slot), targets.end());
            } else if (all && !paint.empty() && !targets.empty()) {
                auto largest = targets.begin();
                double maxArea = -1.;
                for (auto it = targets.begin(); it != targets.end(); ++it) {
                    const auto& mesh = paint.at(*it);
                    double area = 0.;
                    for (const auto& f : mesh.indices)
                        area += (mesh.vertices[f[1]]-mesh.vertices[f[0]]).cross(mesh.vertices[f[2]]-mesh.vertices[f[0]]).norm();
                    if (area > maxArea) { maxArea = area; largest = it; }
                }
                bodyColor = *largest;
                targets.erase(largest);
            }
            if (targets.empty()) { warning = "Paint at least one region with a different filament from the body."; return false; }
            std::atomic<bool> cancel{false};
            std::unique_ptr<ProgressDialog> progress;
            if (all)
                progress = std::make_unique<ProgressDialog>("Auto Split by Color", "Checking the painted model...", 100,
                    find_toplevel_parent(pl), wxPD_APP_MODAL | wxPD_AUTO_HIDE | wxPD_CAN_ABORT, true);
            auto calculate = [&](const wxString& message, auto operation) {
                if (!progress) return operation();
                if (!progress->Pulse(message) || !current()) { warning = "Auto Split cancelled."; return false; }
                auto work = std::async(std::launch::async, std::move(operation));
                while (work.wait_for(std::chrono::milliseconds(80)) != std::future_status::ready) {
                    if (!progress->Pulse(message) || !current()) cancel.store(true);
                }
                const bool valid = work.get();
                if (cancel.load() || !current()) { warning = "Auto Split cancelled."; return false; }
                return valid;
            };
            TriangleMesh base;
            if (!calculate("Checking the painted model...", [&] {
                if (its_num_open_edges(source->its) || MeshBoolean::cgal::does_self_intersect(*source)) return false;
                base = *source;
                return true;
            })) {
                if (warning.empty()) warning = "Repair the mesh before splitting.";
                return false;
            }
            // Each automatic insert has a single extruder. Remapping MMU paint
            // only to discard it afterwards is particularly costly on dense meshes.
            const bool keepPaint = wxGetApp().app_config->get_bool("keep_painting");
            const bool otherPaint = vol->is_fdm_support_painted() || vol->is_seam_painted() ||
                vol->is_fuzzy_skin_painted() || !vol->painted_modifier_facets.empty();
            auto saved = (!all || (keepPaint && otherPaint)) ? vol->save_painting() : std::nullopt;
            if (all && saved) saved->mmu = {};
            Vec3d bodyAxis = Vec3d::Zero();
            for (size_t i = 0; i < targets.size(); ++i) {
                const int color = targets[i];
                workingColor = color;
                SplitPiece result;
                std::string error;
                const wxString message = wxString::Format("Splitting filament %d  (%d of %d)",color,int(i+1),int(targets.size()));
                if (!calculate(message, [&, region = all ? paint.at(color) : patch] {
                    error = cutColor(base, region, result, transform, useConnectors ? &connector : nullptr,
                                     adaptive ? &splitRules : nullptr, color, picked, cancel);
                    return error.empty();
                })) {
                    if (warning.empty()) warning = (all ? "Filament " + std::to_string(color) + " - " : std::string()) + error;
                    return false;
                }
                auto& insert = result.insert;
                const Vec3d& cut_axis = result.axis;
                for(int k:{0,1}){
                    if(all && !k)continue;
                    if(!all && !keep[k] && !asParts)continue;
                    auto* piece=(asParts && k)?results.objects.front():results.add_object(*obj);
                    auto* v=(asParts && k)?piece->add_volume(*vol):piece->volumes.front();
                    v->reset_extra_facets();v->set_mesh(k?std::move(insert):std::move(base));v->calculate_convex_hull();
                    if(saved && (!k || keepPaint))v->restore_painting(saved);
                    if(k && color>0)v->config.set_key_value("extruder",new ConfigOptionInt(color));
                    v->name=k?"Insert":"Body";piece->invalidate_bounding_box();
                    if(!asParts)piece->name+=all?(" - Color "+std::to_string(color)):(k?" - Insert":" - Body");
                    if(!asParts && (place[k] || flip[k] || showCuts))
                        orient_result(*piece, k, cut_axis * (k ? -1. : 1.));
                }
                if(bodyAxis.isZero())bodyAxis=cut_axis;
            }
            if(all){
                if (!progress->Pulse("Preparing the separate objects...") || !current()) {
                    warning = "Auto Split cancelled."; return false;
                }
                auto* piece=results.add_object(*obj);
                auto* v=piece->volumes.front();
                v->reset_extra_facets();v->set_mesh(std::move(base));v->calculate_convex_hull();
                if(saved)v->restore_painting(saved);
                if(bodyColor)v->config.set_key_value("extruder",new ConfigOptionInt(bodyColor));
                piece->name+=" - Body";piece->invalidate_bounding_box();
                if(place[0] || flip[0] || showCuts)orient_result(*piece,0,bodyAxis);
                progress.reset();
                if (!current()) { warning = "Auto Split cancelled."; return false; }
            }
        } catch(const std::exception&) {
            warning = (all && workingColor > 0 ? "Filament " + std::to_string(workingColor) + " - " : std::string()) +
                (splitConnectors ? "Check edge offset, depth and surface curvature." : "Cannot close the selected surface. Try a smaller region.");
            return false;
        }
        canvas.reset_all_gizmos();
        Plater::TakeSnapshot snapshot(pl,"Surface split");for(auto* p:results.objects)if(p->is_cut()){p->invalidate_cut();p->cut_connectors.clear();}
        pl->apply_cut_object_to_model(id,results.objects);
        return true;
    }
    #include "PlusCutHandles.ipp"
    Vec2d editPoint(const Vec2d& raw)const{
        return inspecting()?transferHandle(raw,wxGetApp().plater()->get_camera(),cutCamera()):raw;
    }
    bool mouse(const wxMouseEvent& e,const Vec2d& raw) {
        if (e.LeftDown() || !e.LeftIsDown() || !smooth_brush())
            stroke_tip.reset();
        if(transformMouse(e,raw))return true;
        const Vec2d p=addPin?raw:editPoint(raw);
        if(!p.allFinite()){
            if(e.LeftUp()){drag=-1;nodeMoving=false;handle=0;}
            return e.LeftDown() || e.LeftIsDown() || e.LeftUp();
        }
        if(mode>=7){
            if(e.LeftDown())startPaint=p;
            if(e.LeftDown()||(mode==8 && !PlusStamp::active(this)&&paintTool!=1 && e.Dragging() && e.LeftIsDown())){
                Vec2d cursor=p;
                if(!PlusStamp::active(this)&&mode==8&&paintTool!=1){if(ortho==1)cursor.x()=startPaint.x();if(ortho==2)cursor.y()=startPaint.y();}
                if (smooth_brush()) {
                    if (stroke_tip) {
                        cursor = PlusStroke::settings.advance(*stroke_tip, cursor);
                        if (cursor == *stroke_tip) return true;
                    }
                    stroke_tip = cursor;
                }
                regionPick(cursor,e.ShiftDown());
            }
            return e.LeftDown() || e.LeftIsDown() || e.LeftUp();
        }
        if(addPin)return options.areaFace?false:placePin(e,p);
        if(onFace()&&!faceOrigin){
            if(e.LeftDown()&&!pickSurface(p))warning="Pick a visible face of one solid.";
            return e.LeftDown()||e.LeftUp();
        }
        if(nodeMouse(e,p))return true;
        if(!nodes.empty() && mode==5){
            if(e.LeftDown()&&!points.empty()&&(eraseAt()-p).norm()<12)clear();
            return e.LeftDown()||e.LeftUp()||e.LeftIsDown();
        }
        if(mode==5&&smoothPath&&closed&&ringAxis<0){
            if(e.LeftDown()&&!points.empty()&&(eraseAt()-p).norm()<12){clear();return true;}
            return false;
        }
        if(mode==5)return pathMouse(e,p);
        if(e.LeftDown()){
            if(!points.empty() && (eraseAt()-p).norm()<12){clear();return true;}
            warning.clear();last=p;drag=-2;

            if(!points.empty()){
                if(nodes.empty() && mode!=6)for(int i=0;i<int(points.size());i+=mode==2?18:1)
                    if((points[i]-p).norm()<7){drag=i;return true;}
                if(insideShape(p)){drag=-3;return true;}
            }
            if(!points.empty()){drag=-1;return true;}
            if(mode==6){drag=-1;return true;}
            start=p;sectionAngle=0;points.clear();face=0;return true;
        }
        if(e.LeftUp()){
            if(mode==4 && drag==-2){
                if(points.size()>2 && (points.front()-points.back()).norm()<4)points.pop_back();
                if(area()<0)std::reverse(points.begin(),points.end());
            }
            drag=-1;return true;
        }
        if(!e.Dragging() || !e.LeftIsDown() || drag==-1)return false;
        if(drag==-2)make(p);
        else if(drag==-3){for(auto& pt:points)pt+=p-last;for(auto& n:nodes)n.p+=p-last;}
        else if(mode==2){
            Vec2d mid=center(),r=(points[0]-mid).cwiseAbs();
            r.y()=std::abs(points[18].y()-mid.y());
            int axis=drag%36==0?0:1;
            r[axis]=std::abs(p[axis]-mid[axis]);
            if(square)r=Vec2d::Constant(r[axis]);
            for(int i=0;i<72;++i){
                double a=6.283185307179586*i/72;
                points[i]=mid+r.cwiseProduct(Vec2d(std::cos(a),std::sin(a)));
            }
        } else points[drag]=p;
        last=p;return true;
    }
    void draw() const {
        drawHandles();
        if(mode==8&&edit.grip<0&&pathRay&&(paintTool==0||paintTool==3)&&!ImGui::GetIO().WantCaptureMouse){
            auto& cam=wxGetApp().plater()->get_camera();
            ImVec2 m=ImGui::GetIO().MousePos;
            if (smooth_brush() && stroke_tip && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
                PlusStroke::draw_rope(*stroke_tip, Vec2d(m.x, m.y));
                m = ImVec2(float(stroke_tip->x()), float(stroke_tip->y()));
            }
            Vec3f hit,n;
            if(pathRay->closest_hit(Vec2d(m.x,m.y),pathMatrix,cam,hit,n)){
                Vec3d p=pathMatrix*hit.cast<double>();
                float r=float((screen(p+cam.get_dir_right()*double(radius),cam)-screen(p,cam)).norm());
                auto* draw=ImGui::GetForegroundDrawList();
                if(PlusStamp::outline(this,r))return;
                draw->AddCircle(m,r,IM_COL32(0,0,0,200),64,3.f);
                draw->AddCircle(m,r,erase||ImGui::GetIO().KeyShift?IM_COL32(255,91,101,255):IM_COL32(255,165,105,255),64,1.5f);
            }
        }
        if(addPin&&cutView&&selectedPin>=0&&selectedPin<int(pins.size()))
            activePin(pinPoint(pins[selectedPin]),wxGetApp().plater()->get_camera());
        if(mode>=7||points.empty() || addPin)return;
        if(supportedShape())volumePreview();
        const bool projected=inspecting();
        auto* dl=ImGui::GetBackgroundDrawList();
        auto xy=[this,projected](const Vec2d& v){
            const auto q=projected?displayHandle(v):v;
            return ImVec2(float(q.x()),float(q.y()));
        };
        std::vector<Eigen::Vector3i> fill;
        bool good=mode==5 ? pathVisible : triangulate(fill);
        if(good && !projected && !tintShown){
            auto flags=dl->Flags;dl->Flags&=~ImDrawListFlags_AntiAliasedFill;
            for(auto& t:fill)dl->AddTriangleFilled(xy(points[t[0]]),xy(points[t[1]]),xy(points[t[2]]),IM_COL32(255,136,54,76));
            dl->Flags=flags;
        }
        if(drag!=-2){
            auto a=xy(eraseAt());
            auto m=ImGui::GetIO().MousePos;
            bool hot=std::hypot(m.x-a.x,m.y-a.y)<12.f;
            dl->AddCircleFilled(ImVec2(a.x,a.y+2.f),11.f,IM_COL32(0,0,0,100));
            dl->AddCircleFilled(a,10.f,hot?IM_COL32(227,65,75,255):IM_COL32(148,149,156,255));
            if(good && readyForQuickCut()){
                auto c=xy(cutAt());bool over=std::abs(m.x-c.x)<=23 && std::abs(m.y-c.y)<=11;
                dl->AddRectFilled(ImVec2(c.x-23,c.y-9),ImVec2(c.x+23,c.y+13),IM_COL32(0,0,0,100),6.f);
                dl->AddRectFilled(ImVec2(c.x-23,c.y-11),ImVec2(c.x+23,c.y+11),over?IM_COL32(255,175,134,255):IM_COL32(255,140,110,255),6.f);
                auto extent=ImGui::CalcTextSize("CUT");
                dl->AddText(ImVec2(c.x-extent.x*.5f,c.y-extent.y*.5f),IM_COL32(25,25,30,255),"CUT");
            }
            for(float b:{-4.f,4.f})dl->AddLine(ImVec2(a.x-4,a.y-b),ImVec2(a.x+4,a.y+b),IM_COL32_WHITE,1.8f);
        }
        ImU32 color=good?IM_COL32(255,154,124,255):IM_COL32(255,60,60,255);
        if(mode==5 && pathVisible){
            auto& view=wxGetApp().plater()->get_camera();
            for(size_t i=1;i<surface.size();++i)
                dl->AddLine(xy(screen(surface[i-1],view)),xy(screen(surface[i],view)),IM_COL32(255,154,124,255),2.f);
            if(closed && !surface.empty())dl->AddLine(xy(screen(surface.back(),view)),xy(screen(surface.front(),view)),color,2.f);
        }else for(size_t i=0;i<points.size();++i){
            if(mode==5&&!closed&&i+1==points.size())break;
            dl->AddLine(xy(points[i]),xy(points[(i+1)%points.size()]),color,2.f);
        }
        if(!nodes.empty()){
            for(int i=0;i<int(nodes.size());++i){
                auto& n=nodes[i];
                if(n.smooth)for(auto& h:{n.in,n.out}){
                    dl->AddLine(xy(n.p),xy(n.p+h),IM_COL32_WHITE,1.3f);
                    dl->AddCircleFilled(xy(n.p+h),4.5f,IM_COL32(255,131,160,255));
                }
                dl->AddCircleFilled(xy(n.p),i==node?7.f:5.f,ImGui::GetIO().KeyShift?IM_COL32(242,48,61,255):color);
                dl->AddCircleFilled(xy(n.p),2.5f,IM_COL32_WHITE);
            }
            if(mode!=5&&node>=0&&node<int(nodes.size())&&nodes.size()>3&&!addPin)drawPointDelete(dl,xy(nodes[node].p+Vec2d(17,-17)),1.f);
        }else for(size_t i=0;i<points.size();i+=mode==2?18:1){
            dl->AddCircleFilled(xy(points[i]),6.f,mode==5&&ringSelection==int(i)?IM_COL32(255,123,155,255):color);
            dl->AddCircleFilled(xy(points[i]),3.f,IM_COL32_WHITE);
        }
        if(mode!=5 && (place[0] || place[1]) && face<int(points.size()))
            dl->AddLine(xy(points[face]),xy(points[(face+1)%points.size()]),IM_COL32(0,200,255,255),4.f);
        for(auto& pin:pins)dl->AddCircleFilled(xy(ringAxis>=0?screen(pin.worldPoint,wxGetApp().plater()->get_camera()):pointAt(pin)),7.f,(&pin-pins.data())==selectedPin?IM_COL32(0,240,235,255):IM_COL32(255,235,0,255));

    }
    int selectedPin=-1;
    std::vector<Pin> savedPins;
    std::vector<double> marks;
    std::vector<std::vector<double>> spans;
    std::vector<Vec3d> lastRays;
    double heightMM=0,perimeterMM=0;
    void sampleWall(GLCanvas3D& canvas){
        auto* pl=wxGetApp().plater();
        int id=canvas.get_selection().get_object_idx();
        if(id<0 || size_t(id)>=pl->model().objects.size())return;
        auto* obj=pathBody(pl->model().objects[id]);
        if(!obj||obj->volumes.size()!=1 || obj->instances.size()!=1)return;
        auto* vol=obj->volumes.front();
        const auto& cam=cutCamera();
        Transform3d tr=obj->instances.front()->get_matrix()*vol->get_matrix(),inv=tr.inverse();
        Vec3d normal=cam.get_dir_forward();
        std::vector<Vec3d> rays;
        for(auto& p:points){
            Vec3d o,d;
            MeshRaycaster::line_from_mouse_pos(p,Transform3d::Identity(),cam,o,d);
            rays.push_back(inv*o);rays.push_back(inv.linear()*d);
        }
        if(rays==lastRays)return;
        spans.clear();marks.clear();
        double lo=1e30,hi=-1e30;
        for(auto& v:vol->mesh().its.vertices){
            double z=normal.dot(tr*v.cast<double>());lo=std::min(lo,z);hi=std::max(hi,z);
        }
        heightMM=hi-lo-2.;
        if(heightMM<1e-5)return;
        auto project=[&](const Vec2d& p,double z)->Vec3d{
            Vec3d o,d;MeshRaycaster::line_from_mouse_pos(p,Transform3d::Identity(),cam,o,d);
            return o+d*((z-normal.dot(o))/normal.dot(d));
        };
        marks.push_back(0);
        for(size_t i=0;i<points.size();++i)
            marks.push_back(marks.back()+(project(points[i],(lo+hi)*.5)-project(points[(i+1)%points.size()],(lo+hi)*.5)).norm());
        perimeterMM=marks.back();
        if(perimeterMM<1e-5)return;
        for(double& x:marks)x/=perimeterMM;
        AABBMesh mesh(vol->mesh());
        spans.resize(800);
        for(size_t i=0;i<spans.size();++i){
            double u=(i+.5)/spans.size();
            Pin pin=options;mapPin(pin,u,.5);
            Vec2d p=pointAt(pin);
            Vec3d o=inv*project(p,lo),d=(inv*project(p,hi)-o).normalized();
            auto& col=spans[i];
            for(auto& hit:mesh.query_ray_hits(o,d)){
                if(hit.is_hit())col.push_back((normal.dot(tr*hit.position())-lo-1.)/heightMM);
            }
            std::sort(col.begin(),col.end());
            col.erase(std::unique(col.begin(),col.end(),[](double a,double b){return std::abs(a-b)<1e-6;}),col.end());
        }
        lastRays=std::move(rays);
    }
    void mapPin(Pin& pin,double u,double v) const {
        pin.edge=int(std::upper_bound(marks.begin(),marks.end(),u)-marks.begin())-1;
        pin.t=(u-marks[pin.edge])/(marks[pin.edge+1]-marks[pin.edge]);
        pin.level=float(v*100);
    }
    void connectorMenu(GLCanvas3D& canvas){
        if(!cutView)sampleWall(canvas);
        if(spans.empty())return;
        float s=canvas.get_scale();
        float w=320.f*s;
        float h=std::clamp(float(w*heightMM/perimeterMM),120.f*s,260.f*s);

        ImGui::TextUnformatted("Click to place, drag to move.\nRight-click to delete.");
        auto p=ImGui::GetCursorScreenPos();
        ImGui::InvisibleButton("##surface",ImVec2(w,h));
        auto* dl=ImGui::GetWindowDrawList();
        dl->AddRectFilled(p,ImVec2(p.x+w,p.y+h),IM_COL32(29,30,35,255));
        for(size_t i=0;i<spans.size();++i){
            auto& c=spans[i];
            for(size_t j=1;j<c.size();j+=2)
                dl->AddRectFilled(ImVec2(p.x+w*i/spans.size(),p.y+h*c[j-1]),ImVec2(p.x+w*(i+1)/spans.size()+.5f,p.y+h*c[j]),IM_COL32(115,119,129,255));
        }
        if(mode==1 || mode==3)for(double u:marks)
            dl->AddLine(ImVec2(p.x+u*w,p.y),ImVec2(p.x+u*w,p.y+h),IM_COL32(255,255,255,100));
        auto m=ImGui::GetMousePos();
        auto pos=[&](const Pin& q){return ImVec2(p.x+w*(marks[q.edge]+q.t*(marks[q.edge+1]-marks[q.edge])),p.y+h*q.level*.01f);};
        int hit=-1;
        for(int i=0;i<int(pins.size());++i){
            auto a=pos(pins[i]);
            if(std::hypot(m.x-a.x,m.y-a.y)<10*s)hit=i;
        }
        if(ImGui::IsItemHovered() && ImGui::IsMouseClicked(1) && hit>=0){
            pins.erase(pins.begin()+hit);selectedPin=-1;
        }
        bool clicked=ImGui::IsItemClicked();
        if(clicked)selectedPin=hit;
        if(clicked || (ImGui::IsItemActive() && selectedPin>=0 && ImGui::IsMouseDragging(0))){
            double u=std::clamp((m.x-p.x)/w,.0001f,.9999f),v=(m.y-p.y)/h;
            auto& c=spans[size_t(u*spans.size())];
            bool ok=false;
            for(size_t j=1;j<c.size();j+=2)if(v>c[j-1] && v<c[j])ok=true;
            if(ok){
                if(selectedPin<0){selectedPin=int(pins.size());pins.push_back(options);}
                mapPin(pins[selectedPin],u,v);face=pins[selectedPin].edge;warning.clear();
            }else warning="Place the connector on the grey surface.";
        }
        for(int i=0;i<int(pins.size());++i){
            auto a=pos(pins[i]);
            dl->AddCircleFilled(a,8*s,i==selectedPin?IM_COL32(0,240,235,255):IM_COL32(255,235,0,255));
            dl->AddCircleFilled(a,3*s,IM_COL32(185,168,0,255));
        }
    }
    struct TintPreview {
        std::unique_ptr<GLModel> parts[2];
        std::unique_ptr<GLModel> source, cutter;
        bool stencil=false;
        int width=0, height=0;
        std::vector<Vec2d> outline;
        Transform3d pose=Transform3d::Identity();
        Matrix4d project=Matrix4d::Identity();
        std::weak_ptr<const TriangleMesh> original;
        double start=0,depth=0,reference=0;
        bool limited=false;
        using Pair=std::array<TriangleMesh,2>;
        std::future<Pair> work;
        unsigned generation=0,running=0;
    };
    bool tintShown = false;
    bool updateTint(GLCanvas3D& canvas,TintPreview& tint){
        auto* pl=wxGetApp().plater();
        int id=canvas.get_selection().get_object_idx();
        if(id<0||size_t(id)>=pl->model().objects.size())return false;
        auto obj=pl->model().objects[id];
        if(obj->instances.size()!=1||obj->volumes.size()!=1)return false;
        auto vol=obj->volumes.front();
        const Transform3d pose=obj->instances.front()->get_matrix()*vol->get_matrix();
        const auto& cam=cutCamera();
        const Matrix4d matrix=cam.get_projection_matrix().matrix()*cam.get_view_matrix().matrix();
        const double ref=onFace()&&faceOrigin?cam.get_dir_forward().dot(*faceOrigin):0;
        const bool stencil=OpenGLManager::stencil_bits()>0;
        const bool sourceChanged=tint.original.lock()!=vol->get_mesh_shared_ptr();
        const auto& vp=cam.get_viewport();
        if(sourceChanged || tint.stencil!=stencil || tint.outline!=points || tint.start!=startOffset ||
           tint.depth!=cutDepth || tint.reference!=ref || tint.limited!=limited() ||
           tint.width!=vp[2] || tint.height!=vp[3] ||
           !tint.pose.matrix().isApprox(pose.matrix()) || !matrix.isApprox(tint.project)){
            ++tint.generation;
            if(sourceChanged) tint.source.reset();
            tint.cutter.reset();
            tint.parts[0].reset();tint.parts[1].reset();
            tint.stencil=stencil;tint.width=vp[2];tint.height=vp[3];
            tint.original=vol->get_mesh_shared_ptr();tint.pose=pose;tint.project=matrix;tint.outline=points;
            tint.start=startOffset;tint.depth=cutDepth;tint.reference=ref;tint.limited=limited();
        }
        // Only framebuffers without a stencil attachment need mesh booleans.
        if(!stencil && tint.work.valid()){
            if(tint.work.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready){
                canvas.request_extra_frame();return false;
            }
            auto pieces=tint.work.get();
            if(tint.running==tint.generation&&!pieces[0].empty()&&!pieces[1].empty()){
                for(int k:{0,1}){
                    pieces[k].transform(pose,true);
                    tint.parts[k]=std::make_unique<GLModel>();tint.parts[k]->init_from(pieces[k]);
                }
            }
        }
        if(tint.running!=tint.generation){
            if(!stencil && ImGui::GetIO().MouseDown[0]){
                canvas.request_extra_frame();return false;
            }
            tint.running=tint.generation;
            auto prior=warning;
            apply(canvas,false,&tint);
            warning=prior;
            if(!stencil)canvas.request_extra_frame();
        }
        return stencil ? tint.cutter && tint.source : tint.parts[0] && tint.parts[1];
    }
    bool apply(GLCanvas3D& canvas,bool preview=false,TintPreview* tint=nullptr) {
        auto* pl=wxGetApp().plater();
        int id=canvas.get_selection().get_object_idx();
        if(id<0 || size_t(id)>=pl->model().objects.size() || !valid())return false;
        auto* obj=pathBody(pl->model().objects[id]);
        if(!obj||obj->volumes.size()!=1 || obj->instances.size()!=1 || (!obj->is_cut() && !obj->cut_connectors.empty()) ||
           obj->volumes.front()->is_texture_displacement_painted() || obj->volumes.front()->has_texture_uv() || !obj->volumes.front()->is_model_part()){
            warning="Use one part and one instance without UV or displacement textures, pending connectors.";return false;
        }
        auto* vol=obj->volumes.front();
        const auto& cam=cutCamera();
        Transform3d tr=obj->instances.front()->get_matrix()*vol->get_matrix();
        Transform3d inv=tr.inverse();
        const Vec3d normal=cam.get_dir_forward();
        double lo=1e30,hi=-1e30;
        for(const auto& v:vol->mesh().its.vertices){
            double z=normal.dot(tr*v.cast<double>());lo=std::min(lo,z);hi=std::max(hi,z);
        }
        indexed_triangle_set its;
        int n=ringAxis>=0?int(surface.size()):int(points.size());
        if(ringAxis>=0)its=localDisc?openDisc():boxCutter();
        else {
        double front=lo,back=hi;interval(front,back);
        if(front>=hi||back<=lo){warning="The selected depth interval misses the model.";return false;}
        for(double depth:{front,back})for(const auto& p:points){
            Vec3d origin,dir;
            MeshRaycaster::line_from_mouse_pos(p,Transform3d::Identity(),cam,origin,dir);
            double den=normal.dot(dir);
            if(std::abs(den)<1e-10)return false;
            Vec3d pt=inv*(origin+dir*((depth-normal.dot(origin))/den));
            if(!pt.allFinite())return false;
            its.vertices.push_back(pt.cast<float>());
        }
        for(int i=0;i<n;++i){
            int j=(i+1)%n;
            its.indices.emplace_back(i,j,j+n);its.indices.emplace_back(i,j+n,i+n);
        }
        std::vector<Eigen::Vector3i> caps;
        if(!triangulate(caps))return false;
        for(auto& f:caps){
            its.indices.emplace_back(f[0],f[2],f[1]);its.indices.emplace_back(n+f[0],n+f[1],n+f[2]);
        }
        }
        if(!(ringAxis>=0&&localDisc)&&its_volume(its)<0)its_flip_triangles(its);
        if(tint && tint->stencil) {
            if (!tint->source) {
                tint->source=std::make_unique<GLModel>();
                tint->source->init_from(vol->mesh());
            }
            tint->cutter=std::make_unique<GLModel>();
            tint->cutter->init_from(its);
            return true;
        }
        if(tint){
            tint->work=std::async(std::launch::async,[source=vol->get_mesh_shared_ptr(),tool=std::move(its)]()mutable->TintPreview::Pair{
                try{
                    TriangleMesh cutter(std::move(tool));
                    if(its_num_open_edges(source->its)||MeshBoolean::cgal::does_self_intersect(*source)||
                       MeshBoolean::cgal::does_self_intersect(cutter))return {};
                    TintPreview::Pair out{*source,TriangleMesh{}};
                    out[1]=MeshBoolean::cgal::split_surface(out[0],cutter);
                    return out;
                }catch(...){return {};}
            });
            return true;
        }
        wxBusyCursor busy;
        Model pieces;
        try {
            TriangleMesh cutter(std::move(its));
            if(its_num_open_edges(vol->mesh().its) || MeshBoolean::cgal::does_self_intersect(vol->mesh())){
                warning="Repair the mesh before cutting.";return false;
            }
            TriangleMesh solids[2]={vol->mesh(),vol->mesh()};
            if(ringAxis>=0&&localDisc){
                const double original=std::abs(its_volume(vol->mesh().its));
                auto closed=[&]{
                    double total=0;
                    for(auto& solid:solids){
                        if(solid.empty()||its_num_open_edges(solid.its))return false;
                        double volume=its_volume(solid.its);if(!(volume>0))return false;
                        total+=volume;
                    }
                    return std::abs(total-original)<=.0005*original;
                };
                auto disc=[&]{
                    for(int side=0;side<2;++side){
                        std::vector<TriangleMesh> pieces;
                        MeshBoolean::mcut::make_boolean(vol->mesh(),cutter,pieces,side?"INTERSECTION":"A_NOT_B");
                        if(pieces.size()!=1)return false;
                        solids[side]=std::move(pieces.front());
                    }
                    return closed();
                };
                bool ok=false;
                try{ok=disc();}catch(const std::exception&){}
                if(!ok){
                    // A radial cap can also be represented by a closed cutter when the
                    // loop encloses the section. Reject cutters crossing themselves.
                    auto capped=boxCutter();
                    if(its_volume(capped)<0)its_flip_triangles(capped);
                    TriangleMesh tool(std::move(capped));
                    if(its_num_open_edges(tool.its)||MeshBoolean::cgal::does_self_intersect(tool)){
                        warning="Cut boundary crosses itself. Move overlapping anchors.";return false;
                    }
                    solids[0]=solids[1]=vol->mesh();
                    MeshBoolean::cgal::minus(solids[0],tool);
                    MeshBoolean::cgal::intersect(solids[1],tool);
                    if(!closed()){warning="Surface path produced an open or empty piece.";return false;}
                }
            }else{
                MeshBoolean::cgal::minus(solids[0],cutter);
                MeshBoolean::cgal::intersect(solids[1],cutter);
            }
            auto world=[&](int i)->Vec3d{return tr*cutter.its.vertices[i].cast<double>();};
            auto outward=[&](int i)->Vec3d{
                if(ringAxis>=0)return ringNormal(i);
                return (world((i+1)%n)-world(i)).cross(world(i+n)-world(i)).normalized();
            };
            if(preview){
                if(solids[0].empty() || solids[1].empty()){warning="Draw across the model first.";return false;}
                if(ringAxis<0){sampleWall(canvas);if(spans.empty()){warning="Cannot map this cut surface. Adjust the path or viewing angle.";return false;}}

                axes.clear();for(int i=0;i<n;++i)axes.push_back(outward(i));
                AABBMesh original(vol->mesh());
                double largest=0.;
                for(int k:{0,1}){
                    indexed_triangle_set skin,seam;
                    skin.vertices=solids[k].its.vertices;seam.vertices=skin.vertices;
                    for(auto& f:solids[k].its.indices){
                        auto& v=skin.vertices;
                        Vec3d center=(v[f[0]].cast<double>()+v[f[1]].cast<double>()+v[f[2]].cast<double>())/3.;
                        if(original.squared_distance(center)<1.e-10)skin.indices.push_back(f);
                        else{
                            seam.indices.push_back(f);
                            if(k){
                                Vec3d a=tr*v[f[0]].cast<double>(),b=tr*v[f[1]].cast<double>(),c=tr*v[f[2]].cast<double>();
                                Vec3d normal=(b-a).cross(c-a);
                                if(normal.norm()>largest){largest=normal.norm();reference=normal.normalized();}
                            }
                        }
                    }
                    if(seam.indices.empty()){warning="No shared cut surface.";return false;}
                    solids[k].transform(tr,true);
                    pickers[k]=std::make_unique<MeshRaycaster>(solids[k]);
                    bodies[k].reset();
                    if(!skin.indices.empty()){
                        TriangleMesh body(std::move(skin));body.transform(tr,true);
                        bodies[k]=std::make_unique<GLModel>();bodies[k]->init_from(body);
                    }
                    TriangleMesh side(std::move(seam));side.transform(tr,true);
                    cuts[k]=std::make_unique<GLModel>();cuts[k]->init_from(side);
                    // Trace only the open rim of the seam. Interior triangle edges
                    // occur twice and must not show through the gray cut surface.
                    std::map<std::pair<int,int>,int> uses;
                    for(const auto& tri:side.its.indices)for(int e=0;e<3;++e){
                        int a=tri[e],b=tri[(e+1)%3];
                        ++uses[{std::min(a,b),std::max(a,b)}];
                    }
                    GLModel::Geometry rim;
                    rim.format={GLModel::Geometry::EPrimitiveType::Lines,GLModel::Geometry::EVertexLayout::P3};
                    unsigned int id=0;
                    for(const auto& edge:uses)if(edge.second==1){
                        rim.add_vertex(side.its.vertices[edge.first.first]);
                        rim.add_vertex(side.its.vertices[edge.first.second]);
                        rim.add_line(id,id+1);id+=2;
                    }
                    outlines[k].reset();
                    if(id){
                        outlines[k]=std::make_unique<GLModel>();
                        outlines[k]->init_from(std::move(rim));
                    }
                }
                lastView=normal;visibleSide=1;
                nearDepth=lo+1.;farDepth=hi-1.;
                cutView=cam;canvas.toggle_model_objects_visibility(false,pl->model().objects[id]);
                canvas.set_as_dirty();canvas.request_extra_frame();warning.clear();return true;
            }
            if(mode==5 ? splitConnectors : areaEnabled){
                int male=options.plugInside?1:0;
                try{
                    if(mode==5)PlusArea::attachPath(solids[male],solids[1-male],vol->mesh(),tr,splitSurface);
                    else PlusArea::attach(solids[male],solids[1-male],vol->mesh(),tr,options.inset,options.loft,options.depth,options.clearance,options.depthGap);
                }catch(const std::exception& ex){
                    BOOST_LOG_TRIVIAL(error)<<"Orca PLUS surface connector failed: "<<ex.what();
                    warning=mode==5 && splitSurface.offset<0.f ?
                        "Connector cannot fit inside the shell. Reduce expansion or increase Inward taper." :
                        "Area failed. Check offset, depth and curvature.";
                    return false;
                }
            }
            std::vector<std::pair<Vec3d,double>> used;
            std::vector<TriangleMesh> dowels;
            for(const auto& pin:pins){
                const Vec3d axis=outward(pin.edge)*(pin.plugInside?1.:-1.);
                Vec3d origin,dir;
                if(ringAxis<0)MeshRaycaster::line_from_mouse_pos(pointAt(pin),Transform3d::Identity(),cam,origin,dir);
                const double z=lo+1.+(hi-lo-2.)*pin.level/100.;
                Vec3d at=pin.worldPoint;
                if(ringAxis<0)at=origin+dir*((z-normal.dot(origin))/normal.dot(dir));
                double r=pin.diameter*.5,depth=pin.depth,gap=pin.clearance;
                for(auto& prev:used)if((prev.first-at).norm()<prev.second+r+gap){
                    warning="Connectors overlap.";return false;
                }
                used.emplace_back(at,r+gap);
                const bool dowel=pin.type==CutConnectorType::Dowel;
                double below=dowel?depth:.18;
                auto create=[&](double radius,double back,double front,bool socket=false){
                    TriangleMesh mesh=connectorSolid(pin,radius,back+front,back,socket);
                    Transform3d local=inv*connectorPose(pin,axis,at,back);
                    mesh.transform(local,true);return mesh;
                };
                if(pin.threaded&&!allowThread()){warning="Thread requires a flat cut.";return false;}
                if(pin.threaded&&(depth<pin.pitch*1.5||pin.threadDepth>=r*.45||depth/pin.pitch>60)){
                    warning="Thread needs at least 1.5 turns, at most 60, and a larger core.";return false;
                }
                auto test=create(r+gap+.15,below+.12,depth+pin.depthGap+.15,true);
                MeshBoolean::cgal::minus(test,vol->mesh());
                if(!test.empty()){warning="Not enough material. Adjust position or depth.";return false;}
                auto peg=create(r,below,depth);
                auto hole=create(r+gap,below+(dowel?pin.depthGap:0.),depth+pin.depthGap,true);
                int male=pin.plugInside?1:0,female=1-male;
                double before=its_volume(solids[male].its),outside=its_volume(solids[female].its);
                if(dowel){
                    auto otherHole=hole;
                    MeshBoolean::cgal::minus(solids[male],otherHole);
                    dowels.push_back(std::move(peg));
                }else MeshBoolean::cgal::plus(solids[male],peg);
                MeshBoolean::cgal::minus(solids[female],hole);
                if((dowel?its_volume(solids[male].its)>=before:its_volume(solids[male].its)<=before) ||
                   its_volume(solids[female].its)>=outside){
                    warning="Connector misses the cut surface.";return false;
                }
            }
            // The input stays intact until both Boolean outputs and their painting are valid.
            auto saved=wxGetApp().app_config->get_bool("keep_painting")?vol->save_painting():std::nullopt;
            for(auto& pin:dowels){
                auto* piece=pieces.add_object(*obj);
                auto* v=piece->volumes.front();
                v->reset_extra_facets();v->set_mesh(std::move(pin));v->calculate_convex_hull();v->name="Dowel";
                piece->name+=" - Dowel";piece->invalidate_bounding_box();piece->ensure_on_bed();
            }
            for(int k=0;k<2;k++){
                auto& part=solids[k];
                if(part.empty() || its_num_open_edges(part.its) || !(its_volume(part.its)>1e-8f)){
                    warning="Draw across the model to make two solids.";return false;
                }
                if(!keep[k])continue;
                auto* piece=(asParts && k)?pieces.objects.front():pieces.add_object(*obj);
                auto* v=(asParts && k)?piece->add_volume(*vol):piece->volumes.front();
                v->reset_extra_facets();v->set_mesh(std::move(part));
                if(saved)v->restore_painting(saved);
                v->calculate_convex_hull();
                v->name=k?"Inside":"Outside";
                piece->invalidate_bounding_box();
                if(!asParts)piece->name+=k?" - Inside":" - Outside";
                if(!asParts && (place[k] || flip[k] || showCuts))
                    orient_result(*piece, k, (place[k] || showCuts) ? Vec3d(outward(face%n)*(k?1.:-1.)) : Vec3d::Zero());
            }
        } catch(const std::exception& ex){BOOST_LOG_TRIVIAL(error)<<"Orca PLUS shape cut mode "<<mode<<" failed: "<<ex.what();warning="Cut failed. Check the mesh and outline.";return false;}
        const auto& result=pieces.objects;
        canvas.reset_all_gizmos();
        Plater::TakeSnapshot snapshot(pl,"Shape cut");
        for(auto* p:result)if(p->is_cut()){p->invalidate_cut();p->cut_connectors.clear();}
        pl->apply_cut_object_to_model(id,result);
        return true;
    }
};
thread_local PlusShapeCut plusShape;
thread_local int rememberedCut=0, rememberedSplit=6;
static bool partsSwitch(ImGuiWrapper* ui,bool& parts,float scale){
    int selected=parts?1:0;
    ui->push_multi_switch_style(scale);
    bool changed=ui->multi_switch("##cutOutput",{"Objects","Parts"},selected);
    ui->pop_multi_switch_style();
    if(changed)parts=selected==1;
    return changed;
}
void PlusShapeCut::chooseSTL(wxString path){
    if(pickingSTL)return;
    pickingSTL=true;
    wxGetApp().CallAfter([path]() mutable {
        if(!plusShape.pickingSTL)return;
        plusShape.pickingSTL=false;
        if(!path.Lower().EndsWith(".stl"))return;
        try{
            TriangleMesh part;
            if(wxFileName(path).GetSize().GetValue()<=25000000)part.ReadSTLFile(path.ToStdString(wxConvUTF8).c_str());
            if(part.empty()||
               part.its.indices.size()>100000||its_num_open_edges(part.its)||its_volume(part.its)<=0||its_number_of_patches(part.its)!=1||MeshBoolean::cgal::does_self_intersect(part)){
                Slic3r::GUI::plusNotice("Use a single closed solid, up to 100,000 triangles and 25 MB.","STL",wxOK|wxICON_WARNING);return;
            }
            auto box=part.bounding_box();Vec3d center=box.center();double r=0,h=box.max.z()-box.min.z();
            for(auto& v:part.its.vertices)r=std::max(r,std::hypot(v.x()-center.x(),v.y()-center.y()));
            if(!(h>1.e-6&&r>1.e-6))return;
            for(auto& v:part.its.vertices){v.x()=float((v.x()-center.x())/r);v.y()=float((v.y()-center.y())/r);v.z()=float((v.z()-box.min.z())/h);}
            plusShape.imported=std::make_shared<indexed_triangle_set>(std::move(part.its));
            plusShape.importedName=wxFileName(path).GetFullName().ToStdString(wxConvUTF8);
            if(auto* pl=wxGetApp().plater())pl->get_view3D_canvas3D()->set_as_dirty();
        }catch(...){Slic3r::GUI::plusNotice("Cannot read this mesh.","STL",wxOK|wxICON_ERROR);}
    });
}
}
static const ColorRGBA GRABBER_COLOR = ColorRGBA::YELLOW();
// ORCA: part colors follow the color set
static const ColorRGBA& upper_part_color() { return ui_colors().cut_pair[0]; }
static const ColorRGBA& lower_part_color() { return ui_colors().cut_pair[1]; }
static const ColorRGBA MODIFIER_COLOR   = ColorRGBA(0.75f, 0.75f, 0.75f, 0.5f);

// connector colors
static const ColorRGBA PLAG_COLOR           = ColorRGBA::YELLOW();
static const ColorRGBA DOWEL_COLOR          = ColorRGBA::DARK_YELLOW();
static const ColorRGBA HOVERED_PLAG_COLOR   = ColorRGBA::CYAN();
static const ColorRGBA HOVERED_DOWEL_COLOR  = ColorRGBA(0.0f, 0.5f, 0.5f, 1.0f);
static const ColorRGBA SELECTED_PLAG_COLOR  = ColorRGBA::CYAN();
static const ColorRGBA SELECTED_DOWEL_COLOR = ColorRGBA::CYAN();
static const ColorRGBA CONNECTOR_DEF_COLOR  = ColorRGBA(1.0f, 1.0f, 1.0f, 0.5f);
static const ColorRGBA CONNECTOR_ERR_COLOR  = ColorRGBA(1.0f, 0.3f, 0.3f, 0.5f);
static const ColorRGBA HOVERED_ERR_COLOR    = ColorRGBA(1.0f, 0.3f, 0.3f, 1.0f);

static const ColorRGBA CUT_PLANE_DEF_COLOR  = ColorRGBA(0.9f, 0.9f, 0.9f, 0.5f);
static const ColorRGBA CUT_PLANE_ERR_COLOR  = ColorRGBA(1.0f, 0.3f, 0.3f, 0.5f); // ORCA: darker red, also visible with red-green colorblindness

const unsigned int AngleResolution = 64;
const unsigned int ScaleStepsCount = 72;
const float ScaleStepRad = 2.0f * float(PI) / ScaleStepsCount;
const unsigned int ScaleLongEvery = 2;
const float ScaleLongTooth = 0.1f; // in percent of radius
const unsigned int SnapRegionsCount = 8;

const float         UndefFloat = -999.f;
const std::string   UndefLabel = " ";

using namespace Geometry;

// Generates mesh for a line
static GLModel::Geometry its_make_line(Vec3f beg_pos, Vec3f end_pos)
{
    GLModel::Geometry init_data;
    init_data.format = { GLModel::Geometry::EPrimitiveType::Lines, GLModel::Geometry::EVertexLayout::P3 };
    init_data.reserve_vertices(2);
    init_data.reserve_indices(2);

    // vertices
    init_data.add_vertex(beg_pos);
    init_data.add_vertex(end_pos);

    // indices
    init_data.add_line(0, 1);
    return init_data;
}

//! -- #ysFIXME those functions bodies are ported from GizmoRotation
// Generates mesh for a circle 
static void init_from_circle(GLModel& model, double radius)
{
    GLModel::Geometry init_data;
    init_data.format = { GLModel::Geometry::EPrimitiveType::LineLoop, GLModel::Geometry::EVertexLayout::P3 };
    init_data.reserve_vertices(ScaleStepsCount);
    init_data.reserve_indices(ScaleStepsCount);

    // vertices + indices
    for (unsigned int i = 0; i < ScaleStepsCount; ++i) {
        const float angle = float(i * ScaleStepRad);
        init_data.add_vertex(Vec3f(::cos(angle) * float(radius), ::sin(angle) * float(radius), 0.0f));
        init_data.add_index(i);
    }

    model.init_from(std::move(init_data));
    model.set_color(ColorRGBA::WHITE());
}

// Generates mesh for a scale
static void init_from_scale(GLModel& model, double radius)
{
    const float out_radius_long  = float(radius) * (1.0f + ScaleLongTooth);
    const float out_radius_short = float(radius) * (1.0f + 0.5f * ScaleLongTooth);

    GLModel::Geometry init_data;
    init_data.format = { GLModel::Geometry::EPrimitiveType::Lines, GLModel::Geometry::EVertexLayout::P3 };
    init_data.reserve_vertices(2 * ScaleStepsCount);
    init_data.reserve_indices(2 * ScaleStepsCount);

    // vertices + indices
    for (unsigned int i = 0; i < ScaleStepsCount; ++i) {
        const float angle = float(i * ScaleStepRad);
        const float cosa = ::cos(angle);
        const float sina = ::sin(angle);
        const float in_x = cosa * float(radius);
        const float in_y = sina * float(radius);
        const float out_x = (i % ScaleLongEvery == 0) ? cosa * out_radius_long : cosa * out_radius_short;
        const float out_y = (i % ScaleLongEvery == 0) ? sina * out_radius_long : sina * out_radius_short;

        // vertices
        init_data.add_vertex(Vec3f(in_x, in_y, 0.0f));
        init_data.add_vertex(Vec3f(out_x, out_y, 0.0f));

        // indices
        init_data.add_line(i * 2, i * 2 + 1);
    }

    model.init_from(std::move(init_data));
    model.set_color(ColorRGBA::WHITE());
}

// Generates mesh for a snap_radii
static void init_from_snap_radii(GLModel& model, double radius)
{
    const float step = 2.0f * float(PI) / float(SnapRegionsCount);
    const float in_radius = float(radius) / 3.0f;
    const float out_radius = 2.0f * in_radius;

    GLModel::Geometry init_data;
    init_data.format = { GLModel::Geometry::EPrimitiveType::Lines, GLModel::Geometry::EVertexLayout::P3 };
    init_data.reserve_vertices(2 * ScaleStepsCount);
    init_data.reserve_indices(2 * ScaleStepsCount);

    // vertices + indices
    for (unsigned int i = 0; i < ScaleStepsCount; ++i) {
        const float angle = float(i) * step;
        const float cosa = ::cos(angle);
        const float sina = ::sin(angle);
        const float in_x = cosa * in_radius;
        const float in_y = sina * in_radius;
        const float out_x = cosa * out_radius;
        const float out_y = sina * out_radius;

        // vertices
        init_data.add_vertex(Vec3f(in_x, in_y, 0.0f));
        init_data.add_vertex(Vec3f(out_x, out_y, 0.0f));

        // indices
        init_data.add_line(i * 2, i * 2 + 1);
    }

    model.init_from(std::move(init_data));
    model.set_color(ColorRGBA::WHITE());
}

// Generates mesh for a angle_arc
static void init_from_angle_arc(GLModel& model, double angle, double radius)
{
    model.reset();

    const float step_angle = float(angle) / float(AngleResolution);
    const float ex_radius = float(radius);

    GLModel::Geometry init_data;
    init_data.format = { GLModel::Geometry::EPrimitiveType::LineStrip, GLModel::Geometry::EVertexLayout::P3 };
    init_data.reserve_vertices(1 + AngleResolution);
    init_data.reserve_indices(1 + AngleResolution);

    // vertices + indices
    for (unsigned int i = 0; i <= AngleResolution; ++i) {
        const float angle = float(i) * step_angle;
        init_data.add_vertex(Vec3f(::cos(angle) * ex_radius, ::sin(angle) * ex_radius, 0.0f));
        init_data.add_index(i);
    }

    model.init_from(std::move(init_data));
}

//! --

GLGizmoCut3D::GLGizmoCut3D(GLCanvas3D& parent, const std::string& icon_filename, unsigned int sprite_id)
    : GLGizmoBase(parent, icon_filename, sprite_id)
    , m_connectors_group_id (GrabberID::Count)
    , m_connector_type (CutConnectorType::Plug)
    , m_connector_style (int(CutConnectorStyle::Prism))
    , m_connector_shape_id (int(CutConnectorShape::Circle))
{
    m_modes = { _u8L("Planar"), _u8L("Dovetail"), "Rectangle", "Ellipse", "Hexagon", "Lasso", "Surface Path", "By Color", "Paint On", "SVG" };

    m_connector_modes = { _u8L("Auto"), _u8L("Manual") };

    m_connector_types = { _u8L("Plug"), _u8L("Dowel"), _u8L("Snap") };

    m_connector_styles = { _u8L("Prism"), _u8L("Frustum")
//              , _u8L("Claw")
    };

    m_connector_shapes = { _u8L("Triangle"), _u8L("Square"), _u8L("Hexagon"), _u8L("Circle")
//              , _u8L("D-shape")
    };

    m_axis_names = { "X", "Y", "Z" };

    m_part_orientation_names = {
        {"none",    _L("Keep orientation")},
        {"on_cut",  _L("Place on cut")},
        {"flip",    _L("Flip upside down")},
    };

    m_labels_map = {
        {"Connectors"   , _u8L("Connectors")},
        {"Type"         , _u8L("Type")},
        {"Style"        , _u8L("Style")},
        {"Shape"        , _u8L("Shape")},
        {"Depth"        , _u8L("Depth")},
        {"Size"         , _u8L("Size")},
        {"Rotation"     , _u8L("Rotation")},
        {"Groove"       , _u8L("Groove")},
        {"Width"        , _u8L("Width")},
        {"Flap Angle"   , _u8L("Flap Angle")},
        {"Groove Angle" , _u8L("Groove Angle")},
        {"Cut position" , _u8L("Cut position")}, // ORCA
        {"Multiple"     , _u8L("Multiple")}, // ORCA
        {"Count"        , _u8L("Count")}, // ORCA
        {"Gap"          , _u8L("Gap")}, // ORCA
        {"Spacing"      , _u8L("Spacing")} // ORCA
    };

//    update_connector_shape();
}

std::string GLGizmoCut3D::get_tooltip() const
{
    std::string tooltip;
    if (m_hover_id == Z || (m_dragging && m_hover_id == CutPlane)) {
        double koef = m_imperial_units ? GizmoObjectManipulation::mm_to_in : 1.0;
        std::string unit_str = " " + (m_imperial_units ? _u8L_CONTEXT("in", "inches") : _u8L("mm"));
        const BoundingBoxf3& tbb = m_transformed_bounding_box;

        const bool stacking = CutMode(m_mode) == CutMode::cutPlanar && plusShape.breakaway.enabled;
        const std::string name = (m_keep_as_parts || stacking) ? _u8L("Part") : _u8L("Object");
        if (tbb.max.z() >= 0.0) {
            double top = (tbb.min.z() <= 0.0 ? tbb.max.z() : tbb.size().z()) * koef;
            tooltip += format(static_cast<float>(top), 2) + " " + unit_str + " (" + name + " A)";
            if (tbb.min.z() <= 0.0)
                tooltip += "\n";
        }
        if (tbb.min.z() <= 0.0) {
            double bottom = (tbb.max.z() <= 0.0 ? tbb.size().z() : (tbb.min.z() * (-1))) * koef;
            tooltip += format(static_cast<float>(bottom), 2) + " " + unit_str + " (" + name + " B)";
        }
        return tooltip;
    }

    if (!m_dragging && m_hover_id == CutPlane) {
        if (CutMode(m_mode) == CutMode::cutTongueAndGroove)
            return _u8L("Click to flip the cut plane\n"
                        "Drag to move the cut plane");
        return _u8L("Click to flip the cut plane\n"
                    "Drag to move the cut plane\n"
                    "Right-click a part to assign it to the other side");
    }

    if (tooltip.empty() && (m_hover_id == X || m_hover_id == Y || m_hover_id == CutPlaneZRotation)) {
        std::string axis = m_hover_id == X ? "X" : m_hover_id == Y ? "Y" : "Z";
        return axis + ": " + format(float(rad2deg(m_angle)), 1) + "°";
    }

    return tooltip;
}

bool GLGizmoCut3D::on_mouse(const wxMouseEvent &mouse_event)
{
    Vec2i32 mouse_coord(mouse_event.GetX(), mouse_event.GetY());
    Vec2d mouse_pos = mouse_coord.cast<double>();
    if(!plusShape.mode&&CutMode(m_mode)==CutMode::cutTongueAndGroove&&!m_hide_cut_plane&&!m_connectors_editing){
        auto& grip=plusShape.grooveGrip;
        if(mouse_event.LeftDown()){
            for(int i=0;i<2;++i){
                auto p=plusShape.groovePosition(m_plane_center,i,m_parent.get_scale(),m_groove.width,m_groove.depth);
                if((mouse_pos-p).norm()>10*m_parent.get_scale())continue;
                grip=i;plusShape.grooveDown=mouse_pos;
                plusShape.grooveStart=i?m_groove.depth:m_groove.width;
                Plater::TakeSnapshot snapshot(wxGetApp().plater(),i?"Dovetail depth":"Dovetail width",UndoRedo::SnapshotType::GizmoAction);
                m_groove_editing=true;return true;
            }
        }
        if(grip>=0){
            if(mouse_event.LeftUp()||!mouse_event.LeftIsDown()){
                grip=-1;m_groove_editing=false;reset_cut_by_contours();
            }else if(mouse_event.Dragging()){
                const double zoom=std::max(.0001,double(wxGetApp().plater()->get_camera().get_zoom()));
                float& val=grip?m_groove.depth:m_groove.width;
                val=float(std::clamp(plusShape.grooveStart+2.*(mouse_pos[grip]-plusShape.grooveDown[grip])/zoom,.1,600.));
                update_plane_model();reset_cut_by_contours();
            }
            m_parent.set_as_dirty();return true;
        }
    }
    if(mouse_event.RightDown()&&plusShape.mode>0&&plusShape.mode<7&&!plusShape.addPin&&plusShape.nodeMouse(mouse_event,plusShape.editPoint(mouse_pos))){
        m_parent.set_as_dirty();return true;
    }
    if(!m_connectors_editing && (mouse_event.RightDown() || mouse_event.RightIsDown() || mouse_event.RightUp()) && !mouse_event.ShiftDown())
        return false;
    if(plusShape.mode){
        if(mouse_event.LeftDown() && plusShape.readyForQuickCut()){
            Vec2d delta=mouse_pos-plusShape.cutAt();
            if(std::abs(delta.x())<=23. && std::abs(delta.y())<=11.){
                plusShape.apply(m_parent);m_parent.set_as_dirty();return true;
            }
        }
        bool handled=plusShape.mouse(mouse_event,mouse_pos);
        if(mouse_event.LeftUp()&&plusShape.onFace()&&!plusShape.addPin&&!plusShape.projection&&plusShape.valid())
            plusShape.projection=wxGetApp().plater()->get_camera();
        if(handled)m_parent.set_as_dirty();
        return handled;
    }

    if (mouse_event.ShiftDown() && mouse_event.LeftDown())
        return gizmo_event(SLAGizmoEventType::LeftDown, mouse_pos, mouse_event.ShiftDown(), mouse_event.AltDown(), mouse_event.CmdDown());
    if (mouse_event.CmdDown() && mouse_event.LeftDown())
        return false;
    if (cut_line_processing()) {
        if (mouse_event.ShiftDown()) {
            if (mouse_event.Moving()|| mouse_event.Dragging())
                return gizmo_event(SLAGizmoEventType::Moving, mouse_pos, mouse_event.ShiftDown(), mouse_event.AltDown(), mouse_event.CmdDown());
            if (mouse_event.LeftUp())
                return gizmo_event(SLAGizmoEventType::LeftUp, mouse_pos, mouse_event.ShiftDown(), mouse_event.AltDown(), mouse_event.CmdDown());
        }
        discard_cut_line_processing();
    }
    else if (mouse_event.Moving())
        return false;

    if (m_hover_id >= CutPlane && mouse_event.LeftDown() && !m_connectors_editing) {
        // before processing of a use_grabbers(), detect start move position as a projection of mouse position to the cut plane
        Vec3d pos;
        Vec3d pos_world;
        if (unproject_on_cut_plane(mouse_pos, pos, pos_world, false))
            m_cut_plane_start_move_pos = pos_world;
    }

    if (use_grabbers(mouse_event)) {
        if (m_hover_id >= m_connectors_group_id) {
            if (mouse_event.LeftDown() && !mouse_event.CmdDown() && !mouse_event.AltDown())
                unselect_all_connectors();
            if (mouse_event.LeftUp() && !mouse_event.ShiftDown())
                gizmo_event(SLAGizmoEventType::LeftUp, mouse_pos, mouse_event.ShiftDown(), mouse_event.AltDown(), mouse_event.CmdDown());
        }
        else if (m_hover_id == CutPlane) {
            if (mouse_event.LeftDown()) {
                m_was_cut_plane_dragged = m_was_contour_selected = false;

                // disable / enable current contour
                Vec3d pos;
                Vec3d pos_world;
                m_was_contour_selected = unproject_on_cut_plane(mouse_pos.cast<double>(), pos, pos_world);
                if (m_was_contour_selected) {
                    // Following would inform the clipper about the mouse click, so it can
                    // toggle the respective contour as disabled.
                    //m_c->object_clipper()->pass_mouse_click(pos_world);
                    //process_contours();
                    return true;
                }

            }
            else if (mouse_event.LeftUp() && !m_was_cut_plane_dragged && !m_was_contour_selected)
                flip_cut_plane();
        }

        if (m_hover_id >= CutPlane && mouse_event.Dragging() && !m_connectors_editing) {
            // if we continue to dragging a cut plane, than update a start move position as a projection of mouse position to the cut plane after processing of a use_grabbers()
            Vec3d pos;
            Vec3d pos_world;
            if (unproject_on_cut_plane(mouse_pos, pos, pos_world, false))
                m_cut_plane_start_move_pos = pos_world;
        }

        toggle_model_objects_visibility();
        return true;
    }

    static bool pending_right_up = false;
    static Vec2d click_pos = Vec2d::Zero();
    // A right press is no longer a click once the cursor leaves the click radius, even if it comes back.
    if (pending_right_up && (click_pos - mouse_pos).norm() >= 5.)
        pending_right_up = false;

    if (mouse_event.LeftDown()) {
        bool grabber_contains_mouse = (get_hover_id() != -1);
        const bool shift_down = mouse_event.ShiftDown();
        if ((!shift_down || grabber_contains_mouse) &&
            gizmo_event(SLAGizmoEventType::LeftDown, mouse_pos, mouse_event.ShiftDown(), mouse_event.AltDown(), false))
            return true;
    }
    else if (mouse_event.Dragging()) {
        bool control_down = mouse_event.CmdDown();
        if (m_parent.get_move_volume_id() != -1) {
            // don't allow dragging objects with the Sla gizmo on
            return true;
        }
        if (!control_down &&
            gizmo_event(SLAGizmoEventType::Dragging, mouse_pos, mouse_event.ShiftDown(), mouse_event.AltDown(), false)) {
            // the gizmo got the event and took some action, no need to do
            // anything more here
            m_parent.set_as_dirty();
            return true;
        }
        if (control_down && (mouse_event.LeftIsDown() || mouse_event.RightIsDown())) {
            // CTRL has been pressed while already dragging -> stop current action
            if (mouse_event.LeftIsDown())
                gizmo_event(SLAGizmoEventType::LeftUp, mouse_pos, mouse_event.ShiftDown(), mouse_event.AltDown(), true);
            else if (mouse_event.RightIsDown())
                pending_right_up = false;
        }
    }
    else if (mouse_event.LeftUp() && !m_parent.is_mouse_dragging()) {
        // in case SLA/FDM gizmo is selected, we just pass the LeftUp event
        // and stop processing - neither object moving or selecting is
        // suppressed in that case
        gizmo_event(SLAGizmoEventType::LeftUp, mouse_pos, mouse_event.ShiftDown(), mouse_event.AltDown(), mouse_event.CmdDown());
        return true;
    }
    else if (mouse_event.RightDown()) {
        // A part or a connector reacts on release, so a right-button camera drag leaves it alone.
        const bool part_click      = ! m_connectors_editing && mouse_event.GetModifiers() == wxMOD_NONE &&
                                     CutMode(m_mode) == CutMode::cutPlanar && !plusShape.breakaway.enabled;
        const bool connector_click = m_connectors_editing && m_hover_id >= m_connectors_group_id;
        pending_right_up = part_click || connector_click;
        if (pending_right_up) {
            click_pos = mouse_pos;
            return true;
        }
    }
    else if (pending_right_up && mouse_event.RightUp()) {
        pending_right_up = false;
        if (m_connectors_editing) {
            // Removes the connector under the cursor.
            if (m_parent.get_selection().get_object_idx() != -1)
                gizmo_event(SLAGizmoEventType::RightDown, mouse_pos, false, false, false);
            return true;
        }

        // Check the internal part raycasters.
        const bool had_part_selection = m_part_selection.valid();
        if (!had_part_selection) {
            if (!is_mouse_over_selected_object(mouse_pos))
                return true;
            process_contours();
        }
        if (!m_part_selection.toggle_selection(mouse_pos)) {
            // An empty-space click must not enter contour cutting mode.
            if (!had_part_selection)
                reset_cut_by_contours();
            return true;
        }
        check_and_update_connectors_state(); // after a contour is deactivated, its connectors are inside the object
        return true;
    }
    return false;
}

bool GLGizmoCut3D::is_mouse_over_selected_object(const Vec2d& mouse_pos) const
{
    const Selection& selection = m_parent.get_selection();
    const Camera& camera = wxGetApp().plater()->get_camera();
    Vec3f position, normal;
    for (unsigned int id : selection.get_volume_idxs()) {
        const GLVolume* volume = selection.get_volume(id);
        // Fall back to the cut-part hit test if the original raycaster is unavailable.
        if (volume == nullptr || volume->mesh_raycaster == nullptr)
            return true;
        // Ignore the cut plane: this only checks whether building cut parts is necessary.
        if (volume->mesh_raycaster->closest_hit(mouse_pos, volume->world_matrix(), camera, position, normal))
            return true;
    }
    return false;
}

void GLGizmoCut3D::shift_cut(double delta)
{
    Plater::TakeSnapshot snapshot(wxGetApp().plater(), _u8L("Move cut plane"), UndoRedo::SnapshotType::GizmoAction);
    set_center(m_plane_center + m_cut_normal * delta, true);
    m_ar_plane_center = m_plane_center;
}

void GLGizmoCut3D::rotate_vec3d_around_plane_center(Vec3d&vec)
{
    vec = Transformation(translation_transform(m_plane_center) * m_rotation_m * translation_transform(-m_plane_center)).get_matrix() * vec;
}

void GLGizmoCut3D::put_connectors_on_cut_plane(const Vec3d& cp_normal, double cp_offset)
{
    ModelObject* mo = m_c->selection_info()->model_object();
    if (CutConnectors& connectors = mo->cut_connectors; !connectors.empty()) {
        const float sla_shift        = m_c->selection_info()->get_sla_shift();
        const Vec3d& instance_offset = mo->instances[m_c->selection_info()->get_active_instance()]->get_offset();

        for (auto& connector : connectors) {
            // convert connetor pos to the world coordinates
            Vec3d pos = connector.pos + instance_offset;
            pos[Z] += sla_shift;
            // scalar distance from point to plane along the normal
            double distance = -cp_normal.dot(pos) + cp_offset;
            // move connector
            connector.pos += distance * cp_normal;
        }
    }
}

// returns true if the camera (forward) is pointing in the negative direction of the cut normal
bool GLGizmoCut3D::is_looking_forward() const
{
    const Camera& camera = wxGetApp().plater()->get_camera();
    const double dot = camera.get_dir_forward().dot(m_cut_normal);
    return dot < 0.05;
}

void GLGizmoCut3D::update_clipper()
{
    auto* clipper=m_c->object_clipper();
    if(plusShape.mode || !clipper)return;
    // update cut_normal
    Vec3d normal = m_rotation_m * Vec3d::UnitZ();
    normal.normalize();
    m_cut_normal = normal;

    // calculate normal and offset for clipping plane
    Vec3d beg = m_bb_center;
    beg[Z] -= m_radius;
    rotate_vec3d_around_plane_center(beg);

    m_clp_normal  = normal;
    double offset = normal.dot(m_plane_center);
    double dist   = normal.dot(beg);

    m_parent.set_color_clip_plane(normal, offset);

    if (!is_looking_forward()) {
        // recalculate normal and offset for clipping plane, if camera is looking downward to cut plane
        normal = m_rotation_m * (-1. * Vec3d::UnitZ());
        normal.normalize();

        beg = m_bb_center;
        beg[Z] += m_radius;
        rotate_vec3d_around_plane_center(beg);

        m_clp_normal = normal;
        offset       = normal.dot(m_plane_center);
        dist         = normal.dot(beg);
    }

    clipper->set_range_and_pos(normal, offset, dist);

    put_connectors_on_cut_plane(normal, offset);

    if (m_raycasters.empty())
        on_register_raycasters_for_picking();
    else
        update_raycasters_for_picking_transform();
}

void GLGizmoCut3D::set_center(const Vec3d& center, bool update_tbb /*=false*/)
{
    set_center_pos(center, update_tbb);
    check_and_update_connectors_state();
    update_clipper();
}

void GLGizmoCut3D::switch_to_mode(size_t new_mode)
{
    m_mode = new_mode;
    update_raycasters_for_picking();

    apply_color_clip_plane_colors();
    if (auto oc = m_c->object_clipper()) {
        m_contour_width = CutMode(m_mode) == CutMode::cutTongueAndGroove ? 0.f : 0.4f;
        oc->set_behavior(m_connectors_editing, m_connectors_editing, double(m_contour_width));
    }

    update_plane_model();
    reset_cut_by_contours();
}

bool GLGizmoCut3D::render_cut_mode_combo()
{
    int selection_idx = plusShape.mode==6?9:plusShape.mode>=7?plusShape.mode:plusShape.mode?plusShape.mode+1:int(m_mode);
    bool is_changed=false;
    if (PlusToolPanel::splitActive) {
        int segment = selection_idx - 6;
        m_imgui->push_multi_switch_style(m_parent.get_scale());
        if (m_imgui->multi_switch("##splitMode", {m_modes[6], m_modes[7], m_modes[8]}, segment)) {
            const auto* obj = m_c->selection_info()->model_object();
            if (segment == 1 && (!obj || !obj->is_mm_painted()))
                ImGui::SetTooltip("Paint model first");
            else {
                selection_idx = segment + 6;
                is_changed = true;
            }
        }
        m_imgui->pop_multi_switch_style();
    } else {
        ImGui::AlignTextToFramePadding();
        ImGuiWrapper::push_combo_style(m_parent.get_scale());
        ImGui::TextUnformatted(_u8L("Mode").c_str());ImGui::SameLine(m_label_width);
        ImGui::SetNextItemWidth(std::max(m_control_width,175.f*m_parent.get_scale()));
        if(ImGui::BeginCombo("##cutMode",m_modes[selection_idx].c_str(),ImGuiComboFlags_HeightLarge)){
            ImGui::PushStyleColor(ImGuiCol_Header,IM_COL32(0,0,0,0));
            ImGui::PushStyleColor(ImGuiCol_HeaderHovered,IM_COL32(0,0,0,0));
            ImGui::PushStyleColor(ImGuiCol_HeaderActive,IM_COL32(0,0,0,0));
            for(int i=0;i<int(m_modes.size());++i){
                if(i>=6 && i<=8)continue;
                ImGui::PushID(i);
                const auto* label=m_modes[i].c_str();
                const auto pos=ImGui::GetCursorScreenPos();
                const auto size=ImGui::CalcTextSize(label);
                const bool clicked=ImGui::Selectable("##cutModeRow",i==selection_idx,
                    ImGuiSelectableFlags_None,ImVec2(0,size.y));
                const bool hovered=ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
                const bool accent=hovered || i==selection_idx;
                auto* draw=ImGui::GetWindowDrawList();
                if(accent){
                    const bool held=ImGui::IsItemActive();
                    const auto left=held?IM_COL32(246,131,84,255):hovered?IM_COL32(255,184,135,255):IM_COL32(255,160,119,255);
                    const auto right=held?IM_COL32(232,88,133,255):hovered?IM_COL32(255,143,176,255):IM_COL32(247,126,158,255);
                    draw->AddRectFilledMultiColor(ImGui::GetItemRectMin(),ImGui::GetItemRectMax(),left,right,right,left);
                }
                draw->AddText(pos,accent?IM_COL32(28,24,28,255):ImGui::GetColorU32(ImGuiCol_Text),label);
                if(clicked && i!=selection_idx){selection_idx=i;is_changed=true;}
                ImGui::PopID();
            }
            ImGui::PopStyleColor(3);
            ImGui::EndCombo();
        }
        ImGuiWrapper::pop_combo_style();
    }

    if (is_changed) {
        Plater::TakeSnapshot snapshot(wxGetApp().plater(), _u8L("Change cut mode"), UndoRedo::SnapshotType::GizmoAction);
        (PlusToolPanel::splitActive?rememberedSplit:rememberedCut)=selection_idx;
        // Preserve Orca's two native plane modes. A shape is a viewport overlay.
        if(plusShape.cutView)plusShape.endPreview(m_parent);
        bool enabledConnectors=plusShape.splitConnectors;const auto surface = plusShape.splitSurface;
        PlusStamp::off(&plusShape);plusShape = PlusShapeCut{};
        plusShape.splitSurface=surface;plusShape.splitConnectors=enabledConnectors;
        plusShape.mode=selection_idx==9?6:selection_idx>=7?selection_idx:selection_idx>=2?selection_idx-1:0;
        m_parent.set_use_color_clip_plane(!plusShape.mode);
        if (plusShape.mode) {
            plusShape.showCutTarget(m_parent);
            // Hide the plane without invalidating the shared clipper needed on return to Planar/Dovetail.
            if (auto* oc=m_c->object_clipper()) oc->set_position_by_ratio(0.,Vec3d::UnitZ());
        } else {
            switch_to_mode(size_t(selection_idx));
            update_clipper();
            check_and_update_connectors_state();
        }
        m_parent.request_extra_frame();
    }

    return is_changed;
}

bool GLGizmoCut3D::render_double_input(const std::string& label, double& value_in)
{
    ImGui::AlignTextToFramePadding();
    m_imgui->text(label);
    ImGui::SameLine(m_label_width);
    ImGui::PushItemWidth(m_control_width);

    double value = value_in;
    if (m_imperial_units)
        value *= GizmoObjectManipulation::mm_to_in;
    double old_val = value;
    ImGui::InputDouble(("##" + label).c_str(), &value, 0.0f, 0.0f, "%.2f", ImGuiInputTextFlags_CharsDecimal);

    ImGui::SameLine();
    m_imgui->text(m_imperial_units ? _L_CONTEXT("in", "inches") : _L("mm"));

    value_in = value * (m_imperial_units ? GizmoObjectManipulation::in_to_mm : 1.0);
    return !is_approx(old_val, value);
}

bool GLGizmoCut3D::render_slider_two_input(const std::string& label, float& value_in, float& tolerance_in, float min_val/* = -0.1f*/, float max_tolerance/* = -0.1f*/)
{
    // -------- [ ] -------- [ ]
    // slider_with + item_in_gap + first_input_width + item_out_gap + slider_with + item_in_gap + second_input_width
    double slider_with        = 0.24 * m_editing_window_width; // m_control_width * 0.35;
    double item_in_gap        = 0.01 * m_editing_window_width;
    double item_out_gap       = 0.01 * m_editing_window_width;
    double first_input_width  = 0.29 * m_editing_window_width;
    double second_input_width = 0.29 * m_editing_window_width;

    constexpr float UndefMinVal = -0.1f;
    const float f_mm_to_in = static_cast<float>(GizmoObjectManipulation::mm_to_in);

    ImGui::AlignTextToFramePadding();
    m_imgui->text(label);
    ImGui::SameLine(m_label_width);
    ImGui::PushItemWidth(slider_with);

    double left_width = m_label_width + slider_with + item_in_gap;

    bool m_imperial_units = false;

    float value = value_in;
    if (m_imperial_units)
        value *= f_mm_to_in;
    float old_val = value;

    const BoundingBoxf3 bbox = m_bounding_box;
    const bool sizeControl=(&value_in==&m_connector_size||&value_in==&m_connector_depth_ratio);
    const float span=float((bbox.size().x()+bbox.size().y()+bbox.size().z())/9.);
    const float mean_size=(sizeControl?std::max(100.f,5.f*span):span)*(m_imperial_units?f_mm_to_in:1.f);
    const float min_v = min_val > 0.f ? /*std::min(max_val, mean_size)*/min_val : 1.f;

    float min_size = value_in < 0.f ? UndefMinVal : min_v;
    if (m_imperial_units) {
        min_size *= f_mm_to_in;
    }
    std::string format = value_in < 0.f ? " " : m_imperial_units ? "%.4f " + _u8L_CONTEXT("in", "inches") : "%.2f " + _u8L("mm");

    m_imgui->bbl_slider_float_style(("##" + label).c_str(), &value, min_size, mean_size, format.c_str());

    ImGui::SameLine(left_width);
    ImGui::PushItemWidth(first_input_width);
    ImGui::BBLDragFloat(("##input_" + label).c_str(), &value, 0.05f, min_size, mean_size, format.c_str());

    value_in = value * float(m_imperial_units ? GizmoObjectManipulation::in_to_mm : 1.0);

    left_width += (first_input_width + item_out_gap);
    ImGui::SameLine(left_width);
    ImGui::PushItemWidth(slider_with);

    float tolerance = tolerance_in;
    if (m_imperial_units)
        tolerance *= f_mm_to_in;
    float old_tolerance = tolerance;
    // std::string format_t      = tolerance_in < 0.f ? " " : "%.f %%";
    float min_tolerance = tolerance_in < 0.f ? UndefMinVal : 0.f;
    const float max_tolerance_v = max_tolerance > 0.f ? std::min(max_tolerance, 0.5f * mean_size) : 0.5f * mean_size;

    m_imgui->bbl_slider_float_style("##tolerance_" + label, &tolerance, min_tolerance, max_tolerance_v, format.c_str(), 1.f, true,
                                    _L("Tolerance"));

    left_width += (slider_with + item_in_gap);
    ImGui::SameLine(left_width);
    ImGui::PushItemWidth(second_input_width);
    ImGui::BBLDragFloat(("##tolerance_input_" + label).c_str(), &tolerance, 0.05f, min_tolerance, max_tolerance_v, format.c_str());

    tolerance_in = tolerance * float(m_imperial_units ? GizmoObjectManipulation::in_to_mm : 1.0);

    return !is_approx(old_val, value) || !is_approx(old_tolerance, tolerance);
}

bool GLGizmoCut3D::render_slider_input(const std::string& label, float& value_in, float min_val /* = -0.1f*/, float max_val /* = 100.f*/)
{
    // -------- [ ]
    // slider_with + input_width + slider_with + item_in_gap
    double slider_with        = 0.42 * m_editing_window_width; // m_control_width * 0.35;
    double item_in_gap        = 0.01 * m_editing_window_width;
    double input_width  = 0.29 * m_editing_window_width;

    constexpr float UndefMinVal = -0.1f;
    const float     f_mm_to_in  = static_cast<float>(GizmoObjectManipulation::mm_to_in);

    ImGui::AlignTextToFramePadding();
    m_imgui->text(label);
    ImGui::SameLine(m_label_width);
    ImGui::PushItemWidth(slider_with);

    double left_width = m_label_width + slider_with + item_in_gap;

    bool m_imperial_units = false;

    float value = value_in;
    float max_value = max_val;
    if (m_imperial_units) {
        value *= f_mm_to_in;
        max_value *= f_mm_to_in;
    }
    float old_val = value;

    const BoundingBoxf3 bbox = m_bounding_box;
    //const float mean_size    = float((bbox.size().x() + bbox.size().y() + bbox.size().z())) * (m_imperial_units ? f_mm_to_in : 1.f);
    const float min_v        = min_val > 0.f ? /*std::min(max_val, mean_size)*/ min_val : 1.f;

    float min_size = value_in < 0.f ? UndefMinVal : min_v;
    if (m_imperial_units) {
        min_size *= f_mm_to_in;
    }
    std::string format = value_in < 0.f ? " " : m_imperial_units ? "%.4f  " + _u8L_CONTEXT("in", "inches") : "%.2f  " + _u8L("mm");

    m_imgui->bbl_slider_float_style(("##" + label).c_str(), &value, min_size, max_value, format.c_str());

    ImGui::SameLine(left_width);
    ImGui::PushItemWidth(input_width);
    ImGui::BBLDragFloat(("##input_" + label).c_str(), &value, 0.05f, min_size, max_value, format.c_str());

    value_in = value * float(m_imperial_units ? GizmoObjectManipulation::in_to_mm : 1.0);

    return !is_approx(old_val, value);
}

void GLGizmoCut3D::render_move_center_input(int axis)
{
    m_imgui->text(m_axis_names[axis]+":");
    ImGui::SameLine();
    ImGui::PushItemWidth(0.3f*m_control_width);

    Vec3d move = m_plane_center;
    double in_val, value = in_val = move[axis];
    if (m_imperial_units)
        value *= GizmoObjectManipulation::mm_to_in;
    ImGui::InputDouble(("##move_" + m_axis_names[axis]).c_str(), &value, 0.0, 0.0, "%.2f", ImGuiInputTextFlags_CharsDecimal);
    ImGui::SameLine();

    double val = value * (m_imperial_units ? GizmoObjectManipulation::in_to_mm : 1.0);

    if (in_val != val) {
        move[axis] = val;
        Plater::TakeSnapshot snapshot(wxGetApp().plater(), _u8L("Move cut plane"), UndoRedo::SnapshotType::GizmoAction);
        set_center(move, true);
        m_ar_plane_center = m_plane_center;

        reset_cut_by_contours();
    }
}

bool GLGizmoCut3D::render_connect_type_radio_button(CutConnectorType type)
{
    ImGui::SameLine(type == CutConnectorType::Plug ? m_label_width : 0);
    ImGui::PushItemWidth(m_control_width);
    if (ImGui::RadioButton(m_connector_types[size_t(type)].c_str(), m_connector_type == type)) {
        m_connector_type = type;
//        update_connector_shape();
        return true;
    }
    return false;
}

void GLGizmoCut3D::render_connect_mode_radio_button(CutConnectorMode mode)
{
    ImGui::SameLine(mode == CutConnectorMode::Auto ? m_label_width : 2 * m_label_width);
    ImGui::PushItemWidth(m_control_width);
    if (ImGui::RadioButton(m_connector_modes[int(mode)].c_str(), m_connector_mode == mode))
        m_connector_mode = mode;
}

bool GLGizmoCut3D::render_reset_button(const std::string& label_id, const std::string& tooltip) const
{
    const ImGuiStyle &style = ImGui::GetStyle();

    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {1, style.ItemSpacing.y});
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0);       // ORCA match button style

    ImGui::PushStyleColor(ImGuiCol_Button, {0.25f, 0.25f, 0.25f, 0.0f});
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, {0, 0, 0, 0}); // ORCA match button style
    ImGui::PushStyleColor(ImGuiCol_ButtonActive,  {0, 0, 0, 0}); // ORCA match button style

    const bool revert = m_imgui->button(wxString(ImGui::RevertBtn) + "##" + wxString::FromUTF8(label_id));

    ImGui::PopStyleColor(3);

    if (ImGui::IsItemHovered())
        m_imgui->tooltip(tooltip.c_str(), ImGui::GetFontSize() * 20.0f);

    ImGui::PopStyleVar(2); // ORCA

    return revert;
}

static double get_grabber_mean_size(const BoundingBoxf3& bb)
{
#if ENABLE_FIXED_GRABBER
    // Orca: make grabber larger
    return 32. * GLGizmoBase::INV_ZOOM;
#else
    return (bb.size().x() + bb.size().y() + bb.size().z()) / 30.;
#endif
}

std::vector<Vec3i32> GLGizmoCut3D::offset_indices(const std::vector<Vec3i32>& base_indices, size_t vo)
{
    std::vector<Vec3i32> offset;
    int                  vo_int = static_cast<int>(vo);
    for (const auto& tri : base_indices) {
        offset.push_back({tri[0] + vo_int, tri[1] + vo_int, tri[2] + vo_int});
    }
    return offset;
}

indexed_triangle_set GLGizmoCut3D::its_make_groove_plane()
{
    // This function generates a dovetail slot in a wall, viewed from above (top-down).
    // The slot has a wide "mouth" (closest to the wall surface) and a narrow "neck" (deepest into the wall).
    // The flaps are the tapered sides connecting the mouth to the neck.

    const float flap_taper_width  = is_approx(m_groove.flaps_angle, 0.f) ? m_groove.depth : (m_groove.depth / sin(m_groove.flaps_angle));
    const float total_flap_taper_width = 2.f * flap_taper_width * cos(m_groove.flaps_angle);

    const float slot_neck_half_width = 0.5f * (m_groove.width);
    const float slot_mouth_half_width = 0.5f * (m_groove.width + total_flap_taper_width);

    const float cut_plane_radius = 1.5f * float(m_radius);
    const float cut_plane_length = 1.5f * cut_plane_radius;

    const float plane_half_width    = 0.5f * cut_plane_radius;  // x
    const float plane_half_height   = 0.5f * cut_plane_length;  // y

    const float slot_half_depth   = 0.5f * m_groove.depth;    // z

    const float flap_taper_offset = plane_half_height * tan(m_groove.angle);

    const float slot_outer_x_max  = std::max(slot_mouth_half_width, slot_neck_half_width) + flap_taper_offset;  // max x extension

    const float wall_thickness = 0.02f; // 0.02f * (float)get_grabber_mean_size(m_bounding_box);   // cut_plane_thiknes

    int   groove_count    = this->m_groove_count;
    float groove_gap = this->m_groove_gap;

    indexed_triangle_set mesh;

    // handle multiple dovetails/grooves
    m_groove_vertices.clear();
    m_groove_vertices.reserve(8 * groove_count);
    for (int i = 0; i < groove_count; ++i) {
        bool is_first_groove = i == 0; // when a groove is not the last groove, then limit the extent of the right plane so that it doesnt overlap the next groove 
        bool is_last_groove  = i == groove_count - 1; // do the same in reverse if a groove is not the first groove
        size_t vertex_index_offset      = mesh.vertices.size();

        // The back face below shifts these, so each groove starts from its own copy.
        float slot_front_z       = slot_half_depth;
        float slot_back_z        = -slot_half_depth;
        float slot_mouth_outer_x = slot_neck_half_width + flap_taper_offset; // upper_x extension
        float slot_neck_outer_x  = slot_mouth_half_width + flap_taper_offset; // lower_x extension
        float slot_neck_inner_x  = slot_neck_half_width - flap_taper_offset; // upper_x narrowing
        float slot_mouth_inner_x = slot_mouth_half_width - flap_taper_offset; // lower_x narrowing

        // Calculate the x-axis offset for this dovetail
        float groove_offset_factor_start = -.5 * ((groove_count - 1));
        float  groove_offset_factor   = groove_offset_factor_start + i;
        // Recalculate x with offset (only X-axis offset)
        float offset_x = groove_offset_factor * (groove_gap + (2 * slot_outer_x_max));

        // Vertices of the groove used to detection if groove is valid (not used in mesh)
        {
            m_groove_vertices.emplace_back(Vec3f(-slot_neck_outer_x + offset_x, -plane_half_height, slot_front_z).cast<double>());
            m_groove_vertices.emplace_back(Vec3f(-slot_mouth_inner_x + offset_x, plane_half_height, slot_front_z).cast<double>());
            m_groove_vertices.emplace_back(Vec3f(-slot_mouth_outer_x + offset_x, -plane_half_height, slot_back_z).cast<double>());
            m_groove_vertices.emplace_back(Vec3f(-slot_neck_outer_x + offset_x, plane_half_height, slot_back_z).cast<double>());
            m_groove_vertices.emplace_back(Vec3f(slot_neck_outer_x + offset_x, -plane_half_height, slot_front_z).cast<double>());
            m_groove_vertices.emplace_back(Vec3f(slot_mouth_inner_x + offset_x, plane_half_height, slot_front_z).cast<double>());
            m_groove_vertices.emplace_back(Vec3f(slot_mouth_outer_x + offset_x, -plane_half_height, slot_back_z).cast<double>());
            m_groove_vertices.emplace_back(Vec3f(slot_neck_outer_x + offset_x, plane_half_height, slot_back_z).cast<double>());
        }

        //                                     ___
        // Case: Groove is open (Top&bottom: __\ /__ )
        if (slot_neck_half_width > flap_taper_offset && slot_mouth_half_width > flap_taper_offset) {
            auto get_vertices = [plane_half_width, plane_half_height]
                (float slot_front_z, float slot_back_z, float slot_neck_inner_x, float slot_mouth_inner_x, float slot_mouth_outer_x, float slot_neck_outer_x, 
                float slot_outer_x_max, bool is_first_groove, bool is_last_groove, float groove_gap, float offset_x)
                {

                return std::vector<stl_vertex>({
                    // front left part vertices
                    {is_first_groove ? -plane_half_width + offset_x : -(groove_gap / 2.f) - slot_outer_x_max + offset_x,    -plane_half_height, slot_front_z},    // *__/ \__
                    {is_first_groove ? -plane_half_width + offset_x : -(groove_gap / 2.f) - slot_outer_x_max + offset_x,    plane_half_height,  slot_front_z},    // *__/ \__
                    {-slot_neck_inner_x + offset_x,     plane_half_height,      slot_front_z},   // __*/ \__
                    {-slot_mouth_outer_x + offset_x,    -plane_half_height,     slot_front_z},   // __/* \__
                    // back part vertices
                    {-slot_neck_outer_x + offset_x,     -plane_half_height,     slot_back_z},   // __*/ \__
                    {-slot_mouth_inner_x + offset_x,    plane_half_height,      slot_back_z},   // __/* \__
                    {slot_mouth_inner_x + offset_x,     plane_half_height,      slot_back_z},   // __/ *\__
                    {slot_neck_outer_x + offset_x,      -plane_half_height,     slot_back_z},   // __/ \*__
                    // front right part vertices
                    {slot_mouth_outer_x + offset_x,     -plane_half_height,     slot_front_z},   // __/ \*__
                    {slot_neck_inner_x + offset_x,      plane_half_height,      slot_front_z},   // __/ *\__
                    {is_last_groove ? plane_half_width + offset_x : (groove_gap / 2.f) + slot_outer_x_max + offset_x,       plane_half_height,  slot_front_z},      // __/ \__*
                    {is_last_groove ? plane_half_width + offset_x : (groove_gap / 2.f) + slot_outer_x_max + offset_x,       -plane_half_height, slot_front_z}});    // __/ \__*
            };

            std::vector<stl_vertex> vertices = get_vertices(slot_front_z, slot_back_z, slot_neck_inner_x, slot_mouth_inner_x, slot_mouth_outer_x, slot_neck_outer_x, slot_outer_x_max,
                                                            is_first_groove, is_last_groove, groove_gap, offset_x);
            mesh.vertices.insert(mesh.vertices.end(), vertices.begin(), vertices.end());

            // Back face
            slot_front_z        -= wall_thickness;
            slot_back_z         -= wall_thickness;

            const float slot_back_face_x_offset = wall_thickness / tan(0.5f * m_groove.flaps_angle);
            slot_neck_inner_x   += slot_back_face_x_offset;
            slot_mouth_inner_x  += slot_back_face_x_offset;
            slot_mouth_outer_x  += slot_back_face_x_offset;
            slot_neck_outer_x   += slot_back_face_x_offset;

            vertices = get_vertices(slot_front_z, slot_back_z, slot_neck_inner_x, slot_mouth_inner_x, slot_mouth_outer_x, slot_neck_outer_x,
                                    slot_outer_x_max, is_first_groove,
                                    is_last_groove, groove_gap, offset_x);
            mesh.vertices.insert(mesh.vertices.end(), vertices.begin(), vertices.end());

            std::vector<Vec3i32> base_indices;
            
            base_indices  = {
                // above view
                {5,4,7}, {5,7,6},       // lower part
                {3,4,5}, {3,5,2},       // left side
                {9,6,8}, {8,6,7},       // right side
                {1,0,2}, {2,0,3},       // upper left part
                {9,8,10}, {10,8,11},    // upper right part
                // under view
                {20,21,22}, {20,22,23}, // upper right part
                {12,13,14}, {12,14,15}, // upper left part
                {18,21,20}, {18,20,19}, // right side
                {16,15,14}, {16,14,17}, // left side
                {16,17,18}, {16,18,19}, // lower part  
                // left edge
                {1,13,0}, {0,13,12},
                // front edge
                {0,12,3}, {3,12,15}, {3,15,4}, {4,15,16}, {4,16,7}, {7,16,19}, {7,19,20}, {7,20,8}, {8,20,11}, {11,20,23},
                // right edge
                {11,23,10}, {10,23,22},
                // back edge
                {1,13,2}, {2,13,14}, {2,14,17}, {2,17,5}, {5,17,6}, {6,17,18}, {6,18,9}, {9,18,21}, {9,21,10}, {10,21,22}
            };            
               
            std::vector<Vec3i32> indices = offset_indices(base_indices, vertex_index_offset);
            mesh.indices.insert(mesh.indices.end(), indices.begin(), indices.end());
        }

        //                                         __
        // CASE: Groove is closed (Top&Bottom: ___/  \___)
        else if (slot_neck_half_width < flap_taper_offset && slot_mouth_half_width < flap_taper_offset) {
            float slot_neck_apex_y = slot_neck_half_width / tan(m_groove.angle);
            float slot_mouth_apex_y = slot_mouth_half_width / tan(m_groove.angle);

            auto get_vertices = [plane_half_width, plane_half_height]
            (float slot_front_z, float slot_back_z, float slot_neck_apex_y, float slot_mouth_apex_y, float slot_mouth_outer_x, float slot_neck_outer_x,
             float slot_outer_x_max, bool is_first_groove, bool is_last_groove, float groove_gap, float offset_x)
            {
                return std::vector<stl_vertex>({
                    // front part vertices
                    {is_first_groove ? -plane_half_width + offset_x : -(groove_gap / 2.f) - slot_outer_x_max + offset_x,  -plane_half_height,     slot_front_z},   // *__/\__
                    {is_first_groove ? -plane_half_width + offset_x : -(groove_gap / 2.f) - slot_outer_x_max + offset_x,  plane_half_height,      slot_front_z},   // *__/\__
                    {is_last_groove ? plane_half_width + offset_x : (groove_gap / 2.f) + slot_outer_x_max + offset_x,     plane_half_height,      slot_front_z},   // __/\__*
                    {is_last_groove ? plane_half_width + offset_x : (groove_gap / 2.f) + slot_outer_x_max + offset_x,     -plane_half_height,     slot_front_z},   // __/\__*
                    {slot_mouth_outer_x + offset_x,     -plane_half_height,     slot_front_z},    // __*/\__
                    {offset_x,                          slot_neck_apex_y,       slot_front_z},    // __/*\__
                    {-slot_mouth_outer_x + offset_x,    -plane_half_height,     slot_front_z},    // __/\*__
                    // back part vertices
                    {-slot_neck_outer_x + offset_x,     -plane_half_height,     slot_back_z},    // __*/\__
                    {offset_x,                          slot_mouth_apex_y,      slot_back_z},    // __/*\__
                    {slot_neck_outer_x + offset_x,      -plane_half_height,     slot_back_z}});  // __/\*__
            };

            std::vector<stl_vertex> vertices = get_vertices(slot_front_z, slot_back_z, slot_neck_apex_y, slot_mouth_apex_y,
                                                            slot_mouth_outer_x, slot_neck_outer_x, slot_outer_x_max,
                                                            is_first_groove, is_last_groove, groove_gap, offset_x);
            mesh.vertices.insert(mesh.vertices.end(), vertices.begin(), vertices.end());

            // Back face
            slot_front_z        -= wall_thickness;
            slot_back_z         -= wall_thickness;
            slot_neck_apex_y    += wall_thickness;
            slot_mouth_apex_y   += wall_thickness;

            const float slot_back_face_x_offset = wall_thickness / tan(0.5f * m_groove.flaps_angle);
            slot_mouth_outer_x  += slot_back_face_x_offset;
            slot_neck_outer_x   += slot_back_face_x_offset;

            vertices = get_vertices(slot_front_z, slot_back_z, slot_neck_apex_y, slot_mouth_apex_y, slot_mouth_outer_x, slot_neck_outer_x,
                                    slot_outer_x_max, is_first_groove,
                                    is_last_groove, groove_gap, offset_x);
            mesh.vertices.insert(mesh.vertices.end(), vertices.begin(), vertices.end());

            std::vector<Vec3i32> base_indices = {
                // above view
                {8,7,9},                // lower part
                {5,8,6}, {6,8,7},       // left side
                {4,9,8}, {4,8,5},       // right side
                {1,0,6}, {1,6,5},{1,5,2},
                {2,5,4}, {2,4,3},       // upper part
                // under view
                {10,11,16}, {16,11,15}, 
                {15,11,12}, {15,12,14}, {14,12,13},   // upper part
                {18,15,14}, {14,18,19}, // right side
                {17,16,15}, {17,15,18}, // left side
                {17,18,19},             // lower part  
                // left edge
                {1,11,0}, {0,11,10},
                // front edge
                {0,10,6}, {6,10,16}, {6,17,16}, {6,7,17}, {7,17,19}, {7,19,9}, {4,14,19}, {4,19,9}, {4,14,13}, {4,13,3},
                // right edge
                {3,13,12}, {3,12,2},
                // back edge
                {2,12,11}, {2,11,1}
            };
            std::vector<Vec3i32> indices      = offset_indices(base_indices, vertex_index_offset);

            mesh.indices.insert(mesh.indices.end(), indices.begin(), indices.end());
        }

        // Case: Groove is closed from the roof (TOP&Bottom: __/\__ )
        else {
            float slot_neck_apex_y = slot_neck_half_width / tan(m_groove.angle);

            std::vector<stl_vertex> vertices = {
                // front part vertices
                {is_first_groove ? -plane_half_width + offset_x : -(groove_gap / 2.f) - slot_outer_x_max + offset_x,  -plane_half_height,     slot_front_z},
                {is_first_groove ? -plane_half_width + offset_x : -(groove_gap / 2.f) - slot_outer_x_max + offset_x,  plane_half_height,      slot_front_z},
                {is_last_groove ? plane_half_width + offset_x : (groove_gap / 2.f) + slot_outer_x_max + offset_x,     plane_half_height,      slot_front_z},
                {is_last_groove ? plane_half_width + offset_x : (groove_gap / 2.f) + slot_outer_x_max + offset_x,     -plane_half_height,     slot_front_z},
                {slot_mouth_outer_x + offset_x,     -plane_half_height,     slot_front_z},
                {offset_x,                          slot_neck_apex_y,       slot_front_z},
                {-slot_mouth_outer_x + offset_x,    -plane_half_height,     slot_front_z},
                // back part vertices
                {-slot_neck_outer_x + offset_x,     -plane_half_height,     slot_back_z},
                {-slot_mouth_inner_x + offset_x,    plane_half_height,      slot_back_z},
                {slot_mouth_inner_x + offset_x,     plane_half_height,      slot_back_z},
                {slot_neck_outer_x + offset_x,      -plane_half_height,     slot_back_z}};
            mesh.vertices.insert(mesh.vertices.end(), vertices.begin(), vertices.end());

            // Back face
            slot_front_z        -= wall_thickness;
            slot_back_z         -= wall_thickness;

            const float slot_back_face_x_offset = wall_thickness / tan(0.5f * m_groove.flaps_angle);
            slot_mouth_inner_x  += slot_back_face_x_offset;
            slot_mouth_outer_x  += slot_back_face_x_offset;
            slot_neck_outer_x   += slot_back_face_x_offset;

            vertices = {
                // upper part vertices
                {is_first_groove ? -plane_half_width + offset_x : -(groove_gap / 2.f) - slot_outer_x_max + offset_x,  -plane_half_height, slot_front_z},
                {is_first_groove ? -plane_half_width + offset_x : -(groove_gap / 2.f) - slot_outer_x_max + offset_x,  plane_half_height,  slot_front_z},
                {is_last_groove ? plane_half_width + offset_x : (groove_gap / 2.f) + slot_outer_x_max + offset_x,     plane_half_height,  slot_front_z},
                {is_last_groove ? plane_half_width + offset_x : (groove_gap / 2.f) + slot_outer_x_max + offset_x,     -plane_half_height, slot_front_z},
                {slot_mouth_outer_x + offset_x,         -plane_half_height,     slot_front_z},
                {slot_back_face_x_offset + offset_x,    slot_neck_apex_y,       slot_front_z},
                {-slot_back_face_x_offset + offset_x,   slot_neck_apex_y,       slot_front_z},
                {-slot_mouth_outer_x + offset_x,        -plane_half_height,     slot_front_z},
                // lower part vertices
                {-slot_neck_outer_x + offset_x,         -plane_half_height,     slot_back_z},
                {-slot_mouth_inner_x + offset_x,        plane_half_height,      slot_back_z},
                {slot_mouth_inner_x + offset_x,         plane_half_height,      slot_back_z},
                {slot_neck_outer_x + offset_x,          -plane_half_height,     slot_back_z}};
            mesh.vertices.insert(mesh.vertices.end(), vertices.begin(), vertices.end());

            // Indices for this dovetail
            std::vector<Vec3i32> base_indices = {
                // above view
                {8,7,10}, {8,10,9},     // lower part
                {5,8,7}, {5,7,6},       // left side
                {4,10,9}, {4,9,5},      // right side
                {1,0,6}, {1,6,5},{1,5,2}, {2,5,4}, {2,4,3},   // upper part
                // under view
                {11,12,18}, {18,12,17}, {17,12,16}, {16,12,13}, {16,13,15}, {15,13,14},   // upper part
                {21,16,15}, {21,15,22}, // right side
                {19,18,17}, {19,17,20}, // left side
                {19,20,21}, {19,21,22}, // lower part  
                // left edge
                {1,12,11}, {1,11,0},
                // front edge
                {0,11,18}, {0,18,6}, {7,19,18}, {7,18,6}, {7,19,22}, {7,22,10}, {10,22,15}, {10,15,4}, {4,15,14}, {4,14,3},
                // right edge
                {3,14,13}, {3,14,2},
                // back edge
                {2,13,12}, {2,12,1}, {5,16,21}, {5,21,9}, {9,21,20}, {9,20,8}, {5,17,20}, {5,20,8}
            };
            std::vector<Vec3i32> indices      = offset_indices(base_indices, vertex_index_offset);

            mesh.indices.insert(mesh.indices.end(), indices.begin(), indices.end());
        }
    }

    return mesh;
}

void GLGizmoCut3D::render_cut_plane()
{
    if (cut_line_processing())
        return;

    GLShaderProgram* shader = wxGetApp().get_shader("flat");
    if (shader == nullptr)
        return;

    glsafe(::glEnable(GL_DEPTH_TEST));
    glsafe(::glDisable(GL_CULL_FACE));
    glsafe(::glEnable(GL_BLEND));
    glsafe(::glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA));

    shader->start_using();

    const Camera& camera = wxGetApp().plater()->get_camera();

    shader->set_uniform("projection_matrix", camera.get_projection_matrix());

    ColorRGBA cp_clr = can_perform_cut() && has_valid_groove() ? CUT_PLANE_DEF_COLOR : CUT_PLANE_ERR_COLOR;
    if (m_mode == size_t(CutMode::cutTongueAndGroove))
        cp_clr.a(cp_clr.a() - 0.1f);
    m_plane.model.set_color(cp_clr);

    const Transform3d view_model_matrix = camera.get_view_matrix() * translation_transform(m_plane_center) * m_rotation_m;
    shader->set_uniform("view_model_matrix", view_model_matrix);
    m_plane.model.render();

    glsafe(::glEnable(GL_CULL_FACE));
    glsafe(::glDisable(GL_BLEND));

    shader->stop_using();
}

static double get_half_size(double size)
{
    return std::max(size * 0.35, 0.05);
}

static double get_dragging_half_size(double size)
{
    return get_half_size(size) * 1.25;
}

void GLGizmoCut3D::render_model(GLModel& model, const ColorRGBA& color, Transform3d view_model_matrix)
{
    GLShaderProgram* shader = wxGetApp().get_shader("gouraud_light");
    if (shader) {
        shader->start_using();

        const Matrix3d normalMatrix=view_model_matrix.linear().inverse().transpose();
        shader->set_uniform("view_normal_matrix",normalMatrix);
        shader->set_uniform("view_model_matrix", view_model_matrix);
        shader->set_uniform("emission_factor", 0.2f);
        shader->set_uniform("projection_matrix", wxGetApp().plater()->get_camera().get_projection_matrix());

        model.set_color(color);
        model.render();

        shader->stop_using();
    }
}

void GLGizmoCut3D::render_line(GLModel& line_model, const ColorRGBA& color, Transform3d view_model_matrix, float width)
{
    GLShaderProgram* shader = wxGetApp().get_shader("flat");
    if (shader) {
        shader->start_using();

        shader->set_uniform("view_model_matrix", view_model_matrix);
        shader->set_uniform("projection_matrix", wxGetApp().plater()->get_camera().get_projection_matrix());
        shader->set_uniform("width", width);

        line_model.set_color(color);
        line_model.render();

        shader->stop_using();
    }
}

void GLGizmoCut3D::render_rotation_snapping(GrabberID axis, const ColorRGBA& color)
{
    GLShaderProgram* line_shader = wxGetApp().get_shader("flat");
    if (!line_shader)
        return;

    const Camera& camera = wxGetApp().plater()->get_camera();
    Transform3d view_model_matrix = camera.get_view_matrix() * translation_transform(m_plane_center) * m_start_dragging_m;

    if (axis == X)
        view_model_matrix = view_model_matrix * rotation_transform(0.5 * PI * Vec3d::UnitY()) * rotation_transform(-PI * Vec3d::UnitZ());
    else if (axis == Y)
        view_model_matrix = view_model_matrix * rotation_transform(-0.5 * PI * Vec3d::UnitZ()) * rotation_transform(-0.5 * PI * Vec3d::UnitY());
    else
        view_model_matrix = view_model_matrix * rotation_transform(-0.5 * PI * Vec3d::UnitZ());

    line_shader->start_using();
    line_shader->set_uniform("projection_matrix", camera.get_projection_matrix());
    line_shader->set_uniform("view_model_matrix", view_model_matrix);
    line_shader->set_uniform("width", 0.25f);

    m_circle.render();
    m_scale.render();
    m_snap_radii.render();
    m_reference_radius.render();
    if (m_dragging) {
        line_shader->set_uniform("width", 1.5f);
        m_angle_arc.set_color(color);
        m_angle_arc.render();
    }

    line_shader->stop_using();
}

void GLGizmoCut3D::render_grabber_connection(const ColorRGBA& color, Transform3d view_matrix, double line_len_koef/* = 1.0*/)
{
    const Transform3d line_view_matrix = view_matrix * scale_transform(Vec3d(1.0, 1.0, line_len_koef * m_grabber_connection_len));

    render_line(m_grabber_connection, color, line_view_matrix, 0.2f);
};

void GLGizmoCut3D::render_cut_plane_grabbers()
{
    glsafe(::glClear(GL_DEPTH_BUFFER_BIT));

    ColorRGBA color = ColorRGBA::GRAY();

    const Transform3d view_matrix = wxGetApp().plater()->get_camera().get_view_matrix() * translation_transform(m_plane_center) * m_rotation_m;

    const double mean_size = get_grabber_mean_size(m_bounding_box);
    double size;

    const bool no_xy_dragging = m_dragging && m_hover_id == CutPlane;

    if (!no_xy_dragging && m_hover_id != CutPlaneZRotation && m_hover_id != CutPlaneXMove && m_hover_id != CutPlaneYMove) {
        render_grabber_connection(GRABBER_COLOR, view_matrix);

        // render sphere grabber
        size = m_dragging ? get_dragging_half_size(mean_size) : get_half_size(mean_size);
        color = m_hover_id == Y ? ui_colors().axes[Y] : // ORCA match axis colors
                m_hover_id == X ? ui_colors().axes[X] : // ORCA match axis colors
                m_hover_id == Z ? GRABBER_COLOR                     :   ColorRGBA::GRAY();
        render_model(m_sphere.model, color, view_matrix * translation_transform(m_grabber_connection_len * Vec3d::UnitZ()) * scale_transform(size));
    }

    const bool no_xy_grabber_hovered = !m_dragging && (m_hover_id < 0 || m_hover_id == CutPlane);

    // render X grabber

    if (no_xy_grabber_hovered || m_hover_id == X)
    {
        size = m_dragging && m_hover_id == X ? get_dragging_half_size(mean_size) : get_half_size(mean_size);
        const Vec3d cone_scale = Vec3d(0.75 * size, 0.75 * size, 1.8 * size);
        //color = m_hover_id == X ? complementary(ColorRGBA::X()) : ColorRGBA::X();
        color = ui_colors().axes[X]; // ORCA match axis colors

        if (m_hover_id == X) {
            render_grabber_connection(color, view_matrix);
            render_rotation_snapping(X, color);
        }

        Vec3d offset = Vec3d(0.0, 1.25 * size, m_grabber_connection_len);
        render_model(m_cone.model, color, view_matrix * translation_transform(offset) * rotation_transform(-0.5 * PI * Vec3d::UnitX()) * scale_transform(cone_scale));
        offset = Vec3d(0.0, -1.25 * size, m_grabber_connection_len);
        render_model(m_cone.model, color, view_matrix * translation_transform(offset) * rotation_transform(0.5 * PI * Vec3d::UnitX()) * scale_transform(cone_scale));
    }

    // render Y grabber

    if (no_xy_grabber_hovered || m_hover_id == Y)
    {
        size = m_dragging && m_hover_id == Y ? get_dragging_half_size(mean_size) : get_half_size(mean_size);
        const Vec3d cone_scale = Vec3d(0.75 * size, 0.75 * size, 1.8 * size);
        //color = m_hover_id == Y ? complementary(ColorRGBA::Y()) : ColorRGBA::Y();
        color = ui_colors().axes[Y]; // ORCA match axis colors

        if (m_hover_id == Y) {
            render_grabber_connection(color, view_matrix);
            render_rotation_snapping(Y, color);
        }

        Vec3d offset = Vec3d(1.25 * size, 0.0, m_grabber_connection_len);
        render_model(m_cone.model, color, view_matrix * translation_transform(offset) * rotation_transform(0.5 * PI * Vec3d::UnitY()) * scale_transform(cone_scale));
        offset = Vec3d(-1.25 * size, 0.0, m_grabber_connection_len);
        render_model(m_cone.model, color, view_matrix * translation_transform(offset) * rotation_transform(-0.5 * PI * Vec3d::UnitY()) * scale_transform(cone_scale));
    }

    if (CutMode(m_mode) == CutMode::cutTongueAndGroove) {

        // render CutPlaneZRotation grabber

        if (no_xy_grabber_hovered || m_hover_id == CutPlaneZRotation)
        {
            size = 0.75 * (m_dragging ? get_dragging_half_size(mean_size) : get_half_size(mean_size));
            color = ui_colors().axes[Z]; // ORCA match axis colors
            const ColorRGBA cp_color = m_hover_id == CutPlaneZRotation ? color : m_plane.model.get_color();

            const double grabber_shift = -1.75 * m_grabber_connection_len;

            render_model(m_sphere.model, cp_color, view_matrix * translation_transform(grabber_shift * Vec3d::UnitY()) * scale_transform(size));

            if (m_hover_id == CutPlaneZRotation) {
                const Vec3d cone_scale = Vec3d(0.75 * size, 0.75 * size, 1.8 * size);

                render_rotation_snapping(CutPlaneZRotation, color);
                render_grabber_connection(GRABBER_COLOR, view_matrix * rotation_transform(0.5 * PI * Vec3d::UnitX()), 1.75);

                Vec3d offset = Vec3d(1.25 * size, grabber_shift, 0.0);
                render_model(m_cone.model, color, view_matrix * translation_transform(offset) * rotation_transform(0.5 * PI * Vec3d::UnitY()) * scale_transform(cone_scale));
                offset = Vec3d(-1.25 * size, grabber_shift, 0.0);
                render_model(m_cone.model, color, view_matrix * translation_transform(offset) * rotation_transform(-0.5 * PI * Vec3d::UnitY()) * scale_transform(cone_scale));
            }
        }

        const double xy_connection_len = 0.75 * m_grabber_connection_len;

        // render CutPlaneXMove grabber

        if (no_xy_grabber_hovered || m_hover_id == CutPlaneXMove)
        {
            size = (m_dragging ? get_dragging_half_size(mean_size) : get_half_size(mean_size));
            color = m_hover_id == CutPlaneXMove ? ui_colors().axes[X] : m_plane.model.get_color(); // ORCA match axis colors

            render_grabber_connection(GRABBER_COLOR, view_matrix * rotation_transform(0.5 * PI * Vec3d::UnitY()), 0.75);

            Vec3d offset = xy_connection_len * Vec3d::UnitX() - 0.5 * size * Vec3d::Ones();
            render_model(m_cube.model, color, view_matrix * translation_transform(offset) * scale_transform(size));

            const Vec3d cone_scale = Vec3d(0.5 * size, 0.5 * size, 1.8 * size);

            offset = (size + xy_connection_len) * Vec3d::UnitX();
            render_model(m_cone.model, color, view_matrix * translation_transform(offset) * rotation_transform(0.5 * PI * Vec3d::UnitY()) * scale_transform(cone_scale));
        }

        // render CutPlaneYMove grabber

        if (m_groove.angle > 0.0f && (no_xy_grabber_hovered || m_hover_id == CutPlaneYMove))
        {
            size = (m_dragging ? get_dragging_half_size(mean_size) : get_half_size(mean_size));
            color = m_hover_id == CutPlaneYMove ? ui_colors().axes[Y] : m_plane.model.get_color(); // ORCA match axis colors

            render_grabber_connection(GRABBER_COLOR, view_matrix * rotation_transform(-0.5 * PI * Vec3d::UnitX()), 0.75);

            Vec3d offset = xy_connection_len * Vec3d::UnitY() - 0.5 * size * Vec3d::Ones();
            render_model(m_cube.model, color, view_matrix * translation_transform(offset) * scale_transform(size));

            const Vec3d cone_scale = Vec3d(0.5 * size, 0.5 * size, 1.8 * size);

            offset = (size + xy_connection_len) * Vec3d::UnitY();
            render_model(m_cone.model, color, view_matrix * translation_transform(offset) * rotation_transform(-0.5 * PI * Vec3d::UnitX()) * scale_transform(cone_scale));
        }
    }
}

void GLGizmoCut3D::render_cut_line()
{
    if (!cut_line_processing() || m_line_end.isApprox(Vec3d::Zero()))
        return;

    glsafe(::glEnable(GL_DEPTH_TEST));
    glsafe(::glClear(GL_DEPTH_BUFFER_BIT));

    m_cut_line.reset();
    m_cut_line.init_from(its_make_line((Vec3f)m_line_beg.cast<float>(), (Vec3f)m_line_end.cast<float>()));

    render_line(m_cut_line, GRABBER_COLOR, wxGetApp().plater()->get_camera().get_view_matrix(), 0.25f);
}

bool GLGizmoCut3D::on_init()
{
    m_grabbers.emplace_back();
    m_shortcut = Shortcut::GizmoCut;

    // initiate info shortcuts
    const wxString ctrl  = GUI::shortkey_ctrl_prefix();
    const wxString alt   = GUI::shortkey_alt_prefix();
    const wxString shift = GUI::shortkey_shift_prefix();

    m_shortcuts_cut = {
        {_L("Drag"),                        _L("Move cut line")},
        {shift + _L("Drag"),                _L("Draw cut line")}
    };

    m_shortcuts_connector = {
        {_L("Left mouse button"),           _L("Add connector")},
        {_L("Right mouse button"),          _L("Remove connector")},
        {_L("Drag"),                        _L("Move connector")},
        {shift + _L("Left mouse button"),   _L("Add connector to selection")},
        {alt + _L("Left mouse button"),     _L("Remove connector from selection")},
        {ctrl + "A",                        _L("Select all connectors")},
    };

    return true;
}

void GLGizmoCut3D::on_load(cereal::BinaryInputArchive& ar)
{
    size_t mode;
    float groove_depth;
    float groove_width;
    float groove_flaps_angle;
    float groove_angle;
    float groove_depth_tolerance;
    float groove_width_tolerance;
    int   groove_count;
    float groove_gap;

    ar( m_keep_upper, m_keep_lower, m_rotate_lower, m_rotate_upper, m_hide_cut_plane, mode, m_connectors_editing,
        m_ar_plane_center, m_rotation_m,
        groove_depth, groove_width, groove_flaps_angle, groove_angle, groove_depth_tolerance, groove_width_tolerance,
        groove_count, groove_gap);

    m_start_dragging_m = m_rotation_m;

    m_transformed_bounding_box = transformed_bounding_box(m_ar_plane_center, m_rotation_m);
    set_center_pos(m_ar_plane_center);

    // Restored in every mode, so an undo that also changes the mode brings them back too.
    const bool groove_changed = !is_approx(m_groove.depth          , groove_depth) ||
                                !is_approx(m_groove.width          , groove_width) ||
                                !is_approx(m_groove.flaps_angle    , groove_flaps_angle) ||
                                !is_approx(m_groove.angle          , groove_angle) ||
                                !is_approx(m_groove.depth_tolerance, groove_depth_tolerance) ||
                                !is_approx(m_groove.width_tolerance, groove_width_tolerance) ||
                                m_groove_count != groove_count ||
                                !is_approx(m_groove_gap, groove_gap);
    if (groove_changed) {
        m_groove.depth          = groove_depth;
        m_groove.width          = groove_width;
        m_groove.flaps_angle    = groove_flaps_angle;
        m_groove.angle          = groove_angle;
        m_groove.depth_tolerance= groove_depth_tolerance;
        m_groove.width_tolerance= groove_width_tolerance;
        m_groove_count          = groove_count;
        m_groove_gap            = groove_gap;
    }

    if (m_mode != mode)
        switch_to_mode(mode);
    else if (CutMode(m_mode) == CutMode::cutTongueAndGroove) {
        if (groove_changed)
            update_plane_model();
        reset_cut_by_contours();
    }

    m_parent.request_extra_frame();
}

void GLGizmoCut3D::on_save(cereal::BinaryOutputArchive& ar) const
{ 
    ar( m_keep_upper, m_keep_lower, m_rotate_lower, m_rotate_upper, m_hide_cut_plane, m_mode, m_connectors_editing,
        m_ar_plane_center, m_start_dragging_m,
        m_groove.depth, m_groove.width, m_groove.flaps_angle, m_groove.angle, m_groove.depth_tolerance, m_groove.width_tolerance,
        m_groove_count, m_groove_gap);
}

std::string GLGizmoCut3D::on_get_name() const
{
    return _u8L_CONTEXT("Cut", "Cut tool");
}

void GLGizmoCut3D::apply_color_clip_plane_colors()
{
    if (CutMode(m_mode) == CutMode::cutTongueAndGroove)
        m_parent.set_color_clip_plane_colors({ CUT_PLANE_DEF_COLOR , CUT_PLANE_DEF_COLOR });
    else
        m_parent.set_color_clip_plane_colors({ upper_part_color() , lower_part_color() });
}

void GLGizmoCut3D::on_set_state()
{
    if(plusShape.cutView)plusShape.endPreview(m_parent, true);
    PlusStamp::off(&plusShape);plusShape=PlusShapeCut{};
    PlusToolPanel::splitActive=m_state==On && PlusToolPanel::splitRequested;
    if (m_state == On) {
        m_keep_upper=m_keep_lower=true;m_keep_as_parts=false;
        m_place_on_cut_upper=m_place_on_cut_lower=false;
        m_rotate_upper=m_rotate_lower=false;
        // Split has its own surface picking. Do not initialize a previous
        // dovetail or planar cut against a not-yet-populated selection pool.
        if(PlusToolPanel::splitActive){
            m_connectors_editing=false;
            m_part_selection=PartSelection();
            plusShape.mode=rememberedSplit==7?7:rememberedSplit==8?8:5;
            m_parent.set_use_color_clip_plane(false);
            m_parent.request_extra_frame();
            return;
        }
        m_parent.set_use_color_clip_plane(true);

        update_bb();
        m_connectors_editing = !m_selected.empty();
        m_transformed_bounding_box = transformed_bounding_box(m_plane_center, m_rotation_m);

        // initiate archived values
        m_ar_plane_center   = m_plane_center;
        m_start_dragging_m  = m_rotation_m;
        reset_cut_by_contours();
        int restored=PlusToolPanel::splitActive?rememberedSplit:rememberedCut;
        // The shared selection pool is populated after set_state(On).
        if(restored==7){
            const auto idx=m_parent.get_selection().get_object_idx();
            const auto& objects=wxGetApp().plater()->model().objects;
            if(idx<0 || size_t(idx)>=objects.size() || !objects[idx] || !objects[idx]->is_mm_painted())restored=6;
        }
        if(restored<2){
            switch_to_mode(size_t(restored));
            update_clipper();
        }else{
            m_connectors_editing=false;
            plusShape.mode=restored==9?6:restored>=7?restored:restored-1;
            m_parent.set_use_color_clip_plane(false);
            plusShape.showCutTarget(m_parent);
            if(auto* oc=m_c->object_clipper())oc->set_position_by_ratio(0.,Vec3d::UnitZ());
        }
        m_parent.request_extra_frame();
    }
    else {
        if (auto oc = m_c->object_clipper()) {
            oc->set_behavior(true, true, 0.);
            oc->release();
        }
        m_selected.clear();
        m_parent.set_use_color_clip_plane(false);
        //m_c->selection_info()->set_use_shift(false);

        if(plusShape.supportedShape())m_parent.toggle_model_objects_visibility(true);
        // Make sure that the part selection data are released when the gizmo is closed.
        // The CallAfter is needed because in perform_cut, the gizmo is closed BEFORE
        // the cut is performed (because of undo/redo snapshots), so the data would
        // be deleted prematurely.
        if (m_part_selection.valid())
            wxGetApp().CallAfter([this]() { m_part_selection = PartSelection(); });
    }
}

void GLGizmoCut3D::on_register_raycasters_for_picking()
{
 //   assert(m_raycasters.empty());
    if (!m_raycasters.empty())
        on_unregister_raycasters_for_picking();
    if(PlusToolPanel::splitActive)return;
    // the gizmo grabbers are rendered on top of the scene, so the raytraced picker should take it into account
    m_parent.set_raycaster_gizmos_on_top(true);

    init_picking_models();

    if (m_connectors_editing) {
        if (CommonGizmosDataObjects::SelectionInfo* si = m_c->selection_info()) {
            const CutConnectors& connectors = si->model_object()->cut_connectors;
            for (int i = 0; i < int(connectors.size()); ++i)
                m_raycasters.emplace_back(m_parent.add_raycaster_for_picking(SceneRaycaster::EType::Gizmo, i + m_connectors_group_id, *(m_shapes[connectors[i].attribs]).mesh_raycaster, Transform3d::Identity()));
        }
    }
    else if (!cut_line_processing()) {
        m_raycasters.emplace_back(m_parent.add_raycaster_for_picking(SceneRaycaster::EType::Gizmo, X, *m_cone.mesh_raycaster, Transform3d::Identity()));
        m_raycasters.emplace_back(m_parent.add_raycaster_for_picking(SceneRaycaster::EType::Gizmo, X, *m_cone.mesh_raycaster, Transform3d::Identity()));

        m_raycasters.emplace_back(m_parent.add_raycaster_for_picking(SceneRaycaster::EType::Gizmo, Y, *m_cone.mesh_raycaster, Transform3d::Identity()));
        m_raycasters.emplace_back(m_parent.add_raycaster_for_picking(SceneRaycaster::EType::Gizmo, Y, *m_cone.mesh_raycaster, Transform3d::Identity()));

        m_raycasters.emplace_back(m_parent.add_raycaster_for_picking(SceneRaycaster::EType::Gizmo, Z, *m_sphere.mesh_raycaster, Transform3d::Identity()));

        m_raycasters.emplace_back(m_parent.add_raycaster_for_picking(SceneRaycaster::EType::FallbackGizmo, CutPlane, *m_plane.mesh_raycaster, Transform3d::Identity()));

        if (CutMode(m_mode) == CutMode::cutTongueAndGroove) {
            m_raycasters.emplace_back(m_parent.add_raycaster_for_picking(SceneRaycaster::EType::Gizmo, CutPlaneZRotation, *m_sphere.mesh_raycaster, Transform3d::Identity()));
            m_raycasters.emplace_back(m_parent.add_raycaster_for_picking(SceneRaycaster::EType::Gizmo, CutPlaneZRotation, *m_cone.mesh_raycaster, Transform3d::Identity()));
            m_raycasters.emplace_back(m_parent.add_raycaster_for_picking(SceneRaycaster::EType::Gizmo, CutPlaneZRotation, *m_cone.mesh_raycaster, Transform3d::Identity()));

            m_raycasters.emplace_back(m_parent.add_raycaster_for_picking(SceneRaycaster::EType::Gizmo, CutPlaneXMove, *m_cube.mesh_raycaster, Transform3d::Identity()));
            m_raycasters.emplace_back(m_parent.add_raycaster_for_picking(SceneRaycaster::EType::Gizmo, CutPlaneXMove, *m_cone.mesh_raycaster, Transform3d::Identity()));

            m_raycasters.emplace_back(m_parent.add_raycaster_for_picking(SceneRaycaster::EType::Gizmo, CutPlaneYMove, *m_cube.mesh_raycaster, Transform3d::Identity()));
            m_raycasters.emplace_back(m_parent.add_raycaster_for_picking(SceneRaycaster::EType::Gizmo, CutPlaneYMove, *m_cone.mesh_raycaster, Transform3d::Identity()));
        }
    }

    update_raycasters_for_picking_transform();
}

void GLGizmoCut3D::on_unregister_raycasters_for_picking()
{
    m_parent.remove_raycasters_for_picking(SceneRaycaster::EType::Gizmo);
    m_parent.remove_raycasters_for_picking(SceneRaycaster::EType::FallbackGizmo);
    m_raycasters.clear();
    // the gizmo grabbers are rendered on top of the scene, so the raytraced picker should take it into account
    m_parent.set_raycaster_gizmos_on_top(false);
}

void GLGizmoCut3D::update_raycasters_for_picking()
{
    on_unregister_raycasters_for_picking();
    on_register_raycasters_for_picking();
}

void GLGizmoCut3D::set_volumes_picking_state(bool state)
{
    std::vector<std::shared_ptr<SceneRaycasterItem>>* raycasters = m_parent.get_raycasters_for_picking(SceneRaycaster::EType::Volume);
    if (raycasters != nullptr) {
        const Selection& selection = m_parent.get_selection();
        const Selection::IndicesList ids = selection.get_volume_idxs();
        for (unsigned int id : ids) {
            const GLVolume* v = selection.get_volume(id);
            auto it = std::find_if(raycasters->begin(), raycasters->end(), [v](std::shared_ptr<SceneRaycasterItem> item) { return item->get_raycaster() == v->mesh_raycaster.get(); });
            if (it != raycasters->end())
                (*it)->set_active(state);
        }
    }
}

void GLGizmoCut3D::update_raycasters_for_picking_transform()
{
    if(PlusToolPanel::splitActive)return;
    if (m_connectors_editing) {
        CommonGizmosDataObjects::SelectionInfo* si = m_c->selection_info();
        if (!si) 
            return;
        const ModelObject* mo = si->model_object();
        const CutConnectors& connectors = mo->cut_connectors;
        if (connectors.empty())
            return;
        auto inst_id = m_c->selection_info()->get_active_instance();
        if (inst_id < 0)
            return;

        const Vec3d& instance_offset = mo->instances[inst_id]->get_offset();
        const double sla_shift = double(m_c->selection_info()->get_sla_shift());

        const bool looking_forward = is_looking_forward();

        for (size_t i = 0; i < connectors.size(); ++i) {
            const CutConnector& connector = connectors[i];

            float height = connector.height;
            // recalculate connector position to world position
            Vec3d pos = connector.pos + instance_offset;
            if (connector.attribs.type == CutConnectorType::Dowel &&
                connector.attribs.style == CutConnectorStyle::Prism) {
                height = 0.05f;
                if (!looking_forward)
                    pos += 0.05 * m_clp_normal;
            }
            pos[Z] += sla_shift;

            const Transform3d scale_trafo = scale_transform(Vec3f(connector.radius, connector.radius, height).cast<double>());
            m_raycasters[i]->set_transform(translation_transform(pos) * m_rotation_m * scale_trafo);
        }
    }
    else if (!cut_line_processing()){
        const Transform3d trafo = translation_transform(m_plane_center) * m_rotation_m;

        const BoundingBoxf3 box = m_bounding_box;

        const double size = get_half_size(get_grabber_mean_size(box));
        Vec3d scale = Vec3d(0.75 * size, 0.75 * size, 1.8 * size);

        int id = 0;

        Vec3d offset = Vec3d(0.0, 1.25 * size, m_grabber_connection_len);
        m_raycasters[id++]->set_transform(trafo * translation_transform(offset) * rotation_transform(-0.5 * PI * Vec3d::UnitX()) * scale_transform(scale));
        offset = Vec3d(0.0, -1.25 * size, m_grabber_connection_len);
        m_raycasters[id++]->set_transform(trafo * translation_transform(offset) * rotation_transform(0.5 * PI * Vec3d::UnitX()) * scale_transform(scale));

        offset = Vec3d(1.25 * size, 0.0, m_grabber_connection_len);
        m_raycasters[id++]->set_transform(trafo * translation_transform(offset) * rotation_transform(0.5 * PI * Vec3d::UnitY()) * scale_transform(scale));
        offset = Vec3d(-1.25 * size, 0.0, m_grabber_connection_len);
        m_raycasters[id++]->set_transform(trafo * translation_transform(offset) * rotation_transform(-0.5 * PI * Vec3d::UnitY()) * scale_transform(scale));

        m_raycasters[id++]->set_transform(trafo * translation_transform(m_grabber_connection_len * Vec3d::UnitZ()) * scale_transform(size));

        m_raycasters[id++]->set_transform(trafo);

        if (CutMode(m_mode) == CutMode::cutTongueAndGroove) {

            double grabber_y_shift = -1.75 * m_grabber_connection_len;

            m_raycasters[id++]->set_transform(trafo * translation_transform(grabber_y_shift * Vec3d::UnitY()) * scale_transform(size));

            offset = Vec3d(1.25 * size, grabber_y_shift, 0.0);
            m_raycasters[id++]->set_transform(trafo * translation_transform(offset) * rotation_transform(0.5 * PI * Vec3d::UnitY()) * scale_transform(scale));
            offset = Vec3d(-1.25 * size, grabber_y_shift, 0.0);
            m_raycasters[id++]->set_transform(trafo * translation_transform(offset) * rotation_transform(-0.5 * PI * Vec3d::UnitY()) * scale_transform(scale));

            const double xy_connection_len = 0.75 * m_grabber_connection_len;
            const Vec3d cone_scale = Vec3d(0.5 * size, 0.5 * size, 1.8 * size);

            offset = xy_connection_len * Vec3d::UnitX() - 0.5 * size * Vec3d::Ones();
            m_raycasters[id++]->set_transform(trafo * translation_transform(offset) * scale_transform(size));
            offset = (size + xy_connection_len) * Vec3d::UnitX();
            m_raycasters[id++]->set_transform(trafo * translation_transform(offset) * rotation_transform(0.5 * PI * Vec3d::UnitY()) * scale_transform(cone_scale));

            if (m_groove.angle > 0.0f) {
                offset = xy_connection_len * Vec3d::UnitY() - 0.5 * size * Vec3d::Ones();
                m_raycasters[id++]->set_transform(trafo * translation_transform(offset) * scale_transform(size));
                offset = (size + xy_connection_len) * Vec3d::UnitY();
                m_raycasters[id++]->set_transform(trafo * translation_transform(offset) * rotation_transform(-0.5 * PI * Vec3d::UnitX()) * scale_transform(cone_scale));
            }
            else {
                // discard transformation for CutPlaneYMove grabbers
                m_raycasters[id++]->set_transform(Transform3d::Identity());
                m_raycasters[id++]->set_transform(Transform3d::Identity());
            }
        }
    }
}

void GLGizmoCut3D::update_plane_model()
{
    m_plane.reset();
    on_unregister_raycasters_for_picking();

    init_picking_models();
}

void GLGizmoCut3D::on_set_hover_id() 
{
}

bool GLGizmoCut3D::on_is_activable() const
{
    const Selection& selection = m_parent.get_selection();
    const int object_idx = selection.get_object_idx();
    if (object_idx < 0 || selection.is_wipe_tower())
        return false;

    if (const ModelObject* mo = wxGetApp().plater()->model().objects[object_idx];
        mo->is_cut() && mo->volumes.size() == 1) {
        const ModelVolume* volume = mo->volumes[0];
        if (volume->is_cut_connector() && volume->cut_info.connector_type == CutConnectorType::Dowel)
            return false;
    }

    // This is assumed in GLCanvas3D::do_rotate, do not change this
    // without updating that function too.
    return selection.is_single_full_instance() && !m_parent.is_layers_editing_enabled();
}

bool GLGizmoCut3D::on_is_selectable() const
{
    return wxGetApp().get_mode() != comSimple;
}

Vec3d GLGizmoCut3D::mouse_position_in_local_plane(GrabberID axis, const Linef3& mouse_ray) const
{
    double half_pi = 0.5 * PI;

    Transform3d m = Transform3d::Identity();

    switch (axis)
    {
    case X:
    {
        m.rotate(Eigen::AngleAxisd(half_pi, Vec3d::UnitZ()));
        m.rotate(Eigen::AngleAxisd(-half_pi, Vec3d::UnitY()));
        break;
    }
    case Y:
    {
        m.rotate(Eigen::AngleAxisd(half_pi, Vec3d::UnitY()));
        m.rotate(Eigen::AngleAxisd(half_pi, Vec3d::UnitZ()));
        break;
    }
    case Z:
    default:
    {
        // no rotation applied
        break;
    }
    }

    m = m * m_start_dragging_m.inverse();
    m.translate(-m_plane_center);

    return transform(mouse_ray, m).intersect_plane(0.0);
}

void GLGizmoCut3D::dragging_grabber_move(const GLGizmoBase::UpdateData &data)
{
    Vec3d starting_drag_position;
    if (m_hover_id == Z)
        starting_drag_position = translation_transform(m_plane_center) * m_rotation_m * (m_grabber_connection_len * Vec3d::UnitZ());
    else
        starting_drag_position = m_cut_plane_start_move_pos;

    double projection  = 0.0;

    Vec3d starting_vec = m_rotation_m * (m_hover_id == CutPlaneXMove ? Vec3d::UnitX() : m_hover_id == CutPlaneYMove ? Vec3d::UnitY() : Vec3d::UnitZ());
    if (starting_vec.norm() != 0.0) {
        const Vec3d mouse_dir = data.mouse_ray.unit_vector();
        // finds the intersection of the mouse ray with the plane parallel to the camera viewport and passing through the starting position
        // use ray-plane intersection see i.e. https://en.wikipedia.org/wiki/Line%E2%80%93plane_intersection algebraic form
        // in our case plane normal and ray direction are the same (orthogonal view)
        // when moving to perspective camera the negative z unit axis of the camera needs to be transformed in world space and used as plane normal
        const Vec3d inters = data.mouse_ray.a + (starting_drag_position - data.mouse_ray.a).dot(mouse_dir) * mouse_dir;
        // vector from the starting position to the found intersection
        const Vec3d inters_vec = inters - starting_drag_position;

        starting_vec.normalize();
        // finds projection of the vector along the staring direction
        projection = inters_vec.dot(starting_vec);
    }
    if (Slic3r::GUI::get_key_state(WXK_SHIFT))
        projection = m_snap_step * std::round(projection / m_snap_step);

    const Vec3d shift = starting_vec * projection;
    if (shift != Vec3d::Zero())
        reset_cut_by_contours();

    // move  cut plane center
    set_center(m_plane_center + shift, true);

    m_was_cut_plane_dragged = true;
}

void GLGizmoCut3D::dragging_grabber_rotation(const GLGizmoBase::UpdateData &data)
{
    const Vec2d mouse_pos = to_2d(mouse_position_in_local_plane((GrabberID)m_hover_id, data.mouse_ray));

    const Vec2d orig_dir = Vec2d::UnitX();
    const Vec2d new_dir  = mouse_pos.normalized();

    const double two_pi = 2.0 * PI;

    double theta = ::acos(std::clamp(new_dir.dot(orig_dir), -1.0, 1.0));
    if (cross2(orig_dir, new_dir) < 0.0)
        theta = two_pi - theta;

    const double len = mouse_pos.norm();
    // snap to coarse snap region
    if (m_snap_coarse_in_radius <= len && len <= m_snap_coarse_out_radius) {
        const double step = two_pi / double(SnapRegionsCount);
        theta             = step * std::round(theta / step);
    }
    // snap to fine snap region (scale)
    else if (m_snap_fine_in_radius <= len && len <= m_snap_fine_out_radius) {
        const double step = two_pi / double(ScaleStepsCount);
        theta             = step * std::round(theta / step);
    }

    if (is_approx(theta, two_pi))
        theta = 0.0;
    if (m_hover_id != Y)
        theta += 0.5 * PI;

    if (!is_approx(theta, 0.0))
        reset_cut_by_contours();

    Vec3d rotation = Vec3d::Zero();
    rotation[m_hover_id == CutPlaneZRotation ? Z : m_hover_id] = theta;

    const Transform3d rotation_tmp = m_start_dragging_m * rotation_transform(rotation);
    const bool update_tbb = !m_rotation_m.rotation().isApprox(rotation_tmp.rotation());
    m_rotation_m = rotation_tmp;
    if (update_tbb)
        m_transformed_bounding_box = transformed_bounding_box(m_plane_center, m_rotation_m);

    m_angle = theta;
    while (m_angle > two_pi)
        m_angle -= two_pi;
    if (m_angle < 0.0)
        m_angle += two_pi;

    update_clipper();
}

void GLGizmoCut3D::dragging_connector(const GLGizmoBase::UpdateData &data)
{
    CutConnectors&          connectors = m_c->selection_info()->model_object()->cut_connectors;
    Vec3d                   pos;
    Vec3d                   pos_world;

    if (unproject_on_cut_plane(data.mouse_pos.cast<double>(), pos, pos_world)) {
        connectors[m_hover_id - m_connectors_group_id].pos = pos;
        update_raycasters_for_picking_transform();
    }
}

void GLGizmoCut3D::on_dragging(const UpdateData& data)
{
    if (m_hover_id < 0)
        return;
    if (m_hover_id == Z || m_hover_id == CutPlane || m_hover_id == CutPlaneXMove || m_hover_id == CutPlaneYMove)
        dragging_grabber_move(data);
    else if (m_hover_id == X || m_hover_id == Y || m_hover_id == CutPlaneZRotation)
        dragging_grabber_rotation(data);
    else if (m_hover_id >= m_connectors_group_id && m_connector_mode == CutConnectorMode::Manual)
        dragging_connector(data);
    check_and_update_connectors_state();

    if (CutMode(m_mode) == CutMode::cutTongueAndGroove)
        reset_cut_by_contours();
}

void GLGizmoCut3D::on_start_dragging()
{
    m_angle = 0.0;
    if (m_hover_id >= m_connectors_group_id && m_connector_mode == CutConnectorMode::Manual)
        Plater::TakeSnapshot snapshot(wxGetApp().plater(), _u8L("Move connector"), UndoRedo::SnapshotType::GizmoAction);

    if (m_hover_id == X || m_hover_id == Y || m_hover_id == CutPlaneZRotation)
        m_start_dragging_m = m_rotation_m;
}

void GLGizmoCut3D::on_stop_dragging()
{
    if (m_hover_id == X || m_hover_id == Y || m_hover_id == CutPlaneZRotation) {
        m_angle_arc.reset();
        m_angle = 0.0;
        Plater::TakeSnapshot snapshot(wxGetApp().plater(), _u8L("Rotate cut plane"), UndoRedo::SnapshotType::GizmoAction);
        m_start_dragging_m = m_rotation_m;
    }
    else if (m_hover_id == Z || m_hover_id == CutPlane || m_hover_id == CutPlaneXMove|| m_hover_id == CutPlaneYMove) {
        if (m_was_cut_plane_dragged)
            Plater::TakeSnapshot snapshot(wxGetApp().plater(), _u8L("Move cut plane"), UndoRedo::SnapshotType::GizmoAction);
        m_ar_plane_center = m_plane_center;
    }

    if (CutMode(m_mode) == CutMode::cutTongueAndGroove)
        reset_cut_by_contours();
    //check_and_update_connectors_state();
}

void GLGizmoCut3D::set_center_pos(const Vec3d& center_pos, bool update_tbb /*=false*/)
{
    BoundingBoxf3 tbb = m_transformed_bounding_box;
    if (update_tbb) {
        Vec3d normal = m_rotation_m.inverse() * Vec3d(m_plane_center - center_pos);
        tbb.translate(normal.z() * Vec3d::UnitZ());
    }

    bool can_set_center_pos = false;
    {
        double limit_val = /*CutMode(m_mode) == CutMode::cutTongueAndGroove ? 0.5 * double(m_groove.depth) : */0.5;
        if (tbb.max.z() > -limit_val && tbb.min.z() < limit_val)
            can_set_center_pos = true;
        else {
            const double old_dist = (m_bb_center - m_plane_center).norm();
            const double new_dist = (m_bb_center - center_pos).norm();
            // check if forcing is reasonable
            if (new_dist < old_dist)
                can_set_center_pos = true;
        }
    }

    if (can_set_center_pos) {
        m_transformed_bounding_box = tbb;
        m_plane_center = center_pos;
        m_center_offset = m_plane_center - m_bb_center;
    }
}

BoundingBoxf3 GLGizmoCut3D::bounding_box() const
{
    BoundingBoxf3 ret;
    const Selection& selection = m_parent.get_selection();
    const Selection::IndicesList& idxs = selection.get_volume_idxs();
    for (unsigned int i : idxs) {
        const GLVolume* volume = selection.get_volume(i);
        // respect just to the solid parts for FFF and ignore pad and supports for SLA
        if (!volume->is_modifier && !volume->is_sla_pad() && !volume->is_sla_support())
            ret.merge(volume->transformed_convex_hull_bounding_box());
    }
    return ret;
}

BoundingBoxf3 GLGizmoCut3D::transformed_bounding_box(const Vec3d& plane_center, const Transform3d& rotation_m/* = Transform3d::Identity()*/) const
{
    const Selection& selection = m_parent.get_selection();

    const auto first_volume = selection.get_first_volume();
    if(!first_volume)return BoundingBoxf3{};
    Vec3d instance_offset   = first_volume->get_instance_offset();
    instance_offset[Z]     += first_volume->get_sla_shift_z();

    const auto cut_matrix = Transform3d::Identity() * rotation_m.inverse() * translation_transform(instance_offset - plane_center);

    const Selection::IndicesList& idxs = selection.get_volume_idxs();
    BoundingBoxf3 ret;
    for (unsigned int i : idxs) {
        const GLVolume* volume = selection.get_volume(i);
        // respect just to the solid parts for FFF and ignore pad and supports for SLA
        if (!volume->is_modifier && !volume->is_sla_pad() && !volume->is_sla_support()) {

            const auto instance_matrix = volume->get_instance_transformation().get_matrix_no_offset();
            auto volume_trafo = instance_matrix * volume->get_volume_transformation().get_matrix();
            ret.merge(volume->transformed_convex_hull_bounding_box(cut_matrix * volume_trafo));
        }
    }
    return ret;
}

void GLGizmoCut3D::update_bb()
{
    const BoundingBoxf3 box = bounding_box();
    if (!box.defined)
        return;
    if (!m_max_pos.isApprox(box.max) || !m_min_pos.isApprox(box.min)) {

        m_bounding_box = box;

        // check, if mode is set to Planar, when object has a connectors
        if (const int object_idx = m_parent.get_selection().get_object_idx();
            object_idx >= 0 && size_t(object_idx)<wxGetApp().plater()->model().objects.size() && !wxGetApp().plater()->model().objects[object_idx]->cut_connectors.empty())
            m_mode = size_t(CutMode::cutPlanar);

        invalidate_cut_plane();
        reset_cut_by_contours();
        apply_color_clip_plane_colors();

        m_max_pos = box.max;
        m_min_pos = box.min;
        m_bb_center = box.center();
        m_transformed_bounding_box = transformed_bounding_box(m_bb_center);
        if (box.contains(m_center_offset))
            set_center_pos(m_bb_center + m_center_offset);
        else
            set_center_pos(m_bb_center);

        m_contour_width = CutMode(m_mode) == CutMode::cutTongueAndGroove ? 0.f : 0.4f;

        m_radius = box.radius();
        m_grabber_connection_len = 0.5 * m_radius;// std::min<double>(0.75 * m_radius, 35.0);
        m_grabber_radius = m_grabber_connection_len * 0.85;

        m_snap_coarse_in_radius   = m_grabber_radius / 3.0;
        m_snap_coarse_out_radius  = m_snap_coarse_in_radius * 2.;
        m_snap_fine_in_radius     = m_grabber_connection_len * 0.85;
        m_snap_fine_out_radius    = m_grabber_connection_len * 1.15;

        // input params for cut with tongue and groove
        m_groove.depth = m_groove.depth_init = std::max(1.f , 0.5f * float(get_grabber_mean_size(m_bounding_box)));
        m_groove.width = m_groove.width_init = 4.0f * m_groove.depth;
        m_groove.flaps_angle = m_groove.flaps_angle_init = float(PI) / 3.f;
        m_groove.angle = m_groove.angle_init = 0.f;
        m_plane.reset();
        m_cone.reset();
        m_sphere.reset();
        m_cube.reset();
        m_grabber_connection.reset();
        m_circle.reset();
        m_scale.reset();
        m_snap_radii.reset();
        m_reference_radius.reset();

        on_unregister_raycasters_for_picking();

        clear_selection();
        if (CommonGizmosDataObjects::SelectionInfo* selection = m_c->selection_info();
            selection && selection->model_object())
            m_selected.resize(selection->model_object()->cut_connectors.size(), false);
    }
}

void GLGizmoCut3D::init_picking_models()
{
    if (!m_cone.model.is_initialized()) {
        indexed_triangle_set its = its_make_cone(1.0, 1.0, PI / 12.0);
        m_cone.model.init_from(its);
        m_cone.mesh_raycaster = std::make_unique<MeshRaycaster>(std::make_shared<const TriangleMesh>(std::move(its)));
    }
    if (!m_sphere.model.is_initialized()) {
        indexed_triangle_set its = its_make_sphere(1.0, PI / 12.0);
        m_sphere.model.init_from(its);
        m_sphere.mesh_raycaster = std::make_unique<MeshRaycaster>(std::make_shared<const TriangleMesh>(std::move(its)));
    }
    if (!m_cube.model.is_initialized()) {
        indexed_triangle_set its = its_make_cube(1., 1., 1.);
        m_cube.model.init_from(its);
        m_cube.mesh_raycaster = std::make_unique<MeshRaycaster>(std::make_shared<const TriangleMesh>(std::move(its)));
    }

    if (!m_plane.model.is_initialized() && !m_hide_cut_plane && !m_connectors_editing) {
        const double cp_width = 0.02 * get_grabber_mean_size(m_bounding_box);
        indexed_triangle_set its = m_mode == size_t(CutMode::cutTongueAndGroove) ? its_make_groove_plane() :
                                   its_make_frustum_dowel((double)m_cut_plane_radius_koef * m_radius, cp_width, m_cut_plane_as_circle ? 180 : 4);

        m_plane.model.init_from(its);
        m_plane.mesh_raycaster = std::make_unique<MeshRaycaster>(std::make_shared<const TriangleMesh>(std::move(its)));
    }

    if (m_shapes.empty())
        init_connector_shapes();
}

void GLGizmoCut3D::init_rendering_items()
{
    if (!m_grabber_connection.is_initialized())
        m_grabber_connection.init_from(its_make_line(Vec3f::Zero(), Vec3f::UnitZ()));
    if (!m_circle.is_initialized())
        init_from_circle(m_circle, m_grabber_radius);
    if (!m_scale.is_initialized())
        init_from_scale(m_scale, m_grabber_radius);
    if (!m_snap_radii.is_initialized())
        init_from_snap_radii(m_snap_radii, m_grabber_radius);
    if (!m_reference_radius.is_initialized()) {
        m_reference_radius.init_from(its_make_line(Vec3f::Zero(), m_grabber_connection_len * Vec3f::UnitX()));
        m_reference_radius.set_color(ColorRGBA::WHITE());
    }
    if (!m_angle_arc.is_initialized() || m_angle != 0.0)
        init_from_angle_arc(m_angle_arc, m_angle, m_grabber_connection_len);
}

void GLGizmoCut3D::render_clipper_cut()
{
    if (! m_connectors_editing)
        ::glDisable(GL_DEPTH_TEST);

    GLboolean cull_face = GL_FALSE;
    ::glGetBooleanv(GL_CULL_FACE, &cull_face);
    ::glDisable(GL_CULL_FACE);
    if(auto* oc=m_c->object_clipper())oc->render_cut(m_part_selection.get_ignored_contours_ptr());
    if (cull_face)
        ::glEnable(GL_CULL_FACE);

    if (! m_connectors_editing)
        ::glEnable(GL_DEPTH_TEST);
}

void GLGizmoCut3D::PartSelection::add_object(const ModelObject* object)
{
    m_model = Model();
    m_model.add_object(*object);

    const double sla_shift_z = wxGetApp().plater()->canvas3D()->get_selection().get_first_volume()->get_sla_shift_z();
    if (!is_approx(sla_shift_z, 0.)) {
        Vec3d inst_offset = model_object()->instances[m_instance_idx]->get_offset();
        inst_offset[Z] += sla_shift_z;
        model_object()->instances[m_instance_idx]->set_offset(inst_offset);
    }
}


GLGizmoCut3D::PartSelection::PartSelection(const ModelObject* mo, const Transform3d& cut_matrix, int instance_idx_in, const Vec3d& center, const Vec3d& normal, const CommonGizmosDataObjects::ObjectClipper& oc)
    : m_instance_idx(instance_idx_in)
{
    Cut cut(mo, instance_idx_in, cut_matrix);
    add_object(cut.perform_with_plane().front());

    const ModelVolumePtrs& volumes = model_object()->volumes;

    // split to parts
    for (int id = int(volumes.size())-1; id >= 0; id--)
        if (volumes[id]->is_splittable())
            volumes[id]->split(1, false); // No need to remap paint here, we do it later in perform_by_contour

    m_parts.clear();
    for (const ModelVolume* volume : volumes) {
        assert(volume != nullptr);
        m_parts.emplace_back(Part{GLModel(), MeshRaycaster(volume->mesh()), true, !volume->is_model_part()});
        m_parts.back().glmodel.set_color({ 0.f, 0.f, 1.f, 1.f });
        m_parts.back().glmodel.init_from(volume->mesh());

        // Now check whether this part is below or above the plane.
        Transform3d tr = (model_object()->instances[m_instance_idx]->get_matrix() * volume->get_matrix()).inverse();
        Vec3f pos = (tr * center).cast<float>();
        Vec3f norm = (tr.linear().inverse().transpose() * normal).cast<float>();
        for (const Vec3f& v : volume->mesh().its.vertices) {
            double p = (v - pos).dot(norm);
            if (std::abs(p) > EPSILON) {
                m_parts.back().selected = p > 0.;
                break;
            }
        }
    }

    // Now go through the contours and create a map from contours to parts.
    m_contour_points.clear();
    m_contour_to_parts.clear();
    m_debug_pts = std::vector<std::vector<Vec3d>>(m_parts.size(), std::vector<Vec3d>());
    if (std::vector<Vec3d> pts = oc.point_per_contour();! pts.empty()) {
        
        m_contour_to_parts.resize(pts.size());

        for (size_t pt_idx=0; pt_idx<pts.size(); ++pt_idx) {
            const Vec3d& pt = pts[pt_idx];
            const Vec3d dir = (center-pt).dot(normal) * normal;
            m_contour_points.emplace_back(dir + pt); // the result is in world coordinates.
            
            // Now, cast a ray from every contour point and see which volumes of the ones above
            // the plane are hit from the inside.
            for (size_t part_id=0; part_id<m_parts.size(); ++part_id) {
                const AABBMesh& aabb = m_parts[part_id].raycaster.get_aabb_mesh();
                const Transform3d& tr = (translation_transform(model_object()->instances[m_instance_idx]->get_offset()) * translation_transform(model_object()->volumes[part_id]->get_offset())).inverse();
                for (double d : {-1., 1.}) {
                    const Vec3d dir_mesh = d * tr.linear().inverse().transpose() * normal;
                    const Vec3d src = tr * (m_contour_points[pt_idx] + d*0.01 * normal);
                    AABBMesh::hit_result hit = aabb.query_ray_hit(src, dir_mesh);

                    m_debug_pts[part_id].emplace_back(src);

                    if (hit.is_inside()) {
                        // This part belongs to this point.
                        if (d == 1.)
                            m_contour_to_parts[pt_idx].first.emplace_back(part_id);
                        else
                            m_contour_to_parts[pt_idx].second.emplace_back(part_id);
                    }
                }
            }
        }

    }

    
    m_valid = true;
}

// In CutMode::cutTongueAndGroove we use PartSelection just for rendering
GLGizmoCut3D::PartSelection::PartSelection(const ModelObject* object, int instance_idx_in)
    : m_instance_idx (instance_idx_in)
{
    add_object(object);

    m_parts.clear();

    for (const ModelVolume* volume : object->volumes) {
        assert(volume != nullptr);
        m_parts.emplace_back(Part{ GLModel(), MeshRaycaster(volume->mesh()), true, !volume->is_model_part() });
        m_parts.back().glmodel.init_from(volume->mesh());

        // Now check whether this part is below or above the plane.
        m_parts.back().selected = volume->is_from_upper();
    }
    
    m_valid = true;
}

void GLGizmoCut3D::PartSelection::render(const Vec3d* normal, GLModel& sphere_model)
{
    if (! valid())
        return;

    const Camera&       camera          = wxGetApp().plater()->get_camera();

    if (GLShaderProgram* shader = wxGetApp().get_shader("gouraud_light")) {
        shader->start_using();
        shader->set_uniform("projection_matrix", camera.get_projection_matrix());
        shader->set_uniform("emission_factor", 0.f);

        // FIXME: Cache the transforms.

        const Vec3d         inst_offset     = model_object()->instances[m_instance_idx]->get_offset();
        const Transform3d   view_inst_matrix= camera.get_view_matrix() * translation_transform(inst_offset);

        const bool is_looking_forward = normal && camera.get_dir_forward().dot(*normal) < 0.05;

        for (size_t id=0; id<m_parts.size(); ++id) {
            if (!m_parts[id].is_modifier && normal && ((is_looking_forward && m_parts[id].selected) ||
                                                      (!is_looking_forward && !m_parts[id].selected)   ) )
                continue;
            shader->set_uniform("view_model_matrix", view_inst_matrix * model_object()->volumes[id]->get_matrix());
            if (m_parts[id].is_modifier) {
                glsafe(::glEnable(GL_BLEND));
                glsafe(::glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA));
            }
            m_parts[id].glmodel.set_color(m_parts[id].is_modifier ? MODIFIER_COLOR : (m_parts[id].selected ? upper_part_color() : lower_part_color()));
            m_parts[id].glmodel.render();
            if (m_parts[id].is_modifier)
                glsafe(::glDisable(GL_BLEND));
        }

        shader->stop_using();
    }



    // { // Debugging render:

    //     static int idx = -1;
    //     ImGui::Begin("DEBUG");
    //     for (int i=0; i<m_parts.size(); ++i)
    //         if (ImGui::Button(std::to_string(i).c_str()))
    //             idx = i;
    //     if (idx >= m_parts.size())
    //         idx = -1;
    //     ImGui::End();

    //     ::glDisable(GL_DEPTH_TEST);
    //     if (valid()) {
    //         for (size_t i=0; i<m_contour_points.size(); ++i) {
    //             const Vec3d& pt = m_contour_points[i];
    //             ColorRGBA col = ColorRGBA::GREEN();
            
    //             bool red = false;
    //             bool yellow = false;
    //             for (size_t j=0; j<m_contour_to_parts[i].first.size(); ++j) {
    //                 red |= m_parts[m_contour_to_parts[i].first[j]].selected;
    //                 yellow |= m_parts[m_contour_to_parts[i].second[j]].selected;
    //             }
    //             if (red)
    //                 col = ColorRGBA::RED();
    //             if (yellow)
    //                 col = ColorRGBA::YELLOW();
                    
    //             GLGizmoCut3D::render_model(sphere_model, col, camera.get_view_matrix() * translation_transform(pt));
    //         }
    //     }
        
    //     if (idx != -1) {
    //         render_model(m_parts[idx].glmodel, ColorRGBA::RED(), camera.get_view_matrix());
    //         for (const Vec3d& pt : m_debug_pts[idx]) {
    //             render_model(sphere_model, ColorRGBA::GREEN(), camera.get_view_matrix() * translation_transform(pt));
    //         }
    //     }
    //     ::glEnable(GL_DEPTH_TEST);
    // }
}


bool GLGizmoCut3D::PartSelection::is_one_object() const
{
    // In theory, the implementation could be just this:
    // return m_contour_to_parts.size() == m_ignored_contours.size();
    // However, this would require that the part-contour correspondence works
    // flawlessly. Because it is currently not always so for self-intersecting
    // objects, let's better check the parts itself:
    if (m_parts.size() < 2)
        return true;
    return std::all_of(m_parts.begin(), m_parts.end(), [this](const Part& part) {
        return part.is_modifier || part.selected == m_parts.front().selected;
    });
}

std::vector<Cut::Part> GLGizmoCut3D::PartSelection::get_cut_parts()
{
    std::vector<Cut::Part> parts;

    for (const auto& part : m_parts)
        parts.push_back({part.selected, part.is_modifier});

    return parts;
}


bool GLGizmoCut3D::PartSelection::toggle_selection(const Vec2d& mouse_pos)
{
    // FIXME: Cache the transforms.
    const Camera& camera     = wxGetApp().plater()->get_camera();
    const Vec3d&  camera_pos = camera.get_position();

    Vec3f pos;
    Vec3f normal;

    std::vector<std::pair<size_t, double>> hits_id_and_sqdist;

    for (size_t id=0; id<m_parts.size(); ++id) {
//        const Vec3d volume_offset = model_object()->volumes[id]->get_offset();
        Transform3d tr = translation_transform(model_object()->instances[m_instance_idx]->get_offset()) * translation_transform(model_object()->volumes[id]->get_offset());
        if (m_parts[id].raycaster.unproject_on_mesh(mouse_pos, tr, camera, pos, normal)) {
            hits_id_and_sqdist.emplace_back(id, (camera_pos - tr*(pos.cast<double>())).squaredNorm());
        }
    }
    if (! hits_id_and_sqdist.empty()) {
        size_t id = std::min_element(hits_id_and_sqdist.begin(), hits_id_and_sqdist.end(),
            [](const std::pair<size_t, double>& a, const std::pair<size_t, double>& b) { return a.second < b.second; })->first;
        m_parts[id].selected = ! m_parts[id].selected;

        // And now recalculate the contours which should be ignored.
        m_ignored_contours.clear();
        size_t cont_id = 0;
        for (const auto& [parts_above, parts_below] : m_contour_to_parts) {
            for (size_t upper : parts_above) {
                bool upper_sel = m_parts[upper].selected;
                if (std::find_if(parts_below.begin(), parts_below.end(), [this, &upper_sel](const size_t& i) { return m_parts[i].selected == upper_sel; }) != parts_below.end()) {
                    m_ignored_contours.emplace_back(cont_id);
                    break;
                }
            }
            ++cont_id;
        }
        return true;
    }
    return false;
}

void GLGizmoCut3D::PartSelection::turn_over_selection()
{
    for (Part& part : m_parts)
        part.selected = !part.selected;
}

namespace {
// The core profile has no attribute stack. In particular, glClear respects
// write masks, so leaving depth writes off preserves old views across frames.
void restore_cut_capability(GLenum cap, GLboolean enabled)
{
    if (enabled) glEnable(cap);
    else         glDisable(cap);
}

struct ScopedCutDepth
{
    const GLboolean enabled = glIsEnabled(GL_DEPTH_TEST);
    GLboolean write_mask;
    GLint func;

    ScopedCutDepth()
    {
        glGetBooleanv(GL_DEPTH_WRITEMASK, &write_mask);
        glGetIntegerv(GL_DEPTH_FUNC, &func);
    }

    ~ScopedCutDepth()
    {
        glDepthMask(write_mask);
        glDepthFunc(func);
        restore_cut_capability(GL_DEPTH_TEST, enabled);
    }
};

struct ScopedCutTint
{
    ScopedCutDepth depth;
    const GLboolean blend = glIsEnabled(GL_BLEND);
    const GLboolean stencil = glIsEnabled(GL_STENCIL_TEST);
    const GLboolean offset = glIsEnabled(GL_POLYGON_OFFSET_FILL);
    GLfloat factor, units;

    ScopedCutTint()
    {
        glGetFloatv(GL_POLYGON_OFFSET_FACTOR, &factor);
        glGetFloatv(GL_POLYGON_OFFSET_UNITS, &units);
    }

    ~ScopedCutTint()
    {
        glPolygonOffset(factor, units);
        restore_cut_capability(GL_POLYGON_OFFSET_FILL, offset);
        restore_cut_capability(GL_STENCIL_TEST, stencil);
        restore_cut_capability(GL_BLEND, blend);
    }
};

// Only the stencil path changes color writes, culling and both stencil faces.
struct ScopedCutStencil
{
    struct Face
    {
        GLint func, ref, value_mask, write_mask, fail, depth_fail, pass;

        explicit Face(bool back)
        {
            glGetIntegerv(back ? GL_STENCIL_BACK_FUNC : GL_STENCIL_FUNC, &func);
            glGetIntegerv(back ? GL_STENCIL_BACK_REF : GL_STENCIL_REF, &ref);
            glGetIntegerv(back ? GL_STENCIL_BACK_VALUE_MASK : GL_STENCIL_VALUE_MASK, &value_mask);
            glGetIntegerv(back ? GL_STENCIL_BACK_WRITEMASK : GL_STENCIL_WRITEMASK, &write_mask);
            glGetIntegerv(back ? GL_STENCIL_BACK_FAIL : GL_STENCIL_FAIL, &fail);
            glGetIntegerv(back ? GL_STENCIL_BACK_PASS_DEPTH_FAIL : GL_STENCIL_PASS_DEPTH_FAIL, &depth_fail);
            glGetIntegerv(back ? GL_STENCIL_BACK_PASS_DEPTH_PASS : GL_STENCIL_PASS_DEPTH_PASS, &pass);
        }

        void restore(GLenum face) const
        {
            glStencilMaskSeparate(face, write_mask);
            glStencilFuncSeparate(face, func, ref, value_mask);
            glStencilOpSeparate(face, fail, depth_fail, pass);
        }
    };

    const Face front{false}, back{true};
    const GLboolean cull = glIsEnabled(GL_CULL_FACE);
    GLboolean color_mask[4];
    GLint clear_value;

    ScopedCutStencil()
    {
        glGetBooleanv(GL_COLOR_WRITEMASK, color_mask);
        glGetIntegerv(GL_STENCIL_CLEAR_VALUE, &clear_value);
    }

    ~ScopedCutStencil()
    {
        front.restore(GL_FRONT);
        back.restore(GL_BACK);
        glClearStencil(clear_value);
        glColorMask(color_mask[0], color_mask[1], color_mask[2], color_mask[3]);
        restore_cut_capability(GL_CULL_FACE, cull);
    }
};
} // namespace

void GLGizmoCut3D::on_render()
{
    if(plusShape.mode){
        auto& sh=plusShape;

        sh.tintShown = false;
        if(sh.supportedShape() && !sh.cutView && !sh.addPin && sh.points.size()>=3){
            static thread_local PlusShapeCut::TintPreview tint;
            if (sh.updateTint(m_parent,tint)) {
                const auto view = wxGetApp().plater()->get_camera().get_view_matrix();
                const ScopedCutTint tint_state;
                glEnable(GL_DEPTH_TEST);
                glDepthFunc(GL_LEQUAL);
                glDepthMask(GL_TRUE);
                glDisable(GL_BLEND);
                glDisable(GL_STENCIL_TEST);
                glEnable(GL_POLYGON_OFFSET_FILL);
                glPolygonOffset(tint.stencil ? -.02f : -2.f, tint.stencil ? -8.f : -2.f);
                if (tint.stencil) {
                    const ScopedCutStencil stencil_state;
                    const Transform3d pose = view * tint.pose;
                    glDisable(GL_CULL_FACE);
                    render_model(*tint.source,upper_part_color(),pose);

                    // Each visible point is inside the cutter if an odd number of
                    // cutter walls lie behind it. Leave both selection bits intact.
                    constexpr GLuint inside = 0x01;
                    glDisable(GL_POLYGON_OFFSET_FILL);
                    glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);
                    glDepthMask(GL_FALSE);
                    glEnable(GL_STENCIL_TEST);
                    glStencilMask(inside);
                    glClearStencil(0);
                    glClear(GL_STENCIL_BUFFER_BIT);
                    glStencilFunc(GL_ALWAYS,0,inside);
                    glStencilOp(GL_KEEP,GL_INVERT,GL_KEEP);
                    render_model(*tint.cutter,lower_part_color(),pose);

                    glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
                    glEnable(GL_POLYGON_OFFSET_FILL);
                    glStencilFunc(GL_EQUAL,inside,inside);
                    glStencilOp(GL_KEEP,GL_KEEP,GL_KEEP);
                    render_model(*tint.source,lower_part_color(),pose);
                    glClear(GL_STENCIL_BUFFER_BIT);
                } else {
                    render_model(*tint.parts[0],upper_part_color(),view);
                    render_model(*tint.parts[1],lower_part_color(),view);
                }
                sh.tintShown = true;
            }
        }
        if(sh.mode>=7 && sh.patchModel && !sh.cutView){
            glEnable(GL_DEPTH_TEST);glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(-2,-2);
            render_model(*sh.patchModel,ColorRGBA(1.f,.38f,.06f,1.f),wxGetApp().plater()->get_camera().get_view_matrix()*sh.pathMatrix);
            glDisable(GL_POLYGON_OFFSET_FILL);
        }
        if(sh.addPin && sh.cutView){
            auto& cam=wxGetApp().plater()->get_camera();
            auto view=cam.get_view_matrix();
            auto direction=cam.get_dir_forward();
            if((direction-sh.lastView).norm()>.001){
                Vec3d ref=sh.selectedPin>=0?sh.axes[sh.pins[sh.selectedPin].edge]:sh.reference;
                double facing=direction.dot(ref);
                if(std::abs(facing)>.1)sh.visibleSide=facing<0?1:0;
                sh.lastView=direction;
            }
            int side=sh.visibleSide;
            glEnable(GL_DEPTH_TEST);
            if(sh.bodies[side])render_model(*sh.bodies[side],side?lower_part_color():upper_part_color(),view);
            render_model(*sh.cuts[side],ColorRGBA(.40f,.40f,.40f,1.f),view);
            if(sh.outlines[side]){
                GLint depth;glGetIntegerv(GL_DEPTH_FUNC,&depth);
                glDepthFunc(GL_LEQUAL);
                render_line(*sh.outlines[side],ColorRGBA::WHITE(),view,.25f);
                glDepthFunc(depth);
            }
            for(int i=0;i<int(sh.pins.size());++i){
                auto& pin=sh.pins[i];Vec3d axis=sh.axes[pin.edge]*(side?1.:-1.);
                bool socket=pin.type==CutConnectorType::Dowel || int(pin.plugInside)!=side;
                auto pose=sh.connectorPose(pin,axis,sh.pinPoint(pin),.02);
                GLModel model;
                if(socket)model.init_from(make_cylinder(pin.diameter*.5+pin.clearance,.075,2.*PI/sh.sides(pin.shape)));
                else model.init_from(sh.connectorSolid(pin,pin.diameter*.5,pin.depth+.02));
                const bool dowel=pin.type==CutConnectorType::Dowel;
                const auto& paint=i==sh.selectedPin
                    ? (dowel?SELECTED_DOWEL_COLOR:SELECTED_PLAG_COLOR)
                    : (dowel?DOWEL_COLOR:PLAG_COLOR);
                render_model(model,paint,view*pose);
            }
        }
        return;
    }
    if (m_state == On) {
        // This gizmo is showing the object elevated. Tell the common
        // SelectionInfo object to lie about the actual shift.
        //m_c->selection_info()->set_use_shift(true);
    }

    // check objects visibility
    toggle_model_objects_visibility();

    // ORCA: the color set can change while the gizmo is open
    apply_color_clip_plane_colors();

    update_clipper();

    init_picking_models();

    init_rendering_items();

    render_connectors();

    if (!m_connectors_editing)
        m_part_selection.render(nullptr, m_sphere.model);
    else
        m_part_selection.render(&m_cut_normal, m_sphere.model);

    render_clipper_cut();

    if (!m_hide_cut_plane && !m_connectors_editing) {
        render_cut_plane();
        render_cut_plane_grabbers();
    }

    plusShape.breakaway_ready = false;
    if (plusShape.breakaway.enabled && CutMode(m_mode) == CutMode::cutPlanar && !m_connectors_editing &&
        !m_part_selection.valid() && m_c->selection_info()) {
        const auto *object = m_c->selection_info()->model_object();
        const int instance = m_parent.get_selection().get_instance_idx();
        if (plusShape.accepts_breakaway(object, m_rotation_m) && instance >= 0 && size_t(instance) < object->instances.size()) {
            // The plane runs through the uncut model. Like the contour overlay,
            // draw the contacts through the upper half without touching depth.
            const ScopedCutDepth depth_state;
            glDisable(GL_DEPTH_TEST);
            glDepthMask(GL_FALSE);
            plusShape.breakaway_ready = PlusBreakawayUI::preview(*object, instance, m_plane_center.z(), plusShape.breakaway);
        }
    }

    render_cut_line();

    m_selection_rectangle.render(m_parent);
}

void GLGizmoCut3D::render_debug_input_window(float x)
{
    return;
    m_imgui->begin(wxString("DEBUG"));

    m_imgui->end();
/*
    static bool  hide_clipped  = false;
    static bool  fill_cut      = false;
    static float contour_width = 0.4f;

    m_imgui->checkbox(_L("Hide cut plane and grabbers"), m_hide_cut_plane);
    if (m_imgui->checkbox("hide_clipped", hide_clipped) && !hide_clipped)
        m_clp_normal = m_c->object_clipper()->get_clipping_plane()->get_normal();
    m_imgui->checkbox("fill_cut", fill_cut);
    m_imgui->slider_float("contour_width", &contour_width, 0.f, 3.f);
    if (auto oc = m_c->object_clipper())
        oc->set_behavior(hide_clipped || m_connectors_editing, fill_cut || m_connectors_editing, double(contour_width));
*/
    ImGui::PushItemWidth(0.5f * m_label_width);
    if (auto oc = m_c->object_clipper(); oc && m_imgui->slider_float("contour_width", &m_contour_width, 0.f, 3.f))
        oc->set_behavior(m_connectors_editing, m_connectors_editing, double(m_contour_width));

    ImGui::Separator();

    if (m_imgui->checkbox(("Render cut plane as disc"), m_cut_plane_as_circle))
        m_plane.reset();

    ImGui::PushItemWidth(0.5f * m_label_width);
    if (m_imgui->slider_float("cut_plane_radius_koef", &m_cut_plane_radius_koef, 1.f, 2.f))
        m_plane.reset();

    m_imgui->end();
}

void GLGizmoCut3D::unselect_all_connectors()
{
    std::fill(m_selected.begin(), m_selected.end(), false);
    m_selected_count = 0;
    validate_connector_settings();
}

void GLGizmoCut3D::select_all_connectors()
{
    std::fill(m_selected.begin(), m_selected.end(), true);
    m_selected_count = int(m_selected.size());
}

void GLGizmoCut3D::apply_selected_connectors(std::function<void(size_t idx)> apply_fn)
{
    if(plusShape.addPin)return;
    for (size_t idx = 0; idx < m_selected.size(); idx++)
        if (m_selected[idx])
            apply_fn(idx);
    check_and_update_connectors_state();
    update_raycasters_for_picking_transform();
}

static void cuttingSurfaceSettings(PlusShapeCut::Pin& picked49)
{
        // A full-face connector cannot grow beyond the part. Adjust the usual
        // 1 mm rim and pass the resulting physical inset to both mating tools.
        constexpr float default_rim=1.f;
        float offset=picked49.inset-default_rim;
        if(plusToolSlider("Edge offset",&offset,picked49.clearance+.05f-default_rim,20.f-default_rim,"%.2f mm",ImGuiSliderFlags_AlwaysClamp))
            picked49.inset=default_rim+offset;
        if(ImGui::IsItemHovered())ImGui::SetTooltip("Adjust the 1 mm rim. Negative widens the connector. Positive narrows it.\nThe rim must allow for tolerance plus 0.05 mm.");
        if(!picked49.thinWalls)plusToolSlider("Top inset",&picked49.loft,0.f,8.f,"%.2f mm",ImGuiSliderFlags_AlwaysClamp);
        plusToolSlider("Height",&picked49.depth,.2f,20.f,"%.2f mm",ImGuiSliderFlags_AlwaysClamp);
        plusToolSlider("Tolerance",&picked49.clearance,0.f,.8f,"%.2f mm",ImGuiSliderFlags_AlwaysClamp);
        plusToolSlider("Depth gap",&picked49.depthGap,0.f,.8f,"%.2f mm",ImGuiSliderFlags_AlwaysClamp);
        picked49.inset=std::max(picked49.inset,picked49.clearance+.05f);
        ImGui::TextDisabled("Rim %.2f mm (min %.2f mm)",picked49.inset,picked49.clearance+.05f);
        ImGui::TextDisabled(picked49.thinWalls?"Hollow walls from 2 mm. Rim = outer lip.":"Entire cut surface. No marker needed.");
}

void GLGizmoCut3D::render_connectors_input_window(CutConnectors &connectors, float x, float y, float bottom_limit)
{
    // Connectors section
        
    float f_scale = m_parent.get_gizmos_manager().get_layout_scale();
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(6.0f, 4.0f * f_scale));
    
    ImGui::Separator();

    // WIP : Auto : Need to implement
    // m_imgui->text(_L("Mode"));
    // render_connect_mode_radio_button(CutConnectorMode::Auto);
    // render_connect_mode_radio_button(CutConnectorMode::Manual);

    ImGui::AlignTextToFramePadding();
    m_imgui->text_colored(ImGuiWrapper::COL_ORANGE_LIGHT, m_labels_map["Connectors"]);

    if(plusShape.addPin){
        auto& sh=plusShape;
        if(sh.mode<7){
        ImGui::SameLine();
        if(render_reset_button("shapeConnectors",_u8L("Remove connectors"))){sh.options.areaFace=false;sh.areaEnabled=false;sh.pins.clear();sh.selectedPin=-1;sh.movingPin=false;}
        ImGui::SameLine();
        if(ImGui::Button("Flip cut plane")){
            sh.visibleSide=1-sh.visibleSide;
            sh.options.plugInside=!sh.options.plugInside;
            for(auto& pin:sh.pins)pin.plugInside=!pin.plugInside;
        }
        }
        auto& q=sh.selectedPin>=0?sh.pins[sh.selectedPin]:sh.options;
        m_connector_type=q.type;m_connector_style=q.style;m_connector_shape_id=q.shape;
        m_connector_depth_ratio=q.depth;m_connector_depth_ratio_tolerance=q.depthGap;
        m_connector_size=q.diameter;m_connector_size_tolerance=2.f*q.clearance;
        m_connector_angle=q.angle;m_snap_bulge_proportion=q.bulge;m_snap_space_proportion=q.space;
    }else{
    m_imgui->disabled_begin(connectors.empty());
    ImGui::SameLine(m_label_width);
    const std::string act_name = _u8L("Remove connectors");
    if (render_reset_button("connectors", act_name)) {
        Plater::TakeSnapshot snapshot(wxGetApp().plater(), act_name, UndoRedo::SnapshotType::GizmoAction);
        reset_connectors();
    }
    m_imgui->disabled_end();

    render_flip_plane_button(m_connectors_editing && connectors.empty());

    }
    m_imgui->text(m_labels_map["Type"]);
    auto& sh49=plusShape;
    if(!sh49.addPin)sh49.planePins.resize(connectors.size());
    auto& picked49=sh49.addPin&&sh49.selectedPin>=0?sh49.pins[sh49.selectedPin]:sh49.options;
    if(!sh49.addPin)for(size_t n=0;n<m_selected.size()&&n<sh49.planePins.size();++n)if(m_selected[n]){picked49=sh49.planePins[n];break;}
    if(m_connector_type!=CutConnectorType::Plug){picked49.areaFace=picked49.pyramid=picked49.threaded=false;picked49.custom.reset();}
    int choice49=picked49.areaFace?(picked49.thinWalls?7:6):picked49.custom?4:picked49.threaded?3:m_connector_type==CutConnectorType::Plug?0:m_connector_type==CutConnectorType::Dowel?1:m_connector_type==CutConnectorType::Snap?2:-1;
    int requested49=-1;
    const bool allowThread=sh49.mode?sh49.allowThread():CutMode(m_mode)==CutMode::cutPlanar;
    const char* labels49[]={"Plug","Dowel","Snap","Thread","STL",nullptr,"Surface","Thin Walls"};
    ImGui::SameLine(m_label_width);
    ImGuiWrapper::push_combo_style(m_parent.get_scale());
    ImGui::SetNextItemWidth(m_control_width);
    if(ImGui::BBLBeginCombo("##connectorType",sh49.selectAsset?labels49[4]:choice49<0?"":labels49[choice49],0)){
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered,ImVec4(1.f,.55f,.31f,.43f));
        for(int k:{0,1,2,3,4,6}){
            const bool disabled=(k==3&&!allowThread)||(k==7&&(sh49.addPin||!allowThread))||(k>=6&&(sh49.addPin?!sh49.pins.empty():!connectors.empty()));
            m_imgui->disabled_begin(disabled);
            if(ImGui::Selectable(labels49[k],(sh49.selectAsset?4:choice49)==k)&&!disabled) requested49=k;
            m_imgui->record_named_item(labels49[k],"option");
            m_imgui->disabled_end();
            if(disabled&&ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ImGui::SetTooltip(k==7?"Planar cut through hollow walls, without pins.":k==6?"Remove individual pins first.":sh49.mode==2?"Thread is unavailable for Ellipse.":"Thread needs a flat cut surface.");
        }
        ImGui::PopStyleColor();
        ImGui::EndCombo();
    }
    ImGuiWrapper::pop_combo_style();
    if(requested49>=0)sh49.selectAsset=requested49==4;
    if(requested49==4)requested49=-1;
    if(sh49.selectAsset || (choice49==4 && requested49<0)){
        ImGui::SameLine();
        auto asset=PlusSvgLibrary::choose(PlusSvgLibrary::Filter::Connector);
        if(!asset.empty())sh49.chooseSTL(asset);
    }
    if(sh49.imported){requested49=4;sh49.selectAsset=false;}
    else if(sh49.selectAsset && choice49!=4){
        ImGui::TextDisabled("Choose a closed STL model.");
        render_tooltip_button(x,y);ImGui::SameLine();
        if(ImGui::Button("Reset")){sh49.importedName.clear();sh49.selectAsset=false;sh49.imported.reset();}
        ImGui::SameLine();GLGizmoUtils::begin_right_aligned_buttons({_L("Confirm connectors"),_L("Cancel")});m_imgui->disabled_begin(true);GLGizmoUtils::push_orca_button_style();
        m_imgui->button(_L("Confirm connectors"));GLGizmoUtils::pop_orca_button_style();m_imgui->disabled_end();
        ImGui::SameLine();if(ImGui::Button("Cancel"))sh49.selectAsset=false;
        ImGui::PopStyleVar();
        return;
    }
    bool type_changed=requested49>=0;
    if(type_changed){
        choice49=requested49;
        m_connector_type=choice49==1?CutConnectorType::Dowel:choice49==2?CutConnectorType::Snap:CutConnectorType::Plug;
        picked49.type=m_connector_type;picked49.threaded=choice49==3;picked49.pyramid=false;picked49.areaFace=choice49>=6;picked49.thinWalls=choice49==7;
        picked49.custom=std::move(sh49.imported);picked49.sourceName=sh49.importedName;
        if(choice49>=3){
            m_connector_shape_id=int(CutConnectorShape::Circle);m_connector_style=int(CutConnectorStyle::Prism);
            m_connector_size=std::max(6.f,m_connector_size);m_connector_depth_ratio=std::max(5.f,m_connector_depth_ratio);
            m_connector_size_tolerance=std::max(.3f,m_connector_size_tolerance);
        }
        apply_selected_connectors([&](size_t idx){
            auto& pin=connectors[idx];pin.attribs.type=CutConnectorType(m_connector_type);
            if(choice49>=3){
                pin.attribs.shape=CutConnectorShape::Circle;pin.attribs.style=CutConnectorStyle::Prism;
                pin.height=m_connector_depth_ratio;pin.radius=m_connector_size*.5f;pin.radius_tolerance=m_connector_size_tolerance*.5f;
            }
        });
    }
    if(choice49==4){
        ImGui::TextWrapped("%s",picked49.sourceName.c_str());
        ImGui::TextDisabled("Z axis / Size = bounding diameter");
        GLGizmoUtils::push_orca_button_style();
        if(m_imgui->button(_L("Place"))){
            sh49.options=picked49;sh49.selectedPin=-1;sh49.movingPin=false;
            if(!sh49.addPin)unselect_all_connectors();
        }
        GLGizmoUtils::pop_orca_button_style();
    }
    if(type_changed&&choice49>=6){
        picked49.inset=1.f;picked49.loft=choice49==7?0.f:.35f;
        picked49.depth=1.5f;picked49.clearance=.15f;picked49.depthGap=.1f;
    }
    if(choice49>=6){
        cuttingSurfaceSettings(picked49);

        if(sh49.mode<7){
            render_tooltip_button(x,y);ImGui::SameLine();
            if(ImGui::Button("Reset")){
                picked49.inset=1.f;picked49.loft=choice49==7?0.f:.35f;picked49.depth=1.5f;
                picked49.clearance=.15f;picked49.depthGap=.1f;picked49.plugInside=true;
            }
            ImGui::SameLine();GLGizmoUtils::begin_right_aligned_buttons({_L("Confirm"),_L("Cancel")});GLGizmoUtils::push_orca_button_style();
            bool confirm=m_imgui->button(_L("Confirm"));GLGizmoUtils::pop_orca_button_style();
            if(confirm){
                if(!sh49.addPin)m_connector_mode=CutConnectorMode::Manual;
                sh49.areaEnabled=true;
                if(sh49.addPin)sh49.addPin=false;
                else set_connectors_editing(false);
            }
            ImGui::SameLine();
            if(ImGui::Button("Cancel")){
                sh49.options.areaFace=sh49.areaEnabled;
                if(sh49.addPin)sh49.addPin=false;
                else set_connectors_editing(false);
            }
        }

        ImGui::PopStyleVar(1);return;
    }
    if(choice49==3){
        PlusThreads::Profile profile{picked49.pitch,picked49.threadDepth,picked49.crest,picked49.chamfer,
            float(m_connector_size_tolerance*.5),picked49.phaseDegrees,picked49.alignThread};
        if(PlusThreads::profiles(profile)){
            picked49.pitch=profile.pitch;picked49.threadDepth=profile.depth;picked49.crest=profile.crest;
            picked49.chamfer=profile.chamfer;picked49.phaseDegrees=profile.trim;picked49.alignThread=profile.align;
            m_connector_size_tolerance=2.f*profile.tolerance;
            apply_selected_connectors([&](size_t idx){connectors[idx].radius_tolerance=profile.tolerance;});
        }
        plusToolSlider("Pitch",&picked49.pitch,.6f,25.f,"%.2f mm");
        plusToolSlider("Thread depth",&picked49.threadDepth,.1f,7.5f,"%.2f mm");
        plusToolSlider("Crest width",&picked49.crest,.1f,.5f,"%.2f pitch");
        plusToolSlider("Chamfer",&picked49.chamfer,0.f,10.f,"%.2f mm");
        float radial=std::max(0.f,m_connector_size_tolerance*.5f);
        if(plusToolSlider("Tolerance",&radial,0.f,.8f,"%.2f mm",ImGuiSliderFlags_AlwaysClamp)){
            m_connector_size_tolerance=2.f*radial;
            apply_selected_connectors([&](size_t idx){connectors[idx].radius_tolerance=radial;});
        }
        m_imgui->bbl_checkbox(_L("Align when tight"),picked49.alignThread);
        plusToolSlider("Angle trim",&picked49.phaseDegrees,-180.f,180.f,"%.1f deg",ImGuiSliderFlags_AlwaysClamp);
        if(radial>=picked49.threadDepth)ImGui::TextWrapped("Reduce tolerance below thread depth.");
        else ImGui::TextDisabled("Positive trim stops rotation earlier.");
    }
    if(choice49<3){

    m_imgui->disabled_begin(m_connector_type != CutConnectorType::Plug);
        if (type_changed && m_connector_type == CutConnectorType::Dowel) {
            m_connector_style = int(CutConnectorStyle::Prism);
            apply_selected_connectors([this, &connectors](size_t idx) { connectors[idx].attribs.style = CutConnectorStyle(m_connector_style); });
        }
        if (render_combo(m_labels_map["Style"], m_connector_styles, m_connector_style, m_label_width, m_editing_window_width))
            apply_selected_connectors([this, &connectors](size_t idx) { connectors[idx].attribs.style = CutConnectorStyle(m_connector_style); });
    m_imgui->disabled_end();

    m_imgui->disabled_begin(m_connector_type == CutConnectorType::Snap);
        if (type_changed && m_connector_type == CutConnectorType::Snap) {
            m_connector_shape_id = int(CutConnectorShape::Circle);
            apply_selected_connectors([this, &connectors](size_t idx) { connectors[idx].attribs.shape = CutConnectorShape(m_connector_shape_id); });
        }
        auto shapes=m_connector_shapes;
        int pyramid=int(shapes.size());
        if(m_connector_type==CutConnectorType::Plug)shapes.push_back("Flat Pyramid");
        int selected=picked49.pyramid?pyramid:m_connector_shape_id;
        if(render_combo(m_labels_map["Shape"],shapes,selected,m_label_width,m_editing_window_width)){
            picked49.pyramid=selected==pyramid;
            m_connector_shape_id=picked49.pyramid?int(CutConnectorShape::Square):selected;
            apply_selected_connectors([this,&connectors](size_t idx){connectors[idx].attribs.shape=CutConnectorShape(m_connector_shape_id);});
        }
    m_imgui->disabled_end();
    }

    if(picked49.pyramid){
        if(plusToolSlider("Pyramid depth",&m_connector_depth_ratio,.2f,50.f,"%.2f mm",ImGuiSliderFlags_AlwaysClamp))
            apply_selected_connectors([this,&connectors](size_t i){connectors[i].height=m_connector_depth_ratio;});
        const float maxSlope=float(std::atan2(.33*std::max(.1f,m_connector_size),std::max(.1f,m_connector_depth_ratio))*180./PI);
        picked49.pyramidAngle=std::min(picked49.pyramidAngle,maxSlope);
        plusToolSlider("Taper angle",&picked49.pyramidAngle,0.f,maxSlope,"%.1f deg",ImGuiSliderFlags_AlwaysClamp);
        if(ImGui::IsItemHovered())ImGui::SetTooltip("Side angle from vertical. Maximum depends on depth and width.");
    }
    const float depth_min_value = m_connector_type == CutConnectorType::Snap ? m_connector_size : -0.1f;
    if (!picked49.pyramid && render_slider_two_input(m_labels_map["Depth"], m_connector_depth_ratio, m_connector_depth_ratio_tolerance, depth_min_value))
        apply_selected_connectors([this, &connectors](size_t idx) {
            if (m_connector_depth_ratio > 0)
                connectors[idx].height           = m_connector_depth_ratio;
            if (m_connector_depth_ratio_tolerance >= 0)
                connectors[idx].height_tolerance = m_connector_depth_ratio_tolerance;
        });

    if (choice49==3 ? plusToolSlider("Diameter",&m_connector_size,.2f,150.f,"%.2f mm",ImGuiSliderFlags_AlwaysClamp) :
        render_slider_two_input(m_labels_map["Size"], m_connector_size, m_connector_size_tolerance))
        apply_selected_connectors([this, &connectors](size_t idx) {
            if (m_connector_size > 0)
                connectors[idx].radius           = 0.5f * m_connector_size;
            if (m_connector_size_tolerance >= 0)
                connectors[idx].radius_tolerance = 0.5f * m_connector_size_tolerance;
        });

    if (render_angle_input(m_labels_map["Rotation"], m_connector_angle, 0.f, 0.f, 180.f))
        apply_selected_connectors([this, &connectors](size_t idx) {
            connectors[idx].z_angle = m_connector_angle;
        });

    if (m_connector_type == CutConnectorType::Snap) {
        render_snap_specific_input(_u8L("Bulge"), _L("Bulge proportion related to radius"), m_snap_bulge_proportion, 0.15f, 5.f, 100.f * m_snap_space_proportion);
        render_snap_specific_input(_u8L("Space"), _L("Space proportion related to radius"), m_snap_space_proportion, 0.3f, 10.f, 50.f);
    }

    ImGui::Separator();
    if(!sh49.addPin && CutMode(m_mode)==CutMode::cutPlanar && ImGui::Button("Center on face")){
        const auto* obj=m_c->selection_info()->model_object();
        try{
            if(!obj || obj->volumes.size()!=1)throw std::runtime_error("Select a single solid.");
            auto mesh=obj->volumes[0]->mesh();
            const auto pose=get_cut_matrix(m_parent.get_selection());
            mesh.transform(pose.inverse()*obj->instances.at(m_c->selection_info()->get_active_instance())->get_transformation().get_matrix_no_offset()*obj->volumes[0]->get_matrix(),true);
            const auto sections=slice_mesh_ex(mesh.its,std::vector<float>{0.f});
            auto& faces=sections.at(0);
            if(faces.empty())throw std::runtime_error("No cut face.");
            const auto& face=*std::max_element(faces.begin(),faces.end(),[](auto& a,auto& b){return a.area()<b.area();});
            Point center=face.contour.centroid();
            if(!face.contains(center))throw std::runtime_error("Center outside cut.");
            Vec3d pos=pose*Vec3d(unscale<double>(center.x()),unscale<double>(center.y()),0.);
            Plater::TakeSnapshot snapshot(wxGetApp().plater(),"Center connector",UndoRedo::SnapshotType::GizmoAction);
            unselect_all_connectors();
            connectors.emplace_back(pos,m_rotation_m,m_connector_size*.5f,m_connector_depth_ratio,m_connector_size_tolerance*.5f,m_connector_depth_ratio_tolerance,m_connector_angle,
                CutConnectorAttributes(CutConnectorType(m_connector_type),CutConnectorStyle(m_connector_style),CutConnectorShape(m_connector_shape_id)));
            sh49.planePins.resize(connectors.size()-1);sh49.planePins.push_back(picked49);
            m_selected.push_back(true);m_selected_count=1;
            update_raycasters_for_picking();m_parent.set_as_dirty();check_and_update_connectors_state();
        }catch(const std::exception&){Slic3r::GUI::plusNotice("No usable face center. Select a single solid and check the cut plane.");}
        ImGui::PopStyleVar(1);return;
    }
    if(!sh49.addPin){
        picked49.type=m_connector_type;picked49.diameter=m_connector_size;picked49.depth=m_connector_depth_ratio;
        for(size_t n=0;n<m_selected.size()&&n<sh49.planePins.size();++n)if(m_selected[n])sh49.planePins[n]=picked49;
    }

    if(plusShape.addPin){
        auto& sh=plusShape;
        auto& q=sh.selectedPin>=0?sh.pins[sh.selectedPin]:sh.options;
        q.type=m_connector_type;q.style=m_connector_style;q.shape=m_connector_shape_id;
        q.diameter=std::max(.1f,m_connector_size);q.clearance=std::max(0.f,m_connector_size_tolerance*.5f);
        q.depth=std::max(.1f,m_connector_depth_ratio);q.depthGap=std::max(0.f,m_connector_depth_ratio_tolerance);
        q.angle=m_connector_angle;q.space=m_snap_space_proportion;q.bulge=m_snap_bulge_proportion;

        if(sh.mode>=7){ImGui::TextDisabled("One centered connector per insert.");ImGui::PopStyleVar(1);return;}
        sh.options=q;
        if(sh.selectedPin>=0 && ImGui::Button("Delete selected")){
            sh.pins.erase(sh.pins.begin()+sh.selectedPin);sh.selectedPin=-1;sh.movingPin=false;
        }
        if(sh.ringAxis<0 && ImGui::CollapsingHeader("Cut surface map"))sh.connectorMenu(m_parent);
        ImGui::Separator();
        render_tooltip_button(x,y);ImGui::SameLine();
        if(ImGui::Button("Reset")){sh.pins.clear();sh.selectedPin=-1;sh.movingPin=false;}
        ImGui::SameLine();GLGizmoUtils::begin_right_aligned_buttons({_L("Confirm connectors"),_L("Cancel")});GLGizmoUtils::push_orca_button_style();
        if(m_imgui->button(_L("Confirm connectors"))){sh.areaEnabled=false;sh.addPin=false;}
        GLGizmoUtils::pop_orca_button_style();ImGui::SameLine();
        if(m_imgui->button(_L("Cancel"))){sh.pins=sh.savedPins;sh.selectedPin=-1;sh.addPin=false;}
        ImGui::PopStyleVar(1);return;
    }

    render_tooltip_button(x, y);

    ImGui::SameLine();
    if(ImGui::Button("Reset")){reset_connectors();sh49.selectAsset=false;}
    ImGui::SameLine();
    GLGizmoUtils::begin_right_aligned_buttons({_L("Confirm connectors"),_L("Cancel")});GLGizmoUtils::push_orca_button_style();
    if (m_imgui->button(_L("Confirm connectors"))) {
        plusShape.areaEnabled=false;
        unselect_all_connectors();
        set_connectors_editing(false);
    }
    GLGizmoUtils::pop_orca_button_style();

    ImGui::SameLine();
    if (m_imgui->button(_L("Cancel"))) {
        reset_connectors();
        set_connectors_editing(false);
    }

    ImGui::PopStyleVar(1); // ImGuiStyleVar_FramePadding
}

void GLGizmoCut3D::render_build_size()
{
    double   koef     = m_imperial_units ? GizmoObjectManipulation::mm_to_in : 1.0;
    wxString unit_str = m_imperial_units ? _L_CONTEXT("in", "inches") : _L("mm");
    Vec3d    tbb_sz   = m_transformed_bounding_box.size() * koef; // ORCA 

    ImGui::AlignTextToFramePadding();
    m_imgui->text(_L("Size"));
    ImGui::SameLine(m_label_width);
    ImGui::Text("%.2f x %.2f x %.2f %s", tbb_sz.x(), tbb_sz.y(), tbb_sz.z(), unit_str.ToUTF8().data()); // ORCA use regular text color and simplify format
}

void GLGizmoCut3D::reset_cut_plane()
{
    m_angle_arc.reset();
    m_transformed_bounding_box = transformed_bounding_box(m_bb_center);
    set_center(m_bb_center);
    m_start_dragging_m = m_rotation_m = Transform3d::Identity();
    m_ar_plane_center  = m_plane_center;

    reset_cut_by_contours();
    m_parent.request_extra_frame();
}

void GLGizmoCut3D::invalidate_cut_plane()
{
    m_rotation_m    = Transform3d::Identity();
    m_plane_center  = Vec3d::Zero();
    m_min_pos       = Vec3d::Zero();
    m_max_pos       = Vec3d::Zero();
    m_bb_center     = Vec3d::Zero();
    m_center_offset = Vec3d::Zero();
}

void GLGizmoCut3D::set_connectors_editing(bool connectors_editing)
{
    if (m_connectors_editing == connectors_editing)
        return;

    m_connectors_editing = connectors_editing;
    update_raycasters_for_picking();

    if(auto* oc=m_c->object_clipper())oc->set_behavior(m_connectors_editing, m_connectors_editing, double(m_contour_width));

    m_parent.request_extra_frame();
}

void GLGizmoCut3D::flip_cut_plane()
{
    m_rotation_m = m_rotation_m * rotation_transform(PI * Vec3d::UnitX());
    m_transformed_bounding_box = transformed_bounding_box(m_plane_center, m_rotation_m);

    Plater::TakeSnapshot snapshot(wxGetApp().plater(), _u8L("Flip cut plane"), UndoRedo::SnapshotType::GizmoAction);
    m_start_dragging_m = m_rotation_m;

    update_clipper();
    m_part_selection.turn_over_selection();

    if (CutMode(m_mode) == CutMode::cutTongueAndGroove)
        reset_cut_by_contours();
}

void GLGizmoCut3D::reset_cut_by_contours()
{
    m_part_selection = PartSelection();

    if (CutMode(m_mode) == CutMode::cutTongueAndGroove) {
        if (m_dragging || m_groove_editing || !has_valid_groove())
            return;
        process_contours();
    }
    else
        toggle_model_objects_visibility();
}

void GLGizmoCut3D::process_contours()
{
    if(plusShape.mode || !m_c->object_clipper())return;
    const Selection& selection = m_parent.get_selection();
    const ModelObjectPtrs& model_objects = selection.get_model()->objects;

    const int instance_idx = selection.get_instance_idx();
    if (instance_idx < 0)
        return;
    const int object_idx = selection.get_object_idx();

    wxBusyCursor wait;

    if (CutMode(m_mode) == CutMode::cutTongueAndGroove) {
        if (has_valid_groove()) {
            Cut cut(model_objects[object_idx], instance_idx, get_cut_matrix(selection));
            const ModelObjectPtrs& new_objects = cut.perform_with_groove(m_groove, m_rotation_m, m_groove_count, m_groove_gap, m_radius,  true);
            if (!new_objects.empty())
                m_part_selection = PartSelection(new_objects.front(), instance_idx);
        }
    }
    else {
        reset_cut_by_contours();
        m_part_selection = PartSelection(model_objects[object_idx], get_cut_matrix(selection), instance_idx, m_plane_center, m_cut_normal, *m_c->object_clipper());
    }

    toggle_model_objects_visibility();
}

void GLGizmoCut3D::render_flip_plane_button(bool disable_pred /*=false*/)
{
    ImGui::SameLine();

    if (m_hover_id == CutPlane)
        ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetColorU32(ImGuiCol_ButtonHovered));

    m_imgui->disabled_begin(disable_pred);
        if (m_imgui->button(_L("Flip cut plane")))
            flip_cut_plane();
    m_imgui->disabled_end();

    if (m_hover_id == CutPlane)
        ImGui::PopStyleColor();
}

void GLGizmoCut3D::add_vertical_scaled_interval(float interval)
{
    ImGui::GetCurrentWindow()->DC.CursorPos.y += m_imgui->scaled(interval);
}

void GLGizmoCut3D::add_horizontal_scaled_interval(float interval)
{
    ImGui::GetCurrentWindow()->DC.CursorPos.x += m_imgui->scaled(interval);
}

void GLGizmoCut3D::add_horizontal_shift(float shift)
{
    ImGui::GetCurrentWindow()->DC.CursorPos.x += shift;
}

void GLGizmoCut3D::render_color_marker(float size, const ImU32& color)
{
    const float radius = 0.5f * size;
    ImVec2 pos = ImGui::GetCurrentWindow()->DC.CursorPos;
    pos.x += radius;
    pos.y += 1.4f * radius;
    ImGui::GetCurrentWindow()->DrawList->AddNgonFilled(pos, radius, color, 6);
    m_imgui->text("  ");
    ImGui::SameLine();
}

void GLGizmoCut3D::render_groove_two_float_input(const std::string& label, float& in_val, const float& init_val, float& in_tolerance)
{
    bool is_changed{false};

    float val = in_val;
    float tolerance = in_tolerance;
    if (render_slider_two_input(label, val, tolerance, -0.1f, std::min(0.3f*in_val, 1.5f))) {
        if (m_imgui->get_last_slider_status().can_take_snapshot) {
            Plater::TakeSnapshot snapshot(wxGetApp().plater(), GUI::format("%1%: %2%", _u8L("Groove change"), label), UndoRedo::SnapshotType::GizmoAction);
            m_imgui->get_last_slider_status().invalidate_snapshot();
            m_groove_editing = true;
        }
        in_val = val;
        in_tolerance = tolerance;
        is_changed = true;
    }

    ImGui::SameLine();

    m_imgui->disabled_begin(is_approx(in_val, init_val) && is_approx(in_tolerance, 0.1f));
        const std::string act_name = _u8L("Reset");
        if (render_reset_button("##groove_" + label + act_name, act_name)) {
        Plater::TakeSnapshot snapshot(wxGetApp().plater(), GUI::format("%1%: %2%", act_name, label), UndoRedo::SnapshotType::GizmoAction);
            in_val = init_val;
            in_tolerance = 0.1f;
            is_changed = true;
        }
    m_imgui->disabled_end();

    if (is_changed) {
        update_plane_model();
        reset_cut_by_contours();
    }

    if (m_is_slider_editing_done) {
        m_groove_editing = false;
        reset_cut_by_contours();
    }
}

void GLGizmoCut3D::render_groove_float_input(const std::string& label, float& in_val, const float& init_val, const bool disabled)
{
    if (disabled)
        m_imgui->disabled_begin(true);

    bool is_changed{false};
    Vec2d plate_size = wxGetApp().plater()->get_partplate_list().get_plate(0)->get_size();
    float max_val    = std::max(plate_size.x(), plate_size.y()) / (std::max(m_groove_count - 1, 1));

    float val       = in_val;
    if (render_slider_input(label, val, -0.1f, max_val)) {
        if (m_imgui->get_last_slider_status().can_take_snapshot) {
            Plater::TakeSnapshot snapshot(wxGetApp().plater(), GUI::format("%1%: %2%", _u8L("Groove change"), label),
                                          UndoRedo::SnapshotType::GizmoAction);
            m_imgui->get_last_slider_status().invalidate_snapshot();
            m_groove_editing = true;
        }
        in_val       = val;
        is_changed   = true;
    }

    ImGui::SameLine();

    if (!disabled) m_imgui->disabled_begin(is_approx(in_val, init_val) );
    const std::string act_name = _u8L("Reset");
    if (render_reset_button("##groove_" + label + act_name, act_name)) {
        Plater::TakeSnapshot snapshot(wxGetApp().plater(), GUI::format("%1%: %2%", act_name, label), UndoRedo::SnapshotType::GizmoAction);
        in_val       = init_val;
        is_changed   = true;
    }
    if (!disabled) m_imgui->disabled_end();

    if (is_changed) {
        update_plane_model();
        reset_cut_by_contours();
    }

    if (m_is_slider_editing_done) {
        m_groove_editing = false;
        reset_cut_by_contours();
    }

    if (disabled)
        m_imgui->disabled_end();
}

void GLGizmoCut3D::render_groove_int_input(const std::string& label, int& in_val, const int& init_val, int min_val, int max_val)
{
    bool is_changed{false};

    m_imgui->text(label);
    ImGui::AlignTextToFramePadding();
    ImGui::SameLine(m_label_width);
    ImGui::PushItemWidth(m_control_width);
    int val = in_val;
    if (ImGui::InputInt("##int_input", &val, 1, 5)) {
        val = std::clamp(val, min_val, max_val);
        // ORCA Holding +/- at the limit clamps back to the same value, don't rebuild for that.
        if (val != in_val) {
            // One snapshot per edit, not per keystroke or auto-repeat step.
            if (!m_int_input_snapshot_taken) {
                Plater::TakeSnapshot snapshot(wxGetApp().plater(), GUI::format("%1%: %2%", _u8L("Groove change"), label),
                                              UndoRedo::SnapshotType::GizmoAction);
                m_int_input_snapshot_taken = true;
            }
            in_val     = val;
            is_changed = true;
        }
    }
    if (!ImGui::IsItemActive())
        m_int_input_snapshot_taken = false;
    m_imgui->request_frames_while_held(); // ORCA auto-repeat of the +/- buttons
    
    ImGui::SameLine();
    m_imgui->disabled_begin(in_val == init_val);
    const std::string act_name = _u8L("Reset");
    if (render_reset_button("##int_" + label + act_name, act_name)) {
        Plater::TakeSnapshot snapshot(wxGetApp().plater(), GUI::format("%1%: %2%", act_name, label), UndoRedo::SnapshotType::GizmoAction);
        in_val     = init_val;
        is_changed = true;
    }
    m_imgui->disabled_end();

    if (is_changed) {
        update_plane_model();
        reset_cut_by_contours();
    }
}

bool GLGizmoCut3D::render_angle_input(const std::string& label, float& in_val, const float& init_val, float min_val, float max_val)
{
    // -------- [ ]
    // slider_with + item_in_gap + input_width
    double slider_with = 0.24 * m_editing_window_width; // m_control_width * 0.35;
    double item_in_gap = 0.01 * m_editing_window_width;
    double input_width = 0.29 * m_editing_window_width;

    ImGui::AlignTextToFramePadding();
    m_imgui->text(label);
    ImGui::SameLine(m_label_width);
    ImGui::PushItemWidth(slider_with);

    double left_width = m_label_width + slider_with + item_in_gap;

    bool is_changed{ false };

    float val = rad2deg(in_val);
    const float old_val = val;

    const std::string format = "%.0f°";
    m_imgui->bbl_slider_float_style("##angle_" + label, &val, min_val, max_val, format.c_str(), 1.f, true, from_u8(label));

    ImGui::SameLine(left_width);
    ImGui::PushItemWidth(input_width);
    ImGui::BBLDragFloat(("##angle_input_" + label).c_str(), &val, 0.05f, min_val, max_val, format.c_str());

    m_is_slider_editing_done |= m_imgui->get_last_slider_status().deactivated_after_edit;
    if (!is_approx(old_val, val)) {
        if (m_imgui->get_last_slider_status().can_take_snapshot) {
            // TRN: This is an entry in the Undo/Redo stack. The whole line will be 'Edited: (name of whatever was edited)'.
            Plater::TakeSnapshot snapshot(wxGetApp().plater(), GUI::format("%1%: %2%", _L("Edited"), label), UndoRedo::SnapshotType::GizmoAction);
            m_imgui->get_last_slider_status().invalidate_snapshot();
            if (m_mode == size_t(CutMode::cutTongueAndGroove))
                m_groove_editing = true;
        }
        in_val = deg2rad(val);
        is_changed = true;
    }

    ImGui::SameLine();

    m_imgui->disabled_begin(is_approx(in_val, init_val));
    const std::string act_name = _u8L("Reset");
    if (render_reset_button("##angle_" + label + act_name, act_name)) {
        Plater::TakeSnapshot snapshot(wxGetApp().plater(), GUI::format("%1%: %2%", act_name, label), UndoRedo::SnapshotType::GizmoAction);
        in_val = init_val;
        is_changed = true;
    }
    m_imgui->disabled_end();

    return is_changed;
}

void GLGizmoCut3D::render_groove_angle_input(const std::string& label, float& in_val, const float& init_val, float min_val, float max_val)
{
    if (render_angle_input(label, in_val, init_val, min_val, max_val)) {
        update_plane_model();
        reset_cut_by_contours();
    }

    if (m_is_slider_editing_done) {
        m_groove_editing = false;
        reset_cut_by_contours();
    }
}

void GLGizmoCut3D::render_snap_specific_input(const std::string& label, const wxString& tooltip, float& in_val, const float& init_val, const float min_val, const float max_val)
{
    // -------- [ ]
    // slider_with + item_in_gap + input_width
    double slider_with = 0.24 * m_editing_window_width; // m_control_width * 0.35;
    double item_in_gap = 0.01 * m_editing_window_width;
    double input_width = 0.29 * m_editing_window_width;

    ImGui::AlignTextToFramePadding();
    m_imgui->text(label);
    ImGui::SameLine(m_label_width);
    ImGui::PushItemWidth(slider_with);

    double left_width = m_label_width + slider_with + item_in_gap;

    bool is_changed = false;
    const std::string format = "%.0f %%";

    float val = in_val * 100.f;
    const float old_val = val;
    m_imgui->bbl_slider_float_style("##snap_" + label, &val, min_val, max_val, format.c_str(), 1.f, true, tooltip);

    ImGui::SameLine(left_width);
    ImGui::PushItemWidth(input_width);
    ImGui::BBLDragFloat(("##snap_input_" + label).c_str(), &val, 0.05f, min_val, max_val, format.c_str());

    if (!is_approx(old_val, val)) {
        in_val = val * 0.01f;
        is_changed = true;
    }
    
    ImGui::SameLine();

    m_imgui->disabled_begin(is_approx(in_val, init_val));
    const std::string act_name = _u8L("Reset");
    if (render_reset_button("##snap_" + label + act_name, act_name)) {
        in_val = init_val;
        is_changed = true;
    }
    m_imgui->disabled_end();

    if (is_changed) {
        update_connector_shape();
        update_raycasters_for_picking();
    }
}

void GLGizmoCut3D::render_cut_plane_input_window(CutConnectors &connectors, float x, float y, float bottom_limit)
{
    const bool has_connectors = !connectors.empty()||plusShape.areaEnabled;
    const bool is_cut_plane_init = m_rotation_m.isApprox(Transform3d::Identity()) && m_bb_center.isApprox(m_plane_center);

    float f_scale = m_parent.get_gizmos_manager().get_layout_scale();
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(6.0f, 4.0f * f_scale));
    
    CutMode mode = CutMode(m_mode);
    if (mode == CutMode::cutPlanar || mode == CutMode::cutTongueAndGroove) {

        render_build_size();

        ImGui::AlignTextToFramePadding();
        m_imgui->text(_L("Cut position"));
        ImGui::SameLine(m_label_width);
        render_move_center_input(Z);
        ImGui::SameLine();

        m_imgui->disabled_begin(is_cut_plane_init);
            std::string act_name = _u8L("Reset cutting plane");
            if (render_reset_button("cut_plane", act_name)) {
                Plater::TakeSnapshot snapshot(wxGetApp().plater(), act_name, UndoRedo::SnapshotType::GizmoAction);
                reset_cut_plane();
            }
        m_imgui->disabled_end();

        if (mode == CutMode::cutPlanar) {
            ImGui::Separator();
            const auto *object = m_c->selection_info()->model_object();
            const bool available = !m_part_selection.valid() && plusShape.accepts_breakaway(object, m_rotation_m);
            auto &dots = plusShape.breakaway;
            const auto before = dots;
            // Keep the option editable if the plane is tilted after enabling it.
            PlusBreakawayUI::controls(dots, available || dots.enabled);
            if (before.enabled != dots.enabled || before.height != dots.height || before.count != dots.count ||
                before.diameter != dots.diameter || before.outer != dots.outer) {
                plusShape.breakaway_ready = false;
                m_parent.request_extra_frame();
            } else if (dots.enabled && available && !plusShape.breakaway_ready)
                m_imgui->warning_text(_L("No space for the dots. Move the cut or reduce the dot count or diameter."));
            if (!available) {
                const auto reason = _L("Use a horizontal plane on a model without modifiers, connectors or previous breakaway layers. Reset any part assignments.");
                if (dots.enabled)
                    m_imgui->warning_text(reason);
                else if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                    ImGui::SetTooltip("%s", into_u8(reason).c_str());
            }
        }
    }

    // Breakaway always produces aligned parts and cannot be combined with pins.
    // Leave the regular output settings untouched when toggling it off again.
    const bool stacking = mode == CutMode::cutPlanar && plusShape.breakaway.enabled;
    if (stacking) {
        m_imgui->text(_L("Keep both halves as aligned parts."));
    } else if (mode == CutMode::cutPlanar || mode == CutMode::cutTongueAndGroove) {
        if (mode == CutMode::cutPlanar) {
            ImGui::Separator();

            m_imgui->disabled_begin(!m_keep_upper || !m_keep_lower || m_keep_as_parts || (m_part_selection.valid() && m_part_selection.is_one_object()));
                if (m_imgui->button(has_connectors ? _L("Edit connectors") : _L("Add connectors")))
                    set_connectors_editing(true);
            m_imgui->disabled_end();
            if(plusShape.areaEnabled&&ImGui::Button("Remove Surface")){plusShape.options.areaFace=false;plusShape.areaEnabled=false;}
        }
        else if (mode == CutMode::cutTongueAndGroove) {
            m_is_slider_editing_done = false;
            if(!m_hide_cut_plane&&!m_connectors_editing){
                auto* draw=ImGui::GetBackgroundDrawList();
                const float unit=m_parent.get_scale();
                for(int i=0;i<2;++i){
                    auto pt=plusShape.groovePosition(m_plane_center,i,unit,m_groove.width,m_groove.depth);
                    float x=float(pt.x()),y=float(pt.y());
                    auto mouse=ImGui::GetIO().MousePos;
                    bool hot=std::hypot(mouse.x-x,mouse.y-y)<10*unit&&!ImGui::GetIO().WantCaptureMouse;
                    auto col=hot||plusShape.grooveGrip==i?IM_COL32(255,154,91,255):i?IM_COL32(98,172,255,255):IM_COL32(255,85,94,255);
                    draw->AddRectFilled({x-8*unit,y-8*unit},{x+8*unit,y+8*unit},IM_COL32(30,30,35,240),3*unit);
                    draw->AddRectFilled({x-6*unit,y-6*unit},{x+6*unit,y+6*unit},col,2*unit);
                    if(hot||plusShape.grooveGrip==i)ImGui::SetTooltip("%s %.2f mm",i?"Depth":"Width",i?m_groove.depth:m_groove.width);
                }
            }
            ImGui::Separator();
            m_imgui->text_colored(ImGuiWrapper::COL_ORANGE_LIGHT, m_labels_map["Groove"] + ": ");
            render_groove_two_float_input(m_labels_map["Depth"], m_groove.depth, m_groove.depth_init, m_groove.depth_tolerance);
            render_groove_two_float_input(m_labels_map["Width"], m_groove.width, m_groove.width_init, m_groove.width_tolerance);
            render_groove_angle_input(m_labels_map["Flap Angle"], m_groove.flaps_angle, m_groove.flaps_angle_init, 30.f, 120.f);
            render_groove_angle_input(m_labels_map["Groove Angle"], m_groove.angle, m_groove.angle_init, 0.f, 15.f);

            ImGui::Spacing();
            m_imgui->text_colored(ImGuiWrapper::COL_ORANGE_LIGHT, m_labels_map["Multiple"] + ": ");
            render_groove_int_input(m_labels_map["Count"], m_groove_count, m_groove_count_init , 1, 100);
            render_groove_float_input(m_labels_map["Gap"], m_groove_gap, m_groove_gap_init, m_groove_count == 1);

            m_imgui->disabled_begin(true);
            const float groove_width = Cut::calculate_groove_width(m_groove, m_radius);
            m_imgui->text(m_labels_map["Spacing"]);
            ImGui::SameLine(m_label_width);
            std::ostringstream oss;
            oss << std::fixed << std::setprecision(2) << (m_groove_gap + groove_width);
            m_imgui->text(oss.str() + "mm");        
            m_imgui->disabled_end();
        }

        ImGui::Separator();

        // render "After Cut" section

        ImVec2 label_size;
        for (const wxString &label : {_L("Upper part"), _L("Lower part")}) {
            const ImVec2 text_size = ImGuiWrapper::calc_text_size(label);
            if (label_size.x < text_size.x)
                label_size.x = text_size.x;
            if (label_size.y < text_size.y)
                label_size.y = text_size.y;
        }

        const float marker_size = label_size.y;
        const float h_shift     = marker_size + label_size.x + m_imgui->scaled(2.f);

        auto render_part_action_line = [this, h_shift, marker_size, &connectors](const wxString &label, const wxString &suffix, bool &keep_part,
                                                                        bool &place_on_cut_part, bool &rotate_part) {
            bool keep = true;

            ImGui::AlignTextToFramePadding();
            render_color_marker(marker_size, ImGuiWrapper::to_ImU32(suffix == "##upper" ? upper_part_color() : lower_part_color()));
            m_imgui->text(label);

            ImGui::SameLine(h_shift);

            m_imgui->disabled_begin(!connectors.empty() || plusShape.areaEnabled || m_keep_as_parts);
            m_imgui->bbl_checkbox(_L("Keep") + suffix, connectors.empty() ? keep_part : keep);
            m_imgui->disabled_end();

            ImGui::SameLine();

            m_imgui->disabled_begin(!keep_part || m_keep_as_parts || plusShape.showCuts);
            if (m_imgui->bbl_checkbox(_L("Place on cut") + suffix, place_on_cut_part))
                plusShape.showCuts = rotate_part = false;
            ImGui::SameLine();
            if (m_imgui->bbl_checkbox(_L("Flip") + suffix, rotate_part))
                plusShape.showCuts = place_on_cut_part = false;
            m_imgui->disabled_end();
        };

        m_imgui->text(_L("After cut") + ": ");
        ImGui::SameLine();
        if(!m_keep_as_parts){m_imgui->bbl_checkbox(_L("Show cut surfaces on top"),plusShape.showCuts);
        if(ImGui::IsItemHovered())ImGui::SetTooltip("Turn both pieces so their cut surfaces face up for inspection. Overrides Place on cut and Flip.");}
        else plusShape.showCuts=false;
        render_part_action_line(_L("Upper part"), "##upper", m_keep_upper, m_place_on_cut_upper, m_rotate_upper);
        render_part_action_line(_L("Lower part"), "##lower", m_keep_lower, m_place_on_cut_lower, m_rotate_lower);

        m_imgui->disabled_begin(has_connectors || (m_part_selection.valid()&&mode!=CutMode::cutTongueAndGroove));

            if (m_part_selection.valid()&&mode!=CutMode::cutTongueAndGroove)
                m_keep_as_parts = false;

            partsSwitch(m_imgui,m_keep_as_parts,m_parent.get_scale());
            if (m_keep_as_parts) {
                m_keep_upper = m_keep_lower = true;
                m_place_on_cut_upper = m_place_on_cut_lower = false;
                m_rotate_upper = m_rotate_lower = false;
            }
        m_imgui->disabled_end();
    }

    ImGui::Separator();
    
    render_tooltip_button(x, y);

    {
        ImGui::SameLine();
        m_imgui->disabled_begin(!stacking && mode==CutMode::cutPlanar && is_cut_plane_init && !has_connectors && !m_part_selection.valid());
        if (m_imgui->button(_L("Reset"),
                           // TRN: Part assignments are the upper/lower cut groups changed by right-clicking parts.
                           _L("Reset the cutting plane, remove connectors, and clear part assignments."))) {
            // Part selection is not serialized in undo snapshots.
            std::optional<Plater::TakeSnapshot> snapshot;
            if (!is_cut_plane_init || has_connectors)
                snapshot.emplace(wxGetApp().plater(), _u8L("Reset Cut"), UndoRedo::SnapshotType::GizmoAction);
            plusShape.breakaway = {};
            plusShape.breakaway_ready = false;
            reset_cut_plane();
            if(mode==CutMode::cutTongueAndGroove){
                m_groove.depth=m_groove.depth_init;m_groove.width=m_groove.width_init;
                m_groove.angle=m_groove.angle_init;m_groove.flaps_angle=m_groove.flaps_angle_init;
                m_groove.depth_tolerance=Cut::Groove{}.depth_tolerance;m_groove.width_tolerance=Cut::Groove{}.width_tolerance;
                m_groove_count=m_groove_count_init;m_groove_gap=m_groove_gap_init;
                m_keep_as_parts=false;update_plane_model();reset_cut_by_contours();
            }
            reset_connectors();
        }
        m_imgui->disabled_end();
    }

    ImGui::SameLine();
    GLGizmoUtils::begin_right_aligned_buttons({_L("Perform cut"), _L("Cancel")});
    m_imgui->disabled_begin(!can_perform_cut());
    GLGizmoUtils::push_orca_button_style();
    if(m_imgui->button(_L("Perform cut")))
        perform_cut(m_parent.get_selection());
    GLGizmoUtils::pop_orca_button_style();
    m_imgui->disabled_end();

    ImGui::SameLine();
    if (m_imgui->button(_L("Cancel"))) {
        m_parent.reset_all_gizmos();
    }

    ImGui::PopStyleVar(1); // ImGuiStyleVar_FramePadding
}

void GLGizmoCut3D::validate_connector_settings()
{
    if (m_connector_depth_ratio < 0.f)
        m_connector_depth_ratio = 3.f;
    if (m_connector_depth_ratio_tolerance < 0.f)
        m_connector_depth_ratio_tolerance = 0.1f;
    if (m_connector_size < 0.f)
        m_connector_size = 2.5f;
    if (m_connector_size_tolerance < 0.f)
        m_connector_size_tolerance = 0.f;
    if (m_connector_angle < 0.f || m_connector_angle > float(PI) )
        m_connector_angle = 0.f;

    if (m_connector_type == CutConnectorType::Undef)
        m_connector_type = CutConnectorType::Plug;
    if (m_connector_style == int(CutConnectorStyle::Undef))
        m_connector_style = int(CutConnectorStyle::Prism);
    if (m_connector_shape_id == int(CutConnectorShape::Undef))
        m_connector_shape_id = int(CutConnectorShape::Circle);
}

void GLGizmoCut3D::init_input_window_data(CutConnectors &connectors)
{
    m_imperial_units = wxGetApp().app_config->get_bool("use_inches");
    m_control_width  = m_imgui->get_font_size() * 9.f;

    m_editing_window_width = 1.45 * m_control_width + 11;

    if (m_connectors_editing && m_selected_count > 0) {
        float               depth_ratio             { UndefFloat };
        float               depth_ratio_tolerance   { UndefFloat };
        float               radius                  { UndefFloat };
        float               radius_tolerance        { UndefFloat };
        float               angle                   { UndefFloat };
        CutConnectorType    type                    { CutConnectorType::Undef };
        CutConnectorStyle   style                   { CutConnectorStyle::Undef };
        CutConnectorShape   shape                   { CutConnectorShape::Undef };

        bool is_init = false;
        for (size_t idx = 0; idx < m_selected.size(); idx++)
            if (m_selected[idx]) {
                const CutConnector& connector = connectors[idx];
                if (!is_init) {
                    depth_ratio             = connector.height;
                    depth_ratio_tolerance   = connector.height_tolerance;
                    radius                  = connector.radius;
                    radius_tolerance        = connector.radius_tolerance;
                    angle                   = connector.z_angle;
                    type                    = connector.attribs.type;
                    style                   = connector.attribs.style;
                    shape                   = connector.attribs.shape;

                    if (m_selected_count == 1)
                        break;
                    is_init = true;
                }
                else {
                    if (!is_approx(depth_ratio, connector.height))
                        depth_ratio         = UndefFloat;
                    if (!is_approx(depth_ratio_tolerance, connector.height_tolerance))
                        depth_ratio_tolerance = UndefFloat;
                    if (!is_approx(radius,connector.radius))
                        radius              = UndefFloat;
                    if (!is_approx(radius_tolerance, connector.radius_tolerance))
                        radius_tolerance    = UndefFloat;
                    if (!is_approx(angle, connector.z_angle))
                        angle               = UndefFloat;

                    if (type != connector.attribs.type)
                        type = CutConnectorType::Undef;
                    if (style != connector.attribs.style)
                        style = CutConnectorStyle::Undef;
                    if (shape != connector.attribs.shape)
                        shape = CutConnectorShape::Undef;
                }
            }

        m_connector_depth_ratio             = depth_ratio;
        m_connector_depth_ratio_tolerance   = depth_ratio_tolerance;
        m_connector_size                    = 2.f * radius;
        m_connector_size_tolerance          = 2.f * radius_tolerance;
        m_connector_type                    = type;
        m_connector_angle                   = angle;
        m_connector_style                   = int(style);
        m_connector_shape_id                = int(shape);
    }

    if (m_label_width == 0.f) {
        for (const auto& item : m_labels_map) {
            const float width = m_imgui->calc_text_size(item.second).x;
            if (m_label_width < width)
                m_label_width = width;
        }
        m_label_width += m_imgui->scaled(1.f);
        m_label_width += ImGui::GetStyle().WindowPadding.x;
    }
}

void GLGizmoCut3D::render_input_window_warning() const
{
    const bool invalid_connector_warning = !m_invalid_connectors_idxs.empty();
    const bool stacking = CutMode(m_mode) == CutMode::cutPlanar && plusShape.breakaway.enabled;
    const bool keep_after_cut_warning    = !stacking && !m_keep_upper && !m_keep_lower;
    const bool invalid_contour_warning   = !has_valid_contour();
    const bool invalid_groove_warning    = !has_valid_groove();

    if (invalid_connector_warning || keep_after_cut_warning || invalid_contour_warning || invalid_groove_warning) {
        ImGui::Separator();
    }

    if (invalid_connector_warning) {
        wxString out = /*wxString(ImGui::WarningMarkerSmall)*/ _L("Warning") + ": " + _L("Invalid connectors detected") + ":";
        if (m_info_stats.outside_cut_contour > size_t(0))
            out += "\n - " + format_wxstr(_L_PLURAL("%1$d connector is out of cut contour", "%1$d connectors are out of cut contour", m_info_stats.outside_cut_contour),
                                          m_info_stats.outside_cut_contour);
        if (m_info_stats.outside_bb > size_t(0))
            out += "\n - " + format_wxstr(_L_PLURAL("%1$d connector is out of object", "%1$d connectors are out of object", m_info_stats.outside_bb),
                                           m_info_stats.outside_bb);
        if (m_info_stats.is_overlap)
            out += "\n - " + _L("Some connectors are overlapped");
        m_imgui->warning_text(out);
    }
    if (keep_after_cut_warning)
        m_imgui->warning_text(/*wxString(ImGui::WarningMarkerSmall)*/ _L("Warning") + ": " + _L("Select at least one object to keep after cutting."));
    if (invalid_contour_warning)
        m_imgui->warning_text(/*wxString(ImGui::WarningMarkerSmall)*/ _L("Warning") + ": " + _L("Cut plane is placed out of object"));
    else if (invalid_groove_warning)
        m_imgui->warning_text(/*wxString(ImGui::WarningMarkerSmall)*/ _L("Warning") + ": " + _L("Cut plane with groove is invalid"));
}

void GLGizmoCut3D::on_render_input_window(float x, float y, float bottom_limit)
{
    if(!m_c->selection_info() || !m_c->selection_info()->model_object())return;
    GizmoImguiSetNextWIndowPos(x, y, ImGuiCond_Always, 0.0f, 0.0f);
    ImGuiWrapper::push_toolbar_style(m_parent.get_scale());
    const float panelWidth=std::min(360.f*m_parent.get_scale(),std::max(1.f,ImGui::GetIO().DisplaySize.x-24.f*m_parent.get_scale()));
    ImGui::SetNextWindowSize(ImVec2(panelWidth,0),ImGuiCond_Always);
    GizmoImguiBegin(PlusToolPanel::splitActive?std::string("SPLIT##PlusSplit"):get_name(), ImGuiWindowFlags_NoMove | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar);

    CutConnectors& connectors = m_c->selection_info()->model_object()->cut_connectors;

    init_input_window_data(connectors);
    if (!m_connectors_editing && !plusShape.addPin) {
        m_imgui->disabled_begin(!connectors.empty());
        render_cut_mode_combo();
        m_imgui->disabled_end();
    }
    auto render_actions=[&](bool ready,auto reset){
        ImGui::Separator();
        render_tooltip_button(x,y);
        ImGui::SameLine();
        if(m_imgui->button(_L("Reset"))){reset();ready=false;}
        ImGui::SameLine();
        GLGizmoUtils::begin_right_aligned_buttons({_L("Perform cut"),_L("Cancel")});
        m_imgui->disabled_begin(!ready);
        GLGizmoUtils::push_orca_button_style();
        bool run=m_imgui->button(_L("Perform cut"))&&ready;
        GLGizmoUtils::pop_orca_button_style();
        m_imgui->disabled_end();
        ImGui::SameLine();
        return m_imgui->button(_L("Cancel"))?2:run?1:0;
    };
    if(plusShape.mode){
        auto& shape=plusShape;
        auto check=[&](const char* label,bool& state){return m_imgui->bbl_checkbox(wxString::FromUTF8(label),state);};
        auto split_surface_settings = [&] {
            ImGui::Separator();
            const bool by_color = shape.mode == 7;
            if(!by_color && check("Connectors",shape.splitConnectors)){
                shape.warning.clear();
                if(!shape.splitConnectors){
                    shape.asParts=shape.showCuts=false;
                    for(int i=0;i<2;++i){shape.keep[i]=true;shape.flip[i]=shape.place[i]=false;}
                }
            }
            if(!by_color && !shape.splitConnectors)return;
            auto& p = by_color ? shape.colorFit : shape.splitSurface;
            const bool painted = shape.mode >= 7;
            bool changed = plusToolSlider("Inset depth",&p.depth,by_color ? .1f : .3f,15.f,"%.2f mm",ImGuiSliderFlags_AlwaysClamp);
            changed |= plusToolSlider("Inward taper",&p.taper,0.f,50.f,"%.0f %%",ImGuiSliderFlags_AlwaysClamp);
            changed |= plusToolSlider("Edge offset",&p.offset,-20.f,20.f,"%.2f mm",ImGuiSliderFlags_AlwaysClamp);
            if (ImGui::IsItemHovered()) ImGui::SetTooltip(painted ?
                "Negative values expand the outline. Positive values shrink it." :
                "Negative extends the taper to the outer shell. Positive moves the connector inward.");
            if (!painted && p.offset < 0.f)
                ImGui::TextWrapped("Keep the expansion smaller than the width of the inward taper.");
            changed |= plusToolSlider("Tolerance",&p.clearance,0.f,.8f,"%.2f mm",ImGuiSliderFlags_AlwaysClamp);
            if(ImGui::IsItemHovered())ImGui::SetTooltip("Side clearance per side. The plug shrinks by twice this amount.");
            changed |= plusToolSlider("Depth gap",&p.gap,0.f,.8f,"%.2f mm",ImGuiSliderFlags_AlwaysClamp);
            if (changed) shape.warning.clear();

        };
        auto render_after_cut = [&](bool valid) {
            const bool painted = shape.mode >= 7;
            ImGui::Separator();
            ImGui::TextUnformatted("After cut:");ImGui::SameLine();
            if(!shape.asParts){check("Show cut surfaces on top",shape.showCuts);
        if(ImGui::IsItemHovered())ImGui::SetTooltip("Turn both pieces so their cut surfaces face up for inspection. Overrides Place on cut and Flip.");}else shape.showCuts=false;
            if(!painted && shape.mode!=5&&shape.areaEnabled&&ImGui::Button("Remove Surface")){shape.options.areaFace=false;shape.areaEnabled=false;}
            const bool locked=!shape.pins.empty() || shape.addPin || shape.areaEnabled;
            for(int k=0;k<2;k++){
                ImGui::PushID(k);
                render_color_marker(12.f*m_parent.get_scale(),ImGuiWrapper::to_ImU32(k?lower_part_color():upper_part_color()));
                ImGui::SameLine();ImGui::TextUnformatted(k?"Inside":"Outside");ImGui::SameLine(98.f*m_parent.get_scale());
                m_imgui->disabled_begin(locked || shape.asParts);
                check("Keep",shape.keep[k]);m_imgui->disabled_end();
                ImGui::SameLine();
                m_imgui->disabled_begin(!shape.keep[k] || shape.asParts || shape.showCuts);
                if(check("Place on cut",shape.place[k]))shape.showCuts=shape.flip[k]=false;
                m_imgui->disabled_end();
                ImGui::SameLine();m_imgui->disabled_begin(!shape.keep[k] || shape.asParts || shape.showCuts);
                if(check("Flip",shape.flip[k]))shape.showCuts=shape.place[k]=false;
                m_imgui->disabled_end();ImGui::PopID();
            }
            if(!painted && valid && shape.points.size()>1 && (shape.place[0] || shape.place[1])){
                int edge=shape.face+1;
                if(plusToolSlider("Cut edge",&edge,1,int(shape.points.size())))shape.face=edge-1;
            }
            m_imgui->disabled_begin(locked);
            if(partsSwitch(m_imgui,shape.asParts,m_parent.get_scale()) && shape.asParts){
                for(int i=0;i<2;++i){shape.keep[i]=true;shape.flip[i]=shape.place[i]=false;}
            }
            m_imgui->disabled_end();
        };
        if(shape.mode>=7){
            auto* obj=m_c->selection_info()->model_object();
            if(!obj || obj->volumes.size()!=1 || obj->instances.size()!=1){
                ImGui::TextUnformatted("Select one single-part model.");
            }else{
                auto* vol=obj->volumes.front();
                if(!shape.pathRay){
                    shape.pathRay=std::make_shared<MeshRaycaster>(vol->mesh());
                    shape.pathMatrix=obj->instances.front()->get_matrix()*vol->get_matrix();
                shape.detectBox(vol->mesh().its);

                    if(shape.mode==7||shape.mode==8){
                        // Decode the subdivision tree once. Read the actual leaves, including
                        // unpainted faces, even if an imported file has no used_states cache.
                        struct SplitPalette : TriangleSelector {
                            using TriangleSelector::TriangleSelector;
                            auto used() const {
                                std::array<bool, size_t(EnforcerBlockerType::ExtruderMax)+1> states{};
                                for(const auto& f : m_triangles)
                                    if(f.valid() && !f.is_split() && size_t(f.get_state()) < states.size())
                                        states[size_t(f.get_state())] = true;
                                return states;
                            }
                        } palette(vol->mesh());
                        palette.deserialize(vol->mmu_segmentation_facets.get_data(),false);
                        const auto used = palette.used();
                        shape.slots.clear();
                        shape.paint.clear();
                        shape.paint.resize(used.size());
                        for(size_t k=0;k<used.size();++k)if(used[k]){
                            auto& mesh=shape.paint[k];
                            mesh=palette.get_facets_strict(EnforcerBlockerType(k));
                            its_compactify_vertices(mesh);
                            if(k && !mesh.indices.empty())shape.slots.push_back(int(k));
                        }
                    }
                }

                if(shape.mode==7){
                    ImGui::TextUnformatted("Click a region. Shift-click to add or remove a color.");
                    ImGui::Checkbox("All islands on click",&shape.allIslands);
                    ImGui::SameLine();
                    if(ImGui::Checkbox("Invert",&shape.invert))shape.applyColors();
                    auto colors=wxGetApp().plater()->get_extruder_colors_from_plater_config();
                    int base=std::max(1,vol->extruder_id());
                    ImGui::TextUnformatted("Base:");ImGui::SameLine();
                    wxColour baseColor(base<=int(colors.size())?wxString::FromUTF8(colors[base-1]):wxString("#888888"));
                    if(ImGui::ColorButton("##base",ImVec4(baseColor.Red()/255.f,baseColor.Green()/255.f,baseColor.Blue()/255.f,1.f))&&!shape.paint.empty()){
                        PlusStamp::off(&shape);shape.colors.clear();shape.showPatch(shape.paint.front(),-1);
                    }
                    ImGui::TextUnformatted("Painted:");ImGui::SameLine();
                    for(int k:shape.slots){
                        ImGui::PushID(k);
                        wxColour c(k<=int(colors.size())?wxString::FromUTF8(colors[k-1]):wxString("#888888"));
                        bool activated=ImGui::ColorButton("##filament",ImVec4(c.Red()/255.f,c.Green()/255.f,c.Blue()/255.f,1.f));
                        if(ImGui::IsItemClicked(0) || (activated && !ImGui::IsMouseReleased(0))){
                            PlusStamp::off(&shape);shape.chooseColor(k,ImGui::GetIO().KeyShift || wxGetKeyState(WXK_SHIFT));
                            m_parent.set_as_dirty();m_parent.request_extra_frame();
                        }
                        if(shape.colors.count(k)){
                            auto a=ImGui::GetItemRectMin(),b=ImGui::GetItemRectMax();
                            auto* draw=ImGui::GetWindowDrawList();
                            draw->AddRect(a,b,IM_COL32_WHITE,3.f,0,2.f);
                            draw->AddCircleFilled(ImVec2(b.x-4,a.y+4),4.f,IM_COL32(26,26,28,255));
                            draw->AddCircleFilled(ImVec2(b.x-4,a.y+4),2.6f,IM_COL32_WHITE);
                        }
                        if(ImGui::IsItemHovered())ImGui::SetTooltip("Filament %d / all regions",k);
                        ImGui::PopID();if(k!=shape.slots.back()&&ImGui::GetContentRegionAvail().x>ImGui::GetItemRectSize().x+10)ImGui::SameLine();
                    }
                    
                    if(!shape.slots.empty())ImGui::TextDisabled("Selected colors: %d",int(shape.colors.size()));
                }else{
                    if(shape.paintTool!=1||shape.fillStyle!=3)ImGui::TextUnformatted("Paint the insert. Shift to erase.");
                    const wchar_t icons[]={ImGui::CircleButtonDarkIcon,ImGui::SphereButtonDarkIcon,ImGui::TriangleButtonDarkIcon,ImGui::FillButtonDarkIcon};
                    const int ids[]={3,0,2,1};
                    const char* labels[]={"Circle","Sphere","Triangle","Fill"};
                    const float sc=m_parent.get_gizmos_manager().get_layout_scale();
                    for(int i=0;i<4;i++){
                        if(i)ImGui::SameLine();
                        const bool selected=!PlusStamp::active(&shape)&&shape.paintTool==ids[i];
                        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize,1.f);
                        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding,3.f*sc);
                        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,ImVec2(4*sc,4*sc));
                        ImGui::PushStyleColor(ImGuiCol_Button,selected?IM_COL32(133,69,44,255):IM_COL32(46,46,51,255));
                        ImGui::PushStyleColor(ImGuiCol_ButtonHovered,IM_COL32(153,81,54,255));
                        ImGui::PushStyleColor(ImGuiCol_Border,selected?IM_COL32(255,154,92,255):IM_COL32(91,91,97,255));
                        if(m_imgui->glyph_button(icons[i],ImVec2(16*sc,16*sc),labels[i])){
                            bool wasColor=shape.paintTool==1&&shape.fillStyle==3;
                            PlusStamp::off(&shape);shape.paintTool=ids[i];
                            if(shape.paintTool==1&&shape.fillStyle==3)shape.applyColors();
                            else if(wasColor){
                                if(shape.brush)shape.showPatch(shape.brush->get_facets_strict(EnforcerBlockerType(shape.invert?0:1)),-1);
                                else {shape.patch={};shape.patchModel.reset();shape.warning.clear();}
                            }
                        }
                        if(ImGui::IsItemHovered())ImGui::SetTooltip("%s",labels[i]);
                        ImGui::PopStyleColor(3);ImGui::PopStyleVar(3);
                    }
                    auto stampPanel=[&]{
                        // Cut owns a temporary selector, unlike the paint gizmos.
                        auto* prev=PlusMasks::painterOwner;
                        auto capture=std::move(PlusMasks::capturePaint);
                        auto restore=std::move(PlusMasks::restorePaint);
                        PlusMasks::painterOwner=&shape;
                        PlusMasks::capturePaint=[&](PlusMasks::Field& field){
                            if(!shape.brush||!shape.brush->has_facets(EnforcerBlockerType::FUZZY_SKIN))return;
                            PlusSurface::Snapshot snapshot;snapshot.paint.set(*shape.brush);
                            field.surface=PlusSurface::bind(wxGetApp().plater()->model(),*vol,snapshot.paint);
                            PlusMasks::surface_thumbnail(field, shape.brush->get_facets(EnforcerBlockerType::FUZZY_SKIN),
                                                         shape.pathMatrix.linear(), wxGetApp().plater()->get_camera());
                        };
                        PlusMasks::restorePaint=[&](const ModelVolume* part,const FacetsAnnotation& paint){
                            if(part!=vol)return false;
                            auto selection=std::make_shared<TriangleSelector>(vol->mesh(),.28f);
                            selection->deserialize(paint.get_data(),false);
                            const auto state = EnforcerBlockerType::FUZZY_SKIN;
                            const float bleed = shape.maskBleed.amount();
                            // Work on a fresh copy. A failed LOAD must leave the current cut selection intact.
                            if (bleed != 0.f && !PlusMasks::expand_surface_mask(*selection, state, shape.pathMatrix, bleed)) {
                                shape.warning = "Cannot offset this mask. Reduce Cut bleed or set it to zero and load again.";
                                return true;
                            }
                            auto patch = selection->get_facets_strict(state);
                            if (patch.indices.empty()) {
                                shape.warning = "Cut bleed leaves no selection. Reduce it and load again.";
                                return true;
                            }
                            shape.brush=std::move(selection);shape.invert=false;
                            shape.showPatch(std::move(patch),-1);
                            return true;
                        };
                        bool result=PlusStamp::button(&shape,true);
                        if(result){
                            plusToolSlider("Stamp size",&shape.radius,.4f,50.f,"%.2f mm");
                            PlusMasks::bleed_controls(shape.maskBleed, "Cut bleed");
                            PlusStamp::panel(&shape,false,false);
                        }
                        PlusMasks::painterOwner=prev;PlusMasks::capturePaint=std::move(capture);
                        PlusMasks::restorePaint=std::move(restore);
                        return result;
                    };
                    if(stampPanel()){}else if(shape.paintTool==1){
                        std::vector<std::string> modes={"Connected","Smart","Planar","By color"};
                    const int order[]={2,0,1,3};
                    int active=shape.fillStyle==2?0:shape.fillStyle==3?3:shape.fillStyle+1;
                    m_imgui->push_multi_switch_style(sc);
                    if(m_imgui->multi_switch("##cutFill",modes,active)){
                        shape.fillStyle=order[active];
                        if(shape.fillStyle==3)shape.applyColors();
                        else if(shape.brush)shape.showPatch(shape.brush->get_facets_strict(EnforcerBlockerType(shape.invert?0:1)),-1);
                        else {shape.patch={};shape.patchModel.reset();shape.warning.clear();}
                    }
                    m_imgui->pop_multi_switch_style();
                    if(shape.fillStyle==3)ImGui::TextWrapped(shape.slots.empty()?"Paint filament colors on this object first.":"Click a painted color. Shift-click to toggle additional colors.");
                    if(shape.fillStyle==0)plusToolSlider("Edge angle",&shape.fillAngle,0.f,90.f,"%.1f deg",ImGuiSliderFlags_AlwaysClamp);
                        if(shape.fillStyle==1){
                            plusToolSlider("Tolerance",&shape.planeTolerance,.01f,5.f,"%.2f mm",ImGuiSliderFlags_AlwaysClamp);
                            ImGui::Checkbox("Connected only",&shape.planeConnected);
                        }
                    }else{
                        std::vector<std::string> axisModes={"Free","Vertical","Horizontal"};
                        m_imgui->push_multi_switch_style(sc);
                        m_imgui->multi_switch("##paintAxis",axisModes,shape.ortho);
                        m_imgui->pop_multi_switch_style();
                        if(shape.paintTool!=2)plusToolSlider("Brush radius",&shape.radius,.4f,8.f,"%.2f mm",ImGuiSliderFlags_AlwaysClamp);
                    }
                    ImGui::Checkbox("Erase",&shape.erase);ImGui::SameLine();
                    if(ImGui::Checkbox("Invert",&shape.invert)){
                        if(shape.paintTool==1&&shape.fillStyle==3)shape.applyColors();
                        else if(shape.brush)shape.showPatch(shape.brush->get_facets_strict(EnforcerBlockerType(shape.invert?0:1)),-1);
                    }
                    if ((shape.paintTool == 0 || shape.paintTool == 3) && !PlusStamp::active(&shape))
                        PlusStroke::panel(*m_imgui);
                }
                PlusStamp::endScroll();
                if(!shape.patch.indices.empty()){
                    ImGui::Checkbox("Transform selection",&shape.transformPatch);
                    if(ImGui::IsItemHovered())ImGui::SetTooltip("Move, rotate or scale the visible selection before cutting. Auto Split uses the original colors.");
                }
                if (shape.mode != 7) split_surface_settings();
                if (shape.mode == 7 || shape.splitConnectors) render_after_cut(!shape.patch.indices.empty());
                bool ready=!shape.patch.indices.empty() && (shape.asParts || shape.keep[0] || shape.keep[1]);
                if(!shape.warning.empty())ImGui::TextWrapped("%s",shape.warning.c_str());
                shape.draw();
                if(shape.mode==7){
                    {
                        ImGui::Separator();
                        auto& rules = shape.colorSplit;
                        if (check("Detect protrusions",rules.detect)) shape.warning.clear();
                        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Cut protruding parts at their rim and make shallow inserts for surface details.");
                        if (rules.detect) {
                            if (plusToolSlider("Sensitivity",&rules.sensitivity,0.f,100.f,"%.0f %%")) shape.warning.clear();
                            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Higher values treat shorter protrusions as full parts.");
                        } else {
                            if (check("Full cut by default",rules.full_by_default)) shape.warning.clear();
                        }
                        if (!rules.detect && rules.full_by_default && ImGui::IsItemHovered())
                            ImGui::SetTooltip("Flat markings cut through the body. Protrusions separate at their rim.");
                        if (shape.selectedIsland >= 0 && !shape.patch.indices.empty()) {
                            const int color = shape.slot, island = shape.selectedIsland;
                            int choice = int(rules.choice(color,island));
                            const bool full = rules.resolve(color,island,shape.selectedProfile) == PlusColorSplit::Method::Full;
                            ImGui::Text("Filament %d / Region %d: %s",color,island+1,full ? "Full cut" : "Surface");
                            std::vector<std::string> options = {"Default","Surface","Full cut"};
                            m_imgui->push_multi_switch_style(m_parent.get_gizmos_manager().get_layout_scale());
                            if (m_imgui->multi_switch("##regionSplit",options,choice)) {
                                if (choice == 0) rules.overrides.erase({color,island});
                                else rules.overrides[{color,island}] = PlusColorSplit::Method(choice);
                                shape.warning.clear();
                            }
                            m_imgui->pop_multi_switch_style();
                        } else if (!shape.slots.empty()) {
                            ImGui::TextDisabled("Click one region on the model to override it.");
                        }
                        if (!rules.overrides.empty()) {
                            ImGui::Text("Region overrides: %d",int(rules.overrides.size()));
                            ImGui::SameLine();
                            if (ImGui::SmallButton("Clear overrides")) {
                                rules.overrides.clear();
                                shape.warning.clear();
                            }
                        }
                    }
                    split_surface_settings();
                    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Extra space at the bottom of a surface insert. Full cuts have no bottom.");
                    const bool blocked = shape.slots.empty() || shape.asParts || !shape.keep[0] || !shape.keep[1];
                    if (blocked)
                        ImGui::TextWrapped("%s", shape.slots.empty() ? "Paint the model before Auto Split." :
                            "Choose Objects and keep both pieces to use Auto Split.");
                    m_imgui->disabled_begin(blocked);
                    GLGizmoUtils::push_orca_button_style();
                    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding,7.f*m_parent.get_scale());
                    bool autoCut=ImGui::Button("Auto Split",ImVec2(-1,0));
                    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Auto Split can take a while on detailed or heavily painted models.");
                    ImGui::PopStyleVar();GLGizmoUtils::pop_orca_button_style();
                    m_imgui->disabled_end();
                    if(autoCut && !blocked){
                        // Render and close this ImGui frame before the progress dialog
                        // starts pumping native events. Ignore a stale tool session.
                        auto session = shape.pathRay;
                        auto mesh = vol->get_mesh_shared_ptr();
                        auto stamp = vol->mmu_segmentation_facets.timestamp();
                        auto* owner = &m_parent;
                        const int index = m_parent.get_selection().get_object_idx();
                        wxGetApp().CallAfter([session,mesh,stamp,owner,index] {
                            auto* pl = wxGetApp().plater();
                            if (!pl || pl->canvas3D() != owner || !PlusToolPanel::splitActive ||
                                plusShape.mode != 7 || plusShape.pathRay != session ||
                                index < 0 || size_t(index) >= pl->model().objects.size() ||
                                owner->get_selection().get_object_idx() != index) return;
                            auto* obj = pl->model().objects[index];
                            if (obj->volumes.size()!=1 || obj->volumes.front()->get_mesh_shared_ptr()!=mesh ||
                                obj->volumes.front()->mmu_segmentation_facets.timestamp()!=stamp) return;
                            if (!plusShape.separate(*owner,true) && plusShape.pathRay == session) {
                                owner->set_as_dirty();
                                owner->request_extra_frame();
                                if (plusShape.warning != "Auto Split cancelled.")
                                    plusNotice(wxString::FromUTF8(plusShape.warning.c_str()) +
                                        "\n\nThe original model is unchanged.", "Auto Split by Color", wxOK | wxICON_WARNING, pl);
                            }
                        });
                        GizmoImguiEnd();ImGuiWrapper::pop_toolbar_style();return;
                    }
                }
                auto action=render_actions(ready,[&]{
                    shape.colors.clear();shape.brush.reset();shape.patch={};shape.patchModel.reset();shape.warning.clear();
                    shape.selectedIsland=-1;shape.colorSplit=PlusColorSplit::Settings{};
                    shape.colorFit=PlusArea::SplitSurface{.6f,0.f,0.f,0.f,0.f};
                });
                if(action==2){GizmoImguiEnd();ImGuiWrapper::pop_toolbar_style();m_parent.reset_all_gizmos();return;}
                bool run=action==1;
                if(run){GizmoImguiEnd();ImGuiWrapper::pop_toolbar_style();shape.separate(m_parent);return;}
            }
            GizmoImguiEnd();ImGuiWrapper::pop_toolbar_style();return;
        }
        if(shape.addPin){
            render_connectors_input_window(connectors,x,y,bottom_limit);
            if(!shape.addPin)shape.endPreview(m_parent);
            shape.draw();
            if(!shape.warning.empty())ImGui::TextWrapped("%s",shape.warning.c_str());
            GizmoImguiEnd();ImGuiWrapper::pop_toolbar_style();
            return;
        }
        if(shape.supportedShape())shape.shapeControls(m_parent);
        if(shape.mode<=2){
            check(shape.mode==1?"Square":"Circle",shape.square);
            ImGui::SameLine();check("From center",shape.fromCenter);
        }
        if(shape.mode==5){
            auto* obj=shape.pathBody(m_c->selection_info()->model_object());
            if(!obj||obj->volumes.size()!=1||obj->instances.size()!=1)
                ImGui::TextWrapped("Select a single solid. Split independent parts into objects first.");
            if(!shape.pathRay && obj && obj->volumes.size()==1 && obj->instances.size()==1){
                auto* vol=obj->volumes.front();
                shape.pathRay=std::make_shared<MeshRaycaster>(vol->mesh());
                shape.pathMatrix=obj->instances.front()->get_matrix()*vol->get_matrix();
                shape.detectBox(vol->mesh().its);
            }
            shape.updatePath();
            ImGui::TextWrapped("Click on the surface. Click the first point to close.\nFor a wrap, go once around the model in order.");
            if(!shape.pathVisible)ImGui::TextUnformatted("Use a visible outline or wrap around the model once.");
            bool smoothChanged=ImGui::Checkbox("Smooth path",&shape.smoothPath);
            if(shape.smoothPath)smoothChanged|=plusToolSlider("Smoothing",&shape.smoothAmount,.05f,1.f,"%.2f",ImGuiSliderFlags_AlwaysClamp);
            if(smoothChanged){
                if(!shape.knotWorld.empty()&&shape.nodes.size()==shape.knotWorld.size())shape.anchors=shape.knotWorld;
                shape.nodes.clear();shape.knotWorld.clear();shape.node=-1;shape.nodeMoving=false;
                shape.surface.clear();shape.pins.clear();shape.selectedPin=-1;shape.updatePath();
            }
            if(shape.closed && shape.ringAxis>=0 && !shape.smoothPath){
                if(shape.ringSelection>=0 && size_t(shape.ringSelection)<shape.ringKnots.size()){
                    auto& knot=shape.ringKnots[shape.ringSelection];
                    bool change=false;
                    if(knot.curved){
                        change|=plusToolSlider("Handle in",&knot.incoming,-20.f,20.f,"%.2f mm");
                        change|=plusToolSlider("Handle out",&knot.outgoing,-20.f,20.f,"%.2f mm");
                    }
                    if(change){shape.surface.clear();shape.updatePath();}
                }
            }
        }else if(shape.mode==6){
            const auto chosen=PlusSvgLibrary::choose(PlusSvgLibrary::Filter::Svg);
            if(!chosen.empty())shape.importShape(chosen);
            if(shape.points.empty()){
                ImGui::TextUnformatted("One closed black silhouette, no holes.");
                if(ImGui::CollapsingHeader("SVG requirements")){
                    ImGui::TextUnformatted("Unite overlapping shapes. Expand strokes.\nConvert text to paths. Remove masks and effects.\nFit the artboard to the shape. Use transparency.\n400 px raster: avoid hairlines and tiny gaps.\nSimplify complex outlines before export.");
                }
            }else if(float oldWidth=shape.stencilWidth;plusToolSlider("Scale",&shape.stencilWidth,20.f,1000.f,"%.0f px")){
                Vec2d mid=shape.center();
                const double factor=double(shape.stencilWidth)/std::max(1.f,oldWidth);
                for(auto& n:shape.nodes){n.p=mid+(n.p-mid)*factor;n.in*=factor;n.out*=factor;}
                if(!shape.nodes.empty())shape.sampleNodes();
                else for(auto& p:shape.points)p=mid+(p-mid)*factor;
                shape.pins.clear();shape.selectedPin=-1;
            }
        }else ImGui::TextUnformatted("Drag to draw. Move the dots to edit.");
        if(shape.canTransform())ImGui::TextWrapped("Center: move. Red / green: scale X / Y. White square: uniform scale. Ring: rotate.");
        if(shape.mode!=5)ImGui::TextWrapped("Click edge to add. Double-click: curve / corner. Right-click: delete.");
        if(shape.mode!=5 && !shape.nodes.empty()){
            m_imgui->disabled_begin(shape.node<0 || shape.nodes.size()<=3);
            if(ImGui::Button("Delete selected point")){
                shape.nodeMoving=false;shape.changeNode(2);
                shape.pins.clear();shape.selectedPin=-1;
            }
            m_imgui->disabled_end();
        }
        bool valid=shape.valid() && (shape.mode!=5 || (shape.closed && shape.pathVisible));
        if(shape.mode==5)split_surface_settings();
        else{
            ImGui::Separator();
            m_imgui->disabled_begin(shape.limited() || !valid || !shape.keep[0] || !shape.keep[1] || shape.asParts);
            if(ImGui::Button(shape.pins.empty()&&!shape.areaEnabled?"Add connectors":"Edit connectors")){
                shape.savedPins=shape.pins;shape.selectedPin=-1;
                shape.lastRays.clear();shape.spans.clear();shape.warning.clear();shape.addPin=shape.apply(m_parent,true);
                if(!shape.addPin&&shape.warning.empty())shape.warning="Could not build the connector preview. Check the cut path.";
                m_parent.request_extra_frame();
            }
            m_imgui->disabled_end();
        }
        if(shape.limited())ImGui::TextWrapped("Keep the outside for a recess. Connectors require Through All.");
        if(shape.mode!=5||shape.splitConnectors)render_after_cut(valid);
        shape.draw();
        if(!shape.warning.empty())ImGui::TextWrapped("%s",shape.warning.c_str());
        if(!shape.points.empty() && !valid && shape.mode!=5)ImGui::TextUnformatted("Check the outline for crossing edges.");
        bool ready=valid && (shape.keep[0] || shape.keep[1]);
        const int action=render_actions(ready,[&]{shape.clear();shape.addPin=false;});
        const bool close=action==2,apply=action==1;
        GizmoImguiEnd();ImGuiWrapper::pop_toolbar_style();
        if(close)m_parent.reset_all_gizmos();
        else if(apply)plusShape.apply(m_parent);
        return;
    }
    if (m_connectors_editing) // connectors mode
        render_connectors_input_window(connectors, x, y, bottom_limit); 
    else
        render_cut_plane_input_window(connectors, x, y, bottom_limit);

    render_input_window_warning();

    GizmoImguiEnd();

    // Orca
    ImGuiWrapper::pop_toolbar_style();

    if (!m_connectors_editing) // connectors mode
        render_debug_input_window(x);
}

void GLGizmoCut3D::render_tooltip_button(float x, float y)
{
    auto shortcuts = m_connectors_editing || plusShape.addPin ? m_shortcuts_connector : m_shortcuts_cut;
    if(plusShape.selectAsset || plusShape.options.custom)
        shortcuts={{"Library","Choose an STL or closed SVG"},{"Place","Click the cut face to position the connector"}};
    else if((plusShape.addPin||m_connectors_editing)&&plusShape.options.areaFace)
        shortcuts={{"Confirm","Use the whole interface automatically"},{"Edge offset","Adjustment from a 1 mm rim"},{"Top inset","Taper towards the tip"}};
    if(plusShape.mode&&!plusShape.addPin){
        auto& sh=plusShape;
        if(sh.mode==7)shortcuts={{"Click","Select painted region"},{"Shift + click","Toggle additional colors"},{"Invert","Swap selection"}};
        else if(sh.mode==8&&sh.paintTool==1&&sh.fillStyle==3)shortcuts={{"Click","Select painted color"},{"Shift + click","Toggle additional colors"},{"Invert","Swap selection"}};
        else if(sh.mode==8)shortcuts={{sh.paintTool==1?"Click":"Drag",sh.paintTool==1?(sh.fillStyle==1?"Fill plane":sh.fillStyle==2?"Fill connected area":"Fill to edge angle"):sh.paintTool==2?"Select triangle":"Brush insert"},{"Shift","Erase instead of paint"}};
        else{
            shortcuts.clear();
            if(sh.mode==5)shortcuts={{"Click","Place surface point"},{"Click first","Close path"},{"Smooth path","Round zigzags along the surface"},{"Right-click anchor","Delete point"}};
            else if(sh.mode==6)shortcuts={{"SVG","One dark solid shape without holes"},{"Drag","Move silhouette"}};
            else shortcuts={{"Drag",sh.mode==4?"Draw lasso":"Draw shape"}};
            if(sh.mode!=5||(sh.closed&&!sh.smoothPath&&sh.ringAxis<0)){
                shortcuts.emplace_back("Double-click","Bezier / corner");
                shortcuts.emplace_back("Alt + drag","Move one handle");
                shortcuts.emplace_back(sh.mode==5?"Right-click":"Right-click / bin","Delete point");
            }
        }
    }

    GLGizmoUtils::render_tooltip_button(m_imgui, m_parent, shortcuts, x, y);
}

bool GLGizmoCut3D::is_outside_of_cut_contour(size_t idx, const CutConnectors& connectors, const Vec3d cur_pos)
{
    // check if connector pos is out of clipping plane
    if (m_c->object_clipper() && m_c->object_clipper()->is_projection_inside_cut(cur_pos) == -1) {
        m_info_stats.outside_cut_contour++;
        return true;
    }

    // check if connector bottom contour is out of clipping plane
    const CutConnector& cur_connector = connectors[idx];
    const CutConnectorShape shape = CutConnectorShape(cur_connector.attribs.shape);
    const int   sectorCount = shape == CutConnectorShape::Triangle  ? 3 :
                              shape == CutConnectorShape::Square    ? 4 :
                              shape == CutConnectorShape::Circle    ? 60: // supposably, 60 points are enough for conflict detection
                              shape == CutConnectorShape::Hexagon   ? 6 : 1 ;

    indexed_triangle_set mesh;
    auto& vertices = mesh.vertices;
    vertices.reserve(sectorCount + 1);

    float fa = 2 * PI / sectorCount;
    auto vec = Eigen::Vector2f(0, cur_connector.radius);
    for (float angle = 0; angle < 2.f * PI; angle += fa) {
        Vec2f p = Eigen::Rotation2Df(angle) * vec;
        vertices.emplace_back(Vec3f(p(0), p(1), 0.f));
    }
    its_transform(mesh, translation_transform(cur_pos) * m_rotation_m);

    for (const Vec3f& vertex : vertices) {
        if (m_c->object_clipper()) {
            int contour_idx = m_c->object_clipper()->is_projection_inside_cut(vertex.cast<double>());
            bool is_invalid = (contour_idx == -1);
            if (m_part_selection.valid() && ! is_invalid) {
                assert(contour_idx >= 0);
                const std::vector<size_t>& ignored = *(m_part_selection.get_ignored_contours_ptr());
                is_invalid = (std::find(ignored.begin(), ignored.end(), size_t(contour_idx)) != ignored.end());
            }
            if (is_invalid) {
                m_info_stats.outside_cut_contour++;
                return true;
            }
        }
    }

    return false;
}

bool GLGizmoCut3D::is_conflict_for_connector(size_t idx, const CutConnectors& connectors, const Vec3d cur_pos)
{
    if (is_outside_of_cut_contour(idx, connectors, cur_pos))
        return true;

    const CutConnector& cur_connector = connectors[idx];    

    const Transform3d matrix = translation_transform(cur_pos) * m_rotation_m *
                               scale_transform(Vec3f(cur_connector.radius, cur_connector.radius, cur_connector.height).cast<double>());
    const BoundingBoxf3 cur_tbb = m_shapes[cur_connector.attribs].model.get_bounding_box().transformed(matrix);

    // check if connector's bounding box is inside the object's bounding box
    if (!m_bounding_box.contains(cur_tbb)) {
        m_info_stats.outside_bb++;
        return true;
    }

    // check if connectors are overlapping 
    for (size_t i = 0; i < connectors.size(); ++i) {
        if (i == idx)
            continue;
        const CutConnector& connector = connectors[i];

        if ((connector.pos - cur_connector.pos).norm() < double(connector.radius + cur_connector.radius)) {
            m_info_stats.is_overlap = true;
            return true;
        }
    }

    return false;
}

void GLGizmoCut3D::check_and_update_connectors_state()
{
    m_info_stats.invalidate();
    m_invalid_connectors_idxs.clear();
    if (CutMode(m_mode) != CutMode::cutPlanar) return;
    const ModelObject* mo = m_c->selection_info()->model_object();
    auto inst_id = m_c->selection_info()->get_active_instance();
    if (inst_id < 0)
        return;
    const CutConnectors& connectors = mo->cut_connectors;
    const ModelInstance* mi = mo->instances[inst_id];
    const Vec3d& instance_offset = mi->get_offset();
    const double sla_shift       = double(m_c->selection_info()->get_sla_shift());

     for (size_t i = 0; i < connectors.size(); ++i) {
        const CutConnector& connector = connectors[i];
        Vec3d pos = connector.pos + instance_offset + sla_shift * Vec3d::UnitZ(); // recalculate connector position to world position
        if (is_conflict_for_connector(i, connectors, pos))
            m_invalid_connectors_idxs.emplace_back(i);
     }
}

void GLGizmoCut3D::toggle_model_objects_visibility()
{
    bool has_active_volume = false;
    std::vector<std::shared_ptr<SceneRaycasterItem>>* raycasters = m_parent.get_raycasters_for_picking(SceneRaycaster::EType::Volume);
    for (const std::shared_ptr<SceneRaycasterItem> &raycaster : *raycasters)
        if (raycaster->is_active()) {
            has_active_volume = true;
            break;
        }

    if (m_part_selection.valid() && has_active_volume)
        m_parent.toggle_model_objects_visibility(false);
    else if (!m_part_selection.valid() && !has_active_volume) {
        const Selection& selection = m_parent.get_selection();
        const ModelObjectPtrs& model_objects = selection.get_model()->objects;
        if(selection.get_object_idx()>=0 && size_t(selection.get_object_idx())<model_objects.size())
            m_parent.toggle_model_objects_visibility(true, model_objects[selection.get_object_idx()], selection.get_instance_idx());        
    }
}

void GLGizmoCut3D::render_connectors()
{
    ::glEnable(GL_DEPTH_TEST);

    if (cut_line_processing() ||
        CutMode(m_mode) != CutMode::cutPlanar ||
        m_connector_mode == CutConnectorMode::Auto || !m_c->selection_info())
        return;

    const ModelObject* mo = m_c->selection_info()->model_object();
    auto inst_id = m_c->selection_info()->get_active_instance();
    if (inst_id < 0)
        return;
    const CutConnectors& connectors = mo->cut_connectors;
    if (connectors.size() != m_selected.size()) {
        // #ysFIXME
        clear_selection();
        m_selected.resize(connectors.size(), false);
    }

    ColorRGBA render_color = CONNECTOR_DEF_COLOR;

    const ModelInstance* mi = mo->instances[inst_id];
    const Vec3d& instance_offset = mi->get_offset();
    const double sla_shift       = double(m_c->selection_info()->get_sla_shift());

    const bool looking_forward = is_looking_forward();

    for (size_t i = 0; i < connectors.size(); ++i) {
        const CutConnector& connector = connectors[i];

        float height = connector.height;
        // recalculate connector position to world position
        Vec3d pos = connector.pos + instance_offset + sla_shift * Vec3d::UnitZ();

        // First decide about the color of the point.
        assert(std::is_sorted(m_invalid_connectors_idxs.begin(), m_invalid_connectors_idxs.end()));
        const bool conflict_connector = std::binary_search(m_invalid_connectors_idxs.begin(), m_invalid_connectors_idxs.end(), i);
        if (conflict_connector)
            render_color = CONNECTOR_ERR_COLOR;
        else // default connector color
            render_color = connector.attribs.type == CutConnectorType::Dowel ? DOWEL_COLOR          : PLAG_COLOR;

        if (!m_connectors_editing)
            render_color = CONNECTOR_ERR_COLOR;
        else if (size_t(m_hover_id - m_connectors_group_id) == i)
            render_color = conflict_connector ? HOVERED_ERR_COLOR :
                           connector.attribs.type == CutConnectorType::Dowel ? HOVERED_DOWEL_COLOR  : HOVERED_PLAG_COLOR;
        else if (m_selected[i])
            render_color = connector.attribs.type == CutConnectorType::Dowel ? SELECTED_DOWEL_COLOR : SELECTED_PLAG_COLOR;

        const Camera& camera = wxGetApp().plater()->get_camera();
        if (connector.attribs.type  == CutConnectorType::Dowel &&
            connector.attribs.style == CutConnectorStyle::Prism) {
            if (m_connectors_editing) {
                height = 0.05f;
                if (!looking_forward)
                    pos += 0.05 * m_clp_normal;
            }
            else {
                if (looking_forward)
                    pos -= static_cast<double>(height) * m_clp_normal;
                else
                    pos += static_cast<double>(height) * m_clp_normal;
                height *= 2;
            }
        }
        else if (!looking_forward)
            pos += 0.05 * m_clp_normal;

        const Transform3d view_model_matrix = camera.get_view_matrix() * translation_transform(pos) * m_rotation_m *
                                              rotation_transform(-connector.z_angle * Vec3d::UnitZ()) *
                                              scale_transform(Vec3f(connector.radius, connector.radius, height).cast<double>());

        if(m_connectors_editing&&m_selected[i]&&!conflict_connector)PlusShapeCut::activePin(pos,camera);
        if(i<plusShape.planePins.size()&&plusShape.planePins[i].special()&&connector.attribs.type==CutConnectorType::Plug){
            auto mesh=PlusShapeCut::unitPin(plusShape.planePins[i],std::max(.01f,connector.radius),std::max(.01f,connector.height),0,false);
            for(auto& p:mesh.vertices)p.z()+=.5f;
            GLModel preview;preview.init_from(mesh);render_model(preview,render_color,view_model_matrix);
        }else render_model(m_shapes[connector.attribs].model, render_color, view_model_matrix);
    }
}

bool GLGizmoCut3D::can_perform_cut() const
{
    if (CutMode(m_mode) == CutMode::cutPlanar && plusShape.breakaway.enabled)
        return plusShape.breakaway_ready && !m_connectors_editing && !m_part_selection.valid() &&
               m_c->selection_info() && plusShape.accepts_breakaway(m_c->selection_info()->model_object(), m_rotation_m);
    if (! m_invalid_connectors_idxs.empty() || (!m_keep_upper && !m_keep_lower) || m_connectors_editing)
        return false;

    if (CutMode(m_mode) == CutMode::cutTongueAndGroove)
        return has_valid_groove();

    if (m_part_selection.valid())
        return ! m_part_selection.is_one_object();

    return true;
}

bool GLGizmoCut3D::has_valid_groove() const
{
    if (CutMode(m_mode) != CutMode::cutTongueAndGroove)
        return true;

    const float flaps_width = -2.f * m_groove.depth / tan(m_groove.flaps_angle);
    if (flaps_width > m_groove.width)
        return false;

    const Selection& selection  = m_parent.get_selection();
    const auto&list = selection.get_volume_idxs();
    // is more volumes selected?
    if (list.empty())
        return false;

    const Transform3d cp_matrix = translation_transform(m_plane_center) * m_rotation_m;

    for (size_t id = 0; id < m_groove_vertices.size(); id += 2) {
        const Vec3d beg = cp_matrix * m_groove_vertices[id];
        const Vec3d end = cp_matrix * m_groove_vertices[id + 1];

        bool intersection = false;
        for (const unsigned int volume_idx : list) {
            const GLVolume* glvol = selection.get_volume(volume_idx);
            if (!glvol->is_modifier && 
                glvol->mesh_raycaster->intersects_line(beg, end - beg, glvol->world_matrix())) {
                intersection = true;
                break;
            }
        }
        if (!intersection)
            return false;
    }

    return true;
}

bool GLGizmoCut3D::has_valid_contour() const
{
    const auto clipper = m_c->object_clipper();
    return clipper && clipper->has_valid_contour();
}

void GLGizmoCut3D::apply_connectors_in_model(ModelObject* mo, int &dowels_count)
{
    if (CutMode(m_mode) == CutMode::cutTongueAndGroove)
        return;
    if (m_connector_mode == CutConnectorMode::Manual) {
        clear_selection();

        for (CutConnector&connector : mo->cut_connectors) {
            connector.rotation_m = m_rotation_m;

            if (connector.attribs.type == CutConnectorType::Dowel) {
                if (connector.attribs.style == CutConnectorStyle::Prism)
                    connector.height *= 2;
                dowels_count ++;
            }
            else {
                // calculate shift of the connector center regarding to the position on the cut plane
                connector.pos += m_cut_normal * 0.5 * double(connector.height);
            }
        }
        apply_cut_connectors(mo, _u8L("Connector"));
    }
}

Transform3d GLGizmoCut3D::get_cut_matrix(const Selection& selection)
{
    const int instance_idx = selection.get_instance_idx();
    const int object_idx = selection.get_object_idx();
    ModelObject* mo = selection.get_model()->objects[object_idx];
    if (!mo)
        return Transform3d::Identity();

    // m_cut_z is the distance from the bed. Subtract possible SLA elevation.
    const double sla_shift_z = selection.get_first_volume()->get_sla_shift_z();

    const Vec3d instance_offset = mo->instances[instance_idx]->get_offset();
    Vec3d cut_center_offset = m_plane_center - instance_offset;
    cut_center_offset[Z] -= sla_shift_z;

    return translation_transform(cut_center_offset) * m_rotation_m;
}

void update_object_cut_id(CutObjectBase& cut_id, ModelObjectCutAttributes attributes, const int dowels_count)
{
    // we don't save cut information, if result will not contains all parts of initial object
    if (!attributes.has(ModelObjectCutAttribute::KeepUpper) ||
        !attributes.has(ModelObjectCutAttribute::KeepLower) ||
        attributes.has(ModelObjectCutAttribute::InvalidateCutInfo))
        return;

    if (cut_id.id().invalid())
        cut_id.init();
    // increase check sum, if it's needed
    {
        int cut_obj_cnt = -1;
        if (attributes.has(ModelObjectCutAttribute::KeepUpper))    cut_obj_cnt++;
        if (attributes.has(ModelObjectCutAttribute::KeepLower))    cut_obj_cnt++;
        if (attributes.has(ModelObjectCutAttribute::CreateDowels)) cut_obj_cnt+= dowels_count;
        if (cut_obj_cnt > 0)
            cut_id.increase_check_sum(size_t(cut_obj_cnt));
    }
}

static void check_objects_after_cut(const ModelObjectPtrs& objects)
{
    std::vector<std::string> err_objects_names;
    for (const ModelObject* object : objects) {
        std::vector<std::string> connectors_names;
        connectors_names.reserve(object->volumes.size());
        for (const ModelVolume* vol : object->volumes)
            if (vol->cut_info.is_connector)
                connectors_names.push_back(vol->name);
        const size_t connectors_count = connectors_names.size();
        sort_remove_duplicates(connectors_names);
        if (connectors_count != connectors_names.size())
            err_objects_names.push_back(object->name);
    }
    if (err_objects_names.empty())
        return;

    wxString names = from_u8(err_objects_names[0]);
    for (size_t i = 1; i < err_objects_names.size(); i++)
        names += ", " + from_u8(err_objects_names[i]);
    WarningDialog(wxGetApp().plater(), format_wxstr(_L_PLURAL("Object (%1%) has duplicated connectors. "
                                "Some connectors may be missing in slicing result.\n"
                                "Please report to the OrcaSlicer team in which scenario this issue happened.\n"
                                "Thank you.",
                                "Objects (%1%) have duplicated connectors. "
                                "Some connectors may be missing in slicing result.\n"
                                "Please report to the OrcaSlicer team in which scenario this issue happened.\n"
                                "Thank you.", unsigned(err_objects_names.size())), names)).ShowModal();
}

void synchronize_model_after_cut(Model& model, const CutObjectBase& cut_id)
{
    for (ModelObject* obj : model.objects)
        if (obj->is_cut() && obj->cut_id.has_same_id(cut_id) && !obj->cut_id.is_equal(cut_id))
            obj->cut_id.copy(cut_id);
}

// Cut::perform_with_plane bakes the selected instance's orientation and scale
// into the parts, leaving Z translation on the instance. Move the physical top,
// even when the user has flipped the plane or the source was previously cut.
static bool prepare_breakaway_stack(ModelObject &stack, int instance, double plane_z,
                                    const Breakaway::Settings &settings)
{
    if (stack.volumes.empty() || instance < 0 || size_t(instance) >= stack.instances.size())
        return false;
    const double height = plane_z - stack.instance_bounding_box(instance, true).min.z();
    bool lower = false, upper = false;
    for (auto *volume : stack.volumes) {
        const auto &mesh = volume->mesh();
        if (mesh.empty() || its_num_open_edges(mesh.its) != 0)
            return false;
        const auto box = mesh.transformed_bounding_box(volume->get_matrix());
        if (box.min.z() >= plane_z - EPSILON && box.max.z() > plane_z + EPSILON) {
            volume->translate(0., 0., settings.height);
            upper = true;
        } else if (box.max.z() <= plane_z + EPSILON && box.min.z() < plane_z - EPSILON)
            lower = true;
        else
            return false;
    }
    if (!lower || !upper || height <= EPSILON)
        return false;
    stack.invalidate_cut();
    stack.invalidate_bounding_box();
    Breakaway::assign(stack, settings, {height});
    return true;
}

void GLGizmoCut3D::perform_cut(const Selection& selection)
{
    if (!can_perform_cut())
        return;
    const int instance_idx = selection.get_instance_idx();
    const int object_idx = selection.get_object_idx();

    wxCHECK_RET(instance_idx >= 0 && object_idx >= 0, "GLGizmoCut: Invalid object selection");

    Plater* plater = wxGetApp().plater();
    ModelObject* mo = plater->model().objects[object_idx];
    if (!mo)
        return;

    if (CutMode(m_mode) == CutMode::cutPlanar && plusShape.breakaway.enabled) {
        // Work on Cut's private copy until both halves are closed and the
        // interface is ready. A failed cut must leave the original intact.
        const bool keep_painting = wxGetApp().app_config->get_bool("keep_painting");
        const auto flags = ModelObjectCutAttribute::KeepUpper | ModelObjectCutAttribute::KeepLower |
                           ModelObjectCutAttribute::KeepAsParts | only_if(keep_painting, ModelObjectCutAttribute::KeepPaint);
        const double z = get_cut_matrix(selection).translation().z();
        Cut cut(mo, instance_idx, translation_transform(Vec3d(0., 0., z)), flags);
        ModelObjectPtrs result;
        try {
            wxBusyCursor wait;
            result = cut.perform_with_plane();
            if (result.size() != 1 || !prepare_breakaway_stack(*result.front(), instance_idx, z, plusShape.breakaway))
                result.clear();
        } catch (const std::exception &) {
            result.clear();
        }
        if (result.empty()) {
            plusNotice(_L("Breakaway requires a cut through closed solids. Check the mesh and cut position."), _L("Breakaway"));
            return;
        }
        m_parent.reset_all_gizmos();
        Plater::TakeSnapshot snapshot(plater, _u8L("Breakaway cut"));
        plater->apply_cut_object_to_model(object_idx, result);
        return;
    }

    // deactivate CutGizmo and than perform a cut
    auto extras=plusShape.planePins;
    auto planned=mo->cut_connectors;
    const bool fullFace=plusShape.areaEnabled&&CutMode(m_mode)==CutMode::cutPlanar;
    if(fullFace){
        if(!planned.empty()||m_keep_as_parts||!m_keep_upper||!m_keep_lower){Slic3r::GUI::plusNotice("Keep both parts and remove other pins.","Surface");return;}
        const auto& q=plusShape.options;
        Vec3d center=get_cut_matrix(selection).translation();
        planned.emplace_back(center,m_rotation_m,1.f,q.depth,q.clearance,q.depthGap,0.f,
            CutConnectorAttributes(CutConnectorType::Plug,CutConnectorStyle::Prism,CutConnectorShape::Circle));
        extras={q};
    }
    std::map<std::string,PlusShapeCut::Pin> assigned;
    for(size_t k=0;k<extras.size()&&k<planned.size();++k){
        auto& c=planned[k];auto& q=extras[k];
        if(!q.special()||c.attribs.type!=CutConnectorType::Plug)continue;
        q.diameter=2*c.radius;q.depth=c.height;q.depthGap=c.height_tolerance;q.clearance=c.radius_tolerance;
        if(q.areaFace){
            if(mo->volumes.size()!=1||planned.size()!=1||CutMode(m_mode)!=CutMode::cutPlanar){
                Slic3r::GUI::plusNotice("Area needs a single solid for Planar cut.","Surface");return;
            }
            try{
                auto mesh=mo->volumes.front()->mesh();
                Transform3d pose=translation_transform(c.pos)*m_rotation_m*rotation_transform(-c.z_angle*Vec3d::UnitZ());
                mesh.transform(pose.inverse()*mo->instances[instance_idx]->get_transformation().get_matrix_no_offset()*mo->volumes.front()->get_matrix(),true);
                auto sections=slice_mesh_ex(mesh.its,std::vector<float>{0.f});
                auto generate=[&](bool socket){
                    double gap=socket?q.clearance:0.,overlap=socket?CONNECTOR_HOLE_OVERLAP:0.;
                    double depth=q.depth+(socket?q.depthGap:0.);
                    auto shape=q.thinWalls?PlusArea::thinWall(sections.at(0),q.inset,q.clearance,overlap,depth,socket):PlusArea::loft(sections.at(0),q.inset-gap,q.loft,overlap,depth);
                    TriangleMesh probe(shape);
                    if(MeshBoolean::cgal::does_self_intersect(probe))throw std::runtime_error("Self intersection");
                    if(!q.thinWalls || !socket){
                        MeshBoolean::cgal::minus(probe,mesh);
                        if(!probe.empty())throw std::runtime_error("Not enough material");
                    }
                    for(auto& p:shape.vertices){
                        p.x()/=float(c.radius+gap);p.y()/=float(c.radius+gap);
                        p.z()=float((p.z()+overlap)/(depth+overlap)-.5);
                    }
                    return std::make_shared<indexed_triangle_set>(std::move(shape));
                };
                q.facePlug=generate(false);q.faceHole=generate(true);
            }catch(const std::exception&){
                Slic3r::GUI::plusNotice(q.thinWalls?"Cut through a hollow section. Check the lip width and height.":"Check wall thickness and offset. Reduce depth or top inset.","Surface");return;
            }
        }
        if(q.threaded&&(c.height<1.5*q.pitch||c.height>60*q.pitch||q.threadDepth>=.45*c.radius)){
            Slic3r::GUI::plusNotice("Adjust thread depth or pitch. Use 1.5 to 60 turns and a thread depth below 45% of radius.","Thread");return;
        }
    }
    const bool showCuts=plusShape.showCuts && !m_keep_as_parts;
    m_parent.reset_all_gizmos();

    // perform cut
    {
        Plater::TakeSnapshot snapshot(wxGetApp().plater(), _u8L("Cut by Plane"));

        // This shall delete the part selection class and deallocate the memory.
        ScopeGuard part_selection_killer([this]() { m_part_selection = PartSelection(); });

        const bool cut_with_groove = CutMode(m_mode) == CutMode::cutTongueAndGroove;
        if(fullFace)mo->cut_connectors=planned;
        const bool cut_by_contour = !cut_with_groove && m_part_selection.valid();

        ModelObject* cut_mo = cut_by_contour ? m_part_selection.model_object() : nullptr;
        if (cut_mo)
            cut_mo->cut_connectors = mo->cut_connectors;
        else
            cut_mo = mo;

        int dowels_count = 0;
        const bool has_connectors = !mo->cut_connectors.empty();
        // update connectors pos as offset of its center before cut performing
        apply_connectors_in_model(cut_mo , dowels_count);
        if(has_connectors&&cut_mo->volumes.size()>=extras.size()&&m_connector_mode==CutConnectorMode::Manual){
            size_t start=cut_mo->volumes.size()-extras.size();
            for(size_t k=0;k<extras.size();++k)if(extras[k].special()){
                auto* v=cut_mo->volumes[start+k];
                // New connectors are marked processed only inside CutUtils.
                if(v->cut_info.is_connector&&!v->cut_info.is_processed&&v->cut_info.connector_type==CutConnectorType::Plug)assigned.emplace(v->name,extras[k]);
            }
        }

        wxBusyCursor wait;

        const bool keep_painting = GUI::wxGetApp().app_config->get_bool("keep_painting");
        ModelObjectCutAttributes attributes = only_if(has_connectors ? true : m_keep_upper, ModelObjectCutAttribute::KeepUpper) |
                                              only_if(has_connectors ? true : m_keep_lower, ModelObjectCutAttribute::KeepLower) |
                                              only_if(has_connectors ? false : m_keep_as_parts, ModelObjectCutAttribute::KeepAsParts) |
                                              only_if(showCuts || m_place_on_cut_upper, ModelObjectCutAttribute::PlaceOnCutUpper) |
                                              only_if(showCuts || m_place_on_cut_lower, ModelObjectCutAttribute::PlaceOnCutLower) |
                                              only_if(showCuts || m_rotate_upper, ModelObjectCutAttribute::FlipUpper) |
                                              only_if(showCuts || m_rotate_lower, ModelObjectCutAttribute::FlipLower) |
                                              only_if(dowels_count > 0, ModelObjectCutAttribute::CreateDowels) |
                                              only_if(!has_connectors && !cut_with_groove && cut_mo->cut_id.id().invalid(), ModelObjectCutAttribute::InvalidateCutInfo) |
                                              only_if(keep_painting, ModelObjectCutAttribute::KeepPaint);

        // update cut_id for the cut object in respect to the attributes
        update_object_cut_id(cut_mo->cut_id, attributes, dowels_count);

        Cut cut(cut_mo, instance_idx, get_cut_matrix(selection), attributes);
        const ModelObjectPtrs& new_objects = cut_by_contour    ? cut.perform_by_contour(mo, m_part_selection.get_cut_parts(), dowels_count):
                                             cut_with_groove   ? cut.perform_with_groove(m_groove, m_rotation_m, m_groove_count, m_groove_gap, m_radius) :
                                                                 cut.perform_with_plane();
        for(auto* obj:new_objects)for(auto* vol:obj->volumes){
            if(!vol->is_cut_connector())continue;
            auto found=assigned.find(vol->name);if(found==assigned.end())continue;
            auto& q=found->second;bool hole=vol->is_negative_volume();
            double overlap=hole?CONNECTOR_HOLE_OVERLAP:0.;
            auto mesh=PlusShapeCut::unitPin(q,q.diameter*.5+(hole?q.clearance:0.),q.depth+(hole?q.depthGap:0.)+overlap,overlap,hole);
            vol->set_mesh(TriangleMesh(std::move(mesh)));vol->calculate_convex_hull();obj->invalidate_bounding_box();
        }
        // Native negative connectors are otherwise only subtracted at slice time.
        // Bake sockets for single-body results, preserving painting and falling
        // back to the original modifier if the Boolean cannot be validated.
        for(auto* obj:new_objects){
            ModelVolume* body=nullptr;int count=0;
            for(auto* v:obj->volumes)if(v->is_model_part()&&!v->is_cut_connector()){body=v;++count;}
            if(count!=1||!body||body->emboss_shape)continue;
            for(size_t j=obj->volumes.size();j-->0;){
                auto* socket=obj->volumes[j];
                if(!socket->is_cut_connector()||!socket->is_negative_volume())continue;
                try{
                    auto mesh=body->mesh(),hole=socket->mesh();
                    hole.transform(body->get_matrix().inverse()*socket->get_matrix(),true);
                    double before=its_volume(mesh.its);
                    MeshBoolean::cgal::minus(mesh,hole);
                    if(mesh.empty()||its_num_open_edges(mesh.its)||its_volume(mesh.its)<=0||its_volume(mesh.its)>=before||
                       MeshBoolean::cgal::does_self_intersect(mesh))continue;
                    auto saved=body->save_painting();
                    body->reset_extra_facets();body->set_mesh(std::move(mesh));body->calculate_convex_hull();
                    body->restore_painting(saved);obj->delete_volume(j);obj->invalidate_bounding_box();
                }catch(const std::exception&){BOOST_LOG_TRIVIAL(warning)<<"Orca PLUS: socket Boolean failed";}
            }
        }
        // fix_non_manifold_edges
        {
            bool is_showed_dialog = false;
            bool user_fix_model   = false;
            for (size_t i = 0; i < new_objects.size(); i++) {
                for (size_t j = 0; j < new_objects[i]->volumes.size(); j++) {
                    if (its_num_open_edges(new_objects[i]->volumes[j]->mesh().its) > 0) {
                        if (!is_showed_dialog) {
                            is_showed_dialog = true;
                            MessageDialog dlg(nullptr, _L("Non-manifold edges be caused by cut tool: do you want to fix now\?"), "", wxYES | wxCANCEL);
                            int           ret = dlg.ShowModal();
                            if (ret == wxID_YES) {
                                user_fix_model = true;
                            }
                        }
                        if (!user_fix_model) {
                            break;
                        }
                        // model_name
                        std::vector<std::string> succes_models;
                        // model_name     failing reason
                        std::vector<std::pair<std::string, std::string>> failed_models;
                        auto                                             plater = wxGetApp().plater();
                        auto fix_and_update_progress = [keep_painting](ModelObject *model_object, const int vol_idx, const std::string &model_name, ProgressDialog &progress_dlg,
                                                                      std::vector<std::string> &succes_models, std::vector<std::pair<std::string, std::string>> &failed_models) {
                            wxString msg = _L("Repairing model object");
                            msg += ": " + from_u8(model_name) + "\n";
                            std::string res;
                            if (!fix_model_with_cgal_gui(*model_object, vol_idx, progress_dlg, msg, res, keep_painting)) return false;
                            return true;
                        };
                        ProgressDialog progress_dlg(_L("Repairing model object"), "", 100, find_toplevel_parent(plater), wxPD_AUTO_HIDE | wxPD_APP_MODAL | wxPD_CAN_ABORT, true);

                        auto model_name = new_objects[i]->name;
                        if (!fix_and_update_progress(new_objects[i], j, model_name, progress_dlg, succes_models, failed_models)) {
                            BOOST_LOG_TRIVIAL(error) << __FUNCTION__ << "run fix_and_update_progress error";
                        };
                    };
                }
            }
        }
        check_objects_after_cut(new_objects);

        // save cut_id to post update synchronization
        const CutObjectBase cut_id = cut_mo->cut_id;

        // update cut results on plater and in the model 
        plater->apply_cut_object_to_model(object_idx, new_objects);

        synchronize_model_after_cut(plater->model(), cut_id);
    }
}

// Unprojects the mouse position on the mesh and saves hit point and normal of the facet into pos_and_normal
// Return false if no intersection was found, true otherwise.
bool GLGizmoCut3D::unproject_on_cut_plane(const Vec2d& mouse_position, Vec3d& pos, Vec3d& pos_world, bool respect_contours/* = true*/)
{
    const float sla_shift = m_c->selection_info()->get_sla_shift();

    const ModelObject* mo = m_c->selection_info()->model_object();
    const ModelInstance* mi = mo->instances[m_c->selection_info()->get_active_instance()];
    const Camera& camera = wxGetApp().plater()->get_camera();

    // Calculate intersection with the clipping plane.
    auto* clipper=m_c->object_clipper();
    const ClippingPlane* cp = clipper ? clipper->get_clipping_plane(true) : nullptr;
    if(!cp)return false;
    Vec3d point;
    Vec3d direction;
    Vec3d hit;
    MeshRaycaster::line_from_mouse_pos(mouse_position, Transform3d::Identity(), camera, point, direction);
    Vec3d normal = -cp->get_normal().cast<double>();
    double den = normal.dot(direction);
    if (den != 0.) {
        double t = (-cp->get_offset() - normal.dot(point))/den;
        hit = (point + t * direction);
    } else
        return false;

    // Now check if the hit is not obscured by a selected part on this side of the plane.
    // FIXME: This would be better solved by remembering which contours are active. We will
    // probably need that anyway because there is not other way to find out which contours
    // to render. If you want to uncomment it, fix it first. It does not work yet.
    /*for (size_t id = 0; id < m_part_selection.parts.size(); ++id) {
        if (! m_part_selection.parts[id].selected) {
            Vec3f pos, normal;
            const ModelObject* model_object = m_part_selection.model_object;
            const Vec3d volume_offset = m_part_selection.model_object->volumes[id]->get_offset();
            Transform3d tr = model_object->instances[m_part_selection.instance_idx]->get_matrix() * model_object->volumes[id]->get_matrix();
            if (m_part_selection.parts[id].raycaster.unproject_on_mesh(mouse_position, tr, camera, pos, normal))
                return false;
        }
    }*/

    if (respect_contours)
    {
        // Do not react to clicks outside a contour (or inside a contour that is ignored)
        int cont_id = clipper->is_projection_inside_cut(hit);
        if (cont_id == -1)
            return false;
        if (m_part_selection.valid()) {
            const std::vector<size_t>& ign = *m_part_selection.get_ignored_contours_ptr();
            if (std::find(ign.begin(), ign.end(), cont_id) != ign.end())
                return false;
        }    
    }
    

    // recalculate hit to object's local position
    Vec3d hit_d = hit;
    hit_d -= mi->get_offset();
    hit_d[Z] -= sla_shift;

    // Return both the point and the facet normal.
    pos = hit_d;
    pos_world = hit;

    return true; 
}

void GLGizmoCut3D::clear_selection()
{
    m_selected.clear();
    m_selected_count = 0;
}

void GLGizmoCut3D::reset_connectors()
{
    m_c->selection_info()->model_object()->cut_connectors.clear();
    plusShape.planePins.clear();plusShape.areaEnabled=false;plusShape.options.areaFace=false;
    update_raycasters_for_picking();
    clear_selection();
    check_and_update_connectors_state();
}

void GLGizmoCut3D::init_connector_shapes()
{
    for (const CutConnectorType& type : {CutConnectorType::Dowel, CutConnectorType::Plug, CutConnectorType::Snap})
        for (const CutConnectorStyle& style : {CutConnectorStyle::Frustum, CutConnectorStyle::Prism}) {
            if (type == CutConnectorType::Dowel && style == CutConnectorStyle::Frustum)
                continue;
            for (const CutConnectorShape& shape : {CutConnectorShape::Circle, CutConnectorShape::Hexagon, CutConnectorShape::Square, CutConnectorShape::Triangle}) {
                if (type == CutConnectorType::Snap && shape != CutConnectorShape::Circle)
                    continue;
                const CutConnectorAttributes attribs = { type, style, shape };
                indexed_triangle_set its = get_connector_mesh(attribs);
                m_shapes[attribs].model.init_from(its);
                m_shapes[attribs].mesh_raycaster = std::make_unique<MeshRaycaster>(std::make_shared<const TriangleMesh>(std::move(its)));
            }
        }
}

void GLGizmoCut3D::update_connector_shape()
{
    CutConnectorAttributes attribs = { m_connector_type, CutConnectorStyle(m_connector_style), CutConnectorShape(m_connector_shape_id) };

    if (m_connector_type == CutConnectorType::Snap) {
        indexed_triangle_set its = get_connector_mesh(attribs);
        m_shapes[attribs].reset();
        m_shapes[attribs].model.init_from(its);
        m_shapes[attribs].mesh_raycaster = std::make_unique<MeshRaycaster>(std::make_shared<const TriangleMesh>(std::move(its)));

        //const indexed_triangle_set its = get_connector_mesh(attribs);
        //m_connector_mesh.clear();
        //m_connector_mesh = TriangleMesh(its);
    }


}

bool GLGizmoCut3D::cut_line_processing() const
{
    return !m_line_beg.isApprox(Vec3d::Zero());
}

void GLGizmoCut3D::discard_cut_line_processing()
{
    m_line_beg = m_line_end = Vec3d::Zero();
}

bool GLGizmoCut3D::process_cut_line(SLAGizmoEventType action, const Vec2d& mouse_position)
{
    const Camera& camera = wxGetApp().plater()->get_camera();

    Vec3d pt;
    Vec3d dir;
    MeshRaycaster::line_from_mouse_pos(mouse_position, Transform3d::Identity(), camera, pt, dir);
    dir.normalize();
    pt += dir; // Move the pt along dir so it is not clipped.

    if (action == SLAGizmoEventType::LeftDown && !cut_line_processing()) {
        m_line_beg = pt;
        m_line_end = pt;
        on_unregister_raycasters_for_picking();
        return true;
    }

    if (cut_line_processing()) {
        if (CutMode(m_mode) == CutMode::cutTongueAndGroove)
            m_groove_editing = true;
        reset_cut_by_contours();

        m_line_end = pt;
        if (action == SLAGizmoEventType::LeftDown || action == SLAGizmoEventType::LeftUp) {
            Vec3d line_dir = m_line_end - m_line_beg;
            if (line_dir.norm() < 3.0)
                return true;

            Vec3d cross_dir = line_dir.cross(dir).normalized();
            Eigen::Quaterniond q;
            Transform3d m = Transform3d::Identity();
            m.matrix().block(0, 0, 3, 3) = q.setFromTwoVectors(Vec3d::UnitZ(), cross_dir).toRotationMatrix();

            const Vec3d new_plane_center = m_bb_center + cross_dir * cross_dir.dot(pt - m_bb_center);
            // update transformed bb
            const auto new_tbb = transformed_bounding_box(new_plane_center, m);
            const GLVolume* first_volume = m_parent.get_selection().get_first_volume();
            Vec3d instance_offset = first_volume->get_instance_offset();
            instance_offset[Z] += first_volume->get_sla_shift_z();

            const Vec3d trans_center_pos = m.inverse() * (new_plane_center - instance_offset) + new_tbb.center();
            if (new_tbb.contains(trans_center_pos)) {
                Plater::TakeSnapshot snapshot(wxGetApp().plater(), _u8L("Cut by line"), UndoRedo::SnapshotType::GizmoAction);
                m_transformed_bounding_box = new_tbb;
                set_center(new_plane_center);
                m_start_dragging_m = m_rotation_m = m;
                m_ar_plane_center = m_plane_center;
            }

            m_angle_arc.reset();
            discard_cut_line_processing();

            if (CutMode(m_mode) == CutMode::cutTongueAndGroove) {
                m_groove_editing = false;
                reset_cut_by_contours();
            }
        }
        else if (action == SLAGizmoEventType::Moving)
            this->set_dirty();
        return true;
    }
    return false;
}

bool GLGizmoCut3D::add_connector(CutConnectors& connectors, const Vec2d& mouse_position)
{
    if (!m_connectors_editing)
        return false;

    Vec3d pos;
    Vec3d pos_world;
    if (unproject_on_cut_plane(mouse_position.cast<double>(), pos, pos_world)) {
        Plater::TakeSnapshot snapshot(wxGetApp().plater(), _u8L("Add connector"), UndoRedo::SnapshotType::GizmoAction);
        unselect_all_connectors();

        connectors.emplace_back(pos, m_rotation_m,
                                m_connector_size * 0.5f, m_connector_depth_ratio,
                                m_connector_size_tolerance * 0.5f, m_connector_depth_ratio_tolerance,
                                m_connector_angle,
                                CutConnectorAttributes( CutConnectorType(m_connector_type),
                                                        CutConnectorStyle(m_connector_style),
                                                        CutConnectorShape(m_connector_shape_id)));
        plusShape.planePins.resize(connectors.size()-1);plusShape.planePins.push_back(plusShape.options);
        m_selected.push_back(true);
        m_selected_count = 1;
        assert(m_selected.size() == connectors.size());
        update_raycasters_for_picking();
        m_parent.set_as_dirty();
        check_and_update_connectors_state();

        return true;
    }
    return false;
}

bool GLGizmoCut3D::delete_selected_connectors(CutConnectors& connectors)
{
    if (connectors.empty())
        return false;

    Plater::TakeSnapshot snapshot(wxGetApp().plater(), _u8L("Delete connector"), UndoRedo::SnapshotType::GizmoAction);

    // remove  connectors
    for (int i = int(connectors.size()) - 1; i >= 0; i--)
        if (m_selected[i])
            {connectors.erase(connectors.begin()+i);if(size_t(i)<plusShape.planePins.size())plusShape.planePins.erase(plusShape.planePins.begin()+i);}
    // remove selections
    m_selected.erase(std::remove_if(m_selected.begin(), m_selected.end(), [](const auto& selected) {
        return selected; }), m_selected.end());
    m_selected_count = 0;

    assert(m_selected.size() == connectors.size());
    update_raycasters_for_picking();
    m_parent.set_as_dirty();
    check_and_update_connectors_state();
    return true;
}

void GLGizmoCut3D::select_connector(int idx, bool select)
{
    m_selected[idx] = select;
    if (select)
        ++m_selected_count;
    else
        --m_selected_count;
}

bool GLGizmoCut3D::is_selection_changed(bool alt_down, bool shift_down)
{
    if (m_hover_id >= m_connectors_group_id) {
        if (alt_down)
            select_connector(m_hover_id - m_connectors_group_id, false);
        else {
            if (!shift_down)
                unselect_all_connectors();
            select_connector(m_hover_id - m_connectors_group_id, true);
        }
        return true;
    }
    return false;
}

void GLGizmoCut3D::process_selection_rectangle(CutConnectors &connectors)
{
    GLSelectionRectangle::EState rectangle_status = m_selection_rectangle.get_state();

    ModelObject* mo          = m_c->selection_info()->model_object();
    int          active_inst = m_c->selection_info()->get_active_instance();

    // First collect positions of all the points in world coordinates.
    Transformation trafo = mo->instances[active_inst]->get_transformation();
    trafo.set_offset(trafo.get_offset() + double(m_c->selection_info()->get_sla_shift()) * Vec3d::UnitZ());

    std::vector<Vec3d> points;
    for (const CutConnector&connector : connectors)
        points.push_back(connector.pos + trafo.get_offset());

    // Now ask the rectangle which of the points are inside.
    std::vector<unsigned int> points_idxs = m_selection_rectangle.contains(points);
    m_selection_rectangle.stop_dragging();

    for (size_t idx : points_idxs)
        select_connector(int(idx), rectangle_status == GLSelectionRectangle::EState::Select);
}

bool GLGizmoCut3D::gizmo_event(SLAGizmoEventType action, const Vec2d& mouse_position, bool shift_down, bool alt_down, bool control_down)
{
    if (m_connectors_editing&&plusShape.options.areaFace)return false;
    if (is_dragging() || m_connector_mode == CutConnectorMode::Auto)
        return false;

    if ( (m_hover_id < 0 || m_hover_id == CutPlane) && shift_down &&  ! m_connectors_editing &&
        (action == SLAGizmoEventType::LeftDown || action == SLAGizmoEventType::LeftUp || action == SLAGizmoEventType::Moving) )
        return process_cut_line(action, mouse_position);

    if (!m_keep_upper || !m_keep_lower)
        return false;

    if (!m_connectors_editing)
        return false;

    CutConnectors& connectors = m_c->selection_info()->model_object()->cut_connectors;

    if (action == SLAGizmoEventType::LeftDown) {
        if (shift_down || alt_down) {
            // left down with shift - show the selection rectangle:
            if (m_hover_id == -1)
                m_selection_rectangle.start_dragging(mouse_position, shift_down ? GLSelectionRectangle::EState::Select : GLSelectionRectangle::EState::Deselect);
        }
        else
            // If there is no selection and no hovering, add new point
            if (m_hover_id == -1 && !shift_down && !alt_down)
                if (!add_connector(connectors, mouse_position))
                    m_ldown_mouse_position = mouse_position;
        return true;
    }

    if (action == SLAGizmoEventType::LeftUp && !m_selection_rectangle.is_dragging()) {
        if ((m_ldown_mouse_position - mouse_position).norm() < 5.)
            unselect_all_connectors();
        return is_selection_changed(alt_down, shift_down);
    }

    // left up with selection rectangle - select points inside the rectangle:
    if ((action == SLAGizmoEventType::LeftUp || action == SLAGizmoEventType::ShiftUp || action == SLAGizmoEventType::AltUp) && m_selection_rectangle.is_dragging()) {
        // Is this a selection or deselection rectangle?
        process_selection_rectangle(connectors);
        return true;
    }

    // dragging the selection rectangle:
    if (action == SLAGizmoEventType::Dragging) {
        if (m_selection_rectangle.is_dragging()) {
            m_selection_rectangle.dragging(mouse_position);
            return true;
        }
        return false;
    }
    
    if (action == SLAGizmoEventType::RightDown && !shift_down) {
        // If any point is in hover state, this should initiate its move - return control back to GLCanvas:
        if (m_hover_id < m_connectors_group_id)
            return false;
        unselect_all_connectors();
        select_connector(m_hover_id - m_connectors_group_id, true);
        return delete_selected_connectors(connectors);
    }
    
    if (action == SLAGizmoEventType::Delete)
        return delete_selected_connectors(connectors);

    if (action == SLAGizmoEventType::SelectAll) {
        select_all_connectors();
        return true;
    }

    return false;
}

CommonGizmosDataID GLGizmoCut3D::on_get_requirements() const {
    return CommonGizmosDataID(
                int(CommonGizmosDataID::SelectionInfo)
              | int(CommonGizmosDataID::InstancesHider)
              | int(CommonGizmosDataID::ObjectClipper));
}

void GLGizmoCut3D::data_changed(bool is_serializing) 
{
    if(plusShape.supportedShape()&&!plusShape.cutView&&m_state==On)plusShape.showCutTarget(m_parent);
    if(PlusToolPanel::splitActive){
        auto* info=m_c->selection_info();
        auto* obj=info?info->model_object():nullptr;
        if(!obj)return;
        if(plusShape.mode==7&&!obj->is_mm_painted())plusShape.mode=5;
        // InstancesHider already isolated the selected instance. The connector
        // preview draws its own halves in place of that instance.
        if(plusShape.cutView)m_parent.toggle_model_objects_visibility(false, obj);
        if(auto* oc=m_c->object_clipper())oc->set_position_by_ratio(0.,Vec3d::UnitZ());
        return;
    }
    update_bb();
    if (auto oc = m_c->object_clipper())
        oc->set_behavior(m_connectors_editing, m_connectors_editing, double(m_contour_width));
}




indexed_triangle_set GLGizmoCut3D::get_connector_mesh(CutConnectorAttributes connector_attributes)
{
    indexed_triangle_set connector_mesh;

    int   sectorCount{ 1 };
    switch (CutConnectorShape(connector_attributes.shape)) {
    case CutConnectorShape::Triangle:
        sectorCount = 3;
        break;
    case CutConnectorShape::Square:
        sectorCount = 4;
        break;
    case CutConnectorShape::Circle:
        sectorCount = 360;
        break;
    case CutConnectorShape::Hexagon:
        sectorCount = 6;
        break;
    default:
        break;
    }

    if (connector_attributes.type == CutConnectorType::Snap)
        connector_mesh = its_make_snap(1.0, 1.0, m_snap_space_proportion, m_snap_bulge_proportion);
    else if (connector_attributes.style == CutConnectorStyle::Prism)
        connector_mesh = its_make_cylinder(1.0, 1.0, (2 * PI / sectorCount));
    else if (connector_attributes.type == CutConnectorType::Plug)
        connector_mesh = its_make_frustum(1.0, 1.0, (2 * PI / sectorCount));
    else
        connector_mesh = its_make_frustum_dowel(1.0, 1.0, sectorCount);

    return connector_mesh;
}

void GLGizmoCut3D::apply_cut_connectors(ModelObject* mo, const std::string& connector_name)
{
    if (mo->cut_connectors.empty())
        return;

    size_t connector_id = mo->cut_id.connectors_cnt();
    for (const CutConnector& connector : mo->cut_connectors) {
        TriangleMesh mesh = TriangleMesh(get_connector_mesh(connector.attribs));
        // Mesh will be centered when loading.
        ModelVolume* new_volume = mo->add_volume(std::move(mesh), ModelVolumeType::NEGATIVE_VOLUME);

        // Transform the new modifier to be aligned inside the instance
        new_volume->set_transformation(translation_transform(connector.pos) * connector.rotation_m *
            rotation_transform(-connector.z_angle * Vec3d::UnitZ()) *
            scale_transform(Vec3f(connector.radius, connector.radius, connector.height).cast<double>()));

        new_volume->cut_info = { connector.attribs.type, connector.radius_tolerance, connector.height_tolerance };
        new_volume->name = connector_name + "-" + std::to_string(++connector_id);
    }
    mo->cut_id.increase_connectors_cnt(mo->cut_connectors.size());

    // delete all connectors
    mo->cut_connectors.clear();
}



} // namespace GUI
} // namespace Slic3r
