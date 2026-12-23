// skin_palette.h
// Which (mesh, bone) pairs of a skinned model get a matrix in the GPU skin palette.
// Every skinned mesh has its own bind, so a pair needs its own matrix, but most meshes of
// a character split into parts use only a few bones: only pairs that move a vertex get a
// slot, and the palette limit (SHADER_MAX_BONES) counts those instead of meshes x bones.
// Pure (no FBX / D3D), Linux-tested: tests/skin_palette_test.cpp.
#pragma once

#include <cstddef>
#include <vector>

namespace skin_palette {

struct Map {
    std::vector<int> slotOf;  // [mesh * boneCount + bone] -> palette slot, -1 = unused pair
    std::size_t count = 0;    // palette slots in use

    int Slot(std::size_t pair) const { return pair < slotOf.size() ? slotOf[pair] : -1; }
};

// used[mesh * boneCount + bone] != 0 when that bone moves a vertex of that mesh.
inline Map Build(const std::vector<char>& used) {
    Map map;
    map.slotOf.assign(used.size(), -1);
    for (std::size_t i = 0; i < used.size(); ++i) {
        if (used[i])
            map.slotOf[i] = static_cast<int>(map.count++);
    }
    return map;
}

}  // namespace skin_palette
