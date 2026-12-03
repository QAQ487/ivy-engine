// cloth_sim.cpp
// Mass-spring cloth simulation (ADR 0012). See cloth_sim.h for the model.

#include "engine/cloth/cloth_sim.h"

#include <algorithm>

namespace cloth {

namespace {

float SanitizeFloat(float value, float fallback, float lo, float hi) {
    if (!std::isfinite(value)) return fallback;
    return std::min(std::max(value, lo), hi);
}

Vec3 SanitizeVec(Vec3 value, Vec3 fallback, float limit) {
    if (!IsFinite(value)) return fallback;
    return {std::min(std::max(value.x, -limit), limit),
            std::min(std::max(value.y, -limit), limit),
            std::min(std::max(value.z, -limit), limit)};
}

// m / springCount of the lighter end: the mass one spring may "drive".
float SpringMassShare(const Cloth& cloth, const Spring& spring) {
    auto share = [&](uint32_t i) {
        const float n = std::max<float>(1.0f, static_cast<float>(cloth.springCount[i]));
        return cloth.mass[i] / n;
    };
    const bool pinnedA = cloth.invMass[spring.a] <= 0.0f;
    const bool pinnedB = cloth.invMass[spring.b] <= 0.0f;
    if (pinnedA) return share(spring.b);
    if (pinnedB) return share(spring.a);
    return std::min(share(spring.a), share(spring.b));
}

float RequestedStiffness(const Params& p, SpringKind kind) {
    switch (kind) {
    case SpringKind::Shear: return p.shearStiffness;
    case SpringKind::Bend: return p.bendStiffness;
    case SpringKind::Structural: break;
    }
    return p.stiffness;
}

void ResetState(Cloth& cloth) {
    for (size_t i = 0; i < cloth.position.size(); ++i) {
        cloth.position[i] = PlacePoint(cloth.placement, cloth.rest[i]);
        cloth.pinTarget[i] = cloth.position[i];
        cloth.previous[i] = cloth.position[i];
    }
}

// Closest point on triangle abc to p (Ericson, Real-Time Collision Detection 5.1.5),
// with its barycentric weights.
Vec3 ClosestOnTriangle(Vec3 p, Vec3 a, Vec3 b, Vec3 c, float& wa, float& wb, float& wc) {
    const Vec3 ab = b - a, ac = c - a, ap = p - a;
    const float d1 = Dot(ab, ap), d2 = Dot(ac, ap);
    if (d1 <= 0.0f && d2 <= 0.0f) { wa = 1; wb = 0; wc = 0; return a; }
    const Vec3 bp = p - b;
    const float d3 = Dot(ab, bp), d4 = Dot(ac, bp);
    if (d3 >= 0.0f && d4 <= d3) { wa = 0; wb = 1; wc = 0; return b; }
    const float vc = d1 * d4 - d3 * d2;
    if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) {
        const float t = d1 / (d1 - d3);
        wa = 1 - t; wb = t; wc = 0;
        return a + ab * t;
    }
    const Vec3 cp = p - c;
    const float d5 = Dot(ab, cp), d6 = Dot(ac, cp);
    if (d6 >= 0.0f && d5 <= d6) { wa = 0; wb = 0; wc = 1; return c; }
    const float vb = d5 * d2 - d1 * d6;
    if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) {
        const float t = d2 / (d2 - d6);
        wa = 1 - t; wb = 0; wc = t;
        return a + ac * t;
    }
    const float va = d3 * d6 - d5 * d4;
    if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f) {
        const float t = (d4 - d3) / ((d4 - d3) + (d5 - d6));
        wa = 0; wb = 1 - t; wc = t;
        return b + (c - b) * t;
    }
    const float denom = 1.0f / (va + vb + vc);
    wb = vb * denom;
    wc = vc * denom;
    wa = 1.0f - wb - wc;
    return a + ab * wb + ac * wc;
}

// Contact set gathered once per substep for one sphere: triangles (or, for a cloth
// without triangles, particles) close enough to touch it during the substep.
struct SphereContactSet {
    Vec3 start{};               // centre at the start of the substep
    float invMass = 0.0f;       // 0 = kinematic
    float reach = 0.0f;         // radius + margin
    float maxSpeed = 0.0f;      // contacts may not make the sphere faster than this
    std::vector<uint32_t> items; // triangle index (t / 3) or particle index
    std::vector<uint32_t> frameItems; // triangles the sphere may reach this Step (pre-cull)
};

