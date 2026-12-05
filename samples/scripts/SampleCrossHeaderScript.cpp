// SampleCrossHeaderScript.cpp
// Sample script: SampleCrossHeaderScript implementation.

#include "SampleCrossHeaderScript.h"

#include "engine/scripting/script_dll_register.h"
#include "engine/scripting/script_runtime_api.h"

#include <algorithm>
#include <cmath>

REGISTER_SCRIPT(SampleCrossHeaderScript)

using cross::Play;
using cross::V3;

namespace {

V3 FromXM(const DirectX::XMFLOAT3& v) { return {v.x, v.y, v.z}; }
DirectX::XMFLOAT3 ToXM(V3 v) { return {v.x, v.y, v.z}; }

constexpr int kMeasureFrames = 2;    // frames a clip plays before its length is read
constexpr int kMeasureGiveUp = 30;   // no length by then: 0.8 s
constexpr float kFallbackRun = 0.8f;

// Live touch point from the striker's bone (clip measurements in tools/soccer_clip_probe.py):
// the ball sits this far in front of / above the bone at the touch (metres, at scale 0.01).
constexpr float kHeaderForward = 0.12f, kHeaderUp = -0.08f; // HeadTop_End -> forehead
constexpr float kScissorForward = 0.03f, kScissorUp = 0.05f; // RightToeBase -> instep

void SetPose(engine::GameObject* o, V3 pos, float yaw) {
    o->SetPosition(ToXM(pos));
    o->m_previousPosition = ToXM(pos);
    o->SetRotation({0.0f, yaw, 0.0f});
}

} // namespace

void SampleCrossHeaderScript::OnCreate(engine::GameObject&) {
    m_phase = Phase::Resolve;
    m_cameraValid = false;
    m_shot = -1;
    m_playIndex = 0;
    m_shotIndex = 0;
}

float SampleCrossHeaderScript::Scale(const engine::GameObject* o) const {
    return o ? std::max(std::fabs(o->GetScale().x), 1.0e-6f) : 1.0f;
}

bool SampleCrossHeaderScript::Resolve() {
    m_winger = ScriptApi_FindGameObjectByName(wingerName.c_str());
    m_striker = ScriptApi_FindGameObjectByName(strikerName.c_str());
    m_ball = ScriptApi_FindGameObjectByName(ballName.c_str());
    if (!m_winger || !m_striker || !m_ball)
        return false;
    m_wingerVisual = ScriptApi_FindVisualComponent(*m_winger);
    m_strikerVisual = ScriptApi_FindVisualComponent(*m_striker);
    if (!m_wingerVisual || !m_strikerVisual)
        return false;
    m_keeper = keeperName.empty() ? nullptr : ScriptApi_FindGameObjectByName(keeperName.c_str());
    m_keeperVisual = m_keeper ? ScriptApi_FindVisualComponent(*m_keeper) : nullptr;
    if (!m_keeperVisual)
        m_keeper = nullptr; // no keeper: only the scoring plays run

    m_spot = FromXM(m_ball->GetPosition());
    m_ballRotation = m_ball->GetRotation();
    m_mark = FromXM(m_striker->GetPosition());
    m_plays = cross::ParsePlayList(plays);
    ScriptApi_Visual_SetRootMotion(m_strikerVisual, true); // the script moves him along the run
    m_measureIndex = 0;
    m_measureFrames = 0;

    const ScriptRuntimeApi* api = ScriptRuntimeApi_GetHost();
    if (api && api->engineGuiSetCameraMode)
        api->engineGuiSetCameraMode(CameraMode::Intro);
    return true;
}

