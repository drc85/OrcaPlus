#pragma once
#include <map>
#include "PlusMaskField.hpp"
#include "libslic3r/TriangleMesh.hpp"
namespace Slic3r::GUI {
struct PlusCreatorSection {
    static constexpr int N=192;
    int lobes=8,shape=0,symmetry=0,seed=1;
    double depth=7,soft=0;
    bool straight=false,uniform=false;
    std::vector<double> contour,drawn=std::vector<double>(N,.8),radii;
    bool sampleSvg(){
        radii.clear();
        if(shape!=3)return true;
        if(contour.size()<12||contour.size()%6)return false;
        // A radial loft needs exactly one intersection per ray. Keep the
        // original unrestricted SVG pipeline for linked sections.
        std::vector<Vec2d> loop;
        auto xy=[&](size_t k){return Vec2d(contour[k],contour[k+1]);};
        for(size_t i=0;i<contour.size();i+=6){
            size_t j=(i+6)%contour.size();
            for(int k=0;k<32;++k){
                double t=k/32.,u=1-t;
                Vec2d p=u*u*u*xy(i)+3*u*u*t*xy(i+4)+3*u*t*t*xy(j+2)+t*t*t*xy(j);
                if(loop.empty()||(p-loop.back()).norm()>1.e-7)loop.push_back(p);
            }
        }
        if(loop.size()<3)return false;
        double area=0;
        auto cross=[](const Vec2d& a,const Vec2d& b){return a.x()*b.y()-a.y()*b.x();};
        for(size_t i=0;i<loop.size();++i)area+=cross(loop[i],loop[(i+1)%loop.size()]);
        if(area<0)std::reverse(loop.begin(),loop.end());
        constexpr int count=4096;
        std::vector<double> r(count,0);
        double total=0;
        for(size_t i=0;i<loop.size();++i){
            auto a=loop[i],b=loop[(i+1)%loop.size()];
            double det=cross(a,b);
            if(det<=0)return false;
            double begin=std::atan2(a.y(),a.x())*count/(2*PI);
            double span=std::atan2(det,a.dot(b))*count/(2*PI);total+=span;
            for(int k=int(std::ceil(begin));k<begin+span+1.e-9;k++){
                double angle=k*2*PI/count;
                double length=det/cross(Vec2d(std::cos(angle),std::sin(angle)),b-a);
                if(!(length>0&&std::isfinite(length)))return false;
                r[(k+count)%count]=length;
            }
        }
        if(std::abs(total-count)>.01||std::find(r.begin(),r.end(),0.)!=r.end())return false;
        radii.swap(r);return true;
    }
    double factor(double a)const{
        if(shape==3&&!radii.empty()){
            double f=a/(2*PI);f=(f-std::floor(f))*radii.size();
            size_t i=size_t(f)%radii.size();
            return radii[i]+(radii[(i+1)%radii.size()]-radii[i])*(f-std::floor(f));
        }
        if(shape==5){
            int copies=symmetry==0?1:symmetry==1?2:symmetry==2?4:1;
            double f=a*copies/(2*PI);f-=std::floor(f);
            if(symmetry<2)f=1-std::abs(2*f-1);
            double j=f*(symmetry<2?N-1:N);
            int k=int(j)%N;
            return drawn[k]+(drawn[(k+1)%N]-drawn[k])*(j-int(j));
        }
        if(shape==6){
            double t=a*(uniform?3:1);
            return .8+.10*std::cos(t*3+seed)+.06*std::sin(t*5+seed*.7)+.035*std::cos(t*2+seed*.3);
        }
        if(shape==1){
            double h=PI/std::max(3,lobes);
            return soft+(1-soft)*std::cos(h)/std::cos(std::remainder(a,2*h));
        }
        return shape==2?1-depth*.005*(1-(straight?2*std::abs(std::remainder(lobes*a,2*PI))/PI-1:std::cos(lobes*a))):1.;
    }
};
struct PlusVaseGeometry : PlusCreatorSection {
    double lidMM=0.;
    bool linked=true,lowerCreated=false;
    const char* bottomReason()const{
        if(shape==4)return "Cylinder uses one constant section. Choose Round for a loft.";
        if(shape==3&&contour.empty())return "Load a closed top SVG before editing Bottom.";
        if(shape==3&&radii.empty())return "The top SVG must cross each ray from its center exactly once.";
        return nullptr;
    }
    bool independent()const{return !linked&&!bottomReason();}
    PlusCreatorSection lower;
    double bottomRotation=0;
    double sectionRadius(double angle,double t)const{
        double top=factor(angle);
        if(!independent())return top;
        double blend=t*t*(3-2*t);
        return blend*top+(1-blend)*lower.factor(angle-bottomRotation*PI/180.);
    }

