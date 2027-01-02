#pragma once
#include "PlusMaskField.hpp"
#include "PlusStampModes.hpp"
#include "PlusToolSlider.hpp"
#include "GLTexture.hpp"
#include "GUI_ObjectList.hpp"
#include <functional>
#include <imgui.h>
#include <imgui/imgui_internal.h>
#include "PlusMaskBinding.hpp"
namespace Slic3r::GUI::PlusMasks {
// A LOAD option for each tool, independent of the three saved project masks.
struct Bleed {
    bool enabled;
    float percent = 2.5f;
    float amount() const { return enabled ? percent : 0.f; }
};
inline Bleed paint_bleed{true}, texture_bleed{false};

inline void bleed_controls(Bleed &bleed, const char *label)
{
    ImGui::PushID(label);
    ImGui::Checkbox(label, &bleed.enabled);
    bool hovered = ImGui::IsItemHovered();
    ImGui::SameLine();
    if (!bleed.enabled) {
        ImGui::PushItemFlag(ImGuiItemFlags_Disabled, true);
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.5f);
    }
    ImGui::PushItemWidth(-1.f);
    plusToolSlider("##bleed", &bleed.percent, -5.f, 5.f, "%.1f%%");
    ImGui::PopItemWidth();
    if (!bleed.enabled) {
        ImGui::PopStyleVar();
        ImGui::PopItemFlag();
    }
    if (hovered || ImGui::IsItemHovered())
        ImGui::SetTooltip("Negative shrinks the mask. Positive expands it. Zero keeps its outline.\n"
                          "Click LOAD to apply. The saved mask stays unchanged.");
    ImGui::PopID();
}

