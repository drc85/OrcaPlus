// Shape study only. No path in this file is sent to the G-code writer.
struct Study {
    int mode=0;
    double spacing=7.5,height=2,width=1.6,angle=4,thread=.18,shape=0,twist=0,dip=5,foot=0;
    double speed=1.25,threadSpeed=50,flow=35,lift=.8,adapt=20,slow=15;
    double in=15,out=8,bottom=0,top=0;
    void defaults(int type){
        *this=Study{};mode=type;
        if(mode==2){spacing=5;width=60;speed=8;dip=100;foot=1;adapt=50;}
        if(mode==3){spacing=10;height=1;speed=threadSpeed=3;shape=100;dip=25;in=30;adapt=0;}
    }
    void render(const WallData& src,WallData& dest)const{
        dest={};dest.lo=src.lo;dest.hi=src.hi;
        if(!mode || !src.vertices)return;
        const double span=std::max(.01,double(src.hi.z()-src.lo.z()));
        double next=src.lo.z(),previousRadius=0,lastZ=next;
        int row=0;
        for(auto& line:src.paths){
            if(line.size()<3)continue;
            double z=line.front().z();
            if(z+1e-4<next)continue;
            const double level=100.*(z-src.lo.z())/span;
            const double fade=std::clamp(std::min((level-bottom)/std::max(.1,in),(100.-top-level)/std::max(.1,out)),0.,1.);
            if(level<bottom || level>100.-top){next=z+.05;dest.paths.push_back(line);dest.vertices+=line.size();continue;}
            std::vector<double> arc{0};
            for(size_t i=1;i<line.size();i++)arc.push_back(arc.back()+(line[i]-line[i-1]).head<2>().norm());
            const double length=arc.back();
            if(length<.1)continue;
            const double radius=length/(2*3.141592653589793);
            const double over=previousRadius?std::clamp((radius-previousRadius)/std::max(.1,z-lastZ),0.,1.):0.;
            previousRadius=radius;lastZ=z;
            const double pitch=spacing/(1.+over*adapt*.01);
            const int count=std::clamp(int(std::round(length/pitch)),2,2048);
            if(dest.vertices+count*32>1000000)break;
            auto& dst=dest.paths.emplace_back();
            const double offset=twist*(z-src.lo.z())/360.+(mode==1?std::tan(angle*3.141592653589793/180.)*(z-src.lo.z())/length:0.);
            auto point=[&](double cell,double dz,double shift=0.){
                double t=cell/count+offset;
                double u=(t-std::floor(t))*length;
                size_t k=std::min(arc.size()-1,size_t(std::upper_bound(arc.begin(),arc.end(),u)-arc.begin()));
                Vec3f p=line[k-1]+float((u-arc[k-1])/std::max(1e-9,arc[k]-arc[k-1]))*(line[k]-line[k-1]);
                if(shift>0){
                    Vec2f dir=(.5f*(src.lo+src.hi)-p).head<2>();
                    if(dir.norm()>.001)p.head<2>()+=dir.normalized()*float(shift);
                }
                p.z()=float(std::min(double(src.hi.z()),z+fade*dz));
                dst.push_back(p);
            };
            for(int j=0;j<count;j++){
                if(mode==1){
                    point(j,0);point(j,height+lift);point(j+.001,0);
                    for(int i=1;i<=8;i++){double f=i/8.;point(j+f,4*f*(1-f)*height*dip*.01);}
                }else if(mode==2){
                    const double round=.25*shape*.01;
                    point(j,0,over*foot);point(j,height*(1.-round));
                    point(j+.3*round,height*(1.-.3*round));point(j+round,height);
                    point(j+.5,height*(.85+.0015*dip));point(j+1.,height);point(j+1.,0,over*foot);
                }else{
                    for(int i=0;i<=24;i++){
                        const double f=i/24.,peak=1.-std::abs(2*f-1.);
                        double a=peak+(std::pow(std::sin(3.141592653589793*f),2)-peak)*shape*.01;
                        point(j+f+.5*(row%2),height*a*(1.+dip*.001),foot*over*(1.-a));
                    }
                }
            }
            dest.vertices+=dst.size();row++;
            next=z+std::max(.1,height*(mode==3?.5:1.));
        }
    }
};
