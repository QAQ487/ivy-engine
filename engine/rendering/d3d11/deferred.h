/**===========================================================================

 File   :  [deferred.h]
 -----------------------------------------------------------------------------
 Deferred shading of opaque Visuals (settings.render.shadingPath = "deferred").

 Frame flow (GameScene::Object_Draw, PostRT and the scene depth buffer bound):
   BeginGeometryPass -> draw Visuals -> EndGeometryPass -> DrawLighting
 then DrawPreview after the post-process resolve.

 Only Model3D draws into the G-buffer, always with standard shading. Terrain, cloth,
 toon / PBR / Surface FX looks, cut-outs and emission need the forward path.

 ===========================================================================**/
#ifndef DEFERRED_H
#define DEFERRED_H

#include <d3d11.h>

namespace Deferred {

	// False (logged) when a shader is missing; the scene then stays on the forward path.
	bool Initialize(ID3D11Device* device, ID3D11DeviceContext* context);
	void Finalize();
	bool IsReady();

	// Binds and clears the G-buffer with the currently bound depth buffer. False when
	// deferred shading is unavailable (nothing changed: draw forward instead).
	bool BeginGeometryPass();
	// Restores the render target and blend state BeginGeometryPass replaced.
	void EndGeometryPass();
	bool IsGeometryPassActive();
	// Model3D::Draw replaces its lit pixel shader with this during the geometry pass.
	void BindGeometryShader();

	// Lights the G-buffer into the bound render target; texels without a surface are kept.
	void DrawLighting();

	// Albedo, normal and position stacked down the left third of the viewport.
	void DrawPreview(float viewX, float viewY, float viewWidth, float viewHeight);

} // namespace Deferred

#endif // DEFERRED_H