// One positional contact between a sphere and up to 3 particles meeting at a point with
// barycentric weights w (sum 1). `normal` points from the sphere to the contact point and
// `depth` is how far the point must move along it. The correction is split by inverse
// mass between the particles and the sphere (generalised inverse mass
// K = sum(w_i^2 / m_i) + 1 / M), so sum(m dx) = 0: momentum is conserved. Friction then
// removes tangential relative motion of this substep, up to friction * depth, split the
// same way. Velocities follow from the positions (Verlet / sphere start).
void SolveSphereContact(Cloth& cloth, Sphere& sphere, const SphereContactSet& set, const uint32_t* ids,
                        const float* w, int count, Vec3 normal, float depth, float friction) {
    float k = set.invMass;
    for (int i = 0; i < count; ++i) k += w[i] * w[i] * cloth.invMass[ids[i]];
    if (!(k > 0.0f)) return;
    const float lambda = depth / k;
    for (int i = 0; i < count; ++i) cloth.position[ids[i]] += normal * (lambda * w[i] * cloth.invMass[ids[i]]);
    sphere.center -= normal * (lambda * set.invMass);

    if (!(friction > 0.0f)) return;
    Vec3 pointMove{};
    for (int i = 0; i < count; ++i) pointMove += (cloth.position[ids[i]] - cloth.previous[ids[i]]) * w[i];
    const Vec3 rel = pointMove - (sphere.center - set.start);
    const Vec3 tangent = rel - normal * Dot(rel, normal);
    const float tLen = Length(tangent);
    if (!(tLen > 1.0e-9f)) return;
    const Vec3 slip = tangent * (std::min(tLen, friction * depth) / tLen); // relative move to remove
    const float mu = 1.0f / k;
    for (int i = 0; i < count; ++i) cloth.position[ids[i]] -= slip * (mu * w[i] * cloth.invMass[ids[i]]);
    sphere.center += slip * (mu * set.invMass);
}

// Bounding sphere of triangle t (centre, squared radius).
void TriangleBounds(const Cloth& cloth, size_t t, Vec3& centre, float& radiusSq, uint32_t* ids) {
    ids[0] = cloth.vertexParticle[cloth.indices[t * 3]];
    ids[1] = cloth.vertexParticle[cloth.indices[t * 3 + 1]];
    ids[2] = cloth.vertexParticle[cloth.indices[t * 3 + 2]];
    const Vec3 a = cloth.position[ids[0]], b = cloth.position[ids[1]], c = cloth.position[ids[2]];
    centre = (a + b + c) * (1.0f / 3.0f);
    radiusSq = std::max({Dot(a - centre, a - centre), Dot(b - centre, b - centre), Dot(c - centre, c - centre)});
}

// Candidates for this substep (from the Step's frameItems): anything within reach +
// slack of the sphere's path, plus every triangle with a remembered contact.
void GatherSphereContacts(const Cloth& cloth, const Sphere& sphere, const Vec3* memory, SphereContactSet& set) {
    set.items.clear();
    const Vec3 mid = (set.start + sphere.center) * 0.5f;
    const float halfPath = 0.5f * Length(sphere.center - set.start);
    const float slack = set.reach + halfPath + set.reach; // a reach of room for this substep's motion
    if (cloth.indices.empty()) {
        for (size_t i = 0; i < cloth.position.size(); ++i) {
            if (cloth.invMass[i] <= 0.0f) continue;
            const Vec3 d = cloth.position[i] - mid;
            if (Dot(d, d) < slack * slack) set.items.push_back(static_cast<uint32_t>(i));
        }
        return;
    }
    for (uint32_t t : set.frameItems) {
        if (Dot(memory[t], memory[t]) > 0.5f) {
            set.items.push_back(static_cast<uint32_t>(t));
            continue;
        }
        Vec3 centre;
        float radiusSq;
        uint32_t ids[3];
        TriangleBounds(cloth, t, centre, radiusSq, ids);
        const float limit = slack + std::sqrt(radiusSq);
        const Vec3 d = centre - mid;
        if (Dot(d, d) < limit * limit) set.items.push_back(static_cast<uint32_t>(t));
    }
}

