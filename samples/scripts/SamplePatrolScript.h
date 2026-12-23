// SamplePatrolScript.h
// Declares SamplePatrolScript.

#pragma once
#include "engine/ai/patrol_route.h"
#include "engine/scripting/Script.h"
#include "engine/scripting/script_fields.h"

#include <string>
#include <vector>

// Demo: walks its object along a PatrolRoute (found by object name; needs
// ScriptRuntimeApi v60), turning towards the next point and pausing where a Waypoint says
// so. Plays moveClip / idleClip on the first Visual of the object or its children. Moves
// the transform directly at constant height: for objects without a dynamic Rigidbody.
class SamplePatrolScript : public Script {
public:
#define SAMPLE_PATROL_FIELDS(X) \
    X(std::string, route, "Patrol Route") \
    X(float, speed, 2.5f) \
    X(float, turnSpeed, 360.0f) \
    X(bool, startAtNearest, false) \
    X(std::string, moveClip, "run") \
    X(std::string, idleClip, "idle")

    SAMPLE_PATROL_FIELDS(SCRIPT_DECLARE_FIELD)
    SCRIPT_SERIALIZE_METHODS(SAMPLE_PATROL_FIELDS)

    void OnCreate(engine::GameObject& self) override;
    void OnUpdate(engine::GameObject& self, float dt) override;

private:
    void LoadRoute(engine::GameObject& self);
    void PlayMoving(engine::GameObject& self, bool moving);

    std::vector<patrol::Point> m_points;
    patrol::Settings m_settings;
    patrol::Cursor m_cursor;
    bool m_loaded = false;
    int m_moving = -1;  // last clip state sent, -1 = none yet
};
