#include "../PlusStampScroll.hpp"
#include "PlusStrokeSmoothing.hpp"
#include "../PlusStamp.hpp"
#include "../PlusStampModes.hpp"
#include "GLGizmoPainterBase.hpp"
#include "slic3r/GUI/GLCanvas3D.hpp"
#include "slic3r/GUI/GUI_Colors.hpp"
#include "slic3r/GUI/Gizmos/GLGizmosCommon.hpp"

#include <cfloat>
#include <cstddef>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cassert>
#include <algorithm>
#include <boost/log/trivial.hpp>
#include <boost/format.hpp>
#include <glad/gl.h>

#include "slic3r/GUI/GUI_App.hpp"
#include "slic3r/GUI/Camera.hpp"
#include "slic3r/GUI/Plater.hpp"
#include "slic3r/GUI/NotificationManager.hpp"
#include "libslic3r/PlusSurfaceOverlay.hpp"
#include "slic3r/GUI/OpenGLManager.hpp"
#include "slic3r/Utils/UndoRedo.hpp"
#include "libslic3r/Model.hpp"
#include "libslic3r/PresetBundle.hpp"
#include "libslic3r/TriangleMesh.hpp"

#include "libslic3r/Utils.hpp"
#include "libslic3r/Point.hpp"
#include "libslic3r/Geometry.hpp"
#include "libslic3r/libslic3r.h"
#include "libslic3r/BoundingBox.hpp"
#include "libslic3r/TriangleMeshSlicer.hpp"
#include "libslic3r/Polygon.hpp"
#include "libslic3r/Polyline.hpp"
#include "libslic3r/TriangleSelector.hpp"
#include <limits>
#include "libslic3r/Config.hpp"
#include <memory>
#include <optional>
#include "slic3r/GUI/GLModel.hpp"
#include <string>
#include "slic3r/GUI/Gizmos/GLGizmoBase.hpp"
#include "slic3r/GUI/3DScene.hpp"
#include <vector>
#include <utility>
#include <imgui.h>
#include <queue>
#include "libslic3r/Color.hpp"
#include "libslic3r/ObjectID.hpp"
#include "libslic3r/Preset.hpp"
#include "slic3r/GUI/GLShader.hpp"
#include "slic3r/GUI/MeshUtils.hpp"
#include "slic3r/GUI/Selection.hpp"
#include "slic3r/GUI/I18N.hpp"
#include "slic3r/GUI/ImGuiWrapper.hpp"

#include <imgui.h>

namespace cereal { class BinaryInputArchive; }

