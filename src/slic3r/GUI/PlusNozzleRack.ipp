// The nozzle cards show physical addresses, not a dense list of installed hotends.
// The printer backend and ToolOrdering own address mapping and G-code generation.
// Included by Plater.cpp after collect_multi_nozzle_rack_from_machine().
static wxString plus_flow_label(NozzleVolumeType flow)
{
    switch (flow) {
    case nvtStandard:      return "Std";
    case nvtHighFlow:      return "HF";
    case nvtTPU285:        return "TPU285";
    case nvtTPUHighFlow:   return "TPU HF";
    case nvtE3DHighFlow:   return "E3D";
    case nvtExtraHighFlow: return "XHF";
    default:               return "?";
    }
}

void ExtruderGroup::RefreshNozzles()
{
    if (!nozzle_strip || !wxGetApp().preset_bundle)
        return;
    auto &bundle = *wxGetApp().preset_bundle;
    auto &printer = bundle.printers.get_edited_preset();
    const auto &cfg = printer.config;
    const auto *sizes = cfg.option<ConfigOptionFloats>("nozzle_diameter");
    const bool rack = is_single_ext_multi_nozzle(cfg);
    if (!rack || !sizes || sizes->values.empty()) {
        nozzle_is_rack = false;
        nozzle_cards.clear();
        nozzle_strip->Hide();
        SetEditEnabled(false);
        return;
    }
    const auto &project = bundle.project_config;
    std::vector<PlusNozzleCard> cards;
    wxString source = _L("Profile");
    int mounted = -1;
    if (rack) {
        const auto defaults = get_default_nozzle_volume_slots(cfg, 0);
        const size_t count = defaults.size();
        if (count < 2)
            return;
        for (auto type : defaults)
            cards.push_back({sizes->values.front(), type});
        auto install = [&](const std::vector<int> &slots, const std::vector<double> &diameters,
                           const std::vector<int> &types) {
            if (slots.empty() || slots.size() > count || diameters.size() != slots.size() || types.size() != slots.size())
                return false;
            std::vector<PlusNozzleCard> next(count);
            for (size_t i = 0; i < slots.size(); ++i) {
                if (slots[i] < 0 || size_t(slots[i]) >= count || next[slots[i]].diameter > 0 ||
                    !(diameters[i] > 0 && std::isfinite(diameters[i])) || types[i] < 0 ||
                    types[i] > nvtMaxNozzleVolumeType || types[i] == nvtHybrid)
                    return false;
                next[slots[i]] = {diameters[i], NozzleVolumeType(types[i])};
            }
            cards.swap(next);
            return true;
        };
        const auto *idx = project.option<ConfigOptionInts>("extruder_nozzle_slot");
        const auto *dia = project.option<ConfigOptionFloats>("extruder_nozzle_diameter");
        const auto *vol = project.option<ConfigOptionEnumsGeneric>("extruder_nozzle_volume_type");
        if (idx && dia && vol && install(idx->values, dia->values, vol->values))
            source = _L("Project");

        auto *manager = wxGetApp().getDeviceManager();
        auto *machine = manager ? manager->get_selected_machine() : nullptr;
        if (machine && machine->is_connected() && printer.get_printer_type(&bundle) == machine->get_show_printer_type()) {
            const auto real = collect_multi_nozzle_rack_from_machine(machine, int(count));
            if (install(real.slots, real.diameters, real.volume_types)) {
                source = _L("Printer");
                if (auto address = machine->GetNozzleSystem()->GetMountedNozzleAddrId(MAIN_EXTRUDER_ID))
                    mounted = *address;
            }
        }
    }
    if (cards.empty())
        return;
    const bool changed = nozzle_cards != cards || nozzle_source != source || nozzle_mounted != mounted ||
                         nozzle_is_rack != rack || !nozzle_strip->IsShown();
    if (!changed)
        return;
    nozzle_cards = std::move(cards);
    nozzle_mounted = mounted;
    nozzle_source = source;
    nozzle_is_rack = rack;
    nozzle_strip->Show();
    SetEditEnabled(rack);
    if (rack)
        SetCount(int(std::count_if(nozzle_cards.begin(), nozzle_cards.end(), [](const auto &card) { return card.diameter > 0; })));
    nozzle_strip->SetCursor(wxCursor(rack ? wxCURSOR_HAND : wxCURSOR_ARROW));
    nozzle_strip->SetToolTip(_L("Click a nozzle to edit the rack. A connected printer supplies its actual slots when slicing."));
    ScaleNozzles();
    Layout();
}