// Pre-cull once per Step: triangles within reach of anywhere the sphere can get to this
// Step (it moves at most `travel`: the push cap bounds its speed), with room for the
// net moving under it, plus every triangle with a remembered contact. The per-substep
// gather then only looks at these.
void GatherFrameTriangles(const Cloth& cloth, const Sphere& sphere, float travel, float reach,
                          const Vec3* memory, std::vector<uint32_t>& out) {
    out.clear();
    if (cloth.indices.empty() || !IsFinite(sphere.center) || !(reach > 0.0f) || !std::isfinite(travel)) return;
    const float clothMotion = travel + 0.25f; // particles carried by the ball, plus slack
    const float slack = travel + 2.0f * reach + clothMotion;
    const size_t triangles = cloth.indices.size() / 3;
    for (size_t t = 0; t < triangles; ++t) {
        if (Dot(memory[t], memory[t]) > 0.5f) {
            out.push_back(static_cast<uint32_t>(t));
            continue;
        }
        Vec3 centre;
        float radiusSq;
        uint32_t ids[3];
        TriangleBounds(cloth, t, centre, radiusSq, ids);
        const float limit = slack + std::sqrt(radiusSq);
        const Vec3 d = centre - sphere.center;
        if (Dot(d, d) < limit * limit) out.push_back(static_cast<uint32_t>(t));
    }
}

// One contact pass of a sphere over its candidates. memory holds one normal per
// triangle (zero = no contact in the last pass). A contact whose closest point has
// crossed behind the centre since then keeps the remembered normal, so the stretch pass
// cannot pull the net through the ball. Returns the contact count.
int SolveSphereContacts(Cloth& cloth, Sphere& sphere, const SphereContactSet& set, Vec3* memory, float friction) {
    int contacts = 0;
    const float reach = set.reach;
    if (cloth.indices.empty()) {
        for (uint32_t i : set.items) {
            const Vec3 offset = cloth.position[i] - sphere.center;
            const float distSq = Dot(offset, offset);
            if (distSq >= reach * reach) continue;
            const float dist = std::sqrt(distSq);
            Vec3 normal;
            if (dist > 1.0e-6f) {
                normal = offset * (1.0f / dist);
            } else {
                const Vec3 motion = sphere.center - set.start;
                const float len = Length(motion);
                normal = len > 1.0e-9f ? motion * (1.0f / len) : Vec3{0, 1, 0};
            }
            ++contacts;
            const float one = 1.0f;
            SolveSphereContact(cloth, sphere, set, &i, &one, 1, normal, reach - dist, friction);
        }
        return contacts;
    }

    for (uint32_t t : set.items) {
        uint32_t ids[3];
        Vec3 centre;
        float radiusSq;
        TriangleBounds(cloth, t, centre, radiusSq, ids);
        Vec3& remembered = memory[t];
        const bool hadContact = Dot(remembered, remembered) > 0.5f;
        const Vec3 a = cloth.position[ids[0]], b = cloth.position[ids[1]], c = cloth.position[ids[2]];
        float w[3];
        const Vec3 closest = ClosestOnTriangle(sphere.center, a, b, c, w[0], w[1], w[2]);
        const Vec3 offset = closest - sphere.center;
        const float distSq = Dot(offset, offset);

        bool touching = distSq < reach * reach;
        if (!touching && hadContact) {
            // Still pressed against the sphere along the remembered normal, beside it.
            const Vec3 lateral = offset - remembered * Dot(offset, remembered);
            touching = Dot(offset, remembered) < reach && Dot(lateral, lateral) < reach * reach;
        }
        if (!touching) {
            remembered = {};
            continue;
        }
        const float dist = std::sqrt(distSq);
        Vec3 normal;
        if (dist > 1.0e-6f) {
            normal = offset * (1.0f / dist);
        } else {
            // Centre on the triangle: push along the face normal, the way the sphere moves.
            normal = Cross(b - a, c - a);
            const float len = Length(normal);
            if (!(len > 1.0e-12f)) continue;
            normal = normal * (1.0f / len);
            if (Dot(normal, sphere.center - set.start) < 0.0f) normal = normal * -1.0f;
        }
        if (hadContact && (Dot(normal, remembered) < 0.0f || distSq >= reach * reach)) normal = remembered;
        remembered = normal;
        const float depth = reach - Dot(offset, normal);
        if (!(depth > 0.0f)) continue;
        ++contacts;
        SolveSphereContact(cloth, sphere, set, ids, w, 3, normal, depth, friction);
    }
    return contacts;
}

} // namespace

