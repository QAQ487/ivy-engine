// cloth_settings.h
// JSON fields of the "Cloth" scene component (ADR 0012, step 2). Pure (nlohmann only),
// so the defaults, clamping and round trip are unit-testable on Linux
// (tests/cloth_settings_test.cpp); the component in engine/ecs/cloth_component.h owns
// one of these plus the simulated cloth.
//
//   "Cloth": {
//     "preset": "goalNet",                       // or "sheet" (horizontal cloth)
//     "depth": 4.0, "pin": "corners",            // sheet only: Z size; "corners" | "edges"
//                                                // (sheet: width = X size, height = drop height)
//     "width": 7.32, "height": 2.44,             // goal mouth (m)
//     "depthTop": 1.0, "depthBottom": 2.0,       // roof depth / ground depth (m)
//     "cellSize": 0.12,                          // simulated grid spacing (m)
//     "mass": 6.0,                               // whole net (kg)
//     "pinBackTop": true,                        // hold the roof / back edge
//     "stiffness": 800, "shearStiffness": 400, "bendStiffness": 50,  // N/m
//     "damping": 0.5,                            // N*s/m along each spring
//     "airDrag": 0.2,                            // 1/s towards "wind"
//     "wind": { "x": 0, "y": 0, "z": 0 },        // m/s
//     "gravityScale": 1.0,                       // x 9.81 m/s^2 down
//     "maxStretch": 1.1,                         // Provot limit (<= 0 = off)
//     "stretchIterations": 2, "substeps": 12,
//     "ground": true,                            // ground plane at the object's Y
//     "collideBalls": true,                      // dynamic sphere colliders hit it (step 3)
//     "ballTag": -1,                             // only balls with this tag id (-1 = any)
//     "texture": "rom/texture/cloth/goal_net.png",
//     "uvTileSize": 0.5,                         // metres per texture repeat
//     "alphaCutoff": 0.5,                        // texels below this alpha are holes
//     "color": { "r": 1, "g": 1, "b": 1 },
//     "roughness": 0.8,
//     "castShadows": true, "enabled": true
//   }
//
// Placement: the GameObject's world position, rotation about Y and scale X place the
// net (rotation about X / Z and non-uniform scale are ignored). In Play the cloth is
// simulated; in Edit mode it rests in its built shape.
//
// Balls (step 3): in Play, every active object with a non-trigger sphere collider and a
// dynamic Rigidbody (matching ballTag) near the net is swept through it after physics;
// the net pushes it back and slows it (engine/cloth/cloth_ball.h).

#pragma once

#include "engine/cloth/cloth_goal_net.h"
#include "engine/cloth/cloth_sim.h"
#include "libraries/nlohmann/json.hpp"

#include <string>

namespace cloth {

inline constexpr const char* kPresetGoalNet = "goalNet";
inline constexpr const char* kPresetSheet = "sheet";
inline constexpr const char* kDefaultNetTexture = "rom/texture/cloth/goal_net.png";
inline constexpr float kMaxGravityScale = 10.0f;
inline constexpr int kAnyBallTag = -1;
inline constexpr int kMaxBallTag = 10000;

struct Settings {
    std::string preset = kPresetGoalNet;
    GoalNetDesc net;
    float stiffness = Params{}.stiffness;
    float shearStiffness = Params{}.shearStiffness;
    float bendStiffness = Params{}.bendStiffness;
    float damping = Params{}.damping;
    float airDrag = Params{}.airDrag;
    Vec3 wind{};
    float gravityScale = 1.0f;
    float maxStretch = Params{}.maxStretch;
    int stretchIterations = Params{}.stretchIterations;
    int substeps = Params{}.substeps;
    bool ground = true;
    bool collideBalls = true;
    int ballTag = kAnyBallTag;
    std::string texture = kDefaultNetTexture;
    float alphaCutoff = 0.5f;
    float colorR = 1.0f;
    float colorG = 1.0f;
    float colorB = 1.0f;
    float roughness = 0.8f;
    bool castShadows = true;
    bool enabled = true;
};

// Clamps every number (NaN -> default); an unknown preset becomes goalNet.
Settings SanitizeSettings(const Settings& in);

// Simulation parameters for a cloth whose ground plane is at groundY.
Params ToParams(const Settings& s, float groundY);

// True when the two descriptions build the same net (rebuild needed otherwise).
bool SameNet(const GoalNetDesc& a, const GoalNetDesc& b);

nlohmann::json SettingsToJson(const Settings& s);
// Missing keys and keys of the wrong type keep their defaults; the result is sanitised.
Settings SettingsFromJson(const nlohmann::json& j);

} // namespace cloth
