#pragma once
#ifdef _WIN32
#include "libslic3r/AppConfig.hpp"
#include <wx/sound.h>
#include <wx/utils.h>
#include "OrcaPlusMonitor.hpp"
namespace Slic3r::GUI {
namespace PlusAudio {
struct Setting {bool enabled;wxString file;};
inline wxString root(){wxString dir;wxGetEnv("LOCALAPPDATA",&dir);return dir+"/OrcaNotify/";}
inline wxString path(const char* key){return root()+"event-"+wxString::FromUTF8(key)+".json";}
inline Setting read(AppConfig* cfg,const char* key){
    wxLogNull quiet;
    std::string id(key);
    bool chat=id=="chat";
    bool enabled=chat?!wxFileExists(root()+"chat-silent"):!cfg||cfg->get("toolbar",id=="save"?"plus_notification_sound":"plus_plugin_sound")!="0";
    Setting state{enabled,{}};
    if(chat&&wxFileExists(root()+"chat.wav"))state.file=root()+"chat.wav";
    wxFile input;wxString data;
    if(input.Open(path(key))&&input.Length()<32768&&input.ReadAll(&data,wxConvUTF8)){
        try{
            auto j=nlohmann::json::parse(data.ToStdString(wxConvUTF8));
            state={j.at("enabled").get<bool>(),wxString::FromUTF8(j.at("file").get<std::string>())};
        }catch(...){}
    }
    return state;
}
inline bool save(const char* key,const Setting& s){
    return plusWrite(path(key),nlohmann::json{{"enabled",s.enabled},{"file",s.file.ToStdString(wxConvUTF8)}}.dump());
}
inline void play(const wxString& file){
    if(file.empty()){::MessageBeep(MB_OK);return;}
    if(file.Lower().EndsWith(".mp3")){
        plusWrite(plusMonitorDir()+"tone.json",nlohmann::json(file.ToStdString(wxConvUTF8)).dump());return;
    }
    if(file.Lower().EndsWith(".wav"))wxSound::Play(file,wxSOUND_ASYNC);
}
inline void notify(AppConfig* cfg,const char* key){
    auto state=read(cfg,key);if(state.enabled)play(state.file);
}
}
}
#endif
