#pragma once
#ifdef _WIN32
#include "slic3r/Utils/FileTransferUtils.hpp"
#include <future>
#include <chrono>
#include <ctime>
#include <type_traits>
#include <string>
#include <vector>

namespace Slic3r::GUI {

// Read the same single device preview as Bambu Studio's MediaPlayCtrl
// (FileTransferObject::DownloadMemFile). This never starts a video stream.
// The network DLL belongs to the active printer agent. Hold a module reference
// until the background read has released its handles, even on plugin reload.
class PlusBambuStill {
    using Bytes = std::vector<unsigned char>;
    std::future<Bytes> download;
    std::future<std::string> address;
    std::string device, profile;
    ULONGLONG retry = 0, deadline = 0;
    bool local = false;
    std::time_t requested = 0;

    template<class T> static bool ready(std::future<T>& f) {
        return f.valid() && f.wait_for(std::chrono::milliseconds(0)) == std::future_status::ready;
    }

    static Bytes read(FileTransferModule& api, const std::string& url) {
        if (!api.ft_tunnel_create || !api.ft_tunnel_release || !api.ft_tunnel_sync_connect ||
            !api.ft_tunnel_start_job || !api.ft_job_create || !api.ft_job_release ||
            !api.ft_job_get_result || !api.ft_job_result_destroy)
            return {};

        FT_TunnelHandle* t = nullptr;
        if (api.ft_tunnel_create(url.c_str(), &t) != FT_OK || !t)
            return {};
        const auto close = [&api](FT_TunnelHandle* p) {
            if (api.ft_tunnel_shutdown) api.ft_tunnel_shutdown(p);
            api.ft_tunnel_release(p);
        };
        std::unique_ptr<FT_TunnelHandle,decltype(close)> tunnel(t, close);
        if (api.ft_tunnel_sync_connect(t) != FT_OK)
            return {};

        constexpr char request[] = R"({"cmd_type":4,"path":"mem:/26","is_mem_file":true,"target_path":""})";
        FT_JobHandle* job = nullptr;
        if (api.ft_job_create(request, &job) != FT_OK || !job)
            return {};
        std::unique_ptr<FT_JobHandle,fn_ft_job_release> release_job(job, api.ft_job_release);
        if (api.ft_tunnel_start_job(t, job) != FT_OK)
            return {};
        ft_job_result result{};
        if (api.ft_job_get_result(job, 4500, &result) != FT_OK) {
            if (api.ft_job_cancel) api.ft_job_cancel(job);
            return {};
        }
        std::unique_ptr<ft_job_result,fn_ft_job_result_destroy> release_data(&result, api.ft_job_result_destroy);
        if (result.ec || !result.bin || !result.bin_size || result.bin_size > 8u*1024u*1024u)
            return {};
        auto* begin = static_cast<const unsigned char*>(result.bin);
        return Bytes(begin, begin + result.bin_size);
    }

    void start(std::string url) {
        if (url.compare(0,9,"bambu:///") != 0 || !Slic3r::detail::g_mod)
            return;
        HMODULE dll = nullptr;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                    reinterpret_cast<LPCWSTR>(Slic3r::module().networking_), &dll))
            return;
        std::shared_ptr<std::remove_pointer_t<HMODULE>> hold(dll, &FreeLibrary);
        requested = std::time(nullptr);
        download = std::async(std::launch::async,[hold,url=std::move(url)] {
            FileTransferModule api(hold.get(), 1);
            return read(api, url);
        });
    }

public:
    std::time_t requestedAt() const { return requested; }

    void invalidate() {
        device.clear();
        profile.clear();
        address = {};
        local = false;
        retry = 0;
    }

    // Only the GUI timer touches this object. The worker holds no window or
    // printer pointers. Late completions cannot cross a printer or preset change.
    template<class Lan, class Cloud>
    Bytes poll(const std::string& id,const std::string& preset,bool wanted,Lan lan,Cloud cloud) {
        const auto now = GetTickCount64();
        const bool same = device == id && profile == preset;
        if (!same) invalidate();
        try {
            if (download.valid()) {
                if (!ready(download)) return {};
                auto bytes = download.get();
                if (same && !bytes.empty()) {
                    retry = now + 30000;
                    return bytes;
                }
                if (same && local && wanted) {
                    local = false;
                    deadline = now + 8000;
                    address = cloud();
                    return {};
                }
            }
            if (address.valid()) {
                if (now > deadline) address = {};
                else if (ready(address)) {
                    auto url = address.get();
                    if (wanted) start(std::move(url));
                }
                return {};
            }
            if (!wanted || now < retry) return {};
            device = id;
            profile = preset;
            retry = now + 15000;
            auto url = lan();
            local = !url.empty();
            if (local) start(std::move(url));
            else {
                deadline = now + 8000;
                address = cloud();
            }
        } catch (const std::exception&) {
            // An unsupported plugin or expired remote request leaves the previous
            // still in place. Never log the connection URL or the image data.
            retry = now + 15000;
        }
        return {};
    }
};
}
#endif
