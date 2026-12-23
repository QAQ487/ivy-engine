// PixelShader3D_Hemisphere.hlsl
// Hemisphere ambient lighting pixel shader.

#include "LightingCommon.hlsli"

void main(
    in float4 inPosition : SV_POSITION,
    in float3 inNormal   : NORMAL0,
    in float2 inTexCoord : TEXCOORD0,
    in float4 inDiffuse  : COLOR0,
    in float3 inPosOS    : TEXCOORD2,
    out float4 outDiffuse : SV_Target)
{
    BaseColorResult base = SampleBaseColor(inDiffuse, inTexCoord);
    float3 N = ApplyNormalMap(inNormal, inPosOS, inTexCoord);
    float3 color = EvalHemisphereAmbient(N, base.rgb) + EvalEmission(inTexCoord);
    color = ApplyHeightFog(color, inPosOS);
    outDiffuse = float4(color, base.alpha);
}
