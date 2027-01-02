#pragma once

#include "libslic3r/PrintConfig.hpp"
#include "PlusU1Host.hpp"
#include <curl/curl.h>
#include <algorithm>
#include <memory>

namespace Slic3r::GUI::PlusU1Telemetry {

struct Snapshot {
    PlusU1Host::State heads;
    bool online = false;
    std::string error, state, filename;
    std::string homed;
    int light = -1, mounted = -2; // -2 unknown, -1 all parked, 0..3 physical tool
    std::array<bool,4> hot{};
    std::array<double,3> position{}, lower{}, upper{};
    bool limits = false, consistent_state = false;
    std::string thumbnail_key, thumbnail; // gcodes-relative path and, only on a cache miss, PNG/JPEG bytes
    double progress = -1., seconds = -1., fan = -1., speed = -1.;
    std::array<double, 5> temperatures{{-1., -1., -1., -1., -1.}};
    std::array<double, 5> targets{{-1., -1., -1., -1., -1.}};
};

namespace detail {

// The shared HTTP client automatically follows redirects and attaches global
// headers. A telemetry poll must only send the configured printer's own key to
// that printer, including when a reverse proxy returns a login redirect.
struct Response {
    std::string &body;
    size_t limit;

    static size_t append(char *data, size_t size, size_t count, void *context) noexcept
    {
        auto &out = *static_cast<Response *>(context);
        if (!size || count > (out.limit - out.body.size()) / size) return 0;
        try {
            out.body.append(data, size * count);
            return size * count;
        } catch (...) {
            return 0;
        }
    }
};

inline unsigned transfer(const PlusU1Host &host, const std::string &url, std::string &body, size_t limit,
                         long timeout_ms, const std::string *payload)
{
    body.clear();
    Response response{body, limit};
    const auto &key = host.get_apikey();
    if (key.find_first_of("\r\n\0", 0, 3) != std::string::npos) return 0;
    auto *list=key.empty() ? nullptr : curl_slist_append(nullptr, ("X-Api-Key: " + key).c_str());
    if (!key.empty() && !list) return 0;
    if (payload) {
        auto *next=curl_slist_append(list,"Content-Type: application/json");
        if (!next) { curl_slist_free_all(list); return 0; }
        list=next;
    }
    std::unique_ptr<curl_slist, decltype(&curl_slist_free_all)> headers(list, curl_slist_free_all);
    std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl(curl_easy_init(), curl_easy_cleanup);
    if (!curl || (!key.empty() && !headers)) return 0;
    auto set = [&](CURLoption option, auto value) {
        return curl_easy_setopt(curl.get(), option, value) == CURLE_OK;
    };
    if (!set(CURLOPT_URL, url.c_str()) || !set(CURLOPT_HTTPHEADER, headers.get()) ||
        !set(CURLOPT_FOLLOWLOCATION, 0L) || !set(CURLOPT_NOPROXY, "*") || !set(CURLOPT_NOSIGNAL, 1L) ||
        !set(CURLOPT_CONNECTTIMEOUT_MS, 1200L) || !set(CURLOPT_TIMEOUT_MS, timeout_ms) ||
        !set(CURLOPT_WRITEFUNCTION, &Response::append) || !set(CURLOPT_WRITEDATA, &response) ||
        !set(CURLOPT_SSL_VERIFYPEER, 1L) || !set(CURLOPT_SSL_VERIFYHOST, 2L) ||
        (!host.get_cafile().empty() && !set(CURLOPT_CAINFO, host.get_cafile().c_str())))
        return 0;
#if defined(_WIN32) && defined(CURLSSLOPT_NATIVE_CA)
    if (!set(CURLOPT_SSL_OPTIONS, long(CURLSSLOPT_NATIVE_CA))) return 0;
#endif
    if (payload && (!set(CURLOPT_POST, 1L) || !set(CURLOPT_POSTFIELDS, payload->c_str()))) return 0;
    long status = 0;
    if (curl_easy_perform(curl.get()) != CURLE_OK ||
        curl_easy_getinfo(curl.get(), CURLINFO_RESPONSE_CODE, &status) != CURLE_OK)
        return 0;
    return static_cast<unsigned>(status);
}

inline unsigned read(const PlusU1Host &host, const std::string &url, std::string &body, size_t limit,
                     long timeout_ms = 2500L)
{
    return transfer(host,url,body,limit,timeout_ms,nullptr);
}

inline std::string display_state(const PlusU1Host::State &heads)
{
    // MachineMainState in Snapmaker's machine_state_manager.py. print_stats
    // may still describe a previous job while a maintenance task is running.
    const auto &state = heads.print_state;
    const double mode = heads.main_state;
    if (mode == 3) return "bed leveling";
    if (mode == 6) return "updating firmware";
    if (mode == 7) return "error";
    if (mode == 9 || mode == 11) return "loading filament";
    if (mode == 10) return "unloading filament";
    if (mode >= 2 && mode <= 14) return "calibrating";
    if (mode != 0 && mode != 1) return "busy";
    if (state == "paused" || state == "error" || state == "printing") return state;
    if (mode == 1) return "printing";
    return heads.busy ? "busy" : state;
}

// Both print_stats.filename and thumbnails[].relative_path come from the
// printer. Accept plain relative paths only, never URLs or pre-escaped paths.
inline bool relative_file(const std::string &path)
{
    if (path.empty() || path.size() > 1024) return false;
    auto hex = [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); };
    size_t start = 0;
    for (size_t i = 0; i <= path.size(); ++i) {
        if (i == path.size() || path[i] == '/') {
            if (i == start || path.compare(start, i-start, ".") == 0 || path.compare(start, i-start, "..") == 0)
                return false;
            start = i + 1;
            continue;
        }
        const unsigned char c = path[i];
        if (c < 32 || c == 127 || c == '\\' || c == ':' || c == '?' || c == '#') return false;
        // A literal infill percentage is fine. Never accept encoded separators or dot segments.
        if (c == '%' && i+2 < path.size() && hex(path[i+1]) && hex(path[i+2])) return false;
    }
    return true;
}

inline std::string encode_path(const std::string &path)
{
    static constexpr char hex[] = "0123456789ABCDEF";
    std::string encoded;
    for (unsigned char c : path) {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
            c == '/' || c == '-' || c == '_' || c == '.' || c == '~')
            encoded += static_cast<char>(c);
        else {
            encoded += '%';
            encoded += hex[c >> 4];
            encoded += hex[c & 15];
        }
    }
    return encoded;
}

