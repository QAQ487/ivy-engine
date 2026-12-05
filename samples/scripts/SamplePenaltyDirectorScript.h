// SamplePenaltyDirectorScript.h
// Declares SamplePenaltyDirectorScript.

#pragma once
#include "engine/scripting/Script.h"
#include "engine/scripting/script_fields.h"
#include "SamplePenaltyShotMath.h"
#include "SamplePenaltyOutcomeMath.h"
#include "SamplePenaltyFxMath.h"

#include <DirectXMath.h>
#include <string>
#include <vector>

class VisualComponent;

// Cinematic penalty-kick loop for the cloth goal net (ADR 0012), e.g. behind a title
// screen. Put it on an empty object in a scene with a kicker (a Visual with an idle clip
// and a penalty-kick clip, e.g. Mixamo Y Bot + "Soccer Penalty Kick") and a ball (sphere
// collider + dynamic Rigidbody) on the penalty spot, goal on the spot's +Z side.
//
// Each loop: ball on the spot -> kicker waiting -> run-up (side tracking camera) ->
// strike in slow motion -> camera chases the ball -> reverse angle from behind the net,
// slow motion as the ball hits it -> wide crane while the net settles -> the net
// (ScriptApi_ClothReset, v54), ball and kicker are reset and the next shot goes to
// another corner; before every kick the ball is put back on the spot with its authored
// rotation, no velocity and no spin. The camera uses the Intro camera mode (ScriptApi_CameraSet*).
//
// Optional goalkeeper (keeperName; a Visual with an idle clip and two diving saves, the
// Mixamo "dive to the left" one being the keeper's own left): stands on the goal line
// facing the kicker, turned with the kicker's measured clip axes. Each shot he dives
// towards a high shot (it beats him over the top) or the wrong way from a low one, timed
// so that he is keeperReachTime into the dive clip as the ball arrives; when the dive
// clip ends he goes straight into his defeated loop (keeperDefeatedClip; the idle loop if
// that is empty) where the dive left him (read from keeperHipsBone), so he never freezes
// on the last frame. Idle -> dive and dive -> defeated crossfade over keeperBlendTime
// (ScriptApi_Visual_CrossFadeClip, v55; 0 = instant switch). He has no
// collider, so the ball never touches him. Clip names are per mesh asset: when the keeper
// shares the kicker's mesh, give his clips names the kicker does not use.
//
// The kicker is placed by the script so that the clip's foot meets the ball: clipBall*
// is the ball centre at contact in clip units (Mixamo: centimetres, before the object's
// scale) and clipHips* where the clip puts the hips when it starts. At start the script
// plays the kick for a few frames and reads the hips bone, which tells how the importer
// mapped the clip's axes, then moves and turns the kicker. Touches other objects: not
// parallel-safe.
//
// Optional camera post-process (cameraFx, off by default; ScriptApi_PostFX_*, v56): each
// shot eases its own look in over the scene's settings.render.postFx (SamplePenaltyFxMath.h)
// in real time: vignette closing in on the run-up, a desaturated high-contrast strike held
// for the slow motion, a slight RGB split on the chase, and at the goal a bloom flash plus
// an RGB burst; the wide shot returns to the scene look. cameraFxStrength scales it all.
// The scene look is restored when the script is destroyed (and on scene load / Play stop).
//
// Optional shot outcomes (outcomes, SamplePenaltyOutcomeMath.h; empty = every shot is the
// goal above): a comma / space separated list played in order, one per loop: goal, save,
// block, catchLow, catchHigh, catchJump, keeperMiss, wide. save / block alternate his left
// and right clips; the catches, save and block aim the ball where the keeper clip's hands
// will be (KeeperMoveFor, scaled by keeperReachScale) and start the clip so they get there
// together, then pull the ball onto the live hand bones over the last steerSeconds of the
// flight. A catch keeps the ball in his hands until the next loop; save / block deflect it
// (deflectSpeed) and he goes back to idle when the clip ends. keeperMiss plays his miss
// clip and the ball goes in beside his hand; wide shoots past the goal. Only goal and
// keeperMiss flash and slow the net; touches get their own slow motion and shake.
class SamplePenaltyDirectorScript : public Script {
public:
#define SAMPLE_PENALTY_DIRECTOR_FIELDS(X) \
    X(std::string, kickerName, std::string("Kicker")) \
    X(std::string, ballName, std::string("Ball")) \
    X(std::string, idleClip, std::string("idle")) \
    X(std::string, kickClip, std::string("kick")) \
    X(std::string, hipsBone, std::string("mixamorig:Hips")) \
    X(std::string, keeperName, std::string("Keeper")) \
    X(std::string, keeperIdleClip, std::string("keeperIdle")) \
    X(std::string, keeperDiveLeftClip, std::string("keeperDiveLeft")) \
    X(std::string, keeperDiveRightClip, std::string("keeperDiveRight")) \
    X(std::string, keeperDefeatedClip, std::string("keeperDefeated")) \
    X(std::string, keeperHipsBone, std::string("mixamorig:Hips")) \
    X(float, keeperLineOffset, 0.3f) \
    X(float, keeperReachTime, 0.85f) \
    X(float, keeperBeatenAboveY, 1.6f) \
    X(float, keeperBlendTime, 0.25f) \
    X(float, contactTime, 0.71f) \
    X(float, clipBallX, -97.0f) \
    X(float, clipBallY, 11.0f) \
    X(float, clipBallZ, 220.0f) \
    X(float, clipHipsX, -14.8f) \
    X(float, clipHipsZ, 32.5f) \
    X(float, shotSpeed, 24.0f) \
    X(float, goalZ, 0.0f) \
    X(float, aimHalfWidth, 3.0f) \
    X(float, aimLowY, 0.45f) \
    X(float, aimHighY, 2.05f) \
    X(float, gravity, 9.81f) \
    X(float, strikeSlowScale, 0.2f) \
    X(int, strikeSlowMs, 900) \
    X(float, netSlowScale, 0.3f) \
    X(int, netSlowMs, 1400) \
    X(float, shakeAmount, 0.08f) \
    X(float, spotDuration, 1.6f) \
    X(float, kickerDuration, 1.7f) \
    X(float, chaseMaxDuration, 0.8f) \
    X(float, netDuration, 2.6f) \
    X(float, wideDuration, 2.8f) \
    X(bool, cameraFx, false) \
    X(float, cameraFxStrength, 1.0f) \
    X(float, goalFlashSeconds, 0.7f) \
    X(float, goalFlashRgbShift, 0.012f) \
    X(std::string, outcomes, std::string("")) \
    X(std::string, keeperBlockLeftClip, std::string("keeperBlockLeft")) \
    X(std::string, keeperBlockRightClip, std::string("keeperBlockRight")) \
    X(std::string, keeperCatchLowClip, std::string("keeperCatchLow")) \
    X(std::string, keeperCatchHighClip, std::string("keeperCatchHigh")) \
    X(std::string, keeperCatchJumpClip, std::string("keeperCatchJump")) \
    X(std::string, keeperMissClip, std::string("keeperMiss")) \
    X(std::string, keeperLeftHandBone, std::string("mixamorig:LeftHand")) \
    X(std::string, keeperRightHandBone, std::string("mixamorig:RightHand")) \
    X(float, keeperReachScale, 1.05f) \
    X(float, steerSeconds, 0.14f) \
    X(float, deflectSpeed, 9.0f) \
    X(float, ballRadius, 0.11f) \
    X(float, goalMouthHalfWidth, 3.66f) \
    X(float, crossbarY, 2.44f)

