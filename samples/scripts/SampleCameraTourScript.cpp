// SampleCameraTourScript.cpp
// Sample script: SampleCameraTourScript implementation.

#include "SampleCameraTourScript.h"

#include "engine/ecs/transform.h"
#include "engine/scripting/script_dll_register.h"
#include "engine/scripting/script_runtime_api.h"

#include <cmath>

REGISTER_SCRIPT(SampleCameraTourScript)

namespace {

bool ReadVec3(const nlohmann::json& j, const char* key, camera_tour::Vec3& out) {
    const auto it = j.find(key);
    if (it == j.end() || !it->is_array() || it->size() < 3)
        return false;
    for (int i = 0; i < 3; ++i)
        if (!(*it)[i].is_number()) return false;
    out = { (*it)[0].get<float>(), (*it)[1].get<float>(), (*it)[2].get<float>() };
    return true;
}

}  // namespace

void SampleCameraTourScript::OnCreate(engine::GameObject& self) {
    m_shots.clear();
    m_time = startTime;
    if (shots.is_array()) {
        for (const auto& shotJson : shots) {
            if (!shotJson.is_object()) continue;
            camera_tour::Shot shot;
            const auto duration = shotJson.find("duration");
            if (duration != shotJson.end() && duration->is_number())
                shot.duration = duration->get<float>();
            const auto keys = shotJson.find("keys");
            if (keys != shotJson.end() && keys->is_array()) {
                for (const auto& keyJson : *keys) {
                    camera_tour::Key key;
                    if (keyJson.is_object() && ReadVec3(keyJson, "eye", key.eye)
                        && ReadVec3(keyJson, "look", key.look))
                        shot.keys.push_back(key);
                }
            }
            m_shots.push_back(std::move(shot));
        }
    }
    Apply(self);
}

void SampleCameraTourScript::OnUpdate(engine::GameObject& self, float dt) {
    m_time += dt;
    Apply(self);
}

void SampleCameraTourScript::Apply(engine::GameObject& self) {
    camera_tour::Key key;
    if (!camera_tour::Sample(m_shots, m_time, key))
        return;
    // Two incommensurate sines per axis, so the drift never visibly repeats.
    key.eye.x += sway * (std::sin(m_time * 1.3f) + 0.5f * std::sin(m_time * 2.9f));
    key.eye.y += sway * (std::sin(m_time * 1.7f + 1.0f) + 0.5f * std::sin(m_time * 3.7f));

    float pitch = 0.0f, yaw = 0.0f;
    camera_tour::AimAngles(key.eye, key.look, pitch, yaw);
    const DirectX::XMFLOAT3 pos = { key.eye.x, key.eye.y, key.eye.z };
    const DirectX::XMFLOAT3 rot = { pitch, yaw, 0.0f };
    self.SetPosition(pos);
    self.SetRotation(rot);
    if (engine::Transform* t = ScriptApi_FindTransform(self)) {
        t->localPosition = pos;
        t->localRotation = rot;
    }
}

bool SampleCameraTourScript::Update_IsParallelSafe() const {
    // Audited: only mutates the owning object's transform and its own members.
    return true;
}
