// LightingCommon.hlsli
// Shared lighting evaluation helpers for pixel shaders.

#ifndef LIGHTING_COMMON_HLSLI
#define LIGHTING_COMMON_HLSLI

#include "ShaderCommon.hlsli"

cbuffer ShadowBuffer : register(b2)
{
    matrix LightViewProjection[MAX_LIGHTS]; // per-cascade World*LightVP
    float4 ShadowParams[MAX_LIGHTS]; // per cascade (csm_fit.h CascadeReceiverParams): x const depth bias,
                                     // y depth bias per tan(N,L), z normal offset (world), w blend width (view)
    uint CascadeCount;
    float ShadowFadeLength; // view depth over which shadows fade to lit before the last split
    int ShadowLightIndex; // Lights[] slot that casts the cascades; -1 = none
    float ShadowAmbient;  // ambient kept inside a CSM shadow (render.shadowAmbientStrength)
    float4 CascadeSplits; // view-space far Z for cascades 0..3
    matrix WorldView;     // object -> view (for cascade selection)
}

struct LightParam
{
    float3 DirOS;
    float Type; // 0: Directional, 1: Spot, 2: Point
    float3 Color;
    float _pad1;
    float3 SpecColor;
    float SpecPower;
    float3 PosOS;
    float Range;
    float3 Atten; // (kc, kl, kq)
    float InnerCos;
    float OuterCos;
    float3 _pad2;
};

cbuffer LightingBuffer : register(b3)
{
    LightParam Lights[MAX_LIGHTS];
    float3 AmbientColor;
    float _padA;
    float3 ViewDirOS;
    float LightCountF;
    float3 CameraPosWS;
    float FogEnabled;
    float3 FogColor;
    float FogDensity;
    float FogStart;
    float FogHeight;
    float FogHeightFalloff;
    float IblEnabled;
    float IblIntensity;
    float EnvRotationYRad;
    float2 _padIbl;
    matrix World; // object -> world (CPU stores transposed)
}

Texture2D g_Texture : register(t0);
Texture2D<float> g_ShadowMap[MAX_LIGHTS] : register(t1);
Texture2D g_NormalMap : register(t5);
Texture2D g_RampTexture : register(t6);
TextureCube g_IrradianceMap : register(t7);
TextureCube g_PrefilterMap : register(t8);
Texture2D g_BrdfLut : register(t9);
Texture2D g_EmissionMap : register(t15);
Texture2D g_ReflectionMap : register(t10);
SamplerState g_SamplerState : register(s0);
SamplerComparisonState g_ShadowSampler : register(s1);
SamplerState g_IblSampler : register(s2);
SamplerState g_ReflectionSampler : register(s3);

// Planar reflection (engine/rendering/environment/planar_reflection.cpp). Bound only while
// a reflective Visual draws; unbound reads as 0 = no reflection.
cbuffer ReflectionBuffer : register(b9)
{
    float2 ReflectionOrigin;  // game viewport, pixels
    float2 ReflectionInvSize;
    float ReflectionStrength; // visual.reflection
    float ReflectionBlur;     // visual.reflectionBlur
    float ReflectionHeight;   // world Y of the mirror plane
    float ReflectionMaxMip;
}

// Glow added to the lit colour: visual.emission x visual.emissionMap.
float3 EvalEmission(float2 inTexCoord)
{
    const float3 map = g_EmissionMap.Sample(g_SamplerState, inTexCoord).rgb;
    return Emission.rgb * lerp(float3(1, 1, 1), map, saturate(Emission.a));
}

struct BaseColorResult
{
    float3 rgb;
    float alpha;
};

#ifndef TERRAIN_SPLAT
BaseColorResult SampleBaseColor(float4 inDiffuse, float2 inTexCoord)
{
    BaseColorResult r;
    float hasTex = saturate(Diffuse.a);
    float4 texCol = g_Texture.Sample(g_SamplerState, inTexCoord);
    r.rgb = inDiffuse.rgb * Diffuse.rgb * lerp(float3(1, 1, 1), texCol.rgb, hasTex);
    r.alpha = inDiffuse.a * lerp(1.0, texCol.a, hasTex);
    return r;
}
#else
// Terrain (ADR 0011 step 5): inTexCoord is the terrain-local XZ position in metres.
// Up to 4 layer textures (layer 0 in g_Texture, white when a layer has no texture),
// each tiled by its own size, blended by the splat map weights (R, G, B, A).
cbuffer TerrainPixelBuffer : register(b7)
{
    float4 TerrainLayerTileInv;  // 1 / tile size per layer
    float2 TerrainSizeInv;       // 1 / (sizeX, sizeZ)
    float  TerrainLayerCount;    // 1..4
    float  TerrainSplatTexels;   // splat resolution (for half-texel clamping)
}
Texture2D g_TerrainSplat  : register(t11);
Texture2D g_TerrainLayer1 : register(t12);
Texture2D g_TerrainLayer2 : register(t13);
Texture2D g_TerrainLayer3 : register(t14);

