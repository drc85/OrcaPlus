#pragma once
#include "PlusStamp.hpp"
#include "PlusMaskField.hpp"
#include <functional>
namespace Slic3r::GUI::PlusStamp {
inline float creatorSize=20.f,creatorX=.5f,creatorY=.5f;
inline bool creatorClick=false;
bool creatorPanel(PlusMasks::Field&,double,double,const std::function<double(double,double)>&);
}
