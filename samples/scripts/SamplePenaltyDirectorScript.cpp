// SamplePenaltyDirectorScript.cpp
// Sample script: SamplePenaltyDirectorScript implementation.

#include "SamplePenaltyDirectorScript.h"

#include "engine/scripting/script_dll_register.h"
#include "engine/scripting/script_runtime_api.h"

#include <algorithm>
#include <cmath>

REGISTER_SCRIPT(SamplePenaltyDirectorScript)

using penalty::Pose;
using penalty::V3;

namespace {

V3 FromXM(const DirectX::XMFLOAT3& v) { return {v.x, v.y, v.z}; }
DirectX::XMFLOAT3 ToXM(V3 v) { return {v.x, v.y, v.z}; }

constexpr int kCalibrationFrames = 3;      // let the kick clip be evaluated first
constexpr int kCalibrationGiveUp = 60;     // no hips bone: keep the clip axes as they are
constexpr float kChestHeight = 1.35f;      // idle kicker's chest above its origin (m)
constexpr float kStrikeHold = 0.06f;       // run-up shot lingers on the strike (scaled s;
                                           // x5 in real time while the strike is slowed)
constexpr float kChaseCutDistance = 2.5f;  // cut to the net when the ball is this close

} // namespace

void SamplePenaltyDirectorScript::OnCreate(engine::GameObject&) {
    m_phase = Phase::Resolve;
    m_phaseTime = 0.0f;
    m_clock = 0.0f;
    m_shake = 0.0f;
    m_shot = 0;
    m_fxActive = false;
    m_fxUnavailable = false;
    m_fxLook = {};
    m_fxLastReal = -1.0;
    m_fxStrikeHold = 0.0f;
    m_fxFlashTime = -1.0f;
    m_outcomeIndex = 0;
    m_sideToggle = 0;
    m_wideIndex = 0;
    m_ballState = BallState::Free;
}

void SamplePenaltyDirectorScript::OnDestroy(engine::GameObject&) {
    if (m_fxActive)
        ScriptApi_PostFX_ResetToScene();
    m_fxActive = false;
}

bool SamplePenaltyDirectorScript::Resolve() {
    m_kicker = ScriptApi_FindGameObjectByName(kickerName.c_str());
    m_ball = ScriptApi_FindGameObjectByName(ballName.c_str());
    if (!m_kicker || !m_ball)
        return false;
    m_visual = ScriptApi_FindVisualComponent(*m_kicker);
    if (!m_visual)
        return false;
    m_keeper = keeperName.empty() ? nullptr : ScriptApi_FindGameObjectByName(keeperName.c_str());
    m_keeperVisual = m_keeper ? ScriptApi_FindVisualComponent(*m_keeper) : nullptr;
    if (!m_keeperVisual)
        m_keeper = nullptr; // no keeper: the loop plays without one
    m_spot = FromXM(m_ball->GetPosition());
    m_ballRotation = m_ball->GetRotation();
    m_kickerChest = FromXM(m_kicker->GetPosition()) + V3{0.0f, kChestHeight, 0.0f};
    m_outcomes = penalty::ParseOutcomeList(outcomes);

    const ScriptRuntimeApi* api = ScriptRuntimeApi_GetHost();
    if (api && api->engineGuiSetCameraMode)
        api->engineGuiSetCameraMode(CameraMode::Intro);
    return true;
}

V3 SamplePenaltyDirectorScript::BallPosition() const {
    return m_ball ? FromXM(m_ball->GetPosition()) : m_spot;
}

V3 SamplePenaltyDirectorScript::BallVelocity() const {
    DirectX::XMFLOAT3 v{};
    if (m_ball && ScriptApi_RigidbodyGetVelocity(*m_ball, v))
        return FromXM(v);
    return {};
}

V3 SamplePenaltyDirectorScript::HipsWorld(bool& ok) const {
    DirectX::XMFLOAT3 pos{}, rot{};
    ok = m_visual && ScriptApi_Visual_TryGetBoneWorld(m_visual, hipsBone.c_str(), pos, rot) &&
         penalty::IsFinite(FromXM(pos));
    return FromXM(pos);
}