constexpr size_t max_thumbnail_bytes = 2 * 1024 * 1024;
constexpr unsigned max_thumbnail_side = 2048;

// Like MoonrakerPrinterAgent::thumbnail_url, resolve the largest preview
// relative to the job folder, including nested gcodes directories.
inline std::string thumbnail_path(const nlohmann::json &metadata, const std::string &file)
{
    const auto &result = metadata.contains("result") ? metadata.at("result") : metadata;
    auto thumbs = result.find("thumbnails");
    if (thumbs == result.end() || !thumbs->is_array()) return {};
    std::string best;
    double area = -1.;
    for (const auto &entry : *thumbs) {
        const auto path = entry.find("relative_path");
        if (path == entry.end() || !path->is_string()) continue;
        const auto &name = path->get_ref<const std::string &>();
        if (!relative_file(name) || !(boost::iends_with(name, ".png") || boost::iends_with(name, ".jpg") ||
                                      boost::iends_with(name, ".jpeg"))) continue;
        auto value = [&](const char *key) {
            auto it = entry.find(key);
            return it != entry.end() && it->is_number() ? it->get<double>() : 0.;
        };
        const double w = value("width"), h = value("height");
        if (w < 0 || h < 0 || w > max_thumbnail_side || h > max_thumbnail_side ||
            value("size") > max_thumbnail_bytes || w*h <= area) continue;
        best = name;
        area = w*h;
    }
    return best.empty() ? std::string{} : file.substr(0, file.rfind('/') + 1) + best;
}

