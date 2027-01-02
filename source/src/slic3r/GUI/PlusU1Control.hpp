#pragma once

#include "PlusU1Telemetry.hpp"
#include <atomic>
#include <memory>
#include <string>

namespace Slic3r::GUI::PlusU1Control {
enum Action { Home=30, Left, Right, Front, Back, BedUp, BedDown, Feed, Retract, Dock, Light, Fan, Speed };
struct Command {
    int id, tool, step, value, mounted;
};
using PlusU1Telemetry::Snapshot;

inline bool homed(const Snapshot &s) {
    return s.homed.find('x')!=std::string::npos && s.homed.find('y')!=std::string::npos &&
           s.homed.find('z')!=std::string::npos;
}

// Inputs are button IDs, never free-form printer commands. Check against the
// current state both before dispatch and again on the worker, just before POST.
inline std::string script(const Command &cmd, const Snapshot &s)
{
    if (!s.online || !s.consistent_state || cmd.tool<0 || cmd.tool>=4 || cmd.step<0 || cmd.step>2) return {};
    if (cmd.id==Light && (cmd.value==0 || cmd.value==1) && s.light>=0) {
        const std::string value=std::to_string(cmd.value);
        return "SET_LED LED=cavity_led RED="+value+" GREEN="+value+" BLUE="+value+" WHITE="+value+" SYNC=0";
    }
    const bool printing=s.state=="printing" || s.state=="paused";
    if (s.heads.busy && !printing) return {};
    if (cmd.id==Fan && s.fan>=0. && cmd.value>=0 && cmd.value<=100)
        return "M106 S"+std::to_string((255*cmd.value+50)/100);
    if (cmd.id==Speed && s.speed>=0. && cmd.value>=10 && cmd.value<=200)
        return "M220 S"+std::to_string(cmd.value);
    if (s.heads.busy || printing || s.heads.main_state!=0.) return {};
    if (s.mounted < -1 || s.mounted>3 || cmd.mounted!=s.mounted) return {};
    if (cmd.id==Home) return "G28";
    if (!homed(s)) return {};
    if (cmd.id==Dock) {
        const int tool=s.mounted<0?cmd.tool:s.mounted;
        return std::string(s.mounted<0?"PICK_EXTRUDER":"PARK_EXTRUDER")+(tool?std::to_string(tool):"");
    }
    if (cmd.id<Left || cmd.id>Retract) return {};
    const int axis=(cmd.id-Left)/2;
    // The U1 bed moves up when the nozzle-to-bed distance (Z) decreases.
    const bool negative=cmd.id==Left || cmd.id==Front || cmd.id==BedUp || cmd.id==Retract;
    const double mm[]={10.,1.,.1};
    const char *names[]={"10","1","0.1"};
    if (axis<3) {
        if (!s.limits || s.lower[axis]>=s.upper[axis]) return {};
        const double target=s.position[axis]+(negative?-1.:1.)*mm[cmd.step];
        if (target<s.lower[axis] || target>s.upper[axis]) return {};
    } else {
        // A contradictory can_extrude flag must never enable a cold manual feed.
        // Keep Klipper's default min_extrude_temp as a UI floor. A stricter
        // printer setting still wins through the live firmware flag.
        constexpr double manual_min_celsius = 170.;
        if (cmd.tool!=s.mounted || !s.heads.loaded[cmd.tool] || !s.hot[cmd.tool] ||
            !(s.temperatures[cmd.tool]>=manual_min_celsius)) return {};
    }
    std::string gcode="SAVE_GCODE_STATE NAME=ORCA_PLUS_U1_JOG\n";
    gcode+=axis==3?"M83\n":"G91\n";
    gcode+="G1 ";
    gcode+="XYZE"[axis];
    if (negative) gcode+='-';
    gcode+=names[cmd.step];
    gcode+=axis==3?" F60":axis==2?" F180":" F1200";
    return gcode+"\nRESTORE_GCODE_STATE NAME=ORCA_PLUS_U1_JOG\nM400";
}

inline bool execute(DynamicPrintConfig cfg, Command cmd, std::shared_ptr<std::atomic_bool> cancelled)
{
    using namespace PlusU1Telemetry;
    try {
        PlusU1Host printer(&cfg);
        Snapshot s;
        auto get=[&](const std::string &url,std::string &response) {
            return detail::read(printer,url,response,1024*1024);
        };
        // Query motion state separately from the slower camera and job artwork.
        std::string body;
        if (cancelled->load() || !printer.discover(s.heads,s.error,get)) return false;
        s.online=true;
        s.state=detail::display_state(s.heads);
        if (cancelled->load() || get(printer.make_url(detail::status_path),body)!=200) return false;
        const auto reply=nlohmann::json::parse(body,nullptr,false);
        detail::parse_status(s,reply.at("result").at("status"));
        const auto code=script(cmd,s);
        if (code.empty()) return false;
        const auto payload=nlohmann::json{{"script",code}}.dump();
        if (cancelled->load() || detail::transfer(printer,printer.make_url("printer/gcode/script"),
                                                 body,128*1024,15000L,&payload)!=200) return false;
        const auto result=nlohmann::json::parse(body,nullptr,false);
        return !result.contains("error") && result.at("result")=="ok";
    } catch (const std::exception &) {
        return false;
    }
}
} // namespace Slic3r::GUI::PlusU1Control
