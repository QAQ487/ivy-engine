// cloth_sim_test.cpp
// Linux-runnable unit tests for engine/cloth/cloth_sim.{h,cpp} and
// engine/cloth/cloth_goal_net.{h,cpp} (ADR 0012).
//
// Build from the repo root:
//   g++ -std=c++20 -O2 -Wall -Wextra -I. -o /tmp/cloth_sim_test tests/cloth_sim_test.cpp engine/cloth/cloth_sim.cpp engine/cloth/cloth_goal_net.cpp
//   /tmp/cloth_sim_test

#include "engine/cloth/cloth_goal_net.h"
#include "engine/cloth/cloth_sim.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <utility>

using namespace cloth;

static int g_failed = 0;

static void Expect(bool cond, const char* msg) {
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failed;
    }
}

static bool Near(float a, float b, float eps) { return std::fabs(a - b) <= eps; }
static bool NearVec(Vec3 a, Vec3 b, float eps) {
    return Near(a.x, b.x, eps) && Near(a.y, b.y, eps) && Near(a.z, b.z, eps);
}

static constexpr float kDt = 1.0f / 60.0f;

// Free rectangular sheet in the XY plane (rows along -Y), optionally pinned on the top row.
static Cloth MakeSheet(int cols, int rows, float spacing, float particleMass, bool pinTop) {
    Cloth c;
    for (int r = 0; r < rows; ++r) {
        for (int col = 0; col < cols; ++col) {
            c.rest.push_back({col * spacing, -r * spacing, 0.0f});
            c.mass.push_back(particleMass);
            c.invMass.push_back(pinTop && r == 0 ? 0.0f : 1.0f / particleMass);
            c.vertexParticle.push_back(static_cast<uint32_t>(c.rest.size() - 1));
            c.u.push_back(static_cast<float>(col));
            c.v.push_back(static_cast<float>(r));
        }
    }
    auto id = [&](int r, int col) { return static_cast<uint32_t>(r * cols + col); };
    for (int r = 0; r < rows; ++r) {
        for (int col = 0; col < cols; ++col) {
            if (col + 1 < cols) c.springs.push_back({id(r, col), id(r, col + 1), 0.0f, SpringKind::Structural});
            if (r + 1 < rows) c.springs.push_back({id(r, col), id(r + 1, col), 0.0f, SpringKind::Structural});
            if (r + 1 < rows && col + 1 < cols) {
                c.springs.push_back({id(r, col), id(r + 1, col + 1), 0.0f, SpringKind::Shear});
                c.springs.push_back({id(r, col + 1), id(r + 1, col), 0.0f, SpringKind::Shear});
                for (uint32_t i : {id(r, col), id(r + 1, col), id(r + 1, col + 1),
                                   id(r, col), id(r + 1, col + 1), id(r, col + 1)}) {
                    c.indices.push_back(i);
                }
            }
            if (col + 2 < cols) c.springs.push_back({id(r, col), id(r, col + 2), 0.0f, SpringKind::Bend});
            if (r + 2 < rows) c.springs.push_back({id(r, col), id(r + 2, col), 0.0f, SpringKind::Bend});
        }
    }
    Expect(Finalize(c), "sheet finalizes");
    return c;
}

static bool AllFinite(const Cloth& c) {
    for (const Vec3& x : c.position) {
        if (!IsFinite(x)) return false;
    }
    return true;
}

static float MaxStretchRatio(const Cloth& c, SpringKind kind) {
    float worst = 0.0f;
    for (const Spring& s : c.springs) {
        if (s.kind != kind) continue;
        worst = std::max(worst, Length(c.position[s.a] - c.position[s.b]) / s.restLength);
    }
    return worst;
}

static void TestSanitize() {
    Params p;
    p.stiffness = NAN;
    p.substeps = 1000;
    p.maxStretch = 0.5f;
    p.stretchIterations = -3;
    p.groundFriction = 7.0f;
    p.wind = {NAN, 0.0f, 0.0f};
    const Params s = SanitizeParams(p);
    Expect(s.stiffness == Params{}.stiffness, "NaN stiffness -> default");
    Expect(s.substeps == kMaxSubsteps, "substeps clamped high");
    Expect(s.maxStretch == 1.0f, "maxStretch below 1 clamped to 1");
    Expect(s.stretchIterations == 0, "iterations clamped low");
    Expect(s.groundFriction == 1.0f, "ground friction clamped");
    Expect(s.wind.x == 0.0f, "NaN wind -> default");
    p = Params{};
    p.maxStretch = -1.0f;
    Expect(SanitizeParams(p).maxStretch == 0.0f, "negative maxStretch disables the limit");
}

