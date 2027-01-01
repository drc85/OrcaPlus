#pragma once
#include "libslic3r/Point.hpp"
#include <vector>
#include <algorithm>
#include <cmath>

namespace Slic3r::GUI::PlusCurve {
// Each knot contains the anchor and its two absolute cubic control points.
using Path = std::vector<double>;
inline Vec2d at(const Path& v,int i){return {v[i],v[i+1]};}
inline void set(Path& v,int i,const Vec2d& p){v[i]=p.x();v[i+1]=p.y();}
inline void append(Path& v,const Vec2d& a,const Vec2d& in,const Vec2d& out){
    v.insert(v.end(),{a.x(),a.y(),in.x(),in.y(),out.x(),out.y()});
}
inline bool curved(const Path& v,int i){
    return (at(v,i+2)-at(v,i)).squaredNorm()+(at(v,i+4)-at(v,i)).squaredNorm()>1.e-16;
}
inline Vec2d eval(const Path& v,int i,double t){
    int j=(i+6)%int(v.size());double u=1-t;
    return at(v,i)*(u*u*u)+at(v,i+4)*(3*u*u*t)+at(v,j+2)*(3*u*t*t)+at(v,j)*(t*t*t);
}
inline void toggle(Path& v,int i){
    int n=int(v.size());
    Vec2d a=at(v,i),prev=at(v,(i+n-6)%n),next=at(v,(i+6)%n);
    Vec2d h=Vec2d::Zero();
    if(!curved(v,i)&&(next-prev).squaredNorm()>1.e-16)
        h=(next-prev).normalized()*std::min((a-prev).norm(),(next-a).norm())/3.;
    set(v,i+2,a-h);set(v,i+4,a+h);
}
// Project onto the nearest cubic, then subdivide with de Casteljau.
inline int insert(Path& v,const Vec2d& cursor,double tolerance,bool closed=true){
    int n=int(v.size()),edge=-1;
    double best=tolerance*tolerance,t=0;
    for(int k=0;k<n-(closed?0:6);k+=6){
        Vec2d a=at(v,k);
        for(int s=1;s<=32;++s){
            Vec2d b=eval(v,k,s/32.),d=b-a;
            double f=std::clamp((cursor-a).dot(d)/std::max(1.e-20,d.squaredNorm()),0.,1.);
            double dist=(cursor-a-f*d).squaredNorm();
            if(dist<best){best=dist;edge=k;t=(s-1+f)/32.;}
            a=b;
        }
    }
    if(edge<0||t<=1.e-5||t>=.99999)return -1;
    int j=(edge+6)%n;
    auto mix=[t](Vec2d a,Vec2d b)->Vec2d{return (1-t)*a+t*b;};
    Vec2d a=at(v,edge),b=at(v,edge+4),c=at(v,j+2),d=at(v,j);
    Vec2d ab=mix(a,b),bc=mix(b,c),cd=mix(c,d),in=mix(ab,bc),out=mix(bc,cd),p=mix(in,out);
    if((a-b).squaredNorm()+(d-c).squaredNorm()<1.e-16)in=out=p;
    set(v,edge+4,ab);set(v,j+2,cd);
    v.insert(v.begin()+edge+6,{p.x(),p.y(),in.x(),in.y(),out.x(),out.y()});
    return edge/6+1;
}

// Polar sections use the same cubic knots as imported outlines. Bake just the
// editable arc to the radial samples consumed by both preview and final mesh.
inline bool radii(const Path& v,double sweep,bool closed,std::vector<double>& values){
    const int n=int(values.size()),end=int(v.size())-(closed?0:6);
    if(end<6||n<2)return false;
    std::vector<double> out(n,0.);
    for(int k=0;k<end;k+=6){
        Vec2d p=at(v,k);
        for(int s=1;s<=48;++s){
            Vec2d q=eval(v,k,s/48.),d=q-p;
            double a=std::atan2(p.y(),p.x()),b=std::atan2(q.y(),q.x());
            if(a<0)a+=2*3.141592653589793;
            if(b<0)b+=2*3.141592653589793;
            if(b<a-3.141592653589793)b+=2*3.141592653589793;
            if(a>b+3.141592653589793)a-=2*3.141592653589793;
            double step=sweep/(closed?n:n-1);
            int lo=int(std::ceil(std::min(a,b)/step-1.e-7)),hi=int(std::floor(std::max(a,b)/step+1.e-7));
            for(int j=lo;j<=hi;++j){
                if(!closed&&(j<0||j>=n))continue;
                double x=std::cos(j*step),y=std::sin(j*step),den=x*d.y()-y*d.x();
                if(std::abs(den)<1.e-12)continue;
                double r=(p.x()*d.y()-p.y()*d.x())/den;
                auto& slot=out[(j+n)%n];slot=std::max(slot,r);
            }
            p=q;
        }
    }
    for(double r:out)if(r<.03||r>2||!std::isfinite(r))return false;
    values.swap(out);return true;
}
}
