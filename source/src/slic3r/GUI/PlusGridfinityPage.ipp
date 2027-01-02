// Included in PlusExtensions after the script form controls have been defined.
// Keep the host UI separate from the plugin's mesh generation and saved config.
class GridfinityPage final : public wxPanel {
    using Model = GridfinityArt::Model;
    enum Kind { Bin, Divided, Pockets, Solid, Plate, Count };
    static constexpr const char *names[Count] = {"Bin", "Divided", "Pockets", "Solid", "Plate"};
    static constexpr const char *hints[Count] = {
        "Open storage bin", "Bin with separate compartments", "Circular pockets for small parts",
        "Solid blank for custom cutouts", "Baseplate with a socket for each grid cell"
    };
    struct Field {
        wxSizerItem *item;
        wxWindow *control;
    };
    struct Section {
        wxStaticText *title;
        std::vector<std::string> keys;
    };
    PluginCapabilityId capability;
    std::map<std::string, Field> fields;
    std::vector<Section> sections;
    // wxScrolledWindow normally sizes the children to the viewport when the
    // native bar is hidden. Keep the whole form laid out behind the scroll arrows.
    class FieldsWindow final : public wxScrolledWindow {
    public:
        using wxScrolledWindow::wxScrolledWindow;
        bool Layout() override {
            if (!GetSizer()) return wxScrolledWindow::Layout();
            GetSizer()->SetDimension(CalcScrolledPosition(wxPoint(0, 0)),
                                     wxSize(GetClientSize().x, GetVirtualSize().y));
            return true;
        }
    };
    wxScrolledWindow *page;
    wxPanel *preview, *tiles[Count];
    wxButton *up, *down;
    wxTimer timer{this};
    int direction = 0;
    bool updating = true;
    bool rebuilt = false;
    Model model;
    Kind current = Bin;
    int px(int n) const { return FromDIP(n); }
    int number(const char *key) const { return int(std::lround(scalar(key))); }
    double scalar(const char *key) const { return static_cast<wxSpinCtrlDouble *>(fields.at(key).control)->GetValue(); }
    bool checked(const char *key) const { return static_cast<wxCheckBox *>(fields.at(key).control)->GetValue(); }

    // Reject partial / older schemas before constructing any custom controls.
    // They still work with the generic plugin editor.
public:
    static bool supported(const Entry &entry, const Json &config) {
        if (!entry.gridfinity()) return false;
        std::map<std::string, int> keys;
        for (const auto &group : entry.form.at("categories"))
            for (const auto &field : group.at("fields"))
                ++keys[field.at("key").get<std::string>()];
        for (auto k : {"columns","rows","units","wall","floor","divx","divy","cd","depth","scoop"})
            if (keys[k] != 1 || !config.contains(k) || !config.at(k).is_number()) return false;
        for (auto k : {"baseplate","dividers","cut_cylinders","magnet_holes","screw_holes","only_corners","include_lip","rebuilt"})
            if (keys[k] != 1 || !config.contains(k) || !config.at(k).is_boolean()) return false;
        return true;
    }

private:
    void set(const std::string &key, const Json &value) {
        auto it = fields.find(key);
        if (it == fields.end()) return;
        auto *control = it->second.control;
        if (auto *spin = dynamic_cast<wxSpinCtrlDouble *>(control); spin && value.is_number())
            spin->SetValue(value.get<double>());
        else if (auto *box = dynamic_cast<wxCheckBox *>(control); box && value.is_boolean())
            box->SetValue(value.get<bool>());
        else if (auto *input = dynamic_cast<wxTextCtrl *>(control); input && value.is_string())
            input->ChangeValue(wxString::FromUTF8(value.get<std::string>()));
    }

    void select(Kind kind) {
        updating = true;
        set("baseplate", kind == Plate);
        // Keep dimensions, mounting options and the last bin when switching to a plate.
        if (kind != Plate) {
            set("dividers", false);
            set("cut_cylinders", kind == Pockets);
            int x = 1, y = 1;
            if (kind == Solid) x = y = 0;
            if (kind == Divided || kind == Pockets) {
                x = std::max(2, number("columns"));
                y = number("rows");
                if (kind == Pockets && y < 2) y = 2;
            }
            set("divx", x);
            set("divy", y);
        }
        updating = false;
        update(true);
    }

