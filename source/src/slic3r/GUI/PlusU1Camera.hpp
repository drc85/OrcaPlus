#pragma once

#include "PlusU1Telemetry.hpp"
#include <wx/image.h>
#include <wx/log.h>
#include <wx/mstream.h>
#include <wx/translation.h>
#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>
#ifdef _WIN32
#include <windows.h>
#include <winhttp.h>
#ifdef _MSC_VER
#pragma comment(lib, "winhttp.lib")
#endif
#endif

namespace Slic3r::GUI {

// UI owns start/stop/getFrame. A single worker handles the current request
// and keeps at most one unread JPEG. Switching printers invalidates the old
// session immediately, even when a transfer is still completing.
class PlusU1Camera final
{
    using Clock = std::chrono::steady_clock;
    using Session = std::shared_ptr<DynamicPrintConfig>;
    enum class State { Off, Connecting, Live, Waiting, Unavailable };

    std::mutex mutex;
    std::condition_variable changed;
    std::thread worker;
    Session current;
    bool quitting = false, clear = false, dirty = false;
    State state = State::Off;
    std::string jpeg;
    bool decodeFailed = false; // UI only

    bool active(const Session &session)
    {
        std::lock_guard<std::mutex> lock(mutex);
        return current == session;
    }

    bool wait(const Session &session, std::chrono::milliseconds delay)
    {
        std::unique_lock<std::mutex> lock(mutex);
        return !changed.wait_for(lock, delay, [&]{ return current != session; });
    }

    void publish(const Session &session, State next, std::string frame = {})
    {
        std::lock_guard<std::mutex> lock(mutex);
        if (current != session) return;
        dirty = dirty || next != state || !frame.empty();
        state = next;
        if (next == State::Unavailable) {
            clear = true;
            jpeg.clear();
        } else if (!frame.empty()) {
            jpeg = std::move(frame);
        }
    }

    // Stock Snapmaker firmware exposes camera.start_monitor on /websocket
    // only. The bundled Windows libcurl disables WebSockets. Use the OS
    // client for this one message, with no redirects, proxy or ambient auth.
    // Keep the connection alive between refreshes; never issue a printer
    // command or stop another client's camera when this viewer closes.
    struct Monitor {
#ifdef _WIN32
        using Handle = std::unique_ptr<void, decltype(&WinHttpCloseHandle)>;
        Handle http{nullptr, WinHttpCloseHandle};
        Handle connection{nullptr, WinHttpCloseHandle};
        Handle socket{nullptr, WinHttpCloseHandle};

        bool open(const PlusU1Host &printer)
        {
            const auto url = wxString::FromUTF8(printer.make_url("websocket")).ToStdWstring();
            URL_COMPONENTS parts{};
            parts.dwStructSize = sizeof(parts);
            parts.dwHostNameLength = parts.dwUrlPathLength = DWORD(-1);
            if (!WinHttpCrackUrl(url.c_str(), 0, 0, &parts) || !parts.dwHostNameLength ||
                !parts.dwUrlPathLength || (parts.nScheme != INTERNET_SCHEME_HTTP && parts.nScheme != INTERNET_SCHEME_HTTPS))
                return false;
            const std::wstring name(parts.lpszHostName, parts.dwHostNameLength);
            const std::wstring path(parts.lpszUrlPath, parts.dwUrlPathLength);
            const DWORD flags = parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0;
            http.reset(WinHttpOpen(L"Orca PLUS", WINHTTP_ACCESS_TYPE_NO_PROXY, nullptr, nullptr, 0));
            if (!http || !WinHttpSetTimeouts(http.get(), 700, 900, 900, 1000)) return false;
            connection.reset(WinHttpConnect(http.get(), name.c_str(), parts.nPort, 0));
            if (!connection) return false;
            Handle request{WinHttpOpenRequest(connection.get(), L"GET", path.c_str(), nullptr, nullptr,
                                              nullptr, flags), WinHttpCloseHandle};
            DWORD disabled = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION | WINHTTP_DISABLE_REDIRECTS;
            if (!request || !WinHttpSetOption(request.get(), WINHTTP_OPTION_DISABLE_FEATURE, &disabled, sizeof(disabled)) ||
                !WinHttpSetOption(request.get(), WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, nullptr, 0)) return false;
            const auto &key = printer.get_apikey();
            if (!key.empty()) {
                const auto header = wxString::FromUTF8("X-Api-Key: " + key).ToStdWstring();
                if (header.empty() || !WinHttpAddRequestHeaders(request.get(), header.c_str(), DWORD(-1),
                                                                WINHTTP_ADDREQ_FLAG_ADD)) return false;
            }
            if (!WinHttpSendRequest(request.get(), nullptr, 0, nullptr, 0, 0, 0) ||
                !WinHttpReceiveResponse(request.get(), nullptr)) return false;
            DWORD code = 0, length = sizeof(code);
            if (!WinHttpQueryHeaders(request.get(), WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                     nullptr, &code, &length, nullptr) || code != 101) return false;
            socket.reset(WinHttpWebSocketCompleteUpgrade(request.get(), 0));
            return bool(socket);
        }
#endif

        bool renew(PlusU1Camera &camera, const Session &session, const PlusU1Host &printer)
        {
#ifdef _WIN32
            // Some proxies expire idle sockets before the U1's 50 s renewal.
            // Reconnect instead of accumulating unread notifications.
            socket.reset();
            connection.reset();
            if (!open(printer)) return false;
            if (!camera.active(session)) return false;
            char message[] = R"({"jsonrpc":"2.0","id":1,"method":"camera.start_monitor","params":{"domain":"lan","interval":0}})";
            if (WinHttpWebSocketSend(socket.get(), WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE,
                                     message, sizeof(message) - 1) == NO_ERROR) return true;
            socket.reset();
#endif
            return false; // A firmware or proxy that updates monitor.jpg itself still works.
        }
    };