#include <set>
#include "../PlusSvgLibrary.hpp"
#include "../PlusSvgStyles.hpp"
#include "nanosvg/nanosvg.h"
#include "nanosvg/nanosvgrast.h"
#include <wx/file.h>
#include <wx/filedlg.h>
#include <wx/image.h>
#include <wx/dcmemory.h>
#include <wx/fontenum.h>
#include <wx/settings.h>
#include "../PlusStampApply.hpp"
#include "../PlusMaskUI.hpp"
#include "PlusMaskOffset.hpp"
#include "PlusMaskThumbnail.hpp"
#include "../PlusCreatorStamp.hpp"
namespace Slic3r::GUI::PlusStamp {
static const void* owner=nullptr;
static const void* creatorOwner=nullptr;
static bool surface=false,invert=false;
static int mapping=0,copies=6,threshold=128;
static float rotation=0,shiftX=0,shiftY=0,pitch=20;
constexpr int side=512;
static std::vector<unsigned char> mask;
static wxImage stampPreview;
static std::unique_ptr<GLTexture> previewTexture;
static void load(const wxString& file){
    if(file.empty())return;
    mask.clear();stampPreview.Destroy();previewTexture.reset();
    if(file.Lower().EndsWith(".svg")){
        wxFile input(file);wxString xml;
        if(!input.IsOpened()||input.Length()<=0||input.Length()>12000000||!input.ReadAll(&xml))return;
        auto raw=xml.ToStdString(wxConvUTF8);plusVaseInlineStyles(raw);
        std::unique_ptr<NSVGimage,decltype(&nsvgDelete)> svg(nsvgParse(raw.data(),"px",96.f),nsvgDelete);
        if(!svg||!svg->shapes||!(svg->width>0&&svg->height>0))return;
        float scale=side/std::max(svg->width,svg->height);
        std::vector<unsigned char> rgba(side*side*4);
        auto* raster=nsvgCreateRasterizer();if(!raster)return;
        nsvgRasterize(raster,svg.get(),(side-svg->width*scale)/2,(side-svg->height*scale)/2,scale,rgba.data(),side,side,side*4);
        nsvgDeleteRasterizer(raster);
        mask.resize(side*side);
        stampPreview.Create(side,side);stampPreview.InitAlpha();
        for(int i=0;i<side*side;++i){
            std::copy_n(&rgba[4*i],3,stampPreview.GetData()+3*i);
            stampPreview.GetAlpha()[i]=mask[i]=rgba[4*i+3];
        }
    }else{
        wxImage im(file);if(!im.IsOk())return;

        float ratio=float(side)/std::max(im.GetWidth(),im.GetHeight());
        im.Rescale(std::max(1,int(im.GetWidth()*ratio)),std::max(1,int(im.GetHeight()*ratio)),wxIMAGE_QUALITY_HIGH);
        im.Resize(wxSize(side,side),wxPoint((side-im.GetWidth())/2,(side-im.GetHeight())/2),255,255,255);
        mask.resize(side*side);
        stampPreview=im.Copy();
        im=im.ConvertToGreyscale();
        for(int i=0;i<side*side;++i)mask[i]=(255-im.GetData()[3*i])*(im.HasAlpha()?im.GetAlpha()[i]:255)/255;
    }
}
static int repeater=0,wrapMapping=1,rows=1;
static float scaleFactor=1;

static bool arrayEnabled=false;
static int across=2,down=2;
static float gapX=0,gapY=0;
bool active(const void* who){return who==owner;}
static int sampleStamp(float x,float y,float cs,float sn){
        float u=.5f+x*cs+y*sn,v=.5f+x*sn-y*cs;
        if(surface){
            if(repeater==1)std::swap(u,v);
            u=(u-.5f)/scaleFactor+.5f;v=(v-.5f)/scaleFactor+.5f;
            u+=shiftX;v+=shiftY;u-=std::floor(u);v-=std::floor(v);}
        if(arrayEnabled){
            double a=u,b=v;
            if(surface){
                a=(a-.5)*(across+(across-1)*gapX)+.5;
                b=(b-.5)*(down+(down-1)*gapY)+.5;
            }
            if(!PlusMasks::Field::cell(a,across,gapX)||!PlusMasks::Field::cell(b,down,gapY))return -1;
            u=float(a);v=float(b);
        }
        if(u<0||u>=1||v<0||v>=1)return -1;
        return mask[int(v*side)*side+int(u*side)];
}
// Trace the thresholded source, including holes. Merge adjacent edges so
// a large solid stamp costs four segments instead of a draw per pixel.
bool outline(const void* who,float radius){
    if(who!=owner||mask.empty()||!ImGui::GetCurrentContext())return false;
    auto* dl=ImGui::GetForegroundDrawList();
    const auto mouse=ImGui::GetIO().MousePos;
    const auto& camera=wxGetApp().plater()->get_camera();
    const Vec3f right=camera.get_dir_right().cast<float>(),up=camera.get_dir_up().cast<float>();
    const float cs=std::cos(rotation*PI/180),sn=std::sin(rotation*PI/180);
    Vec3f sx=camera.get_dir_right().cast<float>(),sy=-camera.get_dir_up().cast<float>();
    Vec3f dx=(right*cs+up*sn)*(2*radius*scaleFactor),dy=(right*sn-up*cs)*(2*radius*scaleFactor);
    auto point=[&](float x,float y){
        return ImVec2(mouse.x+dx.dot(sx)*x+dy.dot(sx)*y,mouse.y+dx.dot(sy)*x+dy.dot(sy)*y);
    };
    int nx=arrayEnabled?across:1,ny=arrayEnabled?down:1;
    const int size=nx*ny>16?32:nx*ny>1?128:256;
    auto painted=[&](int i,int j){
        return i>=0&&j>=0&&i<size&&j<size&&((mask[(j*side/size)*side+i*side/size]>=threshold)!=invert);
    };
    int budget=2600;
    for(int axis=0;axis<2;++axis)for(int j=0;j<=size;++j){
        int start=-1;
        for(int i=0;i<=size;++i){
            bool edge=axis?painted(j,i)!=painted(j-1,i):painted(i,j)!=painted(i,j-1);
            if(edge&&start<0)start=i;
            if(edge||start<0)continue;
            for(int y=0;y<ny;++y)for(int x=0;x<nx;++x){
                if(--budget<0)return true;
                float ox=(x-(nx-1)*.5f)*(1+gapX)-.5f,oy=(y-(ny-1)*.5f)*(1+gapY)-.5f;
                auto pos=[&](int k){return point(ox+float(axis?j:k)/size,oy+float(axis?k:j)/size);};
                auto a=pos(start),b=pos(i);
                dl->AddLine(a,b,IM_COL32(0,0,0,185),3);
                dl->AddLine(a,b,IM_COL32(255,169,94,255),1.5f);
            }
            start=-1;
        }
    }
    return true;
}
bool apply(TriangleSelector& selector,const Vec3f& hit,const Vec3f& camera_pos,float m_cursor_radius,const Transform3d& trafo_matrix,const TriangleSelector::ClippingPlane& clp,EnforcerBlockerType new_state){
    if(mask.empty())return false;
    
    auto cursor=TriangleSelector::SinglePointCursor::cursor_factory(hit,camera_pos,m_cursor_radius,TriangleSelector::CursorType::CIRCLE,trafo_matrix,clp);
    Eigen::Matrix3f linear=trafo_matrix.linear().cast<float>();
    Vec3f center=linear*hit;
    Vec3f normal=(linear*(camera_pos-hit)).normalized();
    const auto& camera=wxGetApp().plater()->get_camera();
    const Vec3f right=camera.get_dir_right().cast<float>(),up=camera.get_dir_up().cast<float>();
    float radius=std::max(.01f,float(m_cursor_radius)*scaleFactor);
    const float cs=std::cos(rotation*PI/180),sn=std::sin(rotation*PI/180);
    float step=surface?std::max(.16f,pitch/64):std::max(.025f,radius/48);
    Vec3f lo=Vec3f::Constant(1.e20f),hi=-lo;
    if(surface){
        if(repeater==2)for(const auto& v:selector.stamp_mesh().its.vertices){
            Vec3f p=linear*v;lo=lo.cwiseMin(p);hi=hi.cwiseMax(p);
        }
        float area=0;
        for(auto& face:selector.stamp_mesh().its.indices){
            auto& verts=selector.stamp_mesh().its.vertices;
            area+=.5f*(linear*(verts[face[1]]-verts[face[0]])).cross(linear*(verts[face[2]]-verts[face[0]])).norm();
        }
        step=std::max(step,std::sqrt(area/320000.f));
    }
    int pass=0;
    bool twoTone=owner==colorOwner&&mode==5&&new_state!=EnforcerBlockerType::NONE;
    // A summed area table proves when the entire projected triangle is
    // either inside or outside the motif. Refine only ambiguous boundaries.
    const bool precise=!surface&&!arrayEnabled&&!clp.is_active()&&!twoTone;
    constexpr int stride=side+1;
    std::vector<int> sums;
    if(precise){
        step=std::max(.015f,2.f*radius/side);
        sums.resize(stride*stride);
        for(int j=0;j<side;++j){
            int row=0;
            for(int i=0;i<side;++i){
                row+=((mask[j*side+i]>=threshold)!=invert);
                sums[(j+1)*stride+i+1]=sums[j*stride+i+1]+row;
            }
        }
    }
    const Vec3f horizontal=(right*cs+up*sn)*(.5f/radius);
    const Vec3f vertical=(right*sn-up*cs)*(.5f/radius);
    auto classify=[&](const Vec3f& a,const Vec3f& b,const Vec3f& c){
        const float za=a.dot(normal),zb=b.dot(normal),zc=c.dot(normal);
        if(std::min({za,zb,zc})>radius||std::max({za,zb,zc})<-radius)return -1;
        auto range=[&](const Vec3f& axis){
            const float p=a.dot(axis),q=b.dot(axis),r=c.dot(axis);
            const float lo=std::min({p,q,r})+.5f,hi=std::max({p,q,r})+.5f;
            return std::pair<int,int>{int(std::floor(std::clamp(lo*side,-1.f,float(side)))),
                                      int(std::floor(std::clamp(hi*side,-1.f,float(side))))+1};
        };
        auto [x0,x1]=range(horizontal);
        auto [y0,y1]=range(vertical);
        if(x0>=side||y0>=side||x1<=0||y1<=0)return -1;
        bool inside=x0>=0&&y0>=0&&x1<=side&&y1<=side;
        x0=std::max(x0,0);y0=std::max(y0,0);
        x1=std::min(x1,side);y1=std::min(y1,side);
        int count=sums[y1*stride+x1]-sums[y0*stride+x1]-sums[y1*stride+x0]+sums[y0*stride+x0];
        if(!count)return -1;
        if(inside&&count==(x1-x0)*(y1-y0)&&std::max({std::abs(za),std::abs(zb),std::abs(zc)})<=radius)return 2;
        return 0;
    };
    auto test=[&](const Vec3f& a,const Vec3f& b,const Vec3f& c)->int{
        Vec3f A=linear*a,B=linear*b,C=linear*c;
        Vec3f p=(A+B+C)/3.f,d=p-center,n=(B-A).cross(C-A);
        float span=std::max({(A-B).norm(),(B-C).norm(),(A-C).norm()});
        float x,y;
        if(!surface){
            if(d.norm()>radius*(arrayEnabled?2.f*std::max(across*(1+gapX),down*(1+gapY)):1.5f)+span||n.dot(normal)<=0)return -1;
            if(precise){
                int region=classify(A-center,B-center,C-center);
                if(region)return region;
            }
            x=d.dot(right)/(2*radius);y=d.dot(up)/(2*radius);
        }else if(repeater==2){
            const Vec3f q=p-(lo+hi)*.5f;
            const Vec3f unit=q.cwiseQuotient((hi-lo).cwiseMax(.001f));
            Eigen::Index axis=2;
            if(wrapMapping==1)n.cwiseAbs().maxCoeff(&axis);
            if(wrapMapping==0){
                x=std::atan2(q.y(),q.x())*copies/(2*PI);
                y=unit.z()*rows;
            }else{
                // Orient the four side faces as one continuous strip. Project
                // the top and bottom separately to avoid a pole in the image.
                x=(axis==0?unit.y():(axis==1?-unit.x():unit.x()))*copies;
                if(n[axis]<0)x=-x;
                y=(axis==2?unit.y():unit.z())*rows;
            }
        }else if(mapping==0){
            x=std::atan2(p.y(),p.x())*copies/(2*PI);y=p.z()/pitch;
        }else{
            Eigen::Index axis=2;if(mapping==1)n.cwiseAbs().maxCoeff(&axis);
            x=p[axis==0?1:0]/pitch;y=p[axis==2?1:2]/pitch;
        }
        if(!surface&&std::abs(d.dot(normal))>radius)return 0;
        int value=sampleStamp(x,y,cs,sn);
        if(value<0)return 0;
        if(clp.is_active()&&clp.is_mesh_point_clipped((a+b+c)/3.f))return 0;

        if((value>=threshold)==invert)return 0;
        if(!twoTone||pass==2)return 1;
        return int(invert?value<threshold/2:value>=(threshold+255)/2)==pass?1:0;
    };
    selector.stamp_mask(std::move(cursor),new_state,step,test);
    auto newCursor=[&]{return TriangleSelector::SinglePointCursor::cursor_factory(hit,camera_pos,m_cursor_radius,TriangleSelector::CursorType::CIRCLE,trafo_matrix,clp);};
    if(twoTone){
        pass=1;
        selector.stamp_mask(newCursor(),EnforcerBlockerType(secondFilament),step,test);
    }
    return true;
}
void off(const void* who){if(owner==who)owner=nullptr;}
bool button(const void* who,bool sameLine,float size){
    const auto prev=ImGui::GetItemRectMin();
    const float h=size>0?size:sameLine?ImGui::GetItemRectSize().y:ImGui::GetFrameHeight();
    if(sameLine){
        if(size>0)ImGui::SameLine();
        else ImGui::SameLine(prev.x-ImGui::GetWindowPos().x+wxGetApp().imgui()->calc_button_size("").x+wxGetApp().imgui()->scaled(1.75f));
        auto cursor=ImGui::GetCursorScreenPos();
        ImGui::SetCursorScreenPos({cursor.x,prev.y});
    }
    const auto p=ImGui::GetCursorScreenPos();
    if(ImGui::InvisibleButton("##SVGStamp",{h,h}))owner=who;
    auto* dl=ImGui::GetWindowDrawList();
    const bool hot=ImGui::IsItemHovered(), selected=owner==who;
    const auto col=size>0?IM_COL32(172,172,179,255):IM_COL32_WHITE;
    dl->AddRectFilled(p,{p.x+h,p.y+h},selected?IM_COL32(255,145,86,55):hot?IM_COL32(155,155,165,52):IM_COL32(0,0,0,0),h*.13f);
    if(selected||hot||size>0)dl->AddRect(p,{p.x+h,p.y+h},selected||hot?IM_COL32(255,154,91,255):IM_COL32(84,84,91,255),h*.13f,0,1.f);
    const auto accent=hot?IM_COL32(255,183,120,255):IM_COL32(255,153,123,255);
    dl->PathLineTo({p.x+.44f*h,p.y+.51f*h});
    dl->PathLineTo({p.x+.44f*h,p.y+.40f*h});
    dl->PathArcTo({p.x+.5f*h,p.y+.28f*h},.135f*h,2.03f,7.40f,20);
    dl->PathLineTo({p.x+.56f*h,p.y+.51f*h});
    dl->PathStroke(col,0,std::max(1.f,.045f*h));
    dl->AddRectFilled({p.x+.23f*h,p.y+.51f*h},{p.x+.77f*h,p.y+.64f*h},col,.05f*h);
    dl->AddRectFilled({p.x+.24f*h,p.y+.74f*h},{p.x+.76f*h,p.y+.80f*h},accent,.035f*h);
    if(hot)ImGui::SetTooltip("Stamp");
    return owner==who;
}
static thread_local bool scrolling=false;
static bool arrow(bool up){
    auto h=ImGui::GetFrameHeight();
    auto p=ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton(up?"##stampUp":"##stampDown",ImVec2(std::max(1.f,ImGui::GetContentRegionAvail().x),h));
    bool over=ImGui::IsItemHovered();auto* draw=ImGui::GetWindowDrawList();
    auto q=ImGui::GetItemRectMax();
    draw->AddRectFilled(p,q,over?IM_COL32(79,79,85,255):IM_COL32(49,49,54,255),h*.3f);
    float x=(p.x+q.x)/2,y=p.y+h*.5f,d=up?-h*.14f:h*.14f;
    draw->AddTriangleFilled({x-h*.23f,y-d},{x+h*.23f,y-d},{x,y+d},IM_COL32(255,154,113,255));
    if(over)wxGetApp().imgui()->set_requires_extra_frame();
    return over;
}
void beginScroll(){
    scrolling=true;
    const bool up=arrow(true);
    float h=ImGui::GetFrameHeight();
    float room=ImGui::GetIO().DisplaySize.y-ImGui::GetCursorScreenPos().y-5.3f*h;
    bool down=ImGui::GetStateStorage()->GetBool(ImGui::GetID("##stampNext"),false);
    ImGui::BeginChild("##stampOptions",ImVec2(0,std::clamp(room,h*3.f,h*9.f)),false,ImGuiWindowFlags_AlwaysVerticalScrollbar);
    if(up||down){
        float speed=ImGui::IsMouseDown(0)?30.f:12.f;
        ImGui::SetScrollY(std::clamp(ImGui::GetScrollY()+(up?-1:1)*h*speed*std::clamp(ImGui::GetIO().DeltaTime,.005f,.06f),0.f,ImGui::GetScrollMaxY()));
    }
}
void endScroll(){
    if(!scrolling)return;
    scrolling=false;
    ImGui::EndChild();
    bool down=arrow(false);
    ImGui::GetStateStorage()->SetBool(ImGui::GetID("##stampNext"),down);
}
void brushSlots(const void* who){
    if(active(who)||who!=PlusMasks::painterOwner||!PlusMasks::capturePaint)return;
    ImGui::PushID("paintedMask");
    PlusMasks::slotsUI(true,[]{return PlusMasks::Field{};},{},who);
    ImGui::PopID();
}
bool panel(const void* who,bool sameLine,bool drawButton){
    if(drawButton)button(who,sameLine);
    if(owner!=who)return false;
    if(who!=textureOwner&&who!=creatorOwner)beginScroll();
    float h=ImGui::GetFrameHeight();auto* dl=ImGui::GetWindowDrawList();auto col=IM_COL32(255,154,91,255);
    ImGui::PushID("svgstamp");
    static const void* lastOwner=nullptr;
    if(who!=lastOwner){mode=0;lastOwner=who;}
    const char* names[]={"SVG/Images","Text","Surface Structures",
        who==colorOwner?"Multicolor Stamp":"Embossing & Debossing"};
    if(who!=textureOwner&&who!=creatorOwner)
        PlusMasks::slotsUI(true,[]{return PlusMasks::Field{};},{},who);
    ImGui::SetNextItemWidth(-1);
    int choice=mode>=4?mode-2:mode;
    bool switched=ImGui::Combo("##stampMode",&choice,names,who==colorOwner||who==textureOwner?4:3);
    if(switched)mode=choice>=2?choice+2:choice;
    if(mode==1){
        static char message[256]="Orca PLUS";
        static wxString face=wxSystemSettings::GetFont(wxSYS_DEFAULT_GUI_FONT).GetFaceName();
        ImGui::TextUnformatted("Input");ImGui::SetNextItemWidth(-1);
        bool edit=ImGui::InputText("##stampText",message,sizeof(message));
        static bool bold=false, italic=false;
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("Font");ImGui::SameLine();
        edit |= ImGui::Checkbox("Bold",&bold);ImGui::SameLine();
        edit |= ImGui::Checkbox("Italic",&italic);
        ImGui::SetNextItemWidth(-1);
        if(ImGui::BeginCombo("##stampFont",face.utf8_str().data())){
            static const auto fonts=[] {
                auto list=wxFontEnumerator::GetFacenames();
                list.Sort();
                return list;
            }();
            static char query[96]={};
            if(ImGui::IsWindowAppearing()){query[0]=0;ImGui::SetKeyboardFocusHere();}
            ImGui::SetNextItemWidth(-1);
            ImGui::InputTextWithHint("##fontSearch","Search fonts",query,sizeof(query));
            const auto term=wxString::FromUTF8(query).Lower();
            for(const auto& item:fonts){
                if(!term.empty() && !item.Lower().Contains(term))continue;
                if(ImGui::Selectable(item.utf8_str().data(),item==face)){face=item;edit=true;}

            }
            ImGui::EndCombo();
        }
        if(edit||switched){
            wxBitmap bitmap(side,side,24);wxMemoryDC dc(bitmap);dc.SetBackground(*wxWHITE_BRUSH);dc.Clear();
            dc.SetTextForeground(*wxBLACK);auto text=wxString::FromUTF8(message);
            wxFont font=wxSystemSettings::GetFont(wxSYS_DEFAULT_GUI_FONT);font.SetFaceName(face);
            font.SetWeight(bold?wxFONTWEIGHT_BOLD:wxFONTWEIGHT_NORMAL);
            font.SetStyle(italic?wxFONTSTYLE_ITALIC:wxFONTSTYLE_NORMAL);
            font.SetPointSize(64);dc.SetFont(font);
            wxSize extent=dc.GetTextExtent(text);font.SetPointSize(std::max(1,64*(side*92/100)/std::max({1,extent.x,extent.y})));dc.SetFont(font);
            dc.DrawLabel(text,wxRect(0,0,side,side),wxALIGN_CENTER);
            dc.SelectObject(wxNullBitmap);auto im=bitmap.ConvertToImage();
            stampPreview.Destroy();previewTexture.reset();mask.resize(side*side);
            for(int i=0;i<side*side;++i)mask[i]=255-im.GetData()[3*i];
        }
    }
    if(mode==4){
        static int kind=0,bands=8;
        bool edit=ImGui::Combo("Structure",&kind,"Ribs\0Diamond\0Dots\0");
        edit|=ImGui::SliderInt("Density",&bands,1,24, "%d",ImGuiSliderFlags_AlwaysClamp);
        if(edit||switched){
            stampPreview.Destroy();previewTexture.reset();mask.resize(side*side);
            for(int j=0;j<side;++j)for(int i=0;i<side;++i){
                double a=std::cos(2*PI*i*bands/side),b=std::cos(2*PI*j*bands/side);
                mask[j*side+i]=(unsigned char)(127.5*(1+(kind==0?a:kind==1?a*b:(a+b)*.5)));
            }
        }
    }
    if(mode==5&&who==colorOwner){
        int count=int(wxGetApp().plater()->get_extruders_colors().size());
        secondFilament=std::clamp(secondFilament,1,std::max(1,count));
        if(count>1)ImGui::SliderInt("Light tones",&secondFilament,1,count,"%d",ImGuiSliderFlags_AlwaysClamp);
        else ImGui::TextDisabled("Add a second filament.");
    }
    const float extent = 2.f*h + ImGui::GetStyle().ItemSpacing.y;
    const auto q = ImGui::GetCursorScreenPos();
    const ImVec2 end(q.x+extent,q.y+extent);
    ImGui::Dummy({extent,extent});
    dl->AddRectFilled(q,end,IM_COL32(25,25,28,255),4.f);
    ImGui::SameLine();
    ImGui::BeginGroup();
    ImGui::PushStyleVar(ImGuiStyleVar_ItemInnerSpacing,ImVec2(2,2));
    const float start = ImGui::GetCursorPosX();
    auto path=PlusSvgLibrary::choose(PlusSvgLibrary::Filter::Stamp);
    if(!path.empty())load(path);
    const float second = start + std::max(ImGui::GetItemRectSize().x,h+2+ImGui::CalcTextSize("Invert").x)+6;
    ImGui::SameLine(second);
    ImGui::Checkbox("Use Surface",&surface);
    ImGui::Checkbox("Invert",&invert);
    ImGui::SameLine(second);
    ImGui::Checkbox("Array",&arrayEnabled);
    ImGui::PopStyleVar();
    ImGui::EndGroup();
    if(!mask.empty()){
        static int previousThreshold=-1;
        static bool previousInvert=false;
        const bool image=stampPreview.IsOk();
        if(!previewTexture||(!image&&(threshold!=previousThreshold||invert!=previousInvert))){
            std::vector<unsigned char> rgba(side*side*4,255);
            for(int i=0;i<side*side;++i){
                auto* dst=rgba.data()+4*i;
                if(image){
                    const auto* rgb=stampPreview.GetData()+3*i;
                    std::copy_n(rgb,3,dst);
                    if(stampPreview.HasAlpha())dst[3]=stampPreview.GetAlpha()[i];
                }else dst[3]=((mask[i]>=threshold)!=invert)?255:0;
            }
            previewTexture=std::make_unique<GLTexture>();
            previewTexture->load_from_raw_data(std::move(rgba),side,side,false,true);
            previousThreshold=threshold;previousInvert=invert;
        }
        if(image&&stampPreview.HasAlpha()){
            const float cell=extent/10;
            for(int y=0;y<10;++y)for(int x=0;x<10;++x)
                dl->AddRectFilled({q.x+x*cell,q.y+y*cell},{q.x+(x+1)*cell,q.y+(y+1)*cell},
                    (x+y)%2?IM_COL32(119,119,127,255):IM_COL32(180,180,187,255));
        }
        dl->AddImageRounded((ImTextureID)(intptr_t)previewTexture->get_id(),q,end,{0,0},{1,1},image?IM_COL32_WHITE:col,4.f);
    }

    ImGui::PopID();
    ImGui::PushID("stampMapping");
    auto stampLabel=[](const char* title){
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(title+2);
        ImGui::SameLine(0.f,ImGui::GetStyle().ItemSpacing.x+ImGui::CalcTextSize("Threshold").x-ImGui::CalcTextSize(title+2).x);
        ImGui::SetNextItemWidth(-1.f);
        return title;
    };
    ImGui::SliderFloat(stampLabel("##Scale"),&scaleFactor,.1f,5.f,"%.2fx");
    ImGui::SliderInt(stampLabel("##Threshold"),&threshold,1,255);
    ImGui::SliderFloat(stampLabel("##Rotation"),&rotation,-180,180,"%.1f deg");
    if(surface){
        ImGui::TextUnformatted("Repeater");
        ImGui::RadioButton("Horizontal",&repeater,0);ImGui::SameLine();
        ImGui::RadioButton("Vertical",&repeater,1);
        ImGui::RadioButton("Wrap whole object",&repeater,2);
        if(repeater==2){
            ImGui::Combo(stampLabel("##Mapping"),&wrapMapping,"Cylinder\0Box (all faces)\0Planar XY\0");
            ImGui::SliderInt(stampLabel("##Rows"),&rows,1,40);
        }
        if(repeater!=2)ImGui::Combo(stampLabel("##Mapping"),&mapping,"Cylinder\0Box\0Planar XY\0");
        if(repeater==2||!mapping)ImGui::SliderInt(stampLabel("##Copies"),&copies,1,40);
        if(repeater!=2)
        ImGui::SliderFloat(stampLabel("##Tile size"),&pitch,2,200,"%.1f mm");
        ImGui::SliderFloat(stampLabel("##Offset X"),&shiftX,-1,1);
        ImGui::SliderFloat(stampLabel("##Offset Y"),&shiftY,-1,1);
    }

    if(arrayEnabled){
        ImGui::SliderInt(stampLabel("##Count X"),&across,1,40);
        ImGui::SliderInt(stampLabel("##Count Y"),&down,1,40);
        ImGui::SliderFloat(stampLabel("##Gap X"),&gapX,0,2);
        ImGui::SliderFloat(stampLabel("##Gap Y"),&gapY,0,2);
    }
    ImGui::PopID();return true;
}
bool creatorPanel(PlusMasks::Field& f,double diameter,double height,const std::function<double(double,double)>& radiusAt){
    auto& brushSize=creatorSize;auto& cx=creatorX;auto& cy=creatorY;
    creatorOwner=&f;owner=creatorOwner;

    panel(creatorOwner,false,false);
    creatorOwner=nullptr;
    if(mask.empty())return false;
    if(!surface){
        ImGui::SliderFloat("Position X",&cx,0,1,"%.3f");
        ImGui::SliderFloat("Position Y",&cy,0,1,"%.3f");
    }
    if(!ImGui::Button("Apply stamp",{-1,0})&&!creatorClick)return false;
    creatorClick=false;
    // Match the brush density and keep the resolution of earlier strokes.
    PlusMasks::Field out;
    out.w=std::clamp(std::max(f.w,int(std::ceil(8.*PI*diameter))),1024,2048);
    out.h=std::clamp(std::max(f.h,int(std::ceil(8.*height))),512,2048);
    out.data.resize(size_t(out.w)*out.h);
    const int map=repeater==2?wrapMapping:mapping;
    const float cs=std::cos(rotation*PI/180),sn=std::sin(rotation*PI/180);
    const float extent=std::max(.01f,brushSize*scaleFactor*2);
    auto stamp=[&](double u,double v){
        float x,y;
        if(!surface){
            x=float(std::remainder(u-cx,1.)*diameter*PI)/extent;
            y=float((cy-v)*height)/extent;
        }else{
            if(map==0){
                x=float((u-.5)*copies);
                y=float(repeater==2?(.5-v)*rows:(1-v)*height/pitch);
            }else{
                double a=(u-.5)*2*PI,r=radiusAt(u,1-v);
                double px=r*std::cos(a),py=r*std::sin(a);
                double horizontal=map==2?px:(std::abs(px)>std::abs(py)?(px>0?py:-py):(py>0?-px:px));
                double vertical=map==2?py:(.5-v)*height;
                x=float(repeater==2?horizontal*copies/diameter:horizontal/pitch);
                y=float(repeater==2?vertical*rows/(map==2?diameter:height):vertical/pitch);
            }
        }
        int value=sampleStamp(x,y,cs,sn);
        return value>=0&&((value>=threshold)!=invert);
    };
    // Use fractional edge coverage instead of thresholding a single texel.
    // Avoid four profile evaluations per texel on the radius-dependent projections.
    const bool supersample=!surface||map==0;
    const bool keep=f.valid()&&std::any_of(f.data.begin(),f.data.end(),[&](unsigned char x){return f.invert?x!=255:x!=0;});
    for(int j=0;j<out.h;++j)for(int i=0;i<out.w;++i){
        const double u=(i+.5)/out.w,v=(j+.5)/out.h;
        const double du=.25/out.w,dv=.25/out.h;
        const int covered=supersample?
            stamp(u-du,v-dv)+stamp(u+du,v-dv)+stamp(u-du,v+dv)+stamp(u+du,v+dv):4*stamp(u,v);
        int value=(255*covered+2)/4;
        if(keep&&value<255)value=std::max(value,int(std::lround(255*f.sample(u,v))));
        out.data[j*out.w+i]=static_cast<unsigned char>(value);
    }
    f=std::move(out);return true;
}

}
namespace Slic3r::GUI {
namespace {
struct ColorSelection {
    std::set<int> extra;
    bool invert=false;
    const TriangleSelectorGUI* owner=nullptr;
};
ColorSelection selectionColors;
bool paintingFilaments=false;
struct ColorMap final:TriangleSelector{
    explicit ColorMap(const ModelVolume& v):TriangleSelector(v.mesh()){
        deserialize(v.mmu_segmentation_facets.get_data(),false);
    }
    int at(const Vec3f& p,int root)const{
        int k=select_unsplit_triangle(p,root);
        return k<0?-1:int(m_triangles[k].get_state());
    }
};
}
void TriangleSelectorGUI::limit_color_spill(int facet,float angle){
    if(facet<0 || facet>=int(m_face_normals.size()))return;
    const auto normal=m_face_normals[facet];
    const float limit=std::cos(std::clamp(angle*1.6f,12.f,180.f)*float(PI)/180.f);
    for(auto& face:m_triangles)
        if(face.valid()&&!face.is_split()&&face.is_selected_by_seed_fill()&&
           normal.dot(m_face_normals[face.source_triangle])<limit)face.unselect_by_seed_fill();
}
void TriangleSelectorGUI::clean_color_edges(int passes,float crease){
    seed_fill_unselect_all_triangles();
    const float limit=std::cos(crease*float(PI)/180.f);
    auto adj=precompute_all_neighbors();
    for(int pass=0;pass<passes;++pass){
        std::vector<std::pair<int,EnforcerBlockerType>> edits;
        for(int i=0;i<int(m_triangles.size());++i){
            auto& t=m_triangles[i];if(!t.valid()||t.is_split())continue;
            std::vector<int> touch;
            for(int e=0;e<3;e++){
                append_touching_subtriangles(adj.first[i][e],t.verts_idxs[(e+1)%3],t.verts_idxs[e],touch);
                int k=adj.second[i][e];if(k>=0&&!m_triangles[k].is_split())touch.push_back(k);
            }
            std::sort(touch.begin(),touch.end());touch.erase(std::unique(touch.begin(),touch.end()),touch.end());
            std::map<int,int> votes;int total=0;
            for(int k:touch){
                if(k<0)continue;
                auto& n=m_triangles[k];
                if(n.is_split()||!n.valid()||m_face_normals[t.source_triangle].dot(m_face_normals[n.source_triangle])<limit)continue;
                ++votes[int(n.get_state())];++total;
            }
            for(auto v:votes)if(v.second>=2&&v.second*2>total&&v.first!=int(t.get_state())){
                if(total>=3||votes.count(int(t.get_state()))==0)edits.emplace_back(i,EnforcerBlockerType(v.first));
                break;
            }
        }
        if(edits.empty())break;
        for(auto& edit:edits)m_triangles[edit.first].set_state(edit.second);
    }
    request_update_render_data(true);
}
void TriangleSelectorGUI::select_color(const Vec3f& hit,bool toggle,int facet,const Transform3d& tr,const TriangleSelector::ClippingPlane& clip,float overhang,const Vec3f& up)
{
    seed_fill_unselect_all_triangles();
    if(facet<0 || size_t(facet)>=m_mesh.its.indices.size())return;
    if(selectionColors.owner!=this){selectionColors.owner=this;selectionColors.extra.clear();}
    const bool native=paintingFilaments;
    std::unique_ptr<ColorMap> painted;
    if(!native){
        auto* pl=wxGetApp().plater();int index=pl->get_selection().get_object_idx();
        if(index<0||index>=int(pl->model().objects.size()))return;
        for(auto* v:pl->model().objects[index]->volumes)if(&v->mesh()==&m_mesh){
            painted=std::make_unique<ColorMap>(*v);
            // Reuse the paint subdivisions for unsplit target facets. Keep their modifier state.
            auto tree=v->mmu_segmentation_facets.get_data();
            std::map<int,EnforcerBlockerType> restore;
            auto& roots=tree.triangles_to_split;
            roots.erase(std::remove_if(roots.begin(),roots.end(),[&](const auto& entry){
                int f=entry.triangle_idx,bit=entry.bitstream_start_idx;
                if(f<0||size_t(f)>=m_mesh.its.indices.size()||m_triangles[f].is_split()||bit<0||size_t(bit+1)>=tree.bitstream.size())return true;
                if(!tree.bitstream[bit]&&!tree.bitstream[bit+1])return true;
                restore.emplace(f,m_triangles[f].get_state());return false;
            }),roots.end());
            if(!roots.empty()){
                deserialize(tree,false);
                for(auto& face:m_triangles)if(face.valid()&&!face.is_split()){
                    auto found=restore.find(face.source_triangle);
                    if(found!=restore.end())face.set_state(found->second);
                }
                request_update_render_data(true);
            }
            break;
        }
        if(!painted)return;
    }
    int k=select_unsplit_triangle(hit,facet);
    int color=native?(k<0?-1:int(m_triangles[k].get_state())):painted->at(hit,facet);
    if(color<0)return;
    auto& extra=selectionColors.extra;
    if(toggle&&!extra.erase(color))extra.insert(color);
    const Matrix3f normalMatrix=tr.linear().inverse().transpose().cast<float>();
    const float limit=-std::cos(overhang*float(PI)/180.f);
    for(auto& face:m_triangles){
        if(!face.valid()||face.is_split())continue;
        int id=native?int(face.get_state()):painted->at((m_vertices[face.verts_idxs[0]].v+m_vertices[face.verts_idxs[1]].v+m_vertices[face.verts_idxs[2]].v)/3.f,face.source_triangle);
        if(id<0||(((!toggle&&id==color)||extra.count(id)!=0)==selectionColors.invert))continue;
        if(clip.is_active() && std::any_of(face.verts_idxs.begin(),face.verts_idxs.end(),
            [&](int v){return clip.is_mesh_point_clipped(m_vertices[v].v);}))continue;
        if(overhang>0 && (normalMatrix*its_face_normal(m_mesh.its,face.source_triangle).cast<float>()).normalized().dot(up)>=limit)continue;
        face.select_by_seed_fill();
    }
    request_update_render_data();
}


// ORCA: opacity of the cursor sphere while painting
static constexpr float PAINT_CURSOR_OPACITY = 0.5f;

std::shared_ptr<GLModel> GLGizmoPainterBase::s_sphere = nullptr;

GLGizmoPainterBase::GLGizmoPainterBase(GLCanvas3D& parent, const std::string& icon_filename, unsigned int sprite_id)
    : GLGizmoBase(parent, icon_filename, sprite_id)
{
    m_vertical_only = false;
    m_horizontal_only = false;
}

GLGizmoPainterBase::~GLGizmoPainterBase()
{
    if (s_sphere != nullptr)
        s_sphere.reset();
}

// A mesh can be replaced without changing the object ID or part count.
// A selector is tied to its exact mesh, including the order of model parts.
static bool selectors_match_parts(const ModelObject& object, const std::vector<std::unique_ptr<TriangleSelectorGUI>>& selectors)
{
    size_t i = 0;
    for (const auto* v : object.volumes) {
        if (!v->is_model_part()) continue;
        if (i >= selectors.size() || !selectors[i] || &selectors[i]->stamp_mesh() != &v->mesh())
            return false;
        ++i;
    }
    return i == selectors.size();
}

void GLGizmoPainterBase::data_changed(bool is_serializing)
{
    if (m_state != On)
        return;

    const ModelObject* mo = m_c->selection_info() ? m_c->selection_info()->model_object() : nullptr;
    const Selection &  selection = m_parent.get_selection();
    const bool new_object = mo && (mo->id() != m_old_mo_id || mo->volumes.size() != m_old_volumes_size);
    if (mo && selection.is_from_single_instance()
     && (m_schedule_update || new_object || !selectors_match_parts(*mo, m_triangle_selectors)))
    {
        //BBS: add logic to distinguish the first_time_update and later_update
        update_from_model_object(new_object && !m_schedule_update);

        m_old_mo_id = mo->id();
        m_old_volumes_size = mo->volumes.size();
        m_schedule_update = false;
    }
}

GLGizmoPainterBase::ClippingPlaneDataWrapper GLGizmoPainterBase::get_clipping_plane_data() const
{
    ClippingPlaneDataWrapper clp_data_out{{0.f, 0.f, 1.f, FLT_MAX}, {-FLT_MAX, FLT_MAX}};
    // Take care of the clipping plane. The normal of the clipping plane is
    // saved with opposite sign than we need to pass to OpenGL (FIXME)
    if (bool clipping_plane_active = m_c->object_clipper()->get_position() != 0.; clipping_plane_active) {
        const ClippingPlane *clp = m_c->object_clipper()->get_clipping_plane();
        for (size_t i = 0; i < 3; ++i)
            clp_data_out.clp_dataf[i] = -1.f * float(clp->get_data()[i]);
        clp_data_out.clp_dataf[3] = float(clp->get_data()[3]);
    }

    // z_range is calculated in the same way as in GLCanvas3D::_render_objects(GLVolumeCollection::ERenderType type)
    if (m_c->get_canvas()->get_use_clipping_planes()) {
        const std::array<ClippingPlane, 2> &clps = m_c->get_canvas()->get_clipping_planes();
        clp_data_out.z_range                     = {float(-clps[0].get_data()[3]), float(clps[1].get_data()[3])};
    }

    return clp_data_out;
}

Vec3f GLGizmoPainterBase::get_tilt_up_direction() const
{
    return build_plate_tilt_up_direction().cast<float>();
}

// +1 makes the threshold inclusive, as in support generation and the 3D view overhang highlight.
float GLGizmoPainterBase::get_highlight_angle_limit_deg() const
{
    return m_highlight_by_angle_threshold_deg > 0.f ? std::min(m_highlight_by_angle_threshold_deg + 1.f, 90.f) : 0.f;
}

void GLGizmoPainterBase::render_triangles(const Selection& selection, const ModelVolume* skip) const
{
    render_triangles(selection, skip == nullptr ? std::vector<const ModelVolume*>{} : std::vector<const ModelVolume*>{skip});
}

void GLGizmoPainterBase::render_triangles(const Selection& selection, const std::vector<const ModelVolume*>& skip) const
{
    auto* shader = wxGetApp().get_shader("mm_gouraud");
    if (!shader)
        return;
    shader->start_using();
    ScopeGuard guard([shader]() { if (shader) shader->stop_using(); });

    ClippingPlaneDataWrapper clp_data = this->get_clipping_plane_data();
    shader->set_uniform("clipping_plane", clp_data.clp_dataf);
    shader->set_uniform("z_range", clp_data.z_range);

    // BBS: to improve the random white pixel issue
    glsafe(::glDisable(GL_CULL_FACE));

    const ModelObject* mo = m_c->selection_info()->model_object();
    int                mesh_id = -1;
    for (const ModelVolume* mv : mo->volumes) {
        if (!mv->is_model_part())
            continue;

        ++mesh_id;
        if (std::find(skip.begin(), skip.end(), mv) != skip.end())
            continue;

        Transform3d trafo_matrix;
        if (m_parent.get_canvas_type() == GLCanvas3D::CanvasAssembleView) {
            trafo_matrix = mo->instances[selection.get_instance_idx()]->get_assemble_transformation().get_matrix() * mv->get_matrix();
            trafo_matrix.translate(mv->get_transformation().get_offset() * (GLVolume::explosion_ratio - 1.0) + mo->instances[selection.get_instance_idx()]->get_offset_to_assembly() * (GLVolume::explosion_ratio - 1.0));
        }
        else {
            trafo_matrix = mo->instances[selection.get_instance_idx()]->get_transformation().get_matrix()* mv->get_matrix();
        }

        bool is_left_handed = trafo_matrix.matrix().determinant() < 0.;
        if (is_left_handed)
            glsafe(::glFrontFace(GL_CW));

        const Camera& camera = wxGetApp().plater()->get_camera();
        const Transform3d& view_matrix = camera.get_view_matrix();
        shader->set_uniform("view_model_matrix", view_matrix * trafo_matrix);
        shader->set_uniform("projection_matrix", camera.get_projection_matrix());
        const Matrix3d view_normal_matrix = view_matrix.matrix().block(0, 0, 3, 3) * trafo_matrix.matrix().block(0, 0, 3, 3).inverse().transpose();
        shader->set_uniform("view_normal_matrix", view_normal_matrix);

        float normal_z = -::cos(Geometry::deg2rad(get_highlight_angle_limit_deg()));
        Matrix3f normal_matrix = static_cast<Matrix3f>(trafo_matrix.matrix().block(0, 0, 3, 3).inverse().transpose().cast<float>());

        // Compute up direction accounting for build plate tilt
        Vec3f up_direction = get_tilt_up_direction();

        shader->set_uniform("volume_world_matrix", trafo_matrix);
        shader->set_uniform("volume_mirrored", is_left_handed);
        shader->set_uniform("slope.actived", m_parent.is_using_slope());
        shader->set_uniform("overhang_color", ui_colors().overhang);
        shader->set_uniform("slope.volume_world_normal_matrix", normal_matrix);
        shader->set_uniform("slope.normal_z", normal_z);
        shader->set_uniform("slope.up_direction", up_direction);
        m_triangle_selectors[mesh_id]->render(m_imgui, trafo_matrix);

        if (is_left_handed)
            glsafe(::glFrontFace(GL_CCW));
    }
}

std::vector<Transform3d> GLGizmoPainterBase::mesh_trafo_matrices() const
{
    const ModelObject* mo = m_c->selection_info()->model_object();
    const Selection& selection = m_parent.get_selection();
    const ModelInstance* mi = mo->instances[selection.get_instance_idx()];

    std::vector<Transform3d> trafo_matrices;
    for (const ModelVolume* mv : mo->volumes) {
        if (mv->is_model_part())
        {
            if (m_parent.get_canvas_type() == GLCanvas3D::CanvasAssembleView) {
                Transform3d temp = mi->get_assemble_transformation().get_matrix() * mv->get_matrix();
                temp.translate(mv->get_transformation().get_offset() * (GLVolume::explosion_ratio - 1.0) + mi->get_offset_to_assembly() * (GLVolume::explosion_ratio - 1.0));
                trafo_matrices.emplace_back(temp);
            }
            else {
                trafo_matrices.emplace_back(mi->get_transformation().get_matrix() * mv->get_matrix());
            }
        }
    }
    return trafo_matrices;
}

void PlusStroke::panel(ImGuiWrapper& imgui)
{
    ImGui::Separator();
    imgui.bbl_checkbox(_L("Stabilizer"), settings.stabilizer);
    if (settings.stabilizer) {
        ImGui::AlignTextToFramePadding();
        imgui.text(_L("Strength"));
        ImGui::SameLine();
        ImGui::SetNextItemWidth(imgui.scaled(7.f));
        imgui.bbl_slider_float_style("##stroke_strength", &settings.strength, 0.f, 100.f, "%.0f%%", 1.f, true,
                                     _L("Higher values smooth out more hand movement."));
        ImGui::SameLine();
        ImGui::SetNextItemWidth(imgui.scaled(3.75f));
        ImGui::BBLDragFloat("##stroke_strength_input", &settings.strength, 1.f, 0.f, 100.f, "%.0f%%");
        settings.strength = std::clamp(settings.strength, 0.f, 100.f);
    }

    imgui.bbl_checkbox(_L("Stroke Smoothing"), settings.stroke_smoothing);
    if (settings.stroke_smoothing) {
        ImGui::AlignTextToFramePadding();
        imgui.text(_L("Rope length"));
        ImGui::SameLine();
        ImGui::SetNextItemWidth(imgui.scaled(7.f));
        imgui.bbl_slider_float_style("##rope_length", &settings.rope_length, 1.f, 150.f, "%.0f px", 1.f, true,
                                     _L("The brush follows only when the line to the pointer is taut."));
        ImGui::SameLine();
        ImGui::SetNextItemWidth(imgui.scaled(3.75f));
        ImGui::BBLDragFloat("##rope_length_input", &settings.rope_length, 1.f, 1.f, 150.f, "%.0f px");
        settings.rope_length = std::clamp(settings.rope_length, 1.f, 150.f);
    }
}

void PlusStroke::draw_rope(const Vec2d& tip, const Vec2d& mouse)
{
    if (!settings.stroke_smoothing || !ImGui::GetCurrentContext() || ImGui::GetIO().WantCaptureMouse)
        return;
    const Vec2d offset = tip - mouse;
    if (offset.squaredNorm() < 1.) return;
    const ImVec2 end = ImGui::GetIO().MousePos;
    const ImVec2 start(end.x + float(offset.x()), end.y + float(offset.y()));
    auto* draw = ImGui::GetForegroundDrawList();
    draw->AddLine(start, end, IM_COL32(24, 21, 28, 205), 3.f);
    draw->AddLine(start, end, IM_COL32(255, 158, 109, 255), 1.5f);
    draw->AddCircleFilled(start, 2.5f, IM_COL32(255, 126, 155, 255));
}

bool GLGizmoPainterBase::render_follows_cursor() const
{
    // The brush is drawn only where the cursor meets the model. update_raycast_cache() keeps the
    // answer for render_cursor().
    if (m_c->selection_info() == nullptr || m_c->selection_info()->model_object() == nullptr)
        return false;
    const bool follow = is_painting() && m_last_mouse_click != Vec2d::Zero() && PlusStroke::settings.enabled() && m_tool_type == ToolType::BRUSH &&
                        PlusStroke::round_brush(m_cursor_type) && !PlusStamp::active(this);
    update_raycast_cache(follow ? m_last_mouse_click : m_parent.get_local_mouse_position(), wxGetApp().plater()->get_camera(), mesh_trafo_matrices());
    return m_rr.mesh_id != -1;
}

// ORCA: Free / Vertical / Horizontal switch constraining brush strokes, shared by the painter gizmos.
// A gizmo can leave out the Vertical or the Horizontal option. A hidden option is also switched off,
// so that a constraint the user cannot see in the switch never stays active.
void GLGizmoPainterBase::render_ortho_switch(float scale, bool show_vertical, bool show_horizontal)
{
    m_vertical_only   = m_vertical_only   && show_vertical;
    m_horizontal_only = m_horizontal_only && show_horizontal;
    if (!show_vertical && !show_horizontal)
        return; // only Free is left, so there is nothing to choose

    // Free is first and Horizontal is last, which puts Vertical at 1 whenever it is shown.
    std::vector<std::string> labels = { _u8L_CONTEXT("Free", "Paint stroke direction") };
    if (show_vertical)   labels.emplace_back(_u8L("Vertical"));
    if (show_horizontal) labels.emplace_back(_u8L("Horizontal"));

    const int vertical_idx   = show_vertical ? 1 : -1;
    const int horizontal_idx = show_horizontal ? int(labels.size()) - 1 : -1;

    m_imgui->push_multi_switch_style(scale);
    int ortho_mode = m_vertical_only ? vertical_idx : m_horizontal_only ? horizontal_idx : 0;
    if (m_imgui->multi_switch("##ortho", labels, ortho_mode)) {
        m_vertical_only   = ortho_mode == vertical_idx;
        m_horizontal_only = ortho_mode == horizontal_idx;
    }
    if (ImGui::IsItemHovered()) {
        std::string          tip =         _u8L("Free: paint in any direction.");
        if (show_vertical)   tip += "\n" + _u8L("Vertical: keep the stroke on a vertical line.");
        if (show_horizontal) tip += "\n" + _u8L("Horizontal: keep the stroke on a horizontal line.");
        m_imgui->tooltip(tip, ImGui::GetFontSize() * 20.0f);
    }
    m_imgui->pop_multi_switch_style();
}

// ORCA: Connected / Smart / Planar switch of the fill tools. Connected needs bucket fill, so only its gizmo shows it.
void GLGizmoPainterBase::render_fill_mode_switch(float scale, bool show_connected)
{
    paintingFilaments=show_connected;
    // Segments follow the FillMode order, starting at first_mode
    std::vector<std::string> labels;
    if (show_connected) labels.emplace_back(_u8L_CONTEXT("Connected", "Fill mode"));
    labels.emplace_back(_u8L_CONTEXT("Smart", "Fill mode"));
    labels.emplace_back(_u8L_CONTEXT("Planar", "Fill mode"));
    labels.emplace_back("By color");
    const int first_mode = show_connected ? 0 : 1;

    m_imgui->push_multi_switch_style(scale);
    int fill_mode = int(m_fill_mode) - first_mode;
    if (m_imgui->multi_switch("##fill_mode", labels, fill_mode)) {
        m_fill_mode = FillMode(fill_mode + first_mode);selectionColors={};
        // Drop the previous mode's hover preview
        for (auto &triangle_selector : m_triangle_selectors) {
            triangle_selector->seed_fill_unselect_all_triangles();
            triangle_selector->request_update_render_data();
        }
    }
    if (ImGui::IsItemHovered()) {
        std::string         tip;
        if (show_connected) tip += _u8L("Connected: fill all connected faces with the same color as the clicked face, whatever the angle between them.") + "\n";
        tip +=                     _u8L("Smart: fill connected faces until the angle between them exceeds the threshold.") + "\n";
        tip +=                     _u8L("Planar: fill faces on the plane of the clicked face, or up to the plane offset away from it.");
        tip += "\nBy color: select matching paint across disconnected areas.";
        m_imgui->tooltip(tip, ImGui::GetFontSize() * 20.0f);
    }
    m_imgui->pop_multi_switch_style();
    if(m_fill_mode==FillMode::ByColor){
        bool changed=ImGui::Checkbox("Invert",&selectionColors.invert);
        ImGui::SameLine();
        if(ImGui::Button("Clear selection")){selectionColors.extra.clear();changed=true;}
        ImGui::TextDisabled("Shift-click to add or remove colors. Click to apply.");
        if(changed)for(auto& ts:m_triangle_selectors){ts->seed_fill_unselect_all_triangles();ts->request_update_render_data();m_seed_fill_last_mesh_id=-1;}
    }
}

// ORCA: Planar mode settings: plane offset row and connected faces checkbox
void GLGizmoPainterBase::render_planar_fill_options(const wxString& label, float sliders_left_width, float drag_left_width, float sliders_width, float slider_icon_width)
{
    ImGui::AlignTextToFramePadding();
    m_imgui->text(label);
    ImGui::SameLine(sliders_left_width);
    ImGui::PushItemWidth(sliders_width);
    bool changed = m_imgui->bbl_slider_float_style("##planar_fill_offset", &m_planar_fill_offset, PlanarFillOffsetMin, PlanarFillOffsetMax, "%.2f mm", 1.0f, true);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Negative reaches inward from the selected plane. Positive includes both sides.");
    ImGui::SameLine(drag_left_width + sliders_left_width);
    ImGui::PushItemWidth(1.5 * slider_icon_width);
    changed |= ImGui::BBLDragFloat("##planar_fill_offset_input", &m_planar_fill_offset, 0.05f, PlanarFillOffsetMin, PlanarFillOffsetMax, "%.2f");
    changed |= m_imgui->bbl_checkbox(_L("Include connected faces"), m_planar_fill_connected);
    if (ImGui::IsItemHovered())
        m_imgui->tooltip(_u8L("Fill only the parallel faces connected to the clicked face, together with the faces between them and the parallel faces they enclose."), ImGui::GetFontSize() * 20.0f);
    if (changed)
        for (auto &triangle_selector : m_triangle_selectors) {
            triangle_selector->seed_fill_unselect_all_triangles();
            triangle_selector->request_update_render_data();
        }
}

void GLGizmoPainterBase::render_cursor()
{
    // First check that the mouse pointer is on an object.
    const Camera& camera = wxGetApp().plater()->get_camera();

    // Precalculate transformations of individual meshes.
    const std::vector<Transform3d> trafo_matrices = mesh_trafo_matrices();
    // Raycast and return if there's no hit.
    const Vec2d raw = m_parent.get_local_mouse_position();
    const bool follow = is_painting() && m_last_mouse_click != Vec2d::Zero() && PlusStroke::settings.enabled() && m_tool_type == ToolType::BRUSH &&
                        PlusStroke::round_brush(m_cursor_type) && !PlusStamp::active(this);
    if (follow) PlusStroke::draw_rope(m_last_mouse_click, raw);
    update_raycast_cache(follow ? m_last_mouse_click : raw, camera, trafo_matrices);
    if (m_rr.mesh_id == -1)
        return;

    if(PlusStamp::outline(this,m_cursor_radius*float(camera.get_zoom())))return;
    if (m_tool_type == ToolType::BRUSH) {
        if (m_cursor_type == TriangleSelector::SPHERE)
            render_cursor_sphere(trafo_matrices[m_rr.mesh_id]);
        else if (m_cursor_type == TriangleSelector::CIRCLE)
            render_cursor_circle();
        else if (m_cursor_type == TriangleSelector::HEIGHT_RANGE)
            render_cursor_height_range(trafo_matrices[m_rr.mesh_id]);
    }
}

void GLGizmoPainterBase::render_cursor_circle()
{
    const Size cnv_size = m_parent.get_canvas_size();
    const float cnv_width  = float(cnv_size.get_width());
    const float cnv_height = float(cnv_size.get_height());
    if (cnv_width == 0.0f || cnv_height == 0.0f)
        return;

    const float cnv_inv_width  = 1.0f / cnv_width;
    const float cnv_inv_height = 1.0f / cnv_height;

    const Vec2d center = m_rr.mouse_position;
    const float zoom = float(wxGetApp().plater()->get_camera().get_zoom());
    const float radius = m_cursor_radius * float(wxGetApp().plater()->get_camera().get_zoom());

#if !SLIC3R_OPENGL_ES
    if (!OpenGLManager::get_gl_info().is_core_profile())
        glsafe(::glLineWidth(1.5f));
#endif // !SLIC3R_OPENGL_ES

    glsafe(::glDisable(GL_DEPTH_TEST));

#if !SLIC3R_OPENGL_ES
    if (!OpenGLManager::get_gl_info().is_core_profile()) {
        glsafe(::glPushAttrib(GL_ENABLE_BIT));
        glsafe(::glLineStipple(4, 0xAAAA));
        glsafe(::glEnable(GL_LINE_STIPPLE));
    }
#endif // !SLIC3R_OPENGL_ES

    if (!m_circle.is_initialized() || !m_old_center.isApprox(center) || std::abs(m_old_cursor_radius - radius) > EPSILON) {
        m_old_cursor_radius = radius;
        m_old_center = center;
        m_circle.reset();

        GLModel::Geometry init_data;
        unsigned int steps_count = 0;
#if !SLIC3R_OPENGL_ES
        if (OpenGLManager::get_gl_info().is_core_profile()) {
#endif // !SLIC3R_OPENGL_ES
            steps_count = (unsigned int)(2 * (4 + int(252 * (zoom - 1.0f) / (250.0f - 1.0f))));
            init_data.format = { GLModel::Geometry::EPrimitiveType::Lines, GLModel::Geometry::EVertexLayout::P2 };
#if !SLIC3R_OPENGL_ES
        }
        else {
            steps_count = 32;
            init_data.format = { GLModel::Geometry::EPrimitiveType::LineLoop, GLModel::Geometry::EVertexLayout::P2 };
        }
#endif // !SLIC3R_OPENGL_ES
        const float step_size = 2.0f * float(PI) / float(steps_count);
        init_data.color  = { 0.0f, 1.0f, 0.3f, 1.0f };
        init_data.reserve_vertices(steps_count);
        init_data.reserve_indices(steps_count);

        // vertices + indices
        for (unsigned int i = 0; i < steps_count; ++i) {
#if !SLIC3R_OPENGL_ES
            if (OpenGLManager::get_gl_info().is_core_profile()) {
#endif // !SLIC3R_OPENGL_ES
                if (i % 2 != 0) continue;

                const float angle_i = float(i) * step_size;
                const unsigned int j = (i + 1) % steps_count;
                const float angle_j = float(j) * step_size;
                const Vec2d v_i(::cos(angle_i), ::sin(angle_i));
                const Vec2d v_j(::cos(angle_j), ::sin(angle_j));
                init_data.add_vertex(Vec2f(v_i.x(), v_i.y()));
                init_data.add_vertex(Vec2f(v_j.x(), v_j.y()));
                const size_t vcount = init_data.vertices_count();
                init_data.add_line(vcount - 2, vcount - 1);
#if !SLIC3R_OPENGL_ES
            }
            else {
                const float angle = float(i) * step_size;
                init_data.add_vertex(Vec2f(2.0f * ((center.x() + ::cos(angle) * radius) * cnv_inv_width - 0.5f),
                  -2.0f * ((center.y() + ::sin(angle) * radius) * cnv_inv_height - 0.5f)));
                init_data.add_index(i);
            }
#endif // !SLIC3R_OPENGL_ES
        }

        m_circle.init_from(std::move(init_data));
    }

    // BBS
    ColorRGBA render_color = this->get_cursor_hover_color();
    if (m_button_down == Button::Left)
        render_color = this->get_cursor_sphere_left_button_color();
    else if (m_button_down == Button::Right)
        render_color = this->get_cursor_sphere_right_button_color();
    // ORCA: the circle is a thin line, so it is drawn opaque
    if (m_button_down != Button::None)
        render_color.a(1.0f);

    m_circle.set_color(render_color);

#if SLIC3R_OPENGL_ES
    GLShaderProgram* shader = wxGetApp().get_shader("dashed_lines");
#else
    GLShaderProgram* shader = OpenGLManager::get_gl_info().is_core_profile() ? wxGetApp().get_shader("dashed_thick_lines") : wxGetApp().get_shader("flat");
#endif // SLIC3R_OPENGL_ES
    if (shader != nullptr) {
        shader->start_using();
#if !SLIC3R_OPENGL_ES
        if (OpenGLManager::get_gl_info().is_core_profile()) {
#endif // !SLIC3R_OPENGL_ES
            const Transform3d view_model_matrix = Geometry::translation_transform(Vec3d(2.0f * (center.x() * cnv_inv_width - 0.5f), -2.0f * (center.y() * cnv_inv_height - 0.5f), 0.0)) *
                Geometry::scale_transform(Vec3d(2.0f * radius * cnv_inv_width, 2.0f * radius * cnv_inv_height, 1.0f));
            shader->set_uniform("view_model_matrix", view_model_matrix);
#if !SLIC3R_OPENGL_ES
        }
        else
            shader->set_uniform("view_model_matrix", Transform3d::Identity());
#endif // !SLIC3R_OPENGL_ES
        shader->set_uniform("projection_matrix", Transform3d::Identity());
#if !SLIC3R_OPENGL_ES
        if (OpenGLManager::get_gl_info().is_core_profile()) {
#endif // !SLIC3R_OPENGL_ES
            const std::array<int, 4>& viewport = wxGetApp().plater()->get_camera().get_viewport();
            shader->set_uniform("viewport_size", Vec2d(double(viewport[2]), double(viewport[3])));
            shader->set_uniform("width", 0.25f);
            shader->set_uniform("gap_size", 0.0f);
#if !SLIC3R_OPENGL_ES
        }
#endif // !SLIC3R_OPENGL_ES
        m_circle.render();
        shader->stop_using();
    }

#if !SLIC3R_OPENGL_ES
    if (!OpenGLManager::get_gl_info().is_core_profile())
        glsafe(::glPopAttrib());
#endif // !SLIC3R_OPENGL_ES
    glsafe(::glEnable(GL_DEPTH_TEST));
}


void GLGizmoPainterBase::render_cursor_sphere(const Transform3d& trafo) const
{
    if (s_sphere == nullptr) {
        s_sphere = std::make_shared<GLModel>();
        s_sphere->init_from(its_make_sphere(1.0, double(PI) / 12.0));
    }

    GLShaderProgram* shader = wxGetApp().get_shader("flat");
    if (shader == nullptr)
        return;

    const Transform3d complete_scaling_matrix_inverse = Geometry::Transformation(trafo).get_scaling_factor_matrix().inverse();

    // BBS
    ColorRGBA render_color = this->get_cursor_hover_color();
    if (m_button_down == Button::Left)
        render_color = this->get_cursor_sphere_left_button_color();
    else if (m_button_down == Button::Right)
        render_color = this->get_cursor_sphere_right_button_color();

    shader->start_using();

    const Camera& camera = wxGetApp().plater()->get_camera();
    Transform3d view_model_matrix = camera.get_view_matrix() * trafo *
        Geometry::assemble_transform(m_rr.hit.cast<double>()) * complete_scaling_matrix_inverse *
        Geometry::assemble_transform(Vec3d::Zero(), Vec3d::Zero(), m_cursor_radius * Vec3d::Ones());

    shader->set_uniform("view_model_matrix", view_model_matrix);
    shader->set_uniform("projection_matrix", camera.get_projection_matrix());

    const bool is_left_handed = Geometry::Transformation(view_model_matrix).is_left_handed();
    if (is_left_handed)
        glsafe(::glFrontFace(GL_CW));

    assert(s_sphere != nullptr);
    s_sphere->set_color(render_color);
    s_sphere->render();

    if (is_left_handed)
        glsafe(::glFrontFace(GL_CCW));

    shader->stop_using();
}

// BBS
void GLGizmoPainterBase::render_cursor_height_range(const Transform3d& trafo) const
{
    GLShaderProgram *shader = wxGetApp().get_shader("flat");
    if (shader == nullptr)
        return;

    shader->start_using();

    const BoundingBoxf3 box = bounding_box();
    Vec3d hit_world = trafo * Vec3d(m_rr.hit(0), m_rr.hit(1), m_rr.hit(2));
    float max_z = (float)box.max.z();
    float min_z = (float)box.min.z();

    float cursor_z = std::clamp((float)hit_world.z(), min_z, max_z);
    std::array<float, 2> zs = { cursor_z, std::clamp(cursor_z + m_cursor_height, min_z, max_z) };

    const Selection& selection = m_parent.get_selection();
    const ModelObject* model_object = wxGetApp().model().objects[selection.get_object_idx()];
    const ModelInstance* mi = model_object->instances[selection.get_instance_idx()];

    int volumes_count = model_object->volumes.size();
    if (m_cut_contours.size() != volumes_count * 2) {
        m_cut_contours.resize(volumes_count * 2);
    }
    m_volumes_index = 0;
    for (const ModelVolume* mv : model_object->volumes) {
        TriangleMesh vol_mesh = mv->mesh();
        if (m_parent.get_canvas_type() == GLCanvas3D::CanvasAssembleView) {
            Transform3d temp = mi->get_assemble_transformation().get_matrix() * mv->get_matrix();
            temp.translate(mv->get_transformation().get_offset() * (GLVolume::explosion_ratio - 1.0) + mi->get_offset_to_assembly() * (GLVolume::explosion_ratio - 1.0));
            vol_mesh.transform(temp);
        }
        else {
            vol_mesh.transform(mi->get_transformation().get_matrix() * mv->get_matrix());
        }

        for (int i = 0; i < zs.size(); i++) {
            update_contours(m_volumes_index, vol_mesh, zs[i], max_z, min_z);

            const Camera& camera = wxGetApp().plater()->get_camera();
            Transform3d view_model_matrix = camera.get_view_matrix()  * Geometry::assemble_transform(m_cut_contours[m_volumes_index].shift);

            shader->set_uniform("view_model_matrix", view_model_matrix);
            shader->set_uniform("projection_matrix", camera.get_projection_matrix());
            // ORCA: OpenGL Core Profile
#if !SLIC3R_OPENGL_ES
            if (!OpenGLManager::get_gl_info().is_core_profile())
                glsafe(::glLineWidth(2.0f));
#endif // !SLIC3R_OPENGL_ES
            m_cut_contours[m_volumes_index].contours.render();
            m_volumes_index++;
        }

    }

    shader->stop_using();
}

BoundingBoxf3 GLGizmoPainterBase::bounding_box() const
{
    BoundingBoxf3 ret;
    const Selection& selection = m_parent.get_selection();
    const Selection::IndicesList& idxs = selection.get_volume_idxs();
    for (unsigned int i : idxs) {
        const GLVolume* volume = selection.get_volume(i);
        if (!volume->is_modifier)
            ret.merge(volume->transformed_convex_hull_bounding_box());
    }
    return ret;
}

void GLGizmoPainterBase::update_contours(int i, const TriangleMesh& vol_mesh, float cursor_z, float max_z, float min_z) const
{
    const Selection& selection = m_parent.get_selection();
    const GLVolume* first_glvolume = selection.get_first_volume();
    const BoundingBoxf3& box = first_glvolume->transformed_convex_hull_bounding_box();

    const ModelObject* model_object = wxGetApp().model().objects[selection.get_object_idx()];
    const int instance_idx = selection.get_instance_idx();

        if (min_z < cursor_z && cursor_z < max_z) {
            if (m_cut_contours[i].cut_z != cursor_z || m_cut_contours[i].object_id != model_object->id() || m_cut_contours[i].instance_idx != instance_idx) {
                m_cut_contours[i].cut_z = cursor_z;

                m_cut_contours[i].mesh = vol_mesh;

                m_cut_contours[i].position = box.center();
                m_cut_contours[i].shift = Vec3d::Zero();
                m_cut_contours[i].object_id = model_object->id();
                m_cut_contours[i].instance_idx = instance_idx;
                m_cut_contours[i].contours.reset();

                MeshSlicingParams slicing_params;
                slicing_params.trafo = Transform3d::Identity().matrix();
                const Polygons polys = slice_mesh(m_cut_contours[i].mesh.its, cursor_z, slicing_params);
                if (!polys.empty()) {
                    m_cut_contours[i].contours.init_from(polys, static_cast<float>(cursor_z));
                    m_cut_contours[i].contours.set_color({ 1.0f, 1.0f, 1.0f, 1.0f });
                }
            }
            else if (box.center() != m_cut_contours[i].position) {
                m_cut_contours[i].shift = box.center() - m_cut_contours[i].position;
            }
        }
        else
            m_cut_contours[i].contours.reset();
}

bool GLGizmoPainterBase::is_mesh_point_clipped(const Vec3d& point, const Transform3d& trafo) const
{
    if (m_c->object_clipper()->get_position() == 0.)
        return false;

    auto sel_info = m_c->selection_info();
    Vec3d transformed_point =  trafo * point;
    transformed_point(2) += sel_info->get_sla_shift();
    return m_c->object_clipper()->get_clipping_plane()->is_point_clipped(transformed_point);
}

// Interpolate points between the previous and current mouse positions, which are then projected onto the object.
// Returned projected mouse positions are grouped by mesh_idx. It may contain multiple std::vector<GLGizmoPainterBase::ProjectedMousePosition>
// with the same mesh_idx, but all items in std::vector<GLGizmoPainterBase::ProjectedMousePosition> always have the same mesh_idx.
std::vector<std::vector<GLGizmoPainterBase::ProjectedMousePosition>> GLGizmoPainterBase::get_projected_mouse_positions(const Vec2d &mouse_position, const double resolution, const std::vector<Transform3d> &trafo_matrices) const
{
    // List of mouse positions that will be used as seeds for painting.
    std::vector<Vec2d> mouse_positions{mouse_position};
    if (m_last_mouse_click != Vec2d::Zero()) {
        // In case current mouse position is far from the last one,
        // add several positions from between into the list, so there
        // are no gaps in the painted region.
        if (size_t patches_in_between = size_t((mouse_position - m_last_mouse_click).norm() / resolution); patches_in_between > 0) {
            const Vec2d diff = (m_last_mouse_click - mouse_position) / (patches_in_between + 1);
            for (size_t patch_idx = 1; patch_idx <= patches_in_between; ++patch_idx)
                mouse_positions.emplace_back(mouse_position + patch_idx * diff);
            mouse_positions.emplace_back(m_last_mouse_click);
        }
    }

    const Camera                       &camera = wxGetApp().plater()->get_camera();
    std::vector<ProjectedMousePosition> mesh_hit_points;
    mesh_hit_points.reserve(mouse_positions.size());

    // In mesh_hit_points only the last item could have mesh_id == -1, any other items mustn't.
    for (const Vec2d &mp : mouse_positions) {
        update_raycast_cache(mp, camera, trafo_matrices);
        mesh_hit_points.push_back({m_rr.hit, m_rr.mesh_id, m_rr.facet});
        if (m_rr.mesh_id == -1)
            break;
    }

    // Divide mesh_hit_points into groups with the same mesh_idx. It may contain multiple groups with the same mesh_idx.
    std::vector<std::vector<ProjectedMousePosition>> mesh_hit_points_by_mesh;
    for (size_t prev_mesh_hit_point = 0, curr_mesh_hit_point = 0; curr_mesh_hit_point < mesh_hit_points.size(); ++curr_mesh_hit_point) {
        size_t next_mesh_hit_point = curr_mesh_hit_point + 1;
        if (next_mesh_hit_point >= mesh_hit_points.size() || mesh_hit_points[curr_mesh_hit_point].mesh_idx != mesh_hit_points[next_mesh_hit_point].mesh_idx) {
            mesh_hit_points_by_mesh.emplace_back();
            mesh_hit_points_by_mesh.back().insert(mesh_hit_points_by_mesh.back().end(), mesh_hit_points.begin() + int(prev_mesh_hit_point), mesh_hit_points.begin() + int(next_mesh_hit_point));
            prev_mesh_hit_point = next_mesh_hit_point;
        }
    }

    auto on_same_facet = [](std::vector<ProjectedMousePosition> &hit_points) -> bool {
        for (const ProjectedMousePosition &mesh_hit_point : hit_points)
            if (mesh_hit_point.facet_idx != hit_points.front().facet_idx)
                return false;
        return true;
    };

    struct Plane
    {
        Vec3d origin;
        Vec3d first_axis;
        Vec3d second_axis;
    };
    auto find_plane = [](std::vector<ProjectedMousePosition> &hit_points) -> std::optional<Plane> {
        assert(hit_points.size() >= 3);
        for (size_t third_idx = 2; third_idx < hit_points.size(); ++third_idx) {
            const Vec3d &first_point  = hit_points[third_idx - 2].mesh_hit.cast<double>();
            const Vec3d &second_point = hit_points[third_idx - 1].mesh_hit.cast<double>();
            const Vec3d &third_point  = hit_points[third_idx].mesh_hit.cast<double>();

            const Vec3d  first_vec    = first_point - second_point;
            const Vec3d  second_vec   = third_point - second_point;

            // If three points aren't collinear, then there exists only one plane going through all points.
            if (first_vec.cross(second_vec).squaredNorm() > sqr(EPSILON)) {
                const Vec3d first_axis_vec_n = first_vec.normalized();
                // Make second_vec perpendicular to first_axis_vec_n using Gram–Schmidt orthogonalization process
                const Vec3d second_axis_vec_n = (second_vec - (first_vec.dot(second_vec) / first_vec.dot(first_vec)) * first_vec).normalized();
                return Plane{second_point, first_axis_vec_n, second_axis_vec_n};
            }
        }

        return std::nullopt;
    };

    for(std::vector<ProjectedMousePosition> &hit_points : mesh_hit_points_by_mesh) {
        assert(!hit_points.empty());
        if (hit_points.back().mesh_idx == -1)
            break;

        if (hit_points.size() <= 2)
            continue;

        if (on_same_facet(hit_points)) {
            hit_points = {hit_points.front(), hit_points.back()};
        } else if (std::optional<Plane> plane = find_plane(hit_points); plane) {
            Polyline polyline;
            polyline.points.reserve(hit_points.size());
            // Project hit_points into its plane to simplified them in the next step.
            for (auto &hit_point : hit_points) {
                const Vec3d &point  = hit_point.mesh_hit.cast<double>();
                const double x_cord = plane->first_axis.dot(point - plane->origin);
                const double y_cord = plane->second_axis.dot(point - plane->origin);
                polyline.points.emplace_back(scale_(x_cord), scale_(y_cord));
            }

            polyline.simplify(scale_(m_cursor_radius) / 10.);

            const int                           mesh_idx = hit_points.front().mesh_idx;
            std::vector<ProjectedMousePosition> new_hit_points;
            new_hit_points.reserve(polyline.points.size());
            // Project 2D simplified hit_points beck to 3D.
            for (const Point &point : polyline.points) {
                const double x_cord        = unscale<double>(point.x());
                const double y_cord        = unscale<double>(point.y());
                const Vec3d  new_hit_point = plane->origin + x_cord * plane->first_axis + y_cord * plane->second_axis;
                const int    facet_idx     = m_c->raycaster()->raycasters()[mesh_idx]->get_closest_facet(new_hit_point.cast<float>());
                new_hit_points.push_back({new_hit_point.cast<float>(), mesh_idx, size_t(facet_idx)});
            }

            hit_points = new_hit_points;
        } else {
            hit_points = {hit_points.front(), hit_points.back()};
        }
    }

    return mesh_hit_points_by_mesh;
}

// BBS
std::vector<GLGizmoPainterBase::ProjectedHeightRange> GLGizmoPainterBase::get_projected_height_range(
    const Vec2d& mouse_position,
    double resolution,
    const std::vector<const ModelVolume*>& part_volumes,
    const std::vector<Transform3d>& trafo_matrices) const
{
    std::vector<GLGizmoPainterBase::ProjectedHeightRange> hit_triangles_by_mesh;

    const Camera& camera = wxGetApp().plater()->get_camera();

    // In mesh_hit_points only the last item could have mesh_id == -1, any other items mustn't.
    update_raycast_cache(mouse_position, camera, trafo_matrices);
    if (m_rr.mesh_id == -1)
        return hit_triangles_by_mesh;

    ProjectedMousePosition mesh_hit_point = { m_rr.hit, m_rr.mesh_id, m_rr.facet };
    float z_bot_world= (trafo_matrices[m_rr.mesh_id] * Vec3d(m_rr.hit(0), m_rr.hit(1), m_rr.hit(2))).z();
    float z_top_world = z_bot_world+ m_cursor_height;
    hit_triangles_by_mesh.push_back({ z_bot_world, m_rr.mesh_id, size_t(m_rr.facet) });

    const Selection& selection = m_parent.get_selection();
    const ModelObject* mo = m_c->selection_info()->model_object();
    const ModelInstance* mi = mo->instances[selection.get_instance_idx()];
    const Transform3d   instance_trafo = m_parent.get_canvas_type() == GLCanvas3D::CanvasAssembleView ?
        mi->get_assemble_transformation().get_matrix() :
        mi->get_transformation().get_matrix();
    const Transform3d   instance_trafo_not_translate = m_parent.get_canvas_type() == GLCanvas3D::CanvasAssembleView ?
        mi->get_assemble_transformation().get_matrix_no_offset() :
        mi->get_transformation().get_matrix_no_offset();

    for (int mesh_idx = 0; mesh_idx < part_volumes.size(); mesh_idx++) {
        if (mesh_idx == m_rr.mesh_id)
            continue;

        const Transform3d& trafo = trafo_matrices[mesh_idx];
        const indexed_triangle_set& its = part_volumes[mesh_idx]->mesh().its;

        int first_hit_facet_idx = -1;
        for (int facet_idx = 0; facet_idx < its.indices.size(); facet_idx++) {
            stl_vertex v0 = its.vertices[its.indices[facet_idx].x()];
            stl_vertex v1 = its.vertices[its.indices[facet_idx].y()];
            stl_vertex v2 = its.vertices[its.indices[facet_idx].z()];

            float v0_z = (trafo * Vec3d(v0(0), v0(1), v0(2))).z();
            float v1_z = (trafo * Vec3d(v1(0), v1(1), v1(2))).z();
            float v2_z = (trafo * Vec3d(v2(0), v2(1), v2(2))).z();
            bool outside_range = (v0_z < z_bot_world&& v1_z < z_bot_world&& v2_z < z_bot_world) ||
                                 (v0_z > z_top_world && v1_z > z_top_world && v2_z > z_top_world);
            if (!outside_range) {
                first_hit_facet_idx = facet_idx;
                break;
            }
        }

        if (first_hit_facet_idx != -1) {
            hit_triangles_by_mesh.push_back({ z_bot_world, mesh_idx, (size_t)first_hit_facet_idx });
        }
    }

    return hit_triangles_by_mesh;
}

// Following function is called from GLCanvas3D to inform the gizmo about a mouse/keyboard event.
// The gizmo has an opportunity to react - if it does, it should return true so that the Canvas3D is
// aware that the event was reacted to and stops trying to make different sense of it. If the gizmo
// concludes that the event was not intended for it, it should return false.
bool GLGizmoPainterBase::gizmo_event(SLAGizmoEventType action, const Vec2d& mouse_position, bool shift_down, bool alt_down, bool control_down)
{
    Vec2d _mouse_position = mouse_position;
    if (action == SLAGizmoEventType::MouseWheelUp
     || action == SLAGizmoEventType::MouseWheelDown) {
        if (control_down) {
            //BBS
            if (m_tool_type == ToolType::BRUSH && m_cursor_type == TriangleSelector::CursorType::HEIGHT_RANGE) {
                m_cursor_height = action == SLAGizmoEventType::MouseWheelDown ? std::max(m_cursor_height - this->get_cursor_height_step(), this->get_cursor_height_min()) :
                                                                                std::min(m_cursor_height + this->get_cursor_height_step(), this->get_cursor_height_max());
                m_parent.set_as_dirty();
                return true;
            }

            if (m_tool_type == ToolType::BRUSH && (m_cursor_type == TriangleSelector::CursorType::SPHERE || m_cursor_type == TriangleSelector::CursorType::CIRCLE)) {
                m_cursor_radius = action == SLAGizmoEventType::MouseWheelDown ? std::max(m_cursor_radius - this->get_cursor_radius_step(), this->get_cursor_radius_min()) :
                                                                                std::min(m_cursor_radius + this->get_cursor_radius_step(), PlusStamp::active(this)?50.f:this->get_cursor_radius_max());
                m_parent.set_as_dirty();
                return true;
            }

            if (m_tool_type == ToolType::BUCKET_FILL || m_tool_type == ToolType::SMART_FILL) {
                // Connected has no setting to change, so the wheel zooms
                if (m_fill_mode == FillMode::Connected || m_fill_mode == FillMode::ByColor)
                    return false;
                if (m_fill_mode == FillMode::Planar)
                    m_planar_fill_offset = action == SLAGizmoEventType::MouseWheelDown ? std::max(m_planar_fill_offset - PlanarFillOffsetStep, PlanarFillOffsetMin)
                                                                                      : std::min(m_planar_fill_offset + PlanarFillOffsetStep, PlanarFillOffsetMax);
                else
                    m_smart_fill_angle = action == SLAGizmoEventType::MouseWheelDown ? std::max(m_smart_fill_angle - SmartFillAngleStep, SmartFillAngleMin)
                                                                                    : std::min(m_smart_fill_angle + SmartFillAngleStep, SmartFillAngleMax);
                m_parent.set_as_dirty();
                if (m_rr.mesh_id != -1) {
                    const Selection     &selection                 = m_parent.get_selection();
                    const ModelObject   *mo                        = m_c->selection_info()->model_object();
                    const ModelInstance *mi                        = mo->instances[selection.get_instance_idx()];
                    const Transform3d   trafo_matrix_not_translate = m_parent.get_canvas_type() == GLCanvas3D::CanvasAssembleView ?
                        mi->get_assemble_transformation().get_matrix_no_offset() * mo->volumes[m_rr.mesh_id]->get_matrix_no_offset() :
                        mi->get_transformation().get_matrix_no_offset() * mo->volumes[m_rr.mesh_id]->get_matrix_no_offset();
                    const Transform3d   trafo_matrix = m_parent.get_canvas_type() == GLCanvas3D::CanvasAssembleView ?
                        mi->get_assemble_transformation().get_matrix() * mo->volumes[m_rr.mesh_id]->get_matrix() :
                        mi->get_transformation().get_matrix() * mo->volumes[m_rr.mesh_id]->get_matrix();
                    if (m_fill_mode == FillMode::Planar)
                        m_triangle_selectors[m_rr.mesh_id]->coplanar_select_triangles(m_rr.hit, int(m_rr.facet), trafo_matrix_not_translate, m_planar_fill_offset, m_planar_fill_connected,
                                                                                      m_paint_on_overhangs_only ? get_highlight_angle_limit_deg() : 0.f, get_tilt_up_direction(), true);
                    else
                        m_triangle_selectors[m_rr.mesh_id]->seed_fill_select_triangles(m_rr.hit, int(m_rr.facet), trafo_matrix_not_translate, this->get_clipping_plane_in_volume_coordinates(trafo_matrix), m_smart_fill_angle,
                                                                                       m_paint_on_overhangs_only ? get_highlight_angle_limit_deg() : 0.f, get_tilt_up_direction(), true);
                    m_triangle_selectors[m_rr.mesh_id]->request_update_render_data();
                    m_seed_fill_last_mesh_id = m_rr.mesh_id;
                }
                return true;
            }

            if (m_tool_type == ToolType::GAP_FILL) {
                TriangleSelectorPatch::gap_area = action == SLAGizmoEventType::MouseWheelDown ?
                    std::max(TriangleSelectorPatch::gap_area - TriangleSelectorPatch::GapAreaStep, TriangleSelectorPatch::GapAreaMin) :
                    std::min(TriangleSelectorPatch::gap_area + TriangleSelectorPatch::GapAreaStep, TriangleSelectorPatch::GapAreaMax);
                m_parent.set_as_dirty();
                return true;
            }
        }
    }

    if (action == SLAGizmoEventType::LeftDown
     || action == SLAGizmoEventType::RightDown
    || (action == SLAGizmoEventType::Dragging && m_button_down != Button::None)) {

        if (m_triangle_selectors.empty())
            return false;

        EnforcerBlockerType new_state = EnforcerBlockerType::NONE;
        // BBS
        if (action == SLAGizmoEventType::Dragging) {
            if (m_button_down == Button::Right && this->get_right_button_state_type() == EnforcerBlockerType(-1))
                return false;
        }
        else {
            if (action == SLAGizmoEventType::RightDown && this->get_right_button_state_type() == EnforcerBlockerType(-1))
                return false;
        }

        if (! shift_down) {
            if (action == SLAGizmoEventType::Dragging)
                new_state = m_button_down == Button::Left ? this->get_left_button_state_type() : this->get_right_button_state_type();
            else
                new_state = action == SLAGizmoEventType::LeftDown ? this->get_left_button_state_type() : this->get_right_button_state_type();
        }

        const Camera        &camera                      = wxGetApp().plater()->get_camera();
        const Selection     &selection                   = m_parent.get_selection();
        const ModelObject   *mo                          = m_c->selection_info()->model_object();
        const ModelInstance *mi                          = mo->instances[selection.get_instance_idx()];
        Transform3d   instance_trafo = m_parent.get_canvas_type() == GLCanvas3D::CanvasAssembleView ?
            mi->get_assemble_transformation().get_matrix() :
            mi->get_transformation().get_matrix();
        Transform3d   instance_trafo_not_translate = m_parent.get_canvas_type() == GLCanvas3D::CanvasAssembleView ?
            mi->get_assemble_transformation().get_matrix_no_offset() :
            mi->get_transformation().get_matrix_no_offset();
        std::vector<const ModelVolume*> part_volumes;

        // Precalculate transformations of individual meshes.
        std::vector<Transform3d> trafo_matrices;
        std::vector<Transform3d> trafo_matrices_not_translate;
        for (const ModelVolume *mv : mo->volumes)
            if (mv->is_model_part()) {
                if (m_parent.get_canvas_type() == GLCanvas3D::CanvasAssembleView) {
                    Transform3d temp = instance_trafo * mv->get_matrix();
                    temp.translate(mv->get_transformation().get_offset() * (GLVolume::explosion_ratio - 1.0) + mi->get_offset_to_assembly() * (GLVolume::explosion_ratio - 1.0));
                    trafo_matrices.emplace_back(temp);
                }
                else {
                    trafo_matrices.emplace_back(instance_trafo* mv->get_matrix());
                }
                trafo_matrices_not_translate.emplace_back(instance_trafo_not_translate * mv->get_matrix_no_offset());
                part_volumes.push_back(mv);
            }

        // BBS
        if (m_tool_type == ToolType::BRUSH && m_cursor_type == TriangleSelector::CursorType::HEIGHT_RANGE)
        {
            std::vector<ProjectedHeightRange> projected_height_range_by_mesh = get_projected_height_range(_mouse_position, 1., part_volumes, trafo_matrices);
            m_last_mouse_click = Vec2d::Zero();

            for (int i = 0; i < projected_height_range_by_mesh.size(); i++) {
                const ProjectedHeightRange& phr = projected_height_range_by_mesh[i];
                int mesh_idx = phr.mesh_idx;

                // The mouse button click detection is enabled when there is a valid hit.
                // Missing the object entirely
                // shall not capture the mouse.
                const bool dragging_while_painting = (action == SLAGizmoEventType::Dragging && m_button_down != Button::None);
                if (mesh_idx != -1 && m_button_down == Button::None)
                    m_button_down = ((action == SLAGizmoEventType::LeftDown) ? Button::Left : Button::Right);

                const Transform3d& trafo_matrix = trafo_matrices[mesh_idx];
                const Transform3d& trafo_matrix_not_translate = trafo_matrices_not_translate[mesh_idx];

                // Calculate direction from camera to the hit (in mesh coords):
                Vec3f camera_pos = (trafo_matrix.inverse() * camera.get_position()).cast<float>();
                const TriangleSelector::ClippingPlane& clp = this->get_clipping_plane_in_volume_coordinates(trafo_matrix);

                std::unique_ptr<TriangleSelector::Cursor> cursor = TriangleSelector::SinglePointCursor::cursor_factory(phr.z_world,
                    camera_pos, m_cursor_height, trafo_matrix, clp);
                m_triangle_selectors[mesh_idx]->select_patch(int(phr.first_facet_idx), std::move(cursor), new_state, trafo_matrix_not_translate,
                    m_triangle_splitting_enabled, m_paint_on_overhangs_only ? get_highlight_angle_limit_deg() : 0.f, get_tilt_up_direction());

                m_triangle_selectors[mesh_idx]->request_update_render_data(true);
                m_last_mouse_click = _mouse_position;
            }

            return true;
        }

        if(PlusStamp::owner==this&&action==SLAGizmoEventType::Dragging&&m_tool_type==ToolType::BRUSH)return m_button_down!=Button::None;
        if (action == SLAGizmoEventType::Dragging && m_tool_type == ToolType::BRUSH ){
            if(m_vertical_only)
                _mouse_position.x() = m_last_mouse_click.x();
            else if(m_horizontal_only)
                _mouse_position.y() = m_last_mouse_click.y();
        }
        
        // Filter after axis locks and before projecting the stroke onto the surface.
        if (action == SLAGizmoEventType::Dragging && m_last_mouse_click != Vec2d::Zero() &&
            PlusStroke::settings.enabled() && m_tool_type == ToolType::BRUSH && PlusStroke::round_brush(m_cursor_type)) {
            _mouse_position = PlusStroke::settings.advance(m_last_mouse_click, _mouse_position);
            if (_mouse_position == m_last_mouse_click)
                return true;
        }

        std::vector<std::vector<ProjectedMousePosition>> projected_mouse_positions_by_mesh = get_projected_mouse_positions(_mouse_position, 1., trafo_matrices);
        m_last_mouse_click = Vec2d::Zero(); // only actual hits should be saved

        for (const std::vector<ProjectedMousePosition> &projected_mouse_positions : projected_mouse_positions_by_mesh) {
            assert(!projected_mouse_positions.empty());
            const int  mesh_idx                = projected_mouse_positions.front().mesh_idx;
            const bool dragging_while_painting = (action == SLAGizmoEventType::Dragging && m_button_down != Button::None);

            // The mouse button click detection is enabled when there is a valid hit.
            // Missing the object entirely
            // shall not capture the mouse.
            if (mesh_idx != -1)
                if (m_button_down == Button::None)
                    m_button_down = ((action == SLAGizmoEventType::LeftDown) ? Button::Left : Button::Right);

            // In case we have no valid hit, we can return. The event will be stopped when
            // dragging while painting (to prevent scene rotations and moving the object)
            if (mesh_idx == -1)
                return dragging_while_painting;

            const Transform3d &trafo_matrix               = trafo_matrices[mesh_idx];
            const Transform3d &trafo_matrix_not_translate = trafo_matrices_not_translate[mesh_idx];

            // Calculate direction from camera to the hit (in mesh coords):
            Vec3f camera_pos = (trafo_matrix.inverse() * camera.get_position()).cast<float>();

            assert(mesh_idx < int(m_triangle_selectors.size()));
            const TriangleSelector::ClippingPlane &clp = this->get_clipping_plane_in_volume_coordinates(trafo_matrix);
            if (m_tool_type == ToolType::SMART_FILL || m_tool_type == ToolType::BUCKET_FILL || (m_tool_type == ToolType::BRUSH && m_cursor_type == TriangleSelector::CursorType::POINTER)) {
                for(const ProjectedMousePosition &projected_mouse_position : projected_mouse_positions) {
                    assert(projected_mouse_position.mesh_idx == mesh_idx);
                    const Vec3f mesh_hit = projected_mouse_position.mesh_hit;
                    const int facet_idx = int(projected_mouse_position.facet_idx);
                    if(m_fill_mode==FillMode::ByColor && m_tool_type!=ToolType::BRUSH){
                        auto& selector=m_triangle_selectors[mesh_idx];
                        if(action==SLAGizmoEventType::Dragging)continue;
                        selector->select_color(mesh_hit,shift_down,facet_idx,trafo_matrix_not_translate,clp,m_paint_on_overhangs_only?get_highlight_angle_limit_deg():0.f,get_tilt_up_direction());
                        if(shift_down){m_button_down=Button::None;return true;}
                        selectionColors.extra.clear();
                        selector->seed_fill_apply_on_triangles(new_state);
                        selector->request_update_render_data(true);
                        m_seed_fill_last_mesh_id=-1;
                        continue;
                    }
                    if (m_fill_mode == FillMode::Planar && (m_tool_type == ToolType::SMART_FILL || m_tool_type == ToolType::BUCKET_FILL)) {
                        // Planar fill cuts faces at the section plane, which painting the preview cannot do. It previews again itself.
                        m_triangle_selectors[mesh_idx]->coplanar_paint_triangles(facet_idx, trafo_matrix_not_translate, clp, m_planar_fill_offset, m_planar_fill_connected,
                                                                                 m_paint_on_overhangs_only ? get_highlight_angle_limit_deg() : 0.f, get_tilt_up_direction(), new_state);
                        m_seed_fill_last_mesh_id = -1;
                        continue;
                    }
                    if(m_tool_type==ToolType::BUCKET_FILL&&m_fill_mode==FillMode::Smart){
                        m_triangle_selectors[mesh_idx]->bucket_fill_select_triangles(mesh_hit,facet_idx,clp,m_smart_fill_angle,true,true);
                        m_triangle_selectors[mesh_idx]->limit_color_spill(facet_idx,m_smart_fill_angle);
                    }
                    m_triangle_selectors[mesh_idx]->seed_fill_apply_on_triangles(new_state);
                    if (m_tool_type == ToolType::SMART_FILL)
                        m_triangle_selectors[mesh_idx]->seed_fill_select_triangles(mesh_hit, facet_idx, trafo_matrix_not_translate, clp, m_smart_fill_angle,
                                                                                       m_paint_on_overhangs_only ? get_highlight_angle_limit_deg() : 0.f, get_tilt_up_direction(), true);
                    else if (m_tool_type == ToolType::BRUSH && m_cursor_type == TriangleSelector::CursorType::POINTER)
                        // BBS: add infill_angle parameter
                        m_triangle_selectors[mesh_idx]->bucket_fill_select_triangles(mesh_hit, facet_idx, clp, -1.f, false, true);
                    else if (m_tool_type == ToolType::BUCKET_FILL)
                        // BBS: add infill_angle parameter
                        m_triangle_selectors[mesh_idx]->bucket_fill_select_triangles(mesh_hit, facet_idx, clp, m_fill_mode == FillMode::Connected ? -1.f : m_smart_fill_angle, true, true);

                    m_seed_fill_last_mesh_id = -1;
                }
            } else if (m_tool_type == ToolType::BRUSH) {
                assert(m_cursor_type == TriangleSelector::CursorType::CIRCLE || m_cursor_type == TriangleSelector::CursorType::SPHERE);

                                if(PlusStamp::owner==this){
                    using namespace PlusStamp;
                    if(!apply(*m_triangle_selectors[mesh_idx],projected_mouse_positions.front().mesh_hit,camera_pos,m_cursor_radius,trafo_matrix,clp,new_state))return true;
                } else if (projected_mouse_positions.size() == 1) {
                    const ProjectedMousePosition             &first_position = projected_mouse_positions.front();
                    std::unique_ptr<TriangleSelector::Cursor> cursor         = TriangleSelector::SinglePointCursor::cursor_factory(first_position.mesh_hit,
                                                                                                                                   camera_pos, m_cursor_radius,
                                                                                                                                   m_cursor_type, trafo_matrix, clp);
                    m_triangle_selectors[mesh_idx]->select_patch(int(first_position.facet_idx), std::move(cursor), new_state, trafo_matrix_not_translate,
                                                                 m_triangle_splitting_enabled, m_paint_on_overhangs_only ? get_highlight_angle_limit_deg() : 0.f, get_tilt_up_direction());
                } else {
                    for (auto first_position_it = projected_mouse_positions.cbegin(); first_position_it != projected_mouse_positions.cend() - 1; ++first_position_it) {
                        auto second_position_it = first_position_it + 1;
                        std::unique_ptr<TriangleSelector::Cursor> cursor = TriangleSelector::DoublePointCursor::cursor_factory(first_position_it->mesh_hit, second_position_it->mesh_hit, camera_pos, m_cursor_radius, m_cursor_type, trafo_matrix, clp);
                        m_triangle_selectors[mesh_idx]->select_patch(int(first_position_it->facet_idx), std::move(cursor), new_state, trafo_matrix_not_translate, m_triangle_splitting_enabled, m_paint_on_overhangs_only ? get_highlight_angle_limit_deg() : 0.f, get_tilt_up_direction());
                    }
                }
            }

            m_triangle_selectors[mesh_idx]->request_update_render_data(true);

            m_last_mouse_click = _mouse_position;
        }

        return true;
    }

    if (action == SLAGizmoEventType::Moving && (m_tool_type == ToolType::SMART_FILL || m_tool_type == ToolType::BUCKET_FILL || (m_tool_type == ToolType::BRUSH && m_cursor_type == TriangleSelector::CursorType::POINTER))) {
        if (m_triangle_selectors.empty())
            return false;

        const Camera        &camera                       = wxGetApp().plater()->get_camera();
        const Selection     &selection                    = m_parent.get_selection();
        const ModelObject   *mo                           = m_c->selection_info()->model_object();
        const ModelInstance *mi                           = mo->instances[selection.get_instance_idx()];
        const Transform3d    instance_trafo = m_parent.get_canvas_type() == GLCanvas3D::CanvasAssembleView ?
            mi->get_assemble_transformation().get_matrix() :
            mi->get_transformation().get_matrix();
        const Transform3d    instance_trafo_not_translate = m_parent.get_canvas_type() == GLCanvas3D::CanvasAssembleView ?
            mi->get_assemble_transformation().get_matrix_no_offset() :
            mi->get_transformation().get_matrix_no_offset();

        // Precalculate transformations of individual meshes.
        std::vector<Transform3d> trafo_matrices;
        std::vector<Transform3d> trafo_matrices_not_translate;
        for (const ModelVolume *mv : mo->volumes)
            if (mv->is_model_part()) {
                if (m_parent.get_canvas_type() == GLCanvas3D::CanvasAssembleView) {
                    Transform3d temp = instance_trafo * mv->get_matrix();
                    temp.translate(mv->get_transformation().get_offset() * (GLVolume::explosion_ratio - 1.0) + mi->get_offset_to_assembly() * (GLVolume::explosion_ratio - 1.0));
                    trafo_matrices.emplace_back(temp);
                }
                else {
                    trafo_matrices.emplace_back(instance_trafo * mv->get_matrix());
                }
                trafo_matrices_not_translate.emplace_back(instance_trafo_not_translate * mv->get_matrix_no_offset());
            }

        // Now "click" into all the prepared points and spill paint around them.
        update_raycast_cache(_mouse_position, camera, trafo_matrices);

        auto seed_fill_unselect_all = [this]() {
            for (auto &triangle_selector : m_triangle_selectors) {
                triangle_selector->seed_fill_unselect_all_triangles();
                triangle_selector->request_update_render_data();
            }
        };

        if (m_rr.mesh_id == -1) {
            // Clean selected by seed fill for all triangles in all meshes when a mouse isn't pointing on any mesh.
            seed_fill_unselect_all();
            m_seed_fill_last_mesh_id = -1;

            // In case we have no valid hit, we can return.
            return false;
        }

        // The mouse moved from one object's volume to another one. So it is needed to unselect all triangles selected by seed fill.
        if(m_rr.mesh_id != m_seed_fill_last_mesh_id)
            seed_fill_unselect_all();

        const Transform3d &trafo_matrix = trafo_matrices[m_rr.mesh_id];
        const Transform3d &trafo_matrix_not_translate = trafo_matrices_not_translate[m_rr.mesh_id];

        assert(m_rr.mesh_id < int(m_triangle_selectors.size()));
        const TriangleSelector::ClippingPlane &clp = this->get_clipping_plane_in_volume_coordinates(trafo_matrix);
        if(m_fill_mode==FillMode::ByColor && m_tool_type!=ToolType::BRUSH)
            m_triangle_selectors[m_rr.mesh_id]->select_color(m_rr.hit,false,int(m_rr.facet),trafo_matrix_not_translate,clp,m_paint_on_overhangs_only?get_highlight_angle_limit_deg():0.f,get_tilt_up_direction());
        else if (m_fill_mode == FillMode::Planar && (m_tool_type == ToolType::SMART_FILL || m_tool_type == ToolType::BUCKET_FILL))
            m_triangle_selectors[m_rr.mesh_id]->coplanar_select_triangles(m_rr.hit, int(m_rr.facet), trafo_matrix_not_translate, m_planar_fill_offset, m_planar_fill_connected,
                                                                          m_paint_on_overhangs_only ? get_highlight_angle_limit_deg() : 0.f, get_tilt_up_direction());
        else if (m_tool_type == ToolType::SMART_FILL)
            m_triangle_selectors[m_rr.mesh_id]->seed_fill_select_triangles(m_rr.hit, int(m_rr.facet), trafo_matrix_not_translate, clp, m_smart_fill_angle,
                                                                           m_paint_on_overhangs_only ? get_highlight_angle_limit_deg() : 0.f, get_tilt_up_direction(), false);
        else if (m_tool_type == ToolType::BRUSH && m_cursor_type == TriangleSelector::CursorType::POINTER)
            // BBS: add infill_angle parameter
            m_triangle_selectors[m_rr.mesh_id]->bucket_fill_select_triangles(m_rr.hit, int(m_rr.facet), clp, -1.f, false);
        else if (m_tool_type == ToolType::BUCKET_FILL)
            // BBS: add infill_angle parameter
            m_triangle_selectors[m_rr.mesh_id]->bucket_fill_select_triangles(m_rr.hit, int(m_rr.facet), clp, m_fill_mode == FillMode::Connected ? -1.f : m_smart_fill_angle, true);
        if(m_tool_type==ToolType::BUCKET_FILL&&m_fill_mode==FillMode::Smart)
            m_triangle_selectors[m_rr.mesh_id]->limit_color_spill(int(m_rr.facet),m_smart_fill_angle);
        m_triangle_selectors[m_rr.mesh_id]->request_update_render_data();
        m_seed_fill_last_mesh_id = m_rr.mesh_id;
        return true;
    }

    if ((action == SLAGizmoEventType::LeftUp || action == SLAGizmoEventType::RightUp)
      && m_button_down != Button::None) {
        // Take snapshot and update ModelVolume data.
        wxString action_name = this->handle_snapshot_action_name(shift_down, m_button_down);
        Plater::TakeSnapshot snapshot(wxGetApp().plater(), std::string(action_name.ToUTF8().data()), UndoRedo::SnapshotType::GizmoAction);
        update_model_object();

        m_button_down = Button::None;
        m_last_mouse_click = Vec2d::Zero();
        return true;
    }

    return false;
}

bool GLGizmoPainterBase::on_mouse(const wxMouseEvent &mouse_event)
{
    // wxCoord == int --> wx/types.h
    Vec2i32 mouse_coord(mouse_event.GetX(), mouse_event.GetY());
    Vec2d mouse_pos = mouse_coord.cast<double>();

    if (mouse_event.Moving()) {
        // No button is down, yet a stroke is still open: its release went elsewhere, as a paint drag does not
        // capture the mouse. End the stroke as that release would have.
        if (m_button_down != Button::None)
            gizmo_event(m_button_down == Button::Left ? SLAGizmoEventType::LeftUp : SLAGizmoEventType::RightUp, mouse_pos,
                        mouse_event.ShiftDown(), mouse_event.AltDown(), false);
        gizmo_event(SLAGizmoEventType::Moving, mouse_pos, mouse_event.ShiftDown(), mouse_event.AltDown(), false);
        return false;
    }

    // when control is down we allow scene pan and rotation even when clicking
    // over some object
    bool control_down           = mouse_event.CmdDown();
    bool grabber_contains_mouse = (get_hover_id() != -1);

    const Selection &selection = m_parent.get_selection();
    int selected_object_idx = selection.get_object_idx();
    if (mouse_event.LeftDown()) {
        if ((!control_down || grabber_contains_mouse) &&            
            gizmo_event(SLAGizmoEventType::LeftDown, mouse_pos, mouse_event.ShiftDown(), mouse_event.AltDown(), false))
            // the gizmo got the event and took some action, there is no need
            // to do anything more
            return true;
    } else if (mouse_event.RightDown()){
        if (!control_down && selected_object_idx != -1 &&
            gizmo_event(SLAGizmoEventType::RightDown, mouse_pos, false, false, false)) 
            // event was taken care of
            return true;
    } else if (mouse_event.Dragging()) {
        if (m_parent.get_move_volume_id() != -1)
            // don't allow dragging objects with the Sla gizmo on
            return true;
        if (!control_down && gizmo_event(SLAGizmoEventType::Dragging,
                                         mouse_pos, mouse_event.ShiftDown(),
                                         mouse_event.AltDown(), false)) {
            // the gizmo got the event and took some action, no need to do
            // anything more here
            m_parent.set_as_dirty();
            return true;
        }
        if(control_down && (mouse_event.LeftIsDown() || mouse_event.RightIsDown()))
        {
            // CTRL has been pressed while already dragging -> stop current action
            if (mouse_event.LeftIsDown())
                gizmo_event(SLAGizmoEventType::LeftUp, mouse_pos, mouse_event.ShiftDown(), mouse_event.AltDown(), true);
            else if (mouse_event.RightIsDown())
                gizmo_event(SLAGizmoEventType::RightUp, mouse_pos, mouse_event.ShiftDown(), mouse_event.AltDown(), true);
            return false;
        }
    } else if (mouse_event.LeftUp()) {
        if (!m_parent.is_mouse_dragging()) {
            // in case SLA/FDM gizmo is selected, we just pass the LeftUp
            // event and stop processing - neither object moving or selecting
            // is suppressed in that case
            gizmo_event(SLAGizmoEventType::LeftUp, mouse_pos, mouse_event.ShiftDown(), mouse_event.AltDown(), control_down);
            return true;
        }
    } else if (mouse_event.RightUp()) {
        if (!m_parent.is_mouse_dragging()) {
            gizmo_event(SLAGizmoEventType::RightUp, mouse_pos, mouse_event.ShiftDown(), mouse_event.AltDown(), control_down);
            return true;
        }
    }
    return false;
}

void GLGizmoPainterBase::update_raycast_cache(const Vec2d& mouse_position,
                                              const Camera& camera,
                                              const std::vector<Transform3d>& trafo_matrices) const
{
    if (m_rr.mouse_position == mouse_position) {
        // Same query as last time - the answer is already in the cache.
        return;
    }

    Vec3f normal =  Vec3f::Zero();
    Vec3f hit = Vec3f::Zero();
    size_t facet = 0;
    Vec3f closest_hit = Vec3f::Zero();
    double closest_hit_squared_distance = std::numeric_limits<double>::max();
    size_t closest_facet = 0;
    int closest_hit_mesh_id = -1;

    // Cast a ray on all meshes, pick the closest hit and save it for the respective mesh
    for (int mesh_id = 0; mesh_id < int(trafo_matrices.size()); ++mesh_id) {

        if (m_c->raycaster()->raycasters()[mesh_id]->unproject_on_mesh(
                   mouse_position,
                   trafo_matrices[mesh_id],
                   camera,
                   hit,
                   normal,
                   m_c->object_clipper()->get_clipping_plane(),
                   &facet,
                   m_parent.get_canvas_type() != GLCanvas3D::CanvasAssembleView))
        {
            // In case this hit is clipped, skip it.
            if (is_mesh_point_clipped(hit.cast<double>(), trafo_matrices[mesh_id]))
                continue;

            // Is this hit the closest to the camera so far?
            double hit_squared_distance = (camera.get_position()-trafo_matrices[mesh_id]*hit.cast<double>()).squaredNorm();
            if (hit_squared_distance < closest_hit_squared_distance) {
                closest_hit_squared_distance = hit_squared_distance;
                closest_facet = facet;
                closest_hit_mesh_id = mesh_id;
                closest_hit = hit;
            }
        }
    }
    if (closest_hit_mesh_id != -1 && ! is_mesh_paintable(closest_hit_mesh_id))
        closest_hit_mesh_id = -1;

    m_rr = {mouse_position, closest_hit_mesh_id, closest_hit, closest_facet};
}

bool GLGizmoPainterBase::on_is_activable() const
{
    const Selection& selection = m_parent.get_selection();

    if (wxGetApp().preset_bundle->printers.get_edited_preset().printer_technology() != ptFFF
        || !selection.is_single_full_instance()/* || wxGetApp().get_mode() == comSimple*/)
        return false;

    // BBS
#if 0
    // Check that none of the selected volumes is outside. Only SLA auxiliaries (supports) are allowed outside.
    const Selection::IndicesList& list = selection.get_volume_idxs();
    return std::all_of(list.cbegin(), list.cend(), [&selection](unsigned int idx) { return !selection.get_volume(idx)->is_outside; });
#else
    return true;
#endif
}

bool GLGizmoPainterBase::on_is_selectable() const
{
    //BBS
    /*return (wxGetApp().preset_bundle->printers.get_edited_preset().printer_technology() == ptFFF
         && wxGetApp().get_mode() != comSimple );*/
    return (wxGetApp().preset_bundle->printers.get_edited_preset().printer_technology() == ptFFF);
}


CommonGizmosDataID GLGizmoPainterBase::on_get_requirements() const
{
    return CommonGizmosDataID(
                int(CommonGizmosDataID::SelectionInfo)
              | int(CommonGizmosDataID::InstancesHider)
              | int(CommonGizmosDataID::Raycaster)
              | int(CommonGizmosDataID::ObjectClipper));
}


void GLGizmoPainterBase::on_set_state()
{
    if (m_state == m_old_state)
        return;

    if (m_state == On && m_old_state != On) { // the gizmo was just turned on
        selectionColors={};
        PlusMasks::painterOwner=this;
        // Re-applying the same mask with a different margin must not accumulate
        // earlier loads. Reuse the baseline only while the paint is unchanged.
        struct LastLoad {
            ObjectID part;
            EnforcerBlockerType state = EnforcerBlockerType::NONE;
            TriangleSelector::TriangleSplittingData mask, before, after;
        };
        PlusMasks::restorePaint=[this, last = LastLoad{}](const ModelVolume* part,const FacetsAnnotation& paint) mutable {
            auto* pl=wxGetApp().plater();
            auto* mo=m_c->selection_info()?m_c->selection_info()->model_object():nullptr;
            if(!mo||!pl||!part||part->get_object()!=mo)return false;
            if(!selectors_match_parts(*mo,m_triangle_selectors))update_from_model_object(false);
            if(!selectors_match_parts(*mo,m_triangle_selectors))return false;
            const auto state=get_painter_type()==PainterGizmoType::TEXTURE_DISPLACEMENT?EnforcerBlockerType::ENFORCER:get_left_button_state_type();
            if(int(state)<=0||state>EnforcerBlockerType::ExtruderMax)return false;
            size_t idx=0;
            for(auto* candidate:mo->volumes){
                if(!candidate->is_model_part())continue;
                if(idx>=m_triangle_selectors.size())break;
                auto& src=m_triangle_selectors[idx++];
                if(candidate!=part||!src||&src->stamp_mesh()!=&part->mesh())continue;
                auto commit_mask = [&] {
                    src->request_update_render_data(true);
                    update_model_object();
                    m_parent.set_as_dirty();
                    // The brush defaults to the first spool if its previous slot disappeared.
                    if (get_painter_type() == PainterGizmoType::MM_SEGMENTATION &&
                        int(state) == std::max(1, part->extruder_id()))
                        pl->get_notification_manager()->push_notification(
                            _u8L("Mask loaded with the part's base filament. Select a different filament and click LOAD for a visible colour change."));
                };
                // Creator masks consist of complete original facets. Apply these
                // directly on the verified mesh, preserving other painted faces.
                const auto& data=paint.get_data();
                if(data.triangles_to_split.empty())return false;
                for(const auto& item:data.triangles_to_split)
                    if(size_t(item.triangle_idx)>=part->mesh().its.indices.size())return false;
                const float bleed = get_painter_type() == PainterGizmoType::MM_SEGMENTATION ? PlusMasks::paint_bleed.amount() :
                                    get_painter_type() == PainterGizmoType::TEXTURE_DISPLACEMENT ? PlusMasks::texture_bleed.amount() : 0.f;
                const bool adjustable = get_painter_type() == PainterGizmoType::MM_SEGMENTATION ||
                                        get_painter_type() == PainterGizmoType::TEXTURE_DISPLACEMENT;
                const bool same_load = adjustable && last.part == part->id() && last.state == state && last.mask == data;
                // Even a zero-margin load needs the original colors for a later inset.
                if(!adjustable && data.bitstream.size()==4*data.triangles_to_split.size()){
                    last = {};
                    Plater::TakeSnapshot snapshot(pl,"Load surface mask",UndoRedo::SnapshotType::GizmoAction);
                    for(const auto& item:data.triangles_to_split){
                        const auto offset=item.bitstream_start_idx;
                        if(data.bitstream[offset+2])src->set_facet(item.triangle_idx,state);
                    }
                    commit_mask();
                    return true;
                }
                TriangleSelector temp(part->mesh());
                temp.deserialize(data,false);
                if (bleed != 0.f) {
                    Transform3d placement = part->get_matrix();
                    const int instance = m_parent.get_selection().get_instance_idx();
                    if (size_t(instance) < mo->instances.size())
                        placement = mo->instances[instance]->get_transformation().get_matrix() * placement;
                    else if (mo->instances.size() == 1)
                        placement = mo->instances.front()->get_transformation().get_matrix() * placement;
                    if (!PlusMasks::expand_surface_mask(temp, EnforcerBlockerType::FUZZY_SKIN, placement, bleed)) {
                        temp.deserialize(data, true);
                        pl->get_notification_manager()->push_notification(
                            _u8L("Loaded the original mask. This surface is too complex for the selected bleed."));
                    }
                }
                EnforcerBlockerStateMap map{};map[size_t(EnforcerBlockerType::FUZZY_SKIN)]=state;
                temp.remap_triangle_state(map);
                if (!temp.has_facets(state)) {
                    if (bleed >= 0.f)
                        return false;
                    pl->get_notification_manager()->push_notification(
                        _u8L("The inset removes the entire mask. Try a smaller negative bleed."));
                    return true;
                }
                auto existing = src->serialize();
                if (same_load && existing == last.after)
                    existing = last.before;
                auto updated = temp.serialize();
                if (!existing.triangles_to_split.empty()) {
                    // An additive overlay would leave the original wide border
                    // in place on SET -> LOAD with the same paint or texture.
                    std::optional<TriangleSelector::TriangleSplittingData> cleared;
                    if (bleed < 0.f && TriangleSelector::has_facets(existing, state)) {
                        cleared = PlusSurface::overlay_paint(existing, data, state);
                        if (!cleared) {
                            pl->get_notification_manager()->push_notification(
                                _u8L("The paint edges have changed. Undo the last stroke or save the mask again before shrinking it."));
                            return true;
                        }
                    }
                    const auto &base = cleared ? *cleared : existing;
                    if (auto exact = PlusSurface::overlay_paint(base, updated))
                        updated = std::move(*exact);
                    else
                        updated = TriangleSelector::remap_painting(part->mesh().its, updated, part->mesh().its,
                                                                   Transform3d::Identity(), std::cref(base));
                }
                Plater::TakeSnapshot snapshot(pl,"Load surface mask",UndoRedo::SnapshotType::GizmoAction);
                src->deserialize(updated,true);
                if (adjustable)
                    // Serialization omits cleared whole facets. Compare the next load
                    // against this canonical form so a smaller inset can restore them.
                    last = {part->id(), state, data, std::move(existing), src->serialize()};
                commit_mask();
                return true;
            }
            return false;
        };
        PlusMasks::capturePaint=[this](PlusMasks::Field& f){
            const bool dual=PlusStamp::active(this)&&this==PlusStamp::colorOwner&&PlusStamp::mode==5;
            auto* mo=m_c->selection_info()?m_c->selection_info()->model_object():nullptr;
            if(!mo)return;
            if(!selectors_match_parts(*mo,m_triangle_selectors))update_from_model_object(false);
            if(!selectors_match_parts(*mo,m_triangle_selectors))return;
            const auto state=get_painter_type()==PainterGizmoType::TEXTURE_DISPLACEMENT?EnforcerBlockerType::ENFORCER:get_left_button_state_type();
            if(int(state)<=0||state>EnforcerBlockerType::ExtruderMax)return;
            size_t idx=0;
            for(auto* part:mo->volumes){
                if(!part->is_model_part())continue;
                if(idx>=m_triangle_selectors.size())return;
                const auto& src=m_triangle_selectors[idx++];
                if(!src||&src->stamp_mesh()!=&part->mesh())continue;
                if(!src->has_facets(state)&&!(dual&&src->has_facets(EnforcerBlockerType(PlusStamp::secondFilament))))continue;
                TriangleSelector temp(part->mesh());
                temp.deserialize(src->serialize(),false);
                EnforcerBlockerStateMap map{};map[size_t(state)]=EnforcerBlockerType::FUZZY_SKIN;
                if(dual&&PlusStamp::secondFilament>0&&size_t(PlusStamp::secondFilament)<map.size())
                    map[size_t(PlusStamp::secondFilament)]=EnforcerBlockerType::FUZZY_SKIN;
                temp.remap_triangle_state(map);
                PlusSurface::Snapshot snapshot;snapshot.paint.set(temp);
                f.surface=PlusSurface::bind(wxGetApp().plater()->model(),*part,snapshot.paint);
                if(!f.valid()){
                    auto instance=m_parent.get_selection().get_instance_idx();
                    if(instance<0 && mo->instances.size()==1)instance=0;
                    if(size_t(instance)>=mo->instances.size()){ f={};return; }
                    const Matrix3d linear=(mo->instances[instance]->get_transformation().get_matrix()*part->get_matrix()).linear();
                    PlusMasks::surface_thumbnail(f, temp.get_facets(EnforcerBlockerType::FUZZY_SKIN),
                                                 linear, wxGetApp().plater()->get_camera());
                }
                return;
            }
        };
        m_parent.enable_picking(false);
        on_opening();

        const Selection& selection = m_parent.get_selection();
        //Camera& camera = wxGetApp().plater()->get_camera();
        //Vec3d rotate_target = selection.get_bounding_box().center();
        //rotate_target(2) = 0.f;
        //Vec3d position = camera.get_position();
        //camera.set_target(rotate_target);
        //camera.look_at(position, rotate_target, Vec3d::UnitZ());
    }
    if (m_state == Off && m_old_state != Off) { // the gizmo was just turned Off
        selectionColors={};paintingFilaments=false;
        if(PlusMasks::painterOwner==this){PlusMasks::painterOwner=nullptr;PlusMasks::capturePaint={};PlusMasks::restorePaint={};}
        m_parent.enable_picking(true);
        // we are actually shutting down
        on_shutdown();
        m_old_mo_id = -1;
        //m_iva.release_geometry();
        m_triangle_selectors.clear();
        // A stroke still open goes with the selectors. Its state must not carry into the next session, where the
        // first move would end it as if released and the first press would paint a line from its last position.
        m_button_down      = Button::None;
        m_last_mouse_click = Vec2d::Zero();

        //Camera& camera = wxGetApp().plater()->get_camera();
        //camera.look_at(camera.get_position(), m_previous_target, Vec3d::UnitZ());
        //camera.set_target(m_previous_target);
        //camera.recover_from_free_camera();
    }
    m_old_state = m_state;
}



void GLGizmoPainterBase::on_load(cereal::BinaryInputArchive&)
{
    // We should update the gizmo from current ModelObject, but it is not
    // possible at this point. That would require having updated selection and
    // common gizmos data, which is not done at this point. Instead, save
    // a flag to do the update in set_painter_gizmo_data, which will be called
    // soon after.
    m_schedule_update = true;
}

TriangleSelector::ClippingPlane GLGizmoPainterBase::get_clipping_plane_in_volume_coordinates(const Transform3d &trafo) const {
    const ::Slic3r::GUI::ClippingPlane *const clipping_plane = m_c->object_clipper()->get_clipping_plane();
    if (clipping_plane == nullptr || !clipping_plane->is_active())
        return {};

    const Vec3d  clp_normal = clipping_plane->get_normal();
    const double clp_offset = clipping_plane->get_offset();

    const Transform3d trafo_normal = Transform3d(trafo.linear().transpose());
    const Transform3d trafo_inv    = trafo.inverse();

    Vec3d point_on_plane             = clp_normal * clp_offset;
    Vec3d point_on_plane_transformed = trafo_inv * point_on_plane;
    Vec3d normal_transformed         = trafo_normal * clp_normal;
    auto offset_transformed          = float(point_on_plane_transformed.dot(normal_transformed));

    return TriangleSelector::ClippingPlane({float(normal_transformed.x()), float(normal_transformed.y()), float(normal_transformed.z()), offset_transformed});
}

// ORCA: cursor color while a button is held: the color `state` paints with, or the erase color when erasing.
// `fixed_color` is for color painting, which does not use the brush colors
static ColorRGBA cursor_color(EnforcerBlockerType state, bool brush_colors, const ColorRGBA& fixed_color)
{
    // Shift erases with both buttons, see gizmo_event()
    if (state == EnforcerBlockerType::NONE || ImGui::GetIO().KeyShift)
        return ui_colors().eraser;
    if (!brush_colors)
        return fixed_color;
    ColorRGBA color = state == EnforcerBlockerType::BLOCKER ? ui_colors().blocker : ui_colors().enforcer;
    color.a(PAINT_CURSOR_OPACITY);
    return color;
}

// ORCA: the selector's own colors (color painting) or the brush colors of the color set
ColorRGBA TriangleSelectorPatch::state_color(size_t idx) const
{
    if (!m_ebt_colors.empty())
        return m_ebt_colors[idx];
    return idx == size_t(EnforcerBlockerType::ENFORCER) ? ui_colors().enforcer :
           idx == size_t(EnforcerBlockerType::BLOCKER)  ? ui_colors().blocker : GLVolume::NEUTRAL_COLOR;
}

ColorRGBA GLGizmoPainterBase::get_cursor_sphere_left_button_color() const
{
    // ORCA: color painting keeps its hover color, the selected filament, while painting
    ColorRGBA hover_color = get_cursor_hover_color();
    hover_color.a(PAINT_CURSOR_OPACITY);
    return cursor_color(get_left_button_state_type(), paints_with_brush_colors(), hover_color);
}

ColorRGBA GLGizmoPainterBase::get_cursor_sphere_right_button_color() const
{
    return cursor_color(get_right_button_state_type(), paints_with_brush_colors(), { 1.0f, 0.0f, 0.0f, 0.25f });
}

ColorRGBA TriangleSelectorGUI::get_seed_fill_color(const ColorRGBA& base_color)
{
    // BBS
    return {
        base_color.r() * 1.25f < 1.f ? base_color.r() * 1.25f : 1.f,
        base_color.g() * 1.25f < 1.f ? base_color.g() * 1.25f : 1.f,
        base_color.b() * 1.25f < 1.f ? base_color.b() * 1.25f : 1.f,
        1.f};
}

void TriangleSelectorGUI::render(ImGuiWrapper* imgui, const Transform3d& matrix)
{
    if (m_update_render_data) {
        update_render_data();
        m_update_render_data = false;
    }

    auto* shader = wxGetApp().get_current_shader();
    if (! shader)
        return;
    assert(shader->get_name() == "gouraud" || shader->get_name() == "mm_gouraud");

    for (auto iva : {std::make_pair(&m_iva_enforcers, ui_colors().enforcer),
                     std::make_pair(&m_iva_blockers, ui_colors().blocker)}) {
        iva.first->set_color(iva.second);
        iva.first->render();
    }

    for (auto& iva : m_iva_seed_fills) {
        size_t           color_idx = &iva - &m_iva_seed_fills.front();
        const ColorRGBA& color     = TriangleSelectorGUI::get_seed_fill_color(color_idx == 1 ? ui_colors().enforcer :
            color_idx == 2 ? ui_colors().blocker :
            GLVolume::NEUTRAL_COLOR);
        iva.set_color(color);
        iva.render();
    }

    render_paint_contour(matrix);

#ifdef PRUSASLICER_TRIANGLE_SELECTOR_DEBUG
    if (imgui)
        render_debug(imgui);
    else
        assert(false); // If you want debug output, pass ptr to ImGuiWrapper.
#endif
}

void TriangleSelectorGUI::update_render_data()
{
    int              enf_cnt = 0;
    int              blc_cnt = 0;
    std::vector<int> seed_fill_cnt(m_iva_seed_fills.size(), 0);

    for (auto* iva : { &m_iva_enforcers, &m_iva_blockers }) {
        iva->reset();
    }

    for (auto& iva : m_iva_seed_fills) {
        iva.reset();
    }

    GLModel::Geometry iva_enforcers_data;
    iva_enforcers_data.format = { GLModel::Geometry::EPrimitiveType::Triangles, GLModel::Geometry::EVertexLayout::P3N3 };
    GLModel::Geometry iva_blockers_data;
    iva_blockers_data.format = { GLModel::Geometry::EPrimitiveType::Triangles, GLModel::Geometry::EVertexLayout::P3N3 };
    std::array<GLModel::Geometry, 3> iva_seed_fills_data;
    for (auto& data : iva_seed_fills_data)
        data.format = { GLModel::Geometry::EPrimitiveType::Triangles, GLModel::Geometry::EVertexLayout::P3N3 };

    // small value used to offset triangles along their normal to avoid z-fighting
    static const float offset = 0.001f;

    for (const Triangle &tr : m_triangles) {
        if (!tr.valid() || tr.is_split() || (tr.get_state() == EnforcerBlockerType::NONE && !tr.is_selected_by_seed_fill()))
            continue;

        int tr_state = int(tr.get_state());
        GLModel::Geometry &iva = tr.is_selected_by_seed_fill()                   ? iva_seed_fills_data[tr_state] :
                                 tr.get_state() == EnforcerBlockerType::ENFORCER ? iva_enforcers_data :
                                                                                   iva_blockers_data;
        int                  &cnt = tr.is_selected_by_seed_fill()                   ? seed_fill_cnt[tr_state] :
                                    tr.get_state() == EnforcerBlockerType::ENFORCER ? enf_cnt :
                                                                                      blc_cnt;
        const Vec3f          &v0  = m_vertices[tr.verts_idxs[0]].v;
        const Vec3f          &v1  = m_vertices[tr.verts_idxs[1]].v;
        const Vec3f          &v2  = m_vertices[tr.verts_idxs[2]].v;
        //FIXME the normal may likely be pulled from m_triangle_selectors, but it may not be worth the effort
        // or the current implementation may be more cache friendly.
        const Vec3f           n   = (v1 - v0).cross(v2 - v1).normalized();
        // small value used to offset triangles along their normal to avoid z-fighting
        const Vec3f    offset_n   = offset * n;
        iva.add_vertex(v0 + offset_n, n);
        iva.add_vertex(v1 + offset_n, n);
        iva.add_vertex(v2 + offset_n, n);
        iva.add_triangle((unsigned int)cnt, (unsigned int)cnt + 1, (unsigned int)cnt + 2);
        cnt += 3;
    }

    if (!iva_enforcers_data.is_empty())
        m_iva_enforcers.init_from(std::move(iva_enforcers_data));
    if (!iva_blockers_data.is_empty())
        m_iva_blockers.init_from(std::move(iva_blockers_data));
    for (size_t i = 0; i < m_iva_seed_fills.size(); ++i) {
        if (!iva_seed_fills_data[i].is_empty())
            m_iva_seed_fills[i].init_from(std::move(iva_seed_fills_data[i]));
    }

    update_paint_contour();
}

// BBS
bool TrianglePatch::is_fragment() const
{
    return this->area < TriangleSelectorPatch::gap_area;
}

float TriangleSelectorPatch::gap_area = TriangleSelectorPatch::GapAreaMin;

void TriangleSelectorPatch::render(ImGuiWrapper* imgui, const Transform3d& matrix)
{
    static bool last_show_wireframe = false;
    if (last_show_wireframe != wxGetApp().plater()->is_show_wireframe()) {
        last_show_wireframe  = wxGetApp().plater()->is_show_wireframe();
        m_update_render_data = true;
        m_paint_changed      = true;
    }
    if (m_update_render_data) {
        update_render_data();
        m_update_render_data = false;
    }

    auto* shader = wxGetApp().get_current_shader();
    if (!shader)
        return;
    assert(shader->get_name() == "gouraud" || shader->get_name() == "mm_gouraud");
    bool  show_wireframe = false;
    if (wxGetApp().plater()->is_wireframe_enabled()) {
        if (m_need_wireframe && wxGetApp().plater()->is_show_wireframe()) {
            //BOOST_LOG_TRIVIAL(info) << __FUNCTION__ << boost::format(", show_wireframe on");
            shader->set_uniform("show_wireframe", true);
            show_wireframe = true;
        }
        else {
            //BOOST_LOG_TRIVIAL(info) << __FUNCTION__ << boost::format(", show_wireframe off");
            shader->set_uniform("show_wireframe", false);
        }
    }

    for (size_t buffer_idx = 0; buffer_idx < m_triangle_patches.size(); ++buffer_idx) {
        if (this->has_VBOs(buffer_idx)) {
            const TrianglePatch& patch = m_triangle_patches[buffer_idx];
            ColorRGBA color;
            if (patch.is_fragment() && !patch.neighbor_types.empty()) {
                size_t color_idx = (size_t)*patch.neighbor_types.begin();
                color = state_color(color_idx);
                color.a(0.85);
            }
            else {
                size_t color_idx = (size_t)patch.type;
                color = state_color(color_idx);
            }
            //to make black not too hard too see
            ColorRGBA new_color = adjust_color_for_rendering(color);
            shader->set_uniform("uniform_color", new_color);
            this->render(buffer_idx, show_wireframe);
        }
    }

    render_paint_contour(matrix);
}

void TriangleSelectorPatch::update_triangles_per_type()
{
    //BOOST_LOG_TRIVIAL(info) << __FUNCTION__ << boost::format(", enter");
    m_triangle_patches.resize((int)EnforcerBlockerType::ExtruderMax + 1);
    for (int i = 0; i < m_triangle_patches.size(); i++) {
        auto& patch = m_triangle_patches[i];
        patch.type = (EnforcerBlockerType)i;
        patch.triangle_indices.reserve(m_triangles.size() / 3);
    }

    bool using_wireframe = (m_need_wireframe && wxGetApp().plater()->is_wireframe_enabled() && wxGetApp().plater()->is_show_wireframe()) ? true : false;

    for (auto& triangle : m_triangles) {
        if (!triangle.valid() || triangle.is_split())
            continue;

        int state = (int)triangle.get_state();
        auto& patch = m_triangle_patches[state];
        //patch.triangle_indices.insert(patch.triangle_indices.end(), triangle.verts_idxs.begin(), triangle.verts_idxs.end());
        for (int i = 0; i < 3; ++i) {
            int j = triangle.verts_idxs[i];
            int index = using_wireframe?int(patch.patch_vertices.size()/6) : int(patch.patch_vertices.size()/3);
            //BOOST_LOG_TRIVIAL(info) << __FUNCTION__ << boost::format(", Line %1%: i=%2%, j=%3%, index=%4%, v[%5%,%6%,%7%]")%__LINE__%i%j%index%m_vertices[j].v(0)%m_vertices[j].v(1)%m_vertices[j].v(2);
            patch.patch_vertices.emplace_back(m_vertices[j].v(0));
            patch.patch_vertices.emplace_back(m_vertices[j].v(1));
            patch.patch_vertices.emplace_back(m_vertices[j].v(2));
            if (using_wireframe) {
                if (i == 0) {
                    patch.patch_vertices.emplace_back(1.0);
                    patch.patch_vertices.emplace_back(0.0);
                    patch.patch_vertices.emplace_back(0.0);
                }
                else if (i == 1) {
                    patch.patch_vertices.emplace_back(0.0);
                    patch.patch_vertices.emplace_back(1.0);
                    patch.patch_vertices.emplace_back(0.0);
                }
                else {
                    patch.patch_vertices.emplace_back(0.0);
                    patch.patch_vertices.emplace_back(0.0);
                    patch.patch_vertices.emplace_back(1.0);
                }
            }
            patch.triangle_indices.emplace_back( index);
        }
        //BOOST_LOG_TRIVIAL(info) << __FUNCTION__ << boost::format(", Line %1%: state=%2%, vertice size=%3%, triangle size %4%")%__LINE__%state%patch.patch_vertices.size()%patch.triangle_indices.size();
    }
    //BOOST_LOG_TRIVIAL(info) << __FUNCTION__ << boost::format("exit");
}

void TriangleSelectorPatch::update_selector_triangles()
{
    for (TrianglePatch& patch : m_triangle_patches) {
        if (!patch.is_fragment() || patch.neighbor_types.empty())
            continue;

        EnforcerBlockerType type = *patch.neighbor_types.begin();
        for (int facet_idx : patch.facet_indices) {
            m_triangles[facet_idx].set_state(type);
        }
    }
}

void TriangleSelectorPatch::update_triangles_per_patch()
{
    auto [neighbors, neighbors_propagated] = this->precompute_all_neighbors();
    std::vector<bool>  visited(m_triangles.size(), false);

    bool using_wireframe = (m_need_wireframe && wxGetApp().plater()->is_wireframe_enabled() && wxGetApp().plater()->is_show_wireframe()) ? true : false; 

    auto get_all_touching_triangles = [this](int facet_idx, const Vec3i32& neighbors, const Vec3i32& neighbors_propagated) -> std::vector<int> {
        assert(facet_idx != -1 && facet_idx < int(m_triangles.size()));
        assert(this->verify_triangle_neighbors(m_triangles[facet_idx], neighbors));
        std::vector<int> touching_triangles;
        Vec3i32            vertices = { m_triangles[facet_idx].verts_idxs[0], m_triangles[facet_idx].verts_idxs[1], m_triangles[facet_idx].verts_idxs[2] };
        append_touching_subtriangles(neighbors(0), vertices(1), vertices(0), touching_triangles);
        append_touching_subtriangles(neighbors(1), vertices(2), vertices(1), touching_triangles);
        append_touching_subtriangles(neighbors(2), vertices(0), vertices(2), touching_triangles);

        for (int neighbor_idx : neighbors_propagated)
            if (neighbor_idx != -1 && !m_triangles[neighbor_idx].is_split())
                touching_triangles.emplace_back(neighbor_idx);

        return touching_triangles;
    };

    auto calc_fragment_area = [](const TrianglePatch& patch, float max_limit_area, int stride) {
        double total_area = 0.f;
        const std::vector<int>& ti = patch.triangle_indices;
        /*for (int i = 0; i < ti.size() / 3; i++) {
            total_area += std::abs((m_vertices[ti[i]].v - m_vertices[ti[i + 1]].v)
                .cross(m_vertices[ti[i]].v - m_vertices[ti[i + 2]].v).norm()) / 2;
            if (total_area >= max_limit_area)
                break;
        }*/
        const std::vector<float>& vertices = patch.patch_vertices;
        for (int i = 0; i < ti.size(); i+=3) {
            stl_vertex v0(vertices[ti[i] * stride], vertices[ti[i] * stride + 1], vertices[ti[i] * stride + 2]);
            stl_vertex v1(vertices[ti[i + 1] * stride], vertices[ti[i + 1] * stride + 1], vertices[ti[i + 1] * stride + 2]);
            stl_vertex v2(vertices[ti[i + 2] * stride], vertices[ti[i + 2] * stride + 1], vertices[ti[i + 2] * stride + 2]);
            total_area += std::abs((v0 - v1).cross(v0 - v2).norm()) / 2;
            if (total_area >= max_limit_area)
                break;
        }

        return total_area;
    };

    int start_facet_idx = 0;
    while (1) {
        for (; start_facet_idx < visited.size(); start_facet_idx++) {
            if (!visited[start_facet_idx] && m_triangles[start_facet_idx].valid() && !m_triangles[start_facet_idx].is_split())
                break;
        }

        if (start_facet_idx >= m_triangles.size())
            break;

        EnforcerBlockerType start_facet_state = m_triangles[start_facet_idx].get_state();
        TrianglePatch patch;
        std::queue<int> facet_queue;
        facet_queue.push(start_facet_idx);
        while (!facet_queue.empty()) {
            int current_facet = facet_queue.front();
            facet_queue.pop();
            assert(!m_triangles[current_facet].is_split());

            if (!visited[current_facet]) {
                Triangle& triangle = m_triangles[current_facet];
                for (int i = 0; i < 3; ++i) {
                    int j = triangle.verts_idxs[i];
                    int index = using_wireframe?int(patch.patch_vertices.size()/6) : int(patch.patch_vertices.size()/3);
                    patch.patch_vertices.emplace_back(m_vertices[j].v(0));
                    patch.patch_vertices.emplace_back(m_vertices[j].v(1));
                    patch.patch_vertices.emplace_back(m_vertices[j].v(2));
                    if (using_wireframe) {
                        if (i == 0) {
                            patch.patch_vertices.emplace_back(1.0);
                            patch.patch_vertices.emplace_back(0.0);
                            patch.patch_vertices.emplace_back(0.0);
                        }
                        else if (i == 1) {
                            patch.patch_vertices.emplace_back(0.0);
                            patch.patch_vertices.emplace_back(1.0);
                            patch.patch_vertices.emplace_back(0.0);
                        }
                        else {
                            patch.patch_vertices.emplace_back(0.0);
                            patch.patch_vertices.emplace_back(0.0);
                            patch.patch_vertices.emplace_back(1.0);
                        }
                    }
                    patch.triangle_indices.emplace_back( index);
                }
                //patch.triangle_indices.insert(patch.triangle_indices.end(), triangle.verts_idxs.begin(), triangle.verts_idxs.end());
                patch.facet_indices.push_back(current_facet);

                std::vector<int> touching_triangles = get_all_touching_triangles(current_facet, neighbors[current_facet], neighbors_propagated[current_facet]);
                for (const int tr_idx : touching_triangles) {
                    if (tr_idx < 0)
                        continue;

                    if (m_triangles[tr_idx].get_state() != start_facet_state) {
                        patch.neighbor_types.insert(m_triangles[tr_idx].get_state());
                        continue;
                    }

                    // should check visited state after color for neight types
                    if (visited[tr_idx])
                        continue;

                    assert(!m_triangles[tr_idx].is_split());
                    facet_queue.push(tr_idx);
                }
            }

            visited[current_facet] = true;
        }

        patch.area = calc_fragment_area(patch, GapAreaMax, using_wireframe?6:3);
        patch.type = start_facet_state;
        m_triangle_patches.emplace_back(std::move(patch));
     }
}

void TriangleSelectorPatch::set_filter_state(bool is_filter_state)
{
    if (!m_filter_state && is_filter_state) {
        m_filter_state = is_filter_state;
        this->release_geometry();
        update_render_data();
    }

    m_filter_state = is_filter_state;
}

void TriangleSelectorPatch::update_render_data()
{
    //BOOST_LOG_TRIVIAL(info) << __FUNCTION__ << boost::format(", m_paint_changed=%1%, m_triangle_patches.size %2%")%m_paint_changed%m_triangle_patches.size();
    if (m_paint_changed || (m_triangle_patches.size() == 0)) {
        this->release_geometry();

        /*m_patch_vertices.reserve(m_vertices.size() * 3);
        for (const Vertex& vr : m_vertices) {
            m_patch_vertices.emplace_back(vr.v.x());
            m_patch_vertices.emplace_back(vr.v.y());
            m_patch_vertices.emplace_back(vr.v.z());
        }
        this->finalize_vertices();*/

        if (m_filter_state)
            update_triangles_per_patch();
        else
            update_triangles_per_type();
        this->finalize_triangle_indices();

        m_paint_changed = false;
    }

    //BOOST_LOG_TRIVIAL(info) << __FUNCTION__ << boost::format(", before paint_contour");
    update_paint_contour();
    //BOOST_LOG_TRIVIAL(info) << __FUNCTION__ << boost::format(", exit");
}

void TriangleSelectorPatch::render(int triangle_indices_idx, bool show_wireframe)
{
    assert(triangle_indices_idx < this->m_triangle_indices_VBO_ids.size());
    assert(this->m_triangle_patches.size() == this->m_triangle_indices_VBO_ids.size());
#if !SLIC3R_OPENGL_ES
    if (OpenGLManager::get_gl_info().is_core_profile()) {
#endif // !SLIC3R_OPENGL_ES
        assert(this->m_vertices_VAO_id != 0);
#if !SLIC3R_OPENGL_ES
    }
#endif // !SLIC3R_OPENGL_ES
    //assert(this->m_vertices_VBO_id != 0);
    assert(this->m_triangle_patches.size() == this->m_vertices_VBO_ids.size());
    assert(this->m_vertices_VBO_ids[triangle_indices_idx] != 0);
    assert(this->m_triangle_indices_VBO_ids[triangle_indices_idx] != 0);

    GLShaderProgram *shader = wxGetApp().get_current_shader();
    if (shader == nullptr)
        return;

#if !SLIC3R_OPENGL_ES
    if (OpenGLManager::get_gl_info().is_core_profile()) {
#endif // !SLIC3R_OPENGL_ES
        glsafe(::glBindVertexArray(this->m_vertices_VAO_id));
#if !SLIC3R_OPENGL_ES
    }
#endif // !SLIC3R_OPENGL_ES
    // the following binding is needed to set the vertex attributes
    glsafe(::glBindBuffer(GL_ARRAY_BUFFER, this->m_vertices_VBO_ids[triangle_indices_idx]));
    const GLint position_id = shader->get_attrib_location("v_position");
    if (position_id != -1) {
        if (show_wireframe) {
            glsafe(::glVertexAttribPointer((GLint) position_id, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (const void *) 0));
        } else {
            glsafe(::glVertexAttribPointer((GLint) position_id, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr));
        }
        glsafe(::glEnableVertexAttribArray((GLint)position_id));
    }
    GLint barycentric_id = -1;
    // Orca: This is required even if wireframe is not displayed, otherwise on AMD Vega GPUs the painter gizmo won't render properly
    /*if (show_wireframe)*/ {
        barycentric_id = shader->get_attrib_location("v_barycentric");
        if (barycentric_id != -1) {
            glsafe(::glVertexAttribPointer((GLint) barycentric_id, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (const void *) (3 * sizeof(float))));
            glsafe(::glEnableVertexAttribArray((GLint) barycentric_id));
        }
    }

    // Render using the Vertex Buffer Objects.
    if (this->m_triangle_indices_sizes[triangle_indices_idx] > 0) {
        glsafe(::glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, this->m_triangle_indices_VBO_ids[triangle_indices_idx]));
        glsafe(::glDrawElements(GL_TRIANGLES, GLsizei(this->m_triangle_indices_sizes[triangle_indices_idx]), GL_UNSIGNED_INT, nullptr));
        glsafe(glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0));
        //BOOST_LOG_TRIVIAL(info) << __FUNCTION__ << boost::format(", Line %1%: triangle_indices_idx %2%, bind indices vbo, buffer id %3%")%__LINE__%triangle_indices_idx%this->m_triangle_indices_VBO_ids[triangle_indices_idx];
    }

    if (position_id != -1)
        glsafe(::glDisableVertexAttribArray(position_id));
    if (barycentric_id != -1)
        glsafe(::glDisableVertexAttribArray(barycentric_id));

    glsafe(::glBindBuffer(GL_ARRAY_BUFFER, 0));
}

