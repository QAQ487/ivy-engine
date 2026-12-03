// cloth_sim.h
// Mass-spring cloth simulation (ADR 0012, step 1). Pure logic (no D3D / ImGui / engine
// objects), so every rule is unit-testable on Linux (tests/cloth_sim_test.cpp).
//
// Model:
//   - Particles with mass (invMass 0 = pinned to its pin target).
//   - Springs (structural / shear / bend) with Hooke force and damping along the spring:
//       F_a = -k (|x_a - x_b| - L0) d - c ((v_a - v_b) . d) d,   F_b = -F_a,   d = unit(x_a - x_b)
//   - Position Verlet integration in fixed substeps; velocity v = (x - prev) / h.
//   - Air drag towards a wind velocity: a += airDrag (wind - v).
//   - Provot stretch limit: a spring longer than maxStretch * L0 is shortened (mass
//     weighted), so the net does not stretch like rubber.
//   - Moving spheres (the ball) collide with the triangles. Each contact moves the
//     contact point and the sphere apart, split by inverse mass, inside the same passes
//     as the stretch limit, so a pinned edge's resistance reaches the ball through the
//     net. Velocities follow from the moves (Verlet / the sphere's start point), so the
//     contact is inelastic and the momentum of sphere + cloth is conserved (only
//     gravity, drag, pins and the ground add momentum).
//   - Optional ground plane (y >= groundY).
//
// Stiffness is in N/m and damping in N*s/m. Explicit integration is unstable when a
// spring is too stiff for the particle mass and substep, so each spring's stiffness and
// damping are clamped to a stability limit derived from its lighter end's mass and spring
// count (see EffectiveStiffness). The stretch limit keeps the net from sagging when that
// limit softens the springs.
//
// Everything is in world space (metres, seconds, kilograms), Y up.

#pragma once

#include <cmath>
#include <cstdint>
#include <vector>

