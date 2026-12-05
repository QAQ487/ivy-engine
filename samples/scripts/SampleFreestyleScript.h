// SampleFreestyleScript.h
// Declares SampleFreestyleScript.

#pragma once
#include "engine/scripting/Script.h"
#include "engine/scripting/script_fields.h"
#include "SampleFreestyleMath.h"

#include <string>
#include <vector>

class VisualComponent;

// Freestyle keepy-uppy loop (testbed scene_football_freestyle.json): one player (a Visual
// with the Mixamo soccer clips: kick up, stall, kneeing, header) and a ball (any object;
// no Rigidbody needed, the script places it every frame). Put it on an empty object.
//
// routine (SampleFreestyleMath.h) lists the player's clips in order and, for each, when
// the ball sits on which body spot. The script reads every clip's length once at start
// (one frame each), then loops: the clips play back to back (crossfade clipFade), the ball
// is held on the live bone positions during a touch, flies between touches (landing on the
// next spot wherever it is by then), drops back to its authored spot after the last touch
// and bounces, and the player plays idleClip for restSeconds before the next loop. Tune
// the touch times in the scene JSON: tools/soccer_clip_probe.py prints where each bone is
// in a clip. The camera (Intro camera mode) cycles three looks, one per step: a slow
// orbit, a low shot from the front and a close shot of the ball. Touches other objects:
// not parallel-safe.
class SampleFreestyleScript : public Script {
public:
#define SAMPLE_FREESTYLE_FIELDS(X) \
    X(std::string, playerName, std::string("Player")) \
    X(std::string, ballName, std::string("Ball")) \
    X(std::string, bonePrefix, std::string("mixamorig:")) \
    X(std::string, idleClip, std::string("idle")) \
    X(std::string, routine, std::string( \
        "kickUp: LI@0.50-0.70, LT@1.10; stallLeft: LI@0.42-2.62; kneeRight: RK@0.30; " \
        "stallRight: RI@0.42-1.56; kneeLeft: LK@0.52; headers: H@0.55, H@0.98-2.28, H@2.86, H@3.42; " \
        "stallLeft2: LI@0.42-1.74")) \
    X(float, restSeconds, 1.6f) \
    X(float, approachSeconds, 0.3f) \
    X(float, dropSeconds, 0.8f) \
    X(float, bounceHeight, 0.3f) \
    X(float, bounceRestitution, 0.45f) \
    X(float, gravity, 9.81f) \
    X(float, ballRadius, 0.11f) \
    X(float, clipFade, 0.12f) \
    X(float, frontSign, 1.0f) \
    X(float, cameraFollow, 6.0f)

    SAMPLE_FREESTYLE_FIELDS(SCRIPT_DECLARE_FIELD)
    SCRIPT_SERIALIZE_METHODS(SAMPLE_FREESTYLE_FIELDS)

    void OnCreate(engine::GameObject& self) override;
    void OnUpdate(engine::GameObject& self, float dt) override;
    bool Update_IsParallelSafe() const override;

private:
    enum class Phase { Resolve, Measure, Run };

    bool Resolve();
    void Measure();
    void StartLoop();
    void UpdateBall(float dt);
    bool SpotPosition(const std::string& alias, float extraUp, freestyle::V3& out) const;
    bool BoneWorld(const char* bone, freestyle::V3& out) const;
    void PlaceBall(freestyle::V3 p);
    void ApplyCamera(float dt, bool cut);
    freestyle::V3 Front() const;
    freestyle::V3 Chest() const;

    engine::GameObject* m_player = nullptr;
    engine::GameObject* m_ball = nullptr;
    VisualComponent* m_visual = nullptr;
    Phase m_phase = Phase::Resolve;

    std::vector<freestyle::Step> m_steps;
    std::vector<float> m_durations;
    freestyle::Timeline m_timeline;
    int m_measureIndex = 0;
    int m_measureFrames = 0;

    float m_time = 0.0f;          // loop time (game seconds)
    int m_step = -1;              // step playing (-1: none yet; m_steps.size(): rest)
    float m_shotTime = 0.0f;
    int m_shot = 0;

    freestyle::V3 m_rest;         // the ball's authored position
    DirectX::XMFLOAT3 m_restRotation{};
    freestyle::V3 m_ballPos;
    int m_flightTo = -1;          // touch the current flight / drop heads for
    freestyle::V3 m_flightFrom;
    freestyle::V3 m_flightGuess;
    float m_spin = 0.0f;          // degrees about X

    bool m_cameraValid = false;
    freestyle::V3 m_eye;
    freestyle::V3 m_target;
};
