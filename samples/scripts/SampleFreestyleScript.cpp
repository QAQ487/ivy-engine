// SampleFreestyleScript.cpp
// Sample script: SampleFreestyleScript implementation.

#include "SampleFreestyleScript.h"

#include "engine/scripting/script_dll_register.h"
#include "engine/scripting/script_runtime_api.h"

#include <algorithm>
#include <cmath>

REGISTER_SCRIPT(SampleFreestyleScript)

using freestyle::V3;

namespace {

V3 FromXM(const DirectX::XMFLOAT3& v) { return {v.x, v.y, v.z}; }
DirectX::XMFLOAT3 ToXM(V3 v) { return {v.x, v.y, v.z}; }

constexpr int kMeasureFrames = 2;     // frames a clip plays before its length is read
constexpr int kMeasureGiveUp = 30;    // no length by then: 1 s
constexpr float kChestHeight = 1.3f;  // above the player's origin (m)

} // namespace

void SampleFreestyleScript::OnCreate(engine::GameObject&) {
    m_phase = Phase::Resolve;
    m_time = 0.0f;
    m_step = -1;
    m_shot = 0;
    m_cameraValid = false;
}

bool SampleFreestyleScript::Resolve() {
    m_player = ScriptApi_FindGameObjectByName(playerName.c_str());
    m_ball = ScriptApi_FindGameObjectByName(ballName.c_str());
    if (!m_player || !m_ball)
        return false;
    m_visual = ScriptApi_FindVisualComponent(*m_player);
    if (!m_visual)
        return false;
    m_rest = FromXM(m_ball->GetPosition());
    m_restRotation = m_ball->GetRotation();
    m_ballPos = m_rest;
    m_steps = freestyle::ParseRoutine(routine);
    m_durations.assign(m_steps.size(), 0.0f);
    m_measureIndex = 0;
    m_measureFrames = 0;

    const ScriptRuntimeApi* api = ScriptRuntimeApi_GetHost();
    if (api && api->engineGuiSetCameraMode)
        api->engineGuiSetCameraMode(CameraMode::Intro);
    return true;
}

// One clip at a time: play it, read its length a couple of frames later.
void SampleFreestyleScript::Measure() {
    if (m_measureIndex >= static_cast<int>(m_steps.size())) {
        m_timeline = freestyle::BuildTimeline(m_steps, m_durations, restSeconds);
        StartLoop();
        m_phase = Phase::Run;
        return;
    }
    if (m_measureFrames == 0)
        ScriptApi_Visual_PlayClipLoop(m_visual, m_steps[static_cast<size_t>(m_measureIndex)].clip.c_str(), false);
    ++m_measureFrames;
    if (m_measureFrames < kMeasureFrames)
        return;
    const float d = ScriptApi_Visual_GetClipDuration(m_visual);
    if (d > 0.0f || m_measureFrames >= kMeasureGiveUp) {
        m_durations[static_cast<size_t>(m_measureIndex)] = d > 0.0f ? d : 1.0f;
        ++m_measureIndex;
        m_measureFrames = 0;
    }
}

void SampleFreestyleScript::StartLoop() {
    m_time = 0.0f;
    m_step = -1;
    m_flightTo = -1;
    m_spin = 0.0f;
    m_ball->SetRotation(m_restRotation);
    PlaceBall(m_rest);
}

V3 SampleFreestyleScript::Front() const {
    const float yaw = m_player ? m_player->GetRotation().y : 0.0f;
    const float sign = frontSign < 0.0f ? -1.0f : 1.0f;
    return penalty::RotateY(V3{0.0f, 0.0f, sign}, yaw);
}

V3 SampleFreestyleScript::Chest() const {
    return FromXM(m_player->GetPosition()) + V3{0.0f, kChestHeight, 0.0f};
}

bool SampleFreestyleScript::BoneWorld(const char* bone, V3& out) const {
    DirectX::XMFLOAT3 pos{}, rot{};
    const std::string name = bonePrefix + bone;
    if (!ScriptApi_Visual_TryGetBoneWorld(m_visual, name.c_str(), pos, rot))
        return false;
    out = FromXM(pos);
    return penalty::IsFinite(out);
}

bool SampleFreestyleScript::SpotPosition(const std::string& alias, float extraUp, V3& out) const {
    const freestyle::Spot* spot = freestyle::FindSpot(alias);
    if (!spot)
        return false;
    V3 a;
    if (!BoneWorld(spot->boneA, a))
        return false;
    if (spot->boneB) {
        V3 b;
        if (!BoneWorld(spot->boneB, b))
            return false;
        a = freestyle::Lerp(a, b, spot->weightB);
    }
    out = a + V3{0.0f, spot->up + extraUp, 0.0f};
    return true;
}