    void drawTile(wxPanel *tile, Kind kind) {
        wxAutoBufferedPaintDC dc(tile);
        dc.SetBackground(wxBrush(GetBackgroundColour()));
        dc.Clear();
        const bool active = current == kind;
        const bool hot = tile->HasFocus() || tile->GetScreenRect().Contains(wxGetMousePosition());
        const auto accent = PlusTheme::color(22);
        const auto bounds = tile->GetClientRect();
        Model example;
        if (kind == Divided) { example.divx = 2; example.divy = 2; }
        if (kind == Pockets) { example.divx = 3; example.divy = 2; example.round = true; example.diameter = 17; }
        if (kind == Solid) example.divx = example.divy = 0;
        if (kind == Plate) { example.plate = true; example.columns = 3; example.rows = 2; }
        if (auto gc = std::unique_ptr<wxGraphicsContext>(wxGraphicsContext::Create(dc))) {
            gc->SetPen(wxPen(active || hot ? accent : PlusTheme::color(2), active ? px(2) : px(1)));
            gc->SetBrush(wxBrush(active ? accent.ChangeLightness(31) : hot ? PlusTheme::color(2) : PlusTheme::color(1)));
            gc->DrawRoundedRectangle(px(1), px(1), bounds.width - px(2), bounds.height - px(2), px(6));
            GridfinityArt::draw(*gc, wxRect(px(4), px(5), bounds.width - px(8), bounds.height - px(26)), example,
                                active || hot ? accent : wxColour("#B9C1D0"));
        }
        auto font = plusBodyFont();
        font.SetPixelSize({0, px(12)});
        dc.SetFont(font);
        dc.SetTextForeground(active || hot ? accent : *wxWHITE);
        dc.DrawLabel(names[kind], wxRect(0, bounds.height - px(21), bounds.width, px(17)), wxALIGN_CENTER);
    }

    void drawPreview() {
        wxAutoBufferedPaintDC dc(preview);
        dc.SetBackground(wxBrush(GetBackgroundColour()));
        dc.Clear();
        const auto bounds = preview->GetClientRect();
        const auto accent = PlusTheme::color(22);
        const int right = bounds.width * 53 / 100;
        if (auto gc = std::unique_ptr<wxGraphicsContext>(wxGraphicsContext::Create(dc))) {
            gc->SetPen(*wxTRANSPARENT_PEN);
            gc->SetBrush(wxBrush(PlusTheme::color(1)));
            gc->DrawRoundedRectangle(0, 0, bounds.width, bounds.height, px(7));
            GridfinityArt::draw(*gc, wxRect(px(8), px(8), right - px(16), bounds.height - px(16)), model, accent);
        }
        auto line = [&](const wxString &s, int row, int size, const wxColour &ink) {
            auto font = plusBodyFont();
            font.SetPixelSize({0, px(size)});
            dc.SetFont(font);
            dc.SetTextForeground(ink);
            dc.DrawLabel(wxControl::Ellipsize(s, dc, wxELLIPSIZE_END, std::max(1, bounds.width - right - px(5))),
                         wxRect(right, bounds.height / 2 + px(20 * row - 30), bounds.width - right, px(19)), wxALIGN_CENTER_VERTICAL);
        };
        const auto &m = model;
        const int n = m.plate ? m.columns * m.rows : m.divx * m.divy;
        const wxString type = m.plate ? "Baseplate" : !n ? "Solid blank" : m.round ? "Round pockets" : n > 1 ? "Divided bin" : "Open bin";
        line(type, 0, 14, accent);
        const auto grid = wxString::Format("%d x %d grid", m.columns, m.rows);
        line(rebuilt ? grid + "  /  Rebuilt" : n > 0 ? grid + wxString::Format("  /  %d", n) + (m.plate ? (n == 1 ? " cell" : " cells") : (n == 1 ? " pocket" : " pockets")) : grid, 1, 12, *wxWHITE);
        const double h = m.plate ? (m.magnets ? 7.3 : 4.3) : m.units * 7. + (n && m.lip ? 4.4 : 0.);
        const auto dims = wxString::Format("%g x %g x %g mm", m.columns * 42. - (m.plate ? 0. : .5),
                                          m.rows * 42. - (m.plate ? 0. : .5), h);
        line(rebuilt ? wxString("Layout preview") : dims, 2, 12, wxColour("#D4D4DB"));
    }

