// SampleCrossHeaderScript.h
// Declares SampleCrossHeaderScript.

#pragma once
#include "engine/scripting/Script.h"
#include "engine/scripting/script_fields.h"
#include "SampleCrossHeaderMath.h"

#include <string>
#include <vector>

class VisualComponent;

// Cross-and-finish loop (testbed scene_football_cross_header.json). Put it on an empty
// object. The scene needs:
// - a winger (Visual with idle + cross clips) — the Ball object (Rigidbody + SphereCollider,
//   so the cloth net catches it) is authored where he crosses from; he is placed behind it;
// - a striker (Visual with idle, two diagonal jog clips, header and scissor clips, and
//   visual.rootMotion "inPlace" so the script moves the object along the jog's root
//   motion) authored where he stands when he jumps;
// - a keeper (Visual with idle, claim, left / right dive and defeated clips) on the line.
//
// - optionally a defender (Visual with idle, sprint, header and slide clips, rootMotion
//   "inPlace"): he tracks the striker, or in the tackle play slides in and clears the ball.
//
// plays (SampleCrossHeaderMath.h) cycles header, tackle, claim, scissor and headerSave. Each loop
// the winger idles, then crosses; the cross is timed to meet the striker's forehead (or
// instep, or the keeper's hands) exactly when his clip reaches the touch: every player's
// clip start is planned back from that moment, and the striker's run starts so it ends on
// his mark. Over the last steerSeconds the ball is pulled onto the live bone. After the
// touch the ball flies free (physics, into the net), is held, or is steered into the
// diving keeper's hands and pushed round the post. The importer's clip axes are measured
// once from the jog clip's root motion (ScriptRuntimeApi v57). Camera (Intro mode): the
// winger, a broadcast angle on the flight, a close shot of the touch, then the net.
// Touches other objects: not parallel-safe.
class SampleCrossHeaderScript : public Script {
public:
#define SAMPLE_CROSS_HEADER_FIELDS(X) \
    X(std::string, wingerName, std::string("Winger")) \
    X(std::string, strikerName, std::string("Striker")) \
    X(std::string, keeperName, std::string("Keeper")) \
    X(std::string, ballName, std::string("Ball")) \
    X(std::string, bonePrefix, std::string("mixamorig:")) \
    X(std::string, plays, std::string("header, tackle, claim, scissor, headerSave")) \
    X(std::string, wingerIdleClip, std::string("idle")) \
    X(std::string, crossClip, std::string("cross")) \
    X(std::string, strikerIdleClip, std::string("idle")) \
    X(std::string, runRightClip, std::string("runRight")) \
    X(std::string, runLeftClip, std::string("runLeft")) \
    X(std::string, headerClip, std::string("header")) \
    X(std::string, scissorClip, std::string("scissor")) \
    X(std::string, keeperIdleClip, std::string("keeperIdle")) \
    X(std::string, keeperClaimClip, std::string("keeperClaim")) \
    X(std::string, keeperDiveLeftClip, std::string("keeperDiveLeft")) \
    X(std::string, keeperDiveRightClip, std::string("keeperDiveRight")) \
    X(std::string, keeperDefeatedClip, std::string("keeperDefeated")) \
    X(std::string, sprintClip, std::string("sprint")) \
    X(std::string, defenderName, std::string("Defender")) \
    X(std::string, defenderSlideClip, std::string("slide")) \
    X(std::string, strikerShotClip, std::string("shoot")) \
    X(float, tackleCrossFlight, 0.8f) \
    X(float, tackleRunSeconds, 0.8f) \
    X(float, sprintSpeed, 5.6f) \
    X(float, sprintAngle, 28.0f) \
    X(float, carrySeconds, 0.45f) \
    X(float, turnSeconds, 0.35f) \
    X(float, headerLeap, 0.3f) \
    X(float, leapRise, 0.3f) \
    X(float, leapFall, 0.45f) \
    X(float, wingerRunSeconds, 1.0f) \
    X(float, wingerCarry, 0.3f) \
    X(float, defenderLag, 0.18f) \
    X(float, defenderLeap, 0.18f) \
    X(float, airSlowScale, 0.55f) \
    X(int, airSlowMs, 450) \
    X(float, shakeAmount, 0.07f) \
    X(float, goalFlashRgbShift, 0.012f) \
    X(float, goalFlashSeconds, 0.6f) \
    X(float, clipRunDeltaX, -146.4f) \
    X(float, clipRunDeltaZ, 146.5f) \
    X(float, goalZ, 0.0f) \
    X(float, keeperLineOffset, 0.3f) \
    X(float, kickDelay, 1.2f) \
    X(float, crossFlight, 0.95f) \
    X(float, runSeconds, 1.6f) \
    X(float, strikerLate, 0.25f) \
    X(float, shotSpeed, 15.0f) \
    X(float, aimHalfWidth, 2.9f) \
    X(float, aimHighY, 2.0f) \
    X(float, keeperReachTime, 0.55f) \
    X(float, keeperSaveTime, 0.85f) \
    X(float, keeperReachScale, 1.05f) \
    X(float, keeperBeatenAboveY, 1.2f) \
    X(float, keeperBlendTime, 0.1f) \
    X(float, steerSeconds, 0.14f) \
    X(float, deflectSpeed, 8.0f) \
    X(float, ballRadius, 0.11f) \
    X(float, gravity, 9.81f) \
    X(float, afterSeconds, 3.2f) \
    X(float, clipFade, 0.15f) \
    X(float, touchSlowScale, 0.3f) \
    X(int, touchSlowMs, 900) \
    X(float, cameraFollow, 5.0f) \
    X(float, goalMouthHalfWidth, 3.66f) \
    X(float, crossbarY, 2.44f)