static void TestFinalizeRejectsBadData() {
    Cloth c = MakeSheet(3, 3, 0.1f, 0.01f, false);
    Cloth bad = c;
    bad.indices.push_back(999);
    bad.indices.push_back(0);
    bad.indices.push_back(1);
    Expect(!Finalize(bad), "index out of range rejected");
    bad = c;
    bad.mass[0] = 0.0f;
    Expect(!Finalize(bad), "zero mass rejected");
    bad = c;
    bad.rest[1].x = NAN;
    Expect(!Finalize(bad), "non-finite rest rejected");
    bad = c;
    bad.u.pop_back();
    Expect(!Finalize(bad), "uv size mismatch rejected");

    Cloth pinned = MakeSheet(3, 2, 0.1f, 0.01f, true);
    for (const Spring& s : pinned.springs) {
        Expect(!(pinned.invMass[s.a] == 0.0f && pinned.invMass[s.b] == 0.0f),
               "springs between two pinned particles dropped");
        Expect(s.restLength > 0.0f, "rest length filled");
    }
}

static void TestPinnedStayAndHangSettles() {
    Cloth c = MakeSheet(8, 8, 0.1f, 0.005f, true);
    Params p;
    p.groundEnabled = false;
    const std::vector<Vec3> top(c.position.begin(), c.position.begin() + 8);
    for (int i = 0; i < 600; ++i) Step(c, p, kDt, nullptr, 0);
    for (int i = 0; i < 8; ++i) Expect(NearVec(c.position[i], top[i], 1e-6f), "pinned particle does not move");
    Expect(AllFinite(c), "hanging sheet stays finite");
    float maxSpeed = 0.0f;
    for (size_t i = 0; i < c.ParticleCount(); ++i) maxSpeed = std::max(maxSpeed, Length(ParticleVelocity(c, i)));
    Expect(maxSpeed < 0.05f, "hanging sheet comes to rest (10 s)");
    Expect(MaxStretchRatio(c, SpringKind::Structural) <= p.maxStretch + 1e-3f, "stretch limit holds under gravity");
    Expect(c.position[63].y < -0.7f + 1e-3f, "sheet hangs down under gravity");
}

static void TestStretchLimit() {
    Cloth c = MakeSheet(10, 10, 0.1f, 0.01f, true);
    Params p;
    p.groundEnabled = false;
    p.stiffness = 1.0f; // very soft: only the Provot limit holds the sheet
    p.shearStiffness = 1.0f;
    p.bendStiffness = 0.0f;
    p.maxStretch = 1.05f;
    p.stretchIterations = 8;
    for (int i = 0; i < 300; ++i) Step(c, p, kDt, nullptr, 0);
    Expect(MaxStretchRatio(c, SpringKind::Structural) <= 1.10f, "soft sheet is held near maxStretch");

    p.maxStretch = 0.0f; // disabled -> it sags far more
    Cloth free = MakeSheet(10, 10, 0.1f, 0.01f, true);
    for (int i = 0; i < 300; ++i) Step(free, p, kDt, nullptr, 0);
    Expect(MaxStretchRatio(free, SpringKind::Structural) > 1.5f, "without the limit a soft sheet stretches");
}

static void TestStabilityClamp() {
    Cloth c = MakeSheet(6, 6, 0.05f, 0.001f, true);
    const float h = kDt / 6.0f;
    const Spring& s = c.springs.front();
    const float k = EffectiveStiffness(c, s, 1.0e6f, h);
    Expect(k < 1.0e6f, "huge stiffness is clamped");
    Expect(EffectiveStiffness(c, s, 1.0f, h) == 1.0f, "small stiffness is kept");
    Expect(EffectiveDamping(c, s, 1.0e6f, h) < 1.0e6f, "huge damping is clamped");

    Params p;
    p.groundEnabled = false;
    p.stiffness = p.shearStiffness = p.bendStiffness = 1.0e6f;
    p.damping = 1.0e4f;
    p.substeps = 1;
    for (int i = 0; i < 600; ++i) {
        const StepStats st = Step(c, p, kDt, nullptr, 0);
        Expect(!st.recovered, "extreme parameters never need NaN recovery");
    }
    Expect(AllFinite(c), "extreme parameters stay finite");
}

