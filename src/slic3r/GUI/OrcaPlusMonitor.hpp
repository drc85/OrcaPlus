#pragma once
#include <wx/file.h>
#include <wx/filename.h>
#include <wx/log.h>
#include <wx/weakref.h>
#include <nlohmann/json.hpp>
namespace Slic3r::GUI {
inline wxString plusMonitorDir(HWND instance=nullptr){
    DWORD pid=GetCurrentProcessId();
    if(instance)GetWindowThreadProcessId(instance,&pid);
    wxString root;wxGetEnv("LOCALAPPDATA",&root);
    return root+wxString::Format("/OrcaNotify/view-%lu/",pid);
}
inline bool plusWrite(const wxString& file,const std::string& value){
    wxLogNull silent;
    wxFileName::Mkdir(wxFileName(file).GetPath(),wxS_DIR_DEFAULT,wxPATH_MKDIR_FULL);
    wxFile out(file+".tmp",wxFile::write);
    if(!out.IsOpened() || out.Write(value.data(),value.size())!=value.size())return false;
    out.Close();return wxRenameFile(file+".tmp",file,true);
}
inline bool plusFresh(const wxString& file,int seconds=6){
    wxFileName f(file);
    return f.FileExists() && (wxDateTime::Now()-f.GetModificationTime()).GetSeconds().ToLong()<=seconds;
}
inline wxBitmap plusFrame(HWND source,int width,int height,bool* cached=nullptr){
    if(cached)*cached=false;
    if(width<1||height<1||!source||!IsWindow(source))return {};
    wxLogNull quiet;
    const auto dir=plusMonitorDir(source);
    if(!plusFresh(dir+"watch",1))plusWrite(dir+"watch","1");
    wxFileName shot(dir+"cam.jpg"),preset(dir+"preset.json");
    if(!shot.FileExists()||!preset.FileExists()||shot.GetModificationTime()<preset.GetModificationTime())return {};
    if(!plusFresh(dir+"cam.jpg")){
        if(!cached)return {};
        *cached=true;
    }
    wxImage im;
    if(!im.LoadFile(dir+"cam.jpg",wxBITMAP_TYPE_JPEG) || !im.IsOk())return {};
    double f=std::min(double(width)/im.GetWidth(),double(height)/im.GetHeight());
    return wxBitmap(im.Scale(std::max(1,int(im.GetWidth()*f)),std::max(1,int(im.GetHeight()*f)),wxIMAGE_QUALITY_NORMAL));
}
}
