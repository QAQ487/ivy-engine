// GBufferPS.hlsl
// Deferred geometry pass: writes surface data instead of a lit colour.
// Uses the same vertex shaders and material inputs as PixelShader3D.hlsl.

#include "LightingCommon.hlsli"

struct GBufferOut
{
    float4 albedo   : SV_Target0; // rgb base colour, a specular strength
    float4 normal   : SV_Target1; // xyz world normal (signed), w shininess
    float4 position : SV_Target2; // xyz world position, w 1 = surface (cleared to 0)
    float4 emission : SV_Target3; // rgb glow (HDR)
};

GBufferOut main(
    in float4 inPosition : SV_POSITION,
    in float3 inNormal   : NORMAL0,
    in float2 inTexCoord : TEXCOORD0,
    in float4 inDiffuse  : COLOR0,
    in float3 inPosOS    : TEXCOORD2)
{
    BaseColorResult base = SampleBaseColor(inDiffuse, inTexCoord);
    float3 N = ApplyNormalMap(inNormal, inPosOS, inTexCoord);

    GBufferOut o;
    o.albedo = float4(base.rgb, max(Specular.r, max(Specular.g, Specular.b)));
    o.normal = float4(ToWorldNormal(N), max(1.0f, Shininess));
    o.position = float4(mul(float4(inPosOS, 1.0f), World).xyz, 1.0f);
    o.emission = float4(EvalEmission(inTexCoord), 0.0f);
    return o;
}