static void TestHugeDtClamped() {
    Cloth c = MakeSheet(5, 5, 0.1f, 0.01f, true);
    Params p;
    p.groundEnabled = false;
    const StepStats st = Step(c, p, 10.0f, nullptr, 0);
    Expect(st.substeps == p.substeps, "huge dt still steps");
    Expect(AllFinite(c), "huge dt stays finite");
    Expect(c.position[24].y > -1.0f, "huge dt is clamped to kMaxFrameDt");
    Expect(Step(c, p, NAN, nullptr, 0).substeps == 0, "NaN dt is ignored");
    Expect(Step(c, p, -1.0f, nullptr, 0).substeps == 0, "negative dt is ignored");
}

static void TestGround() {
    Cloth c = MakeSheet(6, 6, 0.1f, 0.01f, false);
    // Lay the sheet flat 0.5 m above the ground.
    for (size_t i = 0; i < c.ParticleCount(); ++i) {
        const Vec3 r = c.rest[i];
        c.position[i] = c.previous[i] = c.pinTarget[i] = {r.x, 0.5f, -r.y};
        c.rest[i] = c.position[i];
    }
    Params p;
    p.groundY = 0.0f;
    int contacts = 0;
    for (int i = 0; i < 120; ++i) contacts += Step(c, p, kDt, nullptr, 0).groundContacts;
    Expect(contacts > 0, "sheet reaches the ground");
    for (const Vec3& x : c.position) Expect(x.y >= p.groundY + p.collisionMargin - 1e-5f, "no particle below the ground");
}

static void TestSphereMomentumConserved() {
    // Free sheet, no gravity / drag / ground: the only external force is none, so the
    // momentum of sheet + ball must stay what the ball brought in.
    Cloth c = MakeSheet(12, 12, 0.08f, 0.004f, false);
    Params p;
    p.gravity = {};
    p.airDrag = 0.0f;
    p.groundEnabled = false;
    p.sphereFriction = 0.3f;
    Sphere ball;
    ball.radius = 0.11f;
    ball.invMass = 1.0f / 0.43f;
    ball.center = {0.44f, -0.44f, -0.5f};
    ball.velocity = {0.0f, 0.0f, 20.0f};
    const Vec3 before = ball.velocity * (1.0f / ball.invMass);

    // The impact (the ball slowing down): momentum is exchanged exactly.
    int contacts = 0;
    for (int i = 0; i < 4; ++i) contacts += Step(c, p, kDt, &ball, 1).sphereContacts;
    Expect(contacts > 0, "ball hits the sheet");
    const Vec3 after = ClothMomentum(c) + ball.velocity * (1.0f / ball.invMass);
    Expect(NearVec(before, after, 1e-3f * Length(before)), "ball + cloth momentum conserved");
    // Afterwards the free sheet wraps the ball; contacts never speed it up (push cap).
    for (int i = 0; i < 26; ++i) {
        const float speed = Length(ball.velocity);
        Step(c, p, kDt, &ball, 1);
        Expect(Length(ball.velocity) <= std::max(speed, kSpherePushSpeed) + 1e-3f, "contacts never speed the ball up");
    }
    Expect(ball.velocity.z < 20.0f, "the sheet slows the ball");
    Expect(ClothMomentum(c).z > 0.0f, "the ball pushes the sheet forward");
    // No external forces and dissipative contacts: kinetic energy cannot grow.
    float energy = 0.5f * Dot(ball.velocity, ball.velocity) / ball.invMass;
    for (size_t i = 0; i < c.ParticleCount(); ++i) {
        const Vec3 v = ParticleVelocity(c, i);
        energy += 0.5f * c.mass[i] * Dot(v, v);
    }
    Expect(energy <= 0.5f * 20.0f * 20.0f * 0.43f * 1.001f, "kinetic energy does not grow");
}

static void TestSphereKeepsParticlesOutside() {
    Cloth c = MakeSheet(10, 10, 0.06f, 0.003f, true);
    Params p;
    p.groundEnabled = false;
    Sphere ball;
    ball.invMass = 0.0f; // kinematic: pushed through at constant speed
    ball.radius = 0.1f;
    ball.center = {0.27f, -0.3f, -0.4f};
    ball.velocity = {0.0f, 0.0f, 3.0f};
    for (int i = 0; i < 12; ++i) Step(c, p, kDt, &ball, 1);
    Expect(NearVec(ball.velocity, {0.0f, 0.0f, 3.0f}, 1e-6f), "kinematic sphere keeps its velocity");
    for (size_t i = 0; i < c.ParticleCount(); ++i) {
        if (c.invMass[i] == 0.0f) continue;
        Expect(Length(c.position[i] - ball.center) >= ball.radius + p.collisionMargin - 1e-4f,
               "particles stay outside the sphere");
    }
}