void SamplePenaltyDirectorScript::FinishCalibration(bool measured, V3 hipsWorld) {
    const V3 origin = FromXM(m_kicker->GetPosition());
    const float yaw = m_kicker->GetRotation().y;
    const float scale = std::max(std::fabs(m_kicker->GetScale().x), 1.0e-6f);
    if (measured) {
        // The hips in the kicker's local space, unscaled (clip units).
        const V3 local = penalty::RotateY(hipsWorld - origin, -yaw) * (1.0f / scale);
        m_rig = penalty::CalibrateRig(local.x, local.z, clipHipsX, clipHipsZ);
    } else {
        m_rig = penalty::RigFrame{};
    }

    const V3 kicker = penalty::KickerOrigin(m_rig, m_spot, V3{clipBallX, clipBallY, clipBallZ}, scale, origin.y);
    m_kicker->SetPosition(ToXM(kicker));
    m_kicker->SetRotation({0.0f, m_rig.yawDeg, 0.0f});
    m_kickerChest = kicker + V3{0.0f, kChestHeight, 0.0f};
    m_hipsStart = kicker + penalty::ClipToWorldOffset(m_rig, V3{clipHipsX, 0.0f, clipHipsZ}, scale);
    m_hipsStart.y = kicker.y + 0.9f;
    // Cameras stand on the side the run-up heads to: the kicking foot's side.
    m_side = (m_spot.x - m_hipsStart.x) >= 0.0f ? 1.0f : -1.0f;
    StartLoop();
}

void SamplePenaltyDirectorScript::StartLoop() {
    ScriptApi_ClothReset(nullptr); // the net hangs still again
    ResetBall();
    ScriptApi_Visual_PlayClipLoop(m_visual, idleClip.c_str(), true);
    ChooseOutcome();
    ResetKeeper();
    m_launched = false;
    m_inGoal = false;
    Enter(Phase::Spot);
}

// This loop's outcome, its aim and when the ball meets the keeper's hands.
void SamplePenaltyDirectorScript::ChooseOutcome() {
    using penalty::Outcome;
    m_outcome = m_outcomes.empty() ? Outcome::Goal
                                   : m_outcomes[static_cast<size_t>(m_outcomeIndex++) % m_outcomes.size()];
    m_ballState = BallState::Free;
    const bool needsKeeper = penalty::OutcomeTouchesKeeper(m_outcome) || m_outcome == Outcome::KeeperMiss;
    if (needsKeeper && !m_keeper)
        m_outcome = Outcome::Goal; // nobody to touch the ball: the original loop
    if (m_outcome == Outcome::Goal) {
        m_aim = penalty::AimPoint(m_shot++, aimHalfWidth, aimLowY, aimHighY, goalZ);
    } else if (m_outcome == Outcome::Wide) {
        m_aim = penalty::WideAim(m_wideIndex++, goalMouthHalfWidth, goalZ);
    } else {
        m_moveLeft = penalty::OutcomeHasSides(m_outcome) ? (m_sideToggle++ % 2) == 0 : true;
        const penalty::KeeperMove move = penalty::KeeperMoveFor(m_outcome, m_moveLeft);
        const V3 keeperPos = {0.0f, m_keeper->GetPosition().y, goalZ - keeperLineOffset};
        const float scale = std::max(std::fabs(m_keeper->GetScale().x), 1.0e-6f);
        m_aim = penalty::KeeperMoveAim(m_rig, keeperPos, move, scale, keeperReachScale, ballRadius);
    }
    m_arrivalTime = contactTime + penalty::FlightTime(m_spot, m_aim, shotSpeed);
}

const std::string& SamplePenaltyDirectorScript::OutcomeClip() const {
    using penalty::Outcome;
    switch (m_outcome) {
    case Outcome::Save: return m_moveLeft ? keeperDiveLeftClip : keeperDiveRightClip;
    case Outcome::Block: return m_moveLeft ? keeperBlockLeftClip : keeperBlockRightClip;
    case Outcome::CatchLow: return keeperCatchLowClip;
    case Outcome::CatchHigh: return keeperCatchHighClip;
    case Outcome::CatchJump: return keeperCatchJumpClip;
    case Outcome::KeeperMiss: return keeperMissClip;
    default: return keeperIdleClip;
    }
}

