// Included by Plater.cpp. Native U1 connections use the active tab's host,
// not the machine last selected in the Bambu device manager.
namespace {
using U1Trays = std::map<int, DynamicPrintConfig>;

static std::string u1SpoolRGB(std::string value)
{
    if (!value.empty() && value.front() == '#') value.erase(0, 1);
    if ((value.size() != 6 && value.size() != 8) ||
        value.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos)
        return {};
    return "#" + boost::to_upper_copy(value.substr(0, 6));
}

static std::optional<Ops::Refusal> readU1Spools(PresetBundle &bundle, U1Trays &trays)
{
    DynamicPrintConfig target;
    wxString label;
    if (!PlusU1Target::resolve(target, label))
        return Ops::Refusal{Ops::RefusalKind::Precondition, "not_connected",
                            L("Connect the U1 in Device > IP settings before syncing filaments.")};
    const auto *host_type = target.option<ConfigOptionEnum<PrintHostType>>("host_type");
    if (host_type && host_type->value != htMoonraker && host_type->value != htOctoPrint)
        return Ops::Refusal{Ops::RefusalKind::Precondition, "wrong_host",
                            L("Choose a local U1 connection in printer settings.")};

    PlusU1Host host(&target);
    PlusU1Host::State state;
    std::string error;
    {
        wxBusyCursor wait;
        if (!host.discover(state, error))
            return Ops::Refusal{Ops::RefusalKind::Failed, "read_u1", L("Could not read the U1 toolheads. %1%"), {error}};
    }
    PlusU1Target::remember(target, state);
    for (int i = 0; i < 4; ++i) {
        // An empty head can still report the last spool's name and RGBA.
        if (!state.loaded[i]) continue;
        const std::string &type = state.types[i];
        const std::string rgb = u1SpoolRGB(state.colors[i]);
        if (type.empty() || boost::iequals(type, "NONE") || rgb.empty())
            return Ops::Refusal{Ops::RefusalKind::Failed, "incomplete_spool",
                                L("Check the material and colour on T%1%. No filaments were changed."), {std::to_string(i + 1)}};

        // Use the existing Snapmaker material matcher for the profile only.
        // Never substitute its default colour for the printer's reported RGB.
        auto &filaments = bundle.filaments;
        auto id = SnapmakerPrinterAgent::find_closest_color_preset_by_vendor_and_type(filaments, "", type, "", rgb);
        if (id.empty()) id = filaments.filament_id_by_type(type);
        if (id.empty()) id = UNKNOWN_FILAMENT_ID;
        auto &tray = trays[i]; // physical index, even when the previous head is empty
        tray.set_key_value("filament_id", new ConfigOptionStrings{id});
        tray.set_key_value("tag_uid", new ConfigOptionStrings{""});
        tray.set_key_value("ams_id", new ConfigOptionStrings{"0"});
        tray.set_key_value("slot_id", new ConfigOptionStrings{std::to_string(i)});
        tray.set_key_value("tray_name", new ConfigOptionStrings{"T" + std::to_string(i + 1)});
        tray.set_key_value("filament_type", new ConfigOptionStrings{type});
        tray.set_key_value("filament_colour", new ConfigOptionStrings{rgb});
        tray.set_key_value("filament_multi_colour", new ConfigOptionStrings{});
        tray.set_key_value("filament_colour_type", new ConfigOptionStrings{"0"});
        tray.set_key_value("filament_exist", new ConfigOptionBools{true});
        tray.set_key_value("filament_slot_placeholder", new ConfigOptionBools{false});
        const auto info = bundle.get_filament_by_filament_id(id);
        tray.set_key_value("filament_is_support", new ConfigOptionBools{info && info->is_support});
    }
    if (trays.empty())
        return Ops::Refusal{Ops::RefusalKind::Precondition, "no_filament",
                            L("No filament is loaded in the U1. The project colours were kept.")};
    return std::nullopt;
}

#include "PlusU1SyncDialog.ipp"

// Keep physical tool IDs across gaps, including when unused heads were omitted.
// Require a matching live colour for each project slot before inferring a map.
static std::array<int, 4> u1PaletteMapping(const PlusU1Host::State &state, const std::vector<std::string> &colours)
{
    constexpr std::array<int, 4> identity{{0, 1, 2, 3}};
    if (colours.empty() || colours.size() > 4) return identity;
    auto mapping = identity;
    auto &rows = wxGetApp().sidebar().combos_filament();
    std::array<bool, 4> assigned{};
    size_t index = 0;
    for (const auto &colour : colours) {
        const auto rgb = u1SpoolRGB(colour);
        if (rgb.empty()) return identity;
        auto matches = [&](int head) {
            return head >= 0 && head < 4 && !assigned[head] && state.loaded[head] && u1SpoolRGB(state.colors[head]) == rgb;
        };
        int head = index < rows.size() ? rows[index]->synced_slot() : -1;
        if (!matches(head)) {
            auto pos = std::find_if(identity.begin(), identity.end(), matches);
            if (pos == identity.end()) return identity;
            head = *pos;
        }
        mapping[index++] = head;
        assigned[head] = true;
    }
    for (int head : identity)
        if (!assigned[head]) mapping[index++] = head;
    return mapping;
}
} // namespace