void ExtruderGroup::ScaleNozzles()
{
    if (!nozzle_strip || nozzle_cards.empty())
        return;
    const bool dark = wxGetApp().dark_mode();
    nozzle_full = create_scaled_bitmap(dark ? "prepare_nozzle_normal_dark" : "prepare_nozzle_normal", nozzle_strip, 24);
    nozzle_empty = create_scaled_bitmap(dark ? "prepare_nozzle_empty_dark" : "prepare_nozzle_empty", nozzle_strip, 24);
    const int rows = (int(nozzle_cards.size()) + 8) / 9;
    nozzle_strip->SetMinSize(wxSize(-1, FromDIP(16 + rows * 76)));
    nozzle_strip->Refresh();
}

void ExtruderGroup::PaintNozzles(wxPaintEvent &)
{
    wxAutoBufferedPaintDC dc(nozzle_strip);
    dc.SetBackground(wxBrush(GetBackgroundColour()));
    dc.Clear();
    if (nozzle_cards.empty())
        return;
    const bool dark = wxGetApp().dark_mode();
    const wxColour label(dark ? "#EEEEF2" : "#24242A");
    const wxColour accent(dark ? "#FFA36D" : "#B74912");
    const wxColour dim(dark ? "#B7B7C1" : "#595965");
    const int w = nozzle_strip->GetClientSize().x;
    const int cols = std::min(9, int(nozzle_cards.size()));
    dc.SetFont(Label::Body_10);
    dc.SetTextForeground(dim);
    dc.DrawText(nozzle_source, FromDIP(2), 0);
    for (int i = 0; i < int(nozzle_cards.size()); ++i) {
        const auto &card = nozzle_cards[i];
        const int col = i % cols;
        const int x = col * w / cols + FromDIP(1);
        const int y = FromDIP(16 + (i / cols) * 76);
        const int width = (col + 1) * w / cols - x - FromDIP(1);
        if (width <= 0)
            continue;
        const bool active = i == nozzle_mounted || i == nozzle_hover;
        dc.SetPen(active ? wxPen(accent) : *wxTRANSPARENT_PEN);
        dc.SetBrush(wxBrush(wxColour(dark ? (active ? "#57423C" : "#3C3C43") : (active ? "#FFE7D6" : "#EDEDF1"))));
        dc.DrawRoundedRectangle(x, y, width, FromDIP(73), FromDIP(4));
        dc.SetTextForeground(active ? accent : label);
        auto line = [&](const wxString &s, int dy) {
            wxFont f = Label::Body_10;
            dc.SetFont(f);
            while (dc.GetTextExtent(s).x > width - FromDIP(1) && f.GetPointSize() > 6) {
                f.SetPointSize(f.GetPointSize() - 1);
                dc.SetFont(f);
            }
            dc.DrawText(s, x + (width - dc.GetTextExtent(s).x) / 2, y + FromDIP(dy));
        };
        line(wxString::Format("%d", i + 1), 1);
        const auto &icon = card.diameter > 0 ? nozzle_full : nozzle_empty;
        if (icon.IsOk())
            dc.DrawBitmap(icon, x + (width - icon.GetWidth()) / 2, y + FromDIP(15), true);
        line(card.diameter > 0 ? from_u8(get_diameter_string(float(card.diameter))) : wxString("-"), 41);
        dc.SetTextForeground(card.diameter > 0 ? label : dim);
        line(card.diameter > 0 ? plus_flow_label(card.type) : wxString("-"), 55);
    }
}