namespace cloth {

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(Vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline Vec3 operator*(float s, Vec3 a) { return {a.x * s, a.y * s, a.z * s}; }
inline Vec3& operator+=(Vec3& a, Vec3 b) { a.x += b.x; a.y += b.y; a.z += b.z; return a; }
inline Vec3& operator-=(Vec3& a, Vec3 b) { a.x -= b.x; a.y -= b.y; a.z -= b.z; return a; }
inline float Dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 Cross(Vec3 a, Vec3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float Length(Vec3 a) { return std::sqrt(Dot(a, a)); }
inline bool IsFinite(Vec3 a) { return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z); }

enum class SpringKind : uint8_t {
    Structural, // neighbours along a grid row / column
    Shear,      // grid diagonals
    Bend,       // two cells apart (resists folding)
};

struct Spring {
    uint32_t a = 0;
    uint32_t b = 0;
    float restLength = 0.0f;
    SpringKind kind = SpringKind::Structural;
};

inline constexpr int kMinSubsteps = 1;
inline constexpr int kMaxSubsteps = 32;
inline constexpr float kMaxFrameDt = 1.0f / 20.0f; // longer frames are simulated as this
inline constexpr int kMaxStretchIterations = 32;
inline constexpr float kSpherePushSpeed = 1.0f;   // m/s: contacts may push a sphere at least this fast
inline constexpr float kStiffnessSafety = 1.0f;    // (omega * h)^2 bound per particle; < 4 is stable
inline constexpr float kDampingSafety = 0.5f;      // c * h * springs / m bound per particle

struct Params {
    float stiffness = 800.0f;      // structural springs, N/m
    float shearStiffness = 400.0f; // N/m
    float bendStiffness = 50.0f;   // N/m
    float damping = 0.5f;          // spring damping along the spring, N*s/m (all kinds)
    float airDrag = 0.2f;          // 1/s, pulls particle velocity towards `wind`
    Vec3 wind{};                   // m/s
    Vec3 gravity{0.0f, -9.81f, 0.0f};
    float maxStretch = 1.1f;       // >= 1; 0 or less disables the limit
    int stretchIterations = 2;     // 0..kMaxStretchIterations stretch + contact passes per substep
    int substeps = 12;             // kMinSubsteps..kMaxSubsteps per Step (fewer lets fast balls through)
    bool groundEnabled = true;
    float groundY = 0.0f;
    float groundFriction = 0.5f;   // 0..1 share of tangential velocity removed on contact
    float collisionMargin = 0.01f; // m, particles keep this far from spheres and the ground
    float sphereFriction = 0.3f;   // sphere contacts: tangential slip removed per substep <= this x depth
};

// Clamps every field to its documented range (NaN -> default).
Params SanitizeParams(const Params& params);

// A moving sphere the cloth collides with (the ball). The sphere moves with `velocity`
// during Step (no gravity: the caller's physics owns that); contacts move it back and
// change its velocity (center and velocity are updated in place). invMass 0 = kinematic
// (moves at its velocity, never pushed).
struct Sphere {
    Vec3 center{};
    Vec3 velocity{};
    float radius = 0.11f;
    float invMass = 1.0f / 0.43f;
    int contacts = 0; // out: contacts in the last Step (0 = the cloth did not touch it)
};

// Rigid placement of the rest shape in the world: world = origin + R * local, where R
// is a rotation about Y by yawRadians, then uniform scale.
struct Placement {
    Vec3 origin{};
    float yawRadians = 0.0f;
    float scale = 1.0f;
};

struct Cloth {
    std::vector<Vec3> position;
    std::vector<Vec3> previous;  // Verlet: velocity = (position - previous) / h
    std::vector<Vec3> pinTarget; // where pinned particles are held (world space)
    std::vector<Vec3> rest;      // rest shape in the owner's local space (builder output)
    std::vector<float> invMass;  // 0 = pinned
    std::vector<float> mass;     // the particle's mass even when pinned (stability limit)
    std::vector<uint16_t> springCount; // springs touching each particle
    std::vector<Spring> springs;
    // Drawing: render vertices reference particles, so a particle shared by two panels
    // can carry a different texture coordinate in each.
    std::vector<uint32_t> vertexParticle; // render vertex -> particle
    std::vector<float> u, v;              // texture coordinates per render vertex
    std::vector<uint32_t> indices;        // triangle list of render vertices
    float lastSubstep = 0.0f;          // h of the last substep (velocity readout)
    Placement placement;               // last ApplyPlacement (rest -> world)
    std::vector<Vec3> contactMemory;   // Step scratch: last contact normal per triangle and sphere
    // Step scratch, reused so a frame allocates nothing (not part of the cloth's state).
    std::vector<Vec3> scratchForce, scratchVelocity;
    std::vector<float> scratchK, scratchC; // effective stiffness / damping per spring
    float scratchKey[5] = {};              // h, stiffness, shear, bend, damping they were made for

    size_t ParticleCount() const { return position.size(); }
};

// Finishes a cloth whose rest, invMass / mass, springs and render data are filled:
// counts springs per particle, drops springs with both ends pinned or a zero rest
// length, sets pinTarget = position = previous = rest. Returns false when the data is
// inconsistent (array sizes, indices out of range, non-finite rest positions).
bool Finalize(Cloth& cloth);

Vec3 PlacePoint(const Placement& placement, Vec3 local);

// Moves pin targets to the placed rest shape. teleport = also move every particle
// there at rest (no velocity), e.g. on reset or when the goal is moved in the editor.
void ApplyPlacement(Cloth& cloth, const Placement& placement, bool teleport);

// Back to the rest shape at the current pin targets' placement, velocity zero.
void ResetToPlacement(Cloth& cloth, const Placement& placement);

// Stiffness / damping a spring actually uses for substep h (the stability clamp).
float EffectiveStiffness(const Cloth& cloth, const Spring& spring, float requested, float h);
float EffectiveDamping(const Cloth& cloth, const Spring& spring, float requested, float h);

struct StepStats {
    int substeps = 0;
    int sphereContacts = 0;  // particle-sphere contacts over all substeps
    int groundContacts = 0;
    bool recovered = false;  // a non-finite state was found and the cloth was reset
};

// Advances the cloth by dt seconds (clamped to 0..kMaxFrameDt) in params.substeps
// substeps. Spheres move with their velocity and receive cloth impulses (in place).
StepStats Step(Cloth& cloth, const Params& params, float dt, Sphere* spheres, int sphereCount);

// Velocity of particle i after the last Step (zero before the first).
Vec3 ParticleVelocity(const Cloth& cloth, size_t i);

// Total momentum sum(m v) of the free (unpinned) particles.
Vec3 ClothMomentum(const Cloth& cloth);

// Per-particle normals (area-weighted from the triangles), unit length. Drawing reads
// out[vertexParticle[vertex]].
void ComputeNormals(const Cloth& cloth, std::vector<Vec3>& out);

struct Bounds {
    Vec3 min{};
    Vec3 max{};
    bool valid = false;
};
Bounds ComputeBounds(const Cloth& cloth);

} // namespace cloth