BaseColorResult SampleBaseColor(float4 inDiffuse, float2 inTexCoord)
{
    // Texel centres sit on the grid corners: texel (0,0) at the terrain's (0,0) corner.
    const float n = max(TerrainSplatTexels, 2.0f);
    const float2 g = saturate(inTexCoord * TerrainSizeInv);
    const float2 splatUv = (g * (n - 1.0f) + 0.5f) / n;
    float4 w = g_TerrainSplat.SampleLevel(g_SamplerState, splatUv, 0);
    const float4 used = float4(1.0f, TerrainLayerCount > 1.5f, TerrainLayerCount > 2.5f, TerrainLayerCount > 3.5f);
    w *= used;
    const float sum = dot(w, float4(1.0f, 1.0f, 1.0f, 1.0f));
    w = (sum > 1e-4f) ? w / sum : float4(1, 0, 0, 0);

    float3 c = w.x * g_Texture.Sample(g_SamplerState, inTexCoord * TerrainLayerTileInv.x).rgb;
    if (w.y > 0.0f) c += w.y * g_TerrainLayer1.Sample(g_SamplerState, inTexCoord * TerrainLayerTileInv.y).rgb;
    if (w.z > 0.0f) c += w.z * g_TerrainLayer2.Sample(g_SamplerState, inTexCoord * TerrainLayerTileInv.z).rgb;
    if (w.w > 0.0f) c += w.w * g_TerrainLayer3.Sample(g_SamplerState, inTexCoord * TerrainLayerTileInv.w).rgb;

    BaseColorResult r;
    r.rgb = inDiffuse.rgb * Diffuse.rgb * c;
    r.alpha = 1.0f;
    return r;
}
#endif

// Cotangent-frame normal mapping (no mesh tangents required).
float3x3 CotangentFrame(float3 N, float3 p, float2 uv)
{
    float3 dp1 = ddx(p);
    float3 dp2 = ddy(p);
    float2 duv1 = ddx(uv);
    float2 duv2 = ddy(uv);

    float3 dp2perp = cross(dp2, N);
    float3 dp1perp = cross(N, dp1);
    float3 T = dp2perp * duv1.x + dp1perp * duv2.x;
    float3 B = dp2perp * duv1.y + dp1perp * duv2.y;

    float invmax = rsqrt(max(dot(T, T), dot(B, B)));
    return float3x3(T * invmax, B * invmax, N);
}

float3 ApplyNormalMap(float3 N, float3 posOS, float2 uv)
{
    N = normalize(N);
    float3 result = N;
    if (NormalStrength > 0.0f)
    {
        float3 nTex = g_NormalMap.Sample(g_SamplerState, uv).xyz * 2.0f - 1.0f;
        nTex.xy *= NormalStrength;
        nTex = normalize(nTex);

        float3x3 TBN = CotangentFrame(N, posOS, uv);
        result = normalize(mul(nTex, TBN));
    }
    return result;
}

float PCF3x3(Texture2D<float> sm, SamplerComparisonState cmpSamp, float2 uv, float cmp, float2 texel)
{
    float sum = 0.0f;
    [unroll]
    for (int y = -1; y <= 1; ++y)
    {
        [unroll]
        for (int x = -1; x <= 1; ++x)
        {
            float2 off = float2(x, y) * texel;
            sum += sm.SampleCmpLevelZero(cmpSamp, uv + off, cmp);
        }
    }
    return sum / 9.0f;
}

