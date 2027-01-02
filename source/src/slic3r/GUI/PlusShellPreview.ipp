// Included by GLCanvas3D.cpp in Slic3r::GUI. Only the Prepare canvas owns a Shell preview.
namespace ShellPreview {
using PlusShapePanel::shellRim;
static const GLCanvas3D* owner = nullptr;
static const ModelVolume* part = nullptr;
static bool dragging = false;
static double pixels_per_height = 1., drag_scale = 1., initial_level = 0.;
static int initial_y = 0;
static Vec2d grip = Vec2d::Zero();
static std::vector<std::pair<Vec2d, Vec2d>> screen_edges;

static const ModelVolume* target(const Selection& selection)
{
    if (PlusShapePanel::mode != 1 || PlusShapePanel::shellLattice || !shellRim.enabled || PlusShapePanel::wall < 2.f)
        return nullptr;
    const auto& objects = wxGetApp().plater()->model().objects;
    const int index = selection.get_object_idx();
    if (index < 0 || size_t(index) >= objects.size()) return nullptr;
    auto* object = objects[index];
    if (object->instances.size() != 1 || object->volumes.size() != 1 || !object->volumes.front()->is_model_part())
        return nullptr;
    return selection.get_bounding_box().size().z() > PlusShapePanel::wall + 1.6f ? object->volumes.front() : nullptr;
}

static void clear(wxWindow* canvas)
{
    owner = nullptr;
    part = nullptr;
    screen_edges.clear();
    if (std::exchange(dragging, false) && canvas->HasCapture()) canvas->ReleaseMouse();
}

static bool hit(const Vec2d& p, double scale)
{
    if (screen_edges.empty()) return false;
    if ((grip-p).squaredNorm() <= 121.*scale*scale) return true;
    for (const auto& edge : screen_edges) {
        const Vec2d ab = edge.second - edge.first;
        const Vec2d ap = p - edge.first;
        const double t = std::clamp(ap.dot(ab) / std::max(ab.squaredNorm(), 1.e-10), 0., 1.);
        if ((ap-t*ab).squaredNorm() <= 25.*scale*scale) return true;
    }
    return false;
}

static bool on_mouse(wxWindow* canvas, const Selection& selection, wxMouseEvent& evt, double scale)
{
    if (!dragging && !evt.LeftDown()) return false;
    if (!part || target(selection) != part) {
        clear(canvas);
        return false;
    }
    if (!dragging) {
        if (evt.HasModifiers() || wxWindow::GetCapture() || !GImGui || ImGui::GetIO().WantCaptureMouse ||
            !hit(Vec2d(evt.GetX(), evt.GetY()), scale)) return false;
        initial_y = evt.GetY();
        initial_level = shellRim.level;
        drag_scale = pixels_per_height;
        dragging = true;
        canvas->SetFocus();
        canvas->CaptureMouse();
    } else if (evt.LeftUp() || !evt.LeftIsDown()) {
        dragging = false;
        if (canvas->HasCapture()) canvas->ReleaseMouse();
    } else if (evt.Dragging()) {
        const double h = selection.get_bounding_box().size().z();
        const double lo = PlusShapePanel::wall + .4, hi = h - shellRim.height - shellRim.gap - .25;
        const double fraction = initial_level * .01 + (initial_y-evt.GetY()) / drag_scale;
        if (hi >= lo) shellRim.level = float(100. * std::clamp(h*fraction, lo, hi) / h);
    }
    return true;
}

static void draw(const GLCanvas3D* canvas, const Selection& selection, const ModelVolume* volume, float scale)
{
    const auto& mesh = volume->mesh().its;
    const auto& box = selection.get_bounding_box();
    const auto* object = wxGetApp().plater()->model().objects[selection.get_object_idx()];
    const Transform3d transform = object->instances.front()->get_matrix() * volume->get_matrix();
    const double height = box.size().z();
    const double z = box.min.z() + height*shellRim.level*.01;
    static const void* vertices = nullptr;
    static Transform3d pose = Transform3d::Identity();
    static double level = 0.;
    static std::vector<std::pair<Vec3d, Vec3d>> edges;
    if (part != volume || vertices != mesh.vertices.data() || !pose.matrix().isApprox(transform.matrix()) || level != z) {
        vertices = mesh.vertices.data();
        pose = transform;
        level = z;
        edges.clear();
        // Test in local space so only contour vertices need a full world transform while dragging.
        const Vec3d normal = pose.linear().row(2).transpose();
        const double plane = z - pose.translation().z();
        for (const auto& face : mesh.indices) {
            double dist[3];
            for (int i=0; i<3; ++i) dist[i] = normal.dot(mesh.vertices[face[i]].cast<double>()) - plane;
            if ((dist[0] < 0) == (dist[1] < 0) && (dist[1] < 0) == (dist[2] < 0)) continue;
            Vec3d points[2];
            int n = 0;
            for (int i=0; i<3; ++i) {
                const int j = (i+1)%3;
                if ((dist[i] < 0) == (dist[j] < 0)) continue;
                const Vec3d a = mesh.vertices[face[i]].cast<double>(), b = mesh.vertices[face[j]].cast<double>();
                points[n++] = pose * (a + (b-a) * (dist[i]/(dist[i]-dist[j])));
            }
            edges.emplace_back(points[0], points[1]);
        }
    }

    owner = canvas;
    part = volume;
    screen_edges.clear();
    const Camera& camera = wxGetApp().plater()->get_camera();
    const Matrix4d view = camera.get_projection_matrix().matrix() * camera.get_view_matrix().matrix();
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    auto project = [&](const Vec3d& p) {
        const Vec4d q = view * Vec4d(p.x(), p.y(), p.z(), 1.);
        return Vec2d((1.+q.x()/q.w())*screen.x*.5, (1.-q.y()/q.w())*screen.y*.5);
    };
    auto point = [](const Vec2d& p) { return ImVec2(float(p.x()),float(p.y())); };
    auto* dl = ImGui::GetBackgroundDrawList();
    Vec3d anchor = box.center();
    anchor.z() = z;
    grip = project(anchor);
    for (const auto& edge : edges) {
        const Vec2d a = project(edge.first), b = project(edge.second);
        if (!a.allFinite() || !b.allFinite()) continue;
        if (screen_edges.empty() || a.y() > grip.y()) { grip = a; anchor = edge.first; }
        if (b.y() > grip.y()) { grip = b; anchor = edge.second; }
        screen_edges.emplace_back(a,b);
        dl->AddLine(point(a),point(b),IM_COL32(255,230,195,245),2.f*scale);
    }
    if (screen_edges.empty()) return;
    // A view directly from above projects the Z axis to a point. Use a short
    // vertical screen travel there, and the projected model height elsewhere.
    Vec3d high = anchor, low = anchor;
    high.z() = box.max.z();
    low.z() = box.min.z();
    pixels_per_height = std::max(64.*double(scale), std::abs(project(low).y()-project(high).y()));
    const auto mouse = ImGui::GetIO().MousePos;
    const bool hot = dragging || hit(Vec2d(mouse.x,mouse.y), scale);
    const ImVec2 g = point(grip);
    dl->AddCircleFilled(g,10.f*scale,IM_COL32(38,37,43,245),24);
    dl->AddCircle(g,9.f*scale,hot ? IM_COL32_WHITE : IM_COL32(255,155,112,255),24,2.f*scale);
    for (const float dir : {-1.f,1.f})
        dl->AddTriangleFilled({g.x-4.f*scale,g.y+dir*scale},{g.x+4.f*scale,g.y+dir*scale},
                              {g.x,g.y+dir*5.5f*scale},IM_COL32_WHITE);
}
} // namespace ShellPreview