Params SanitizeParams(const Params& in) {
    const Params d;
    Params p;
    p.stiffness = SanitizeFloat(in.stiffness, d.stiffness, 0.0f, 1.0e6f);
    p.shearStiffness = SanitizeFloat(in.shearStiffness, d.shearStiffness, 0.0f, 1.0e6f);
    p.bendStiffness = SanitizeFloat(in.bendStiffness, d.bendStiffness, 0.0f, 1.0e6f);
    p.damping = SanitizeFloat(in.damping, d.damping, 0.0f, 1.0e4f);
    p.airDrag = SanitizeFloat(in.airDrag, d.airDrag, 0.0f, 100.0f);
    p.wind = SanitizeVec(in.wind, d.wind, 100.0f);
    p.gravity = SanitizeVec(in.gravity, d.gravity, 1000.0f);
    if (!std::isfinite(in.maxStretch)) {
        p.maxStretch = d.maxStretch;
    } else if (in.maxStretch <= 0.0f) {
        p.maxStretch = 0.0f; // disabled
    } else {
        p.maxStretch = std::min(std::max(in.maxStretch, 1.0f), 10.0f);
    }
    p.stretchIterations = std::min(std::max(in.stretchIterations, 0), kMaxStretchIterations);
    p.substeps = std::min(std::max(in.substeps, kMinSubsteps), kMaxSubsteps);
    p.groundEnabled = in.groundEnabled;
    p.groundY = SanitizeFloat(in.groundY, d.groundY, -1.0e5f, 1.0e5f);
    p.groundFriction = SanitizeFloat(in.groundFriction, d.groundFriction, 0.0f, 1.0f);
    p.collisionMargin = SanitizeFloat(in.collisionMargin, d.collisionMargin, 0.0f, 1.0f);
    p.sphereFriction = SanitizeFloat(in.sphereFriction, d.sphereFriction, 0.0f, 10.0f);
    return p;
}

bool Finalize(Cloth& cloth) {
    const size_t n = cloth.rest.size();
    if (n == 0 || cloth.invMass.size() != n || cloth.mass.size() != n) return false;
    const size_t vertices = cloth.vertexParticle.size();
    if (cloth.u.size() != vertices || cloth.v.size() != vertices) return false;
    for (uint32_t particle : cloth.vertexParticle) {
        if (particle >= n) return false;
    }
    if (cloth.indices.size() % 3 != 0) return false;
    for (uint32_t index : cloth.indices) {
        if (index >= vertices) return false;
    }
    for (size_t i = 0; i < n; ++i) {
        if (!IsFinite(cloth.rest[i])) return false;
        if (!std::isfinite(cloth.mass[i]) || cloth.mass[i] <= 0.0f) return false;
        if (!std::isfinite(cloth.invMass[i]) || cloth.invMass[i] < 0.0f) return false;
    }

    std::vector<Spring> kept;
    kept.reserve(cloth.springs.size());
    for (Spring s : cloth.springs) {
        if (s.a >= n || s.b >= n || s.a == s.b) return false;
        if (cloth.invMass[s.a] <= 0.0f && cloth.invMass[s.b] <= 0.0f) continue;
        s.restLength = Length(cloth.rest[s.a] - cloth.rest[s.b]);
        if (!(s.restLength > 1.0e-6f)) continue;
        kept.push_back(s);
    }
    cloth.springs.swap(kept);

    cloth.springCount.assign(n, 0);
    for (const Spring& s : cloth.springs) {
        if (cloth.springCount[s.a] < 0xFFFF) ++cloth.springCount[s.a];
        if (cloth.springCount[s.b] < 0xFFFF) ++cloth.springCount[s.b];
    }
    cloth.position = cloth.rest;
    cloth.previous = cloth.rest;
    cloth.pinTarget = cloth.rest;
    cloth.lastSubstep = 0.0f;
    return true;
}

Vec3 PlacePoint(const Placement& placement, Vec3 local) {
    const float c = std::cos(placement.yawRadians);
    const float s = std::sin(placement.yawRadians);
    // Rotation about +Y matching DirectX XMMatrixRotationY (left-handed): x' = x c + z s,
    // z' = -x s + z c.
    const Vec3 rotated{local.x * c + local.z * s, local.y, -local.x * s + local.z * c};
    return placement.origin + rotated * placement.scale;
}