    bool visible(const std::string &key) const {
        const auto &m = model;
        const bool bin = !m.plate, hollow = bin && m.divx && m.divy;
        if (key == "baseplate" || key == "cut_cylinders") return false; // chosen by the illustrated tiles
        if (key == "units") return bin && (!rebuilt || !fields.count("gridz") || scalar("gridz") == 0.);
        if (key == "dividers") return bin && current != Solid;
        if (key == "divx" || key == "divy") return hollow && !checked("dividers");
        if (key == "wall" || key == "floor") return hollow && !rebuilt;
        if (key == "include_lip" || key == "depth") return hollow;
        if (key == "cd" || key == "c_chamfer") return hollow && m.round;
        if (key == "scoop") return hollow && !m.round;
        if (key == "screw_holes") return bin;
        if (key == "only_corners") return (bin || !rebuilt) && (m.magnets || m.screws);
        if (key == "chamfer_holes") return m.magnets || m.screws || rebuilt;
        if (key == "crush_ribs") return m.magnets;
        if (key == "directory" || key == "openscad" || key == "fa" || key == "fs") return rebuilt;
        for (auto k : {"style_plate","style_hole","d_screw","d_screw_head","screw_spacing","n_screws",
                       "distancex","distancey","fitx","fity"})
            if (key == k) return rebuilt && m.plate;
        for (auto k : {"half_grid","gridz_define","gridz","height_internal","enable_zsnap","style_tab",
                       "place_tab","refined_holes","printable_hole_top","enable_thumbscrew"})
            if (key == k) return rebuilt && bin;
        return true;
    }

    void update(bool top = false) {
        if (updating) return;
        updating = true;
        auto &m = model;
        m.columns = number("columns"); m.rows = number("rows"); m.units = number("units");
        m.divx = checked("dividers") ? m.columns : number("divx");
        m.divy = checked("dividers") ? m.rows : number("divy");
        m.plate = checked("baseplate"); m.round = checked("cut_cylinders");
        m.wall = scalar("wall"); m.floor = scalar("floor");
        m.depth = scalar("depth"); m.scoop = scalar("scoop"); m.diameter = scalar("cd");
        m.lip = checked("include_lip"); m.magnets = checked("magnet_holes");
        m.screws = !m.plate && checked("screw_holes"); m.corners = checked("only_corners");
        rebuilt = checked("rebuilt");
        current = m.plate ? Plate : !m.divx || !m.divy ? Solid : m.round ? Pockets :
                  m.divx > 1 || m.divy > 1 || checked("dividers") ? Divided : Bin;
        bool changed = false;
        for (auto &section : sections) {
            bool any = false;
            for (const auto &key : section.keys) {
                const bool show = visible(key);
                auto *item = fields.at(key).item;
                if (item->IsShown() != show) { item->Show(show); changed = true; }
                any |= show;
            }
            if (section.title->IsShown() != any) { section.title->Show(any); changed = true; }
        }
        if (changed || top) {
            if (top) page->Scroll(0, 0);
            page->Layout();
            page->FitInside();
            if (page->GetViewStart().y > limit()) page->Scroll(0, limit());
        }
        for (auto *tile : tiles) tile->Refresh(false);
        preview->Refresh(false);
        arrows();
        updating = false;
    }