    SAMPLE_PENALTY_DIRECTOR_FIELDS(SCRIPT_DECLARE_FIELD)
    SCRIPT_SERIALIZE_METHODS(SAMPLE_PENALTY_DIRECTOR_FIELDS)

    void OnCreate(engine::GameObject& self) override;
    void OnUpdate(engine::GameObject& self, float dt) override;
    void OnDestroy(engine::GameObject& self) override;
    bool Update_IsParallelSafe() const override;

private:
    enum class Phase { Resolve, Calibrate, Spot, Kicker, RunUp, Chase, Net, Wide };

    bool Resolve();
    void FinishCalibration(bool measured, penalty::V3 hipsWorld);
    void StartLoop();
    void ResetBall();
    void ResetKeeper();
    void UpdateKeeper(float dt);
    void Enter(Phase phase);
    void Launch();
    penalty::V3 BallPosition() const;
    penalty::V3 BallVelocity() const;
    penalty::V3 HipsWorld(bool& ok) const;
    void ApplyCamera(const penalty::Pose& pose, float dt);
    void UpdateFx();
    void ChooseOutcome();
    const std::string& OutcomeClip() const;
    void UpdateBall();
    bool KeeperHands(penalty::V3& left, penalty::V3& right) const;

    engine::GameObject* m_kicker = nullptr;
    engine::GameObject* m_ball = nullptr;
    VisualComponent* m_visual = nullptr;
    engine::GameObject* m_keeper = nullptr;       // optional
    VisualComponent* m_keeperVisual = nullptr;
    float m_keeperDiveTime = 0.0f;                // m_kickTime at which he dives
    bool m_keeperDived = false;
    bool m_keeperDiving = false;                  // dive clip playing
    float m_keeperDiveClock = 0.0f;               // time into the dive clip
    float m_keeperDiveLength = 0.0f;              // its duration
    Phase m_phase = Phase::Resolve;
    float m_phaseTime = 0.0f;
    float m_kickTime = 0.0f;                      // since the run-up began
    float m_clock = 0.0f;
    float m_shake = 0.0f;
    int m_calibrationFrames = 0;
    int m_shot = 0;
    bool m_launched = false;
    bool m_inGoal = false;
    float m_side = 1.0f;
    penalty::RigFrame m_rig;
    penalty::V3 m_spot;
    DirectX::XMFLOAT3 m_ballRotation{}; // authored pose, restored before every kick
    penalty::V3 m_kickerChest;
    penalty::V3 m_hipsStart;
    penalty::V3 m_hipsSmooth;
    penalty::V3 m_aim;

    // outcomes state
    enum class BallState { Free, Steer, Held, Loose };
    std::vector<penalty::Outcome> m_outcomes;     // parsed once in Resolve
    penalty::Outcome m_outcome = penalty::Outcome::Goal;
    bool m_moveLeft = true;                       // save / block side (his left)
    int m_outcomeIndex = 0;
    int m_sideToggle = 0;
    int m_wideIndex = 0;
    float m_arrivalTime = 0.0f;                   // m_kickTime when the ball meets the hands
    BallState m_ballState = BallState::Free;
    float m_steerStart = 0.0f;
    penalty::V3 m_steerPos;
    penalty::V3 m_steerVel;

    // cameraFx state
    bool m_fxActive = false;                      // the scene look has been read
    bool m_fxUnavailable = false;                 // host older than v56
    ScriptPostFx m_fxScene{};
    penalty_fx::Look m_fxLook{};
    double m_fxLastReal = -1.0;
    float m_fxStrikeHold = 0.0f;                  // real seconds of the strike look left
    float m_fxFlashTime = -1.0f;                  // real seconds since the goal (< 0: none)
};
