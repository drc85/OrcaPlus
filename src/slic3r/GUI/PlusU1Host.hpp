#pragma once

#include "slic3r/Utils/Moonraker.hpp"
#include <boost/algorithm/string.hpp>
#include <boost/filesystem/operations.hpp>
#include <nlohmann/json.hpp>
#include <array>
#include <cmath>
#include <functional>
#include <map>
#include <string>
#include <utility>

namespace Slic3r::GUI {

// Per-job Snapmaker U1 settings. Inspecting a printer is strictly read-only.
// The ordinary Moonraker host handles the file transfer and any start fallback.
class PlusU1Host final : public Moonraker
{
    using Json = nlohmann::json;

public:
    explicit PlusU1Host(DynamicPrintConfig *c) : Moonraker(c) {}

    // The Device tab uses isolated GETs without redirects or global headers.
    // Keep host selection and device validation identical to the preprint path.
    using ReadOnlyGet = std::function<unsigned(const std::string &, std::string &)>;
    using Moonraker::make_url;

    struct State {
        std::array<double, 4> diameters{};
        std::array<std::string, 4> types{}, colors{};
        std::array<bool, 4> loaded{{true, true, true, true}};
        bool busy = false;
        double main_state = -1.;
        std::string print_state;
    };

    std::function<void()> after_upload;
    std::map<int, int> mapping;
    std::array<double, 4> required{};
    bool level = false, flow = false, timelapse = false;

    // Match Set & Send's host selection for plain addresses. Retry only
    // read-only discovery and never replay a command, upload or start.
    bool discover(State &s, std::string &error, const ReadOnlyGet &get = {})
    {
        if (!m_host.empty() && m_host.back()=='/' && m_host.find("://")==std::string::npos)
            m_host.pop_back();
        unsigned status=0;
        bool identified=false;
        if (inspect(s,error,&status,&identified,get)) return true;
        // A responding device (including a different model) is authoritative.
        // Never hop to another port after obtaining product information.
        if (identified) return false;
        if (status==401 || status==403 || !m_apikey.empty()) return false;
        const auto host=m_host;
        std::string base=host;
        if (!base.empty() && base.back()=='/') base.pop_back();
        const auto pos=base.find("://");
        const auto authority=base.substr(pos==std::string::npos?0:pos+3);
        if (authority.empty() || authority.find_first_of(":/@?#")!=std::string::npos ||
            (pos!=std::string::npos && !boost::starts_with(base,"http://") && !boost::starts_with(base,"https://")))
            return false;
        if (status && status!=404 && status!=502 && status!=503 && status!=504 && status!=200)
            return false;
        m_host=base+":7125";
        std::string fallback;
        if (inspect(s,fallback,nullptr,nullptr,get)) {error.clear(); return true;}
        m_host=host;
        return false;
    }

    bool inspect(State &s, std::string &error, unsigned *status_code=nullptr, bool *identified=nullptr,
                 const ReadOnlyGet &get = {}) const
    {
        s = State{};
        s.busy = true;
        error.clear();
        if (m_host.empty()) {
            error = "No Snapmaker U1 host configured.";
            return false;
        }
        State next;
        if (!request("machine/system_info", error, [&](const Json &result) {
            const auto &product = result.at("system_info").at("product_info");
            if (identified && product.is_object()) *identified=true;
            for (const char *key : {"product_name", "machine_model", "model"}) {
                if (!product.contains(key)) continue;
                auto model = boost::algorithm::to_lower_copy(boost::algorithm::trim_copy(product.at(key).get<std::string>()));
                if (model != "u1" && model != "snapmaker u1" && model != "snapmaker-u1" &&
                    model != "snapmaker_u1" && model != "snapmaker-snapmaker-u1")
                    return false;
            }
            const auto &sizes = product.at("nozzle_diameter");
            if (!four(sizes)) return false;
            for (size_t i = 0; i < 4; ++i)
                if (!number(sizes.at(i), next.diameters[i]) || next.diameters[i] <= 0.) return false;
            return true;
        }, {},status_code,get)) return false;

        // Query live state last to minimize the gap between the readiness check and the command.
        if (!request("printer/objects/query?print_stats=state&machine_state_manager=main_state"
                     "&print_task_config=filament_type,filament_color_rgba,filament_exist", error, [&](const Json &result) {
            const auto &status = result.at("status");
            const auto &task = status.at("print_task_config");
            const auto &types = task.at("filament_type");
            const auto &colors = task.at("filament_color_rgba");
            const auto exists = task.find("filament_exist");
            if (!four(types) || !four(colors) || (exists != task.end() && !four(*exists))) return false;
            double main_state;
            if (!number(status.at("machine_state_manager").at("main_state"), main_state)) return false;
            const auto state = boost::algorithm::to_lower_copy(status.at("print_stats").at("state").get<std::string>());
            if (state.empty()) return false;
            next.main_state = main_state;
            next.print_state = state;
            next.busy = main_state != 0. || (state != "standby" && state != "idle" && state != "ready" &&
                                            state != "complete" && state != "cancelled");
            for (size_t i = 0; i < 4; ++i) {
                next.types[i] = boost::algorithm::trim_copy(types.at(i).get<std::string>());
                next.colors[i] = colors.at(i).get<std::string>();
                if (exists == task.end()) {
                    // Older U1 firmware reports material names but no presence flags.
                    next.loaded[i] = !next.types[i].empty() && !boost::iequals(next.types[i], "NONE");
                } else {
                    const auto &flag = exists->at(i);
                    if (flag.is_boolean()) next.loaded[i] = flag.get<bool>();
                    else if (flag.is_number_integer() && (flag == 0 || flag == 1)) next.loaded[i] = flag == 1;
                    else return false;
                }
            }
            return true;
        }, {},status_code,get)) return false;
        s = std::move(next);
        return true;
    }