// The two jog clips' lengths (their root motion over that time is the run speed).
void SampleCrossHeaderScript::Measure() {
    if (m_measureIndex >= 2) {
        Calibrate();
        StartLoop();
        m_phase = Phase::Run;
        return;
    }
    const std::string& clip = m_measureIndex == 0 ? runRightClip : runLeftClip;
    if (m_measureFrames == 0)
        ScriptApi_Visual_PlayClipLoop(m_strikerVisual, clip.c_str(), true);
    ++m_measureFrames;
    if (m_measureFrames < kMeasureFrames)
        return;
    const float d = ScriptApi_Visual_GetClipDuration(m_strikerVisual);
    if (d > 0.0f || m_measureFrames >= kMeasureGiveUp) {
        m_runDuration[m_measureIndex] = d > 0.0f ? d : kFallbackRun;
        ++m_measureIndex;
        m_measureFrames = 0;
    }
}

// How the importer maps the clips' horizontal axes: the jog clip's root motion, read in
// the striker's local space, against the same motion in clip units.
void SampleCrossHeaderScript::Calibrate() {
    DirectX::XMFLOAT3 d{};
    if (!ScriptApi_Visual_GetClipRootDelta(m_strikerVisual, runRightClip.c_str(), d) || !penalty::IsFinite(FromXM(d))) {
        m_rig = cross::RigFrame{};
        return;
    }
    const V3 local = penalty::RotateY(FromXM(d), -m_striker->GetRotation().y) * (1.0f / Scale(m_striker));
    m_rig = penalty::CalibrateRig(local.x, local.z, clipRunDeltaX, clipRunDeltaZ);
}

// Plans the whole loop: this play, every clip start, the striker's run and the cross.
void SampleCrossHeaderScript::StartLoop() {
    m_play = m_plays[static_cast<size_t>(m_playIndex++) % m_plays.size()];
    if (!m_keeper && !cross::PlayScores(m_play))
        m_play = Play::Header;
    m_time = 0.0f;
    m_inGoal = false;
    ScriptApi_ClothReset(nullptr);

    // Striker: facing the goal (or away from it for the overhead kick), on his mark.
    const V3 toGoal = {-m_mark.x, 0.0f, goalZ - m_mark.z};
    m_strikerYaw = cross::FacingYaw(m_rig, cross::BackToGoal(m_play) ? toGoal * -1.0f : toGoal);
    const cross::ClipTouch touch = m_play == Play::Scissor ? cross::ScissorTouch() : cross::HeaderTouch();
    const V3 strikerTouch = cross::AttackerClipToWorld(m_rig, m_strikerYaw, m_mark, touch.point, Scale(m_striker));

    // Keeper on his line, idle.
    m_keeperPos = {m_keeper ? m_keeper->GetPosition().x : 0.0f, m_keeper ? m_keeper->GetPosition().y : 0.0f,
                   goalZ - keeperLineOffset};
    if (m_keeper) {
        SetPose(m_keeper, m_keeperPos, penalty::KeeperYaw(m_rig));
        ScriptApi_Visual_PlayClipLoop(m_keeperVisual, keeperIdleClip.c_str(), true);
    }
    m_keeperState = KeeperState::Idle;
    const float keeperScale = Scale(m_keeper);
    m_crossTarget = m_play == Play::Claim
                        ? penalty::KeeperMoveAim(m_rig, m_keeperPos, cross::ClaimMove(), keeperScale,
                                                 keeperReachScale, ballRadius)
                        : strikerTouch;

    m_timing = cross::PlanTiming(m_play, kickDelay, crossFlight, touch.time, runSeconds, strikerLate);
    m_crossVelocity = cross::VelocityFor(m_spot, m_crossTarget, m_timing.arrival - m_timing.crossTime, gravity);

    // After the striker's touch: high corner (beaten keeper) or into the keeper's dive.
    m_keeperStart = m_timing.keeperClip;
    if (m_play == Play::HeaderSave) {
        m_saveLeft = !m_saveLeft;
        m_keeperLeft = m_saveLeft;
        m_aim = penalty::KeeperMoveAim(m_rig, m_keeperPos, penalty::KeeperMoveFor(penalty::Outcome::Save, m_saveLeft),
                                       keeperScale, keeperReachScale, ballRadius);
        const float flight = penalty::FlightTime(m_crossTarget, m_aim, shotSpeed);
        m_saveArrival = m_timing.arrival + flight;
        m_keeperStart = std::max(m_saveArrival - keeperSaveTime, 0.0f);
    } else if (m_play != Play::Claim) {
        m_aim = cross::GoalAim(m_shotIndex++, aimHalfWidth, aimHighY, goalZ);
        const float flight = penalty::FlightTime(m_crossTarget, m_aim, shotSpeed);
        m_keeperStart = std::max(m_timing.arrival + flight - keeperReachTime, 0.0f);
        m_keeperLeft = penalty::KeeperDivesLeft(m_rig, penalty::KeeperDiveSide(m_aim, keeperBeatenAboveY));
    }
    if (!m_keeper)
        m_keeperStart = -1.0f;

    // Striker's run: alternate the two diagonal jogs, ending on his mark.
    m_run = (m_playIndex % 2 == 0) ? 1 : 0;
    SetPose(m_striker, m_mark, m_strikerYaw); // the root delta is read with this facing
    DirectX::XMFLOAT3 delta{};
    V3 runVelocity{};
    const std::string& runClip = m_run == 0 ? runRightClip : runLeftClip;
    if (ScriptApi_Visual_GetClipRootDelta(m_strikerVisual, runClip.c_str(), delta))
        runVelocity = FromXM(delta) * (1.0f / std::max(m_runDuration[m_run], 0.1f));
    m_runStart = cross::RunStart(m_mark, runVelocity, m_timing);
    SetPose(m_striker, m_runStart, m_strikerYaw);
    ScriptApi_Visual_PlayClipLoop(m_strikerVisual, strikerIdleClip.c_str(), true);
    m_strikerStage = 0;

    // Winger behind the ball, turned towards where the cross goes.
    const float wingerYaw = cross::FacingYaw(m_rig, m_crossTarget - m_spot);
    V3 winger = m_spot - (cross::AttackerClipToWorld(m_rig, wingerYaw, V3{}, cross::CrossKickTouch().point,
                                                     Scale(m_winger)));
    winger.y = m_winger->GetPosition().y;
    SetPose(m_winger, winger, wingerYaw);
    ScriptApi_Visual_PlayClipLoop(m_wingerVisual, wingerIdleClip.c_str(), true);
    m_wingerStage = 0;

    m_ballState = BallState::Rest;
    m_ball->SetRotation(m_ballRotation);
    ScriptApi_RigidbodySetAngularVelocity(*m_ball, {0.0f, 0.0f, 0.0f});
    PlaceBall(m_spot);
    m_shot = -1;
}

