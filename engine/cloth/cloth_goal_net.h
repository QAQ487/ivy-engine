// cloth_goal_net.h
// Builds a football goal net as one cloth (ADR 0012, step 1). Pure logic, Linux-tested
// (tests/cloth_sim_test.cpp).
//
// Local space (metres, Y up): the goal line is z = 0, the posts stand at x = +-width/2,
// the crossbar is at y = height, and the net hangs behind the goal towards +Z. A ball
// shot into the goal travels towards +Z.
//
//        side view (x = +-width/2)            The net is four panels sharing particles:
//   y=h  +--------+  <- roof (depthTop)        roof + back are one sheet (columns along X,
//        |        \                            rows along the profile crossbar -> roof ->
//        | side    \  <- back                  back -> ground); each side panel fills the
//        |          \                          region between that profile and the post +
//   y=0  +-----------+                         ground line, sharing the sheet's edge
//       z=0      depthBottom                   column.
//
// Pinned: the crossbar row, the ground row at the back, the post and ground edge of each
// side panel, and (pinBackTop) the row where the roof meets the back (the back bar).
// Particle mass comes from the area around each particle (total = desc.mass).
// Texture coordinates are metres / uvTileSize, so a tiling net texture keeps the same
// mesh density on every panel.

#pragma once

#include "engine/cloth/cloth_sim.h"

namespace cloth {

inline constexpr int kMaxGoalNetParticles = 20000;

struct GoalNetDesc {
    float width = 7.32f;       // between the posts (FIFA: 7.32 m)
    float height = 2.44f;      // crossbar height (FIFA: 2.44 m)
    float depthTop = 1.0f;     // roof depth behind the crossbar (0 = no roof)
    float depthBottom = 2.0f;  // depth at the ground
    float cellSize = 0.12f;    // simulated grid spacing (the texture draws finer mesh)
    float mass = 6.0f;         // kg, whole net
    float uvTileSize = 0.5f;   // metres per texture repeat
    bool pinBackTop = true;    // hold the roof / back edge (a back bar)
    // Preset "sheet": a horizontal width x depth cloth at y = height, centred on the
    // origin, held by its four corners or by its whole edge. depthTop / depthBottom /
    // pinBackTop are unused then.
    bool sheet = false;
    float depth = 4.0f;
    bool pinEdges = false;
};

// Clamps every field (NaN -> default). depthBottom >= 0.1, cellSize grows until the
// net has at most kMaxGoalNetParticles particles.
GoalNetDesc SanitizeGoalNetDesc(const GoalNetDesc& desc);

// Builds and finalizes the net (rest = local space, placed at the origin).
// Returns false only if the sanitized description still cannot be built.
bool BuildGoalNet(const GoalNetDesc& desc, Cloth& out);

} // namespace cloth
