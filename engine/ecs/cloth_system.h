/*****************************************************
 * File: engine/ecs/cloth_system.h
 * Description: Ticks every ClothComponent in the loaded scene (ADR 0012).
 *****************************************************/
#pragma once

// Called once per frame on the main thread from GameScene::Update, after the 3D physics
// step and collision resolution. playing = simulate (Play / runtime); otherwise each
// cloth rests in its built shape at its object's placement. Inactive objects and
// disabled cloths are skipped.
//
// Balls (step 3): while playing with 3D physics, each cloth with collideBalls sweeps the
// active objects that have a non-trigger sphere collider and a dynamic Rigidbody
// component (optionally only those with tag ballTag) whose path this frame reaches it,
// and writes back the position and velocity of every ball it touched
// (engine/cloth/cloth_ball.h). Balls are expected to be root objects, like every
// dynamic physics body.
void ClothSystem_Update(double elapsedTime, bool playing);
