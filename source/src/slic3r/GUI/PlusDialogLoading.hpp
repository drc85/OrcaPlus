#pragma once

#include "I18N.hpp"
#include <wx/dcbuffer.h>
#include <wx/panel.h>
#include <wx/stattext.h>
#include <wx/timer.h>
#include <cmath>

namespace Slic3r { namespace GUI {

// Cover the web view, without hiding or resizing it. WebView2 needs a visible,
// laid-out host to start; the page reports back after populating its first list.
class PlusDialogLoading final : public wxPanel
{
public:
    PlusDialogLoading(wxWindow* parent, bool dark)
        : wxPanel(parent, wxID_ANY, wxPoint(0, 0), parent->GetClientSize(), wxBORDER_NONE), m_timer(this)
    {
        SetBackgroundStyle(wxBG_STYLE_PAINT);
        SetBackgroundColour(wxColour(dark ? "#2C2C31" : "#FAFAFB"));
        m_label = new wxStaticText(this, wxID_ANY, _L("Loading") + wxString::FromUTF8("\xE2\x80\xA6"));
        m_label->SetForegroundColour(wxColour(dark ? "#F4F4F5" : "#26262C"));
        m_label->SetBackgroundColour(GetBackgroundColour());
        SetName(m_label->GetLabel());
        Bind(wxEVT_PAINT, &PlusDialogLoading::paint, this);
        Bind(wxEVT_TIMER, &PlusDialogLoading::tick, this, m_timer.GetId());
        position();
        m_timer.Start(80);
    }

    static PlusDialogLoading* current(wxWindow* parent)
    {
        for (auto* child : parent->GetChildren())
            if (auto* cover = dynamic_cast<PlusDialogLoading*>(child); cover && cover->IsShown())
                return cover;
        return nullptr;
    }

    static void finish(wxWindow* parent)
    {
        if (auto* cover = current(parent)) {
            cover->m_timer.Stop();
            cover->Hide();
        }
    }

private:
    wxTimer m_timer;
    wxStaticText* m_label = nullptr;
    int m_ticks = 0;

    void position()
    {
        SetSize(GetParent()->GetClientSize());
        const wxSize size = GetClientSize();
        const wxSize text = m_label->GetBestSize();
        m_label->SetSize((size.x - text.x) / 2, size.y / 2 + FromDIP(17), text.x, text.y);
        Raise();
    }

    void tick(wxTimerEvent&)
    {
        if (!IsShownOnScreen()) return;
        ++m_ticks;
        // A missing or stalled renderer must leave a usable way out. A late
        // response still dismisses the cover without starting a second load.
        if (m_ticks == 500) {
            m_label->SetLabel(_L("Still loading. You can close this window and try again."));
            SetName(m_label->GetLabel());
        }
        if (m_ticks == 1 || m_ticks == 500 || GetSize() != GetParent()->GetClientSize())
            position();
        Refresh(false);
    }

    void paint(wxPaintEvent&)
    {
        wxAutoBufferedPaintDC dc(this);
        const wxColour bg = GetBackgroundColour();
        dc.SetBackground(wxBrush(bg));
        dc.Clear();
        dc.SetPen(*wxTRANSPARENT_PEN);
        const wxSize size = GetClientSize();
        const int radius = FromDIP(15);
        for (int i = 0; i < 10; ++i) {
            const double a = (m_ticks - i) * 0.6283185307179586;
            auto shade = [i](int base, int accent) { return base + (accent - base) * (12 - i) / 12; };
            dc.SetBrush(wxBrush(wxColour(shade(bg.Red(), 255), shade(bg.Green(), 147), shade(bg.Blue(), 86))));
            dc.DrawCircle(size.x / 2 + wxRound(radius * std::sin(a)),
                          size.y / 2 - FromDIP(12) - wxRound(radius * std::cos(a)), FromDIP(3));
        }
    }
};

}} // namespace Slic3r::GUI