inline std::unique_ptr<GLTexture> thumbnails[3];
inline int overlay=-1;
inline std::weak_ptr<ModelInfo> overlaySource;
inline const void* painterOwner=nullptr;
inline std::function<void(Field&)> capturePaint;
inline std::function<bool(const ModelVolume*,const FacetsAnnotation&)> restorePaint;
inline bool slotsUI(bool available,const std::function<Field()>& capture,const std::function<void(const Field&)>& restore,const void* painter=nullptr,const std::string& creatorId={},ImU32 tint=IM_COL32_WHITE){
    auto* pl=wxGetApp().plater();if(!pl)return false;
    auto& info=pl->model().model_info;
    bool loaded=false;

    // Reserve room for object names only when the row actually has a saved mask.
    bool hasTitles=false;
    if(info)for(int i=1;i<=3;++i){
        auto item=info->metadata_items.find("OrcaPlusMask0"+std::to_string(i));
        if(item!=info->metadata_items.end()&&!item->second.empty()){hasTitles=true;break;}
    }
    float gap=ImGui::GetStyle().ItemSpacing.x;
    float w=std::max(36.f,(ImGui::GetContentRegionAvail().x-2*gap)/3.f);
    float h=w;
    static char name[64]={};
    static std::string pending;
    static ImGuiID confirmDelete=0;
    for(int k=0;k<3;++k){
        if(k)ImGui::SameLine();
        ImGui::PushID(k);
        std::string key="OrcaPlusMask0"+std::to_string(k+1),label="Mask 0"+std::to_string(k+1);
        auto read=[&](const std::string& id)->const std::string&{
            static const std::string empty;
            if(!info)return empty;
            auto it=info->metadata_items.find(id);
            return it==info->metadata_items.end()?empty:it->second;
        };
        auto previous=info;
        const auto slotId=ImGui::GetID("##mask");
        auto detach=[&]{
            info=info?std::make_shared<ModelInfo>(*info):std::make_shared<ModelInfo>();
        };
        auto invalidate=[&]{
            if(overlay==k){overlay=-1;overlaySource.reset();}
            pl->set_current_canvas_as_dirty();
            if(read("OrcaPlusMaskActive")==std::to_string(k+1)){
                info->metadata_items.erase("OrcaPlusMaskActive");
                pl->schedule_background_process();
            }
        };
        auto write=[&](std::string value){
            detach();invalidate();
            info->metadata_items[key]=std::move(value);
            pl->set_plater_dirty(true);if(auto* list=wxGetApp().obj_list())list->Refresh();
        };
        const auto& raw=read(key);
        if(!read(key+"Name").empty())label=read(key+"Name").substr(0,63);
        struct Cache {
            std::weak_ptr<ModelInfo> source;
            std::string raw;
            Field field;
            ObjectID project;
        };
        static Cache cache[3];auto& entry=cache[k];
        if(entry.source.lock()!=info||entry.project!=pl->model().id()||(!info&&!entry.raw.empty())){
            entry.source=info;
            if(entry.raw!=raw||entry.project!=pl->model().id()){
                entry.project=pl->model().id();
                entry.raw=raw;entry.field=Field::decode(raw);
                thumbnails[k].reset();
            }
        }
        const auto& field=entry.field;
        auto p=ImGui::GetCursorScreenPos();auto* draw=ImGui::GetWindowDrawList();
        const float font=ImGui::GetFontSize()*.81f;
        const float header=hasTitles?font+3.f:0.f;
        bool hit=ImGui::InvisibleButton("##mask",{w,h+header});
        if(field.valid()){
            std::string title;
            if(auto* part=displayedPart(pl->model(),k))title=part->get_object()->name;
            if(title.empty())title=field.surface.size()>1&&field.surface[1]==':'?"Creator":"Unavailable";
            auto* face=ImGui::GetFont();
            const auto size=face->CalcTextSizeA(font,FLT_MAX,0,title.c_str());
            draw->PushClipRect(p,{p.x+w,p.y+header},true);
            draw->AddText(face,font,{p.x+std::max(0.f,(w-size.x)*.5f),p.y},IM_COL32(212,212,218,255),title.c_str());
            draw->PopClipRect();
        }
        p.y+=header;
        bool hover=ImGui::IsItemHovered();
        ImVec2 end(p.x+w,p.y+h);
        draw->AddRectFilled(p,end,IM_COL32(34,34,40,255),4);
        draw->PushClipRect(p,end,true);
        if(field.valid()){
            const float scale=std::min(w/field.w,h/field.h);
            const float iw=field.w*scale,ih=field.h*scale;
            const float x=p.x+(w-iw)/2,y=p.y+(h-ih)/2,r=std::min({iw*.5f,ih*.5f,6.f});
            // Upload once per saved mask. Thousands of pixel rectangles per
            // layer otherwise overflow ImGui's 16-bit index buffer.
            auto& tex=thumbnails[k];
            if(!tex){
                const double factor=std::min(1.,192./std::max(field.w,field.h));
                int nx=std::max(1,int(field.w*factor)),ny=std::max(1,int(field.h*factor));
                std::vector<unsigned char> rgba(size_t(nx)*ny*4,255);
                for(int j=0;j<ny;++j)for(int i=0;i<nx;++i){
                    int q=4*(j*nx+i);
                    rgba[q]=rgba[q+1]=rgba[q+2]=static_cast<unsigned char>(255*field.sample((i+.5)/nx,(j+.5)/ny));
                }
                tex=std::make_unique<GLTexture>();
                tex->load_from_raw_data(std::move(rgba),nx,ny,false,false);
            }
            draw->AddImageRounded((ImTextureID)(intptr_t)tex->get_id(),{x,y},{x+iw,y+ih},{0,0},{1,1},!creatorId.empty()&&field.surface=="8:"+creatorId?tint:IM_COL32_WHITE,r);
        }else draw->AddText({p.x+w*.46f,p.y+h*.48f},IM_COL32_WHITE,raw.empty()?"+":"!");
        float line=ImGui::GetFontSize()+4;
        if(hover){
            if(!raw.empty()){
                bool remove=ImGui::GetIO().MousePos.x>=end.x-line&&ImGui::GetIO().MousePos.y<p.y+line;
                draw->AddRectFilled({end.x-line,p.y}, {end.x,p.y+line},remove?IM_COL32(223,51,70,255):IM_COL32(53,53,60,220),4);
                draw->AddText({end.x-line*.5f-ImGui::CalcTextSize("x").x*.5f,p.y+1},IM_COL32_WHITE,"x");
                if(remove&&hit){confirmDelete=slotId;ImGui::OpenPopup("Manage");}
            }
            bool left=ImGui::GetIO().MousePos.x<p.x+w*.5f;
            for(int j=0;j<2;++j){
                bool enabled=j?field.valid():available;
                bool hot=(j==0)==left;
                const char* text=j?"LOAD":"SET";
                float x=p.x+j*w*.5f;
                draw->AddRectFilled({x+1,end.y-line-2},{x+w*.5f-1,end.y-1},hot&&enabled?ImGui::GetColorU32(ImGuiCol_ButtonHovered):IM_COL32(60,60,67,255),3);
                draw->AddText({x+w*.25f-ImGui::CalcTextSize(text).x*.5f,end.y-line},enabled?IM_COL32_WHITE:IM_COL32(148,148,155,255),text);
            }
            if(ImGui::GetIO().MousePos.y>=end.y-line-2){
                ImGui::SetTooltip("%s",left?(available?(raw.empty()?"Save mask in this project":"Replace this project mask"):"No current mask"):(field.valid()?"Load saved mask":"No valid mask"));
                if(hit&&left&&available){
                    auto snapshot=capture();
                    if(painter&&painter==painterOwner&&capturePaint)capturePaint(snapshot);
                    if(painter&&(!snapshot.valid()||snapshot.surface.empty())){
                        ImGui::OpenPopup("Paint first");snapshot={};
                    }
                    auto data=snapshot.encode();
                    if(!data.empty()&&data!=raw){
                        if(raw.empty())write(std::move(data));
                        else{pending=std::move(data);ImGui::OpenPopup("Overwrite##confirm");}
                    }
                }else if(hit&&!left&&field.valid()){
                    if(painter){
                        // The open painter knows the actual edited volume. The
                        // sidebar selection can be empty during a tool switch.
                        PlusSurface::Snapshot snapshot;
                        auto* part=PlusSurface::resolve(pl->model(),field.surface,snapshot.paint);
                        if(!part)ImGui::OpenPopup("Surface unavailable");
                        else if(!available||painter!=painterOwner||!restorePaint||!restorePaint(part,snapshot.paint))
                            ImGui::OpenPopup("Mask target");
                        else loaded=true;
                    }else if(restore){
                        if(!creatorId.empty()&&field.surface!="4:"+creatorId&&field.surface!="5:"+creatorId&&field.surface!="8:"+creatorId)
                            ImGui::OpenPopup("Surface unavailable");
                        else {restore(field);loaded=true;}
                    }
                }
            }else ImGui::SetTooltip("%s",label.c_str());
        }
        draw->PopClipRect();
        if(ImGui::BeginPopup("Paint first")){
            ImGui::TextUnformatted("Paint or stamp this object before saving a mask.");
            if(ImGui::Button("OK"))ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
        if(ImGui::BeginPopup("Surface unavailable")){
            ImGui::TextUnformatted("The saved surface is missing, changed or ambiguous. The mask has been kept.");
            if(ImGui::Button("OK"))ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
        if(ImGui::BeginPopup("Mask target")){
            ImGui::TextUnformatted("Open the paint tool on the object shown above the mask.");
            if(ImGui::Button("OK"))ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
        if(!raw.empty()&&hover&&ImGui::IsMouseReleased(1)){confirmDelete=0;ImGui::OpenPopup("Manage");}
        if(!raw.empty()&&ImGui::BeginPopup("Manage")){
            if(confirmDelete!=slotId){
            if(!field.surface.empty()&&ImGui::MenuItem("Show Mask",nullptr,overlay==k&&overlaySource.lock()==info)){
                overlay=(overlay==k&&overlaySource.lock()==info)?-1:k;
                overlaySource=info;
                pl->set_current_canvas_as_dirty();
            }
            if(ImGui::IsWindowAppearing())std::snprintf(name,sizeof(name),"%s",label.c_str());
            ImGui::InputText("##name",name,sizeof(name));
            if(ImGui::Button("Rename")&&name[0]){
                detach();info->metadata_items[key+"Name"]=name;pl->set_plater_dirty(true);if(auto* list=wxGetApp().obj_list())list->Refresh();ImGui::CloseCurrentPopup();}
            if(ImGui::Button("Delete Mask"))confirmDelete=slotId;
            }else{
                ImGui::Text("Delete %s?",label.c_str());
                if(ImGui::Button("Cancel")){confirmDelete=0;ImGui::CloseCurrentPopup();}
                ImGui::SameLine();
                ImGui::PushStyleColor(ImGuiCol_Button,IM_COL32(199,53,70,255));
                if(ImGui::Button("Delete")){
                    confirmDelete=0;detach();invalidate();
                    info->metadata_items.erase(key+"Name");info->metadata_items.erase(key);
                    pl->set_plater_dirty(true);
                    if(auto* list=wxGetApp().obj_list())list->Refresh();
                    ImGui::CloseCurrentPopup();
                }
                ImGui::PopStyleColor();
            }
            ImGui::EndPopup();
        }
        if(ImGui::BeginPopup("Overwrite##confirm")){
            ImGui::Text("Overwrite %s?",label.c_str());
            ImGui::TextUnformatted("The existing mask will be replaced with your current mask.");
            if(ImGui::Button("Cancel"))ImGui::CloseCurrentPopup();
            ImGui::SameLine();if(ImGui::Button("Overwrite")){write(std::move(pending));ImGui::CloseCurrentPopup();}
            ImGui::EndPopup();
        }
        ImGui::PopID();
    }
    if (painter && painter == painterOwner) {
        if (painter == PlusStamp::colorOwner)
            bleed_controls(paint_bleed, "Paint bleed");
        else if (painter == PlusStamp::textureOwner)
            bleed_controls(texture_bleed, "Texture bleed");
    }
    return loaded;
}
}
