#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include <string>
#include <sstream>
#include <locale>
namespace Slic3r::GUI::PlusMasks {
// Surface coordinates are normalized, origin at the top left. No model-space
// coordinates or transient triangle indices are shared between tools.
struct Field {
    int w=0,h=0,nx=1,ny=1,threshold=128;
    double gapX=0,gapY=0,rotation=0,scale=1,x=0,y=0;
    bool invert=false, array=false;
    std::string surface;
    std::vector<unsigned char> data;
    bool valid()const {return w>0&&h>0&&w<=2048&&h<=2048&&data.size()==size_t(w*h);}
    static bool cell(double &q,int n,double gap){
        double stride=1+gap;
        q+=(n-1)*stride*.5;
        int idx=int(std::floor(q/stride));
        q-=idx*stride;
        return idx>=0&&idx<n&&q>=0&&q<1;
    }
    double sample(double u,double v)const{
        if(!valid())return 0;
        double a=rotation*.017453292519943295,c=std::cos(a),s=std::sin(a);
        double dx=u-.5-x,dy=v-.5-y;
        double i=(c*dx-s*dy)/scale,j=(s*dx+c*dy)/scale;
        i=i*(array?nx+(nx-1)*gapX:1)+.5;
        j=j*(array?ny+(ny-1)*gapY:1)+.5;
        if(!cell(i,array?nx:1,gapX)||!cell(j,array?ny:1,gapY))return 0;
        double t=data[int(j*h)*w+int(i*w)]/255.;
        return invert?1-t:t;
    }
    std::string encode()const{
        if(!valid())return {};
        std::ostringstream s;s.imbue(std::locale::classic());s.precision(17);
        s<<"UV1 "<<w<<' '<<h<<' '<<nx<<' '<<ny<<' '<<threshold<<' '<<gapX<<' '<<gapY<<' '<<rotation<<' '<<scale<<' '<<x<<' '<<y<<' '<<invert<<' '<<array<<' ';
        auto out=s.str();out.reserve(out.size()+data.size()*2);
        for(unsigned char p:data){out+=char('A'+(p>>4));out+=char('A'+(p&15));}
        if(!surface.empty())out+="|"+surface;
        return out;
    }
    static Field decode(const std::string &value){
        const auto sep=value.find('|');
        if(value.size()>41000000)return {};
        auto str=value.substr(0,sep);
        Field f;
        if(str.size()>8389000)return {};
        std::istringstream s(str);s.imbue(std::locale::classic());
        std::string ver;
        if(!(s>>ver>>f.w>>f.h>>f.nx>>f.ny>>f.threshold>>f.gapX>>f.gapY>>f.rotation>>f.scale>>f.x>>f.y>>f.invert>>f.array)||ver!="UV1"||s.get()!=' ')return {};
        if(f.w<1||f.w>2048||f.h<1||f.h>2048||f.nx<1||f.nx>40||f.ny<1||f.ny>40||f.threshold<1||f.threshold>255||
            !(f.scale>=.01&&f.scale<=10&&std::abs(f.rotation)<=360&&std::abs(f.x)<=2&&std::abs(f.y)<=2&&f.gapX>=0&&f.gapX<=5&&f.gapY>=0&&f.gapY<=5))return {};
        size_t pos=size_t(s.tellg());
        if(pos>str.size()||str.size()-pos!=size_t(2*f.w*f.h))return {};
        f.data.reserve(f.w*f.h);
        while(pos<str.size()){
            int a=str[pos++]-'A',b=str[pos++]-'A';
            if(a<0||b<0||a>15||b>15)return {};
            f.data.push_back((a<<4)|b);
        }
        if(sep!=std::string::npos)f.surface=value.substr(sep+1);
        return f;
    }
};
}
