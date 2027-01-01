#pragma once
#include <algorithm>
#include <cmath>
namespace Slic3r::PlusSpiral {
// A serial spiral filter may run on different TBB workers on successive turns.
// Install the immutable turn settings only for the synchronous process_layer call.
struct Turn {
    int kind=-1, layer=0, bundle=1;
    double pitch=6,depth=0,offset=0,length=4,shape=.5,tilt=0,fade=1;
    double cycles(double perimeter)const{
        return kind==2?std::clamp(std::round(pitch),1.,30.):std::max(1.,std::round(perimeter/pitch));
    }
    double dz(double t,double perimeter,double h)const{
        if(kind<0 || h<=0 || perimeter<=0 || t<=0 || t>=1)return 0;
        constexpr double tau=6.283185307179586;
        double count=cycles(perimeter),period=perimeter/count;
        double phase=count*t-offset*(layer/bundle);
        // Match the flat entry and exit, limit peak height and local slope.
        double seam=std::min({1.,t*count*2.,(1.-t)*count*2.});
        seam*=seam*(3.-2.*seam);
        if(kind==2)
            return fade*seam*std::min({depth,h*.22,period*.012})*std::sin(tau*phase);
        double width=std::min(length,period);
        double u=std::min(1.,2.*std::abs(std::remainder(phase,1.))*period/width);
        double peak=(1.-shape)*(1.-u)+shape*(.5+.5*std::cos(.5*tau*u));
        return fade*seam*tilt*peak*std::min({depth,h*.22,width*.025});
    }
};
inline thread_local const Turn* active=nullptr;
struct Scope {
    const Turn* previous=active;
    explicit Scope(const Turn& turn){active=turn.kind<0?nullptr:&turn;}
    ~Scope(){active=previous;}
};
}
