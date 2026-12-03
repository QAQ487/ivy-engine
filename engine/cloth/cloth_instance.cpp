// cloth_instance.cpp
// See cloth_instance.h (ADR 0012).

#include "engine/cloth/cloth_instance.h"

namespace cloth {

bool SamePlacement(const Placement& a, const Placement& b) {
    return a.origin.x == b.origin.x && a.origin.y == b.origin.y && a.origin.z == b.origin.z &&
           a.yawRadians == b.yawRadians && a.scale == b.scale;
}

bool ClothInstance::EnsureBuilt(const Settings& settings, const Placement& placement) {
    if (m_built && SameNet(m_builtDesc, settings.net))
        return true;
    Cloth fresh;
    if (!BuildGoalNet(settings.net, fresh)) {
        m_built = false;
        return false;
    }
    m_cloth = std::move(fresh);
    m_builtDesc = settings.net;
    m_built = true;
    m_placement = placement;
    m_hasPlacement = true;
    ResetToPlacement(m_cloth, placement);
    ++m_topologyVersion;
    ++m_positionsVersion;
    return true;
}

void ClothInstance::Reset() {
    if (!m_built)
        return;
    ResetToPlacement(m_cloth, m_placement);
    ++m_positionsVersion;
}

StepStats ClothInstance::Tick(const Settings& settings, const Placement& placement, float dt, bool simulate,
                              Sphere* spheres, int sphereCount) {
    StepStats stats;
    if (!EnsureBuilt(settings, placement))
        return stats;

    const bool moved = !m_hasPlacement || !SamePlacement(m_placement, placement);
    m_placement = placement;
    m_hasPlacement = true;

    if (!simulate) {
        if (m_simulating || moved) {
            ResetToPlacement(m_cloth, placement);
            ++m_positionsVersion;
        }
        m_simulating = false;
        return stats;
    }

    if (!m_simulating) {
        ResetToPlacement(m_cloth, placement); // Play starts from rest
        m_simulating = true;
    } else if (moved) {
        ApplyPlacement(m_cloth, placement, false); // pins follow, the rest is simulated
    }
    stats = Step(m_cloth, ToParams(settings, placement.origin.y), dt, spheres, sphereCount);
    ++m_positionsVersion;
    return stats;
}

} // namespace cloth