static void TestDeterministic() {
    Params p;
    Sphere b1, b2;
    b1.center = b2.center = {0.3f, -0.3f, -0.3f};
    b1.velocity = b2.velocity = {0.0f, 1.0f, 15.0f};
    Cloth a = MakeSheet(8, 8, 0.08f, 0.004f, true);
    Cloth b = MakeSheet(8, 8, 0.08f, 0.004f, true);
    for (int i = 0; i < 60; ++i) {
        Step(a, p, kDt, &b1, 1);
        Step(b, p, kDt, &b2, 1);
    }
    bool same = true;
    for (size_t i = 0; i < a.ParticleCount(); ++i) {
        same = same && a.position[i].x == b.position[i].x && a.position[i].y == b.position[i].y &&
               a.position[i].z == b.position[i].z;
    }
    Expect(same, "same input gives bit-identical output");
}

static void TestVariableDtKeepsVelocity() {
    Cloth c = MakeSheet(2, 1, 0.1f, 0.01f, false);
    Params p;
    p.gravity = {};
    p.airDrag = 0.0f;
    p.groundEnabled = false;
    // Give both particles 1 m/s along X.
    const float h = kDt / p.substeps;
    for (size_t i = 0; i < c.ParticleCount(); ++i) c.previous[i] = c.position[i] - Vec3{h, 0.0f, 0.0f};
    c.lastSubstep = h;
    Step(c, p, kDt * 0.5f, nullptr, 0);
    Expect(NearVec(ParticleVelocity(c, 0), {1.0f, 0.0f, 0.0f}, 1e-3f), "velocity kept when dt changes");
}

static void TestPlacementAndReset() {
    Cloth c = MakeSheet(4, 4, 0.1f, 0.01f, true);
    Placement pl;
    pl.origin = {10.0f, 2.0f, -3.0f};
    pl.yawRadians = 3.14159265f * 0.5f;
    // Left-handed yaw: +X turns to -Z.
    Expect(NearVec(PlacePoint(pl, {1.0f, 0.0f, 0.0f}), {10.0f, 2.0f, -4.0f}, 1e-5f), "yaw matches XMMatrixRotationY");
    ApplyPlacement(c, pl, true);
    Params p;
    p.groundEnabled = false;
    for (int i = 0; i < 30; ++i) Step(c, p, kDt, nullptr, 0);
    Expect(NearVec(c.position[1], PlacePoint(pl, c.rest[1]), 1e-5f), "pinned particle follows the placement");
    ResetToPlacement(c, pl);
    for (size_t i = 0; i < c.ParticleCount(); ++i) {
        Expect(NearVec(c.position[i], PlacePoint(pl, c.rest[i]), 1e-5f), "reset returns to the placed rest shape");
        Expect(NearVec(ParticleVelocity(c, i), {}, 1e-5f), "reset clears velocity");
    }
}

static void TestNormalsAndBounds() {
    Cloth c = MakeSheet(3, 3, 1.0f, 0.1f, false);
    std::vector<Vec3> n;
    ComputeNormals(c, n);
    Expect(n.size() == c.ParticleCount(), "one normal per particle");
    for (const Vec3& v : n) Expect(Near(Length(v), 1.0f, 1e-4f) && Near(std::fabs(v.z), 1.0f, 1e-4f), "flat sheet normals face Z");
    const Bounds b = ComputeBounds(c);
    Expect(b.valid && NearVec(b.min, {0.0f, -2.0f, 0.0f}, 1e-6f) && NearVec(b.max, {2.0f, 0.0f, 0.0f}, 1e-6f), "bounds");
}

// ---- goal net ----

