// patrol_component.cpp
// PatrolRoute and Waypoint components.

#include "patrol_component.h"

#include "game_object.h"
#include "transform.h"
#include "engine/debug_draw/debug_ofstream.h"
#include "libraries/nlohmann/json.hpp"

namespace {

float ReadNumber(const nlohmann::json& j, const char* key, float fallback) {
    const auto it = j.find(key);
    return it != j.end() && it->is_number() ? it->get<float>() : fallback;
}

// Null when the text is not a JSON object (logged).
nlohmann::json ParseObject(const std::string& jsonStr, const char* typeName) {
    nlohmann::json j = nlohmann::json::parse(jsonStr, nullptr, false);
    if (j.is_object())
        return j;
    const std::string msg = std::string("[") + typeName + "] Deserialize: not a JSON object.\n";
    hal::DebugWriteA(msg.c_str());
    return nullptr;
}

}  // namespace

std::string WaypointComponent::Serialize() const {
    nlohmann::json j;
    j["wait"] = waitSeconds;
    return j.dump();
}

void WaypointComponent::Deserialize(const std::string& jsonStr) {
    const nlohmann::json j = ParseObject(jsonStr, GetTypeName());
    if (j.is_null())
        return;
    waitSeconds = patrol::ClampFinite(ReadNumber(j, "wait", 0.0f), 0.0f, patrol::kMaxWaitSeconds, 0.0f);
}

std::string PatrolRouteComponent::Serialize() const {
    nlohmann::json j;
    j["mode"] = patrol::ModeId(settings.mode);
    j["arriveRadius"] = settings.arriveRadius;
    return j.dump();
}

void PatrolRouteComponent::Deserialize(const std::string& jsonStr) {
    const nlohmann::json j = ParseObject(jsonStr, GetTypeName());
    if (j.is_null())
        return;
    const patrol::Settings defaults;
    const auto mode = j.find("mode");
    settings.mode = mode != j.end() && mode->is_string()
        ? patrol::ModeFromId(mode->get<std::string>()) : defaults.mode;
    settings.arriveRadius = patrol::ClampFinite(ReadNumber(j, "arriveRadius", defaults.arriveRadius),
        patrol::kMinArriveRadius, patrol::kMaxArriveRadius, defaults.arriveRadius);
}

std::vector<patrol::Point> PatrolRouteComponent::CollectPoints() const {
    std::vector<patrol::Point> points;
    if (!owner)
        return points;
    for (const auto& child : owner->GetChildren()) {
        if (!child || !child->IsActive())
            continue;
        const auto* waypoint = child->GetComponent<WaypointComponent>();
        const auto* transform = child->GetComponent<engine::Transform>();
        if (!waypoint || !transform)
            continue;
        const DirectX::XMFLOAT3 position = transform->GetWorldPosition();
        points.push_back({ position.x, position.y, position.z, waypoint->waitSeconds });
    }
    return points;
}
