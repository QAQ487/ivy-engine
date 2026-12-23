// patrol_gizmo.cpp
// Edit-view lines and markers for patrol routes.

#include "patrol_gizmo.h"
#include "engine/debug_draw/debug_drawer.h"
#include "engine/ecs/game_object.h"
#include "engine/ecs/patrol_component.h"
#include "engine/ecs/transform.h"
#include <cmath>

using namespace DirectX;

namespace {

const XMFLOAT4 kDim = { 0.15f, 0.55f, 0.65f, 1.0f };
const XMFLOAT4 kBright = { 0.25f, 0.95f, 1.0f, 1.0f };
const XMFLOAT4 kSelected = { 1.0f, 1.0f, 0.0f, 1.0f };
constexpr float kPoleHeight = 1.5f;

XMFLOAT3 Position(const patrol::Point& p) { return { p.x, p.y, p.z }; }

// Line a -> b with an arrow head in the middle showing the walking direction.
void DrawLeg(DebugDrawer& drawer, const XMFLOAT3& a, const XMFLOAT3& b, const XMFLOAT4& color) {
    drawer.DrawLine(a, b, color);
    const float dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
    const float flat = std::sqrt(dx * dx + dz * dz);
    if (flat < 0.5f) return;
    const float ux = dx / flat, uz = dz / flat, slope = dy / flat;
    const XMFLOAT3 tip = { a.x + dx * 0.55f, a.y + dy * 0.55f, a.z + dz * 0.55f };
    const float length = 0.35f, half = 0.18f;
    for (const float side : { -half, half }) {
        drawer.DrawLine(tip, { tip.x - ux * length + uz * side, tip.y - slope * length,
            tip.z - uz * length - ux * side }, color);
    }
}

// Pole plus a flat ring of the arrive radius (arrival is measured on X / Z).
void DrawPoint(DebugDrawer& drawer, const XMFLOAT3& at, float radius, const XMFLOAT4& color) {
    constexpr int kSegments = 24;
    std::vector<XMFLOAT3> lines;
    lines.reserve(kSegments * 2 + 2);
    lines.push_back(at);
    lines.push_back({ at.x, at.y + kPoleHeight, at.z });
    auto rim = [&](int i) {
        const float angle = XM_2PI * static_cast<float>(i) / kSegments;
        return XMFLOAT3{ at.x + std::cos(angle) * radius, at.y, at.z + std::sin(angle) * radius };
    };
    for (int i = 0; i < kSegments; ++i) {
        lines.push_back(rim(i));
        lines.push_back(rim(i + 1));
    }
    drawer.DrawLines(lines, color);
}

void Visit(const GameObject* node, const GameObject* selected, DebugDrawer& drawer) {
    if (!node || !node->IsActive()) return;

    if (const auto* route = node->GetComponent<PatrolRouteComponent>()) {
        const std::vector<patrol::Point> points = route->CollectPoints();
        const bool active = selected && (selected == node || selected->GetParent() == node);
        const XMFLOAT4& color = active ? kBright : kDim;
        for (const patrol::Point& p : points)
            DrawPoint(drawer, Position(p), route->settings.arriveRadius, color);
        for (size_t i = 1; i < points.size(); ++i)
            DrawLeg(drawer, Position(points[i - 1]), Position(points[i]), color);
        if (route->settings.mode == patrol::Mode::Loop && points.size() > 2)
            DrawLeg(drawer, Position(points.back()), Position(points.front()), color);
        if (active && selected != node && selected->GetComponent<WaypointComponent>()) {
            if (const auto* t = selected->GetComponent<engine::Transform>())
                DrawPoint(drawer, t->GetWorldPosition(), route->settings.arriveRadius, kSelected);
        }
    }

    for (const auto& child : node->GetChildren())
        Visit(child.get(), selected, drawer);
}

} // namespace

namespace PatrolGizmo {

void DrawSceneRoutes(const std::vector<std::unique_ptr<GameObject>>& roots,
    const GameObject* selected, DebugDrawer& drawer)
{
    for (const auto& root : roots)
        Visit(root.get(), selected, drawer);
}

} // namespace PatrolGizmo