    int limit() const {
        const int overflow = page->GetVirtualSize().y - page->GetClientSize().y;
        return std::max(0, (overflow + px(12) - 1) / px(12));
    }
    void arrows() {
        const int y = page->GetViewStart().y;
        up->Show(y > 0);
        down->Show(y < limit());
        if ((direction < 0 && !up->IsShown()) || (direction > 0 && !down->IsShown())) timer.Stop();
    }
    void scroll(int dir, int steps) {
        page->Scroll(0, std::clamp(page->GetViewStart().y + dir * steps, 0, limit()));
        arrows();
    }
    wxButton *arrow(int dir) {
        auto *bar = new wxButton(this, wxID_ANY, dir < 0 ? L"\u25B2" : L"\u25BC", wxDefaultPosition,
                                 wxSize(-1, px(18)), wxBORDER_NONE | wxBU_EXACTFIT);
        bar->SetBackgroundColour(PlusTheme::color(1));
        bar->SetForegroundColour(PlusTheme::color(22));
        bar->SetName(dir < 0 ? "Scroll up" : "Scroll down");
        bar->Bind(wxEVT_BUTTON, [this, dir](wxCommandEvent &) { scroll(dir, 3); });
        bar->Bind(wxEVT_ENTER_WINDOW, [this, dir](wxMouseEvent &e) {
            direction = dir; timer.Start(85); e.Skip();
        });
        bar->Bind(wxEVT_LEAVE_WINDOW, [this](wxMouseEvent &e) { timer.Stop(); e.Skip(); });
        return bar;
    }

public:
    GridfinityPage(wxWindow *parent, Entry &entry, Readers &readers, const Json &config)
        : wxPanel(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxTAB_TRAVERSAL | wxCLIP_CHILDREN),
          capability(entry.id) {
        SetBackgroundColour(PlusTheme::color(0));
        auto *stack = new wxBoxSizer(wxVERTICAL);
        SetSizer(stack);
        auto *strip = new wxBoxSizer(wxHORIZONTAL);
        for (int i = 0; i < Count; ++i) {
            const auto kind = Kind(i);
            auto *tile = tiles[i] = new wxPanel(this, wxID_ANY, wxDefaultPosition, wxSize(px(30), px(64)),
                                               wxBORDER_NONE | wxWANTS_CHARS);
            tile->SetBackgroundStyle(wxBG_STYLE_PAINT);
            tile->SetName(names[i]);
            tile->SetToolTip(hints[i]);
            tile->Bind(wxEVT_PAINT, [this, tile, kind](wxPaintEvent &) { drawTile(tile, kind); });
            tile->Bind(wxEVT_ENTER_WINDOW, [tile](wxMouseEvent &e) { tile->Refresh(false); e.Skip(); });
            tile->Bind(wxEVT_LEAVE_WINDOW, [tile](wxMouseEvent &e) { tile->Refresh(false); e.Skip(); });
            tile->Bind(wxEVT_SET_FOCUS, [tile](wxFocusEvent &e) { tile->Refresh(false); e.Skip(); });
            tile->Bind(wxEVT_KILL_FOCUS, [tile](wxFocusEvent &e) { tile->Refresh(false); e.Skip(); });
            tile->Bind(wxEVT_LEFT_DOWN, [this, kind](wxMouseEvent &) { if (kind != current) select(kind); });
            tile->Bind(wxEVT_KEY_DOWN, [this, kind](wxKeyEvent &e) {
                if (e.GetKeyCode() == WXK_SPACE || e.GetKeyCode() == WXK_RETURN) {
                    if (kind != current) select(kind);
                } else e.Skip();
            });
            strip->Add(tile, 1, wxEXPAND | wxLEFT | wxRIGHT, px(2));
        }
        stack->Add(strip, 0, wxEXPAND);
        preview = new wxPanel(this, wxID_ANY, wxDefaultPosition, wxSize(-1, px(103)), wxBORDER_NONE);
        preview->SetBackgroundStyle(wxBG_STYLE_PAINT);
        preview->SetToolTip("Layout preview. Bin mounting holes are on the underside. OpenSCAD details may differ.");
        preview->Bind(wxEVT_PAINT, [this](wxPaintEvent &) { drawPreview(); });
        stack->Add(preview, 0, wxEXPAND | wxALL, px(4));

        up = arrow(-1);
        down = arrow(1);
        const int stripFlags = wxEXPAND | wxLEFT | wxRIGHT | wxRESERVE_SPACE_EVEN_IF_HIDDEN;
        stack->Add(up, 0, stripFlags, px(4));
        page = new FieldsWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL | wxBORDER_NONE);
        page->SetBackgroundColour(GetBackgroundColour());
        page->SetScrollRate(0, px(12));
        page->ShowScrollbars(wxSHOW_SB_NEVER, wxSHOW_SB_NEVER);
        page->SetMinSize(wxSize(1, 1));
        auto *col = new wxBoxSizer(wxVERTICAL);
        page->SetSizer(col);
        stack->Add(page, 1, wxEXPAND | wxLEFT | wxRIGHT, px(6));
        stack->Add(down, 0, stripFlags, px(4));
        auto &target = readers[entry.id];
        for (const auto &group : entry.form.at("categories")) {
            auto title = text(group, "title", "Settings");
            if (title == "Optional - OpenSCAD + Gridfinity Rebuilt") title = "OpenSCAD / Gridfinity Rebuilt";
            auto *heading = new wxStaticText(page, wxID_ANY, title);
            heading->SetForegroundColour(PlusTheme::color(22));
            heading->SetFont(plusBodyFont().Bold());
            col->Add(heading, 0, wxTOP | wxBOTTOM, px(5));
            sections.push_back({heading, {}});
            for (const auto &field : group.at("fields")) {
                const auto key = field.at("key").get<std::string>();
                if (!config.contains(key) || key == "orca_plus") continue;
                auto *control = fieldControl(page, field, config.at(key), key, target, true);
                if (!control) continue;
                auto name = text(field, "label", key.c_str());
                auto *row = new wxBoxSizer(wxHORIZONTAL);
                auto *label = new wxStaticText(page, wxID_ANY, name, wxDefaultPosition, wxDefaultSize, wxST_ELLIPSIZE_END);
                label->SetForegroundColour(*wxWHITE);
                label->SetToolTip(name);
                control->SetName(wxString::FromUTF8(key));
                row->Add(label, 1, wxALIGN_CENTER_VERTICAL);
                row->Add(control, 0, wxALIGN_CENTER_VERTICAL);
                auto *item = col->Add(row, 0, wxEXPAND | wxTOP | wxBOTTOM, px(3));
                fields.emplace(key, Field{item, control});
                sections.back().keys.push_back(key);
                if (config.at(key).is_boolean())
                    control->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent &e) { update(); e.Skip(); });
                else if (config.at(key).is_number()) {
                    control->Bind(wxEVT_SPINCTRLDOUBLE, [this](wxSpinDoubleEvent &e) { update(); e.Skip(); });
                    control->Bind(wxEVT_TEXT, [this](wxCommandEvent &e) { update(); e.Skip(); });
                }
            }
        }
        Bind(wxEVT_TIMER, [this](wxTimerEvent &) {
            auto *bar = direction < 0 ? up : down;
            if (IsShownOnScreen() && bar->IsShown() && bar->GetScreenRect().Contains(wxGetMousePosition()))
                scroll(direction, 1);
            else timer.Stop();
        }, timer.GetId());
        page->Bind(wxEVT_MOUSEWHEEL, [this](wxMouseEvent &e) {
            if (e.GetWheelAxis() != wxMOUSE_WHEEL_VERTICAL || !e.GetWheelRotation()) { e.Skip(); return; }
            scroll(e.GetWheelRotation() > 0 ? -1 : 1, std::max(1, e.GetLinesPerAction()));
        });
        page->Bind(wxEVT_CHILD_FOCUS, [this](wxChildFocusEvent &e) {
            e.Skip(); CallAfter([this] { if (!IsBeingDeleted()) arrows(); });
        });
        Bind(wxEVT_SIZE, [this](wxSizeEvent &e) {
            preview->Show(e.GetSize().y >= px(310));
            Layout(); page->FitInside(); arrows(); e.Skip();
        });
        updating = false;
        update(true);
    }

    void reset() {
        const auto cap = PluginManager::instance().get_plugin_capability(capability, true);
        if (!cap) return;
        Json defaults;
        try {
            PythonGILState gil;
            defaults = cap->get_default_config();
        } catch (...) {
            plusNotice("Could not read the Gridfinity defaults.", "Gridfinity", wxOK | wxICON_WARNING, this);
            return;
        }
        updating = true;
        for (const auto &[key, field] : fields)
            if (defaults.contains(key) && key != "directory" && key != "openscad") set(key, defaults.at(key));
        updating = false;
        update(true);
    }
};