bool SamplePenaltyDirectorScript::KeeperHands(V3& left, V3& right) const {
    if (!m_keeperVisual)
        return false;
    DirectX::XMFLOAT3 l{}, r{}, rot{};
    if (!ScriptApi_Visual_TryGetBoneWorld(m_keeperVisual, keeperLeftHandBone.c_str(), l, rot) ||
        !ScriptApi_Visual_TryGetBoneWorld(m_keeperVisual, keeperRightHandBone.c_str(), r, rot))
        return false;
    left = FromXM(l);
    right = FromXM(r);
    return penalty::IsFinite(left) && penalty::IsFinite(right);
}

// Catch / save / block: pull the ball onto the hands as they arrive, then hold or deflect.
void SamplePenaltyDirectorScript::UpdateBall() {
    if (!m_launched || !m_keeper || !penalty::OutcomeTouchesKeeper(m_outcome) || m_ballState == BallState::Loose)
        return;
    const auto place = [this](V3 p, bool stopSpin) {
        m_ball->SetPosition(ToXM(p));
        m_ball->m_previousPosition = ToXM(p); // no swept path through the net
        ScriptApi_RigidbodySetVelocity(*m_ball, {0.0f, 0.0f, 0.0f});
        if (stopSpin)
            ScriptApi_RigidbodySetAngularVelocity(*m_ball, {0.0f, 0.0f, 0.0f});
    };
    const V3 forward = penalty::Normalize(
        penalty::KeeperClipToWorld(m_rig, V3{}, V3{0.0f, 0.0f, 1.0f}, 1.0f, 1.0f));
    const V3 flatForward = penalty::Normalize(V3{forward.x, 0.0f, forward.z}, V3{0.0f, 0.0f, -1.0f});
    V3 left, right;
    const bool hands = KeeperHands(left, right);
    const V3 target = hands ? penalty::HeldBall(left, right, flatForward, ballRadius) : m_aim;

    if (m_ballState == BallState::Held) {
        place(target, true);
        return;
    }
    if (m_ballState == BallState::Free) {
        if (m_kickTime < m_arrivalTime - steerSeconds)
            return;
        m_ballState = BallState::Steer;
        m_steerStart = m_kickTime;
        m_steerPos = BallPosition();
        m_steerVel = BallVelocity();
    }
    const float tau = m_kickTime - m_steerStart;
    const float span = std::max(m_arrivalTime - m_steerStart, 1.0e-3f);
    const float u = tau / span;
    const V3 pos = penalty::SteerBall(penalty::Ballistic(m_steerPos, m_steerVel, tau, gravity), target, u);
    place(pos, false);
    if (u < 1.0f)
        return;

    // Touch: a little slow motion and shake, then the ball stays in his hands or flies off.
    if (netSlowMs > 0)
        ScriptApi_Debug_PulseTimeScale(netSlowScale, static_cast<unsigned>(netSlowMs) / 2u);
    m_shake = std::max(m_shake, shakeAmount * 0.7f);
    if (penalty::OutcomeIsCatch(m_outcome)) {
        m_ballState = BallState::Held;
        place(target, true);
        return;
    }
    m_ballState = BallState::Loose;
    const V3 v = penalty::DeflectVelocity(m_outcome, pos, deflectSpeed);
    ScriptApi_RigidbodySetVelocity(*m_ball, ToXM(v));
    ScriptApi_RigidbodySetAngularVelocity(*m_ball, {-12.0f, m_side * 10.0f, 4.0f});
}

// Ball back on the spot, as authored: no velocity, no spin (the strike's spin is physical:
// the Rigidbody integrates it and contacts change it, so it lasts until zeroed here).
void SamplePenaltyDirectorScript::ResetBall() {
    m_ball->SetPosition(ToXM(m_spot));
    m_ball->m_previousPosition = ToXM(m_spot); // no swept path through the goal
    m_ball->SetRotation(m_ballRotation);
    ScriptApi_RigidbodySetVelocity(*m_ball, {0.0f, 0.0f, 0.0f});
    ScriptApi_RigidbodySetAngularVelocity(*m_ball, {0.0f, 0.0f, 0.0f});
}

