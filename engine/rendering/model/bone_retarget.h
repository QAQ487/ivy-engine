// bone_retarget.h
// Playing a clip made for another skeleton (Model3D::EnsureClipBaked). Pure helpers (no
// FBX SDK / D3D), unit-tested on Linux (tests/bone_retarget_test.cpp).
//
// Clip FBX files exported for one character often carry another character's skeleton:
// same bone names under another namespace ("mixamorig5:Hips" for a mesh rigged with
// "mixamorig:Hips"), other bone lengths and other bone axes. Model3D binds such a clip
// bone by name without the namespace, and when the bone lengths differ it retargets:
// each bone keeps the mesh's bind length and takes the clip bone's rotation relative to
// the clip's own rest pose, applied in world space (so different bone axes do not
// matter), and the root bone moves by the clip's root motion times the skeleton scale.

#pragma once

#include <cmath>
#include <cstring>

namespace bone_retarget {

// The part of an FBX node name after its last ':' (the whole name when there is none).
inline const char* StripNamespace(const char* name) {
    if (!name) return "";
    const char* colon = std::strrchr(name, ':');
    return colon ? colon + 1 : name;
}

// Same bone, ignoring namespaces: "mixamorig5:Hips" matches "mixamorig:Hips" and "Hips".
// Empty names never match.
inline bool SameBoneName(const char* a, const char* b) {
    if (!a || !b) return false;
    const char* sa = StripNamespace(a);
    const char* sb = StripNamespace(b);
    return *sa && std::strcmp(sa, sb) == 0;
}

// Relative bone-length difference above which a clip counts as made for another skeleton.
constexpr double kLengthTolerance = 0.01;

// Accumulates the bone lengths (bone to parent bone, in each skeleton's own units) of the
// bones the mesh and the clip share.
struct SkeletonCompare {
    double meshSum = 0.0;
    double clipSum = 0.0;
    bool lengthsDiffer = false;

    void Add(double meshLength, double clipLength) {
        if (!std::isfinite(meshLength) || !std::isfinite(clipLength) || meshLength < 0.0 || clipLength < 0.0)
            return;
        meshSum += meshLength;
        clipSum += clipLength;
        const double larger = meshLength > clipLength ? meshLength : clipLength;
        if (larger > 1e-9 && std::fabs(meshLength - clipLength) > kLengthTolerance * larger)
            lengthsDiffer = true;
    }

    // Retarget only when some shared bone has another length (a clip made for this very
    // skeleton keeps the exact clip globals) and there is something to scale by.
    bool NeedsRetarget() const { return lengthsDiffer && meshSum > 1e-9 && clipSum > 1e-9; }

    // Mesh units per clip unit, for the root motion. 1 when nothing was measured.
    double Scale() const { return (meshSum > 1e-9 && clipSum > 1e-9) ? meshSum / clipSum : 1.0; }
};

// Root bone position: its bind position plus the clip root's motion from the clip's rest
// position, scaled to the mesh skeleton.
inline void RootPosition(const double meshBind[3], const double clipRest[3], const double clipNow[3],
                         double scale, double out[3]) {
    for (int i = 0; i < 3; ++i)
        out[i] = meshBind[i] + (clipNow[i] - clipRest[i]) * scale;
}

} // namespace bone_retarget
