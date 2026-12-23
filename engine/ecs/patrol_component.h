// patrol_component.h
// Patrol routes for AI: a PatrolRoute object whose child objects with a Waypoint component
// are the points, in Hierarchy order. Data only; following a route is patrol::Update
// (engine/ai/patrol_route.h), called by the mover's script.

#pragma once

#include "component.h"
#include "engine/ai/patrol_route.h"

#include <string>
#include <vector>

// One point of a route: the owner's world position.
class WaypointComponent : public Component {
public:
    float waitSeconds = 0.0f;  // pause after arriving

    const char* GetTypeName() const override { return "Waypoint"; }
    std::string Serialize() const override;
    void Deserialize(const std::string& jsonStr) override;
};

class PatrolRouteComponent : public Component {
public:
    patrol::Settings settings;

    const char* GetTypeName() const override { return "PatrolRoute"; }
    std::string Serialize() const override;
    void Deserialize(const std::string& jsonStr) override;

    // Direct children of the owner that are active and have a Waypoint, in order.
    std::vector<patrol::Point> CollectPoints() const;
};