// Keeper back on his line facing the kicker, idle; picks this shot's dive and its time.
void SamplePenaltyDirectorScript::ResetKeeper() {
    m_keeperDived = false;
    m_keeperDiving = false;
    if (!m_keeper)
        return;
    const V3 pos = {0.0f, m_keeper->GetPosition().y, goalZ - keeperLineOffset};
    m_keeper->SetPosition(ToXM(pos));
    m_keeper->m_previousPosition = ToXM(pos);
    m_keeper->SetRotation({0.0f, penalty::KeeperYaw(m_rig), 0.0f});
    ScriptApi_Visual_PlayClipLoop(m_keeperVisual, keeperIdleClip.c_str(), true);
    const bool move = m_outcome != penalty::Outcome::Goal && m_outcome != penalty::Outcome::Wide;
    const float reach = move ? penalty::KeeperMoveFor(m_outcome, m_moveLeft).contactTime : keeperReachTime;
    m_keeperDiveTime = penalty::KeeperDiveTime(contactTime, m_spot, m_aim, shotSpeed, reach);
}

void SamplePenaltyDirectorScript::UpdateKeeper(float dt) {
    if (!m_keeper)
        return;
    if (!m_keeperDived) {
        if (m_kickTime < m_keeperDiveTime)
            return;
        m_keeperDived = true;
        const bool move = m_outcome != penalty::Outcome::Goal && m_outcome != penalty::Outcome::Wide;
        const bool left = penalty::KeeperDivesLeft(m_rig, penalty::KeeperDiveSide(m_aim, keeperBeatenAboveY));
        const std::string& clip = move ? OutcomeClip() : (left ? keeperDiveLeftClip : keeperDiveRightClip);
        ScriptApi_Visual_CrossFadeClip(m_keeperVisual, clip.c_str(), false, keeperBlendTime);
        m_keeperDiving = true;
        m_keeperDiveClock = 0.0f;
        m_keeperDiveLength = ScriptApi_Visual_GetClipDuration(m_keeperVisual);
        return;
    }
    if (!m_keeperDiving)
        return;
    m_keeperDiveClock += dt;
    if (m_keeperDiveClock < m_keeperDiveLength)
        return;
    // The dive ends with him standing, facing the kicker, away from his line. The
    // defeated (and idle) clip starts with the hips over the object's origin: move the
    // origin under the hips so it plays from there instead of snapping back to the line.
    m_keeperDiving = false;
    if (penalty::OutcomeIsCatch(m_outcome))
        return; // he keeps the ball, standing as the catch clip ends, until the next loop
    DirectX::XMFLOAT3 hips{}, hipsRot{};
    bool moved = false;
    if (ScriptApi_Visual_TryGetBoneWorld(m_keeperVisual, keeperHipsBone.c_str(), hips, hipsRot) &&
        penalty::IsFinite(FromXM(hips))) {
        const DirectX::XMFLOAT3 pos = {hips.x, m_keeper->GetPosition().y, hips.z};
        m_keeper->SetPosition(pos);
        m_keeper->m_previousPosition = pos;
        moved = true;
    }
    // alignRoot: the dive's last pose fades out where it stands, not shifted with the origin.
    // A save or block is not a defeat: back to his idle loop.
    const bool beaten = !penalty::OutcomeTouchesKeeper(m_outcome);
    const std::string& after = (!beaten || keeperDefeatedClip.empty()) ? keeperIdleClip : keeperDefeatedClip;
    ScriptApi_Visual_CrossFadeClip(m_keeperVisual, after.c_str(), true, keeperBlendTime, moved);
}

void SamplePenaltyDirectorScript::Enter(Phase phase) {
    m_phase = phase;
    m_phaseTime = 0.0f;
    if (phase == Phase::RunUp) {
        ScriptApi_Visual_PlayClipLoop(m_visual, kickClip.c_str(), false);
        ResetBall(); // every kick starts from a still ball, whatever happened since the loop began
        m_kickTime = 0.0f;
        m_hipsSmooth = m_hipsStart;
    }
}

