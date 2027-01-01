#pragma once
#include "CameraUtils.hpp"
#include "Camera.hpp"
#include <imgui.h>

namespace Slic3r { namespace GUI { namespace PlusTransform {
// 1 free move, 2..4 translation, 5..7 scale, 8..10 rotation, 11 uniform scale.
struct Control {
    Vec2d pivot=Vec2d::Zero(),start=Vec2d::Zero(),dir[3];
    int drag=0;
    Vec3d applied=Vec3d::Zero();
    Vec3d initialSize=Vec3d::Zero();
    Vec3d scaleOffset(const Vec3d& factors,bool oneSided)const{
        Vec3d offset=Vec3d::Zero();
        // Scale about the original center and compensate the negative face's displacement.
        if(oneSided&&drag>=5&&drag<=7){
            const int axis=drag-5;
            offset[axis]=.5*initialSize[axis]*(factors[axis]-1.);
        }
        return offset;
    }
    double snap=0, step=PI/4;
    double phase=0;
    double zoom=1,unit=1;
    int hit(const Camera& cam,const Vec3d& center,const Vec2d& mouse,double sc,bool draw){
        auto p=CameraUtils::project(cam,center);
        const Vec2d live(p.x(),p.y());
        if(!drag){
            applied.setZero();snap=0;phase=0;
            const auto saved=wxGetApp().app_config->get("toolbar","rotation_snap");
            step=(saved.empty()?45:std::clamp(std::atoi(saved.c_str()),0,180))*PI/180.;
            pivot=Vec2d(p.x(),p.y());unit=sc;zoom=cam.get_zoom();
            for(int i=0;i<3;i++)dir[i]=Vec2d(cam.get_dir_right()[i],-cam.get_dir_up()[i]);
        }
        auto* dl=draw?ImGui::GetBackgroundDrawList():nullptr;
        auto at=[&](Vec2d v){return ImVec2(float(live.x()+unit*v.x()),float(live.y()+unit*v.y()));};
        const Vec2d q=(mouse-pivot)/unit;
        ImU32 colors[]={IM_COL32(251,86,86,255),IM_COL32(127,221,92,255),IM_COL32(83,158,255,255)};
        int id=0;double best=6;
        auto color=[&](int i,int item)->ImU32{return (drag?drag:id)==item?IM_COL32(255,209,94,255):colors[i];};
        const bool rotating=drag>=8&&drag<=10;
        const bool scaling=(drag>=5&&drag<=7)||drag==11;
        auto visual=[&](int i)->Vec2d{
            if(!rotating)return dir[i];
            int axis=drag-8;
            if(axis==i)return dir[i];
            double a=applied[axis];
            return cos(a)*dir[i]+(i==(axis+1)%3?1.:-1.)*sin(a)*dir[3-axis-i];
        };
        for(int pass=0;pass<=(draw?1:0);++pass){
            for(int i=0;i<3;++i){
                auto ring=[&](int k)->Vec2d{double a=k*2.*PI/80;return 74.*(cos(a)*visual((i+1)%3)+sin(a)*visual((i+2)%3));};
                for(int k=0;k<80;k++){
                    Vec2d a=ring(k),b=ring(k+1),v=b-a;
                    if(pass)dl->AddLine(at(a),at(b),color(i,i+8),2*unit);
                    else{
                        double d=(q-a-v*std::clamp((q-a).dot(v)/std::max(1e-10,v.squaredNorm()),0.,1.)).norm();
                        if(d<best){best=d;id=i+8;}
                    }
                }
            }
            for(int i=0;i<3;++i){
                if(visual(i).norm()<.15)continue;
                double factor=scaling&&applied[i]>0?std::clamp(applied[i],.28,5.):1.;
                Vec2d u=visual(i).normalized(),side(-u.y(),u.x()),end=(56.+49.*factor)*u,square=(49.*factor)*u;
                if(pass){
                    auto col=color(i,i+2);
                    dl->AddLine(at(13.*u),at(end),col,3*unit);
                    dl->AddTriangleFilled(at(end+9*u),at(end-6*u+6*side),at(end-6*u-6*side),col);
                    dl->AddRectFilled(at(square-Vec2d(6,6)),at(square+Vec2d(6,6)),color(i,i+5),2*unit);
                }else if((q-square).norm()<10)id=i+5;
                else if((q-u*std::clamp(q.dot(u),16.,108.)).norm()<7)id=i+2;
            }
        }
        Vec2d corner(-21,21);
        if(draw){
            if(rotating){
                int i=drag-8;
                auto radial=[&](double angle)->Vec2d{return cos(angle)*dir[(i+1)%3]+sin(angle)*dir[(i+2)%3];};
                for(int k=0;k<72;k++){
                    Vec2d v=radial(phase+k*PI/36.);
                    dl->AddLine(at(74*v),at((k%2?78.:81.4)*v),IM_COL32_WHITE,unit);
                    }
                if(step>0)for(int k=0;k*step<2.*PI-1e-6;++k){
                    Vec2d v=radial(phase+k*step);
                    dl->AddLine(at(25*v),at(49*v),IM_COL32(255,255,255,145),unit);
                }
                Vec2d marker=74.*radial(phase+applied[i]);
                dl->AddLine(at(Vec2d::Zero()),at(marker),IM_COL32(255,204,82,255),2*unit);
                dl->AddCircleFilled(at(marker),5*unit,IM_COL32_WHITE);
                char label[64];snprintf(label,sizeof(label),"%.1f deg%s",applied[i]*180./PI,snap>0?"  (snap)":"");
                dl->AddText(at(Vec2d(14,-95)),IM_COL32_WHITE,label);
            }
            if(drag==11)corner+=(mouse-start)/unit;
            dl->AddCircleFilled(at(Vec2d::Zero()),11*unit,IM_COL32(44,44,49,240));
            dl->AddCircle(at(Vec2d::Zero()),11*unit,IM_COL32_WHITE,32,2*unit);
            dl->AddRectFilled(at(corner-Vec2d(5,5)),at(corner+Vec2d(5,5)),IM_COL32_WHITE,2*unit);
        }
        return q.norm()<14?1:(q-corner).norm()<9?11:id;
    }
    Vec3d value(const Camera& cam,Vec2d p){
        Vec2d delta=p-start;
        if(drag==1)return (cam.get_dir_right()*delta.x()-cam.get_dir_up()*delta.y())/zoom;
        if(drag==11)return Vec3d::Constant(std::clamp(exp((delta.y()-delta.x())/(110*unit)),.01,100.));
        int i=(drag-2)%3;
        Vec3d axis=Vec3d::Unit(i);
        if(drag<5)return axis*(delta.dot(dir[i])/(zoom*std::max(.0225,dir[i].squaredNorm())));
        if(drag<8)return Vec3d::Ones()+axis*std::clamp(delta.dot(dir[i].normalized())/(49.*unit),-.99,99.);
        auto a=dir[(i+1)%3],b=dir[(i+2)%3];
        auto angle=[&](Vec2d v){return atan2(a.x()*v.y()-a.y()*v.x(),v.x()*b.y()-v.y()*b.x());};
        double det=a.x()*b.y()-a.y()*b.x();
        
        double theta;
        if(std::abs(det)<.08){
            Vec2d along=a.norm()>b.norm()?a.normalized():b.normalized();
            theta=delta.dot(along)/(74.*unit);
        }else{
            phase=angle(start-pivot)+(det<0?PI:0);
            theta=std::remainder(angle(p-pivot)-angle(start-pivot),2.*PI);

        }
        snap=wxGetKeyState(WXK_SHIFT)?0.:step;
        if(snap>0)theta=std::round(theta/snap)*snap;
        return axis*theta;
    }
};
}}}
