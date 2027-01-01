#pragma once

#include "GLCanvas3D.hpp"
#include "GUI_App.hpp"
#include "I18N.hpp"
#include "Plater.hpp"
#include "PlusBreakawayUI.hpp"
#include "PlusNotice.hpp"
#include "PlusPreview89.hpp"
#include "Selection.hpp"
#include "libslic3r/Model.hpp"
#include "libslic3r/PlusBreakaway.hpp"

#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace Slic3r::GUI::PlusBreakawayArray {
using namespace PlusShapePanel;

inline Breakaway::Settings settings;

inline bool available()
{
    return pattern == 1 ? columns > 1 : (pattern == 0 || pattern == 2) && layers > 1;
}

// Grid and radial arrays have one stack per XY base. In Linear mode the
// count becomes the number of copies along +Z and the XY steps are unused.
struct Plan {
    int index = -1, instance = -1, levels = 0;
    size_t source_id = 0;
    double height = 0.;
    std::vector<Transform3d> bases;
    Breakaway::Settings dots;

    double pitch() const { return height + dots.height; }

    void apply() const
    {
        auto *pl = wxGetApp().plater();
        if (!pl || index < 0 || size_t(index) >= pl->model().objects.size() ||
            pl->get_selection().get_object_idx() != index || pl->get_selection().get_instance_idx() != instance)
            return;
        const auto *source = pl->model().objects[index];
        if (source->id().id != source_id || size_t(instance) >= source->instances.size() ||
            !source->instances[instance]->get_matrix().isApprox(bases.front()) || !pl->can_increase_instances()) {
            plusNotice(_L("Select one printable instance and try the array again."));
            return;
        }

        // Stage the entire replacement before changing the plate. A stack
        // is one multipart object, so auto-drop cannot close the gaps.
        Model staged;
        if (source->instances.size() > 1)
            staged.add_object(*source)->delete_instance(instance);
        auto *stack = staged.add_object(*source);
        stack->clear_instances();
        for (const auto &pose : bases) {
            auto transform = source->instances[instance]->get_transformation();
            transform.set_matrix(pose);
            stack->add_instance()->set_transformation(transform);
        }

        // Offsets on ModelVolume are in object space. Transform a world-Z
        // step back into that space to preserve scaled and rotated sources.
        const Vec3d step = bases.front().linear().inverse() * Vec3d(0., 0., pitch());
        std::vector<double> interfaces;
        for (int level = 1; level < levels; ++level) {
            interfaces.push_back(height + (level - 1) * pitch());
            const size_t first = stack->volumes.size();
            for (const auto *part : source->volumes) {
                auto *copy = stack->add_volume(*part);
                copy->set_offset(part->get_offset() + level * step);
            }
            // Renew IDs after all parts of this level have been added so
            // painted modifiers can follow the ID of their new host part.
            for (size_t i = first; i < stack->volumes.size(); ++i)
                stack->volumes[i]->set_new_unique_id();
        }
        stack->invalidate_bounding_box();
        Breakaway::assign(*stack, dots, interfaces);
        pl->get_view3D_canvas3D()->reset_all_gizmos();
        Plater::TakeSnapshot snapshot(pl, _u8L("Breakaway array"));
        pl->apply_cut_object_to_model(index, staged.objects);
    }
};

// Only the layout rendered by the latest preview may be applied. No pointers
// into the current model survive the deferred Make callback.
inline Plan previewed;
inline std::string warning;

template<class Draw>
inline void preview(ModelObject &obj, int idx, int inst, const Vec3d &shift, Draw draw)
{
    if (Breakaway::has(obj)) {
        warning = _u8L("Choose a part without an existing breakaway interface.");
        return;
    }
    if (obj.has_custom_layering()) {
        warning = _u8L("Use a fixed layer height for a breakaway array.");
        return;
    }
    const int nx = pattern == 1 ? 1 : columns, ny = pattern == 0 ? rows : 1;
    const int levels = pattern == 1 ? columns : layers;
    if (levels < 2 || nx * ny * levels > 400)
        return;

    const auto box = obj.instance_bounding_box(inst);
    const auto &original = obj.instances[inst]->get_matrix();
    if (!(box.size().z() > 0.) || std::abs(original.linear().determinant()) < 1e-12)
        return;
    Plan plan{idx, inst, levels, obj.id().id, box.size().z(), {original}, settings};
    for (const auto &pose : posesFor(&obj, inst, nx, ny, gapX, gapY, true))
        plan.bases.push_back(pose);

    for (size_t i = 0; i < plan.bases.size(); ++i)
        for (int level = i == 0 ? 1 : 0; level < levels; ++level) {
            Transform3d pose = plan.bases[i];
            pose.translation() += shift + Vec3d(0., 0., level * plan.pitch());
            draw(pose);
        }
    for (size_t i = 0; i < plan.bases.size(); ++i) {
        const double rotation = pattern == 2 && rotateCopies ? radial_angle(int(i), nx) : 0.;
        const Vec3d origin = plan.bases[i].translation() - original.translation() + shift;
        for (int level = 0; level < levels - 1; ++level) {
            const Vec3d offset = origin + Vec3d(0., 0., level * plan.pitch());
            if (!PlusBreakawayUI::preview(obj, inst, box.max.z(), settings, offset, true, rotation)) {
                warning = _u8L("No dots fit between the top and bottom faces. Check the overlap and dot diameter.");
                return;
            }
        }
    }
    previewed = std::move(plan);
}
} // namespace Slic3r::GUI::PlusBreakawayArray
