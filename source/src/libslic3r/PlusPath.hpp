#pragma once
#include <algorithm>
#include <cmath>
#include "PlusBlob.hpp"

namespace Slic3r::PlusPath {
// These three patterns modulate the XY contour only. Open lattices require
// independently scheduled extrusion moves and must not use this path.
inline constexpr const char* names[]={"Stitches","Distortion","Swell","Columns *","Mesh *","Lace *","Coil *","Regular","Staggered","Varied"};
inline int pattern(int value){return value>=18 && value<=20?value-11:value==16?1:value==17?2:0;}
inline double depth_limit(double nozzle,double layer){
    return std::clamp(std::min(nozzle*.60,nozzle*.90-layer*.65),.04,.55);
}
struct Profile {
    int kind;
    double depth,pitch,shape,drift;
    double length=4,tilt=0;
    int bundle=1;
    double sample(double arc,double z,int layer=0) const {
        constexpr double tau=6.283185307179586;
        double phase=arc/pitch+drift*z/pitch;
        if(kind>=7)return PlusBlob::pulse(kind+11,arc,layer,pitch,length,shape*.6,bundle,drift*.5);
        if(kind==0){
            phase=arc/pitch-.5*drift*(layer/std::max(1,bundle));
            double u=std::min(1.,std::abs(std::remainder(phase,1.))*2.*pitch/std::min(pitch,length));
            return depth*((1.-shape)*(1.-u)+shape*(.5+.5*std::cos(u*3.141592653589793)));
        }
        if(kind==1){
            double warp=shape*std::sin(tau*(z/pitch+.13*phase));
            return depth*(.5+.5*std::sin(tau*phase+warp*2.));
        }
        return depth*(.5+.5*std::cos(tau*phase+shape*std::sin(tau*z/pitch)));
    }
};
inline Profile profile(int kind,double nozzle,double layer,double depth,double spacing,double shape,double offset){
    return {kind,std::clamp(depth,0.,depth_limit(nozzle,layer)),
        std::clamp(spacing,kind==2?1.:2.,30.),std::clamp(shape,.25,1.),
        std::clamp((offset-50.)*.02,-1.,1.)};
}
}
