#include "CheckBox.hpp"

#include "../wxExtensions.hpp"
#include <wx/anybutton.h>
#include <wx/dcclient.h>
#include <wx/dialog.h>
#include <wx/utils.h>
#include <wx/gdicmn.h>
#include <wx/checklst.h>
#include <wx/tglbtn.h>

#ifdef __WXGTK__
#include "../GUI_Utils.hpp"
#endif
#ifdef __WXOSX__
#include "slic3r/GUI/Accessibility/AccessibilityMac.h"
#endif

CheckBox::CheckBox(wxWindow *parent, int id)
    : wxBitmapToggleButton(parent, id, wxNullBitmap, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE)
    , m_on(this, "check_on", 18)
    , m_half(this, "check_half", 18)
    , m_off(this, "check_off", 18)
    , m_on_disabled(this, "check_on_disabled", 18)
    , m_half_disabled(this, "check_half_disabled", 18)
    , m_off_disabled(this, "check_off_disabled", 18)
    , m_on_focused(this, "check_on_focused", 18)
    , m_half_focused(this, "check_half_focused", 18)
    , m_off_focused(this, "check_off_focused", 18)
{
	//SetBackgroundStyle(wxBG_STYLE_TRANSPARENT);
	if (parent)
		SetBackgroundColour(parent->GetBackgroundColour());
#ifdef __WXMSW__
    // Global and Objects share pooled fields. Resolve the current surface after
    // reparenting, and draw only the checkbox bitmap on its background.
    Bind(wxEVT_PAINT, [this](wxPaintEvent& event) {
        auto* surface = GetParent();
        while (surface && !surface->IsTopLevel() && surface->GetName() != "PlusProcessSurface")
            surface = surface->GetParent();
        const bool process = surface && !surface->IsTopLevel();
        wxPaintDC dc(this);
        dc.SetBackground(wxBrush((process ? surface : GetParent())->GetBackgroundColour()));
        dc.Clear();
        const bool highlight = HasFocus() || GetScreenRect().Contains(wxGetMousePosition());
        // Draw the same orange asset in upload dialogs, bypassing native
        // toggle tinting. Preserve disabled and mixed-state icons.
        if(!m_half_checked && IsEnabled()){
            const auto sz=GetClientSize();
            int d=std::min({sz.x,sz.y,FromDIP(16)}),x=(sz.x-d)/2,y=(sz.y-d)/2;
            if(!GetValue()){
                dc.SetPen(wxPen(wxColour(highlight?"#FF995F":"#828287"),FromDIP(1)));
                dc.SetBrush(*wxTRANSPARENT_BRUSH);dc.DrawRoundedRectangle(x,y,d,d,FromDIP(3));return;
            }
            dc.SetPen(*wxTRANSPARENT_PEN);
            dc.SetBrush(wxBrush(wxColour(highlight?"#FFB08A":"#FF906F")));
            dc.DrawRoundedRectangle(x,y,d,d,FromDIP(3));
            dc.SetPen(wxPen(*wxBLACK,FromDIP(2)));
            dc.DrawLine(x+d/5,y+d/2,x+2*d/5,y+7*d/10);
            dc.DrawLine(x+2*d/5,y+7*d/10,x+4*d/5,y+3*d/10);
            return;
        }
        const auto bitmap =
                            !IsEnabled() ? GetBitmapDisabled() : highlight ? GetBitmapCurrent() : GetBitmapLabel();
        if (bitmap.IsOk()) {
            const auto size = GetClientSize();
            dc.DrawBitmap(bitmap, (size.x-bitmap.GetWidth())/2, (size.y-bitmap.GetHeight())/2, true);
        }
    });
#endif
    Bind(wxEVT_TOGGLEBUTTON, [this](auto& e) { m_half_checked = false; update(); e.Skip(); });
#ifdef __WXOSX__ // State not fully implement on MacOS
    Bind(wxEVT_SET_FOCUS, &CheckBox::updateBitmap, this);
    Bind(wxEVT_KILL_FOCUS, &CheckBox::updateBitmap, this);
    Bind(wxEVT_ENTER_WINDOW, &CheckBox::updateBitmap, this);
    Bind(wxEVT_LEAVE_WINDOW, &CheckBox::updateBitmap, this);
#endif

#ifdef __WXGTK__
    Slic3r::GUI::RemoveButtonBorder(this);
#endif

    Rescale();
#ifdef __WXOSX__
    applyAccessibility();
#endif
}

