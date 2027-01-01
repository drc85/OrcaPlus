// The nozzle rack shares its list and selection event with the native flow
// picker, including translated names and sparse NozzleVolumeType values.
class PlusFlowSlider final : public wxControl {
    ComboBox *picker;
    int preview = -1;
    int hit(int x) const {
        const int n = int(picker->GetCount());
        return n ? std::clamp(x * n / std::max(1, GetClientSize().x), 0, n - 1) : -1;
    }
    void choose(int i) {
        preview = -1;
        Refresh();
        if (i < 0 || i >= int(picker->GetCount()) || i == picker->GetSelection())
            return;
        picker->SetSelection(i);
        wxCommandEvent event(wxEVT_COMBOBOX, picker->GetId());
        event.SetEventObject(picker);
        event.SetInt(i);
        picker->GetEventHandler()->ProcessEvent(event);
    }
    void draw(wxPaintEvent &) {
        wxAutoBufferedPaintDC dc(this);
        dc.SetBackground(wxBrush(GetParent()->GetBackgroundColour()));
        dc.Clear();
        const int n = int(picker->GetCount()), w = GetClientSize().x, h = GetClientSize().y;
        if (!n || w < n || h < 2) return;
        const bool dark = wxGetApp().dark_mode();
        const int r = FromDIP(6);
        dc.SetPen(*wxTRANSPARENT_PEN);
        dc.SetBrush(wxBrush(wxColour(dark ? "#232328" : "#E4E4E8")));
        dc.DrawRoundedRectangle(0, 0, w, h, r);
        for (int i = 0; i < n; ++i) {
            const int x = i*w/n, width = (i+1)*w/n-x;
            const bool on = (preview < 0 ? picker->GetSelection() : preview) == i;
            if (on) {
                dc.SetBrush(wxBrush(wxColour("#FFA36D")));
                dc.DrawRoundedRectangle(x, 0, width, h, r);
            }
            wxFont font = Label::Body_10;
            dc.SetFont(font);
            wxString label = picker->GetString(i);
            while (font.GetPointSize() > 7 && dc.GetTextExtent(label).x > width-FromDIP(4)) {
                font.SetPointSize(font.GetPointSize()-1);
                dc.SetFont(font);
            }
            if (dc.GetTextExtent(label).x > width-FromDIP(4)) {
                const auto type = NozzleVolumeType(intptr_t(picker->GetClientData(i)));
                label = type == nvtHybrid ? wxString("Hybrid") : plus_flow_label(type);
            }
            dc.SetTextForeground(wxColour(on ? "#201612" : dark ? "#EBEBEF" : "#232328"));
            const wxRect area(x, 0, width, h);
            wxDCClipper clip(dc, area);
            dc.DrawLabel(label, area, wxALIGN_CENTER);
            if (on && HasFocus()) {
                dc.SetPen(wxPen(wxColour("#853F22")));
                dc.DrawLine(x+r,h-FromDIP(3),x+width-r,h-FromDIP(3));
                dc.SetPen(*wxTRANSPARENT_PEN);
            }
        }
    }
public:
    PlusFlowSlider(wxWindow *parent, ComboBox *model)
        : wxControl(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE | wxWANTS_CHARS), picker(model) {
        SetName("Nozzle flow slider");
        SetBackgroundStyle(wxBG_STYLE_PAINT);
        SetMinSize(FromDIP(wxSize(190, 24)));
        SetCursor(wxCursor(wxCURSOR_HAND));
        Hide();
        Bind(wxEVT_PAINT, &PlusFlowSlider::draw, this);
        Bind(wxEVT_LEFT_DOWN, [this](wxMouseEvent &e) {
            SetFocus();
            preview = hit(e.GetX());
            if (!HasCapture()) CaptureMouse();
            Refresh();
        });
        Bind(wxEVT_MOTION, [this](wxMouseEvent &e) {
            int i = hit(e.GetX());
            if (HasCapture()) {
                if (i != preview) { preview = i; Refresh(); }
            } else if (i >= 0 && GetToolTipText() != picker->GetString(i)) {
                SetToolTip(picker->GetString(i));
            }
        });
        Bind(wxEVT_LEFT_UP, [this](wxMouseEvent &e) {
            if (!HasCapture()) return;
            ReleaseMouse();
            choose(hit(e.GetX()));
        });
        Bind(wxEVT_MOUSE_CAPTURE_LOST, [this](wxMouseCaptureLostEvent &) { preview = -1; Refresh(); });
        Bind(wxEVT_KEY_DOWN, [this](wxKeyEvent &e) {
            const int i = picker->GetSelection();
            switch (e.GetKeyCode()) {
            case WXK_LEFT: case WXK_UP: choose(i-1); break;
            case WXK_RIGHT: case WXK_DOWN: choose(i+1); break;
            case WXK_HOME: choose(0); break;
            case WXK_END: choose(int(picker->GetCount())-1); break;
            default: e.Skip();
            }
        });
        Bind(wxEVT_SET_FOCUS, [this](wxFocusEvent &e) { Refresh(); e.Skip(); });
        Bind(wxEVT_KILL_FOCUS, [this](wxFocusEvent &e) { Refresh(); e.Skip(); });
    }
};