    struct Knot {double z,r,slope=0;bool smooth=true;double leftSlope=0,rightSlope=0;bool split=false;};
    std::vector<Knot> profile{{0,.60},{.36,1.},{.78,.37},{1,.50}};
    double radiusAt(double z)const{
        size_t i=1;
        while(i+1<profile.size()&&profile[i].z<z)++i;
        const auto& a=profile[i-1];const auto& b=profile[i];
        double d=b.z-a.z,t=(z-a.z)/d,u=1-t;
        double c1=a.r+(a.smooth?a.slope*d:b.r-a.r)/3;
        double c2=b.r-(b.smooth?b.slope*d:b.r-a.r)/3;
        auto tangent=[&](size_t k){
            if(profile[k].slope!=0||k==0||k+1==profile.size())return profile[k].slope;
            double left=(profile[k].r-profile[k-1].r)/(profile[k].z-profile[k-1].z);
            double right=(profile[k+1].r-profile[k].r)/(profile[k+1].z-profile[k].z);
            return left*right<=0?0.:2*left*right/(left+right);
        };
        if(a.smooth)c1=a.r+(a.split?a.rightSlope:tangent(i-1))*d/3;
        if(b.smooth)c2=b.r-(b.split?b.leftSlope:tangent(i))*d/3;
        double curve=u*u*u*a.r+3*t*u*u*c1+3*t*t*u*c2+t*t*t*b.r;
        return std::clamp((1-profileSmooth)*(a.r+t*(b.r-a.r))+profileSmooth*curve,.04,1.);
    }
    double height=120,diameter=86,twist=0,wall=2.0,relief=1.;
    int cells=12;
    bool hollow=false,voronoi=false,perforate=false;
    double rimTopMM=0,rimBottomMM=0,web=.22,holesTop=100,holesBottom=100;
    std::vector<Knot> cylinderProfile;
    int quality=1,pattern=0,repeat=16,effect=0,transform=0;
    int strips=36,facets=12,subdiv=1,texW=0,texH=0;
    double floorMM=1.6,holeMM=8,holeX=0,holeY=0,amount=1,cycles=8,turn=0,phase=0,
           fadeTop=10,fadeBottom=10,capTop=0,capBottom=0,stripSize=1,stripTwist=0,
           texDepth=.6,texRepeat=3,texRows=2,texAngle=0,texOffset=0,profileSmooth=1;
    bool hole=false,applyProcess=false,invert=false,doubleStrip=false,texture=false;
    std::vector<unsigned char> pixels;
    bool bottom=true;
    double bevel=0,texShiftY=0,texScale=1,stripWidth=1;
    int mapping=0,blur=0;
    std::vector<unsigned char> original;
    void smoothTexture(){
        pixels=original;
        if(!texW||!texH||pixels.empty())return;
        auto work=pixels;
        for(int pass=0;pass<blur;++pass){
            for(int y=0;y<texH;++y)for(int x=0;x<texW;++x){
                int j=y*texW+x;
                work[j]=(pixels[y*texW+(x+texW-1)%texW]+2*pixels[j]+pixels[y*texW+(x+1)%texW]+2)/4;
            }
            for(int y=0;y<texH;++y)for(int x=0;x<texW;++x){
                int j=y*texW+x;
                pixels[j]=(work[(y+texH-1)%texH*texW+x]+2*work[j]+work[(y+1)%texH*texW+x]+2)/4;
            }
        }
    }
    double distanceGap(double u,double t)const{
        double x=(u-std::floor(u))*cells,y=t*cells,first=100,second=100;
        for(int i=int(x)-2;i<=int(x)+2;++i)for(int j=int(y)-2;j<=int(y)+2;++j){
            unsigned hash=unsigned((i+cells)%cells)*2654435761u+unsigned(j)*2246822519u;
            hash=(hash^(hash>>16))*3266489917u;hash^=hash>>16;
            double dx=x-i-.1-.8*(hash&65535)/65535.,dy=y-j-.1-.8*(hash>>16)/65535.;
            double d=dx*dx+dy*dy;
            if(d<first){second=first;first=d;}else if(d<second)second=d;
        }
        return std::sqrt(second)-std::sqrt(first);
    }
    double wave(double u,double t)const{
        const double x=2*PI*(repeat*u+turn*t/360.+phase/360.),y=2*PI*cycles*t;
        double a=std::cos(x),b=std::cos(y);
        auto bump=[](double i,double j){return std::sqrt(std::max(0.,1-4*(i*i+j*j)));};
        double X=x/(2*PI),Y=y/(2*PI),dx=std::remainder(X,1.),dy=std::remainder(Y,1.);
        switch(pattern){
        case 1:return a;
        case 2:return std::tanh(3*a);
        case 3:return 1-2*std::min(1.,std::abs(dx)+std::abs(dy));
        case 4:return std::cos(y+phase*PI/180);
        case 5:return std::cos(y+1.6*std::sin(x));
        case 6:return std::cos(x+1.6*std::sin(y));
        case 7:return bump(dx,dy);
        case 8:return bump(std::remainder(X+.5*std::round(Y),1.),dy);
        case 9:return 1-4*std::abs(dx);
        case 10:{
            double h=std::abs(std::remainder(X+.5*std::round(Y),1.));
            return std::clamp((std::max(h,.5*h+.75*std::abs(dy))-.42)*12.,0.,1.);
        }
        case 11:return std::pow(std::max({std::abs(a),std::abs(std::cos(.5*x+y)),std::abs(std::cos(.5*x-y))}),16.);
        case 12:return .5*(std::cos(x+y+2*b)+std::cos(x-y-2*b));
        case 13:return std::max(0.,1-5*distanceGap(u+phase/360.+turn*t/360.,t));
        default:return 0;
        }
    }
    std::array<int,5> order{{3,4,5,8,6}};
    bool reverseLine=false,paint=false;
    struct Paint {
        PlusMasks::Field field;
        bool skipStrip=false,skipPattern=false,skipTwist=false,skipTexture=false,skipWave=false;
        double depth=1,transition=0;
        int mode=0;
        // Relief, colour and saved masks use the same texel centres and edge coverage.
        // Wrap the cylindrical seam, but never interpolate into a gap or the next tile.
        static double sample(const PlusMasks::Field& f,double u,double t){
            if(!f.valid())return 0.;
            u-=std::floor(u);
            double v=std::clamp(1.-t,0.,1.);
            const bool wrap=!f.array&&f.rotation==0&&f.scale==1&&f.x==0&&f.y==0;
            if(!wrap){
                const double a=f.rotation*PI/180.,c=std::cos(a),s=std::sin(a);
                const double dx=u-.5-f.x,dy=v-.5-f.y;
                u=(c*dx-s*dy)/f.scale*(f.array?f.nx+(f.nx-1)*f.gapX:1)+.5;
                v=(s*dx+c*dy)/f.scale*(f.array?f.ny+(f.ny-1)*f.gapY:1)+.5;
                if(!PlusMasks::Field::cell(u,f.array?f.nx:1,f.gapX)||
                   !PlusMasks::Field::cell(v,f.array?f.ny:1,f.gapY))return 0.;
            }
            double x=u*f.w-.5,y=std::clamp(v*f.h-.5,0.,double(f.h-1));
            if(!wrap)x=std::clamp(x,0.,double(f.w-1));
            int left=int(std::floor(x)),top=int(y);
            x-=left;
            if(left<0)left+=f.w;
            const int right=(left+1==f.w)?0:left+1;
            auto row=[&](int j){return (1-x)*f.data[j*f.w+left]+x*f.data[j*f.w+right];};
            const double value=((1-(y-top))*row(top)+(y-top)*row(std::min(top+1,f.h-1)))/255.;
            return f.invert?1.-value:value;
        }
        static double coverage_at(const PlusMasks::Field& f,double u,double t,double transition){
            const double center=sample(f,u,t);
            if(!transition)return center;
            const double a=transition*.01;
            return (4*center+sample(f,u-a,t)+sample(f,u+a,t)+sample(f,u,t-a)+sample(f,u,t+a))/8;
        }
        double coverage(double u,double t)const{
            return coverage_at(field,u,t,transition);
        }
    } ink;
    bool useColor=false;
    int maskLink=0,filament=1;
    Paint material;
    void removePaint(){
        if(maskLink==1)material.field=ink.field;
        maskLink=0;paint=false;ink={};
    }
    void removeColor(){
        if(maskLink==2)ink.field=material.field;
        maskLink=0;useColor=false;material={};
    }
    double maskCoordinate(double u,double t,int id)const{
        if(!transform||std::find(order.begin(),order.end(),id)>std::find(order.begin(),order.end(),6))return u;
        if(paint&&ink.skipTwist&&id==8)return u;
        double amount=paint&&ink.skipTwist?1-ink.coverage(u,t):1.;
        u-=twist*t/360.*amount;
        return u-std::floor(u);
    }
    bool supportsFacets()const{return !perforate&&(shape!=3||independent());}
    // Authored UVs are collected in the same pass and same triangle order as the mesh.
    // These are never inferred from the final object's bounding box.
    struct Skin {int n=0,rows=0;
        std::vector<double> stripU;
        double coord(int i,int j)const{
            return stripU.empty()?double(i)/n:stripU[j*n+i%n]+double(i/n);
        }
        template<class Fn> void visit(Fn fn)const{
            for(int j=0;j<rows;++j)for(int i=0;i<n;++i){
                int idx=2*(j*n+i);
                auto wrap=[](double u){return u-std::floor(u);};
                double sum=coord(i,j)+coord(i+1,j+1);
                fn(idx,wrap((sum+coord(i+1,j))/3.),(j+1./3)/rows);
                fn(idx+1,wrap((sum+coord(i,j+1))/3.),(j+2./3)/rows);
            }
        }
    };

