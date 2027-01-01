#include "GUI_App.hpp"
#include "OrcaPlusTheme.hpp"
#include "Plater.hpp"
#include "Selection.hpp"
#include "libslic3r/PresetBundle.hpp"
#include "libslic3r/Print.hpp"
#include "libslic3r/Layer.hpp"
#include "libslic3r/PlusTurn.hpp"
#include "libslic3r/PlusBlob.hpp"
#include <wx/frame.h>
#include <wx/dcbuffer.h>
#include <wx/weakref.h>
#include <wx/timer.h>
#include <future>
#include <sstream>
namespace Slic3r::GUI {
namespace {
struct WallData {
    std::vector<std::vector<Vec3f>> paths;
    std::vector<std::pair<Vec3f,float>> flow;
    Vec3f lo=Vec3f::Constant(1e9f),hi=Vec3f::Constant(-1e9f);
    size_t vertices=0;
    wxString status;
};
#include "PlusOpenStudy.ipp"
class LiveWallFrame final:public wxFrame {
    wxTimer timer{this};
    std::future<WallData> job;
    std::shared_ptr<Print> work;
    WallData data;
    wxString status;
    std::string requested,started;
    int delay=0,button=0;
    double yaw=-.6,pitch=.38,zoom=1;
    wxPoint last,pan;
    Study study;
    WallData preview;
    struct Param {const char* title;double* value;double lo,hi,step;};
    std::vector<Param> params(){
        auto& p=study;
        std::vector<Param> out;
        if(p.mode==1)out={{"Column spacing",&p.spacing,2,30,.1},{"Column height",&p.height,.4,6,.1},{"Column lean",&p.angle,-20,20,.5},{"Column lift",&p.lift,0,2,.05},{"Dip %",&p.dip,0,100,1},{"Twist / mm",&p.twist,-5,5,.1}};
        if(p.mode==2)out={{"Mesh spacing",&p.spacing,2,12,.1},{"Mesh height",&p.height,.4,4,.1},{"Corner round %",&p.shape,0,100,1},{"Dip %",&p.dip,0,150,1},{"Foot shift",&p.foot,0,3,.1}};
        if(p.mode==3)out={{"Wave shape %",&p.shape,0,100,1},{"Twist / mm",&p.twist,-5,5,.1},{"Dip %",&p.dip,0,100,1},{"Foot shift",&p.foot,0,3,.1}};
        if(p.mode){
            out.push_back({"Overhang adapt %",&p.adapt,0,100,1});
            out.push_back({"Fade in %",&p.in,0,50,1});out.push_back({"Fade out %",&p.out,0,50,1});
            out.push_back({"Cap bottom %",&p.bottom,0,45,1});out.push_back({"Cap top %",&p.top,0,45,1});
        }
        return out;
    }
    int edit=-1;
    int side()const{return GetClientSize().x-FromDIP(214);}
    bool adjust(wxPoint pos,bool begin){
        int x=ToDIP(pos.x-side()),y=ToDIP(pos.y);
        if(begin && (x<0 || !study.mode))return false;
        int offset=study.mode==3?122:50;
        if(begin)edit=y>=offset?(y-offset)/32:study.mode==3 && y>=42?-2:-1;
        double f=std::clamp((x-10.)/192.,0.,1.);
        if(edit==-2){
            study.spacing=std::round(10*(2+16*f))*.1;
            study.height=std::round(10*std::clamp((110.-y)/20.,.2,3.))*.1;
        }else{
            auto rows=params();
            if(edit<0 || edit>=int(rows.size())){edit=-1;return true;}
            auto& field=rows[edit];
            *field.value=std::clamp(std::round((field.lo+f*(field.hi-field.lo))/field.step)*field.step,field.lo,field.hi);
        }
        study.render(data,preview);Refresh(false);return true;
    }
    void controls(wxDC& dc){
        if(!study.mode)return;
        auto d=[&](int n){return FromDIP(n);};
        const int x=side(),w=d(214);
        dc.SetPen(*wxTRANSPARENT_PEN);dc.SetBrush(wxBrush(wxColour("#303034")));
        dc.DrawRoundedRectangle(x,d(4),w-d(4),GetClientSize().y-d(8),d(6));
        dc.SetTextForeground(wxColour("#FFAE78"));
        dc.DrawText(study.mode==1?"COLUMNS *":study.mode==2?"MESH *":"LACE *",x+d(10),d(10));
        dc.SetTextForeground(*wxWHITE);
        int y=50;
        if(study.mode==3){
            dc.DrawText(wxString::Format("Wave   %.1f x %.1f mm",study.spacing,study.height),x+d(10),d(31));
            int cx=10+int(192*(study.spacing-2.)/16.);
            dc.SetPen(wxPen(wxColour("#FFAE78")));
            int last=110;
            for(int j=10;j<=202;j++){
                double u=double(j-cx)/std::max(1,j>cx?202-cx:cx-10);
                int h=110-int(study.height*20*(.5+.5*std::cos(u*3.141592653589793)));
                if(j>10)dc.DrawLine(x+d(j-1),d(last),x+d(j),d(h));last=h;
            }
            dc.SetBrush(wxBrush(wxColour("#FFAE78")));dc.DrawCircle(x+d(cx),d(110-int(study.height*20)),d(4));
            y=122;
        }
        for(const auto& field:params()){
            dc.DrawText(wxString::FromUTF8(field.title),x+d(10),d(y));
            auto v=wxString::Format("%.2f",*field.value);
            dc.DrawText(v,x+d(200)-dc.GetTextExtent(v).x,d(y));
            int pos=int(192*(*field.value-field.lo)/(field.hi-field.lo));
            dc.SetPen(wxPen(wxColour("#66666E"),d(2)));dc.DrawLine(x+d(10),d(y+23),x+d(202),d(y+23));
            dc.SetPen(wxPen(wxColour("#FFAE78"),d(2)));dc.DrawLine(x+d(10),d(y+23),x+d(10+pos),d(y+23));
            dc.SetBrush(wxBrush(wxColour("#FFAE78")));dc.DrawCircle(x+d(10+pos),d(y+23),d(3));y+=32;
        }
        dc.SetTextForeground(wxColour("#FFAE78"));dc.DrawText("Geometry preview only",x+d(10),d(y+3));
    }
    void reset(){yaw=-.6;pitch=.38;zoom=1;pan={0,0};Refresh(false);}
    static WallData generate(std::shared_ptr<Print> print,std::shared_ptr<Model> copy,DynamicPrintConfig cfg){
        WallData result;
        try{
            print->set_status_silent();
            cfg.set_key_value("slicing_pipeline_plugin",new ConfigOptionStrings());
            print->apply(*copy,std::move(cfg));
            if(print->objects().empty()){result.status="No printable model on this plate.";return result;}
            print->process();
            for(auto* obj:print->objects()){
                for(size_t i=0;i<obj->layer_count();++i){
                    if(print->canceled())return {};
                    const auto* layer=obj->get_layer(int(i));
                    const auto turn=plus_spiral_turn(*print,i,obj->layer_count());
                    for(auto* region:layer->regions()){
                        const auto& c=region->region().config();
                        const int blob=c.fuzzy_skin_ripples_per_layer.value;
                        const bool showFlow=i>0 && blob>=18 && blob<=20 &&
                            int(c.fuzzy_skin_noise_type.value)==int(NoiseType::Ripple)+1 &&
                            c.fuzzy_skin.value!=FuzzySkinType::Disabled_fuzzy && c.fuzzy_skin.value!=FuzzySkinType::None &&
                            !obj->model_object()->is_fuzzy_skin_painted() &&
                            (!copy->model_info || !copy->model_info->metadata_items.count("OrcaPlusMaskActive"));
                        auto flat=region->perimeters.flatten();
                        for(auto* entity:flat.entities){
                            if(!is_external_perimeter(entity->role()) && entity->role()!=erOverhangPerimeter)continue;
                            for(auto& line:entity->as_polylines()){
                                if(line.points.size()<2)continue;
                                if(result.vertices+line.points.size()>4000000)throw std::runtime_error("Preview too large. Select a smaller object.");
                                auto& dst=result.paths.emplace_back();dst.reserve(line.points.size());
                                const double perimeter=unscale_(line.length());
                                const bool wave=turn.kind>=0 && i>size_t(region->region().config().bottom_shell_layers.value) && i+1<obj->layer_count() && perimeter>0;
                                double along=0;
                                Vec2d prev=line.points.front().cast<double>();
                                for(auto& p:line.points){
                                    Vec2d end=p.cast<double>();
                                    const double len=unscale_((end-prev).norm());
                                    int n=(wave||showFlow)?std::clamp(int(std::ceil(len/(showFlow?.18:.3))),1,4096):1;
                                    if(result.vertices+dst.size()+n>4000000)throw std::runtime_error("Preview too large.");
                                    for(int k=1;k<=n;k++){
                                        const double f=double(k)/n;
                                        const Vec2d xy=prev+(end-prev)*f;
                                        const double t=wave?(along+len*f)/perimeter:1.;
                                        const double height=layer->print_z+(t-1.)*layer->height+(wave?turn.dz(t,perimeter,layer->height):0.);
                                        Vec3f v(float(unscale_(xy.x())),float(unscale_(xy.y())),float(height));
                                        if(showFlow && len>0 && entity->role()==erExternalPerimeter){
                                            const double amount=PlusBlob::pulse(blob,along+len*(f-.5/n),int(layer->id()),
                                                c.fuzzy_skin_scale.value,c.fuzzy_skin_point_distance.value,.6*std::clamp(c.fuzzy_skin_persistence.value,.25,1.),
                                                c.fuzzy_skin_layers_between_ripple_offset.value,(c.fuzzy_skin_ripple_offset.value-50.)*.01);
                                            if(amount>.02)result.flow.emplace_back(v,float(amount));
                                        }
                                        result.lo=result.lo.cwiseMin(v);result.hi=result.hi.cwiseMax(v);dst.push_back(v);
                                    }
                                    along+=len;prev=end;
                                }
                                result.vertices+=dst.size();
                            }
                        }
                    }
                }
            }
            if(!result.vertices)result.status="No outer walls generated.";
        }catch(const std::exception& e){result=WallData{};result.status=wxString::FromUTF8(e.what());}
        catch(...){result=WallData{};result.status="Could not calculate walls.";}
        return result;
    }
    void poll(){
        if(job.valid() && job.wait_for(std::chrono::milliseconds(0))==std::future_status::ready){
            auto next=job.get();work.reset();
            if(started==requested){data=std::move(next);study.render(data,preview);status=data.status;Refresh(false);}
        }
        auto* pl=wxGetApp().plater();auto* bundle=wxGetApp().preset_bundle;
        if(!pl || !bundle || IsIconized())return;
        auto& m=pl->model();
        int oi=pl->get_selection().get_object_idx();
        if(size_t(oi)>=m.objects.size() && m.objects.size()==1)oi=0;
        if(size_t(oi)>=m.objects.size()){
            if(requested!="none"){requested="none";data=WallData{};preview={};status="Select one object in Prepare.";Refresh(false);}
            return;
        }
        auto* o=m.objects[oi];
        int ii=pl->get_selection().get_instance_idx();
        if(size_t(ii)>=o->instances.size())ii=0;
        if(o->instances.empty())return;
        std::ostringstream key;
        key<<o->id().id<<'/'<<ii<<'/'<<static_cast<const ModelConfig&>(o->config).timestamp()<<'/'<<m.model_info.get()<<'/'<<o->instances[ii]->get_transformation().get_matrix().matrix();
        for(auto* v:o->volumes)key<<'/'<<v->id().id<<'/'<<static_cast<const ModelConfig&>(v->config).timestamp()<<'/'<<v->fuzzy_skin_facets.timestamp()<<'/'<<v->painted_modifier_facets.timestamp()<<'/'<<v->get_matrix().matrix();
        auto& config=bundle->prints.get_edited_preset().config;
        for(auto k:{"layer_height","initial_layer_print_height","wall_generator","wall_loops","spiral_mode","fuzzy_skin","fuzzy_skin_first_layer","fuzzy_skin_noise_type","fuzzy_skin_scale","fuzzy_skin_octaves","fuzzy_skin_persistence","fuzzy_skin_point_distance","fuzzy_skin_thickness","fuzzy_skin_ripples_per_layer","fuzzy_skin_ripple_offset","fuzzy_skin_layers_between_ripple_offset","outer_wall_line_width","line_width","sparse_infill_density"})
            if(config.has(k))key<<'/'<<config.option(k)->serialize();
        key<<'/'<<bundle->printers.get_edited_preset().config.option("nozzle_diameter")->serialize();
        if(key.str()!=requested){
            requested=key.str();delay=2;
            if(work)work->cancel();
            status="Calculating walls...";Refresh(false);return;
        }
        if(job.valid() || started==requested || --delay>0)return;
        started=requested;
        auto copy=std::make_shared<Model>(m);
        for(size_t k=0;k<copy->objects.size();++k)if(int(k)!=oi)copy->objects[k]->printable=false;
        auto& instances=copy->objects[oi]->instances;
        for(size_t k=0;k<instances.size();++k)if(int(k)!=ii)instances[k]->printable=false;
        work=std::make_shared<Print>();
        work->set_plate_origin(pl->fff_print().get_plate_origin());
        work->set_plate_index(pl->fff_print().get_plate_index());
        job=std::async(std::launch::async,generate,work,copy,bundle->full_config(false));
    }
    void draw(wxPaintEvent&){
        wxAutoBufferedPaintDC dc(this);
        dc.SetBackground(wxBrush(PlusTheme::color(PlusTheme::LiveBackground)));dc.Clear();
        auto sz=GetClientSize();
        if(study.mode)sz.x=side();
        auto& current=study.mode?preview:data;
        if(current.vertices){
            const Vec3f mid=(current.hi+current.lo)*.5f;
            const double scale=zoom*.88*std::min(sz.x,sz.y)/std::max(.01f,(current.hi-current.lo).norm());
            const double c=cos(yaw),s=sin(yaw),a=cos(pitch),b=sin(pitch);
            const size_t stride=button?1+current.vertices/95000:1;
            dc.SetPen(wxPen(PlusTheme::color(PlusTheme::LivePath),1));
            wxDCClipper clip(dc,0,FromDIP(30),sz.x,std::max(1,sz.y-FromDIP(60)));
            std::vector<wxPoint> pts;
            for(size_t k=0;k<current.paths.size();k+=stride){
                pts.clear();
                for(auto& p:current.paths[k]){
                    auto v=p-mid;
                    wxPoint q(sz.x/2+pan.x+int(scale*(c*v.x()-s*v.y())),sz.y/2+pan.y-int(scale*(a*v.z()+b*(s*v.x()+c*v.y()))));
                    if(pts.empty() || q!=pts.back())pts.push_back(q);
                }
                if(pts.size()>1)dc.DrawLines(int(pts.size()),pts.data());
            }
            if(!current.flow.empty()){
                dc.SetPen(*wxTRANSPARENT_PEN);
                dc.SetBrush(wxBrush(PlusTheme::color(PlusTheme::LiveBlobs)));
                for(size_t j=0;j<current.flow.size();j+=stride){
                    const auto& pulse=current.flow[j];
                    const auto v=pulse.first-mid;
                    dc.DrawCircle(sz.x/2+pan.x+int(scale*(c*v.x()-s*v.y())),
                        sz.y/2+pan.y-int(scale*(a*v.z()+b*(s*v.x()+c*v.y()))),
                        std::clamp(int(scale*.34*pulse.second),1,12));
                }
            }
        }
        dc.SetTextForeground(wxColour("#FFAD78"));
        dc.DrawText(status.empty()?(study.mode?"STUDY   /   No G-code export":!current.flow.empty()?"LIVE SLICE   /   Pink = extra flow":"LIVE SLICE   /   Outer walls"):status,FromDIP(12),FromDIP(7));
        dc.SetTextForeground(wxColour("#D0CFD4"));
        dc.DrawText("Left drag  Rotate     Right / middle  Pan     Wheel  Zoom     Double-click  Fit     R  Refresh",FromDIP(12),sz.y-FromDIP(25));
        controls(dc);
    }
public:
    LiveWallFrame(wxWindow* owner,int mode=0):wxFrame(owner,wxID_ANY,mode==1?"Orca PLUS  /  Columns":mode==2?"Orca PLUS  /  Mesh":mode==3?"Orca PLUS  /  Lace":"Orca PLUS  /  Live Slice 3D",wxDefaultPosition,owner->FromDIP(wxSize(740,610)),wxDEFAULT_FRAME_STYLE|wxFRAME_FLOAT_ON_PARENT){
        study.defaults(mode);
        SetBackgroundStyle(wxBG_STYLE_PAINT);SetMinSize(FromDIP(mode?wxSize(640,530):wxSize(470,340)));CentreOnParent();
        Bind(wxEVT_PAINT,&LiveWallFrame::draw,this);
        Bind(wxEVT_TIMER,[this](wxTimerEvent&){try{poll();}catch(...){status="Cannot prepare this model.";Refresh(false);}},timer.GetId());
        auto down=[this](wxMouseEvent& e){last=e.GetPosition();button=e.LeftDown()?(adjust(last,true)?3:1):2;if(!HasCapture())CaptureMouse();};
        auto up=[this](wxMouseEvent&){button=0;if(HasCapture())ReleaseMouse();Refresh(false);};
        Bind(wxEVT_LEFT_DOWN,down);Bind(wxEVT_RIGHT_DOWN,down);Bind(wxEVT_MIDDLE_DOWN,down);
        Bind(wxEVT_LEFT_UP,up);Bind(wxEVT_RIGHT_UP,up);Bind(wxEVT_MIDDLE_UP,up);
        Bind(wxEVT_MOUSE_CAPTURE_LOST,[this](wxMouseCaptureLostEvent&){button=0;Refresh(false);});
        Bind(wxEVT_MOTION,[this](wxMouseEvent& e){
            if(!button)return;if(button==3){adjust(e.GetPosition(),false);return;}auto delta=e.GetPosition()-last;last=e.GetPosition();
            if(button==1){yaw+=delta.x*.009;pitch-=delta.y*.009;}else pan+=delta;
            Refresh(false);
        });
        Bind(wxEVT_MOUSEWHEEL,[this](wxMouseEvent& e){
            double old=zoom;zoom=std::clamp(zoom*std::pow(1.15,double(e.GetWheelRotation())/std::max(1,e.GetWheelDelta())),.1,100.);
            const auto sz=GetClientSize();auto rel=e.GetPosition()-wxPoint(sz.x/2,sz.y/2)-pan;
            pan+=wxPoint(int(rel.x*(1-zoom/old)),int(rel.y*(1-zoom/old)));Refresh(false);
        });
        Bind(wxEVT_LEFT_DCLICK,[this](wxMouseEvent&){reset();});
        Bind(wxEVT_CHAR_HOOK,[this](wxKeyEvent& e){if(e.GetKeyCode()=='R')requested.clear();else if(e.GetKeyCode()==WXK_ESCAPE)Close();else e.Skip();});
        Bind(wxEVT_SIZE,[this](wxSizeEvent& e){Refresh(false);e.Skip();});
        timer.Start(180);
    }
    ~LiveWallFrame() override{timer.Stop();if(work)work->cancel();if(job.valid())job.wait();}
};
}
void plusStudyPreview(int mode){
    auto* frame=new LiveWallFrame(wxGetApp().GetTopWindow(),mode);
    frame->Show();
}
void plusLiveWallPreview(){
    static wxWeakRef<LiveWallFrame> popup;
    if(!popup || popup->IsBeingDeleted())popup=new LiveWallFrame(wxGetApp().GetTopWindow());
    popup->Show();popup->Iconize(false);popup->Raise();
}
}
