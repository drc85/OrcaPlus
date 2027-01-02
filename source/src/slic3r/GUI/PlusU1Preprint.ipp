// Included by Plater.cpp in Slic3r::GUI. All data belongs to this print job.
struct U1Head
{
    wxString label;
    wxString color;
    double diameter = 0;
    bool loaded = true;
};

struct U1Filament
{
    int tool = 0;
    wxString label;
    wxString color;
    double diameter = 0;
};

struct U1Preprint
{
    wxBitmap image;
    wxString filename, time, material, printer;
    std::vector<U1Filament> filaments;
    std::array<U1Head, 4> heads;
    std::array<int, 4> mapping{{0, 1, 2, 3}};
    bool level = false, flow = false, timelapse = false, live = false;
    bool mainsail = false;
    bool switchToDevice = true;
    wxString blocked;
};

// Clicking an already assigned toolhead swaps the two assignments. Keep a
// permutation even for unused tools, so a four-colour job can always be edited.
static void u1AssignHead(std::array<int, 4> &mapping, int source, int destination)
{
    if (source < 0 || source >= 4 || destination < 0 || destination >= 4) return;
    auto previous = std::find(mapping.begin(), mapping.end(), destination);
    if (previous != mapping.end()) std::swap(*previous, mapping[source]);
    else mapping[source] = destination;
}

static wxColour u1FilamentColour(const wxString &hex)
{
    const wxString rgb = hex.StartsWith("#") ? hex.Mid(1) : hex;
    unsigned long value = 0;
    if ((rgb.size() != 6 && rgb.size() != 8) || !rgb.Left(6).ToULong(&value, 16)) return wxNullColour;
    return wxColour((value >> 16) & 255, (value >> 8) & 255, value & 255);
}

// Use one owned, non-activating window above the native scroll area. A child
// overlay in the dialog can be painted behind the page and its controls.
class U1HeadDetails final : public wxFrame
{
public:
    explicit U1HeadDetails(wxWindow *host)
        : wxFrame(host, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
                  wxFRAME_TOOL_WINDOW | wxFRAME_NO_TASKBAR | wxBORDER_NONE), m_guard(this)
    {
        SetName("U1 toolhead details");
        SetBackgroundStyle(wxBG_STYLE_PAINT);
        SetCanFocus(false);
#ifdef __WXMSW__
        // Bind to this dialog only. Do not stay above unrelated windows.
        const HWND hwnd = (HWND)GetHandle();
        ::SetWindowLongPtrW(hwnd, GWLP_HWNDPARENT, reinterpret_cast<LONG_PTR>(host->GetHandle()));
        ::SetWindowLongPtrW(hwnd, GWL_EXSTYLE, ::GetWindowLongPtrW(hwnd, GWL_EXSTYLE) | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW);
#endif
        Bind(wxEVT_PAINT, [this](wxPaintEvent &) {
            wxAutoBufferedPaintDC dc(this);
            dc.SetBackground(wxBrush(GetParent()->GetBackgroundColour()));
            dc.Clear();
            PlusU1Hover::draw(dc, *this, GetClientRect(), m_title, m_material, m_colour, m_nozzle);
        });
        // Moving the dialog, scrolling or switching apps can skip a leave event.
        Bind(wxEVT_TIMER, [this](wxTimerEvent &) {
            if (!m_card || !canShow(*m_card) || m_card->GetScreenRect() != m_anchor)
                dismiss();
        }, m_guard.GetId());
    }

