#pragma once
#include <string>
namespace Slic3r::GUI {
inline constexpr char plusVersionLabel[] = "Orca+ 1.0.6 ALPHA";
inline std::string plusBaseVersion(){
    std::string d=__DATE__;
    auto m=std::string("JanFebMarAprMayJunJulAugSepOctNovDec").find(d.substr(0,3))/3+1;
    return "Based on 2.6.0-Dev NIGHTLY - "+d.substr(7,4)+"-"+(m<10?"0":"")+std::to_string(m)+"-"+(d[4]==' '?"0"+d.substr(5,1):d.substr(4,2));
}
}
