#pragma once
#include "libslic3r/PlusPath.hpp"
#include "libslic3r/PrintConfig.hpp"
namespace Slic3r::GUI {
struct PlusPathView {
    bool enabled=false,spiral=false,paintedOnly=false;
    double nozzle=.4,layer=.2,infill=0;
    PlusPath::Profile profile{};
    static PlusPathView read(const DynamicPrintConfig& cfg,const DynamicPrintConfig& global,const DynamicPrintConfig& printer){
        PlusPathView v;
        auto get=[&](const char* key)->const ConfigOption*{
            const auto* opt=cfg.option(key);
            return opt?opt:global.option(key);
        };
        const auto& noise=cfg.option("fuzzy_skin_noise_type")?cfg:global;
        if(!noise.has("fuzzy_skin_noise_type") || int(noise.opt_enum<NoiseType>("fuzzy_skin_noise_type"))!=int(NoiseType::Ripple)+1)return v;
        const auto& skin=cfg.option("fuzzy_skin")?cfg:global;
        if(!skin.has("fuzzy_skin") || skin.opt_enum<FuzzySkinType>("fuzzy_skin")==FuzzySkinType::Disabled_fuzzy)return v;
        v.paintedOnly=skin.opt_enum<FuzzySkinType>("fuzzy_skin")==FuzzySkinType::None;
        v.enabled=true;
        const auto* diam=printer.option<ConfigOptionFloats>("nozzle_diameter");
        if(diam && !diam->values.empty())v.nozzle=diam->values.front();
        auto num=[&](const char* key,double fallback){
            const auto* o=get(key);
            if(auto* f=dynamic_cast<const ConfigOptionFloat*>(o))return f->value;
            if(auto* i=dynamic_cast<const ConfigOptionInt*>(o))return double(i->value);
            if(auto* p=dynamic_cast<const ConfigOptionPercent*>(o))return p->value;
            return fallback;
        };
        v.layer=num("layer_height",.2);
        v.infill=num("sparse_infill_density",0.);
        v.spiral=global.opt_bool("spiral_mode");
        v.profile=PlusPath::profile(PlusPath::pattern(int(num("fuzzy_skin_ripples_per_layer",15))),v.nozzle,v.layer,
            num("fuzzy_skin_thickness",.2),num("fuzzy_skin_scale",4.),num("fuzzy_skin_persistence",.5),num("fuzzy_skin_ripple_offset",50));
        v.profile.bundle=std::max(1,int(num("fuzzy_skin_layers_between_ripple_offset",1)));
        v.profile.tilt=std::clamp((num("fuzzy_skin_octaves",4.)-4.)/6.,0.,1.);
        v.profile.length=std::clamp(num("fuzzy_skin_point_distance",4.),.2,5.);
        return v;
    }
    template<class Draw> void preview(int width,int height,Draw draw) const{
        const int rows=std::clamp(int(4./std::max(.04,layer)),8,34);
        const double length=std::max(16.,profile.pitch*2.);
        for(int j=0;j<rows;++j){
            int last=0;
            for(int i=0;i<width;i+=2){
                double a=profile.kind==2?std::min(profile.depth,layer*.22)*std::sin(6.28318530718*(double(i)*std::round(profile.pitch)/width-.5*profile.drift*(j/profile.bundle))):profile.sample(i*length/width,(j+.5)*layer,j);
                int y=int((height-2)*(1.-(j+1.)/(rows+4.))-a*height*.22/nozzle);
                if(i)draw(i-2,last,i,y);
                last=y;
            }
        }
    }
};
}
