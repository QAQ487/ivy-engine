// patrol_gizmo.h
// Edit-view lines and markers for patrol routes (PatrolRoute / Waypoint components).

#pragma once

#include <memory>
#include <vector>

class DebugDrawer;
class GameObject;

namespace PatrolGizmo {

// Draws every active route; the route of the selected object (the route itself or one of
// its waypoints) is drawn bright, the selected waypoint yellow.
void DrawSceneRoutes(const std::vector<std::unique_ptr<GameObject>>& roots,
    const GameObject* selected, DebugDrawer& drawer);

} // namespace PatrolGizmo
