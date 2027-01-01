#pragma once
#include <string>
namespace Slic3r::GUI {
enum class PlusSignal { Offline, Weak, Middle, Strong, Wired };
template<class Printer> inline PlusSignal plusSignal(Printer* obj)
{
    if (!obj || !obj->is_connected() || obj->is_connecting() ||
        (!obj->is_lan_mode_printer() && !obj->is_online())) return PlusSignal::Offline;
    if (obj->network_wired) return PlusSignal::Wired;
    const auto& value=obj->wifi_signal;
    if (value.size()>3 && value.compare(value.size()-3,3,"dBm")==0) {
        try {
            int dbm=std::stoi(value);
            return dbm > -45 ? PlusSignal::Strong : dbm >= -60 ? PlusSignal::Middle : PlusSignal::Weak;
        } catch (const std::exception&) {}
    }
    return PlusSignal::Middle; // Device fallback when a connected printer omits RSSI.
}
}
