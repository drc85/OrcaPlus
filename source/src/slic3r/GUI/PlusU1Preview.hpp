#pragma once
#include "OrcaPlusMonitor.hpp"
#include "PlusU1Camera.hpp"
#include "PlusU1Target.hpp"

namespace Slic3r::GUI {

// A workspace is a separate process. Keep U1 frames in memory, scoped to
// its window, without passing a URL, IP or API key to the generic monitor.
bool plusU1LiveFrame(const std::string &preset, const DynamicPrintConfig &target, wxImage &picture);

class PlusU1Preview {
    static constexpr auto channel = L"OrcaPLUS.U1Preview";
    static constexpr auto watch = L"OrcaPLUS.U1Watch";
    static constexpr int maxWidth = 640, maxHeight = 480;
    struct Frame {
        volatile LONG sequence;
        ULONGLONG updated;
        int width, height;
        unsigned char rgb[maxWidth * maxHeight * 3];
    };
    HWND owner = nullptr;
    HANDLE mapping = nullptr;
    Frame *output = nullptr;
    PlusU1Camera camera;
    DynamicPrintConfig connection;
    std::string preset;
    bool streaming = false;
    wxImage image;

    static std::wstring name(HWND window, UINT_PTR token)
    {
        return L"Local\\OrcaPlus.U1." + std::to_wstring(UINT_PTR(window)) + L"." + std::to_wstring(token);
    }

    void reset()
    {
        if (streaming) camera.stop();
        streaming = false;
        connection.clear();
        image = wxImage();
        preset.clear();
        if (output) {
            SetPropW(owner,channel,HANDLE(1));
            UnmapViewOfFile(output);
            output = nullptr;
        }
        if (mapping) { CloseHandle(mapping); mapping = nullptr; }
    }

    bool open()
    {
        GUID guid{};
        if (FAILED(CoCreateGuid(&guid))) return false;
        UINT_PTR token = 0;
        memcpy(&token,&guid,sizeof(token));
        if (token < 2) return false;
        HANDLE map = CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(Frame),name(owner,token).c_str());
        if (!map) return false;
        if (GetLastError() == ERROR_ALREADY_EXISTS) { CloseHandle(map); return false; }
        mapping = map;
        output = static_cast<Frame*>(MapViewOfFile(map,FILE_MAP_WRITE,0,0,sizeof(Frame)));
        if (!output || !SetPropW(owner,channel,HANDLE(token))) { reset(); return false; }
        return true;
    }

    void publish()
    {
        const double ratio = std::min({1.,double(maxWidth)/image.GetWidth(),double(maxHeight)/image.GetHeight()});
        auto scaled = image.Scale(std::max(1,int(image.GetWidth()*ratio)),std::max(1,int(image.GetHeight()*ratio)));
        if (!scaled.IsOk() || (!output && !open())) return;
        // A single UI writer. Readers discard a copy if a newer frame arrives mid-copy.
        InterlockedIncrement(&output->sequence);
        output->width = scaled.GetWidth();
        output->height = scaled.GetHeight();
        memcpy(output->rgb,scaled.GetData(),size_t(output->width)*output->height*3);
        output->updated = GetTickCount64();
        InterlockedIncrement(&output->sequence);
    }

public:
    ~PlusU1Preview() { detach(); }

    void detach()
    {
        if (!owner) return;
        reset();
        RemovePropW(owner,watch);
        RemovePropW(owner,channel);
        owner = nullptr;
    }

    void update(HWND window, const std::string &active)
    {
        if (active.empty() || !PlusU1Target::activeU1()) { detach(); return; }
        if (!owner) {
            owner = window;
            SetPropW(owner,channel,HANDLE(1));
        }
        const auto request = UINT_PTR(GetPropW(owner,watch));
        if (!request || GetTickCount64()-request > 2400) {
            if (!preset.empty()) reset();
            return;
        }

        DynamicPrintConfig target;
        wxString label;
        if (!PlusU1Target::resolve(target,label)) { reset(); return; }
        if (preset != active || !PlusU1Target::sameConnection(connection,target)) {
            reset();
            preset = active;
            connection = target;
        }

        wxImage live;
        if (plusU1LiveFrame(preset,target,live)) {
            if (streaming) { camera.stop(); streaming = false; }
            image = live;
        } else {
            if (!streaming) {
                image = wxImage();
                camera.start(target);
                streaming = true;
            }
            camera.getFrame(image);
        }
        if (image.IsOk()) publish();
        else if (output) output->updated = 0;
    }

    static bool request(HWND window)
    {
        if (!GetPropW(window,channel)) return false;
        SetPropW(window,watch,HANDLE(UINT_PTR(GetTickCount64())));
        return true;
    }

    static wxBitmap frame(HWND window, int width, int height, bool *cached = nullptr)
    {
        if (!request(window)) return plusFrame(window,width,height,cached);
        if (cached) *cached = false;
        auto token = UINT_PTR(GetPropW(window,channel));
        if (width < 1 || height < 1 || token < 2) return {};
        HANDLE map = OpenFileMappingW(FILE_MAP_READ,FALSE,name(window,token).c_str());
        if (!map) return {};
        auto *src = static_cast<const Frame*>(MapViewOfFile(map,FILE_MAP_READ,0,0,sizeof(Frame)));
        CloseHandle(map);
        if (!src) return {};
        wxImage copy;
        const LONG seq = src->sequence;
        MemoryBarrier();
        const int w = src->width, h = src->height;
        if (seq && !(seq & 1) && w > 0 && w <= maxWidth && h > 0 && h <= maxHeight &&
            src->updated && GetTickCount64()-src->updated < 3000) {
            copy.Create(w,h,false);
            if (copy.IsOk()) memcpy(copy.GetData(),src->rgb,size_t(w)*h*3);
        }
        MemoryBarrier();
        const bool stable = seq == src->sequence && token == UINT_PTR(GetPropW(window,channel));
        UnmapViewOfFile(src);
        if (!stable || !copy.IsOk()) return {};
        const double scale = std::min(double(width)/w,double(height)/h);
        return wxBitmap(copy.Scale(std::max(1,int(w*scale)),std::max(1,int(h*scale))));
    }
};
}
