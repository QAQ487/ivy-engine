// planar_reflection.h
// Planar reflection (settings.render.reflection): the scene seen from below one horizontal
// plane, drawn into a texture that Visuals with visual.reflection > 0 blend over their lit
// colour (EvalReflection in LightingCommon.hlsli). Forward path only.
//
// Frame flow (GameScene::Object_Draw):
//   BeginPass -> draw sky, Visuals, billboards, particles -> EndPass -> main pass -> EndFrame

#pragma once

#include <DirectXMath.h>
#include <d3d11.h>

class Camera;

namespace PlanarReflection {

// False (logged once) when a D3D object cannot be created; surfaces then stay unreflective.
bool Initialize(ID3D11Device* device, ID3D11DeviceContext* context);
void Finalize();

struct PassView {
    DirectX::XMMATRIX view;
    DirectX::XMMATRIX proj;
};
// Binds and clears the reflection target and sets its viewport, camera matrices and shading
// eye. x, y, width, height: the game viewport the surfaces will be drawn in. False when off
// or the camera is not above the plane (nothing changed).
bool BeginPass(const Camera& camera, float x, float y, float width, float height, PassView& out);
// Restores the render target; the caller sets its own viewport again.
void EndPass();
bool IsPassActive();
// The picture is stale from here on: later passes draw no reflections.
void EndFrame();

// Model3D::Draw: binds the picture for one draw. False when there is none this frame.
bool BindSurface(float strength, float blur);
void UnbindSurface();

} // namespace PlanarReflection
