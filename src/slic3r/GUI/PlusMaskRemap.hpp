#pragma once

namespace Slic3r {
class Model;
class ModelVolume;
class TriangleMesh;

namespace GUI::PlusMasks {
// Call within the mesh edit's undo snapshot. A topology-preserving edit keeps facet order.
void replace_texture_mesh(Model &model, ModelVolume &part, TriangleMesh &&next, bool topology_changed);
}
}