bool SampleCrossHeaderScript::Bone(VisualComponent* visual, const char* bone, V3& out) const {
    DirectX::XMFLOAT3 pos{}, rot{};
    const std::string name = bonePrefix + bone;
    if (!visual || !ScriptApi_Visual_TryGetBoneWorld(visual, name.c_str(), pos, rot))
        return false;
    out = FromXM(pos);
    return penalty::IsFinite(out);
}

bool SampleCrossHeaderScript::KeeperHands(V3& out) const {
    V3 l, r;
    if (!Bone(m_keeperVisual, "LeftHand", l) || !Bone(m_keeperVisual, "RightHand", r))
        return false;
    const V3 fwd = penalty::KeeperClipToWorld(m_rig, V3{}, V3{0.0f, 0.0f, 1.0f}, 1.0f, 1.0f);
    out = penalty::HeldBall(l, r, penalty::Normalize(V3{fwd.x, 0.0f, fwd.z}, V3{0.0f, 0.0f, -1.0f}), ballRadius);
    return true;
}

V3 SampleCrossHeaderScript::StrikerFacing() const {
    return cross::AttackerClipToWorld(m_rig, m_strikerYaw, V3{}, V3{0.0f, 0.0f, 1.0f}, 1.0f);
}

V3 SampleCrossHeaderScript::StrikerTouchLive() const {
    const bool scissor = m_play == Play::Scissor;
    V3 bone;
    if (!Bone(m_strikerVisual, scissor ? "RightToeBase" : "HeadTop_End", bone))
        return m_crossTarget;
    const float k = Scale(m_striker) / 0.01f; // offsets were measured at Mixamo scale 0.01
    return bone + StrikerFacing() * ((scissor ? kScissorForward : kHeaderForward) * k) +
           V3{0.0f, (scissor ? kScissorUp : kHeaderUp) * k, 0.0f};
}