float SampleCascadeShadow0(float3 posOS, float3 N, float invWorldScale, float slopeTan)
{
    // Normal offset is given in world units; invWorldScale turns it into object units.
    const float3 p = posOS + N * (ShadowParams[0].z * invWorldScale);
    float4 sp = mul(float4(p, 1.0f), LightViewProjection[0]);
    float3 proj = sp.xyz / max(sp.w, 1e-6f);
    float2 uv = float2(proj.x * 0.5f + 0.5f, -proj.y * 0.5f + 0.5f);
    float result = 1.0f;
    if (!(any(uv < 0.0f) || any(uv > 1.0f)))
    {
        float bias = ShadowParams[0].x + slopeTan * ShadowParams[0].y;
        uint smw = 0, smh = 0;
        g_ShadowMap[0].GetDimensions(smw, smh);
        float2 texel = 1.0f / float2(max(1.0f, (float)smw), max(1.0f, (float)smh));
        result = PCF3x3(g_ShadowMap[0], g_ShadowSampler, uv, proj.z - bias, texel);
    }
    return result;
}
float SampleCascadeShadow1(float3 posOS, float3 N, float invWorldScale, float slopeTan)
{
    // Normal offset is given in world units; invWorldScale turns it into object units.
    const float3 p = posOS + N * (ShadowParams[1].z * invWorldScale);
    float4 sp = mul(float4(p, 1.0f), LightViewProjection[1]);
    float3 proj = sp.xyz / max(sp.w, 1e-6f);
    float2 uv = float2(proj.x * 0.5f + 0.5f, -proj.y * 0.5f + 0.5f);
    float result = 1.0f;
    if (!(any(uv < 0.0f) || any(uv > 1.0f)))
    {
        float bias = ShadowParams[1].x + slopeTan * ShadowParams[1].y;
        uint smw = 0, smh = 0;
        g_ShadowMap[1].GetDimensions(smw, smh);
        float2 texel = 1.0f / float2(max(1.0f, (float)smw), max(1.0f, (float)smh));
        result = PCF3x3(g_ShadowMap[1], g_ShadowSampler, uv, proj.z - bias, texel);
    }
    return result;
}
float SampleCascadeShadow2(float3 posOS, float3 N, float invWorldScale, float slopeTan)
{
    // Normal offset is given in world units; invWorldScale turns it into object units.
    const float3 p = posOS + N * (ShadowParams[2].z * invWorldScale);
    float4 sp = mul(float4(p, 1.0f), LightViewProjection[2]);
    float3 proj = sp.xyz / max(sp.w, 1e-6f);
    float2 uv = float2(proj.x * 0.5f + 0.5f, -proj.y * 0.5f + 0.5f);
    float result = 1.0f;
    if (!(any(uv < 0.0f) || any(uv > 1.0f)))
    {
        float bias = ShadowParams[2].x + slopeTan * ShadowParams[2].y;
        uint smw = 0, smh = 0;
        g_ShadowMap[2].GetDimensions(smw, smh);
        float2 texel = 1.0f / float2(max(1.0f, (float)smw), max(1.0f, (float)smh));
        result = PCF3x3(g_ShadowMap[2], g_ShadowSampler, uv, proj.z - bias, texel);
    }
    return result;
}
float SampleCascadeShadow3(float3 posOS, float3 N, float invWorldScale, float slopeTan)
{
    // Normal offset is given in world units; invWorldScale turns it into object units.
    const float3 p = posOS + N * (ShadowParams[3].z * invWorldScale);
    float4 sp = mul(float4(p, 1.0f), LightViewProjection[3]);
    float3 proj = sp.xyz / max(sp.w, 1e-6f);
    float2 uv = float2(proj.x * 0.5f + 0.5f, -proj.y * 0.5f + 0.5f);
    float result = 1.0f;
    if (!(any(uv < 0.0f) || any(uv > 1.0f)))
    {
        float bias = ShadowParams[3].x + slopeTan * ShadowParams[3].y;
        uint smw = 0, smh = 0;
        g_ShadowMap[3].GetDimensions(smw, smh);
        float2 texel = 1.0f / float2(max(1.0f, (float)smw), max(1.0f, (float)smh));
        result = PCF3x3(g_ShadowMap[3], g_ShadowSampler, uv, proj.z - bias, texel);
    }
    return result;
}

// No ddx/ddy inside: callers pick the cascade per pixel, so derivatives taken in these
// branches would be undefined where neighbouring pixels choose different cascades.
float SampleCascadeShadowByIndex(uint cascadeIndex, float3 posOS, float3 N, float invWorldScale, float slopeTan)
{
    float result = 1.0f;
    if (cascadeIndex == 0) result = SampleCascadeShadow0(posOS, N, invWorldScale, slopeTan);
    else if (cascadeIndex == 1) result = SampleCascadeShadow1(posOS, N, invWorldScale, slopeTan);
    else if (cascadeIndex == 2) result = SampleCascadeShadow2(posOS, N, invWorldScale, slopeTan);
    else if (cascadeIndex == 3) result = SampleCascadeShadow3(posOS, N, invWorldScale, slopeTan);
    return result;
}

float CascadeBlendWidth(uint cascadeIndex)
{
    float result = ShadowParams[3].w;
    if (cascadeIndex == 0) result = ShadowParams[0].w;
    else if (cascadeIndex == 1) result = ShadowParams[1].w;
    else if (cascadeIndex == 2) result = ShadowParams[2].w;
    return result;
}