    void play(const Session &session)
    {
        auto *address = session->option<ConfigOptionString>("print_host");
        const auto *key = session->option<ConfigOptionString>("printhost_apikey", true);
        if (!address || !key || !session->option<ConfigOptionString>("printhost_cafile", true) ||
            !session->option<ConfigOptionBool>("printhost_ssl_ignore_revoke", true)) return;
        auto &host = address->value;
        boost::algorithm::trim(host);
        const auto scheme = host.find("://");
        const auto authority = scheme == std::string::npos ? 0 : scheme + 3;
        if ((authority && !boost::starts_with(host, "http://") && !boost::starts_with(host, "https://")) ||
            authority >= host.size() || host[authority] == '/' || host[authority] == ':' ||
            host.find_first_of("@?#\\ \r\n\t") != std::string::npos || host.find('\0') != std::string::npos ||
            key->value.find_first_of("\r\n\0", 0, 3) != std::string::npos) return;

        PlusU1Host printer(session.get());
        PlusU1Host::State heads;
        std::string reason;
        auto get = [&](const std::string &url, std::string &body) -> unsigned {
            return active(session) ? PlusU1Telemetry::detail::read(printer, url, body, 1024 * 1024, 1400L) : 0;
        };
        // Use the same verified U1 and port fallback as the Device view.
        if (!printer.discover(heads, reason, get)) return;

        const auto url = printer.make_url("server/files/camera/monitor.jpg");
        Monitor monitor;
        Clock::time_point renew{}, lastChange{};
        unsigned failures = 0;
        std::string previous;
        while (active(session)) {
            if (Clock::now() >= renew) {
                const bool sent = monitor.renew(*this, session, printer);
                renew = Clock::now() + std::chrono::seconds(sent ? 50 : 15);
                if (!active(session)) break;
            }
            std::string body;
            const auto code = PlusU1Telemetry::detail::read(printer, url, body, 4 * 1024 * 1024, 1500L);
            if (code == 200 && body.compare(0, 3, "\xff\xd8\xff") == 0 &&
                PlusU1Telemetry::detail::thumbnail_image(body)) {
                failures = 0;
                if (previous != body) {
                    const bool first = previous.empty();
                    previous = body;
                    lastChange = Clock::now();
                    publish(session, first ? State::Waiting : State::Live, std::move(body));
                } else if (Clock::now() - lastChange >= std::chrono::seconds(6)) {
                    publish(session, State::Waiting);
                }
            } else if (++failures >= 3) {
                previous.clear();
                publish(session, State::Unavailable);
            }
            if (!wait(session, std::chrono::milliseconds(failures ? 1100 : 300))) break;
        }
    }

    void run()
    {
        for (;;) {
            Session session;
            {
                std::unique_lock<std::mutex> lock(mutex);
                changed.wait(lock, [&]{ return quitting || current; });
                if (quitting) return;
                session = current;
            }
            try { play(session); } catch (...) {}
            if (active(session)) {
                publish(session, State::Unavailable);
                wait(session, std::chrono::seconds(5));
            }
        }
    }

public:
    ~PlusU1Camera()
    {
        {
            std::lock_guard<std::mutex> lock(mutex);
            current.reset();
            quitting = true;
        }
        changed.notify_one();
        if (worker.joinable()) worker.join();
    }

    void start(const DynamicPrintConfig &cfg)
    {
        stop();
        try {
            auto session = std::make_shared<DynamicPrintConfig>(cfg);
            if (!worker.joinable()) worker = std::thread(&PlusU1Camera::run, this);
            std::lock_guard<std::mutex> lock(mutex);
            state = State::Connecting;
            current = std::move(session);
        } catch (...) {
            std::lock_guard<std::mutex> lock(mutex);
            state = State::Unavailable;
        }
        changed.notify_one();
    }

    void stop()
    {
        {
            std::lock_guard<std::mutex> lock(mutex);
            current.reset();
            state = State::Off;
            jpeg.clear();
            clear = dirty = true;
            decodeFailed = false;
        }
        changed.notify_one();
    }

    bool getFrame(wxImage &picture)
    {
        std::string bytes;
        bool reset;
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (!dirty) return false;
            reset = clear;
            dirty = clear = false;
            bytes.swap(jpeg);
        }
        if (reset) picture = wxImage();
        if (!bytes.empty()) {
            wxLogNull quiet;
            wxMemoryInputStream stream(bytes.data(), bytes.size());
            wxImage frame;
            decodeFailed = !frame.LoadFile(stream, wxBITMAP_TYPE_JPEG) || !frame.IsOk();
            picture = decodeFailed ? wxImage() : frame;
        }
        return true;
    }

    wxString status()
    {
        std::lock_guard<std::mutex> lock(mutex);
        if (decodeFailed) return wxGetTranslation("Camera unavailable");
        switch (state) {
        case State::Connecting: return wxGetTranslation("Connecting...");
        case State::Live: return wxGetTranslation("Live");
        case State::Waiting: return wxGetTranslation("Waiting for a new frame");
        case State::Unavailable: return wxGetTranslation("Camera unavailable");
        default: return wxGetTranslation("Camera off");
        }
    }
};

} // namespace Slic3r::GUI
