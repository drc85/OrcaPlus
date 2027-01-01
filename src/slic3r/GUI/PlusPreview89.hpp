#pragma once
#include "PlusLiveVase.hpp"
#include "PlusModelTools.hpp"
#include "libslic3r/Model.hpp"
namespace Slic3r::GUI::PlusShapePanel {
inline std::vector<Transform3d> posesFor(ModelObject* obj,int inst,int nx,int ny,float dx,float dy){
    int total=nx*ny*((pattern==0||pattern==2)?layers:1);
    if(total<2||total>400||inst<0||size_t(inst)>=obj->instances.size())return {};
    const auto original=obj->instances[inst]->get_transformation();
    const Vec3d origin=obj->instances[inst]->get_offset();
    const Vec3d size=obj->instance_bounding_box(inst).size();
    std::vector<Transform3d> poses;
    for(int i=1;i<total;++i){
        auto tf=original;
        if(pattern==0)
            tf.set_offset(origin+Vec3d((i%nx)*(size.x()+dx),((i/nx)%ny)*(size.y()+dy),(i/(nx*ny))*(size.z()+gapZ)));
        else if(pattern==1)tf.set_offset(origin+Vec3d(i*dx,i*dy,i*gapZ));
        else{
            double angle=double(sweep)*PI/180.*(i%nx)/std::max(1,(pattern==2 && sweep>=360.f)?nx:nx-1);
            auto mat=original.get_matrix();
            if(rotateCopies)mat.linear()=(Eigen::AngleAxisd(angle,Vec3d::UnitZ())*mat.linear()).eval();
            mat.translation()=origin+Vec3d(radius*(cos(angle)-1.),radius*sin(angle),pattern==3?rise*angle/(2*PI):(i/nx)*(size.z()+gapZ));
            tf.set_matrix(mat);
        }
        Transform3d pose=tf.get_matrix();
        for(int axis=0;axis<3;++axis)if(turn[axis]!=0)
            pose.linear()=(Eigen::AngleAxisd(i*turn[axis]*PI/180.,Vec3d::Unit(axis))*pose.linear()).eval();
        poses.push_back(pose);
    }
    return poses;
}
}