float CascadeSplitFar(uint cascadeIndex)
{
    float result = CascadeSplits.w;
    if (cascadeIndex == 0) result = CascadeSplits.x;
    else if (cascadeIndex == 1) result = CascadeSplits.y;
    else if (cascadeIndex == 2) result = CascadeSplits.z;
    return result;
}

// Cascaded directional shadow. Only the caster light (ShadowLightIndex, a directional
// light) samples CSM; other lights are unshadowed. Returns 1 (lit) .. 0 (fully blocked).
// Receiver offsets per cascade (csm_fit.h): normal offset, constant + slope depth bias
// (slope from N.L, not screen derivatives), a blend into the next cascade, and a fade to
// lit over the last ShadowFadeLength of the shadow distance.
float EvalShadow(uint lightIndex, float3 inPosOS, float3 N)
{
    float result = 1.0f;
    if (CascadeCount != 0)
    {
        uint lightLoop = (uint)LightCountF;
        if (lightLoop > MAX_LIGHTS) lightLoop = MAX_LIGHTS;
        if (lightIndex < lightLoop && (int)lightIndex == ShadowLightIndex
            && Lights[lightIndex].Type < 0.5f)
        {
            const float3 L = normalize(Lights[lightIndex].DirOS);
            const float c = clamp(dot(N, L), 1e-3f, 1.0f);
            const float slopeTan = min(sqrt(1.0f - c * c) / c, 4.0f); // csm_fit::kMaxSlopeTan

            // World length of the object-space normal (object scale along N; the view part
            // of WorldView is rigid), to express the world-unit normal offset in object units.
            const float worldScale = length(mul(float4(N, 0.0f), WorldView).xyz);
            const float invWorldScale = 1.0f / max(worldScale, 1e-4f);

            float viewZ = abs(mul(float4(inPosOS, 1.0f), WorldView).z);

            uint cascade = 0;
            if (viewZ >= CascadeSplits.x) cascade = 1;
            if (viewZ >= CascadeSplits.y) cascade = 2;
            if (viewZ >= CascadeSplits.z) cascade = 3;
            if (cascade >= CascadeCount)
                cascade = CascadeCount - 1;

            float shadow0 = SampleCascadeShadowByIndex(cascade, inPosOS, N, invWorldScale, slopeTan);

            if (cascade + 1 < CascadeCount)
            {
                float splitFar = CascadeSplitFar(cascade);
                float blendWidth = max(CascadeBlendWidth(cascade), 1e-3f);
                float t = saturate((splitFar - viewZ) / blendWidth);
                if (t < 1.0f)
                {
                    float shadow1 = SampleCascadeShadowByIndex(cascade + 1, inPosOS, N, invWorldScale, slopeTan);
                    shadow0 = lerp(shadow1, shadow0, t);
                }
            }

            if (ShadowFadeLength > 0.0f)
            {
                float lastFar = CascadeSplitFar(CascadeCount - 1);
                float fade = saturate((viewZ - (lastFar - ShadowFadeLength)) / ShadowFadeLength);
                shadow0 = lerp(shadow0, 1.0f, fade);
            }

            // Attached shadow (csm_fit::AttachedShadow): a surface facing away from the
            // light is shadowed whatever the map says, so the lit / shadowed ambient edge on
            // curved casters follows N.L, not the map's texels (no flicker on moving balls).
            result = min(shadow0, saturate(dot(N, L) * 10.0f)); // csm_fit::kAttachedShadowRamp
        }
    }
    return result;
}

// Scale for the ambient term at a pixel whose caster-light shadow factor is
// casterShadow (1 = lit, 0 = fully shadowed). Only the caster light's own direct term
// is multiplied by its shadow; other lights still light the shadow, and ambient keeps
// ShadowAmbient of itself (1 = unaffected, 0 = black).
float ShadowAmbientScale(float casterShadow)
{
    return lerp(saturate(ShadowAmbient), 1.0f, saturate(casterShadow));
}

float3 EvalHemisphereAmbient(float3 N, float3 baseRGB)
{
    float up01 = saturate(N.y * 0.5f + 0.5f);
    float3 skyCol = AmbientColor.rgb;
    float3 groundCol = Ambient.rgb;
    float groundBounceStrength = saturate(Ambient.a);

    float3 hemi = lerp(groundCol, skyCol, up01);
    float3 ambient = hemi * baseRGB;

    float bounce = saturate(-N.y);
    ambient += groundCol * baseRGB * groundBounceStrength * bounce;
    return ambient;
}

