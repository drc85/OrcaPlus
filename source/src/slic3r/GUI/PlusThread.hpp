#pragma once
#include "libslic3r/TriangleMesh.hpp"
namespace Slic3r::GUI {
inline indexed_triangle_set plusThread(double radius,double height,double pitch,double threadDepth,double crest,double lead,double offset,bool socket,double clearance=0.,double correction=0.,bool align=false){
    indexed_triangle_set m;
    constexpr int n=48;
    const int steps=std::clamp(int(std::ceil(16*height/pitch)),16,1024);
    double amplitude=std::min(threadDepth,radius*.45);
    double chamfer=std::min({lead,height*.4,radius*.3});
    // Shift only the female helix to contact the tightening flank at the
    // nominal seated angle. One revolution advances by exactly one pitch.
    double flank = align && amplitude>0. ? std::min(.99,std::max(0.,clearance)/amplitude)*(.46-.5*crest) : 0.;
    // Positive rotation advances the plug along +Z. At the seated plane
    // the male phase is +rotation, so the socket must lead by -flank.
    const double phase=socket ? -flank-correction/360. : 0.;
    for(int i=0;i<=steps;i++){
        double h=height*i/steps;
        for(int j=0;j<n;++j){
            double angle=2*PI*j/n,turn=(h-offset)/pitch-double(j)/n+phase;
            double tooth=std::clamp((.46-std::abs(turn-std::round(turn)))/(.46-.5*crest),0.,1.);
            double r=radius-amplitude*(1.-tooth);
            if(!socket)r=std::min(r,radius-std::max(0.,chamfer-(height-h)));
            m.vertices.emplace_back(float(r*std::cos(angle)),float(r*std::sin(angle)),float(h));
            if(i){
                int a=(i-1)*n+j,b=(i-1)*n+(j+1)%n;
                m.indices.emplace_back(a,b,b+n);m.indices.emplace_back(a,b+n,a+n);
            }
        }
    }
    int cap=int(m.vertices.size());
    m.vertices.emplace_back(0,0,0);m.vertices.emplace_back(0,0,float(height));
    for(int j=0;j<n;++j){int k=(j+1)%n;
        m.indices.emplace_back(cap,k,j);m.indices.emplace_back(cap+1,n*steps+j,n*steps+k);}
    return m;
}
}