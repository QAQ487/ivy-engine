// PixelShaderClothShadow.hlsl
// CSM depth pass for cloth (ADR 0012): no colour output, only the alpha cut-out, so the
// net's holes let light through and its shadow on the ground shows the mesh.

#include "ShaderCommon.hlsli"

Texture2D g_Texture : register(t0);
SamplerState g_SamplerState : register(s0);

#include "ClothCommon.hlsli"

void main(
    in float4 inPosition : SV_POSITION,
    in float3 inNormal   : NORMAL0,
    in float2 inTexCoord : TEXCOORD0,
    in float4 inDiffuse  : COLOR0,
    in float3 inPosOS    : TEXCOORD2)
{
    const float hasTex = saturate(Diffuse.a);
    const float alpha = inDiffuse.a * lerp(1.0f, g_Texture.Sample(g_SamplerState, inTexCoord).a, hasTex);
    ClothClip(alpha, inTexCoord);
}