// Editing is a local slicing choice. The printer remains authoritative at the next
// sync and before a connected slice. No physical nozzle-change command is sent.
void ExtruderGroup::EditNozzles(int focus)
{
    RefreshNozzles();
    if (!nozzle_is_rack || nozzle_cards.empty() || !wxGetApp().plater())
        return;
    auto &bundle = *wxGetApp().preset_bundle;
    const auto &cfg = bundle.printers.get_edited_preset().config;
    const auto printer_name = bundle.printers.get_edited_preset().name;
    const auto initial = nozzle_cards;
    const auto model = cfg.opt_string("printer_model");
    const auto *ams_idx = cfg.option<ConfigOptionInts>("ams_nozzle_idx");
    const int port = ams_idx && !ams_idx->values.empty() ? ams_idx->values.front() : -1;
    const bool ams = port >= 0 && size_t(port) < initial.size();
    std::map<double, std::set<NozzleVolumeType>> options;
    // Use this model's actual diameter / variant combinations. Hybrid is a
    // summary for an entire extruder, never a physical hotend.
    for (const auto &preset : bundle.printers) {
        const auto &c = preset.config;
        if (!is_single_ext_multi_nozzle(c) || c.opt_string("printer_model") != model)
            continue;
        const double diameter = primary_nozzle_diameter(c);
        if (diameter <= 0)
            continue;
        for (auto type : get_default_nozzle_volume_slots(c, 0))
            if (type != nvtHybrid)
                options[diameter].insert(type);
        for (const auto &choice : flow_choices(c, 0))
            if (choice.first != nvtHybrid)
                options[diameter].insert(choice.first);
    }
    for (const auto &card : initial)
        if (card.diameter > 0 && card.type != nvtHybrid)
            options[card.diameter].insert(card.type);

    const int n = int(initial.size());
    auto picks = initial; // Index always means the physical address, even for empty sockets.
    for (auto &p : picks)
        if (!(p.diameter > 0) || p.type == nvtHybrid)
            p = PlusNozzleCard{};
    int active = focus >= 0 && focus < n ? focus : 0;
    int hover = -1;
    const bool dark = wxGetApp().dark_mode();
    const wxColour accent(dark ? "#FFA36D" : "#B74912");
    const wxColour text(dark ? "#F0EFF4" : "#24242A");
    const wxColour muted(dark ? "#BABAC5" : "#5D5D69");
    wxDialog dlg(this, wxID_ANY, _L("Nozzle Settings"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE);
    auto *outer = new wxBoxSizer(wxVERTICAL);
    const int pad = FromDIP(16);
    auto *title = new wxStaticText(&dlg, wxID_ANY, _L("Installed hotends") + "  /  " + nozzle_source);
    title->SetFont(Label::Body_13.Bold());
    outer->Add(title, 0, wxALL, pad);

    // Every other position is in the back row. Use the same coordinates for
    // drawing and hit-testing so the links land between the front-row cards.
    auto *board = new wxPanel(&dlg, wxID_ANY);
    board->SetBackgroundStyle(wxBG_STYLE_PAINT);
    board->SetMinSize(FromDIP(wxSize(568, 248)));
    outer->Add(board, 0, wxEXPAND | wxLEFT | wxRIGHT, pad);
    const wxBitmap pencil = create_scaled_bitmap("edit", board, 13);
    const wxBitmap full = create_scaled_bitmap(dark ? "prepare_nozzle_normal_dark" : "prepare_nozzle_normal", board, 40);
    const wxBitmap empty = create_scaled_bitmap(dark ? "prepare_nozzle_empty_dark" : "prepare_nozzle_empty", board, 40);
    auto card_rect = [&](int i) {
        const int w = board->GetClientSize().x;
        const int step = std::min(FromDIP(62), w / (n + 1));
        const int x = (w + (2 * i - n + 1) * step) / 2;
        const int half = std::max(1, step - FromDIP(6));
        return wxRect(x - half, FromDIP(i % 2 ? 2 : 101), 2 * half, FromDIP(86));
    };
    auto nozzle_rect = [&](int i) {
        const wxRect card = card_rect(i);
        return wxRect(card.x + card.width / 2 - FromDIP(21), FromDIP(204), FromDIP(42), FromDIP(42));
    };
    auto hit = [&](const wxPoint &point) {
        for (int i = 0; i < n; ++i)
            if (card_rect(i).Contains(point) || nozzle_rect(i).Contains(point))
                return i;
        return -1;
    };
    board->Bind(wxEVT_PAINT, [&](wxPaintEvent &) {
        wxAutoBufferedPaintDC buffer(board);
        buffer.SetBackground(wxBrush(dlg.GetBackgroundColour()));
        buffer.Clear();
        wxGCDC smooth(buffer);
        wxDC &dc = smooth.IsOk() ? static_cast<wxDC &>(smooth) : static_cast<wxDC &>(buffer);
        const wxColour edge(dark ? "#595962" : "#C5C5CE");
        const wxColour surface(dark ? "#393940" : "#F2F2F6");
        const wxColour highlighted(dark ? "#4C3D39" : "#FFF0E5");
        const wxColour badge(dark ? "#55555F" : "#DBDBE2");
        const wxColour green("#139755");
        for (int i = 0; i < n; ++i) {
            const auto &p = picks[i];
            const bool installed = p.diameter > 0;
            const wxRect r = card_rect(i);
            const wxRect tip = nozzle_rect(i);
            const int cx = r.x + r.width / 2;
            dc.SetPen(wxPen(muted, 1, wxPENSTYLE_SHORT_DASH));
            dc.DrawLine(cx, r.GetBottom() + FromDIP(2), cx, tip.y);
            const wxBitmap &icon = installed ? full : empty;
            if (icon.IsOk())
                dc.DrawBitmap(icon, cx - icon.GetWidth() / 2, tip.y + (tip.height - icon.GetHeight()) / 2, true);
            dc.SetBrush(wxBrush(i == active ? highlighted : surface));
            dc.SetPen(wxPen(i == active || i == hover ? accent : edge, i == active ? FromDIP(2) : 1));
            dc.DrawRoundedRectangle(r, FromDIP(7));
            const wxPoint center(r.x + FromDIP(19), r.y + FromDIP(18));
            dc.SetPen(*wxTRANSPARENT_PEN);
            dc.SetBrush(wxBrush(i == active ? accent : badge));
            dc.DrawCircle(center, FromDIP(11));
            dc.SetTextForeground(i == active ? wxColour(dark ? "#24242A" : "#FFFFFF") : text);
            dc.SetFont(Label::Body_10.Bold());
            const wxString number = wxString::Format("%d", i + 1);
            const auto size = dc.GetTextExtent(number);
            dc.DrawText(number, center.x - size.x / 2, center.y - size.y / 2);
            if (pencil.IsOk())
                dc.DrawBitmap(pencil, r.GetRight() - FromDIP(18) - pencil.GetWidth(), center.y - pencil.GetHeight() / 2, true);
            if (installed) {
                const int x = r.GetRight(), y = r.y;
                const wxPoint flag[] = {{x - FromDIP(19), y}, {x, y}, {x, y + FromDIP(19)}};
                dc.SetBrush(wxBrush(green));
                dc.DrawPolygon(3, flag);
                dc.SetPen(wxPen(*wxWHITE, FromDIP(1)));
                dc.DrawLine(x - FromDIP(10), y + FromDIP(5), x - FromDIP(7), y + FromDIP(8));
                dc.DrawLine(x - FromDIP(7), y + FromDIP(8), x - FromDIP(3), y + FromDIP(3));
            }
            auto field = [&](const wxString &key, wxString value, int dy, const wxString &short_value) {
                const int margin = FromDIP(8);
                dc.SetFont(Label::Body_9);
                dc.SetTextForeground(muted);
                const int room = r.width - 2 * margin;
                const int key_width = dc.GetTextExtent(key).x;
                if (key_width + FromDIP(4) + dc.GetTextExtent(value).x > room)
                    value = short_value;
                const int value_width = dc.GetTextExtent(value).x;
                if (key_width + FromDIP(4) + value_width <= room)
                    dc.DrawText(key, r.x + margin, r.y + FromDIP(dy));
                dc.SetTextForeground(installed ? text : muted);
                dc.DrawText(value, r.GetRight() - margin - value_width, r.y + FromDIP(dy));
            };
            const wxString diameter = installed ? from_u8(get_diameter_string(float(p.diameter))) : wxString("-");
            field(_L("Diameter"), diameter, 36, diameter);
            field(_L("Type"), installed ? from_u8(get_nozzle_volume_type_string(p.type)) : _L("Empty"),
                  59, installed ? plus_flow_label(p.type) : wxString("-"));
        }
    });
    board->Bind(wxEVT_MOTION, [&](wxMouseEvent &e) {
        const int index = hit(e.GetPosition());
        if (index != hover) {
            hover = index;
            board->SetCursor(wxCursor(hover >= 0 ? wxCURSOR_HAND : wxCURSOR_ARROW));
            board->Refresh(false);
        }
    });
    board->Bind(wxEVT_LEAVE_WINDOW, [&](wxMouseEvent &) {
        hover = -1;
        board->SetCursor(wxCursor(wxCURSOR_ARROW));
        board->Refresh(false);
    });

    // A shared editor keeps every address keyboard-accessible and only offers
    // valid flow types for the selected diameter.
    auto *editor = new wxBoxSizer(wxHORIZONTAL);
    auto selector = [&](const wxString &name, int width) {
        auto *label = new wxStaticText(&dlg, wxID_ANY, name);
        label->SetFont(Label::Body_10);
        editor->Add(label, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(6));
        auto *box = new ComboBox(&dlg, wxID_ANY, "", wxDefaultPosition, FromDIP(wxSize(width, 28)), 0, nullptr, wxCB_READONLY);
        box->SetName(name);
        box->GetDropDown().SetUseContentWidth(true);
        editor->Add(box, 0, wxALIGN_CENTER_VERTICAL);
        return box;
    };
    auto *address = selector(_L("Nozzle"), 72);
    editor->AddStretchSpacer();
    auto *diameter = selector(_L("Diameter"), 108);
    editor->AddStretchSpacer();
    auto *flow = selector(_L("Type"), 158);
    outer->Add(editor, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, pad);
    for (int i = 0; i < n; ++i)
        address->Append(wxString::Format("#%d", i + 1));
    std::vector<double> diameters {0};
    diameter->Append(_L("Empty"));
    for (const auto &entry : options) {
        diameters.push_back(entry.first);
        diameter->Append(from_u8(get_diameter_string(float(entry.first))) + " mm");
    }
    std::vector<NozzleVolumeType> flows;
    auto edit = [&](int index) {
        if (index < 0 || index >= n)
            return;
        active = index;
        const auto &p = picks[index];
        address->SetSelection(index);
        const auto selected = std::find(diameters.begin(), diameters.end(), p.diameter);
        diameter->SetSelection(int(selected - diameters.begin()));
        flows.clear();
        flow->Clear();
        if (p.diameter > 0) {
            for (auto type : options.at(p.diameter)) {
                flows.push_back(type);
                flow->Append(from_u8(get_nozzle_volume_type_string(type)));
            }
            flow->SetSelection(int(std::find(flows.begin(), flows.end(), p.type) - flows.begin()));
        } else {
            flow->Append("-");
            flow->SetSelection(0);
        }
        flow->Enable(p.diameter > 0);
        board->Refresh(false);
    };

    int val4 = 0, val1 = 0;
    SpinInput *ext4 = nullptr, *ext1 = nullptr;
    if (ams) {
        AMSCountPopupWindow::GetAMSCount(0, val4, val1);
        const wxString caption = _L("External AMS") + wxString::Format("  (#%d)", port + 1);
        auto *toggle = new Button(&dlg, caption + "   +");
        toggle->SetStyle(ButtonStyle::Regular, ButtonType::Compact);
        outer->Add(toggle, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, pad);
        auto *row = new wxBoxSizer(wxHORIZONTAL);
        row->Add(new wxStaticText(&dlg, wxID_ANY, _L("AMS(4 slots)")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, pad);
        ext4 = new SpinInput(&dlg, {}, {}, wxDefaultPosition, {FromDIP(60), -1}, 0, 0, 4, val4);
        row->Add(ext4, 0, wxRIGHT, pad);
        row->AddStretchSpacer();
        row->Add(new wxStaticText(&dlg, wxID_ANY, _L("AMS(1 slot)")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, pad);
        ext1 = new SpinInput(&dlg, {}, {}, wxDefaultPosition, {FromDIP(60), -1}, 0, 0, 8, val1);
        row->Add(ext1);
        outer->Add(row, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, pad);
        outer->Hide(row);
        toggle->Bind(wxEVT_BUTTON, [&, toggle, row, caption](wxCommandEvent &) {
            const bool expand = !outer->IsShown(row);
            outer->Show(row, expand);
            toggle->SetLabel(caption + (expand ? "   -" : "   +"));
            dlg.Fit();
            dlg.Layout();
        });
    }

    auto *note = new wxStaticText(&dlg, wxID_ANY, _L("Local setup only. Connected printers report their actual slots before slicing."));
    note->SetFont(Label::Body_10);
    note->Wrap(FromDIP(568));
    outer->Add(note, 0, wxLEFT | wxRIGHT | wxTOP, pad);
    auto *footer = new wxBoxSizer(wxHORIZONTAL);
    auto *hint = new wxStaticText(&dlg, wxID_ANY, "");
    footer->Add(hint, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, pad);
    auto *confirm = new Button(&dlg, _L("Confirm"), "", 0, 0, wxID_OK);
    auto *cancel = new Button(&dlg, _L("Cancel"), "", 0, 0, wxID_CANCEL);
    confirm->SetStyle(ButtonStyle::Confirm, ButtonType::Compact);
    cancel->SetStyle(ButtonStyle::Regular, ButtonType::Compact);
    footer->Add(confirm, 0, wxRIGHT, pad);
    footer->Add(cancel);
    outer->Add(footer, 0, wxEXPAND | wxALL, pad);
    auto valid = [&]() {
        const bool any = std::any_of(picks.begin(), picks.end(), [](const auto &p) { return p.diameter > 0; });
        const bool ok = any && (!ams || (!ext4->GetValue() && !ext1->GetValue()) || picks[port].diameter > 0);
        hint->SetLabel(!any ? _L("Select at least one hotend.") : !ok ? _L("The AMS needs a hotend in its slot.") : wxString());
        confirm->Enable(ok);
        dlg.Layout();
        return ok;
    };
    board->Bind(wxEVT_LEFT_UP, [&](wxMouseEvent &e) {
        const int index = hit(e.GetPosition());
        if (index < 0)
            return;
        edit(index);
        const wxRect r = card_rect(index);
        const bool type_field = r.Contains(e.GetPosition()) && e.GetY() >= r.y + FromDIP(55) && flow->IsEnabled();
        auto *input = type_field ? flow : diameter;
        input->SetFocus();
        input->ForceDropdownOpen();
    });
    address->Bind(wxEVT_COMBOBOX, [&](wxCommandEvent &) { edit(address->GetSelection()); });
    diameter->Bind(wxEVT_COMBOBOX, [&](wxCommandEvent &) {
        const int index = diameter->GetSelection();
        if (index < 0 || size_t(index) >= diameters.size())
            return;
        auto &p = picks[active];
        if (index == 0) {
            p = PlusNozzleCard{};
        } else {
            p.diameter = diameters[index];
            const auto &allowed = options.at(p.diameter);
            if (!allowed.count(p.type))
                p.type = *allowed.begin();
        }
        edit(active);
        valid();
    });
    flow->Bind(wxEVT_COMBOBOX, [&](wxCommandEvent &) {
        const int index = flow->GetSelection();
        if (index >= 0 && size_t(index) < flows.size()) {
            picks[active].type = flows[index];
            board->Refresh(false);
        }
    });
    for (auto *spin : {ext4, ext1})
        if (spin) spin->Bind(wxEVT_SPINCTRL, [&](wxCommandEvent &) { valid(); });
    confirm->Bind(wxEVT_BUTTON, [&](wxCommandEvent &) { if (valid()) dlg.EndModal(wxID_OK); });
    cancel->Bind(wxEVT_BUTTON, [&](wxCommandEvent &) { dlg.EndModal(wxID_CANCEL); });
    edit(active);
    dlg.SetSizerAndFit(outer);
    wxGetApp().UpdateDlgDarkUI(&dlg);
    hint->SetForegroundColour(accent);
    dlg.CentreOnParent();
    valid();
    diameter->SetFocus();
    if (dlg.ShowModal() != wxID_OK || !valid() || printer_name != bundle.printers.get_edited_preset().name)
        return;

    MultiNozzleRackSlots rack;
    std::map<NozzleVolumeType, int> counts;
    bool changed = false;
    for (int i = 0; i < n; ++i) {
        const auto &p = picks[i];
        changed |= !(initial[i] == p);
        if (p.diameter <= 0)
            continue;
        rack.slots.push_back(i);
        rack.diameters.push_back(p.diameter);
        rack.volume_types.push_back(int(p.type));
        ++counts[p.type];
    }
    if (ams && (ext4->GetValue() != val4 || ext1->GetValue() != val1)) {
        AMSCountPopupWindow::SetAMSCount(0, ext4->GetValue(), ext1->GetValue());
        AMSCountPopupWindow::UpdateAMSCount(0, this);
    }
    if (!changed || rack.slots.empty())
        return;
    rack.counts = {int(rack.slots.size())};
    bundle.set_synced_multi_nozzle_rack(std::move(rack));
    bool first = true;
    for (const auto &entry : counts) {
        setExtruderNozzleCount(&bundle, 0, entry.first, entry.second, first);
        first = false;
    }
    wxGetApp().plater()->sidebar().pick_nozzle_volume_type(0, counts.size() > 1 ? nvtHybrid : counts.begin()->first);
    wxGetApp().plater()->update(false, true);
    RefreshNozzles();
}
