// Included once by PrinterWebView.cpp. All changes to the selection run on the GUI thread.
#include <wx/secretstore.h>

namespace Slic3r::GUI::PlusU1Target {
namespace {
struct LastStatus {
    std::string host;
    std::chrono::steady_clock::time_point time;
    PlusU1Host::State data;
    int percent=-1;
    std::string preset;
} last;

std::string attr(const DynamicPrintConfig &cfg, const char *key)
{
    const auto *v = cfg.option<ConfigOptionString>(key);
    return v ? v->value : std::string();
}

bool isU1(const Preset &preset)
{
    return attr(preset.config,"printer_model") == "Snapmaker U1";
}

bool usableAddress(const std::string &address)
{
    auto host = address;
    if (boost::starts_with(host,"http://")) host.erase(0,7);
    else if (boost::starts_with(host,"https://")) host.erase(0,8);
    if (host.empty() || host.find('\0')!=std::string::npos || host.size()>255 || host.find_first_of("\\@?# \r\n\t")!=std::string::npos) return false;
    const auto path = host.find('/');
    const std::string authority = host.substr(0,path);
    if (authority.empty()) return false;
    const auto colon = authority.find(':',authority.front()=='[' ? authority.find(']') : 0);
    const auto server = authority.substr(0,colon);
    if (server.empty() || server=="." || server=="..") return false;
    if (server.front()=='[') {
        boost::system::error_code ec;
        if (server.size()<4 || server.back()!=']') return false;
        boost::asio::ip::address_v6::from_string(server.substr(1,server.size()-2),ec);
        if (ec) return false;
    } else if (server.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._")!=std::string::npos) return false;
    if (colon==std::string::npos) return true;
    const auto port = authority.substr(colon+1);
    return !port.empty() && port.size()<=5 && port.find_first_not_of("0123456789")==std::string::npos &&
        std::stoi(port)>0 && std::stoi(port)<=65535;
}

wxString hostLabel(const std::string &host)
{
    auto pos=host.find("://");
    auto name=host.substr(pos==std::string::npos ? 0 : pos+3);
    return wxString::FromUTF8(name.substr(0,name.find('/')));
}

}

bool activeU1()
{
    auto *bundle=wxGetApp().preset_bundle;
    return bundle && !bundle->printers.get_presets().empty() && isU1(bundle->printers.get_edited_preset()) &&
        !wxGetApp().app_config->get_bool("use_printer_agents");
}

// A system preset must never inherit the last used printer's address. Keep its
// local connection out of exported presets, projects and portable builds.
bool localSystem(const Preset &preset)
{
#if wxUSE_SECRETSTORE
    return preset.is_system && !preset.is_default && !preset.is_external &&
           !preset.is_project_embedded && !preset.is_from_bundle() && !preset.name.empty() &&
           isU1(preset) && activeU1();
#else
    return false;
#endif
}

namespace {
#if wxUSE_SECRETSTORE
wxString connectionKey(const Preset &preset)
{
    // Use the canonical preset name, not the localized label or the printer model.
    return "OrcaPlus/U1/system/" + wxString::FromUTF8(preset.name);
}
#endif

constexpr const char *connectionKeys[] = {
    "host_type", "print_host", "print_host_webui", "printhost_apikey",
    "printhost_cafile", "printhost_ssl_ignore_revoke", "printhost_port",
    "printhost_authorization_type", "printhost_user", "printhost_password"
};

bool supportedHost(const DynamicPrintConfig &cfg)
{
    const auto *type=cfg.option<ConfigOptionEnum<PrintHostType>>("host_type");
    return type && (type->value==htOctoPrint || type->value==htMoonraker);
}
}

bool sameConnection(const DynamicPrintConfig &reviewed, const DynamicPrintConfig &current)
{
    for (const char *key : connectionKeys) {
        const auto *a=reviewed.option(key);
        const auto *b=current.option(key);
        if (a && b ? !(*a==*b) : a!=b) return false;
    }
    return true;
}

bool testConnection(DynamicPrintConfig &config, wxString &message)
{
    if (!supportedHost(config) || !usableAddress(boost::trim_copy(attr(config,"print_host")))) {
        message=_L("Check the U1 host type and address.");
        return false;
    }
    DynamicPrintConfig target=config;
    boost::trim(target.opt_string("print_host"));
    PlusU1Host host(&target);
    PlusU1Host::State state;
    std::string error;
    const bool ok=host.discover(state,error);
    message=ok ? _L("Connected to the Snapmaker U1.") : wxString::FromUTF8(error);
    return ok;
}

// Read afresh for each job and again at confirmation. Other printer tabs run
// in separate processes and may have changed the connection in the meantime.
bool loadConnection(const Preset &preset, DynamicPrintConfig &draft)
{
#if wxUSE_SECRETSTORE
    if (!localSystem(preset)) return false;
    auto store=wxSecretStore::GetDefault();
    wxSecretValue secret;
    wxString user;
    if (!store.IsOk() || !store.Load(connectionKey(preset),user,secret) || !secret.IsOk()) return false;
    const auto record=nlohmann::json::parse(secret.GetAsString(wxConvUTF8).ToStdString(wxConvUTF8),nullptr,false);
    if (!record.is_object() || !record.contains("preset") || record.at("preset")!=preset.name) return false;
    DynamicPrintConfig fields;
    for (const char *key : connectionKeys) {
        const auto it=record.find(key);
        if (it==record.end()) continue;
        auto *option=fields.option(key,true);
        if (!option || !it->is_string() || !option->deserialize(it->get_ref<const std::string &>())) return false;
    }
    if (!supportedHost(fields) || !usableAddress(attr(fields,"print_host"))) return false;
    draft.apply(fields);
    return true;
#else
    return false;
#endif
}

bool saveConnection(const Preset &preset, const DynamicPrintConfig &draft, wxString &error)
{
    error=_L("Could not save this printer's connection on this computer.");
#if wxUSE_SECRETSTORE
    if (!localSystem(preset)) return false;
    const auto address=boost::trim_copy(attr(draft,"print_host"));
    auto store=wxSecretStore::GetDefault();
    if (!store.IsOk()) return false;
    const auto key=connectionKey(preset);
    // A blank, previously bound address must actually be removed. A failed
    // read is not proof that the stored connection has been deleted.
    if (address.empty()) return store.Delete(key);
    if (!usableAddress(address) || !supportedHost(draft)) {
        error=_L("Enter a valid local U1 hostname, IP address or URL and choose Octo/Klipper or Moonraker.");
        return false;
    }
    nlohmann::json record={{"preset",preset.name}};
    for (const char *name : connectionKeys)
        if (const auto *option=draft.option(name)) record[name]=option->serialize();
    record["print_host"]=address;
    return store.Save(key,"OrcaPlus",wxSecretValue(wxString::FromUTF8(record.dump())));
#else
    return false;
#endif
}

bool resolve(DynamicPrintConfig &out, wxString &label)
{
    label.clear();
    if (!activeU1()) return false;
    auto &active=wxGetApp().preset_bundle->printers.get_edited_preset();
    label=wxString::FromUTF8(active.name);
    out=active.config;
    if (localSystem(active) && !loadConnection(active,out)) return false;
    const auto host=boost::trim_copy(attr(out,"print_host"));
    if (!usableAddress(host)) return false;
    out.opt_string("print_host")=host;
    label+="  ("+hostLabel(host)+")";
    return true;
}

void remember(const DynamicPrintConfig &target, const PlusU1Host::State &data, int percent)
{
    last={attr(target,"print_host"),std::chrono::steady_clock::now(),data,percent,
          wxGetApp().preset_bundle->printers.get_edited_preset().name};
}

void clearStatus() { last={}; }

bool sessionProgress(int &percent)
{
    if (!activeU1()) return false;
    const auto &active=wxGetApp().preset_bundle->printers.get_edited_preset();
    if (!localSystem(active) && usableAddress(boost::trim_copy(attr(active.config,"print_host")))) return false;
    percent=-1;
    // The generic monitor only sees print_host from presets on disk.
    if (last.percent>=0 && last.preset==active.name &&
        std::chrono::steady_clock::now()-last.time<=std::chrono::seconds(30)) {
        DynamicPrintConfig fields;
        if (loadConnection(active,fields) && attr(fields,"print_host")==last.host)
            percent=last.percent;
    }
    return true;
}

bool cached(PlusU1Host::State &out)
{
    if (last.host.empty() || std::chrono::steady_clock::now()-last.time>std::chrono::seconds(30)) return false;
    DynamicPrintConfig cfg;
    wxString label;
    if (!resolve(cfg,label) || attr(cfg,"print_host")!=last.host ||
        last.preset!=wxGetApp().preset_bundle->printers.get_edited_preset().name) return false;
    out=last.data;
    return true;
}

// Keep independent choices for configured (IP) and unbound (system) presets.
bool hasProfileHost()
{
    if (!activeU1()) return false;
    const auto &active=wxGetApp().preset_bundle->printers.get_edited_preset();
    DynamicPrintConfig fields;
    return localSystem(active) ? loadConnection(active,fields) :
        usableAddress(boost::trim_copy(attr(active.config,"print_host")));
}

bool useMainsail()
{
    const bool ip=hasProfileHost();
    const auto *key=ip ? "plus_u1_ip_mainsail" : "plus_u1_system_mainsail";
    auto *config=wxGetApp().app_config;
    return config->has(key) && config->get_bool(key);
}

void setMainsail(bool use)
{
    wxGetApp().app_config->set_bool(hasProfileHost() ? "plus_u1_ip_mainsail" : "plus_u1_system_mainsail",use);
}

// Use the very same dialog as the wireless icon in the printer dropdown.
// OK commits the active connection. Cancel discards the draft.
bool configure(wxWindow *parent)
{
    if (!activeU1()) return false;
    PhysicalPrinterDialog dialog(parent);
    return dialog.ShowModal()==wxID_OK && activeU1();
}

} // namespace Slic3r::GUI::PlusU1Target
