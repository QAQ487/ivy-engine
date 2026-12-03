// cloth_renderer.h
// Draws ClothComponent meshes (ADR 0012): CPU-simulated particles uploaded each frame to
// a dynamic vertex buffer, drawn two-sided with the regular 3D vertex shader and
// PixelShaderCloth.hlsl (Standard lighting, alpha cut-out holes). The CSM depth pass
// uses PixelShaderClothShadow.hlsl so the holes let light through.

#pragma once

class ClothComponent;

// Draws one cloth in the current pass: the camera pass, or a CSM depth pass (skipped
// when settings.castShadows is false). Not in the stencil shadow-volume pass (an open
// surface cannot cast volumes). Restores the regular 3D shader state (Shader3D_Begin)
// and the rasterizer state afterwards.
void ClothRenderer_Draw(ClothComponent& cloth);

// Releases the shared GPU objects (shaders, constant buffer, rasterizer states). They
// are recreated on the next draw. Each component releases its own buffers.
void ClothRenderer_Finalize();