float3 EvalDirectionalLight(LightParam light, float3 N, float3 V, float3 baseRGB, bool withSpecular)
{
    float3 L = normalize(light.DirOS);
    float NdotL = saturate(dot(N, L));
    float3 diffuse = light.Color.rgb * baseRGB * NdotL;

    if (!withSpecular)
        return diffuse;

    float3 H = normalize(L + V);
    float NdotH = saturate(dot(N, H));
    float specPow = max(1.0f, Shininess);
    float spec = pow(NdotH, specPow);
    float3 specular = light.SpecColor.rgb * Specular.rgb * spec;
    return diffuse + specular;
}

// Point and spot lights are evaluated in world space: in object space a scaled
// object would also scale the distance (range, falloff) and bend the angles.
float3 ToWorldVector(float3 vOS)
{
    return mul(float4(vOS, 0.0f), World).xyz;
}

// Cofactor matrix = inverse transpose up to the determinant, so non-uniform and
// mirrored scales keep the normal perpendicular to the surface.
float3 ToWorldNormal(float3 nOS)
{
    float3x3 m = (float3x3) World;
    float3 n = nOS.x * cross(m[1], m[2]) + nOS.y * cross(m[2], m[0]) + nOS.z * cross(m[0], m[1]);
    if (dot(m[0], cross(m[1], m[2])) < 0.0f)
        n = -n;
    return n / max(length(n), 1e-12f);
}

float3 EvalPointLight(LightParam light, float3 N, float3 V, float3 inPosOS, float3 baseRGB, bool withSpecular)
{
    N = ToWorldNormal(N);
    V = normalize(ToWorldVector(V));
    float3 toLight = ToWorldVector(light.PosOS - inPosOS);
    float dist = length(toLight);
    float3 L = (dist > 1e-6f) ? (toLight / dist) : float3(0, 0, 1);

    float kc = light.Atten.x;
    float kl = light.Atten.y;
    float kq = light.Atten.z;
    float atten = 1.0f / max(kc + kl * dist + kq * dist * dist, 1e-4f);

    if (light.Range > 0.0f)
        atten *= saturate(1.0f - dist / light.Range);

    float NdotL = saturate(dot(N, L));
    float3 diffuse = light.Color.rgb * baseRGB * NdotL;

    float3 lit = diffuse;
    if (withSpecular)
    {
        float3 H = normalize(L + V);
        float NdotH = saturate(dot(N, H));
        float specPow = max(1.0f, Shininess);
        float spec = pow(NdotH, specPow);
        lit += light.SpecColor.rgb * Specular.rgb * spec;
    }
    return lit * atten;
}

float3 EvalSpotLight(LightParam light, float3 N, float3 V, float3 inPosOS, float3 baseRGB, bool withSpecular)
{
    N = ToWorldNormal(N);
    V = normalize(ToWorldVector(V));
    float3 toLight = ToWorldVector(light.PosOS - inPosOS);
    float dist = length(toLight);
    float3 L = (dist > 1e-6f) ? (toLight / dist) : float3(0, 0, 1);

    float3 coneDir = normalize(ToWorldVector(light.DirOS));
    float cosTheta = dot(-L, coneDir);
    float innerC = light.InnerCos;
    float outerC = light.OuterCos;
    float t = saturate((cosTheta - outerC) / max(innerC - outerC, 1e-4f));

    float kc = light.Atten.x;
    float kl = light.Atten.y;
    float kq = light.Atten.z;
    float atten = 1.0f / max(kc + kl * dist + kq * dist * dist, 1e-4f);
    float spotAtten = atten * t;

    float NdotL = saturate(dot(N, L));
    float3 diffuse = light.Color.rgb * baseRGB * NdotL;

    float3 lit = diffuse;
    if (withSpecular)
    {
        float3 H = normalize(L + V);
        float NdotH = saturate(dot(N, H));
        float specPow = max(1.0f, Shininess);
        float spec = pow(NdotH, specPow);
        lit += light.SpecColor.rgb * Specular.rgb * spec;
    }
    return lit * spotAtten;
}

uint GetLightLoopCount()
{
    uint LCount = (uint) LightCountF;
    return (LCount > MAX_LIGHTS) ? MAX_LIGHTS : LCount;
}

float QuantizeToon(float x, float steps, float smoothness)
{
    float s = max(1.0f, steps);
    float scaled = saturate(x) * s;
    float band = floor(scaled);
    float frac = scaled - band;
    float edge = max(1e-4f, smoothness);
    float stepped = band + smoothstep(0.5f - edge, 0.5f + edge, frac);
    return saturate(stepped / s);
}

// Diffuse-only Lambert intensity (0..1 * lightColor), no specular.
float3 EvalDirectionalDiffuse(LightParam light, float3 N)
{
    float3 L = normalize(light.DirOS);
    float NdotL = saturate(dot(N, L));
    return light.Color.rgb * NdotL;
}

