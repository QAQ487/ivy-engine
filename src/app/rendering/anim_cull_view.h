// anim_cull_view.h
// Animation culling debug view (render.animCullingDebugView): a small top-down camera
// (posed characters tinted green and moving, skipped ones red and frozen).
// Textures: tools/gen_anim_cull_textures.py.

#pragma once

// Setting on, 3D scene, playing.
bool AnimCullView_IsActive();

// Top-down camera in the top-left corner of the game viewport. Call with the 3D scene's
// render target bound, after every other depth-tested draw (it clears depth): draw the
// models between a true return and EndCamera().
bool AnimCullView_BeginCamera(float viewportX, float viewportY, float viewportWidth, float viewportHeight);
void AnimCullView_EndCamera();

// 2D part (camera frame, label, main camera icon and field of view). Call on the back buffer.
void AnimCullView_DrawOverlay();
