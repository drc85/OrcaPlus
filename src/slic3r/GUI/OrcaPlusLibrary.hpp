#pragma once
#include <wx/filedlg.h>
#include <wx/filename.h>
namespace Slic3r::GUI {
inline wxString plusLibraryFolder(){
    auto* cfg=wxGetApp().app_config;
    auto path=wxString::FromUTF8(cfg->get("toolbar","plus_library"));
    return wxDirExists(path)?path:wxString::FromUTF8(data_dir())+"/Library";
}
inline void plusLibrary(wxWindow* parent,Plater* pl){
    auto path=plusLibraryFolder();
    if(!wxDirExists(path)&&!wxFileName::Mkdir(path,wxS_DIR_DEFAULT,wxPATH_MKDIR_FULL))return;

    wxFileDialog files(parent,"Library | Add to plate",path,"","Models and projects|*.3mf;*.stl;*.obj;*.step;*.stp;*.svg|3MF|*.3mf|Mesh|*.stl;*.obj|SVG|*.svg|CAD|*.step;*.stp",wxFD_OPEN|wxFD_FILE_MUST_EXIST|wxFD_MULTIPLE);
    if(files.ShowModal()==wxID_OK){wxArrayString paths;files.GetPaths(paths);pl->load_files(paths);}
}
}