static void TestGoalNetSanitize() {
    GoalNetDesc d;
    d.width = NAN;
    d.depthBottom = -1.0f;
    d.cellSize = 0.0f;
    const GoalNetDesc s = SanitizeGoalNetDesc(d);
    Expect(s.width == GoalNetDesc{}.width, "NaN width -> default");
    Expect(s.depthBottom == 0.1f, "depthBottom clamped");
    Expect(s.cellSize >= 0.03f, "cellSize clamped");

    GoalNetDesc huge;
    huge.width = 30.0f;
    huge.height = 10.0f;
    huge.depthBottom = 10.0f;
    huge.cellSize = 0.03f;
    Cloth c;
    Expect(BuildGoalNet(huge, c), "huge net builds");
    Expect(c.ParticleCount() <= static_cast<size_t>(kMaxGoalNetParticles), "particle cap respected");
}

static void TestGoalNetShape() {
    GoalNetDesc d; // FIFA goal, 0.12 m cells
    Cloth c;
    Expect(BuildGoalNet(d, c), "default net builds");
    Expect(c.ParticleCount() > 1500 && c.ParticleCount() < 6000, "default net particle count in budget");
    Expect(!c.indices.empty() && c.indices.size() % 3 == 0, "net has triangles");

    float totalMass = 0.0f;
    for (float m : c.mass) totalMass += m;
    Expect(Near(totalMass, d.mass, d.mass * 0.05f), "particle masses add up to the net mass");

    const float halfW = d.width * 0.5f;
    bool inside = true, crossbarPinned = true, postsPinned = true, groundBackPinned = true;
    int free = 0;
    for (size_t i = 0; i < c.ParticleCount(); ++i) {
        const Vec3 x = c.rest[i];
        inside = inside && x.x >= -halfW - 1e-4f && x.x <= halfW + 1e-4f && x.y >= -1e-4f &&
                 x.y <= d.height + 1e-4f && x.z >= -1e-4f && x.z <= d.depthBottom + 1e-4f;
        const bool pinned = c.invMass[i] == 0.0f;
        if (!pinned) ++free;
        if (Near(x.z, 0.0f, 1e-4f) && Near(x.y, d.height, 1e-4f)) crossbarPinned = crossbarPinned && pinned;
        if (Near(std::fabs(x.x), halfW, 1e-4f) && Near(x.z, 0.0f, 1e-4f)) postsPinned = postsPinned && pinned;
        if (Near(x.y, 0.0f, 1e-4f)) groundBackPinned = groundBackPinned && pinned;
    }
    Expect(inside, "net stays inside the goal box");
    Expect(crossbarPinned, "crossbar row pinned");
    Expect(postsPinned, "post edges pinned");
    Expect(groundBackPinned, "ground edges pinned");
    Expect(free > static_cast<int>(c.ParticleCount()) / 2, "most of the net is free");

    // Shared particles: no two particles at the same rest position (panels share edges).
    std::set<std::pair<long, std::pair<long, long>>> seen;
    bool unique = true;
    for (const Vec3& x : c.rest) {
        auto key = std::make_pair(std::lround(x.x * 1e4), std::make_pair(std::lround(x.y * 1e4), std::lround(x.z * 1e4)));
        unique = unique && seen.insert(key).second;
    }
    Expect(unique, "panels share edge particles (no duplicates)");

    // Every render vertex of a side panel uses metres in Z / Y as texture coordinates.
    bool uvOk = true;
    for (size_t vtx = 0; vtx < c.vertexParticle.size(); ++vtx) {
        uvOk = uvOk && std::isfinite(c.u[vtx]) && std::isfinite(c.v[vtx]);
    }
    Expect(uvOk, "texture coordinates finite");
    Expect(c.vertexParticle.size() > c.ParticleCount(), "panel seams get their own render vertices");

    // Triangles face away from the inside of the goal.
    const Vec3 in{0.0f, 0.5f * d.height, 0.25f * (d.depthTop + d.depthBottom)};
    bool outward = true;
    for (size_t t = 0; t < c.indices.size(); t += 3) {
        const Vec3 a = c.rest[c.vertexParticle[c.indices[t]]];
        const Vec3 b = c.rest[c.vertexParticle[c.indices[t + 1]]];
        const Vec3 cc = c.rest[c.vertexParticle[c.indices[t + 2]]];
        const Vec3 centre = (a + b + cc) * (1.0f / 3.0f);
        outward = outward && Dot(Cross(b - a, cc - a), centre - in) >= 0.0f;
    }
    Expect(outward, "triangles wind outward");
}

