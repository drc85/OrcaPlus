// Same lit and unlit plate thumbnails as SyncAmsInfoDialog. The unlit alpha
// stores 255 minus the project filament index, including painted regions.
static wxBitmap u1SyncThumbnail(PartPlate *plate, const std::vector<wxColour> &mapped, int width)
{
    width = std::max(1, width);
    if (!plate || plate->empty() || !plate->thumbnail_data.is_valid()) {
        wxImage blank(width, width);
        blank.InitAlpha();
        std::fill_n(blank.GetAlpha(), size_t(width) * width, 0);
        return wxBitmap(blank);
    }
    const auto &lit = plate->thumbnail_data;
    const auto &flat = plate->no_light_thumbnail_data;
    const bool remap = !mapped.empty() && flat.is_valid() && flat.width == lit.width && flat.height == lit.height;
    auto palette = mapped;
    for (auto &c : palette) {
        if (!c.IsOk()) continue;
        const auto rgba = adjust_color_for_rendering({c.Red() / 255.f, c.Green() / 255.f, c.Blue() / 255.f, c.Alpha() / 255.f});
        c = wxColour(int(rgba.r() * 255.f), int(rgba.g() * 255.f), int(rgba.b() * 255.f), int(thumbnail_opacity(rgba.a()) * 255.f));
    }

    wxImage image(lit.width, lit.height);
    image.InitAlpha();
    auto *rgb = image.GetData();
    auto *alpha = image.GetAlpha();
    for (unsigned y = 0; y < lit.height; ++y) {
        // OpenGL stores rows bottom-up.
        const size_t row = size_t(lit.height - 1 - y) * lit.width;
        for (unsigned x = 0; x < lit.width; ++x, rgb += 3, ++alpha) {
            const size_t i = 4 * (row + x);
            const auto *src = lit.pixels.data() + i;
            std::copy_n(src, 3, rgb);
            *alpha = src[3];
            if (!remap || !*alpha) continue;
            const auto *base = flat.pixels.data() + i;
            const size_t slot = 255 - base[3];
            if (slot >= palette.size() || !palette[slot].IsOk()) continue;
            const auto &c = palette[slot];
            const int replacement[] = {c.Red(), c.Green(), c.Blue()};
            const int light = src[0] + src[1] + src[2];
            const int dark = base[0] + base[1] + base[2];
            // Add highlights and scale shadows. The ratio branch requires dark > 0.
            for (int k = 0; k < 3; ++k)
                rgb[k] = light >= dark ? std::clamp(replacement[k] + src[k] - base[k], 0, 255)
                                       : replacement[k] * light / dark;
            *alpha = c.Alpha();
        }
    }
    return wxBitmap(image.Scale(width, width, wxIMAGE_QUALITY_BOX_AVERAGE));
}

