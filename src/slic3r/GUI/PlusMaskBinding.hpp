#pragma once
#include "libslic3r/PlusSurface.hpp"

namespace Slic3r::GUI::PlusMasks {
// Shared by the object list, mask captions and overlay. Only UI painting uses
// this cache. LOAD always checks the current model, including the facet tree.
inline const ModelVolume* displayedPart(const Model& model, int slot)
{
    struct Binding {
        std::weak_ptr<ModelInfo> info;
        std::weak_ptr<const TriangleMesh> mesh;
        size_t object = 0, volume = 0;
        ObjectID part;
        // Avoid hashing an unavailable mesh on every redraw.
        std::vector<std::pair<ObjectID, const TriangleMesh*>> missing;
    };
    static Binding slots[3];
    if (!model.model_info || slot < 0 || slot >= 3) return nullptr;
    auto& cache = slots[slot];
    const auto& meta = model.model_info->metadata_items;
    auto it = meta.find("OrcaPlusMask0" + std::to_string(slot + 1));
    if (it == meta.end()) return nullptr;
    if (cache.info.lock() == model.model_info) {
        if (!cache.missing.empty()) {
            size_t i = 0;
            bool same = true;
            for (auto* obj : model.objects) for (auto* v : obj->volumes) {
                if (!v->is_model_part()) continue;
                if (i >= cache.missing.size() || cache.missing[i].first != v->id() ||
                    cache.missing[i].second != &v->mesh()) same = false;
                ++i;
            }
            if (same && i == cache.missing.size()) return nullptr;
        } else if (cache.object < model.objects.size()) {
            const auto& volumes = model.objects[cache.object]->volumes;
            if (cache.volume < volumes.size()) {
                auto* v = volumes[cache.volume];
                if (v->id() == cache.part && v->is_model_part() && cache.mesh.lock() == v->get_mesh_shared_ptr())
                    return v;
            }
        }
    }
    cache = {};
    cache.info = model.model_info;
    PlusSurface::Snapshot snapshot;
    const auto* part = PlusSurface::resolve(model, PlusSurface::placement(it->second), snapshot.paint);
    if (part) {
        const auto* obj = part->get_object();
        cache.object = std::find(model.objects.begin(), model.objects.end(), obj) - model.objects.begin();
        cache.volume = std::find(obj->volumes.begin(), obj->volumes.end(), part) - obj->volumes.begin();
        cache.part = part->id();
        cache.mesh = part->get_mesh_shared_ptr();
    } else {
        for (auto* obj : model.objects) for (auto* v : obj->volumes)
            if (v->is_model_part()) cache.missing.emplace_back(v->id(), &v->mesh());
    }
    return part;
}
}