void TriangleSelectorPatch::release_geometry()
{
    /*if (m_vertices_VBO_id) {
        glsafe(::glDeleteBuffers(1, &m_vertices_VBO_id));
        m_vertices_VBO_id = 0;
    }*/
#if !SLIC3R_OPENGL_ES
    if (OpenGLManager::get_gl_info().is_core_profile()) {
#endif // !SLIC3R_OPENGL_ES
        if (this->m_vertices_VAO_id > 0) {
            glsafe(::glDeleteVertexArrays(1, &this->m_vertices_VAO_id));
            this->m_vertices_VAO_id = 0;
        }
#if !SLIC3R_OPENGL_ES
    }
#endif // !SLIC3R_OPENGL_ES
    for (auto& vertice_VBO_id : m_vertices_VBO_ids) {
        glsafe(::glDeleteBuffers(1, &vertice_VBO_id));
        vertice_VBO_id = 0;
    }
    for (auto& triangle_indices_VBO_id : m_triangle_indices_VBO_ids) {
        glsafe(::glDeleteBuffers(1, &triangle_indices_VBO_id));
        triangle_indices_VBO_id = 0;
    }
    this->clear();

    BOOST_LOG_TRIVIAL(info) << __FUNCTION__ << boost::format(", Line %1%: released geometry")%__LINE__;
}