    bool upload(PrintHostUpload data, ProgressFn progress, ErrorFn fail, InfoFn info) const override
    {
        if (data.post_action != PrintHostPostUploadAction::StartPrint) return false;
        {
            auto reject = [&](const std::string &message) { fail(wxString::FromUTF8(message.c_str())); return false; };
            boost::system::error_code ec;
            if (data.use_3mf || !boost::iequals(data.upload_path.extension().string(), ".gcode") ||
                !boost::filesystem::file_size(data.source_path, ec) || ec)
                return reject("U1 requires one non-empty G-code file.");
            if (mapping.empty()) return reject("Select at least one U1 toolhead.");
            State current;
            std::string error;
            if (!inspect(current, error)) return reject(error);
            if (current.busy) return reject("The U1 is busy or not ready. No print was sent.");

            std::array<bool, 4> used{};
            std::string script, tools;
            for (const auto &[logical, physical] : mapping) {
                if (logical < 0 || logical >= 4 || physical < 0 || physical >= 4 || used[physical])
                    return reject("Choose a different U1 toolhead for each filament.");
                used[physical] = true;
                const auto label = "U1 toolhead T" + std::to_string(physical + 1);
                if (!current.loaded[physical]) return reject(label + " has no filament loaded.");
                if (!std::isfinite(required[physical]) || required[physical] <= 0. ||
                    std::abs(required[physical] - current.diameters[physical]) > 0.001)
                    return reject(label + " has a different nozzle diameter. Check the mapping and slice again.");
                script += "SET_PRINT_EXTRUDER_MAP CONFIG_EXTRUDER=" + std::to_string(logical) +
                          " MAP_EXTRUDER=" + std::to_string(physical) + "\n";
                if (!tools.empty()) tools += ',';
                tools += std::to_string(physical);
            }
            script += "SET_PRINT_USED_EXTRUDERS EXTRUDERS=" + tools + "\n";
            script += "SET_PRINT_PREFERENCES BED_LEVEL=" + std::to_string(level) + " FLOW_CALIBRATE=" + std::to_string(flow);
            if (flow) script += " FLOW_CALIBRATE_EXTRUDERS=" + tools;
            script += " TIME_LAPSE_CAMERA=" + std::to_string(timelapse);

            // Honour queue cancellation during either of the two synchronous checks.
            bool cancel = false;
            const std::string empty;
            if (progress) progress(Http::Progress(0, 0, 0, 0, empty), cancel);
            if (cancel) {
                progress(Http::Progress(0, 0, 0, 0, empty), cancel);
                return false;
            }
            if (!request("printer/gcode/script", error, [](const Json &result) { return result == "ok"; }, script))
                return reject(error);
        }
        const bool ok=Moonraker::upload(std::move(data), std::move(progress), std::move(fail), std::move(info));
        if (ok && after_upload) after_upload();
        return ok;
    }

private:
    static bool four(const Json &v) { return v.is_array() && v.size() == 4; }

    static bool number(const Json &v, double &out)
    {
        const auto n = v.is_string() ? Json::parse(v.get<std::string>(), nullptr, false) : v;
        if (!n.is_number()) return false;
        out = n.get<double>();
        return std::isfinite(out);
    }

    static std::string http_status(unsigned status)
    {
        return status ? " (HTTP " + std::to_string(status) + ")." : " (no HTTP response).";
    }

    wxString format_error(const std::string &, const std::string &, unsigned status) const override
    {
        return wxString::FromUTF8(("U1 transfer failed" + http_status(status)).c_str());
    }

    template<class Accept>
    bool request(const char *path, std::string &error, Accept accept, const std::string &script = {},
                 unsigned *status_code=nullptr, const ReadOnlyGet &get = {}) const
    {
        unsigned status = 0;
        bool ok = false;
        try {
            auto complete = [&](std::string body, unsigned code) {
                status = code;
                const auto reply = Json::parse(body, nullptr, false);
                ok = code >= 200 && code < 300 && !reply.contains("error") &&
                     reply.contains("result") && accept(reply.at("result"));
            };
            if (get && script.empty()) {
                std::string body;
                const unsigned code = get(make_url(path), body);
                complete(std::move(body), code);
            } else {
                auto http = script.empty() ? Http::get(make_url(path)) : Http::post(make_url(path));
                set_auth(http);
                if (!script.empty())
                    http.header("Content-Type", "application/json").set_post_body(Json{{"script", script}}.dump());
#ifdef WIN32
                http.ssl_revoke_best_effort(m_ssl_revoke_best_effort);
#endif
                http.timeout_connect(2).timeout_max(3).size_limit(1024 * 1024)
                    .on_error([&](std::string, std::string, unsigned code) { status = code; })
                    .on_complete(complete).perform_sync();
            }
        } catch (const std::exception &) {
            ok = false; // Neither the response nor the URL may be displayed as an error.
        }
        if (status_code) *status_code=status;
        if (!ok) {
            error = script.empty() ? "Could not verify the Snapmaker U1" : "U1 print settings were not confirmed. No file was sent";
            error += http_status(status);
        }
        return ok;
    }
};

} // namespace Slic3r::GUI