void SamplePenaltyDirectorScript::Launch() {
    const V3 from = BallPosition();
    const V3 v = penalty::LaunchVelocity(from, m_aim, shotSpeed, gravity);
    ScriptApi_RigidbodySetVelocity(*m_ball, ToXM(v));
    // Topspin plus a little curl towards the far post (looks alive; physics may ignore it).
    ScriptApi_RigidbodySetAngularVelocity(*m_ball, {25.0f, -m_side * 8.0f, 0.0f});
    if (strikeSlowMs > 0)
        ScriptApi_Debug_PulseTimeScale(strikeSlowScale, static_cast<unsigned>(strikeSlowMs));
    m_shake = std::max(m_shake, shakeAmount * 0.5f);
    m_launched = true;
    m_fxStrikeHold = std::max(0.25f, static_cast<float>(strikeSlowMs) / 1000.0f);
}

void SamplePenaltyDirectorScript::ApplyCamera(const Pose& pose, float dt) {
    m_shake *= std::exp(-dt * 4.0f);
    const V3 shake = penalty::Shake(m_clock, m_shake);
    ScriptApi_CameraSetPosition(ToXM(pose.eye + shake));
    ScriptApi_CameraSetTarget(ToXM(pose.target + shake * 0.5f));
    ScriptApi_CameraSetUp({0.0f, 1.0f, 0.0f});
}

void SamplePenaltyDirectorScript::UpdateFx() {
    if (!cameraFx || m_fxUnavailable) {
        if (m_fxActive) { // switched off at run time: back to the scene look
            ScriptApi_PostFX_ResetToScene();
            m_fxActive = false;
        }
        return;
    }
    if (!m_fxActive) {
        if (!ScriptApi_PostFX_GetScene(m_fxScene)) {
            m_fxUnavailable = true; // host older than v56: no camera look
            return;
        }
        m_fxActive = true;
        m_fxLook = {};
    }

    // Real time, so the look eases at the same speed during slow motion.
    const double now = ScriptApi_GetRealTimeSeconds();
    float realDt = m_fxLastReal < 0.0 ? 0.0f : static_cast<float>(now - m_fxLastReal);
    m_fxLastReal = now;
    if (!(realDt >= 0.0f) || realDt > 0.1f)
        realDt = 0.1f;

    using penalty_fx::Beat;
    Beat beat = Beat::Neutral;
    switch (m_phase) {
    case Phase::Spot: beat = Beat::Spot; break;
    case Phase::Kicker: beat = Beat::Kicker; break;
    case Phase::RunUp: beat = Beat::RunUp; break;
    case Phase::Chase: beat = Beat::Chase; break;
    case Phase::Net: beat = Beat::Net; break;
    default: break;
    }
    if (m_fxStrikeHold > 0.0f) {
        m_fxStrikeHold -= realDt;
        if (m_phase == Phase::RunUp || m_phase == Phase::Chase)
            beat = Beat::Strike;
    }
    const float rate = beat == Beat::Strike ? 12.0f : 3.0f;
    m_fxLook = penalty_fx::Approach(m_fxLook, penalty_fx::TargetLook(beat), rate, realDt);

    float flash = 0.0f;
    if (m_fxFlashTime >= 0.0f) {
        flash = penalty_fx::FlashEnvelope(m_fxFlashTime, goalFlashSeconds);
        m_fxFlashTime += realDt;
        if (flash <= 0.0f)
            m_fxFlashTime = -1.0f;
    }
    const penalty_fx::Look look = penalty_fx::Add(m_fxLook, penalty_fx::GoalFlash(), flash);
    ScriptApi_PostFX_Set(penalty_fx::Compose(m_fxScene, look, cameraFxStrength));
}