void ApplyPlacement(Cloth& cloth, const Placement& placement, bool teleport) {
    cloth.placement = placement;
    for (size_t i = 0; i < cloth.rest.size(); ++i) {
        const Vec3 world = PlacePoint(placement, cloth.rest[i]);
        cloth.pinTarget[i] = world;
        if (teleport || cloth.invMass[i] <= 0.0f) {
            cloth.position[i] = world;
            cloth.previous[i] = world;
        }
    }
}

void ResetToPlacement(Cloth& cloth, const Placement& placement) {
    ApplyPlacement(cloth, placement, true);
    // Remembered contacts belong to the old shape: a ball the net now rests against
    // starts fresh instead of being pushed along a stale normal.
    std::fill(cloth.contactMemory.begin(), cloth.contactMemory.end(), Vec3{});
}

float EffectiveStiffness(const Cloth& cloth, const Spring& spring, float requested, float h) {
    if (!(h > 0.0f)) return 0.0f;
    const float limit = kStiffnessSafety * SpringMassShare(cloth, spring) / (h * h);
    return std::min(requested, limit);
}

float EffectiveDamping(const Cloth& cloth, const Spring& spring, float requested, float h) {
    if (!(h > 0.0f)) return 0.0f;
    const float limit = kDampingSafety * SpringMassShare(cloth, spring) / h;
    return std::min(requested, limit);
}