void SampleCrossHeaderScript::PlaceBall(V3 p) {
    if (!penalty::IsFinite(p))
        return;
    m_ball->SetPosition(ToXM(p));
    m_ball->m_previousPosition = ToXM(p); // no swept path through the net
    ScriptApi_RigidbodySetVelocity(*m_ball, {0.0f, 0.0f, 0.0f});
}

void SampleCrossHeaderScript::UpdateWinger() {
    if (m_wingerStage == 0 && m_time >= m_timing.kickStart) {
        ScriptApi_Visual_CrossFadeClip(m_wingerVisual, crossClip.c_str(), false, clipFade);
        m_wingerClipLength = ScriptApi_Visual_GetClipDuration(m_wingerVisual);
        m_wingerStage = 1;
    } else if (m_wingerStage == 1 && m_time >= m_timing.kickStart + std::max(m_wingerClipLength, 0.3f)) {
        ScriptApi_Visual_CrossFadeClip(m_wingerVisual, wingerIdleClip.c_str(), true, clipFade);
        m_wingerStage = 2;
    }
}

void SampleCrossHeaderScript::UpdateStriker() {
    const V3 p = cross::StrikerAt(m_runStart, m_mark, m_timing, m_time);
    m_striker->SetPosition(ToXM(p));
    m_striker->m_previousPosition = ToXM(p);
    if (m_strikerStage == 0 && m_time >= m_timing.runStart && m_timing.strikerClip > m_timing.runStart) {
        const std::string& run = m_run == 0 ? runRightClip : runLeftClip;
        ScriptApi_Visual_CrossFadeClip(m_strikerVisual, run.c_str(), true, clipFade);
        m_strikerStage = 1;
    }
    if (m_strikerStage <= 1 && m_time >= m_timing.strikerClip) {
        const std::string& clip = m_play == Play::Scissor ? scissorClip : headerClip;
        ScriptApi_Visual_CrossFadeClip(m_strikerVisual, clip.c_str(), false, clipFade);
        m_strikerClipLength = ScriptApi_Visual_GetClipDuration(m_strikerVisual);
        m_strikerStage = 2;
    } else if (m_strikerStage == 2 && m_play != Play::Scissor &&
               m_time >= m_timing.strikerClip + std::max(m_strikerClipLength, 0.5f)) {
        ScriptApi_Visual_CrossFadeClip(m_strikerVisual, strikerIdleClip.c_str(), true, clipFade);
        m_strikerStage = 3; // the overhead kick ends on the grass: he stays down
    }
}

void SampleCrossHeaderScript::UpdateKeeper(float dt) {
    if (!m_keeper)
        return;
    if (m_keeperState == KeeperState::Idle) {
        if (m_keeperStart < 0.0f || m_time < m_keeperStart)
            return;
        const std::string& clip = m_play == Play::Claim ? keeperClaimClip
                                  : m_keeperLeft        ? keeperDiveLeftClip
                                                        : keeperDiveRightClip;
        ScriptApi_Visual_CrossFadeClip(m_keeperVisual, clip.c_str(), false, keeperBlendTime);
        m_keeperLength = ScriptApi_Visual_GetClipDuration(m_keeperVisual);
        m_keeperClock = 0.0f;
        m_keeperState = KeeperState::Moving;
        return;
    }
    if (m_keeperState != KeeperState::Moving)
        return;
    m_keeperClock += dt;
    if (m_keeperClock < m_keeperLength)
        return;
    m_keeperState = KeeperState::After;
    if (m_play == Play::Claim)
        return; // he keeps the ball as the claim clip ends
    // The dive ends away from his line: move the origin under the hips, then stand up
    // (save) or slump (beaten) from there (alignRoot keeps the last pose where it is).
    V3 hips;
    bool moved = false;
    if (Bone(m_keeperVisual, "Hips", hips)) {
        SetPose(m_keeper, V3{hips.x, m_keeperPos.y, hips.z}, m_keeper->GetRotation().y);
        moved = true;
    }
    const bool beaten = cross::PlayScores(m_play);
    const std::string& after = (beaten && !keeperDefeatedClip.empty()) ? keeperDefeatedClip : keeperIdleClip;
    ScriptApi_Visual_CrossFadeClip(m_keeperVisual, after.c_str(), true, keeperBlendTime, moved);
}