    double rib(double u,double t)const{
        const double a=2*PI*u,b=stripTwist*t*PI/180;
        auto line=[&](double phase){
            if(effect==4){
                double d=std::abs(std::remainder(phase/(2*PI),1.));
                return d<std::min(.48,.24*stripWidth)?1.:0.;
            }
            return std::pow(.5+.5*std::cos(phase),4/stripWidth);
        };
        double x=strips*(a+b);
        if(!doubleStrip)return line(x);
        if(!reverseLine&&effect==1)return line(x)*(1-std::pow(.5+.5*std::cos(x),16));
        return std::max(line(x-.68),line(strips*(a+(reverseLine?-b:b))+.68));
    }
    double textureSample(double q,double t,double radius)const{
                double angle=q*2*PI;
                double x=q,y=1-t;
                if(mapping==1){
                    double k=std::floor(4*q+.5);
                    x=(k+.5*std::tan(angle-k*PI/2))/4;
                }else if(mapping==2){

                    x=.5+radius*std::cos(angle)/diameter;y=.5+radius*std::sin(angle)/diameter;
                }
                x=x*texRepeat/texScale+texAngle*t/360.+texOffset;
                y=y*texRows/texScale+texShiftY;
                x=(x-std::floor(x))*texW;y=(y-std::floor(y))*texH;
                int ix=int(x)%texW,iy=int(y)%texH;
                double fx=x-std::floor(x),fy=y-std::floor(y);
                auto row=[&](int j){return (1-fx)*pixels[j*texW+ix]+fx*pixels[j*texW+(ix+1)%texW];};
                return ((1-fy)*row(iy)+fy*row((iy+1)%texH))/255.;
    }
    double outer(double u,double t,double hard=-1)const{
        const double m=paint?ink.coverage(u,t):0;
        const double swirl=transform?twist*t/360.*(ink.skipTwist?1-m:1.):0.;
        double r=diameter*.5*radiusAt(t)*sectionRadius(2*PI*(u-swirl),t);
        auto fade=[](double dist,double length){
            if(dist<0)return 0.;
            double f=length>0?std::min(1.,dist/length):1.;
            return f*f*(3-2*f);
        };
        double weight=fade(t*100-capBottom,fadeBottom)*fade((1-t)*100-capTop,fadeTop);
        double value=0;
        bool beforeTwist=true;
        for(int id:order){
            if(id==6){beforeTwist=false;continue;}
            double q=u-(beforeTwist?swirl:0);
            q-=std::floor(q);
            if(id==3&&(effect==1||effect==4))
                value+=stripSize*(hard>=0?hard:rib(q,t))*(ink.skipStrip?1-m:1.);
            if(id==4&&pattern){
                bool skip=ink.skipPattern||(ink.skipWave&&(pattern==5||pattern==6));
                value+=amount*wave(q,t)*(skip?1-m:1.);
            }
            if(id==8&&paint&&ink.field.valid()){
                double c=ink.skipTwist?m:ink.coverage(q,t);
                value+=ink.depth*(ink.mode==0?c:ink.mode==1?-c:2*c-1);
            }
            if(id==5&&texture&&texW&&texH&&!pixels.empty()){
                value+=(ink.skipTexture?1-m:1.)*texDepth*(2*textureSample(q,t,r+weight*value)-1);
            }
        }
        return std::max(hollow?wall+.35:.35,r+weight*(invert?-value:value));
    }
    indexed_triangle_set buildSvg(bool preview,bool extrusion=false)const;
    indexed_triangle_set build(bool preview=false,Skin* skin=nullptr)const{
        if(shape==3&&!independent())return buildSvg(preview);
        if(independent()&&((shape==3&&radii.empty())||(lower.shape==3&&lower.radii.empty())))
            throw std::runtime_error("Loft requires one closed contour visible from the center.");
        indexed_triangle_set m;
        const bool low=effect==3;
        const int steps=quality==0?192:quality==1?320:512;
        int detail=std::max({pattern?repeat:0,(effect==1||effect==4)?strips:0,(shape==1||shape==2)?lobes:0,perforate?cells:0});
        int N=low?facets:std::clamp(std::max({steps,detail*14,int(diameter*2)})*subdiv,64,preview?std::min(640,240+100*subdiv):1600);
        if(independent()&&!low)N=std::max(N,std::min(preview?640:1600,lower.lobes*16));
        if(shape==1&&!low)N=(N/lobes)*lobes;
        int layers=low?std::max(5,facets/2):std::clamp(std::max({steps/2,int(height*1.25),pattern?int(cycles*16):0,
            perforate?cells*16:0,int(std::abs(twist)*detail/30)})*subdiv,48,preview?std::min(400,100+76*subdiv):960);
        if(effect==1||effect==4){
            // Resolve strip peaks and valleys even in the preview.
            int samples=preview?8:16;
            N=std::max(N,strips*samples);
            if(shape!=1)N=((N+strips-1)/strips)*strips;
            else N=((N+lobes-1)/lobes)*lobes;
            double turns=(std::abs(stripTwist)+(transform?std::abs(twist):0.))/360.;
            layers=std::max(layers,std::min(preview?384:960,int(std::ceil(turns*strips*samples))));
        }
        // Each rib owns two side vertices and two crown vertices. The
        // remaining columns subdivide the valley, independent of resolution.
        const bool hard=effect==4&&!(doubleStrip&&reverseLine&&stripTwist!=0)&&!(paint&&ink.skipTwist&&transform);
        const bool tracksTwist=transform&&std::find(order.begin(),order.end(),3)<std::find(order.begin(),order.end(),6);
        const int repeats=strips*(doubleStrip?2:1);
        const int per=std::max(6,(N+repeats-1)/repeats);
        if(hard)N=per*repeats;
        if(skin&&supportsFacets()){
            skin->n=N;skin->rows=layers;skin->stripU.clear();
            if(hard)skin->stripU.resize((layers+1)*N);
        }
        const double foot=bottom?std::min(floorMM,height*.45):0;
        const bool bore=hollow&&bottom&&hole;
        double smallest=1e9;
        int count=(layers+1)*N;
        m.vertices.reserve(count*(1+int(hollow))+2);
        for(int inner=0;inner<=int(hollow);++inner){
            int offset=inner*count;
            for(int z=0;z<=layers;++z){
                double h=hollow&&(inner||perforate)&&z>0?foot+(height-foot)*z/layers:height*z/layers;
                if(inner&&z==0)h=foot;
                if(lidMM>0 && (inner||(perforate&&z<layers)))h=foot+(height-lidMM-foot)*z/layers;
                if(hollow&&!inner&&!z)h=0;
                double t=h/height;
                for(int j=0;j<N;++j){
                    double u=double(j)/N,level=-1;
                    if(hard){
                        int k=j%per;
                        double half=std::clamp(.24*stripWidth,.04,.47);
                        double phase=(tracksTwist?twist:0.)-stripTwist;
                        // Tiny separation keeps caps triangulable even at zero relief.
                        constexpr double eps=.0002;
                        double x=k==0?-half-eps:k==1?-half:k==2?half:
                            half+eps+(1.-2*(half+eps))*double(k-3)/(per-3);
                        u=(j/per+x)/repeats+phase*t/360.;
                        if(skin&&!inner&&supportsFacets())skin->stripU[z*N+j]=u;
                        u-=std::floor(u);
                        level=(k==1||k==2)?1.:0.;
                    }
                    double a=2*PI*u;
                    double r=outer(u,t,level)-(inner?wall:0);
                    if(inner&&bottom&&bevel>0)r=std::max(.25,r-std::max(0.,bevel-(h-foot)));
                    if(z==0)smallest=std::min(smallest,r);
                    m.vertices.emplace_back(float(r*std::cos(a)),float(r*std::sin(a)),float(h));
                    if(z){
                        int i=offset+(z-1)*N+j,b=offset+(z-1)*N+(j+1)%N;
                        if(inner)std::swap(i,b);
                        m.indices.emplace_back(i,b,b+N);m.indices.emplace_back(i,b+N,i+N);
                    }
                }
                if(hard){
                    // Extrude the crown along the normal of its base chord.
                    // Keep the cap rings star-shaped for the floor fan.
                    for(int j=0;j<N;j+=per){
                        auto* q=&m.vertices[offset+z*N+j];
                        Vec2d a=q[0].head<2>().cast<double>(),b=q[3].head<2>().cast<double>();
                        Vec2d normal(b.y()-a.y(),a.x()-b.x());
                        if(normal.norm()<1.e-7)continue;
                        normal.normalize();
                        double rise=.5*((q[1].head<2>().cast<double>()-a).dot(normal)+(q[2].head<2>().cast<double>()-b).dot(normal));
                        if(std::abs(rise)<.0001||z==0||z==layers)continue;
                        // Do not let a deep rib intersect the corresponding inside wall.
                        if(hollow&&std::abs(rise)>=wall*.95&&(invert?!inner:inner))continue;
                        if(invert&&-rise>std::min(a.norm(),b.norm())*.4)continue;
                        q[1].head<2>()=(a+normal*rise).cast<float>();
                        q[2].head<2>()=(b+normal*rise).cast<float>();
                    }
                }
            }
        }
        if(perforate && hollow){
            // Clip the two skins at the same parametric contour. Share intersections
            // across adjacent triangles and stitch each exposed edge to its inner mate.
            std::vector<double> field(count);
            for(int i=0;i<count;++i){
                const int z=i/N;
                const double t=double(z)/layers;
                // Vary the aperture at each end independently. Leave the middle unchanged.
                const double amount=(t<.5?holesBottom:holesTop)*.01;
                const double w=std::max(0.,1.-std::min(t,1.-t)*3.);
                const double openness=1.+(amount-1.)*w*w*(3.-2.*w);
                const double wallZ=foot+(height-foot)*t;
                const double margin=std::min(wallZ-rimBottomMM,height-std::max(rimTopMM,lidMM)-wallZ);
                field[i]=(z<3||z>layers-3||margin<=0.)?1.:web-openness*distanceGap(double(i%N)/N,t);
                if(std::abs(field[i])<1e-5)field[i]=1e-5;
            }
            std::map<std::pair<int,int>,int> edges;
            auto mate=[count](int i){return i<count?i+count:i+1;};
            auto cut=[&](int a,int b){
                if(a>b)std::swap(a,b);
                auto [it,added]=edges.emplace(std::make_pair(a,b),int(m.vertices.size()));
                if(added){
                    const float t=float(field[a]/(field[a]-field[b]));
                    for(int offset:{0,count}){
                        Vec3f p=(1.f-t)*m.vertices[a+offset]+t*m.vertices[b+offset];
                        m.vertices.push_back(p);
                    }
                }
                return it->second;
            };
            auto original=std::move(m.indices);
            m.indices.clear();
            for(size_t n=0;n<original.size()/2;++n){
                const auto& tri=original[n];
                int polygon[4],size=0;
                for(int k=0;k<3;++k){
                    int a=tri[k],b=tri[(k+1)%3];
                    if(field[a]>0)polygon[size++]=a;
                    if((field[a]>0)!=(field[b]>0))polygon[size++]=cut(a,b);
                }
                for(int j=2;j<size;++j){
                    int a=polygon[0],b=polygon[j-1],c=polygon[j];
                    m.indices.emplace_back(a,b,c);
                    m.indices.emplace_back(mate(a),mate(c),mate(b));
                }
                for(int j=0;j<size;++j){
                    int a=polygon[j],b=polygon[(j+1)%size];
                    if(a>=2*count && b>=2*count){
                        m.indices.emplace_back(b,a,mate(a));
                        m.indices.emplace_back(b,mate(a),mate(b));
                    }
                }
            }
        }
        const int lid=int(m.vertices.size());
        if(hollow&&lidMM>0){
            m.vertices.emplace_back(0,0,float(height));
            m.vertices.emplace_back(0,0,float(height-lidMM));
        }
        auto finishTop=[&](int a,int b){
            if(lidMM>0){
                m.indices.emplace_back(lid,a,b);
                m.indices.emplace_back(lid+1,b+count,a+count);
            }else{m.indices.emplace_back(a,b,b+count);m.indices.emplace_back(a,b+count,a+count);}
        };
        if(hollow&&!bottom){
            for(int j=0;j<N;++j){
                int k=(j+1)%N,a=layers*N+j,b=layers*N+k;
                m.indices.emplace_back(j,k+count,k);m.indices.emplace_back(j,j+count,k+count);
                finishTop(a,b);
            }
            return m;
        }
        if(bore){
            if(std::hypot(holeX,holeY)+holeMM*.5>=smallest*std::cos(PI/N)-.1){
                if(!preview)throw std::runtime_error("Bottom hole exceeds the floor. Reduce diameter or offset.");
            }else{
                int start=int(m.vertices.size());
                for(int side=0;side<2;++side)for(int j=0;j<N;++j){
                    double angle=hard?std::atan2(m.vertices[j].y(),m.vertices[j].x()):2*PI*j/N;
                    m.vertices.emplace_back(float(holeX+holeMM*.5*std::cos(angle)),float(holeY+holeMM*.5*std::sin(angle)),float(side*foot));
                }
                // Join offset holes through a concentric ring inside the narrowest
                // radius, so the floor triangles never fan across concave lobes.
                int ring=start+2*N;
                double clearance=smallest-.025;
                for(int side=0;side<2;++side)for(int j=0;j<N;++j){
                    double angle=hard?std::atan2(m.vertices[side*count+j].y(),m.vertices[side*count+j].x()):2*PI*j/N;
                    m.vertices.emplace_back(float(clearance*std::cos(angle)),float(clearance*std::sin(angle)),float(side*foot));
                }
                for(int j=0;j<N;++j){
                    int k=(j+1)%N,i=start+j,l=start+k,a=layers*N+j,b=layers*N+k;
                    int r=ring+j,s=ring+k;
                    m.indices.emplace_back(j,s,k);m.indices.emplace_back(j,r,s);
                    m.indices.emplace_back(r,l,s);m.indices.emplace_back(r,i,l);
                    m.indices.emplace_back(i,l+N,l);m.indices.emplace_back(i,i+N,l+N);
                    m.indices.emplace_back(count+j,count+k,s+N);m.indices.emplace_back(count+j,s+N,r+N);
                    m.indices.emplace_back(r+N,s+N,l+N);m.indices.emplace_back(r+N,l+N,i+N);
                    finishTop(a,b);
                }
                return m;
            }
        }
        int base=int(m.vertices.size());
        m.vertices.emplace_back(0,0,0);m.vertices.emplace_back(0,0,float(hollow?foot:height));
        for(int j=0;j<N;++j){
            int k=(j+1)%N,a=layers*N+j,b=layers*N+k;
            m.indices.emplace_back(base,k,j);
            if(!hollow)m.indices.emplace_back(base+1,a,b);
            else{
                m.indices.emplace_back(base+1,count+j,count+k);
                finishTop(a,b);
            }
        }
        return m;
    }
};
}

#include "PlusVaseSvg.hpp"
