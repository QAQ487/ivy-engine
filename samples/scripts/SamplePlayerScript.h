// SamplePlayerScript.h
// Declares SamplePlayerScript.

#pragma once
#include "engine/scripting/Script.h"
#include "engine/scripting/script_fields.h"

#include <string>

// WASD / stick mover with Space jump, Y Bot clips and a third-person rig where the
// character always faces the camera direction: the mouse / right stick turn the camera
// and the character together, W moves along the facing, D 90 deg clockwise from it,
// S 180 deg and A 270 deg (strafe / back-pedal, the character never turns to the move
// direction).
class SamplePlayerScript : public Script {
public:
#define SAMPLE_PLAYER_FIELDS(X) \
    X(float, moveSpeed, 6.0f) \
    X(float, jumpForce, 20.0f) \
    X(float, jumpRiseMultiplier, 2.0f) \
    X(float, fallMultiplier, 5.5f) \
    X(std::string, idleClip, "idle") \
    X(std::string, runClip, "run") \
    X(std::string, jumpClip, "jump") \
    X(float, blendSeconds, 0.2f) /* clip crossfade; 0 = hard cut */ \
    X(float, cameraLookHeight, 0.0f) /* follow camera aim height; 0 = camera default */ \
    X(bool, cameraCollision, false) /* follow camera stops at walls */

    SAMPLE_PLAYER_FIELDS(SCRIPT_DECLARE_FIELD)
    SCRIPT_SERIALIZE_METHODS(SAMPLE_PLAYER_FIELDS)

    void OnCreate(engine::GameObject& self) override;
    void OnUpdate(engine::GameObject& self, float dt) override;
    void OnDestroy(engine::GameObject& self) override;

private:
    // Camera orbit yaw in degrees, written by ThirdPersonCamera (mouse / right stick).
    // It is also the character facing and the reference for WASD.
    float m_cameraYaw = 0.0f;
    bool m_wasJumpHeld = false;
    bool m_jumpOneShot = false;
    float m_jumpTakeoffY = 0.0f;
    bool m_jumpLeftGround = false;
    std::string m_locomotionClip;

    void TryJump(engine::GameObject& self);
    void SyncPlayerAnimation(engine::GameObject& self, float dt);
    bool JumpHasLanded(engine::GameObject& self);
};