StepStats Step(Cloth& cloth, const Params& rawParams, float dt, Sphere* spheres, int sphereCount) {
    StepStats stats;
    const size_t n = cloth.position.size();
    if (n == 0 || !std::isfinite(dt) || dt <= 0.0f) return stats;
    if (sphereCount < 0 || (sphereCount > 0 && !spheres)) sphereCount = 0;

    const Params p = SanitizeParams(rawParams);
    dt = std::min(dt, kMaxFrameDt);
    const int substeps = p.substeps;
    const float h = dt / static_cast<float>(substeps);
    const float invH = 1.0f / h;
    stats.substeps = substeps;

    // The last substep length decides the velocity stored in previous; rescale when the
    // substep changed (variable dt), so velocity is preserved.
    if (cloth.lastSubstep > 0.0f && std::fabs(cloth.lastSubstep - h) > 1.0e-9f) {
        const float ratio = h / cloth.lastSubstep;
        for (size_t i = 0; i < n; ++i) {
            if (cloth.invMass[i] <= 0.0f) continue;
            cloth.previous[i] = cloth.position[i] - (cloth.position[i] - cloth.previous[i]) * ratio;
        }
    }
    cloth.lastSubstep = h;

    // Per-spring stiffness / damping for this substep length (rebuilt only when h or
    // the requested values change).
    const size_t springCount = cloth.springs.size();
    const float key[5] = {h, p.stiffness, p.shearStiffness, p.bendStiffness, p.damping};
    if (cloth.scratchK.size() != springCount || cloth.scratchC.size() != springCount ||
        !std::equal(key, key + 5, cloth.scratchKey)) {
        cloth.scratchK.resize(springCount);
        cloth.scratchC.resize(springCount);
        for (size_t s = 0; s < springCount; ++s) {
            const Spring& spring = cloth.springs[s];
            cloth.scratchK[s] = EffectiveStiffness(cloth, spring, RequestedStiffness(p, spring.kind), h);
            cloth.scratchC[s] = EffectiveDamping(cloth, spring, p.damping, h);
        }
        std::copy(key, key + 5, cloth.scratchKey);
    }
    const float* springK = cloth.scratchK.data();
    const float* springC = cloth.scratchC.data();
    const Spring* springs = cloth.springs.data();

    const size_t triangleCount = cloth.indices.size() / 3;
    const size_t memorySize = triangleCount * static_cast<size_t>(sphereCount);
    if (cloth.contactMemory.size() != memorySize) cloth.contactMemory.assign(memorySize, Vec3{});

    cloth.scratchForce.resize(n);
    cloth.scratchVelocity.resize(n);
    // Raw pointers in the hot loops: no checked indexing in Debug builds.
    Vec3* force = cloth.scratchForce.data();
    Vec3* velocity = cloth.scratchVelocity.data();
    Vec3* position = cloth.position.data();
    Vec3* previous = cloth.previous.data();
    const Vec3* pinTarget = cloth.pinTarget.data();
    const float* invMass = cloth.invMass.data();
    const float* mass = cloth.mass.data();
    std::vector<SphereContactSet> contactSets(static_cast<size_t>(sphereCount));
    // Push-out speed cap: contacts never make a sphere faster than it came in (plus
    // kSpherePushSpeed). The net absorbs the ball and never launches it; without this a
    // ball wedged against pinned rows or pushed into the net by its own physics (the
    // ground) is thrown out at depth / h.
    for (int si = 0; si < sphereCount; ++si) {
        spheres[si].contacts = 0;
        const float speed = IsFinite(spheres[si].velocity) ? Length(spheres[si].velocity) : 0.0f;
        contactSets[si].maxSpeed = std::max(speed, kSpherePushSpeed);
        GatherFrameTriangles(cloth, spheres[si], contactSets[si].maxSpeed * dt,
                             std::max(spheres[si].radius, 0.0f) + p.collisionMargin,
                             cloth.contactMemory.data() + si * triangleCount, contactSets[si].frameItems);
    }

    for (int step = 0; step < substeps; ++step) {
        // 1. Velocities and external forces.
        for (size_t i = 0; i < n; ++i) {
            velocity[i] = (position[i] - previous[i]) * invH;
            if (invMass[i] <= 0.0f) {
                force[i] = {};
                continue;
            }
            const float m = mass[i];
            force[i] = p.gravity * m + (p.wind - velocity[i]) * (p.airDrag * m);
        }

        // 2. Springs: Hooke + damping along the spring, equal and opposite.
        for (size_t s = 0; s < springCount; ++s) {
            const Spring& spring = springs[s];
            const Vec3 delta = position[spring.a] - position[spring.b];
            const float len = Length(delta);
            if (!(len > 1.0e-7f)) continue;
            const Vec3 dir = delta * (1.0f / len);
            const float stretch = len - spring.restLength;
            const float closing = Dot(velocity[spring.a] - velocity[spring.b], dir);
            const Vec3 f = dir * (-springK[s] * stretch - springC[s] * closing);
            force[spring.a] += f;
            force[spring.b] -= f;
        }

        // 3. Verlet integration; pinned particles sit on their targets.
        for (size_t i = 0; i < n; ++i) {
            if (invMass[i] <= 0.0f) {
                previous[i] = position[i];
                position[i] = pinTarget[i];
                continue;
            }
            const Vec3 x = position[i];
            const Vec3 accel = force[i] * invMass[i];
            position[i] = x + (x - previous[i]) + accel * (h * h);
            previous[i] = x;
        }

        // 4. Spheres move with their velocity; gather what they may touch.
        for (int si = 0; si < sphereCount; ++si) {
            Sphere& sphere = spheres[si];
            SphereContactSet& set = contactSets[si];
            set.items.clear();
            set.reach = 0.0f;
            if (!IsFinite(sphere.center) || !IsFinite(sphere.velocity)) continue;
            set.invMass = (std::isfinite(sphere.invMass) && sphere.invMass > 0.0f) ? sphere.invMass : 0.0f;
            set.start = sphere.center;
            sphere.center += sphere.velocity * h;
            set.reach = std::max(sphere.radius, 0.0f) + p.collisionMargin;
            if (!(set.reach > 0.0f)) continue;
            GatherSphereContacts(cloth, sphere, cloth.contactMemory.data() + si * triangleCount, set);
        }

        // 5. Constraint passes: Provot stretch limit, then sphere contacts, repeated so a
        //    pinned edge's resistance reaches the ball through the net. Both move
        //    positions only, split by inverse mass, so momentum is conserved; the change
        //    becomes velocity through Verlet (particles) and the sphere's start point.
        const int passes = std::max(1, p.stretchIterations);
        for (int pass = 0; pass < passes; ++pass) {
            if (p.maxStretch > 0.0f && p.stretchIterations > 0) {
                for (size_t s = 0; s < springCount; ++s) {
                    const Spring& spring = springs[s];
                    const float wa = invMass[spring.a];
                    const float wb = invMass[spring.b];
                    const float w = wa + wb;
                    if (w <= 0.0f) continue;
                    const Vec3 delta = position[spring.a] - position[spring.b];
                    // Compare squared lengths first: most springs are within the limit.
                    const float lenSq = Dot(delta, delta);
                    const float maxLen = spring.restLength * p.maxStretch;
                    if (!(lenSq > maxLen * maxLen)) continue;
                    const float len = std::sqrt(lenSq);
                    if (!(len > 1.0e-7f)) continue;
                    const Vec3 corr = delta * ((len - maxLen) / (len * w));
                    position[spring.a] -= corr * wa;
                    position[spring.b] += corr * wb;
                }
            }
            for (int si = 0; si < sphereCount; ++si) {
                if (contactSets[si].items.empty()) continue;
                const int contacts = SolveSphereContacts(cloth, spheres[si], contactSets[si],
                                                         cloth.contactMemory.data() + si * triangleCount,
                                                         p.sphereFriction);
                if (pass == passes - 1) {
                    stats.sphereContacts += contacts;
                    spheres[si].contacts += contacts;
                }
            }
        }
        for (int si = 0; si < sphereCount; ++si) {
            const SphereContactSet& set = contactSets[si];
            if (set.reach > 0.0f && set.invMass > 0.0f) {
                // A sphere wedged against pinned rows (or pushed into the net by its own
                // physics, e.g. the ground) would be thrown out at depth / h. Cap the
                // move (see maxSpeed); the rest is resolved over the next substeps.
                Vec3 move = spheres[si].center - set.start;
                const float len = Length(move);
                const float maxLen = set.maxSpeed * h;
                if (len > maxLen && len > 0.0f) {
                    move = move * (maxLen / len);
                    spheres[si].center = set.start + move;
                }
                spheres[si].velocity = move * invH;
            }
        }

        // 6. Ground plane.
        if (p.groundEnabled) {
            const float floorY = p.groundY + p.collisionMargin;
            for (size_t i = 0; i < n; ++i) {
                if (cloth.invMass[i] <= 0.0f) continue;
                Vec3& x = cloth.position[i];
                if (x.y >= floorY) continue;
                ++stats.groundContacts;
                Vec3& prev = cloth.previous[i];
                x.y = floorY;
                if (prev.y < floorY) prev.y = floorY; // no bounce: vertical velocity 0
                prev.x += (x.x - prev.x) * p.groundFriction;
                prev.z += (x.z - prev.z) * p.groundFriction;
            }
        }
    }

    for (size_t i = 0; i < n; ++i) {
        if (!IsFinite(cloth.position[i]) || !IsFinite(cloth.previous[i])) {
            ResetState(cloth);
            stats.recovered = true;
            break;
        }
    }
    return stats;
}