float3 EvalPointDiffuse(LightParam light, float3 N, float3 inPosOS)
{
    N = ToWorldNormal(N);
    float3 toLight = ToWorldVector(light.PosOS - inPosOS);
    float dist = length(toLight);
    float3 L = (dist > 1e-6f) ? (toLight / dist) : float3(0, 0, 1);

    float kc = light.Atten.x;
    float kl = light.Atten.y;
    float kq = light.Atten.z;
    float atten = 1.0f / max(kc + kl * dist + kq * dist * dist, 1e-4f);
    if (light.Range > 0.0f)
        atten *= saturate(1.0f - dist / light.Range);

    float NdotL = saturate(dot(N, L));
    return light.Color.rgb * NdotL * atten;
}

float3 EvalSpotDiffuse(LightParam light, float3 N, float3 inPosOS)
{
    N = ToWorldNormal(N);
    float3 toLight = ToWorldVector(light.PosOS - inPosOS);
    float dist = length(toLight);
    float3 L = (dist > 1e-6f) ? (toLight / dist) : float3(0, 0, 1);

    float3 coneDir = normalize(ToWorldVector(light.DirOS));
    float cosTheta = dot(-L, coneDir);
    float innerC = light.InnerCos;
    float outerC = light.OuterCos;
    float t = saturate((cosTheta - outerC) / max(innerC - outerC, 1e-4f));

    float kc = light.Atten.x;
    float kl = light.Atten.y;
    float kq = light.Atten.z;
    float atten = 1.0f / max(kc + kl * dist + kq * dist * dist, 1e-4f);
    float spotAtten = atten * t;

    float NdotL = saturate(dot(N, L));
    return light.Color.rgb * NdotL * spotAtten;
}

float3 EvalCelSpecular(LightParam light, float3 N, float3 V, float type, float3 inPosOS)
{
    float3 L;
    float atten = 1.0f;

    if (type < 0.5f)
    {
        L = normalize(light.DirOS);
    }
    else
    {
        N = ToWorldNormal(N);
        V = normalize(ToWorldVector(V));
        float3 toLight = ToWorldVector(light.PosOS - inPosOS);
        float dist = length(toLight);
        L = (dist > 1e-6f) ? (toLight / dist) : float3(0, 0, 1);

        float kc = light.Atten.x;
        float kl = light.Atten.y;
        float kq = light.Atten.z;
        atten = 1.0f / max(kc + kl * dist + kq * dist * dist, 1e-4f);
        if (light.Range > 0.0f)
            atten *= saturate(1.0f - dist / light.Range);

        if (type >= 1.5f)
        {
            // point — atten already set
        }
        else
        {
            float3 coneDir = normalize(ToWorldVector(light.DirOS));
            float cosTheta = dot(-L, coneDir);
            float t = saturate((cosTheta - light.OuterCos) / max(light.InnerCos - light.OuterCos, 1e-4f));
            atten *= t;
        }
    }

    float3 H = normalize(L + V);
    float NdotH = saturate(dot(N, H));
    float specPow = max(1.0f, Shininess);
    float threshold = saturate(SpecularThreshold);
    float cel = step(threshold, pow(NdotH, specPow));
    return light.SpecColor.rgb * Specular.rgb * cel * atten;
}

float3 ApplyHeightFog(float3 color, float3 posOS)
{
    float3 result = color;
    if (FogEnabled > 0.0f)
    {
        float3 posWS = mul(float4(posOS, 1.0f), World).xyz;
        float dist = max(0.0f, length(posWS - CameraPosWS) - FogStart);
        float distTerm = 1.0f - exp(-FogDensity * dist);
        float heightTerm = saturate((FogHeight - posWS.y) * FogHeightFalloff);
        float fog = saturate(distTerm * heightTerm);
        result = lerp(color, FogColor, fog);
    }
    return result;
}

// Fresnel rim weighted toward the side opposite the key light (anime backlit rim).
float EvalLightFacingRim(float3 N, float3 V, float3 posOS, float rimStrength, float rimPower)
{
    float fresnel = pow(1.0f - saturate(dot(N, V)), max(1.0f, rimPower));
    float lightAlign = 1.0f;

    uint loopCount = GetLightLoopCount();
    if (loopCount > 0)
    {
        // Prefer first directional as key light; else Lights[0].
        uint key = 0;
        for (uint i = 0; i < loopCount; ++i)
        {
            if (Lights[i].Type < 0.5f)
            {
                key = i;
                break;
            }
        }

        float3 L;
        if (Lights[key].Type < 0.5f)
        {
            L = normalize(Lights[key].DirOS);
        }
        else
        {
            float3 toLight = Lights[key].PosOS - posOS;
            float dist = length(toLight);
            L = (dist > 1e-6f) ? (toLight / dist) : float3(0.0f, 0.0f, 1.0f);
        }

        // High where the surface faces away from the key light.
        lightAlign = saturate(1.0f - saturate(dot(N, L)));
    }

    return fresnel * lightAlign * saturate(rimStrength);
}

