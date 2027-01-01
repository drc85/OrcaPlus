#pragma once
#include <algorithm>
#include <cmath>
namespace Slic3r::PlusBlob {
// Outer-wall pulses in relative arc length. Variations depend on the cell
// and row, never on slicing order or the number of worker threads.
inline double pulse(int style,double arc,int layer,double pitch,double width,double strength,int rows,double drift){
    rows=std::clamp(rows,1,12);
    int row=layer/rows;
    if(layer%rows>=std::max(1,rows/2))return 0.;
    pitch=std::clamp(pitch,2.,30.);
    double cell=arc/pitch-row*drift-(style==19 && (row&1)?.5:0.);
    double radius=std::clamp(width,.2,pitch)*.5;
    double gain=1.;
    if(style==20){
        unsigned int seed=unsigned(int(std::round(cell)))*2654435761u+unsigned(row)*2246822519u;
        seed^=seed>>16;
        gain=.4+.6*(seed%1001)/1000.;
        radius*=gain;
    }
    const double d=std::abs(std::remainder(cell,1.))*pitch/radius;
    return d>=1.?0.:gain*std::clamp(strength,0.,.60)*(.5+.5*std::cos(3.141592653589793*d));
}
}
