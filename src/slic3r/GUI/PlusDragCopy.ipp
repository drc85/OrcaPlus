// An Alt click still selects a part. Only crossing the normal drag threshold
// from a selected instance turns the gesture into an independent copy.
namespace {
struct PlusCopyDrag {
    GLCanvas3D *owner = nullptr;
    bool copied = false;
    wxGLCanvas *cursor_window = nullptr;
    wxCursor previous;

    bool active(const GLCanvas3D *canvas) const { return owner == canvas; }
    void clear(const GLCanvas3D *canvas) {
        if (active(canvas)) { owner = nullptr; copied = false; }
    }
    static bool selectable(GLCanvas3D &canvas) {
        const auto &s = canvas.get_selection();
        const auto tool = canvas.get_gizmos_manager().get_current_type();
        return plus_header_canvas(&canvas) && !PlusLiveVase::active && !PlusShapePanel::mode &&
               !canvas.is_layers_editing_enabled() && (tool == GLGizmosManager::Undefined || tool == GLGizmosManager::Move) &&
               s.is_instance_mode() && !s.is_empty() && !s.is_wipe_tower() && !s.is_any_connector();
    }

    static wxCursor make_cursor() {
        // A normal arrow hotspot with a separate, high-contrast + badge.
        wxBitmap bitmap(32, 32, 24);
        wxMemoryDC dc(bitmap);
        dc.SetBackground(wxBrush(wxColour(255, 0, 255)));
        dc.Clear();
        dc.SetBrush(*wxWHITE_BRUSH);
        dc.SetPen(*wxBLACK_PEN);
        wxPoint points[] = {{1,1},{1,22},{6,17},{10,26},{14,24},{10,15},{18,15}};
        dc.DrawPolygon(7, points);
        dc.SetBrush(wxBrush(wxColour(255, 155, 102)));
        dc.DrawRoundedRectangle(16, 16, 15, 15, 3.);
        dc.SetPen(*wxTRANSPARENT_PEN);
        dc.SetBrush(*wxBLACK_BRUSH);
        dc.DrawRectangle(22, 18, 3, 11);
        dc.DrawRectangle(18, 22, 11, 3);
        dc.SelectObject(wxNullBitmap);
        auto image = bitmap.ConvertToImage();
        image.SetMaskColour(255, 0, 255);
        image.SetOption(wxIMAGE_OPTION_CUR_HOTSPOT_X, 1);
        image.SetOption(wxIMAGE_OPTION_CUR_HOTSPOT_Y, 1);
        return wxCursor(image);
    }
    void cursor(wxGLCanvas *window, bool enabled) {
        if (!window || (enabled == (cursor_window == window))) return;
        static const wxCursor arrow = make_cursor();
        if (enabled && arrow.IsOk()) {
            previous = window->GetCursor();
            cursor_window = window;
            window->SetCursor(arrow);
        } else if (cursor_window == window) {
            cursor_window = nullptr;
            if (window->GetCursor().IsSameAs(arrow))
                window->SetCursor(previous.IsOk() ? previous : *wxSTANDARD_CURSOR);
        }
    }

    bool duplicate(Model &model, Selection &selection) {
        GLCanvas3D *const canvas = owner;
        const auto content = selection.get_content();
        if (content.empty()) return false;
        // A detached source gives each copy fresh object and volume IDs without
        // transferring the original's backup slot or touching either clipboard.
        Model scratch;
        for (const auto &[idx, instances] : content) {
            if (idx < 0 || size_t(idx) >= model.objects.size() || instances.empty()) return false;
            const auto *source = model.objects[idx];
            if (!source || size_t(*instances.rbegin()) >= source->instances.size()) return false;
            auto *part = scratch.add_object(*source);
            for (size_t i = part->instances.size(); i-- > 0; )
                if (!instances.count(int(i))) part->delete_instance(i);
            if (part->instances.empty()) return false;
            if (part->is_cut()) part->invalidate_cut();
        }

        Plater::TakeSnapshot snapshot(wxGetApp().plater(), L("Duplicate and move"));
        const size_t first = model.objects.size();
        std::vector<size_t> added;
        for (const auto *part : scratch.objects) {
            auto *copy = model.add_object(*part);
            for (auto *instance : copy->instances)
                instance->set_assemble_transformation(instance->get_transformation());
            model.set_assembly_pos(copy);
            added.push_back(model.objects.size() - 1);
        }
        wxGetApp().obj_list()->paste_objects_into_list(added);
        // Only move the new objects, even if a scene reload changed GL indices.
        if (owner != canvas) return false;
        std::vector<unsigned int> selected;
        const auto &volumes = owner->get_volumes().volumes;
        for (size_t i = 0; i < volumes.size(); ++i) {
            const auto *v = volumes[i];
            const int obj = v->object_idx();
            if (obj >= 0 && size_t(obj) >= first && size_t(obj) < first + added.size() && v->volume_idx() >= 0)
                selected.push_back(unsigned(i));
        }
        if (selected.empty()) return false;
        if (!selection.is_instance_mode()) selection.clear();
        selection.add_volumes(Selection::Instance, selected, true);
        return true;
    }
};
PlusCopyDrag plus_copy_drag;
}