// ---------------------------------------------------------------------------
// Cook-Torrance PBR (PixelShader3D_PBR).
// G = Schlick-GGX / Smith with k = (roughness+1)^2 / 8 (direct lighting).
// IBL uses the split-sum LUT, not this G term.
// ---------------------------------------------------------------------------

static const float kPBR_PI = 3.14159265f;

float D_GGX(float NoH, float a)
{
    float a2 = a * a;
    float d = NoH * NoH * (a2 - 1.0f) + 1.0f;
    return a2 / (kPBR_PI * d * d + 1e-7f);
}

float G_SchlickSmith(float NoV, float NoL, float roughness)
{
    float r = roughness + 1.0f;
    float k = (r * r) / 8.0f;
    float gv = NoV / (NoV * (1.0f - k) + k);
    float gl = NoL / (NoL * (1.0f - k) + k);
    return gv * gl;
}

float3 F_Schlick(float VoH, float3 F0)
{
    return F0 + (1.0f - F0) * pow(saturate(1.0f - VoH), 5.0f);
}

float3 EvalCookTorrance(
    float3 N, float3 V, float3 L,
    float3 baseColor, float roughness, float metallic,
    float3 lightRGB, float atten)
{
    float r = max(roughness, 0.045f);
    float3 H = normalize(L + V);
    float NoV = max(dot(N, V), 1e-4f);
    float NoL = saturate(dot(N, L));
    float NoH = saturate(dot(N, H));
    float VoH = saturate(dot(V, H));

    float3 F0 = lerp(float3(0.04f, 0.04f, 0.04f), baseColor, metallic);
    float a = r * r;
    float D = D_GGX(NoH, a);
    float G = G_SchlickSmith(NoV, NoL, r);
    float3 F = F_Schlick(VoH, F0);

    float3 spec = (D * G * F) / (4.0f * NoV * NoL + 1e-4f) * NoL;
    float3 diffuse = (baseColor / kPBR_PI) * (1.0f - F) * (1.0f - metallic) * NoL;
    return (diffuse + spec) * lightRGB * atten;
}

float3 EvalDirectionalPBR(LightParam light, float3 N, float3 V, float3 baseColor, float roughness, float metallic)
{
    float3 L = normalize(light.DirOS);
    return EvalCookTorrance(N, V, L, baseColor, roughness, metallic, light.Color.rgb, 1.0f);
}

float3 EvalPointPBR(LightParam light, float3 N, float3 V, float3 inPosOS, float3 baseColor, float roughness, float metallic)
{
    N = ToWorldNormal(N);
    V = normalize(ToWorldVector(V));
    float3 toLight = ToWorldVector(light.PosOS - inPosOS);
    float dist = length(toLight);
    float3 L = (dist > 1e-6f) ? (toLight / dist) : float3(0, 0, 1);

    float kc = light.Atten.x;
    float kl = light.Atten.y;
    float kq = light.Atten.z;
    float atten = 1.0f / max(kc + kl * dist + kq * dist * dist, 1e-4f);
    if (light.Range > 0.0f)
        atten *= saturate(1.0f - dist / light.Range);

    return EvalCookTorrance(N, V, L, baseColor, roughness, metallic, light.Color.rgb, atten);
}

float3 EvalSpotPBR(LightParam light, float3 N, float3 V, float3 inPosOS, float3 baseColor, float roughness, float metallic)
{
    N = ToWorldNormal(N);
    V = normalize(ToWorldVector(V));
    float3 toLight = ToWorldVector(light.PosOS - inPosOS);
    float dist = length(toLight);
    float3 L = (dist > 1e-6f) ? (toLight / dist) : float3(0, 0, 1);

    float3 coneDir = normalize(ToWorldVector(light.DirOS));
    float cosTheta = dot(-L, coneDir);
    float t = saturate((cosTheta - light.OuterCos) / max(light.InnerCos - light.OuterCos, 1e-4f));

    float kc = light.Atten.x;
    float kl = light.Atten.y;
    float kq = light.Atten.z;
    float atten = 1.0f / max(kc + kl * dist + kq * dist * dist, 1e-4f);
    float spotAtten = atten * t;

    return EvalCookTorrance(N, V, L, baseColor, roughness, metallic, light.Color.rgb, spotAtten);
}

float3 RotateYEnv(float3 d, float angleRad)
{
    float s, c;
    sincos(angleRad, s, c);
    return float3(c * d.x - s * d.z, d.y, s * d.x + c * d.z);
}