void SamplePenaltyDirectorScript::OnUpdate(engine::GameObject&, float dt) {
    if (!(dt > 0.0f))
        return;
    m_clock += dt;
    m_phaseTime += dt;
    UpdateFx();

    switch (m_phase) {
    case Phase::Resolve:
        if (Resolve()) {
            // First pose before the Intro camera blends in from the scene camera.
            ApplyCamera(penalty::ShotKicker(m_spot, m_kickerChest, m_side, 0.0f), dt);
            ScriptApi_Visual_PlayClipLoop(m_visual, kickClip.c_str(), false);
            m_calibrationFrames = 0;
            Enter(Phase::Calibrate);
        }
        return;

    case Phase::Calibrate: {
        ApplyCamera(penalty::ShotKicker(m_spot, m_kickerChest, m_side, 0.0f), dt);
        ++m_calibrationFrames;
        if (m_calibrationFrames < kCalibrationFrames)
            return;
        bool ok = false;
        const V3 hips = HipsWorld(ok);
        if (ok || m_calibrationFrames >= kCalibrationGiveUp)
            FinishCalibration(ok, hips);
        return;
    }

    case Phase::Spot:
        ApplyCamera(penalty::ShotBallOnSpot(m_spot, m_side, m_phaseTime / spotDuration), dt);
        if (m_phaseTime >= spotDuration)
            Enter(Phase::Kicker);
        return;

    case Phase::Kicker:
        ApplyCamera(penalty::ShotKicker(m_spot, m_kickerChest, m_side, m_phaseTime / kickerDuration), dt);
        if (m_phaseTime >= kickerDuration)
            Enter(Phase::RunUp);
        return;

    case Phase::RunUp: {
        m_kickTime += dt;
        UpdateKeeper(dt);
        bool ok = false;
        const V3 hips = HipsWorld(ok);
        if (ok)
            m_hipsSmooth = penalty::Lerp(m_hipsSmooth, hips, 1.0f - std::exp(-dt * 12.0f));
        ApplyCamera(penalty::ShotRunUp(m_hipsSmooth, m_spot, m_side), dt);
        if (!m_launched && m_kickTime >= contactTime)
            Launch();
        UpdateBall();
        if (m_launched && m_kickTime >= contactTime + kStrikeHold)
            Enter(Phase::Chase);
        return;
    }

    case Phase::Chase: {
        m_kickTime += dt;
        UpdateKeeper(dt); // a late dive (small keeperReachTime) starts after the strike
        UpdateBall();
        const V3 ball = BallPosition();
        ApplyCamera(penalty::ShotBallChase(ball, BallVelocity(), m_side), dt);
        if (ball.z > goalZ - kChaseCutDistance || m_phaseTime >= chaseMaxDuration)
            Enter(Phase::Net);
        return;
    }

    case Phase::Net:
        m_kickTime += dt;
        UpdateKeeper(dt);
        UpdateBall();
        ApplyCamera(penalty::ShotNetReverse(m_aim, goalZ, m_side, m_phaseTime / netDuration), dt);
        if (!m_inGoal && penalty::OutcomeScores(m_outcome) &&
            penalty::InGoalMouth(BallPosition(), goalZ, goalMouthHalfWidth, crossbarY)) {
            m_inGoal = true;
            if (netSlowMs > 0)
                ScriptApi_Debug_PulseTimeScale(netSlowScale, static_cast<unsigned>(netSlowMs));
            m_shake = std::max(m_shake, shakeAmount);
            if (cameraFx && m_fxActive) {
                m_fxFlashTime = 0.0f;
                ScriptApi_PostFX_Burst(goalFlashRgbShift, goalFlashSeconds);
            }
        }
        if (m_phaseTime >= netDuration)
            Enter(Phase::Wide);
        return;

    case Phase::Wide:
        UpdateKeeper(dt); // the dive ends here: back to idle
        UpdateBall();     // a caught ball stays in his hands
        ApplyCamera(penalty::ShotWide(m_spot, goalZ, m_side, m_phaseTime / wideDuration), dt);
        if (m_phaseTime >= wideDuration)
            StartLoop();
        return;
    }
}

bool SamplePenaltyDirectorScript::Update_IsParallelSafe() const {
    // Moves the kicker, the keeper, the ball and the camera, and resets the scene's cloths.
    return false;
}