    SAMPLE_CROSS_HEADER_FIELDS(SCRIPT_DECLARE_FIELD)
    SCRIPT_SERIALIZE_METHODS(SAMPLE_CROSS_HEADER_FIELDS)

    void OnCreate(engine::GameObject& self) override;
    void OnUpdate(engine::GameObject& self, float dt) override;
    bool Update_IsParallelSafe() const override;

private:
    enum class Phase { Resolve, Measure, Run };
    enum class BallState { Rest, Cross, Held, ToKeeper, Free };
    enum class KeeperState { Idle, Moving, After };

    bool Resolve();
    void Measure();
    void Calibrate();
    void StartLoop();
    void UpdateWinger();
    void UpdateStriker();
    void UpdateDefender();
    void UpdateKeeper(float dt);
    void UpdateBall();
    void Touch();
    void UpdateCamera(float dt);
    void PlaceBall(cross::V3 p);
    bool Bone(VisualComponent* visual, const char* bone, cross::V3& out) const;
    bool KeeperHands(cross::V3& out) const;
    cross::V3 StrikerTouchLive() const;
    cross::V3 DefenderBootLive() const;
    cross::V3 StrikerFacing() const;
    float Scale(const engine::GameObject* o) const;

    engine::GameObject* m_winger = nullptr;
    engine::GameObject* m_striker = nullptr;
    engine::GameObject* m_keeper = nullptr;
    engine::GameObject* m_ball = nullptr;
    VisualComponent* m_wingerVisual = nullptr;
    VisualComponent* m_strikerVisual = nullptr;
    VisualComponent* m_keeperVisual = nullptr;
    engine::GameObject* m_defender = nullptr;
    VisualComponent* m_defenderVisual = nullptr;
    Phase m_phase = Phase::Resolve;
    int m_measureIndex = 0;
    int m_measureFrames = 0;
    float m_runDuration[2] = {0.0f, 0.0f};

    cross::RigFrame m_rig;
    std::vector<cross::Play> m_plays;
    int m_playIndex = 0;
    int m_shotIndex = 0;
    cross::Play m_play = cross::Play::Header;
    cross::Timing m_timing;
    float m_time = 0.0f;

    cross::V3 m_spot;          // the ball's authored position: the cross is struck from there
    DirectX::XMFLOAT3 m_ballRotation{};
    cross::V3 m_mark;          // the striker's authored position: where he jumps
    float m_strikerYaw = 0.0f;
    cross::V3 m_runStart;
    int m_run = 0;             // 0: runRightClip, 1: runLeftClip
    int m_strikerStage = 0;    // 0 idle, 1 running, 2 touch clip, 3 after
    float m_strikerClipLength = 0.0f;
    int m_wingerStage = 0;     // 0 idle, 1 crossing, 2 after
    float m_wingerClipLength = 0.0f;

    // Sprint (sprintClip in place, moved by the script); false: the jog clips' root motion.
    bool m_useSprint = false;
    cross::Sprint m_sprint;         // striker
    float m_runYaw = 0.0f;          // striker facing while sprinting
    float m_leap = 0.0f;            // striker leap height this play
    float m_touchTime = 0.0f;       // loop time of the striker's touch
    cross::Sprint m_wingerSprint;
    float m_wingerYaw = 0.0f;
    cross::Sprint m_defenderSprint;
    float m_defenderYaw = 0.0f;
    float m_defenderRunYaw = 0.0f;
    int m_defenderStage = 0;        // 0 idle, 1 sprint, 2 header, 3 after
    float m_defenderClipLength = 0.0f;
    cross::V3 m_tackleDir;          // horizontal unit: the defender's slide
    cross::V3 m_slideFrom;          // where his slide clip starts
    cross::V3 m_tackleTarget;       // the boot meets the cross here
    bool m_airSlowDone = false;
    float m_shake = 0.0f;
    float m_clock = 0.0f;

    cross::V3 m_keeperPos;
    KeeperState m_keeperState = KeeperState::Idle;
    float m_keeperStart = -1.0f; // loop time his move starts (-1: none)
    bool m_keeperLeft = false;
    float m_keeperClock = 0.0f;
    float m_keeperLength = 0.0f;
    bool m_saveLeft = false;

    BallState m_ballState = BallState::Rest;
    cross::V3 m_crossTarget;   // where the cross meets the receiver (planned)
    cross::V3 m_crossVelocity;
    cross::V3 m_aim;           // after the striker's touch
    cross::V3 m_touchPos;      // where the touch actually happened
    cross::V3 m_saveVelocity;
    float m_saveArrival = 0.0f;
    bool m_inGoal = false;

    int m_shot = -1;
    float m_shotTime = 0.0f;
    bool m_cameraValid = false;
    cross::V3 m_eye;
    cross::V3 m_target;
};