void TriangleSelectorPatch::finalize_vertices()
{
    /*assert(m_vertices_VBO_id == 0);
    if (!this->m_patch_vertices.empty()) {
        glsafe(::glGenBuffers(1, &this->m_vertices_VBO_id));
        glsafe(::glBindBuffer(GL_ARRAY_BUFFER, this->m_vertices_VBO_id));
        glsafe(::glBufferData(GL_ARRAY_BUFFER, this->m_patch_vertices.size() * sizeof(float), this->m_patch_vertices.data(), GL_STATIC_DRAW));
        glsafe(::glBindBuffer(GL_ARRAY_BUFFER, 0));
        this->m_patch_vertices.clear();
    }*/
}

void TriangleSelectorPatch::finalize_triangle_indices()
{
#if !SLIC3R_OPENGL_ES
    if (OpenGLManager::get_gl_info().is_core_profile()) {
#endif // !SLIC3R_OPENGL_ES
        assert(this->m_vertices_VAO_id == 0);
#if !SLIC3R_OPENGL_ES
    }
#endif // !SLIC3R_OPENGL_ES
    m_vertices_VBO_ids.resize(m_triangle_patches.size());
    m_triangle_indices_VBO_ids.resize(m_triangle_patches.size());
    m_triangle_indices_sizes.resize(m_triangle_patches.size());
    assert(std::all_of(m_triangle_indices_VBO_ids.cbegin(), m_triangle_indices_VBO_ids.cend(), [](const auto& ti_VBO_id) { return ti_VBO_id == 0; }));

    for (size_t buffer_idx = 0; buffer_idx < m_triangle_patches.size(); ++buffer_idx) {
        std::vector<float>& patch_vertices = m_triangle_patches[buffer_idx].patch_vertices;
        if (!patch_vertices.empty()) {
            glsafe(::glGenBuffers(1, &m_vertices_VBO_ids[buffer_idx]));
            glsafe(::glBindBuffer(GL_ARRAY_BUFFER, m_vertices_VBO_ids[buffer_idx]));
            glsafe(::glBufferData(GL_ARRAY_BUFFER, patch_vertices.size() * sizeof(float), patch_vertices.data(), GL_STATIC_DRAW));
            glsafe(::glBindBuffer(GL_ARRAY_BUFFER, 0));
            //BOOST_LOG_TRIVIAL(info) << __FUNCTION__ << boost::format(", Line %1%: buffer_idx %2%, vertices size %3%, buffer id %4%")%__LINE__%buffer_idx%patch_vertices.size()%m_vertices_VBO_ids[buffer_idx];
            patch_vertices.clear();
        }

        std::vector<int>& triangle_indices = m_triangle_patches[buffer_idx].triangle_indices;
        m_triangle_indices_sizes[buffer_idx] = triangle_indices.size();
        if (!triangle_indices.empty()) {
            glsafe(::glGenBuffers(1, &m_triangle_indices_VBO_ids[buffer_idx]));
            glsafe(::glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_triangle_indices_VBO_ids[buffer_idx]));
            glsafe(::glBufferData(GL_ELEMENT_ARRAY_BUFFER, triangle_indices.size() * sizeof(int), triangle_indices.data(), GL_STATIC_DRAW));
            glsafe(::glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0));
            //BOOST_LOG_TRIVIAL(info) << __FUNCTION__ << boost::format(", Line %1%: buffer_idx %2%, vertices size %3%, buffer id %4%")%__LINE__%buffer_idx%triangle_indices.size()%m_triangle_indices_VBO_ids[buffer_idx];
            triangle_indices.clear();
        }
    }

