#pragma once

namespace Slic3r {
class TriangleMesh;

namespace MeshBoolean::cgal {
// Extract body intersect tool and keep the remainder in body. An empty
// result on either side leaves body unchanged and returns an empty mesh.
TriangleMesh split_surface(TriangleMesh &body, const TriangleMesh &tool);
} // namespace MeshBoolean::cgal
} // namespace Slic3r