// The touch: slow motion, then the ball goes where the play says.
void SampleCrossHeaderScript::Touch() {
    m_touchPos = FromXM(m_ball->GetPosition());
    if (touchSlowMs > 0)
        ScriptApi_Debug_PulseTimeScale(touchSlowScale, static_cast<unsigned>(touchSlowMs));
    switch (m_play) {
    case Play::Claim:
        m_ballState = BallState::Held;
        return;
    case Play::HeaderSave:
        m_ballState = BallState::ToKeeper;
        m_saveVelocity = cross::VelocityFor(m_touchPos, m_aim, m_saveArrival - m_time, gravity);
        return;
    default: {
        m_ballState = BallState::Free;
        const V3 v = penalty::LaunchVelocity(m_touchPos, m_aim, shotSpeed, gravity);
        ScriptApi_RigidbodySetVelocity(*m_ball, ToXM(v));
        ScriptApi_RigidbodySetAngularVelocity(*m_ball, {18.0f, 0.0f, 0.0f});
        return;
    }
    }
}

void SampleCrossHeaderScript::UpdateBall() {
    switch (m_ballState) {
    case BallState::Rest:
        PlaceBall(m_spot);
        if (m_time >= m_timing.crossTime)
            m_ballState = BallState::Cross;
        else
            return;
        [[fallthrough]];
    case BallState::Cross: {
        const float tau = m_time - m_timing.crossTime;
        V3 pos = penalty::Ballistic(m_spot, m_crossVelocity, tau, gravity);
        const float steerFrom = m_timing.arrival - std::max(steerSeconds, 1.0e-3f);
        if (m_time >= steerFrom) {
            V3 live = m_crossTarget;
            if (m_play == Play::Claim)
                KeeperHands(live);
            else
                live = StrikerTouchLive();
            pos = penalty::SteerBall(pos, live, (m_time - steerFrom) / std::max(steerSeconds, 1.0e-3f));
        }
        PlaceBall(pos);
        if (m_time >= m_timing.arrival)
            Touch();
        return;
    }
    case BallState::Held: {
        V3 hands;
        if (KeeperHands(hands))
            PlaceBall(hands);
        else
            PlaceBall(FromXM(m_ball->GetPosition()));
        return;
    }
    case BallState::ToKeeper: {
        const float span = m_saveArrival - m_timing.arrival;
        const float tau = m_time - m_timing.arrival;
        V3 pos = penalty::Ballistic(m_touchPos, m_saveVelocity, tau, gravity);
        const float steer = std::min(std::max(steerSeconds, 1.0e-3f), std::max(span, 1.0e-3f));
        if (m_time >= m_saveArrival - steer) {
            V3 hands = m_aim;
            KeeperHands(hands);
            pos = penalty::SteerBall(pos, hands, (m_time - (m_saveArrival - steer)) / steer);
        }
        PlaceBall(pos);
        if (m_time >= m_saveArrival) {
            m_ballState = BallState::Free;
            if (touchSlowMs > 0)
                ScriptApi_Debug_PulseTimeScale(touchSlowScale, static_cast<unsigned>(touchSlowMs) / 2u);
            const V3 v = penalty::DeflectVelocity(penalty::Outcome::Save, pos, deflectSpeed);
            ScriptApi_RigidbodySetVelocity(*m_ball, ToXM(v));
            ScriptApi_RigidbodySetAngularVelocity(*m_ball, {-12.0f, 8.0f, 4.0f});
        }
        return;
    }
    case BallState::Free:
        if (!m_inGoal && cross::PlayScores(m_play) &&
            penalty::InGoalMouth(FromXM(m_ball->GetPosition()), goalZ, goalMouthHalfWidth, crossbarY)) {
            m_inGoal = true;
            if (touchSlowMs > 0)
                ScriptApi_Debug_PulseTimeScale(touchSlowScale, static_cast<unsigned>(touchSlowMs));
        }
        return;
    }
}