// U1 uses the same mode selectors, paired thumbnails and confirmation as
// the AMS dialog. It has no Bambu MachineObject or AMS discovery timer.
static bool u1SyncDialog(wxWindow *parent, PresetBundle &bundle, U1Trays &trays, std::map<int,int> &moves)
{
    auto *plater = wxGetApp().plater();
    const auto &cfg = bundle.project_config;
    const auto &old = cfg.option<ConfigOptionStrings>("filament_colour")->values;
    auto *mixed = cfg.option<ConfigOptionBools>("filament_is_mixed");
    size_t count = std::min(old.size(), bundle.filament_presets.size());
    while (count && mixed && count <= mixed->values.size() && mixed->values[count-1]) --count;
    if (trays.empty()) return false;
    std::vector<int> heads;
    std::vector<wxColour> colors;
    std::vector<wxString> names;
    for (const auto &[id, tray] : trays) {
        heads.push_back(id);
        colors.emplace_back(from_u8(tray.opt_string("filament_colour", 0u)));
        names.push_back(wxString::Format("T%d   ", id+1) + from_u8(tray.opt_string("filament_type", 0u)));
    }

    // Reserve exact matches before assigning remaining colours to free tools.
    std::vector<int> initial(count, -1);
    std::set<int> free;
    for (int j=0; j<int(heads.size()); ++j) free.insert(j);
    for (size_t i=0; i<count; ++i) {
        const auto color = u1SpoolRGB(old[i]);
        for (int j : free)
            if (color == trays.at(heads[j]).opt_string("filament_colour", 0u)) {
                initial[i] = j;
                free.erase(j);
                break;
            }
    }
    for (size_t i=0; i<count; ++i)
        if (initial[i] < 0) {
            const wxColour from(from_u8(u1SpoolRGB(old[i])));
            auto distance = [&](int j) {
                if (!from.IsOk()) return j;
                int r=from.Red()-colors[j].Red(), g=from.Green()-colors[j].Green(), b=from.Blue()-colors[j].Blue();
                return 2*r*r+4*g*g+b*b;
            };
            for (int j=0; j<int(heads.size()); ++j)
                if ((free.empty() || free.count(j)) && (initial[i]<0 || distance(j)<distance(initial[i]))) initial[i]=j;
            free.erase(initial[i]);
        }

    wxDialog dlg(parent, wxID_ANY, _L("Synchronize U1 Filament Information"));
    auto dip = [&](int n){ return dlg.FromDIP(n); };
    const int gap = dip(8), pad = dip(16);
    const bool dark = wxGetApp().dark_mode();
    const wxColour bg(dark ? "#29292F" : "#F7F7FA"), fg(dark ? "#EEEEF2" : "#222229");
    dlg.SetBackgroundColour(bg);
    auto *root = new wxBoxSizer(wxVERTICAL);
    auto *page = new wxScrolledWindow(&dlg,wxID_ANY,wxDefaultPosition,wxDefaultSize,wxVSCROLL|wxBORDER_NONE);
    auto *content = new wxBoxSizer(wxVERTICAL);
    page->SetSizer(content);
    page->SetScrollRate(0,dip(12));
    root->Add(page,1,wxEXPAND|wxLEFT|wxTOP|wxRIGHT,pad);
    auto label = [&](const wxString &s) {
        auto *l = new wxStaticText(page,wxID_ANY,s);
        l->SetFont(Label::Body_11);
        return l;
    };
    auto button = [&](wxWindow *owner, const wxString &s, bool confirm=false) {
        auto *b = new Button(owner,s);
        b->SetStyle(confirm ? ButtonStyle::Confirm : ButtonStyle::Regular,ButtonType::Compact);
        b->SetMinSize(wxSize(std::max(dip(42),b->GetTextExtent(s).x+dip(26)),dip(30)));
        return b;
    };
    auto *modes = new wxBoxSizer(wxHORIZONTAL);
    auto *map = new CapsuleButton(page,wxID_ANY,_L("Mapping"),true);
    auto *replace = new CapsuleButton(page,wxID_ANY,_L("Overwriting"),false);
    map->SetName("U1 Mapping");
    replace->SetName("U1 Overwriting");
    modes->Add(map,0,wxRIGHT,gap);
    modes->Add(replace);
    content->Add(modes,0,wxALIGN_CENTER_HORIZONTAL|wxBOTTOM,pad);

    // Keep literal spool RGBs (including pure black and white) out of
    // wxWidgets' theme conversion for label backgrounds.
    auto chip = [&](wxString s, wxColour fill) {
        auto *tag = new wxPanel(page, wxID_ANY);
        tag->SetName(s);
        tag->SetToolTip(s);
        tag->SetMinSize(dlg.FromDIP(wxSize(120,25)));
        tag->SetBackgroundStyle(wxBG_STYLE_PAINT);
        if (!fill.IsOk()) fill = wxColour("#54545E");
        tag->Bind(wxEVT_PAINT, [tag,s,fill,bg](wxPaintEvent &) {
            wxAutoBufferedPaintDC dc(tag);
            dc.SetBackground(wxBrush(bg));
            dc.Clear();
            const auto rect=tag->GetClientRect();
            dc.SetBrush(wxBrush(fill));
            dc.SetPen(wxPen(wxColour("#686872")));
            dc.DrawRoundedRectangle(rect,tag->FromDIP(4));
            dc.SetFont(Label::Body_11.Bold());
            dc.SetTextForeground(299*fill.Red()+587*fill.Green()+114*fill.Blue()>148000 ? wxColour("#15151A") : *wxWHITE);
            dc.DrawLabel(wxControl::Ellipsize(s,dc,wxELLIPSIZE_END,std::max(1,rect.width-tag->FromDIP(6))),rect,wxALIGN_CENTER);
        });
        return tag;
    };
    auto *tools = new wxGridSizer(1,4,0,gap);
    for (int i=0; i<4; ++i) {
        auto h=std::find(heads.begin(),heads.end(),i);
        if (h == heads.end()) tools->Add(chip(wxString::Format("T%d   ",i+1)+_L("Empty"),wxNullColour),0,wxEXPAND);
        else tools->Add(chip(names[h-heads.begin()],colors[h-heads.begin()]),0,wxEXPAND);
    }
    content->Add(tools,0,wxEXPAND|wxBOTTOM,pad);
    auto *rows = new wxBoxSizer(wxVERTICAL);
    rows->Add(label(_L("Original")),0,wxBOTTOM,dip(4));
    auto *grid = new wxGridSizer(0,4,gap,gap);
    std::vector<ComboBox *> boxes;
    for (size_t i=0; i<count; ++i) {
        auto *cell = new wxBoxSizer(wxVERTICAL);
        auto *preset = bundle.filaments.find_preset(bundle.filament_presets[i],false);
        auto name = wxString::Format("%d   ",int(i+1));
        if (preset && preset->config.has("filament_type")) name+=from_u8(preset->config.opt_string("filament_type",0u));
        cell->Add(chip(name,wxColour(from_u8(u1SpoolRGB(old[i])))),0,wxEXPAND);
        auto *box = new ComboBox(page,wxID_ANY,wxEmptyString,wxDefaultPosition,wxDefaultSize,0,nullptr,wxCB_READONLY);
        box->SetName(wxString::Format("U1 filament %d",int(i+1)));
        for (size_t j=0; j<heads.size(); ++j) {
            wxBitmap swatch(dip(16),dip(16));
            wxMemoryDC dc(swatch);
            dc.SetBackground(wxBrush(colors[j]));
            dc.Clear();
            dc.SelectObject(wxNullBitmap);
            box->Append(names[j],swatch);
        }
        box->SetSelection(initial[i]);
        box->SetMinSize(dlg.FromDIP(wxSize(125,31)));
        boxes.push_back(box);
        cell->Add(box,0,wxEXPAND);
        grid->Add(cell,0,wxEXPAND);
    }
    rows->Add(grid,0,wxEXPAND);
    content->Add(rows,0,wxEXPAND|wxBOTTOM,gap);
    auto *tip = label("");
    content->Add(tip,0,wxTOP|wxBOTTOM,gap);
    auto &plates = plater->get_partplate_list();
    const int n = plates.get_plate_count();
    int idx = plates.get_curr_plate_index();
    bool has_model = n>0 && !wxGetApp().model().objects.empty();
    int preview_size = dip(238);
    if (has_model) plater->update_all_plate_thumbnails(true);
    auto *previews = new wxBoxSizer(wxVERTICAL);
    auto *images = new wxBoxSizer(wxHORIZONTAL);
    auto *after = label(_L("After mapping"));
    auto preview = [&](wxStaticText *title,int size) {
        auto *column = new wxBoxSizer(wxVERTICAL);
        column->Add(title,0,wxALIGN_CENTER_HORIZONTAL|wxBOTTOM,dip(4));
        auto *pic = new wxPanel(page,wxID_ANY,wxDefaultPosition,wxSize(size,size));
        pic->SetMinSize(wxSize(size,size));
        pic->SetBackgroundStyle(wxBG_STYLE_PAINT);
        column->Add(pic,0,wxALIGN_CENTER_HORIZONTAL);
        images->Add(column,0,wxLEFT|wxRIGHT,pad);
        return pic;
    };
    auto *beforePic=preview(label(_L("Original")),dip(120));
    auto *afterPic=preview(after,preview_size);
    auto bitmap = [&](wxPanel *pic) {
        auto image=std::make_shared<wxBitmap>();
        pic->Bind(wxEVT_PAINT,[pic,bg,image](wxPaintEvent &) {
            wxAutoBufferedPaintDC dc(pic);
            dc.SetBackground(wxBrush(bg));
            dc.Clear();
            if (image->IsOk()) dc.DrawBitmap(*image,0,0,true);
        });
        return image;
    };
    auto original=bitmap(beforePic), result=bitmap(afterPic);
    previews->Add(images,0,wxALIGN_CENTER_HORIZONTAL);
    auto *chooser = new wxBoxSizer(wxHORIZONTAL);
    auto *back = button(page,"<"), *next = button(page,">");
    auto *plate = new ComboBox(page,wxID_ANY,wxEmptyString,wxDefaultPosition,wxDefaultSize,0,nullptr,wxCB_READONLY);
    for (int i=0;i<n;++i) plate->Append(_L("Plate")+" "+wxString::Format("%02d",i+1));
    plate->SetMinSize(dlg.FromDIP(wxSize(120,30)));
    chooser->Add(back,0,wxRIGHT,gap);
    chooser->Add(plate,0,wxRIGHT,gap);
    chooser->Add(next);
    previews->Add(chooser,0,wxALIGN_CENTER_HORIZONTAL|wxTOP,gap);
    content->Add(previews,0,wxALIGN_CENTER_HORIZONTAL|wxBOTTOM,pad);
    auto *options = new wxBoxSizer(wxVERTICAL);
    auto option = [&](const wxString &text,bool checked) {
        auto *line = new wxBoxSizer(wxHORIZONTAL);
        auto *box = new ::CheckBox(page);
        box->SetName(text);
        box->SetValue(checked);
        auto *caption=label(text);
        caption->Bind(wxEVT_LEFT_UP,[box](wxMouseEvent &) { box->SetValue(!box->GetValue()); });
        line->Add(box,0,wxALIGN_CENTER_VERTICAL|wxRIGHT,gap);
        line->Add(caption,0,wxALIGN_CENTER_VERTICAL);
        options->Add(line,0,wxBOTTOM,dip(5));
        return box;
    };
    auto *append=option(_L("Add unused loaded toolheads to the filament list."),true);
    content->Add(options,0,wxEXPAND);
    auto *footer = new wxBoxSizer(wxHORIZONTAL);
    auto *apply = button(&dlg,_L("Synchronize now"),true);
    auto *cancel = button(&dlg,_L("Cancel"));
    footer->AddStretchSpacer();
    footer->Add(apply,0,wxRIGHT,gap);
    footer->Add(cancel);
    root->Add(footer,0,wxEXPAND|wxALL,pad);
    bool mapping=has_model && count>0;
    auto dest = [&](size_t i) {
        return mapping ? std::max(0,boxes[i]->GetSelection()) : (i<heads.size() ? int(i) : 0);
    };
    auto refresh = [&] {
        if (!has_model || idx<0 || idx>=n) return;
        auto *p = plates.get_plate(idx);
        std::vector<wxColour> palette;
        for (size_t i=0; i<count; ++i) palette.push_back(colors[dest(i)]);
        for (size_t i=count;i<old.size();++i) palette.emplace_back(from_u8(old[i]));
        recompute_mixed_slot_colors(palette,cfg);
        *original=u1SyncThumbnail(p,{},dip(120));
        *result=u1SyncThumbnail(p,palette,preview_size);
        beforePic->Refresh(false);
        afterPic->Refresh(false);
        plate->SetSelection(idx);
        back->Enable(idx>0);
        next->Enable(idx+1<n);
        page->Layout();
    };
    auto setMode = [&](bool useMapping) {
        mapping=useMapping && count>0;
        map->Select(mapping);
        replace->Select(!mapping);
        content->Show(rows,mapping,true);
        content->Show(options,mapping,true);
        content->Show(previews,has_model,true);
        after->SetLabel(mapping ? _L("After mapping") : _L("After overwriting"));
        tip->SetLabel(mapping ? _L("Choose a loaded toolhead for each color. Colors on the same head merge.") :
                               _L("Use loaded toolheads in order. Extra project colors use the first loaded head."));
        tip->Wrap(dip(545));
        refresh();
        page->FitInside();
        page->Layout();
    };
    map->Bind(wxEVT_BUTTON,[&](wxCommandEvent &){setMode(true);});
    replace->Bind(wxEVT_BUTTON,[&](wxCommandEvent &){setMode(false);});
    for (auto *box:boxes) box->Bind(wxEVT_COMBOBOX,[&](wxCommandEvent &){refresh();});
    back->Bind(wxEVT_BUTTON,[&](wxCommandEvent &){if (idx>0){--idx;refresh();}});
    next->Bind(wxEVT_BUTTON,[&](wxCommandEvent &){if (idx+1<n){++idx;refresh();}});
    plate->Bind(wxEVT_COMBOBOX,[&](wxCommandEvent &){idx=plate->GetSelection();refresh();});
    cancel->Bind(wxEVT_BUTTON,[&](wxCommandEvent &){dlg.EndModal(wxID_CANCEL);});
    apply->Bind(wxEVT_BUTTON,[&](wxCommandEvent &){dlg.EndModal(wxID_OK);});
    dlg.SetSizer(root);
    wxGetApp().UpdateDlgDarkUI(&dlg);
    page->SetBackgroundColour(bg);
    page->SetForegroundColour(fg);
    setMode(true);
    const int display=wxDisplay::GetFromWindow(parent);
    const auto bounds=display==wxNOT_FOUND ? wxGetClientDisplayRect() : wxDisplay(display).GetClientArea();
    auto size=content->GetMinSize();
    page->SetMinSize(wxSize(std::max(dip(560),size.x+dip(22)),std::min(size.y+gap,std::max(dip(200),bounds.height-dip(155)))));
    dlg.Fit();
    dlg.Layout();
    setMode(mapping && has_model);
    dlg.CentreOnParent();
    dlg.Bind(wxEVT_SHOW,[&](wxShowEvent &e) {
        if (e.IsShown()) { page->Layout(); page->Refresh(); }
        e.Skip();
    });
    if (dlg.ShowModal()!=wxID_OK) return false;

    // Always retain physical identifiers. Compact only the project slot numbers.
    std::set<int> keep;
    for (size_t i=0;i<count;++i) keep.insert(heads[dest(i)]);
    if (mapping && !append->GetValue() && !keep.empty())
        for (auto it=trays.begin();it!=trays.end();)
            if (!keep.count(it->first)) it=trays.erase(it); else ++it;
    for (size_t i=0;i<count;++i) {
        int slot=int(std::distance(trays.begin(),trays.find(heads[dest(i)])));
        if (slot!=int(i)) moves[int(i)]=slot;
    }
    for (size_t i=count;i<old.size();++i) {
        const size_t slot=trays.size()+i-count;
        if (slot!=i && slot<size_t(EnforcerBlockerType::ExtruderMax)) moves[int(i)]=int(slot);
    }
    return true;
}