    void present(wxWindow &card, const wxString &title, const wxString &material,
                 const wxColour &colour, const wxString &nozzle)
    {
        if (!canShow(card)) { dismiss(); return; }
        const int display = wxDisplay::GetFromWindow(&card);
        const wxRect area = display == wxNOT_FOUND ? wxGetClientDisplayRect() : wxDisplay(display).GetClientArea();
        const wxSize size = PlusU1Hover::size(card, false);
        if (area.width < size.x) { dismiss(); return; }
        const wxRect anchor = card.GetScreenRect();
        const int gap = card.FromDIP(4);
        const int x = std::clamp(anchor.x + (anchor.width - size.x) / 2, area.x, area.x + area.width - size.x);
        int y = anchor.y - size.y - gap;
        if (y < area.y) y = anchor.y + anchor.height + gap;
        if (y + size.y > area.y + area.height) { dismiss(); return; }

        m_card = &card;
        m_anchor = anchor;
        m_title = title;
        m_material = material;
        m_colour = colour;
        m_nozzle = nozzle;
        SetSize(x, y, size.x, size.y);
#ifdef __WXMSW__
        const HWND hwnd = (HWND)GetHandle();
        const int corner = card.FromDIP(22);
        HRGN shape = ::CreateRoundRectRgn(0, 0, size.x + 1, size.y + 1, corner, corner);
        if (shape && !::SetWindowRgn(hwnd, shape, FALSE)) ::DeleteObject(shape);
#endif
        ShowWithoutActivating();
#ifdef __WXMSW__
        ::SetWindowPos(hwnd, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
#endif
        Refresh(false);
        m_guard.Start(80);
    }

    void dismiss(wxWindow *card = nullptr)
    {
        if (card && m_card.get() != card) return;
        m_guard.Stop();
        m_card.Release();
        Hide();
    }

private:
    bool canShow(wxWindow &card) const
    {
        if (card.IsBeingDeleted() || !card.IsShownOnScreen() || !GetParent() || GetParent()->IsBeingDeleted() ||
            !GetParent()->IsShownOnScreen() || !GetParent()->IsEnabled() || wxWindow::GetCapture()) return false;
#ifdef __WXMSW__
        if (::GetForegroundWindow() != (HWND)GetParent()->GetHandle()) return false;
#endif
        return card.GetScreenRect().Contains(wxGetMousePosition());
    }

    wxTimer m_guard;
    wxWeakRef<wxWindow> m_card;
    wxRect m_anchor;
    wxString m_title, m_material, m_nozzle;
    wxColour m_colour;
};

// One focusable hit target for the entire card, including its preview and text.
class U1ChoiceCard final : public wxControl
{
public:
    U1ChoiceCard(wxWindow *parent, const wxBitmap &icon, const wxString &title,
                 const wxString &description, const wxColour &colour, bool source, const wxString &nozzle = {},
                 U1HeadDetails *details = nullptr)
        : wxControl(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE),
          m_icon(icon), m_title(title), m_description(description), m_nozzle(nozzle), m_colour(colour), m_details(details), m_source(source)
    {
        SetBackgroundStyle(wxBG_STYLE_PAINT);
        SetFont(source ? Label::Body_11.Bold() : Label::Body_10.Bold());
        const int text_width = GetTextExtent(source ? wxString(wxS("Filament Color 4  \u2192  TOOLHEAD 4")) : title).x;
        const int icon_width = icon.IsOk() ? icon.GetWidth() + FromDIP(4) : 0;
        SetMinSize(wxSize(std::max(FromDIP(128), text_width + icon_width + FromDIP(20)),
                          std::max(FromDIP(source ? 50 : 64), (source ? 2 : 3) * GetCharHeight() + FromDIP(10))));
        SetCursor(wxCursor(wxCURSOR_HAND));
        SetName(title + "  " + nozzle + "  " + description);
        Bind(wxEVT_PAINT, &U1ChoiceCard::paint, this);
        Bind(wxEVT_ENTER_WINDOW, [this](wxMouseEvent &) {
            m_hover = true;
            if (m_details) m_details->present(*this, m_title, m_description, m_colour, m_nozzle);
            Refresh(false);
        });
        Bind(wxEVT_MOTION, [this](wxMouseEvent &e) {
            // Moving or activating the modal can put the pointer inside a
            // card before the first enter event is delivered.
            if (m_details && !m_details->IsShown() && !e.Dragging() && !HasCapture())
                m_details->present(*this, m_title, m_description, m_colour, m_nozzle);
            e.Skip();
        });
        Bind(wxEVT_LEAVE_WINDOW, [this](wxMouseEvent &) {
            m_hover = false;
            if (m_details) m_details->dismiss(this);
            Refresh(false);
        });
        Bind(wxEVT_MOVE, [this](wxMoveEvent &e) {
            if (m_details) m_details->dismiss(this);
            e.Skip();
        });
        Bind(wxEVT_SET_FOCUS, [this](wxFocusEvent &e) { Refresh(); e.Skip(); });
        Bind(wxEVT_KILL_FOCUS, [this](wxFocusEvent &e) { Refresh(); e.Skip(); });
        Bind(wxEVT_LEFT_DOWN, [this](wxMouseEvent &) {
            if (m_details) m_details->dismiss(this);
            SetFocus();
            CaptureMouse();
        });
        Bind(wxEVT_MOUSE_CAPTURE_LOST, [](wxMouseCaptureLostEvent &) {});
        Bind(wxEVT_LEFT_UP, [this](wxMouseEvent &e) {
            if (!HasCapture()) return;
            ReleaseMouse();
            if (GetClientRect().Contains(e.GetPosition())) activate();
        });
        Bind(wxEVT_KEY_DOWN, [this](wxKeyEvent &e) {
            const int key = e.GetKeyCode();
            if (key == WXK_RETURN || key == WXK_NUMPAD_ENTER || key == WXK_SPACE) activate();
            else e.Skip();
        });
    }

