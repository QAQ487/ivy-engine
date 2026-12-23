# AI: patrol routes

ScriptRuntimeApi v60. A route is scene data; the mover's script does the walking. No pathfinding: movers walk straight from point to point, so place points around obstacles.

## Scene data

- `PatrolRoute` (`api:PatrolRouteComponent`) on an object: `mode`, `arriveRadius`.
- `Waypoint` (`api:WaypointComponent`) on its **direct children**: the points, in child order. Inactive children and children without a `Waypoint` are skipped. JSON fields: [`../scene-prefab.md`](../scene-prefab.md).

## API

- `int ScriptApi_PatrolRouteGetPoints(GameObject* route, patrol::Settings* outSettings, patrol::Point* out, int capacity)` — `api:ScriptApi_PatrolRouteGetPoints`: returns the number of points and writes at most `capacity` of them (world positions at the time of the call, plus `waitSeconds`). `0` for `nullptr`, an object without `PatrolRoute`, or an older host. `outSettings` / `out` may be `nullptr`.

`mod:patrol_route` (`engine/ai/patrol_route.h`) is header-only and compiled into your DLL:

- `patrol::Cursor` — one mover's place on a route. Keep one per mover; several movers can share a route.
- `patrol::Step patrol::Update(cursor, points, count, settings, x, z, dt)` — call once per frame with the mover's world X / Z. `step.move` = walk towards `step.target`; `step.arrivedAt` = index of the point reached this frame, else `-1`. Waits and picks the next point itself. Distances ignore height.
- `patrol::NearestPoint(points, count, x, z)` — set `cursor.index` to it to join a route part-way.
- `cursor.finished` — the end of a `once` route, or a one-point route reached. Assign `cursor = {}` to start again.

```cpp
#include "engine/ai/patrol_route.h"

// First update (the route may be created after this object)
GameObject* route = ScriptApi_FindGameObjectByName("Patrol Route");
const int count = ScriptApi_PatrolRouteGetPoints(route, &m_settings, nullptr, 0);
m_points.resize(count);
ScriptApi_PatrolRouteGetPoints(route, nullptr, m_points.data(), count);

// Every update
const patrol::Step step = patrol::Update(m_cursor, m_points.data(), (int)m_points.size(),
                                         m_settings, pos.x, pos.z, dt);
if (step.move) { /* move towards step.target, by at most speed * dt */ }
```

Never step past `step.target`: a mover faster than the arrive radius would circle the point. Complete example: engine `samples/scripts/SamplePatrolScript.cpp` (moves the transform directly, turns, plays run / idle clips).
