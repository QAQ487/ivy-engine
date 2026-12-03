// cloth_instance.h
// One simulated cloth driven by component settings (ADR 0012, step 2). Pure logic, so
// the Edit / Play rules are unit-testable on Linux (tests/cloth_instance_test.cpp);
// engine/ecs/cloth_component.h owns one plus its GPU buffers.
//
// Rules:
//   - The net is (re)built whenever the settings describe a different net.
//   - Edit mode (simulate = false): the cloth rests in its built shape at the current
//     placement; moving the object moves it.
//   - Play (simulate = true): the first simulated tick starts from rest at the current
//     placement; afterwards pins follow the placement and the rest is simulated.
//   - Leaving Play returns the cloth to rest.

#pragma once

#include "engine/cloth/cloth_settings.h"
#include "engine/cloth/cloth_sim.h"

#include <cstdint>

namespace cloth {

class ClothInstance {
public:
    // Advances by dt seconds. spheres may be null (count 0). Returns the step stats
    // (zeros when nothing was simulated).
    StepStats Tick(const Settings& settings, const Placement& placement, float dt, bool simulate,
                   Sphere* spheres = nullptr, int sphereCount = 0);

    // Builds the net now if needed (the inspector shows counts in Edit mode).
    bool EnsureBuilt(const Settings& settings, const Placement& placement);

    // Back to rest at the last placement (scripts / Play stop).
    void Reset();

    bool IsBuilt() const { return m_built; }
    bool IsSimulating() const { return m_simulating; }
    const Cloth& GetCloth() const { return m_cloth; }

    // Incremented when particle positions change (GPU vertex upload needed).
    std::uint64_t PositionsVersion() const { return m_positionsVersion; }
    // Incremented when the net is rebuilt (GPU index buffer / vertex count changed).
    std::uint64_t TopologyVersion() const { return m_topologyVersion; }

private:
    Cloth m_cloth;
    GoalNetDesc m_builtDesc;
    Placement m_placement;
    bool m_built = false;
    bool m_hasPlacement = false;
    bool m_simulating = false;
    std::uint64_t m_positionsVersion = 0;
    std::uint64_t m_topologyVersion = 0;
};

bool SamePlacement(const Placement& a, const Placement& b);

} // namespace cloth