#if !SLIC3R_OPENGL_ES
    if (OpenGLManager::get_gl_info().is_core_profile()) {
#endif // !SLIC3R_OPENGL_ES
        glsafe(::glGenVertexArrays(1, &this->m_vertices_VAO_id));
        glsafe(::glBindVertexArray(this->m_vertices_VAO_id));
#if !SLIC3R_OPENGL_ES
    }
#endif // !SLIC3R_OPENGL_ES
}

#ifdef PRUSASLICER_TRIANGLE_SELECTOR_DEBUG
void TriangleSelectorGUI::render_debug(ImGuiWrapper* imgui)
{
    imgui->begin(std::string("TriangleSelector dialog (DEV ONLY)"),
                 ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse);
    static float edge_limit = 1.f;
    imgui->text("Edge limit (mm): ");
    imgui->slider_float("", &edge_limit, 0.1f, 8.f);
    set_edge_limit(edge_limit);
    imgui->checkbox("Show split triangles: ", m_show_triangles);
    imgui->checkbox("Show invalid triangles: ", m_show_invalid);

    int valid_triangles = m_triangles.size() - m_invalid_triangles;
    imgui->text("Valid triangles: " + std::to_string(valid_triangles) +
                  "/" + std::to_string(m_triangles.size()));
    imgui->text("Vertices: " + std::to_string(m_vertices.size()));
    if (imgui->button("Force garbage collection"))
        garbage_collect();

    if (imgui->button("Serialize - deserialize")) {
        auto map = serialize();
        deserialize(map);
    }

    imgui->end();

    if (! m_show_triangles)
        return;

    enum vtype {
        ORIGINAL = 0,
        SPLIT,
        INVALID
    };

    for (auto& va : m_varrays)
        va.reset();

    std::array<int, 3> cnts;

    ::glScalef(1.01f, 1.01f, 1.01f);

    std::array<GLModel::Geometry, 3> varrays_data;
    for (auto& data : varrays_data)
        data.format = { GLModel::Geometry::EPrimitiveType::Triangles, GLModel::Geometry::EVertexLayout::P3N3, GLModel::Geometry::EIndexType::UINT };

    for (int tr_id=0; tr_id<int(m_triangles.size()); ++tr_id) {
        const Triangle& tr = m_triangles[tr_id];
        GLModel::Geometry* va = nullptr;
        int* cnt = nullptr;
        if (tr_id < m_orig_size_indices) {
            va = &varrays_data[ORIGINAL];
            cnt = &cnts[ORIGINAL];
        }
        else if (tr.valid()) {
            va = &varrays_data[SPLIT];
            cnt = &cnts[SPLIT];
        }
        else {
            if (! m_show_invalid)
                continue;
            va = &varrays_data[INVALID];
            cnt = &cnts[INVALID];
        }

        for (int i = 0; i < 3; ++i) {
            va->add_vertex(m_vertices[tr.verts_idxs[i]].v, Vec3f(0.0f, 0.0f, 1.0f));
        }
        va->add_uint_triangle((unsigned int)*cnt, (unsigned int)*cnt + 1, (unsigned int)*cnt + 2);
        *cnt += 3;
    }

    for (int i = 0; i < 3; ++i) {
        if (!varrays_data[i].is_empty())
            m_varrays[i].init_from(std::move(varrays_data[i]));
    }

    GLShaderProgram* curr_shader = wxGetApp().get_current_shader();
    if (curr_shader != nullptr)
        curr_shader->stop_using();

    GLShaderProgram* shader = wxGetApp().get_shader("flat");
    if (shader != nullptr) {
        shader->start_using();

        const Camera& camera = wxGetApp().plater()->get_camera();
        shader->set_uniform("view_model_matrix", camera.get_view_matrix());
        shader->set_uniform("projection_matrix", camera.get_projection_matrix());

    ::glPolygonMode( GL_FRONT_AND_BACK, GL_LINE );
    for (vtype i : {ORIGINAL, SPLIT, INVALID}) {
        GLModel& va = m_varrays[i];
        switch (i) {
        case ORIGINAL: va.set_color({ 0.0f, 0.0f, 1.0f, 1.0f }); break;
        case SPLIT:    va.set_color({ 1.0f, 0.0f, 0.0f, 1.0f }); break;
        case INVALID:  va.set_color({ 1.0f, 1.0f, 0.0f, 1.0f }); break;
        }
        va.render();
    }
    ::glPolygonMode( GL_FRONT_AND_BACK, GL_FILL );

        shader->stop_using();
    }

    if (curr_shader != nullptr)
        curr_shader->start_using();
}
#endif // PRUSASLICER_TRIANGLE_SELECTOR_DEBUG

