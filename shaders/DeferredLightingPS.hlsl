// DeferredLightingPS.hlsl
// Deferred lighting pass (fullscreen, FullscreenVS): Blinn-Phong with a per-pixel view
// vector, for every scene light. Drawn with World = identity, so the "object space"
// values of LightingCommon.hlsli (light position / direction, EvalShadow) are world space.

#include "LightingCommon.hlsli"

Texture2D g_GAlbedo   : register(t16);
Texture2D g_GNormal   : register(t17);
Texture2D g_GPosition : register(t18);
Texture2D g_GEmission : register(t19);

float3 ShadeLight(LightParam light, float3 P, float3 N, float3 V, float3 albedo, float specStrength, float shininess)
{
    float3 L = light.DirOS;
    float atten = 1.0f;

    if (light.Type > 0.5f) // spot / point: same falloff as EvalSpotLight / EvalPointLight
    {
        const float3 toLight = light.PosOS - P;
        const float dist = length(toLight);
        L = (dist > 1e-6f) ? (toLight / dist) : float3(0, 0, 1);
        atten = 1.0f / max(light.Atten.x + light.Atten.y * dist + light.Atten.z * dist * dist, 1e-4f);

        if (light.Type < 1.5f)
        {
            const float cosTheta = dot(-L, normalize(light.DirOS));
            atten *= saturate((cosTheta - light.OuterCos) / max(light.InnerCos - light.OuterCos, 1e-4f));
        }
        else if (light.Range > 0.0f)
        {
            atten *= saturate(1.0f - dist / light.Range);
        }
    }
    L = normalize(L);

    const float NdotL = saturate(dot(N, L));
    const float3 diffuse = light.Color * albedo * NdotL;

    // No highlight on surfaces facing away from the light.
    const float NdotH = saturate(dot(N, normalize(L + V)));
    const float3 specular = (NdotL > 0.0f)
        ? light.SpecColor * specStrength * pow(NdotH, shininess)
        : float3(0, 0, 0);

    return (diffuse + specular) * atten;
}

float4 main(float4 pos : SV_POSITION, float2 uv : TEXCOORD0) : SV_Target
{
    const int3 texel = int3(int2(pos.xy), 0);
    const float4 gPosition = g_GPosition.Load(texel);
    if (gPosition.w < 0.5f)
        discard; // no surface: keep the sky / clear colour

    const float4 gAlbedo = g_GAlbedo.Load(texel);
    const float4 gNormal = g_GNormal.Load(texel);
    const float3 P = gPosition.xyz;
    const float3 N = normalize(gNormal.xyz);
    const float3 V = normalize(CameraPosWS - P);

    float3 lighting = float3(0, 0, 0);
    float overallShadow = 1.0f;
    const uint count = GetLightLoopCount();
    for (uint i = 0; i < count; ++i)
    {
        const float shadow = EvalShadow(i, P, N);
        overallShadow = min(overallShadow, shadow);
        lighting += ShadeLight(Lights[i], P, N, V, gAlbedo.rgb, gAlbedo.a, gNormal.w) * shadow;
    }

    const float3 ambient = EvalHemisphereAmbient(N, gAlbedo.rgb) * ShadowAmbientScale(overallShadow);
    return float4(ApplyHeightFog(ambient + lighting + g_GEmission.Load(texel).rgb, P), 1.0f);
}
