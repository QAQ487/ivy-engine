// PixelShader3D_PBR.hlsl
// PBR (Cook-Torrance) pixel shader.

#include "LightingCommon.hlsli"

// Cook-Torrance PBR (GGX + Schlick-Smith G + Schlick F).
// Roughness/Metallic come from MaterialBuffer (b1).
// Gamma: engine renders in gamma space like other variants — do NOT add gamma correction here.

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
    float3 V = normalize(ViewDirOS);

    float roughness = Roughness;
    float metallic = Metallic;

    float3 ambient = EvalPbrAmbient(N, inPosOS, base.rgb, roughness, metallic);

    float3 sumLighting = 0.0f;
    float overallShadow = 1.0f;

    uint loopCount = GetLightLoopCount();
    for (uint i = 0; i < loopCount; ++i)
    {
        float shadowFactor = EvalShadow(i, inPosOS, N);
        overallShadow = min(overallShadow, shadowFactor);

        const float type = Lights[i].Type;
        float3 lit = 0.0f;

        if (type < 0.5f)
            lit = EvalDirectionalPBR(Lights[i], N, V, base.rgb, roughness, metallic);
        else if (type < 1.5f)
            lit = EvalSpotPBR(Lights[i], N, V, inPosOS, base.rgb, roughness, metallic);
        else
            lit = EvalPointPBR(Lights[i], N, V, inPosOS, base.rgb, roughness, metallic);

        sumLighting += lit * shadowFactor;
    }

    ambient *= ShadowAmbientScale(overallShadow);

    float3 color = ambient + sumLighting + EvalEmission(inTexCoord);

    color = ApplyHeightFog(color, inPosOS);
    color = ApplyReflection(color, inPosition, inNormal, N, inPosOS);
    outDiffuse = float4(color, base.alpha);
}
