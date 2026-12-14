// cloth_settings.cpp
// See cloth_settings.h (ADR 0012).

#include "engine/cloth/cloth_settings.h"

#include <algorithm>
#include <cmath>

namespace cloth {

namespace {

float Clamp(float v, float lo, float hi, float fallback) {
    if (!std::isfinite(v))
        return fallback;
    return std::min(std::max(v, lo), hi);
}

float ReadFloat(const nlohmann::json& j, const char* key, float fallback) {
    auto it = j.find(key);
    if (it == j.end() || !it->is_number())
        return fallback;
    return it->get<float>();
}

int ReadInt(const nlohmann::json& j, const char* key, int fallback) {
    auto it = j.find(key);
    if (it == j.end() || !it->is_number())
        return fallback;
    const double v = it->get<double>();
    if (!std::isfinite(v))
        return fallback;
    return static_cast<int>(std::max(std::min(v, 1e6), -1e6));
}

bool ReadBool(const nlohmann::json& j, const char* key, bool fallback) {
    auto it = j.find(key);
    return (it != j.end() && it->is_boolean()) ? it->get<bool>() : fallback;
}

std::string ReadString(const nlohmann::json& j, const char* key, const std::string& fallback) {
    auto it = j.find(key);
    return (it != j.end() && it->is_string()) ? it->get<std::string>() : fallback;
}

} // namespace

Settings SanitizeSettings(const Settings& in) {
    const Settings d;
    Settings s = in;
    if (s.preset != kPresetSheet)
        s.preset = kPresetGoalNet;
    // The net's own clamps; cellSize may grow to respect the particle cap.
    GoalNetDesc net = in.net;
    net.sheet = s.preset == kPresetSheet;
    s.net = SanitizeGoalNetDesc(net);

    // Simulation fields share the simulation's ranges.
    Params p;
    p.stiffness = in.stiffness;
    p.shearStiffness = in.shearStiffness;
    p.bendStiffness = in.bendStiffness;
    p.damping = in.damping;
    p.airDrag = in.airDrag;
    p.wind = in.wind;
    p.maxStretch = in.maxStretch;
    p.stretchIterations = in.stretchIterations;
    p.substeps = in.substeps;
    p = SanitizeParams(p);
    s.stiffness = p.stiffness;
    s.shearStiffness = p.shearStiffness;
    s.bendStiffness = p.bendStiffness;
    s.damping = p.damping;
    s.airDrag = p.airDrag;
    s.wind = p.wind;
    s.maxStretch = p.maxStretch;
    s.stretchIterations = p.stretchIterations;
    s.substeps = p.substeps;

    s.gravityScale = Clamp(in.gravityScale, -kMaxGravityScale, kMaxGravityScale, d.gravityScale);
    s.alphaCutoff = Clamp(in.alphaCutoff, 0.0f, 1.0f, d.alphaCutoff);
    s.colorR = Clamp(in.colorR, 0.0f, 1.0f, d.colorR);
    s.colorG = Clamp(in.colorG, 0.0f, 1.0f, d.colorG);
    s.colorB = Clamp(in.colorB, 0.0f, 1.0f, d.colorB);
    s.roughness = Clamp(in.roughness, 0.0f, 1.0f, d.roughness);
    s.ballTag = std::min(std::max(in.ballTag, kAnyBallTag), kMaxBallTag);
    return s;
}

Params ToParams(const Settings& s, float groundY) {
    Params p;
    p.stiffness = s.stiffness;
    p.shearStiffness = s.shearStiffness;
    p.bendStiffness = s.bendStiffness;
    p.damping = s.damping;
    p.airDrag = s.airDrag;
    p.wind = s.wind;
    p.gravity = {0.0f, -9.81f * s.gravityScale, 0.0f};
    p.maxStretch = s.maxStretch;
    p.stretchIterations = s.stretchIterations;
    p.substeps = s.substeps;
    p.groundEnabled = s.ground;
    p.groundY = groundY;
    return SanitizeParams(p);
}

bool SameNet(const GoalNetDesc& a, const GoalNetDesc& b) {
    return a.width == b.width && a.height == b.height && a.depthTop == b.depthTop &&
           a.depthBottom == b.depthBottom && a.cellSize == b.cellSize && a.mass == b.mass &&
           a.uvTileSize == b.uvTileSize && a.pinBackTop == b.pinBackTop && a.sheet == b.sheet &&
           a.depth == b.depth && a.pinEdges == b.pinEdges;
}

nlohmann::json SettingsToJson(const Settings& s) {
    nlohmann::json j;
    j["preset"] = s.preset;
    j["width"] = s.net.width;
    j["height"] = s.net.height;
    j["depthTop"] = s.net.depthTop;
    j["depthBottom"] = s.net.depthBottom;
    j["cellSize"] = s.net.cellSize;
    j["mass"] = s.net.mass;
    j["pinBackTop"] = s.net.pinBackTop;
    j["depth"] = s.net.depth;
    j["pin"] = s.net.pinEdges ? "edges" : "corners";
    j["stiffness"] = s.stiffness;
    j["shearStiffness"] = s.shearStiffness;
    j["bendStiffness"] = s.bendStiffness;
    j["damping"] = s.damping;
    j["airDrag"] = s.airDrag;
    j["wind"] = {{"x", s.wind.x}, {"y", s.wind.y}, {"z", s.wind.z}};
    j["gravityScale"] = s.gravityScale;
    j["maxStretch"] = s.maxStretch;
    j["stretchIterations"] = s.stretchIterations;
    j["substeps"] = s.substeps;
    j["ground"] = s.ground;
    j["collideBalls"] = s.collideBalls;
    j["ballTag"] = s.ballTag;
    j["texture"] = s.texture;
    j["uvTileSize"] = s.net.uvTileSize;
    j["alphaCutoff"] = s.alphaCutoff;
    j["color"] = {{"r", s.colorR}, {"g", s.colorG}, {"b", s.colorB}};
    j["roughness"] = s.roughness;
    j["castShadows"] = s.castShadows;
    j["enabled"] = s.enabled;
    return j;
}

Settings SettingsFromJson(const nlohmann::json& j) {
    Settings s;
    if (!j.is_object())
        return SanitizeSettings(s);
    s.preset = ReadString(j, "preset", s.preset);
    s.net.width = ReadFloat(j, "width", s.net.width);
    s.net.height = ReadFloat(j, "height", s.net.height);
    s.net.depthTop = ReadFloat(j, "depthTop", s.net.depthTop);
    s.net.depthBottom = ReadFloat(j, "depthBottom", s.net.depthBottom);
    s.net.cellSize = ReadFloat(j, "cellSize", s.net.cellSize);
    s.net.mass = ReadFloat(j, "mass", s.net.mass);
    s.net.pinBackTop = ReadBool(j, "pinBackTop", s.net.pinBackTop);
    s.net.depth = ReadFloat(j, "depth", s.net.depth);
    s.net.pinEdges = ReadString(j, "pin", "corners") == "edges";
    s.stiffness = ReadFloat(j, "stiffness", s.stiffness);
    s.shearStiffness = ReadFloat(j, "shearStiffness", s.shearStiffness);
    s.bendStiffness = ReadFloat(j, "bendStiffness", s.bendStiffness);
    s.damping = ReadFloat(j, "damping", s.damping);
    s.airDrag = ReadFloat(j, "airDrag", s.airDrag);
    auto wind = j.find("wind");
    if (wind != j.end() && wind->is_object()) {
        s.wind.x = ReadFloat(*wind, "x", s.wind.x);
        s.wind.y = ReadFloat(*wind, "y", s.wind.y);
        s.wind.z = ReadFloat(*wind, "z", s.wind.z);
    }
    s.gravityScale = ReadFloat(j, "gravityScale", s.gravityScale);
    s.maxStretch = ReadFloat(j, "maxStretch", s.maxStretch);
    s.stretchIterations = ReadInt(j, "stretchIterations", s.stretchIterations);
    s.substeps = ReadInt(j, "substeps", s.substeps);
    s.ground = ReadBool(j, "ground", s.ground);
    s.collideBalls = ReadBool(j, "collideBalls", s.collideBalls);
    s.ballTag = ReadInt(j, "ballTag", s.ballTag);
    s.texture = ReadString(j, "texture", s.texture);
    s.net.uvTileSize = ReadFloat(j, "uvTileSize", s.net.uvTileSize);
    s.alphaCutoff = ReadFloat(j, "alphaCutoff", s.alphaCutoff);
    auto color = j.find("color");
    if (color != j.end() && color->is_object()) {
        s.colorR = ReadFloat(*color, "r", s.colorR);
        s.colorG = ReadFloat(*color, "g", s.colorG);
        s.colorB = ReadFloat(*color, "b", s.colorB);
    }
    s.roughness = ReadFloat(j, "roughness", s.roughness);
    s.castShadows = ReadBool(j, "castShadows", s.castShadows);
    s.enabled = ReadBool(j, "enabled", s.enabled);
    return SanitizeSettings(s);
}

} // namespace cloth