void TriangleSelectorGUI::update_paint_contour()
{
    m_paint_contour.reset();

    GLModel::Geometry init_data;
    const std::vector<Vec2i32> contour_edges = this->get_seed_fill_contour();
    init_data.format = { GLModel::Geometry::EPrimitiveType::Lines, GLModel::Geometry::EVertexLayout::P3 };
    init_data.reserve_vertices(2 * contour_edges.size());
    init_data.reserve_indices(2 * contour_edges.size());
    init_data.color = ColorRGBA::WHITE();
    // vertices + indices
    unsigned int vertices_count = 0;
    for (const Vec2i32& edge : contour_edges) {
        init_data.add_vertex(m_vertices[edge(0)].v);
        init_data.add_vertex(m_vertices[edge(1)].v);
        vertices_count += 2;
        init_data.add_line(vertices_count - 2, vertices_count - 1);
    }

    if (!init_data.is_empty())
        m_paint_contour.init_from(std::move(init_data));
}

void TriangleSelectorGUI::render_paint_contour(const Transform3d& matrix)
{
    auto* curr_shader = wxGetApp().get_current_shader();
    if (curr_shader != nullptr)
        curr_shader->stop_using();

    auto* contour_shader = wxGetApp().get_shader("mm_contour");
    if (contour_shader != nullptr) {
        contour_shader->start_using();

        contour_shader->set_uniform("offset", OpenGLManager::get_gl_info().is_mesa() ? 0.0005 : 0.00001);
        const Camera& camera = wxGetApp().plater()->get_camera();
        contour_shader->set_uniform("view_model_matrix", camera.get_view_matrix() * matrix);
        contour_shader->set_uniform("projection_matrix", camera.get_projection_matrix());

        m_paint_contour.render();

        contour_shader->stop_using();
    }

    if (curr_shader != nullptr)
        curr_shader->start_using();
}

} // namespace Slic3r::GUI