void CheckBox::SetValue(bool value)
{
    if (wxBitmapToggleButton::GetValue() != value) {
        wxBitmapToggleButton::SetValue(value);
        update();
    }
}

void CheckBox::SetHalfChecked(bool value)
{
	m_half_checked = value;
	update();
}

void CheckBox::Rescale()
{
    m_on.msw_rescale();
    m_half.msw_rescale();
    m_off.msw_rescale();
    m_on_disabled.msw_rescale();
    m_half_disabled.msw_rescale();
    m_off_disabled.msw_rescale();
    m_on_focused.msw_rescale();
    m_half_focused.msw_rescale();
    m_off_focused.msw_rescale();
    SetSize(m_on.GetBmpSize());
    SetMinSize(m_on.GetBmpSize());
    update();
}

void CheckBox::update()
{
	SetBitmapLabel((m_half_checked ? m_half : GetValue() ? m_on : m_off).bmp());
    SetBitmapDisabled((m_half_checked ? m_half_disabled : GetValue() ? m_on_disabled : m_off_disabled).bmp());
#ifdef __WXMSW__
    SetBitmapFocus((m_half_checked ? m_half_focused : GetValue() ? m_on_focused : m_off_focused).bmp());
#endif
    SetBitmapCurrent((m_half_checked ? m_half_focused : GetValue() ? m_on_focused : m_off_focused).bmp());
#ifdef __WXOSX__
    wxCommandEvent e(wxEVT_UPDATE_UI);
    updateBitmap(e);
#endif
}

#ifdef __WXMSW__

CheckBox::State CheckBox::GetNormalState() const { return State_Normal; }

bool CheckBox::MSWCommand(WXUINT param, WXWORD id)
{
    // Owner-drawn, so a double click sends BN_DBLCLK besides the click wxAnyButton makes of it,
    // and wxToggleButton toggles on both. Ignore it so a double click toggles twice, not three times.
    return param == BN_DBLCLK || wxBitmapToggleButton::MSWCommand(param, id);
}

#endif


#ifdef __WXOSX__

bool CheckBox::Enable(bool enable)
{
    bool result = wxBitmapToggleButton::Enable(enable);
    if (result) {
        m_disable = !enable;
        wxCommandEvent e(wxEVT_ACTIVATE);
        updateBitmap(e);
    }
    return result;
}

wxBitmap CheckBox::DoGetBitmap(State which) const
{
    if (m_disable) {
        return wxBitmapToggleButton::DoGetBitmap(State_Disabled);
    }
    if (m_focus) {
        return wxBitmapToggleButton::DoGetBitmap(State_Current);
    }
    return wxBitmapToggleButton::DoGetBitmap(which);
}

void CheckBox::updateBitmap(wxEvent & evt)
{
    evt.Skip();
    if (evt.GetEventType() == wxEVT_ENTER_WINDOW) {
        m_hover = true;
    } else if (evt.GetEventType() == wxEVT_LEAVE_WINDOW) {
        m_hover = false;
    } else {
        if (evt.GetEventType() == wxEVT_SET_FOCUS) {
            m_focus = true;
        } else if (evt.GetEventType() == wxEVT_KILL_FOCUS) {
            m_focus = false;
        }
        wxMouseEvent e;
        if (m_hover)	
            OnEnterWindow(e);
        else
            OnLeaveWindow(e);
    }
}

void CheckBox::DoSetToolTipText(const wxString& tip)
{
    wxWindow::DoSetToolTipText(tip);
    // The accessible name comes from the tooltip, which callers set after construction.
    applyAccessibility();
}

void CheckBox::applyAccessibility()
{
    // This is an NSButton-backed control, so apply() only fills in the accessible name
    // and Voice Control identifier; the checkbox role, checked value and press action
    // are already reported natively by AppKit.
    Slic3r::GUI::Accessibility::Descriptor desc;
    desc.role = Slic3r::GUI::Accessibility::Role::Checkbox;
    Slic3r::GUI::Accessibility::apply(this, desc);
}
	
#endif