Vec3 ParticleVelocity(const Cloth& cloth, size_t i) {
    if (i >= cloth.position.size() || !(cloth.lastSubstep > 0.0f)) return {};
    return (cloth.position[i] - cloth.previous[i]) * (1.0f / cloth.lastSubstep);
}

Vec3 ClothMomentum(const Cloth& cloth) {
    Vec3 total{};
    for (size_t i = 0; i < cloth.position.size(); ++i) {
        if (cloth.invMass[i] <= 0.0f) continue;
        total += ParticleVelocity(cloth, i) * cloth.mass[i];
    }
    return total;
}

void ComputeNormals(const Cloth& cloth, std::vector<Vec3>& out) {
    const size_t n = cloth.position.size();
    out.assign(n, Vec3{});
    for (size_t t = 0; t + 2 < cloth.indices.size(); t += 3) {
        const uint32_t a = cloth.vertexParticle[cloth.indices[t]];
        const uint32_t b = cloth.vertexParticle[cloth.indices[t + 1]];
        const uint32_t c = cloth.vertexParticle[cloth.indices[t + 2]];
        // Left-handed, clockwise front faces: normal = (b - a) x (c - a).
        const Vec3 nrm = Cross(cloth.position[b] - cloth.position[a], cloth.position[c] - cloth.position[a]);
        out[a] += nrm;
        out[b] += nrm;
        out[c] += nrm;
    }
    for (Vec3& nrm : out) {
        const float len = Length(nrm);
        nrm = (len > 1.0e-12f && std::isfinite(len)) ? nrm * (1.0f / len) : Vec3{0.0f, 1.0f, 0.0f};
    }
}

Bounds ComputeBounds(const Cloth& cloth) {
    Bounds b;
    for (const Vec3& x : cloth.position) {
        if (!IsFinite(x)) continue;
        if (!b.valid) {
            b.min = b.max = x;
            b.valid = true;
            continue;
        }
        b.min = {std::min(b.min.x, x.x), std::min(b.min.y, x.y), std::min(b.min.z, x.z)};
        b.max = {std::max(b.max.x, x.x), std::max(b.max.y, x.y), std::max(b.max.z, x.z)};
    }
    return b;
}

} // namespace cloth