// Bound the decoded dimensions as well as the transfer. Metadata may not
// match the file on disk. Leave full decoding to wxImage on the GUI thread.
inline bool thumbnail_image(const std::string &bytes)
{
    const auto *p = reinterpret_cast<const unsigned char *>(bytes.data());
    const size_t n = bytes.size();
    auto u16 = [&](size_t i) -> unsigned { return (unsigned(p[i]) << 8) | p[i+1]; };
    auto valid = [](unsigned side) { return side > 0 && side <= max_thumbnail_side; };
    if (n >= 45 && bytes.compare(0, 8, "\x89PNG\r\n\x1a\n") == 0 && bytes.compare(12, 4, "IHDR") == 0 &&
        bytes.compare(n-8, 4, "IEND") == 0)
        return u16(16) == 0 && u16(20) == 0 && valid(u16(18)) && valid(u16(22));
    if (n < 12 || u16(0) != 0xffd8 || u16(n-2) != 0xffd9) return false;
    // JPEG dimensions follow the Start of Frame marker, after any EXIF data.
    for (size_t i = 2; i + 4 <= n && p[i] == 0xff;) {
        while (i < n && p[i] == 0xff) ++i;
        if (i + 3 > n) return false;
        const unsigned marker = p[i++];
        const unsigned length = u16(i);
        if (length < 2 || length > n-i || marker == 0xda) return false;
        if (marker >= 0xc0 && marker <= 0xcf && marker != 0xc4 && marker != 0xc8 && marker != 0xcc)
            return length >= 8 && valid(u16(i+3)) && valid(u16(i+5));
        i += length;
    }
    return false;
}

inline constexpr const char *status_path =
    "printer/objects/query?print_stats=state,filename,print_duration&machine_state_manager=main_state&virtual_sdcard=progress"
    "&extruder=temperature,target,can_extrude,real_extruder_stats&extruder1=temperature,target,can_extrude"
    "&extruder2=temperature,target,can_extrude&extruder3=temperature,target,can_extrude"
    "&heater_bed=temperature,target&fan=speed&gcode_move=speed_factor"
    "&toolhead=homed_axes,position,axis_minimum,axis_maximum&led%20cavity_led=color_data";

inline void parse_status(Snapshot &out, const nlohmann::json &status)
{
    auto field = [&](const char *name, const char *key) -> const nlohmann::json * {
        const auto obj = status.find(name);
        if (obj == status.end() || !obj->is_object()) return nullptr;
        const auto value = obj->find(key);
        return value == obj->end() ? nullptr : &*value;
    };
    auto number = [&](const char *name, const char *key) {
        const auto *v = field(name, key);
        // Some U1 firmware versions encode numeric fields as JSON strings.
        nlohmann::json decoded;
        if (v && v->is_string()) {
            decoded = nlohmann::json::parse(v->get_ref<const std::string &>(), nullptr, false);
            v = &decoded;
        }
        const double n = v && v->is_number() ? v->get<double>() : -1.;
        return std::isfinite(n) && n >= 0. ? n : -1.;
    };
    // A job can start between discovery and the motion query. Only enable
    // machine controls if both reports still describe the same printer state.
    const auto *state = field("print_stats", "state");
    out.consistent_state = state && state->is_string() && !out.heads.print_state.empty() &&
        boost::iequals(state->get_ref<const std::string &>(), out.heads.print_state) &&
        out.heads.main_state >= 0. && number("machine_state_manager", "main_state") == out.heads.main_state;
    constexpr const char *heaters[] = {"extruder", "extruder1", "extruder2", "extruder3", "heater_bed"};
    for (size_t i = 0; i < out.temperatures.size(); ++i) {
        out.temperatures[i] = number(heaters[i], "temperature");
        out.targets[i] = number(heaters[i], "target");
    }
    if (const auto *axes=field("toolhead","homed_axes"); axes && axes->is_string()) out.homed=axes->get<std::string>();
    auto vector3=[&](const char *key,std::array<double,3> &dst) {
        const auto *v=field("toolhead",key);
        if (!v || !v->is_array() || v->size()<3) return false;
        for (size_t i=0;i<3;i++) {
            if (!v->at(i).is_number()) return false;
            dst[i]=v->at(i).get<double>();
            if (!std::isfinite(dst[i])) return false;
        }
        return true;
    };
    out.limits=vector3("position",out.position) && vector3("axis_minimum",out.lower) && vector3("axis_maximum",out.upper);
    for (int i=0;i<4;i++) {
        const auto *v=field(heaters[i],"can_extrude");
        out.hot[i]=v && v->is_boolean() && v->get<bool>();
    }
    // Klipper can still name the last tool while all four are parked. Use
    // the U1's park detectors and keep extrusion disabled on ambiguous data.
    if (const auto *v=field("extruder","real_extruder_stats"); v && v->is_array() && v->size()>=2) {
        if (v->at(1)==1) out.mounted=-1;
        if (v->at(1)==0)
            for (int i=0;i<4;++i)
                if (v->at(0)==heaters[i]) out.mounted=i;
    }
    if (const auto *v=field("led cavity_led","color_data"); v && v->is_array()) {
        for (const auto &channels:*v) if (channels.is_array())
            for (const auto &ch:channels) if (ch.is_number()) out.light=std::max(out.light,ch.get<double>()>.0?1:0);
    }
    out.progress = std::min(1., number("virtual_sdcard", "progress"));
    out.fan      = std::min(1., number("fan", "speed"));
    out.speed    = number("gcode_move", "speed_factor"); // may exceed 100%
    out.seconds  = number("print_stats", "print_duration");
    if (const auto *v = field("print_stats", "filename"); v && v->is_string()) {
        const auto &file = v->get_ref<const std::string &>();
        const auto start = file.find_last_of("/\\") + 1;
        if (file.size() - start <= 512 && file.find_first_of("\r\n\0", start, 3) == std::string::npos)
            out.filename = file.substr(start);
        // Keep the last job visible after completion or cancellation while
        // the printer still reports its file. Changing jobs clears the cache.
        if (!out.filename.empty() && relative_file(file))
            out.thumbnail_key = file;
    }
}

} // namespace detail