    void updateChoice(bool selected, int source = -1, int destination = -1)
    {
        m_selected = selected;
        if (m_source) {
            m_title = wxString::Format(wxS("Filament Color %d  \u2192  TOOLHEAD %d"), source + 1, destination + 1);
            SetName(m_title + "  " + m_description);
            SetToolTip(GetName());
        }
        Refresh();
    }

private:
    void activate()
    {
        if (m_details) m_details->dismiss(this);
        wxCommandEvent event(wxEVT_BUTTON, GetId());
        event.SetEventObject(this);
        ProcessWindowEvent(event);
    }

    void paint(wxPaintEvent &)
    {
        wxAutoBufferedPaintDC buffer(this);
        buffer.SetBackground(wxBrush(GetParent()->GetBackgroundColour()));
        buffer.Clear();
        wxGCDC dc(buffer);
        const bool dark = wxGetApp().dark_mode();
        const wxColour accent(dark ? "#FFAD7B" : "#AD4512");
        const wxColour normal(dark ? "#EEEEF2" : "#222229");
        const wxColour outline(dark ? "#55555F" : "#C7C7CF");
        const wxColour fill(m_selected ? (dark ? "#473733" : "#FFF0E6") :
                            m_hover ? (dark ? "#414149" : "#E9E9F0") : (dark ? "#34343C" : "#FFFFFF"));
        const int unit = FromDIP(1), pad = FromDIP(8), gap = FromDIP(4);
        wxRect rect = GetClientRect();
        rect.Deflate(unit);
        dc.SetPen(wxPen(m_selected || m_hover || HasFocus() ? accent : outline, m_selected ? FromDIP(2) : unit));
        dc.SetBrush(wxBrush(fill));
        dc.DrawRoundedRectangle(rect, FromDIP(8));

        int x = pad;
        const int mid = GetClientSize().y / 2;
        if (m_icon.IsOk()) {
            dc.DrawBitmap(m_icon, x, mid - m_icon.GetHeight() / 2, true);
            x += m_icon.GetWidth() + gap;
        }
        const int right = GetClientSize().x - pad;
        dc.SetFont(GetFont());
        dc.SetTextForeground(m_selected ? accent : normal);
        const int line = dc.GetCharHeight() + unit;
        const int top = mid - (m_source ? line : 3 * line / 2);
        dc.DrawText(m_title, x, top);
        dc.SetFont(Label::Body_10);
        dc.SetTextForeground(normal);
        if (!m_source)
            dc.DrawText(m_nozzle, x, top + line);
        const int y = top + (m_source ? line : 2 * line);
        if (m_colour.IsOk()) {
            const int size = FromDIP(12);
            dc.SetBrush(wxBrush(m_colour));
            dc.SetPen(wxPen(wxColour("#85858C"), unit));
            dc.DrawRoundedRectangle(x, y + (dc.GetCharHeight() - size) / 2, size, size, FromDIP(3));
            x += size + gap;
        }
        dc.DrawText(wxControl::Ellipsize(m_description, dc, wxELLIPSIZE_END, right - x), x, y);
    }

