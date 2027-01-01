#pragma once
#include "libslic3r/AABBMesh.hpp"
#include "libslic3r/TriangleMesh.hpp"
#include <igl/marching_cubes.h>
#include <algorithm>
#include <cmath>

namespace Slic3r::GUI::PlusModelTools {
// Coordinates are in millimetres after instance and part transforms.
// The Voronoi skeleton is where three sites are equally close.
inline double latticeField(const Vec3d& p,double cell,double strut){
    const Vec3d q=p/cell;
    double a=100,b=100,c=100;
    for(int z=int(std::floor(q.z()))-1;z<=int(std::floor(q.z()))+1;++z)
    for(int y=int(std::floor(q.y()))-1;y<=int(std::floor(q.y()))+1;++y)
    for(int x=int(std::floor(q.x()))-1;x<=int(std::floor(q.x()))+1;++x){
        unsigned h=x*73856093u ^ y*19349663u ^ z*83492791u;
        h^=h>>16;h*=0x7feb352du;h^=h>>15;h*=0x846ca68bu;h^=h>>16;
        Vec3d seed(x+.25+(h&255)/510.,y+.25+((h>>8)&255)/510.,z+.25+((h>>16)&255)/510.);
        double d=(seed-q).squaredNorm();
        if(d<a){c=b;b=a;a=d;}else if(d<b){c=b;b=d;}else if(d<c)c=d;
    }
    return cell*(std::sqrt(c)-std::sqrt(a))-.65*strut;
}
// Distance to the bisectors of the nearest site, sampled at the *outer*
// surface so that the cell openings continue through the full wall.
inline double voronoiWeb(const Vec3d& surface,double cell,double width){
    const Vec3d q=surface/cell;
    const Eigen::Vector3i center=q.array().floor().cast<int>();
    Vec3d sites[27];
    int count=0,nearest=0;
    double best=1.e30;
    for(int z=center.z()-1;z<=center.z()+1;++z)
    for(int y=center.y()-1;y<=center.y()+1;++y)
    for(int x=center.x()-1;x<=center.x()+1;++x){
        unsigned h=x*73856093u ^ y*19349663u ^ z*83492791u;
        h^=h>>16;h*=0x7feb352du;h^=h>>15;h*=0x846ca68bu;h^=h>>16;
        sites[count]=Vec3d(x+.2+(h&255)/425.,y+.2+((h>>8)&255)/425.,z+.2+((h>>16)&255)/425.)-q;
        const double d=sites[count].squaredNorm();
        if(d<best){nearest=count;best=d;}
        ++count;
    }
    double edge=2.;
    for(int i=0;i<count;++i)if(i!=nearest)
        edge=std::min(edge,(sites[i].squaredNorm()-best)/((sites[i]-sites[nearest]).norm()*2.));
    return width*.5-cell*edge;
}
inline double boxWeb(const Vec3d& p,const Vec3d& size,double wall,double cell,double width){
    const Vec3d room=p.cwiseMin(size-p);
    Eigen::Index axis;
    const double depth=room.minCoeff(&axis);
    double d=std::min(depth,wall-depth);
    if(d < -width)return d;
    const int u=(axis+1)%3,v=(axis+2)%3;
    // Keep a connected frame around all twelve edges. Centre the site
    // plane in a cell so opposite sites cannot form a sheet across a face.
    const double border=std::max(wall,width)+width*.5-std::min(room[u],room[v]);
    const double plane=(axis*2+(p[axis]>size[axis]*.5?1:0))*5.+.5;
    const double web=voronoiWeb(Vec3d(p[u],p[v],plane*cell),cell,width);
    return std::min(d,std::max(border,web));
}
inline double shellPitch(const Vec3d& size,double wall,double width){
    if(!(width>0 && wall>0))return 1.e30;
    // Cap the total voxel count, not the longest axis of a thin part.
    double step=std::min(wall,width)*.26;
    while ((size.array()/step+4.).prod()>12000000.)step*=1.04;
    return step;
}
inline indexed_triangle_set cavity(const TriangleMesh& mesh,double thickness,double bevel=0,double cell=0,double strut=1.6,bool perforate=false){
    const auto box=mesh.bounding_box();
    if(!(thickness>0)||box.size().minCoeff()<=2*thickness||its_num_open_edges(mesh.its))return {};
    const bool isBox=std::abs(std::abs(its_volume(mesh.its))-box.size().prod())<box.size().prod()*1.e-6;
    if(isBox&&bevel==0&&cell<=0){
        Vec3d size=box.size()-Vec3d::Constant(2*thickness);
        auto inner=its_make_cube(size.x(),size.y(),size.z());
        for(auto& p:inner.vertices)p+=(box.min+Vec3d::Constant(thickness)).cast<float>();
        return inner;
    }
    bevel=std::min(bevel,box.size().minCoeff()*.5-thickness);
    const double pitch=cell>0?shellPitch(box.size(),thickness,strut):std::max(box.size().maxCoeff()/150.,thickness*.28);
    if(cell>0&&(strut<2*pitch||thickness<2*pitch||strut>=cell*.5))return {};
    if(pitch>thickness*1.6)return {};
    Eigen::Vector3i n=(box.size()/pitch).array().ceil().cast<int>().matrix()+Eigen::Vector3i::Constant(3);
    const Vec3d origin=box.min-Vec3d::Constant(pitch*.9713);
    Eigen::MatrixXd grid(n.prod(),3),v;
    Eigen::MatrixXi f;
    Eigen::VectorXd field(n.prod());
    AABBMesh tree(mesh,true);
    for(int y=0;y<n.y();++y)for(int x=0;x<n.x();++x){
        Vec3d p=origin+Vec3d(x*pitch,y*pitch,0);
        auto hits=tree.query_ray_hits(p,Vec3d::UnitZ());
        std::sort(hits.begin(),hits.end(),[](auto& a,auto& b){return a.distance()<b.distance();});
        size_t k=0;
        bool inside=false;
        for(int z=0;z<n.z();++z){
            int index=x+n.x()*(y+n.y()*z);
            p.z()=origin.z()+z*pitch;
            while(k<hits.size()&&hits[k].distance()<=z*pitch){
                if(hits[k].is_hit())inside=hits[k].normal().z()<0;
                ++k;
            }
            grid.row(index)=p.transpose();
            if(perforate){
                double value;
                if(isBox){
                    value=boxWeb(p-box.min,box.size(),thickness,cell,strut);
                }else{
                    int face=-1;
                    Vec3d closest;
                    const double dist=std::sqrt(tree.squared_distance(p,face,closest));
                    const double depth=inside?dist:-dist;
                    value=std::min(depth,thickness-depth);
                    if(face>=0 && value>-pitch)
                        value=std::min(value,voronoiWeb(closest-box.min,cell,strut));
                }
                const double epsilon=pitch*.001;
                field[index]=std::abs(value)<epsilon?(value>0?epsilon:-epsilon):value;
                continue;
            }
            double d=inside?std::sqrt(tree.squared_distance(p))-thickness:-thickness;
            if(d>0&&bevel>0){
                Vec3d room=(p-box.min).cwiseMin(box.max-p)-Vec3d::Constant(thickness);
                d=std::min(d,room.sum()-room.maxCoeff()-bevel);
            }
            if(d>0&&cell>0)d=std::min(d,latticeField(p-box.min,cell,strut));
            field[index]=std::abs(d)<1e-6?-1e-6:d;
        }
    }
    igl::marching_cubes(field,grid,n.x(),n.y(),n.z(),0.,v,f);
    indexed_triangle_set out;
    for(int i=0;i<v.rows();++i)out.vertices.emplace_back(v.row(i).transpose().cast<float>());
    for(int i=0;i<f.rows();++i)out.indices.emplace_back(f.row(i).transpose());
    if(out.indices.empty()||its_num_open_edges(out))return {};
    if(its_volume(out)<0)its_flip_triangles(out);
    if(its_volume(out)<=0||its_volume(out)>=std::abs(its_volume(mesh.its)))return {};
    return out;
}
inline indexed_triangle_set fins(const TriangleMesh& mesh,double bed,double pitch,double width,double gap,bool raft,const std::vector<Vec2d>* manual=nullptr,int direction=0,int limit=0,const AABBMesh* cached=nullptr,double manualLength=2,double angle=45,bool continuous=true,int* produced=nullptr){
    if(produced)*produced=0;
    indexed_triangle_set out;
    if(mesh.empty()||pitch<=width||width<=0||gap<0)return {};
    std::unique_ptr<AABBMesh> owned;
    if(!cached)owned=std::make_unique<AABBMesh>(mesh,true);
    const auto& tree=cached?*cached:*owned;
    auto box=mesh.bounding_box();
    const double step=std::min(pitch,4.);
    const int nx=std::max(1,int(std::floor(box.size()[direction?1:0]/pitch))),ny=std::max(1,int(std::floor(box.size()[direction?0:1]/step)));
    if(!manual && double(nx)*ny>30000)return {};
    const double extent=box.size()[direction?0:1];
    const double length=manual?std::min(manualLength,extent)*.94:std::max(.0,extent-.04);
    if(length<.01)return {};
    const auto center=box.center();
    const int steps=std::clamp(int(std::ceil(length*.5)),1,2048);
    struct Span{double cx,cy;int lo;std::vector<double> z;};
    std::vector<Span> spans;
    const double foot=raft?std::min(pitch*.9,width+2.):width;
    const double tip=std::max(.25,width*.48);
    for(int i=0;i<(manual?int(manual->size()):nx);++i){
            const double across=(i-(nx-1)*.5)*pitch;
            double cx=manual?(*manual)[i].x():center.x()+(direction?0:across);
            double cy=manual?(*manual)[i].y():center.y()+(direction?across:0);
            std::vector<double> heights(2*steps+1);
            auto station=[&](int j){
                double dy=j*length/(2*steps),z=box.max.z();
                for(double dx:{-tip*.5,0.,tip*.5}){
                    auto hit=tree.query_ray_hit(Vec3d(cx+(direction?-dy:dx),cy+(direction?dx:dy),bed-.05),Vec3d::UnitZ());
                    if(!hit.is_hit()||hit.normal().z()>-std::cos(angle*PI/180))return false;
                    z=std::min(z,hit.position().z()-gap);
                }
                for(double dx:{-foot*.5,foot*.5}){
                    auto hit=tree.query_ray_hit(Vec3d(cx+(direction?-dy:dx),cy+(direction?dx:dy),bed-.05),Vec3d::UnitZ());
                    if(hit.is_hit()&&hit.position().z()<bed+.48)return false;
                }
                heights[j+steps]=z;return z>=bed+1.2;
            };
            auto save=[&](int lo,int hi){
                if(hi>lo)spans.push_back({cx,cy,lo,std::vector<double>(heights.begin()+lo+steps,heights.begin()+hi+steps+1)});
            };
            if(manual){
                if(!station(0))continue;
                int lo=0,hi=0;
                while(lo>-steps&&station(lo-1))--lo;
                while(hi<steps&&station(hi+1))++hi;
                save(lo,hi);
            }else{
                int lo=0;bool running=false;
                const int perFin=std::max(2,int(std::round(manualLength*2*steps/length)));
                for(int j=-steps;j<=steps;++j){
                    if(!station(j)){
                        if(running)save(lo,j-1);
                        running=false;continue;
                    }
                    if(!running){lo=j;running=true;}
                    if(!continuous&&j-lo>=perFin){save(lo,j);running=false;}
                }
                if(running)save(lo,steps);
            }
    }
    const int count=!manual&&limit>0?std::min(limit,int(spans.size())):int(spans.size());
    if(produced)*produced=count;
    for(int index=0;index<count;++index){
            const auto& span=spans[size_t((index+.5)*spans.size()/count)];
            const double cx=span.cx,cy=span.cy;
            const int lo=span.lo,hi=lo+int(span.z.size())-1;
            int first=int(out.vertices.size());
            for(int j=lo;j<=hi;++j){
                double dy=j*length/(2*steps),z=span.z[j-lo];
                auto point=[&](double dx,double h){
                    out.vertices.emplace_back(float(cx+(direction?-dy:dx)),float(cy+(direction?dx:dy)),float(h));
                };
                int base=int(out.vertices.size());
                point(-foot*.5,bed);point(foot*.5,bed);point(foot*.5,bed+.24);point(width*.5,bed+.48);
                point(width*.5,z-.38);point(tip*.5,z);point(-tip*.5,z);point(-width*.5,z-.38);
                point(-width*.5,bed+.48);point(-foot*.5,bed+.24);
                if(j<hi)for(int k=0;k<10;++k){
                    int a=base+k,b=base+(k+1)%10;
                    out.indices.emplace_back(a,a+10,b);out.indices.emplace_back(b,a+10,b+10);
                }
            }
            int last=int(out.vertices.size())-10;
            for(int j=0;j<4;++j){
                out.indices.emplace_back(first+j,first+j+1,first+9-j);
                out.indices.emplace_back(first+j+1,first+8-j,first+9-j);
                out.indices.emplace_back(last+j,last+9-j,last+j+1);
                out.indices.emplace_back(last+j+1,last+9-j,last+8-j);
            }
    }
    return out;
}
}
