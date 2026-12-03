// SampleShootBallScript.h
// Declares SampleShootBallScript.

#pragma once
#include "engine/scripting/Script.h"
#include "engine/scripting/script_fields.h"

// Cloth demo (ADR 0012): put on a ball (sphere collider + dynamic Rigidbody). Every
// `interval` seconds the ball goes back to where it started and is shot at the next of
// six aim points on the goal line z = goalZ (corners, low and high middle), at `speed`
// m/s, compensating for gravity so it reaches the aim point. With resetNet != 0 every
// cloth in the scene is put back to rest before each shot (ScriptApi_ClothReset, v54),
// as a title-screen loop would; then the script touches other objects and is not
// parallel-safe. Otherwise it touches its own object only.
class SampleShootBallScript : public Script {
public:
#define SAMPLE_SHOOT_BALL_FIELDS(X) \
    X(float, interval, 3.0f) \
    X(float, speed, 24.0f) \
    X(float, goalZ, 0.0f) \
    X(float, aimHalfWidth, 2.8f) \
    X(float, aimLowY, 0.5f) \
    X(float, aimHighY, 1.9f) \
    X(float, gravity, 9.81f) \
    X(int, resetNet, 1)

    SAMPLE_SHOOT_BALL_FIELDS(SCRIPT_DECLARE_FIELD)
    SCRIPT_SERIALIZE_METHODS(SAMPLE_SHOOT_BALL_FIELDS)

    void OnCreate(engine::GameObject& self) override;
    void OnUpdate(engine::GameObject& self, float dt) override;
    bool Update_IsParallelSafe() const override;

private:
    void Shoot(engine::GameObject& self);

    DirectX::XMFLOAT3 m_spot{};
    float m_timer = 0.0f;
    int m_shot = 0;
};
