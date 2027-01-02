#pragma once
#include "ExPolygon.hpp"
namespace Slic3r {class Layer;}
namespace Slic3r::PlusSurface {
struct Scope;
inline thread_local const Scope* current=nullptr;
// Parallel perimeter workers can re-enter through a nested TBB task.
struct Scope{
    const Layer* layer;
    const ExPolygons& polygons;
    const Scope* saved;
    Scope(const Layer* l,const ExPolygons& p):layer(l),polygons(p),saved(current){current=this;}
    ~Scope(){current=saved;}
};
}
