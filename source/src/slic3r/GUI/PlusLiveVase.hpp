#pragma once
#include "PlusCreatorHistory.hpp"
#include "PlusVaseGeometry.hpp"
#include <functional>
#include <chrono>
namespace Slic3r::GUI::PlusLiveVase {
struct Handle{int id=-1;double x=0,y=0,z=0,r=0,dx=1,dy=1;};
inline std::vector<Handle> handles;
inline Handle grabbed;
inline int originX=0,originY=0;
inline bool active=false;
inline unsigned revision=0;
inline PlusVaseGeometry draft;
inline size_t generation=0;
inline std::string sourceId(){
    static const std::string session=std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    return session+"_"+std::to_string(generation);
}
inline std::function<void(PlusVaseGeometry)> make;
inline bool generating=false;
inline std::string makeError;
inline void close(){generating=false;makeError.clear();PlusCreatorHistory::clear();handles.clear();grabbed.id=-1;active=false;make={};++revision;}
}

namespace Slic3r::GUI::PlusShapePanel {
struct RimSettings {
    bool closeTop=false;float lidMM=2.f;
    bool enabled=false,show=false,parts=false,flip[2]={},place[2]={},keep[2]={true,true};
    float referenceWall=0,level=50.f,offset=1.f,height=1.5f,tolerance=.15f,gap=.10f;
};
inline RimSettings vaseRim,shellRim;
inline int direction=0,limit=0,previewCount=0;
inline int mode=0,finMode=0;
inline float turn[3]={};
inline std::vector<Vec2d> feet;
inline unsigned revision=1;
inline void resetPreview(){finMode=0;feet.clear();++revision;}
inline int columns=2, rows=2, layers=1, pattern=0;
inline float gapZ=5.f, radius=40.f, sweep=360.f, rise=25.f;
inline bool rotateCopies=true;
inline float gapX=5.f, gapY=5.f;
inline std::function<void(int,int,float,float)> makeArray;
inline float overhangAngle=45;
inline bool shellLattice=false,shellInternal=false;
inline float shellCell=10.f,shellStrut=1.6f;
inline float finLength=2,shellBevel=0;
inline float thickness=.8f,spacing=6.f,gap=0.f,wall=2.f;
inline bool raft=true;
inline std::function<void(bool)> apply;
}
