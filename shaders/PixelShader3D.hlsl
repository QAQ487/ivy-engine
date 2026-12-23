// PixelShader3D.hlsl
// Base lit 3D pixel shader.

#include "LightingCommon.hlsli"
#ifdef CLOTH_ALPHA_CLIP
#include "ClothCommon.hlsli"
#endif

void main(
    in float4 inPosition : SV_POSITION,
    in float3 inNormal   : NORMAL0,
    in float2 inTexCoord : TEXCOORD0,
    in float4 inDiffuse  : COLOR0,
    in float3 inPosOS    : TEXCOORD2,
#ifdef CLOTH_ALPHA_CLIP
    in bool inFrontFace  : SV_IsFrontFace,
#endif
    out float4 outDiffuse : SV_Target)
{
    BaseColorResult base = SampleBaseColor(inDiffuse, inTexCoord);
#ifdef CLOTH_ALPHA_CLIP
    // Cloth (ADR 0012): two-sided, texture holes are cut out.
    if (!inFrontFace)
        inNormal = -inNormal;
    ClothClip(base.alpha, inTexCoord);
    base.alpha = 1.0f;
#endif

    float3 N = ApplyNormalMap(inNormal, inPosOS, inTexCoord);
    float3 V = normalize(ViewDirOS);

    float3 ambient = EvalHemisphereAmbient(N, base.rgb);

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
        {
            lit = EvalDirectionalLight(Lights[i], N, V, base.rgb, true);
        }
        else if (type < 1.5f)
        {
            lit = EvalSpotLight(Lights[i], N, V, inPosOS, base.rgb, true);
        }
        else
        {
            lit = EvalPointLight(Lights[i], N, V, inPosOS, base.rgb, true);
        }

        sumLighting += lit * shadowFactor;
#ifdef CLOTH_ALPHA_CLIP
        // Thin leaves: sunlight arriving on the far side shows through, brightest
        // when looking towards the sun.
        if (ClothTranslucency > 0.0f && type < 0.5f)
        {
            const float3 L = normalize(Lights[i].DirOS);
            const float glow = 1.0f + 2.0f * pow(saturate(dot(-V, L)), 4.0f);
            sumLighting += base.rgb * Lights[i].Color.rgb * saturate(dot(-N, L)) * glow
                * ClothTranslucency * EvalShadow(i, inPosOS, -N);
        }
#endif
    }

    ambient *= ShadowAmbientScale(overallShadow);

    float3 color = ambient + sumLighting + EvalEmission(inTexCoord);

    color = ApplyHeightFog(color, inPosOS);
    color = ApplyReflection(color, inPosition, inNormal, N, inPosOS);
    outDiffuse = float4(color, base.alpha);
}