// Blocking, read-only. Call on a worker with a copy of the active preset.
inline Snapshot fetch(DynamicPrintConfig cfg, std::string cached_thumbnail_key = {})
{
    Snapshot out;
    try {
        auto *address = cfg.option<ConfigOptionString>("print_host");
        if (!address || boost::algorithm::trim_copy(address->value).empty()) {
            out.error = "No Snapmaker U1 host configured.";
            return out;
        }
        std::string &host = address->value;
        boost::algorithm::trim(host);
        const auto scheme = host.find("://");
        const size_t start = scheme == std::string::npos ? 0 : scheme + 3;
        const auto *key = cfg.option<ConfigOptionString>("printhost_apikey", true);
        if (!key || !cfg.option<ConfigOptionString>("printhost_cafile", true) ||
            !cfg.option<ConfigOptionBool>("printhost_ssl_ignore_revoke", true) ||
            (start && !boost::starts_with(host, "http://") && !boost::starts_with(host, "https://")) ||
            start >= host.size() || host[start] == '/' || host[start] == ':' ||
            host.find_first_of("@?#\\ \r\n\t") != std::string::npos || host.find('\0') != std::string::npos ||
            key->value.find_first_of("\r\n\0", 0, 3) != std::string::npos) {
            out.error = "Check the Snapmaker U1 connection settings.";
            return out;
        }
        PlusU1Host printer(&cfg);
        auto get = [&](const std::string &url, std::string &body) {
            return detail::read(printer, url, body, 1024 * 1024);
        };
        if (!printer.discover(out.heads, out.error, get)) return out;
        out.online = true;
        out.state = detail::display_state(out.heads);

        // Optional data must not prevent the four toolheads from being shown.
        std::string body;
        const auto url = printer.make_url(detail::status_path);
        if (get(url, body) == 200) {
            const auto reply = nlohmann::json::parse(body, nullptr, false);
            if (reply.contains("result") && reply.at("result").contains("status"))
                detail::parse_status(out, reply.at("result").at("status"));
        }
        if (!out.thumbnail_key.empty() && out.thumbnail_key != cached_thumbnail_key) {
            const auto metadata = printer.make_url("server/files/metadata?filename=" + detail::encode_path(out.thumbnail_key));
            if (detail::read(printer, metadata, body, 512 * 1024, 1000L) == 200) {
                const auto path = detail::thumbnail_path(nlohmann::json::parse(body, nullptr, false), out.thumbnail_key);
                if (!path.empty() && detail::read(printer, printer.make_url("server/files/gcodes/" + detail::encode_path(path)),
                                                  body, detail::max_thumbnail_bytes, 1200L) == 200 &&
                    detail::thumbnail_image(body))
                    out.thumbnail = std::move(body);
            }
        }
    } catch (const std::exception &) {
        if (!out.online) out.error = "Could not read the Snapmaker U1 status.";
    }
    return out;
}

} // namespace Slic3r::GUI::PlusU1Telemetry