    wxBitmap m_icon;
    wxString m_title, m_description, m_nozzle;
    wxColour m_colour;
    wxWeakRef<U1HeadDetails> m_details;
    bool m_source, m_hover = false, m_selected = false;
};

bool plusU1Preprint(wxWindow *parent, U1Preprint &job)
{
    wxDialog dlg(parent, wxID_ANY, _L("Print Preprocessing"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE);
    const auto dip = [&](int n) { return dlg.FromDIP(n); };
    const bool dark = wxGetApp().dark_mode();
    const wxColour accent(dark ? "#FFAD7B" : "#AD4512");
    const wxColour background(dark ? "#29292F" : "#F7F7FA");
    const wxColour foreground(dark ? "#EEEEF2" : "#222229");
    dlg.SetBackgroundColour(background);
    dlg.SetForegroundColour(foreground);
    const int gap = dip(8), pad = dip(16);
    auto *outer = new wxBoxSizer(wxVERTICAL);
    auto *page = new wxScrolledWindow(&dlg, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL | wxBORDER_NONE);
    page->SetBackgroundColour(background);
    page->SetForegroundColour(foreground);
    page->SetScrollRate(0, dip(12));
    auto *content = new wxBoxSizer(wxVERTICAL);
    page->SetSizer(content);
    outer->Add(page, 1, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, pad);

    auto label = [&](const wxString &text, const wxFont &font, bool shorten = false) {
        auto *item = new wxStaticText(page, wxID_ANY, "", wxDefaultPosition, wxDefaultSize,
                                      shorten ? wxST_ELLIPSIZE_MIDDLE | wxST_NO_AUTORESIZE : 0);
        item->SetFont(font);
        item->SetLabelText(text);
        if (shorten) {
            item->SetMinSize(wxSize(dip(80), item->GetCharHeight() + dip(4)));
            item->SetToolTip(text);
        }
        return item;
    };
    std::vector<wxStaticText *> headings;
    auto section = [&](const wxString &title, wxBoxSizer *holder = nullptr) {
        if (!holder) holder = content;
        if (!headings.empty()) holder->AddSpacer(dip(14));
        auto *row = new wxBoxSizer(wxHORIZONTAL);
        headings.push_back(label(title, Label::Body_12.Bold()));
        row->Add(headings.back(), 0, wxALIGN_CENTER_VERTICAL);
        row->AddStretchSpacer();
        holder->Add(row, 0, wxEXPAND | wxBOTTOM, gap);
        return row;
    };
    auto button = [&](wxWindow *owner, const wxString &text, int width, bool primary = false) {
        auto *btn = new Button(owner, text);
        btn->SetStyle(primary ? ButtonStyle::Confirm : ButtonStyle::Regular, ButtonType::Compact);
        btn->SetFont(Label::Body_11);
        btn->SetMinSize(wxSize(std::max(dip(width), btn->GetTextExtent(text).x + 2 * gap), dip(30)));
        return btn;
    };
    auto diameter = [](double value) -> wxString {
        if (!(value > 0) || !std::isfinite(value)) return _L("Unknown");
        return from_u8(get_diameter_string(float(value))) + " mm";
    };
    auto swatch = [&](wxBoxSizer *row, const wxString &hex) {
        const wxColour colour = u1FilamentColour(hex);
        if (!colour.IsOk()) return;
        auto *chip = new wxPanel(page, wxID_ANY, wxDefaultPosition, wxSize(dip(13), dip(13)), wxBORDER_NONE);
        // Draw the actual filament colour, independent of the dialog theme.
        chip->Bind(wxEVT_PAINT, [chip, colour](wxPaintEvent &) {
            wxPaintDC dc(chip);
            dc.SetPen(wxPen(wxColour("#85858C")));
            dc.SetBrush(wxBrush(colour));
            dc.DrawRoundedRectangle(chip->GetClientRect(), chip->FromDIP(3));
        });
        row->Add(chip, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, dip(5));
    };

    auto *summary = new wxBoxSizer(wxHORIZONTAL);
    auto *info = new wxBoxSizer(wxVERTICAL);
    section(_L("Model Information"), info);
    auto *model = new wxBoxSizer(wxHORIZONTAL);
    if (job.image.IsOk()) {
        wxImage image = job.image.ConvertToImage();
        const double scale = double(dip(68)) / std::max(image.GetWidth(), image.GetHeight());
        image.Rescale(std::max(1, int(scale * image.GetWidth())), std::max(1, int(scale * image.GetHeight())), wxIMAGE_QUALITY_HIGH);
        model->Add(new wxStaticBitmap(page, wxID_ANY, wxBitmap(image)), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, pad);
    }
    auto *details = new wxBoxSizer(wxVERTICAL);
    details->Add(label(job.filename, Label::Body_12.Bold(), true), 0, wxEXPAND | wxBOTTOM, gap);
    auto *stats = new wxBoxSizer(wxHORIZONTAL);
    auto *clock = new wxStaticBitmap(page, wxID_ANY, create_scaled_bitmap("model_time", page, 17));
    clock->SetToolTip(_L("Estimated printing time"));
    stats->Add(clock, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, dip(5));
    stats->Add(label(job.time.empty() ? _L("Unknown") : job.time, Label::Body_11), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, pad);
    wxString material = job.material;
    if (job.filaments.size() == 1) {
        const auto &f = job.filaments.front();
        swatch(stats, f.color);
        if (!f.label.empty()) material = f.label;
    } else {
        auto *weight = new wxStaticBitmap(page, wxID_ANY, create_scaled_bitmap("model_weight", page, 17));
        weight->SetToolTip(_L("Filament used"));
        stats->Add(weight, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, dip(5));
    }
    stats->Add(label(material.empty() ? _L("Unknown") : material, Label::Body_11, true), 1, wxALIGN_CENTER_VERTICAL);
    details->Add(stats, 0, wxEXPAND);
    model->Add(details, 1, wxALIGN_CENTER_VERTICAL);
    info->Add(model, 0, wxEXPAND);
    section(_L("Printer"), info);
    info->Add(label(job.printer, Label::Body_12, true), 0, wxEXPAND);
    summary->Add(info, 1, wxEXPAND | wxRIGHT, pad);

    auto *printer = new wxBoxSizer(wxVERTICAL);
    const wxString coverPath = from_u8(resources_dir()) + "/profiles/Snapmaker/Snapmaker U1_cover.png";
    wxImage cover;
    if (wxFileExists(coverPath) && cover.LoadFile(coverPath, wxBITMAP_TYPE_PNG)) {
        cover.Rescale(dip(84), dip(84), wxIMAGE_QUALITY_HIGH);
        printer->Add(new wxStaticBitmap(page, wxID_ANY, wxBitmap(cover)), 0, wxALIGN_CENTER_HORIZONTAL | wxBOTTOM, gap);
    }
    summary->Add(printer, 0, wxALIGN_BOTTOM);
    content->Add(summary, 0, wxEXPAND);

    auto *filamentTitle = section(_L("Configure Filament"));
    filamentTitle->Add(label(job.live ? _L("Printer") : _L("Profile"), Label::Body_10), 0, wxALIGN_CENTER_VERTICAL);

    // Always show the source color and its assigned head, including single-color jobs.
    // Keep edits local until Start Print.
    auto mapping = job.mapping;
    std::array<U1ChoiceCard *, 4> sources{}, heads{};
    std::array<bool, 4> used{};
    bool inputValid = !job.filaments.empty() && job.filaments.size() <= 4;
    int active = -1;
    auto *materials = new wxGridSizer(0, job.filaments.size() == 1 ? 1 : 2, gap, gap);
    for (const auto &f : job.filaments) {
        if (f.tool < 0 || f.tool >= 4 || used[f.tool]) {
            inputValid = false;
            continue;
        }
        used[f.tool] = true;
        if (active == -1) active = f.tool;
        auto *source = new U1ChoiceCard(page, wxNullBitmap, "", f.label, u1FilamentColour(f.color), true);
        sources[f.tool] = source;
        materials->Add(source, 0, wxEXPAND);
    }
    if (materials->GetItemCount()) content->Add(materials, 0, wxEXPAND | wxBOTTOM, gap);
    else delete materials;

    wxWeakRef<U1HeadDetails> headTip(new U1HeadDetails(&dlg));
    dlg.Bind(wxEVT_ACTIVATE, [headTip](wxActivateEvent &event) {
        if (!event.GetActive() && headTip) headTip->dismiss();
        event.Skip();
    });
    auto *rack = new wxGridSizer(1, 4, 0, gap);
    const wxBitmap icon = create_scaled_bitmap("plus_u1_printhead", page, 56);
    for (int i = 0; i < 4; ++i) {
        const auto &head = job.heads[i];
        const wxString title = wxString::Format("TOOLHEAD %d", i + 1);
        const wxString loaded = !head.loaded ? _L("Empty") : head.label.empty() ? _L("Unknown") : head.label;
        heads[i] = new U1ChoiceCard(page, icon, title, loaded, head.loaded ? u1FilamentColour(head.color) : wxNullColour, false, diameter(head.diameter), headTip.get());
        rack->Add(heads[i], 0, wxEXPAND);
    }
    content->Add(rack, 0, wxEXPAND);

    section(_L("Print Preferences"));
    auto *options = new wxWrapSizer(wxHORIZONTAL);
    auto option = [&](wxSizer *row, const wxString &text, bool checked) {
        auto *pair = new wxBoxSizer(wxHORIZONTAL);
        auto *box = new ::CheckBox(page);
        box->SetName(text);
        box->SetValue(checked);
        pair->Add(box, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, dip(4));
        auto *caption = label(text, Label::Body_10);
        caption->Bind(wxEVT_LEFT_UP, [box](wxMouseEvent &) { box->SetValue(!box->GetValue()); });
        pair->Add(caption, 0, wxALIGN_CENTER_VERTICAL);
        row->Add(pair, 0, wxRIGHT | wxBOTTOM, gap);
        return box;
    };
    auto *flow = option(options, _L("Extrusion Flow Calibration"), job.flow);
    auto *timelapse = option(options, _L("Time-lapse Camera"), job.timelapse);
    auto *level = option(options, _L("Auto Leveling"), job.level);
    content->Add(options, 0, wxEXPAND);
    auto *route = new wxBoxSizer(wxHORIZONTAL);
    auto *switchToDevice = option(route, _L("Switch to Device after sending"), job.switchToDevice);
    route->AddStretchSpacer();
    bool mainsail = job.mainsail;
    auto *nativeView = button(page, "SnOrca", 88, !mainsail);
    auto *ipView = button(page, "Mainsail (IP)", 108, mainsail);
    auto selectView = [&](bool web) {
        mainsail = web;
        nativeView->SetStyle(web ? ButtonStyle::Regular : ButtonStyle::Confirm, ButtonType::Compact);
        ipView->SetStyle(web ? ButtonStyle::Confirm : ButtonStyle::Regular, ButtonType::Compact);
        nativeView->Refresh();
        ipView->Refresh();
    };
    nativeView->Bind(wxEVT_BUTTON, [&](wxCommandEvent &) { selectView(false); });
    ipView->Bind(wxEVT_BUTTON, [&](wxCommandEvent &) { selectView(true); });
    route->Add(nativeView, 0, wxRIGHT, dip(3));
    route->Add(ipView);
    content->Add(route, 0, wxEXPAND | wxTOP, gap);

    auto *footer = new wxBoxSizer(wxHORIZONTAL);
    auto *warning = new wxStaticText(&dlg, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxST_ELLIPSIZE_END | wxST_NO_AUTORESIZE);
    warning->SetFont(Label::Body_10);
    warning->SetMinSize(wxSize(dip(100), warning->GetCharHeight() + dip(4)));
    footer->Add(warning, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, gap);
    auto *cancel = button(&dlg, _L("Cancel"), 88);
    auto *start = button(&dlg, _L("Start Print"), 120, true);
    footer->Add(cancel, 0, wxRIGHT, gap);
    footer->Add(start);
    outer->Add(footer, 0, wxEXPAND | wxALL, pad);
    const int display = wxDisplay::GetFromWindow(parent);
    const wxRect bounds = display == wxNOT_FOUND ? wxGetClientDisplayRect() : wxDisplay(display).GetClientArea();
    const wxSize ideal = content->CalcMin();
    const int height = std::min(ideal.y, std::max(dip(180), bounds.height - dip(142)));
    page->SetMinSize(wxSize(std::max(dip(568), ideal.x) + (height < ideal.y ? dip(20) : 0), height));
    dlg.SetSizerAndFit(outer);
    wxGetApp().UpdateDlgDarkUI(&dlg);
    if (dark) {
        dlg.SetBackgroundColour(background);
        page->SetBackgroundColour(background);
        for (auto *child : page->GetChildren()) {
            if (dynamic_cast<wxStaticText *>(child) || dynamic_cast<wxStaticBitmap *>(child)) {
                child->SetBackgroundColour(background);
                child->SetForegroundColour(foreground);
            }
        }
        warning->SetBackgroundColour(background);
    }
    for (auto *heading : headings) heading->SetForegroundColour(accent);
    warning->SetForegroundColour(accent);

    auto validate = [&]() {
        wxString issue;
        std::array<bool, 4> assigned{};
        if (!job.blocked.empty()) issue = job.blocked;
        else if (!job.live) issue = _L("Check the U1 connection.");
        else if (!inputValid) issue = _L("Check the U1 filament assignments.");
        else if (job.printer.empty() || job.filename.empty()) issue = _L("Check the printer and filename.");
        else for (const auto &f : job.filaments) {
            const int dest = mapping[f.tool];
            if (dest < 0 || dest >= 4 || assigned[dest]) {
                issue = _L("Assign each filament to a different toolhead.");
                break;
            }
            if (!job.heads[dest].loaded) {
                issue = wxString::Format("TOOLHEAD %d   ", dest + 1) + _L("Load filament or select another toolhead.");
                break;
            }
            const double actual = job.heads[dest].diameter;
            if (!(f.diameter > 0 && actual > 0 && std::abs(f.diameter - actual) < 0.001)) {
                issue = wxString::Format("TOOLHEAD %d   ", dest + 1) + _L("Check nozzle diameters.") + "  " + diameter(f.diameter);
                break;
            }
            assigned[dest] = true;
        }
        warning->SetLabelText(issue);
        warning->SetToolTip(issue);
        start->Enable(issue.empty());
        return issue.empty();
    };
    auto refreshChoices = [&]() {
        for (int i = 0; i < 4; ++i) {
            if (sources[i]) sources[i]->updateChoice(i == active, i, mapping[i]);
            heads[i]->updateChoice(active >= 0 && mapping[active] == i);
        }
        validate();
    };
    for (int i = 0; i < 4; ++i) {
        if (sources[i]) sources[i]->Bind(wxEVT_BUTTON, [&, i](wxCommandEvent &) {
            active = i;
            refreshChoices();
        });
        heads[i]->Bind(wxEVT_BUTTON, [&, i](wxCommandEvent &) {
            u1AssignHead(mapping, active, i);
            refreshChoices();
        });
    }

    cancel->Bind(wxEVT_BUTTON, [&](wxCommandEvent &) { dlg.EndModal(wxID_CANCEL); });
    bool confirmed = false;
    start->Bind(wxEVT_BUTTON, [&](wxCommandEvent &) {
        if (!validate()) return;
        confirmed = true;
        dlg.EndModal(wxID_OK);
    });
    refreshChoices();
    cancel->SetFocus();
    dlg.CentreOnParent();
    const int result = dlg.ShowModal();
    if (headTip) headTip->dismiss();
    if (result != wxID_OK || !confirmed || !validate()) return false;
    // Keep local edits while changing printers. Only Start Print can confirm the job.
    job.mapping = mapping;
    job.flow = flow->GetValue();
    job.level = level->GetValue();
    job.timelapse = timelapse->GetValue();
    job.switchToDevice = switchToDevice->GetValue();
    job.mainsail = mainsail;
    return true;
}
