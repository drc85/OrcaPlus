#pragma once
#include "PlusStamp.hpp"
#include "libslic3r/TriangleSelector.hpp"
namespace Slic3r::GUI::PlusStamp {
bool outline(const void*,float);
bool apply(TriangleSelector&,const Vec3f&,const Vec3f&,float,const Transform3d&,const TriangleSelector::ClippingPlane&,EnforcerBlockerType);
}
