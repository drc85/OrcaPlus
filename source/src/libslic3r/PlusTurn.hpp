#pragma once
#include "Print.hpp"
#include "PlusSpiral.hpp"
namespace Slic3r {
inline PlusSpiral::Turn plus_spiral_turn(const Print& print, size_t index, size_t count)
{
    PlusSpiral::Turn turn;
    if(!print.config().spiral_mode || !print.config().use_relative_e_distances ||
       print.objects().size()!=1 || print.num_print_regions()!=1 || index>=count)return turn;
    const auto& model=print.model();
    if(model.model_info){
        auto& m=model.model_info->metadata_items;
        auto it=m.find("OrcaPlusMaskActive");
        if(it!=m.end() && it->second.size()==1 && m.count("OrcaPlusMask0"+it->second))return turn;
    }
    for(const auto* obj:model.objects)if(obj->is_fuzzy_skin_painted())return turn;
    const auto& c=print.get_print_region(0).config();
    if(c.fuzzy_skin.value==FuzzySkinType::Disabled_fuzzy || c.fuzzy_skin.value==FuzzySkinType::None ||
       int(c.fuzzy_skin_noise_type.value)!=int(NoiseType::Ripple)+1)return turn;
    const int style=c.fuzzy_skin_ripples_per_layer.value;
    turn.tilt=std::clamp((c.fuzzy_skin_octaves.value-4)/6.,0.,1.);
    if(style!=17 && !(style==15 && turn.tilt>0))return turn;
    turn.kind=style==17?2:0;
    turn.layer=int(index);
    turn.bundle=std::max(1,c.fuzzy_skin_layers_between_ripple_offset.value);
    turn.pitch=std::clamp(c.fuzzy_skin_scale.value,turn.kind==2?1.:2.,30.);
    turn.depth=c.fuzzy_skin_thickness.value;
    turn.offset=(c.fuzzy_skin_ripple_offset.value-50.)*.01;
    turn.length=std::clamp(c.fuzzy_skin_point_distance.value,.2,5.);
    turn.shape=c.fuzzy_skin_persistence.value;
    turn.fade=std::min({1.,index/(count*.15),(count-1-index)/(count*.08)});
    return turn;
}

}