static void TestGoalNetSettlesAndCatchesBall() {
    GoalNetDesc d;
    Cloth c;
    Expect(BuildGoalNet(d, c), "net builds");
    Placement pl;
    pl.origin = {0.0f, 0.0f, 20.0f};
    ApplyPlacement(c, pl, true);
    Params p;
    p.groundY = 0.0f;
    for (int i = 0; i < 180; ++i) Step(c, p, kDt, nullptr, 0);
    Expect(AllFinite(c), "net settles finite");
    float maxSag = 0.0f;
    for (size_t i = 0; i < c.ParticleCount(); ++i) {
        maxSag = std::max(maxSag, PlacePoint(pl, c.rest[i]).y - c.position[i].y);
    }
    Expect(maxSag < 0.6f, "net sags but keeps its shape");

    // A 25 m/s shot into the top corner area.
    Sphere ball;
    ball.center = {2.5f, 1.6f, 18.0f};
    ball.velocity = {0.0f, 0.0f, 25.0f};
    float minZSpeed = 25.0f;
    float maxZ = 0.0f;
    for (int i = 0; i < 120; ++i) {
        Step(c, p, kDt, &ball, 1);
        minZSpeed = std::min(minZSpeed, ball.velocity.z);
        maxZ = std::max(maxZ, ball.center.z);
    }
    Expect(AllFinite(c), "net stays finite after the shot");
    Expect(minZSpeed < 5.0f, "the net stops the ball");
    Expect(maxZ < pl.origin.z + d.depthBottom + 1.5f, "the ball does not tunnel through the net");
    Expect(MaxStretchRatio(c, SpringKind::Structural) <= p.maxStretch + 0.05f, "net is not over-stretched");
}

static void TestGoalNetCatchesShotsEverywhere() {
    GoalNetDesc d;
    Cloth settled;
    Expect(BuildGoalNet(d, settled), "net builds");
    Placement pl;
    pl.origin = {0.0f, 0.0f, 20.0f};
    ApplyPlacement(settled, pl, true);
    Params p;
    for (int i = 0; i < 180; ++i) Step(settled, p, kDt, nullptr, 0);
    int tunnels = 0;
    for (float speed : {15.0f, 32.0f}) {
        for (float x : {-3.2f, -1.5f, 0.0f, 1.5f, 3.3f}) {
            for (float y : {0.3f, 1.2f, 2.2f}) {
                Cloth c = settled;
                Sphere ball;
                ball.center = {x, y, 18.0f};
                ball.velocity = {0.0f, 0.0f, speed};
                float maxZ = 0.0f;
                for (int i = 0; i < 45; ++i) {
                    Step(c, p, kDt, &ball, 1);
                    maxZ = std::max(maxZ, ball.center.z);
                }
                if (maxZ > pl.origin.z + d.depthBottom + 0.5f || !AllFinite(c)) ++tunnels;
            }
        }
    }
    Expect(tunnels == 0, "30 shots (15 and 32 m/s; corners, low, high) all stay in the net");
}

static void TestSheet() {
    GoalNetDesc d;
    d.sheet = true;
    d.width = 2.0f;
    d.depth = 1.0f;
    d.height = 3.0f;
    d.cellSize = 0.5f;
    Cloth c;
    Expect(BuildGoalNet(d, c), "sheet builds");
    int pinned = 0;
    for (float inv : c.invMass)
        if (inv == 0.0f) ++pinned;
    Expect(c.rest.size() == 5u * 3u && pinned == 4, "sheet is a grid held at its corners");
    d.pinEdges = true;
    Expect(BuildGoalNet(d, c), "edge-pinned sheet builds");
    pinned = 0;
    for (float inv : c.invMass)
        if (inv == 0.0f) ++pinned;
    Expect(pinned == 12, "sheet held along its edge");
}

int main() {
    TestSheet();
    TestSanitize();
    TestFinalizeRejectsBadData();
    TestPinnedStayAndHangSettles();
    TestStretchLimit();
    TestStabilityClamp();
    TestHugeDtClamped();
    TestGround();
    TestSphereMomentumConserved();
    TestSphereKeepsParticlesOutside();
    TestDeterministic();
    TestVariableDtKeepsVelocity();
    TestPlacementAndReset();
    TestNormalsAndBounds();
    TestGoalNetSanitize();
    TestGoalNetShape();
    TestGoalNetSettlesAndCatchesBall();
    TestGoalNetCatchesShotsEverywhere();
    if (g_failed) {
        std::fprintf(stderr, "%d check(s) failed\n", g_failed);
        return 1;
    }
    std::printf("cloth_sim_test: all checks passed\n");
    return 0;
}