float3 F_SchlickRoughness(float NoV, float3 F0, float roughness)
{
    float3 fMax = max(float3(1.0f - roughness, 1.0f - roughness, 1.0f - roughness), F0);
    return F0 + (fMax - F0) * pow(saturate(1.0f - NoV), 5.0f);
}

float3 EvalIBL(float3 N_os, float3 posOS, float3 baseColor, float roughness, float metallic)
{
    float3 posWS = mul(float4(posOS, 1.0f), World).xyz;
    float3 Nw = normalize(mul(float4(N_os, 0.0f), World).xyz);
    float3 Vw = normalize(CameraPosWS - posWS);
    float NoV = max(dot(Nw, Vw), 1e-4f);
    float r = saturate(roughness);
    float3 F0 = lerp(float3(0.04f, 0.04f, 0.04f), baseColor, metallic);

    float3 Nenv = RotateYEnv(Nw, EnvRotationYRad);
    float3 Renv = RotateYEnv(reflect(-Vw, Nw), EnvRotationYRad);

    float3 irradiance = g_IrradianceMap.Sample(g_IblSampler, Nenv).rgb;
    float specWidth = 0.0f;
    float specHeight = 0.0f;
    float specMips = 0.0f;
    g_PrefilterMap.GetDimensions(0, specWidth, specHeight, specMips);
    float lod = r * max(specMips - 1.0f, 0.0f);
    float3 prefiltered = g_PrefilterMap.SampleLevel(g_IblSampler, Renv, lod).rgb;
    float2 brdf = g_BrdfLut.Sample(g_IblSampler, float2(NoV, r)).rg;

    float3 F = F_SchlickRoughness(NoV, F0, r);
    float3 kD = (1.0f - F) * (1.0f - metallic);
    float3 diffuse = irradiance * baseColor * kD;
    float3 spec = prefiltered * (F0 * brdf.x + brdf.y);
    return (diffuse + spec) * IblIntensity;
}

float3 EvalPbrAmbient(float3 N, float3 posOS, float3 baseRGB, float roughness, float metallic)
{
    float3 ambient = EvalHemisphereAmbient(N, baseRGB);
    float NoV = max(dot(N, normalize(ViewDirOS)), 1e-4f);
    float3 F0 = lerp(float3(0.04f, 0.04f, 0.04f), baseRGB, metallic);
    ambient *= lerp(F0, float3(1.0f, 1.0f, 1.0f), pow(saturate(1.0f - NoV), 5.0f));
    if (IblEnabled > 0.5f)
        ambient = EvalIBL(N, posOS, baseRGB, roughness, metallic);
    return ambient;
}

// Blends the mirrored scene over a lit colour (call after fog: the picture has its own).
// geomN / N: object-space normal before / after the normal map, whose tilt bends the image.
// Only surfaces that face up and lie near the mirror plane reflect.
float3 ApplyReflection(float3 color, float4 screenPos, float3 geomN, float3 N, float3 posOS)
{
    float3 result = color;
    if (ReflectionStrength > 0.0f)
    {
        const float3 P = mul(float4(posOS, 1.0f), World).xyz;
        const float3 flatN = ToWorldNormal(normalize(geomN));
        const float facing = smoothstep(0.7f, 0.95f, flatN.y);
        const float nearPlane = 1.0f - smoothstep(0.25f, 0.75f, abs(P.y - ReflectionHeight));

        const float3 V = normalize(CameraPosWS - P);
        const float grazing = pow(1.0f - saturate(dot(flatN, V)), 3.0f);
        const float amount = saturate(ReflectionStrength * lerp(0.3f, 1.0f, grazing) * facing * nearPlane);

        float2 uv = (screenPos.xy - ReflectionOrigin) * ReflectionInvSize;
        uv.y = 1.0f - uv.y;
        uv += (ToWorldNormal(N).xz - flatN.xz) * 0.1f;

        // Rough ground smears a reflection mostly along the view, i.e. up and down the screen.
        const float mip = ReflectionBlur * ReflectionMaxMip * 0.6f;
        const float2 spread = float2(0.006f, 0.04f) * ReflectionBlur;
        float3 mirrored = 0.0f;
        [unroll]
        for (int i = -3; i <= 3; ++i)
        {
            const float side = (i & 1) ? 1.0f : -1.0f;
            mirrored += g_ReflectionMap.SampleLevel(g_ReflectionSampler,
                uv + spread * float2(side, i / 3.0f), mip).rgb * (4 - abs(i));
        }
        result = lerp(color, mirrored / 16.0f, amount);
    }
    return result;
}

#endif // LIGHTING_COMMON_HLSLI
