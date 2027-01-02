#pragma once
#include <sstream>
#include <iomanip>
namespace Slic3r::GUI::PlusThreads {
struct Profile {
    float pitch=1.5f,depth=.38f,crest=.24f,chamfer=.35f,tolerance=.15f,trim=0;
    bool align=true;
};
inline bool profiles(Profile& p){
    static int slot=0;
    auto* config=wxGetApp().app_config;
    if(!config)return false;
    auto key=[](int i){return std::string("thread_profile_")+std::to_string(i);};
    auto get=[&](int i){return config->get("toolbar",key(i));};
    auto title=[&](int i){
        std::istringstream input(get(i));input.imbue(std::locale::classic());
        float pitch,depth;std::ostringstream s;s<<i+1<<"   ";
        if(input>>pitch>>depth)s<<"P "<<pitch<<" / D "<<depth;else s<<"Empty";
        return s.str();
    };
    ImGui::PushID("threadPresets");
    ImGui::SetNextItemWidth(-ImGui::CalcTextSize("SaveLoad").x-4*ImGui::GetStyle().FramePadding.x-2*ImGui::GetStyle().ItemSpacing.x);
    if(ImGui::BeginCombo("##Preset",title(slot).c_str())){
        for(int i=0;i<8;i++)if(ImGui::Selectable(title(i).c_str(),i==slot))slot=i;
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    if(ImGui::Button("Save")){
        std::ostringstream s;s.imbue(std::locale::classic());
        s<<std::setprecision(9)<<p.pitch<<" "<<p.depth<<" "<<p.crest<<" "<<p.chamfer<<" "<<p.tolerance<<" "<<p.trim<<" "<<p.align;
        config->set("toolbar",key(slot),s.str());
    }
    if(ImGui::IsItemHovered())ImGui::SetTooltip("Save the thread profile in slot %d for Thread and Cut.",slot+1);
    ImGui::SameLine();
    bool loaded=false;
    if(ImGui::Button("Load")){
        Profile q;std::istringstream s(get(slot));s.imbue(std::locale::classic());
        if(s>>q.pitch>>q.depth>>q.crest>>q.chamfer>>q.tolerance>>q.trim>>q.align){
            if(q.pitch>=.6f&&q.pitch<=25&&q.depth>=.1f&&q.depth<=7.5f&&q.crest>=.1f&&q.crest<=.5f&&q.chamfer>=0&&q.chamfer<=10&&q.tolerance>=0&&q.tolerance<=.8f&&std::abs(q.trim)<=180){
                p=q;loaded=true;
            }
        }
    }
    ImGui::PopID();return loaded;
}
}