void SampleFreestyleScript::PlaceBall(V3 p) {
    if (!penalty::IsFinite(p))
        return;
    const float moved = penalty::Length(p - m_ballPos);
    m_ballPos = p;
    m_ball->SetPosition(ToXM(p));
    m_ball->m_previousPosition = ToXM(p);
    ScriptApi_RigidbodySetVelocity(*m_ball, {0.0f, 0.0f, 0.0f}); // in case the ball has one
    m_spin = std::fmod(m_spin + freestyle::SpinDegrees(moved, ballRadius), 360.0f);
    m_ball->SetRotation({m_spin, m_restRotation.y, m_restRotation.z});
}

void SampleFreestyleScript::UpdateBall(float) {
    using freestyle::BallMode;
    const freestyle::BallPhase ph = freestyle::PhaseAt(m_timeline, m_time, approachSeconds, dropSeconds);
    const auto& touches = m_timeline.touches;
    const auto touchSpot = [&](int i, V3& out) {
        const freestyle::TimedTouch& t = touches[static_cast<size_t>(i)];
        return SpotPosition(t.spot, t.up, out);
    };

    switch (ph.mode) {
    case BallMode::Rest: {
        m_flightTo = -1;
        float h = 0.0f;
        if (!touches.empty() && m_time >= ph.to && ph.to > 0.0f)
            h = freestyle::BounceHeight(m_time - ph.to, bounceHeight, bounceRestitution, gravity);
        PlaceBall(m_rest + V3{0.0f, h, 0.0f});
        return;
    }
    case BallMode::Approach: {
        V3 spot;
        if (!touchSpot(0, spot))
            return;
        PlaceBall(freestyle::Lerp(m_rest, spot, freestyle::Ease(ph.u)));
        return;
    }
    case BallMode::Held: {
        V3 spot;
        if (touchSpot(ph.touch, spot))
            PlaceBall(spot);
        m_flightTo = -1;
        return;
    }
    case BallMode::Flight:
    case BallMode::Drop: {
        if (m_flightTo != ph.touch) { // just released: aim where the next spot is now
            m_flightTo = ph.touch;
            m_flightFrom = m_ballPos;
            m_flightGuess = m_rest;
            if (ph.mode == BallMode::Flight)
                touchSpot(ph.touch, m_flightGuess);
        }
        V3 live = m_flightGuess;
        if (ph.mode == BallMode::Flight)
            touchSpot(ph.touch, live);
        const float T = ph.to - ph.from;
        PlaceBall(freestyle::FlightPos(m_flightFrom, m_flightGuess, T, gravity, m_time - ph.from, live));
        return;
    }
    }
}

void SampleFreestyleScript::ApplyCamera(float dt, bool cut) {
    const freestyle::Pose pose = freestyle::ShotFor(m_shot, Chest(), m_ballPos, Front(), m_shotTime);
    const float k = cut || !m_cameraValid ? 1.0f : 1.0f - std::exp(-dt * std::max(cameraFollow, 0.1f));
    m_eye = freestyle::Lerp(m_eye, pose.eye, k);
    m_target = freestyle::Lerp(m_target, pose.target, k);
    m_cameraValid = true;
    ScriptApi_CameraSetPosition(ToXM(m_eye));
    ScriptApi_CameraSetTarget(ToXM(m_target));
    ScriptApi_CameraSetUp({0.0f, 1.0f, 0.0f});
}

void SampleFreestyleScript::OnUpdate(engine::GameObject&, float dt) {
    if (!(dt > 0.0f))
        return;

    switch (m_phase) {
    case Phase::Resolve:
        if (Resolve())
            m_phase = Phase::Measure;
        return;
    case Phase::Measure:
        Measure();
        if (m_player)
            ApplyCamera(dt, true);
        return;
    case Phase::Run:
        break;
    }

    m_time += dt;
    m_shotTime += dt;
    if (m_time >= m_timeline.loopLength)
        StartLoop();

    // Clips: the step playing now, then the idle loop while resting.
    const int stepCount = static_cast<int>(m_steps.size());
    const int step = m_time >= m_timeline.routineEnd ? stepCount : freestyle::StepAt(m_timeline, m_time);
    bool cut = false;
    if (step != m_step) {
        m_step = step;
        if (step < stepCount)
            ScriptApi_Visual_CrossFadeClip(m_visual, m_steps[static_cast<size_t>(step)].clip.c_str(), false, clipFade);
        else
            ScriptApi_Visual_CrossFadeClip(m_visual, idleClip.c_str(), true, clipFade);
        ++m_shot;
        m_shotTime = 0.0f;
        cut = true;
    }

    UpdateBall(dt);
    ApplyCamera(dt, cut);
}

bool SampleFreestyleScript::Update_IsParallelSafe() const {
    // Moves the ball and the camera, and drives the player's clips.
    return false;
}
