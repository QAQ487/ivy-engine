/*****************************************************
 * File: engine/ecs/cloth_system.h
 * Description: Ticks every ClothComponent in the loaded scene (ADR 0012).
 *****************************************************/
#pragma once

// Called once per frame on the main thread from GameScene::Update, after the 3D physics
// step and collision resolution. playing = simulate (Play / runtime); otherwise each
// cloth rests in its built shape at its object's placement. Inactive objects and
// disabled cloths are skipped.
void ClothSystem_Update(double elapsedTime, bool playing);
