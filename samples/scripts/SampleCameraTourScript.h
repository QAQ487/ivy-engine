// SampleCameraTourScript.h
// Declares SampleCameraTourScript.

#pragma once
#include "engine/scripting/Script.h"
#include "engine/scripting/script_fields.h"
#include "samples/scripts/camera_tour_math.h"

// Demo: plays a scene camera like a film. Put it on the camera node.
// "shots": [ { "duration": 8, "keys": [ { "eye": [x,y,z], "look": [x,y,z] }, ... ] }, ... ]
// The camera glides through each shot's keys, cuts to the next shot and loops.
// "sway" adds a slight handheld drift in metres; "startTime" skips into the tour.
class SampleCameraTourScript : public Script {
public:
#define SAMPLE_CAMERA_TOUR_FIELDS(X) \
    X(nlohmann::json, shots, nlohmann::json::array()) \
    X(float, sway, 0.02f) \
    X(float, startTime, 0.0f)

    SAMPLE_CAMERA_TOUR_FIELDS(SCRIPT_DECLARE_FIELD)
    SCRIPT_SERIALIZE_METHODS(SAMPLE_CAMERA_TOUR_FIELDS)

    void OnCreate(engine::GameObject& self) override;
    void OnUpdate(engine::GameObject& self, float dt) override;
    bool Update_IsParallelSafe() const override;

private:
    void Apply(engine::GameObject& self);

    std::vector<camera_tour::Shot> m_shots;
    float m_time = 0.0f;
};
