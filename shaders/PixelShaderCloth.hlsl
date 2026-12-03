// PixelShaderCloth.hlsl
// Cloth version of PixelShader3D.hlsl (ADR 0012): same lighting, two-sided normals and
// alpha cut-out holes (CLOTH_ALPHA_CLIP, ClothCommon.hlsli).

#define CLOTH_ALPHA_CLIP
#include "PixelShader3D.hlsl"