void SampleCrossHeaderScript::UpdateCamera(float dt) {
    const V3 ball = FromXM(m_ball->GetPosition());
    const V3 receiver = m_play == Play::Claim ? m_keeperPos + V3{0.0f, 1.5f, 0.0f} : m_mark + V3{0.0f, 1.5f, 0.0f};
    int shot;
    penalty::Pose pose;
    if (m_time < m_timing.crossTime + 0.3f) {
        shot = 0;
        pose = cross::ShotCross(m_spot, m_crossTarget, m_time / std::max(m_timing.crossTime + 0.3f, 0.1f));
    } else if (m_time < m_timing.arrival - 0.4f) {
        shot = 1;
        pose = cross::ShotFlight(ball, receiver, goalZ);
    } else if (m_time < m_timing.arrival + 0.9f) {
        shot = 2;
        const V3 facing = m_play == Play::Claim
                              ? penalty::KeeperClipToWorld(m_rig, V3{}, V3{0.0f, 0.0f, 1.0f}, 1.0f, 1.0f)
                              : StrikerFacing();
        pose = cross::ShotTouch(m_crossTarget, facing, (m_time - (m_timing.arrival - 0.4f)) / 1.3f);
    } else if (cross::PlayScores(m_play)) {
        shot = 3;
        const float side = m_aim.x >= 0.0f ? 1.0f : -1.0f;
        pose = penalty::ShotNetReverse(m_aim, goalZ, side, (m_time - m_timing.arrival - 0.9f) / afterSeconds);
    } else {
        shot = 4;
        pose = cross::ShotFlight(ball, m_keeperPos + V3{0.0f, 1.0f, 0.0f}, goalZ);
    }
    const bool cut = shot != m_shot || !m_cameraValid;
    m_shot = shot;
    const float k = cut ? 1.0f : 1.0f - std::exp(-dt * std::max(cameraFollow, 0.1f));
    m_eye = penalty::Lerp(m_eye, pose.eye, k);
    m_target = penalty::Lerp(m_target, pose.target, k);
    m_cameraValid = true;
    ScriptApi_CameraSetPosition(ToXM(m_eye));
    ScriptApi_CameraSetTarget(ToXM(m_target));
    ScriptApi_CameraSetUp({0.0f, 1.0f, 0.0f});
}

void SampleCrossHeaderScript::OnUpdate(engine::GameObject&, float dt) {
    if (!(dt > 0.0f))
        return;
    switch (m_phase) {
    case Phase::Resolve:
        if (Resolve())
            m_phase = Phase::Measure;
        return;
    case Phase::Measure: {
        const penalty::Pose pose = cross::ShotCross(m_spot, m_mark, 0.0f); // until the loop is planned
        ScriptApi_CameraSetPosition(ToXM(pose.eye));
        ScriptApi_CameraSetTarget(ToXM(pose.target));
        ScriptApi_CameraSetUp({0.0f, 1.0f, 0.0f});
        Measure();
        return;
    }
    case Phase::Run:
        break;
    }

    m_time += dt;
    if (m_time >= m_timing.arrival + std::max(afterSeconds, 0.5f)) {
        StartLoop();
        m_time = 0.0f;
    }
    UpdateWinger();
    UpdateStriker();
    UpdateKeeper(dt);
    UpdateBall();
    UpdateCamera(dt);
}

bool SampleCrossHeaderScript::Update_IsParallelSafe() const {
    // Moves the players, the ball and the camera.
    return false;
}
