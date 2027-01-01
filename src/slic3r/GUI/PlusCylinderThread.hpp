#pragma once
#include "PlusThreadProfiles.hpp"
namespace Slic3r::GUI::PlusThreads {
// A thread replaces just the side strip. Both cap boundaries retain their original
// indices. Never infer a bore from a projected outline or a bounding box.
struct Fit {
    // All radii in mm. Tolerance is the gap on one side at matching phases.
    double root,depth,clearance;
    double minor(bool bore)const{return root+(bore?clearance:0.);}
    double major(bool bore)const{return minor(bore)+depth;}
    static Fit fromBlanks(double shaftDiameter,double boreDiameter,const Profile& p){
        // Share the change between both blanks. This also preserves the
        // original profile when the shaft is two thread depths larger.
        return {(shaftDiameter+boreDiameter)*.25-.5*p.depth,p.depth,p.tolerance};
    }
};
struct Cylinder {
    Vec3d center,axis,x,y;
    double radius=0,span=0;
    bool bore=false;
    std::vector<int> start,end;
    std::vector<double> angles;
    std::vector<unsigned char> side;
    bool fit(const indexed_triangle_set& m,const PlusEdge::Chain& chain){
        *this=Cylinder{};
        const int n=int(chain.size());
        if(n<12||n>8192||chain.front().a!=chain.back().b)return false;
        auto at=[&](int i)->Vec3d{return m.vertices[i].cast<double>();};
        for(auto& e:chain)start.push_back(e.a);
        Vec3d a=at(start[0]),b=at(start[n/3])-a,c=at(start[2*n/3])-a;
        Vec3d normal=b.cross(c);
        if(normal.squaredNorm()<1.e-12)return false;
        center=a+(b.squaredNorm()*c.cross(normal)+c.squaredNorm()*normal.cross(b))/(2*normal.squaredNorm());
        radius=(a-center).norm();
        if(!std::isfinite(radius)||radius<.25)return false;
        const double eps=std::max(.00025,radius*.00005);
        axis=normal.normalized();
        auto& e=chain.front();
        Vec3d flat=std::abs(axis.dot(e.n))>std::abs(axis.dot(e.m))?e.n:e.m;
        if(std::abs(axis.dot(flat))<.99999)return false;
        if(axis.dot(flat)>0)axis=-axis;
        x=(a-center).normalized();y=axis.cross(x);
        auto height=[&](int i){return (at(i)-center).dot(axis);};
        auto onWall=[&](int i){return std::abs((at(i)-center-height(i)*axis).norm()-radius)<eps;};
        double winding=0;
        for(int i=0;i<n;++i){
            if(!onWall(start[i])||std::abs(height(start[i]))>eps)return false;
            Vec3d r=at(start[i])-center,s=at(start[(i+1)%n])-center;
            double da=std::atan2(axis.dot(r.cross(s)),r.dot(s));
            if(std::abs(da)>.53||std::abs(da)<1.e-7||da*winding<0)return false;
            winding+=da;angles.push_back(std::atan2(r.dot(y),r.dot(x)));
        }
        if(std::abs(std::abs(winding)-2*PI)>.0001)return false;
        auto normals=its_face_normals(m);
        int seed=-1;
        for(int i=0;i<int(m.indices.size())&&seed<0;++i){
            const auto& f=m.indices[i];
            for(int j=0;j<3;++j)if(f[j]==start.front()&&(f[(j+1)%3]==start[1]||f[(j+2)%3]==start[1])
                &&std::abs(normals[i].cast<double>().dot(axis))<.001)seed=i;
        }
        if(seed<0)return false;
        bore=normals[seed].cast<double>().dot(x)<0;
        auto neighbors=its_face_neighbors(m);
        std::vector<int> queue{seed};
        side.resize(m.indices.size());side[seed]=1;
        for(size_t k=0;k<queue.size();++k){
            const int i=queue[k];
            for(int j=0;j<3;++j){
                int v=m.indices[i][j],next=neighbors[i][j];
                if(next<0||height(v)<-eps||!onWall(v))return false;
                span=std::max(span,height(v));
                if(!side[next]&&std::abs(normals[next].cast<double>().dot(axis))<.001){
                    side[next]=1;queue.push_back(next);
                }
            }
        }
        if(span<.9)return false;
        std::set<int> endRing;
        int nearCount=0,farCount=0;
        for(int i:queue)for(int j=0;j<3;++j)if(!side[neighbors[i][j]]){
            int p=m.indices[i][j],q=m.indices[i][(j+1)%3];
            if(std::abs(height(p))<eps&&std::abs(height(q))<eps)++nearCount;
            else if(std::abs(height(p)-span)<eps&&std::abs(height(q)-span)<eps){endRing.insert(p);++farCount;}
            else return false;
        }
        if(nearCount!=n||farCount!=n||int(endRing.size())!=n)return false;
        for(int p:start){
            Vec3d desired=at(p)+axis*span;
            auto hit=std::find_if(endRing.begin(),endRing.end(),[&](int i){return (at(i)-desired).norm()<2*eps;});
            if(hit==endRing.end())return false;
            end.push_back(*hit);endRing.erase(hit);
        }
        return true;
    }
    indexed_triangle_set cut(const indexed_triangle_set& m,const Profile& p,double length,double root=-1.)const{
        indexed_triangle_set out;
        const bool fitMode=root>=0;
        if(!fitMode)root=bore?radius:radius-p.depth;
        const double base=root+(bore?p.tolerance:0.);
        const double entry=base+(bore?p.depth:0.);
        if(!std::isfinite(base)||base<=.01||side.size()!=m.indices.size())return out;
        const int n=int(start.size()),steps=int(std::ceil(20*length/p.pitch));
        if(steps<30||steps>1201||n*steps>1000000||length>span+1.e-5||p.depth>=.45*radius)return out;
        out.vertices=m.vertices;
        for(size_t i=0;i<m.indices.size();++i)if(!side[i])out.indices.push_back(m.indices[i]);
        auto prev=start;
        const bool flip=(axis.dot(x.cross((m.vertices[start[1]].cast<double>()-center)))<0)!=bore;
        const bool full=span-length<.0001;
        const double flank=bore&&p.align?p.tolerance/p.depth*(.46-.5*p.crest):0.;
        // Open the entrance at the major bore / minor shaft diameter so
        // the unchanged cap cannot form a lip across the first turn.
        for(int j=0;j<n;++j){
            double r=entry;
            Vec3d radial=x*std::cos(angles[j])+y*std::sin(angles[j]);
            out.vertices[start[j]]=(center+r*radial).cast<float>();
            if(fitMode&&full&&bore)out.vertices[end[j]]=(center+span*axis+r*radial).cast<float>();
        }
        for(int i=1;i<=steps+int(!full);++i){
            double z=length*i/steps;
            std::vector<int> row;
            if(i==steps+int(!full))row=end;
            else for(double angle:angles){
                double turn=z/p.pitch-angle/(2*PI)-flank-p.trim/360.;
                double tooth=std::clamp((.46-std::abs(turn-std::round(turn)))/(.46-.5*p.crest),0.,1.);
                double r=base+p.depth*tooth;
                const double lead=std::min(double(p.chamfer),length*.4);
                if(lead>0&&z<lead){
                    double limit=entry+(bore?-1.:1.)*p.depth*z/lead;
                    r=bore?std::max(r,limit):std::min(r,limit);
                }
                // A through bore needs room for the full crest at its exit.
                const double exitRadius=fitMode&&full&&bore?entry:radius;
                double blend=std::clamp((length-z)/(.25*p.pitch),0.,1.);
                r=exitRadius+(r-exitRadius)*blend;
                row.push_back(int(out.vertices.size()));
                out.vertices.emplace_back((center+axis*z+r*(x*std::cos(angle)+y*std::sin(angle))).cast<float>());
            }
            for(int j=0;j<n;++j){
                int a=j,b=(j+1)%n;if(flip)std::swap(a,b);
                out.indices.emplace_back(prev[a],prev[b],row[b]);
                out.indices.emplace_back(prev[a],row[b],row[a]);
            }
            prev.swap(row);
        }
        return out;
    }
};
}
