// Included once by PrinterWebView.cpp. All changes to the selection run on the GUI thread.
namespace Slic3r::GUI::PlusU1Target {
namespace {
struct LastStatus {
    std::string host;
    std::chrono::steady_clock::time_point time;
    PlusU1Host::State data;
    int percent=-1;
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

bool resolve(DynamicPrintConfig &out, wxString &label)
{
    label.clear();
    if (!activeU1()) return false;
    auto &active=wxGetApp().preset_bundle->printers.get_edited_preset();
    label=wxString::FromUTF8(active.name);
    const auto host=boost::trim_copy(attr(active.config,"print_host"));
    if (!usableAddress(host)) return false;
    out=active.config;
    out.opt_string("print_host")=host;
    label+="  ("+hostLabel(host)+")";
    return true;
}

void remember(const DynamicPrintConfig &target, const PlusU1Host::State &data, int percent)
{
    last={attr(target,"print_host"),std::chrono::steady_clock::now(),data,percent};
}

void clearStatus() { last={}; }

bool sessionProgress(int &percent)
{
    if (!activeU1()) return false;
    const auto &active=wxGetApp().preset_bundle->printers.get_edited_preset();
    auto host=boost::trim_copy(attr(active.config,"print_host"));
    if (usableAddress(host)) return false;
    percent=-1;
    return true;
}

bool cached(PlusU1Host::State &out)
{
    if (last.host.empty() || std::chrono::steady_clock::now()-last.time>std::chrono::seconds(30)) return false;
    DynamicPrintConfig cfg;
    wxString label;
    if (!resolve(cfg,label) || attr(cfg,"print_host")!=last.host) return false;
    out=last.data;
    return true;
}

// Keep independent choices for configured (IP) and unbound (system) presets.
bool hasProfileHost()
{
    return activeU1() && usableAddress(boost::trim_copy(attr(wxGetApp().preset_bundle->printers.get_edited_preset().config,"print_host")));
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
// OK saves the active profile (or a user copy). Cancel discards the draft.
bool configure(wxWindow *parent)
{
    if (!activeU1()) return false;
    PhysicalPrinterDialog dialog(parent);
    if (dialog.ShowModal()!=wxID_OK || !activeU1()) return false;
    clearStatus();
    return true;
}

} // namespace Slic3r::GUI::PlusU1Target
