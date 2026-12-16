// ClothCommon.hlsli
// Cloth alpha cut-out (ADR 0012). Include after g_Texture / g_SamplerState and the
// material buffer are declared.

#ifndef CLOTH_COMMON_HLSLI
#define CLOTH_COMMON_HLSLI

cbuffer ClothPixelBuffer : register(b7)
{
    float ClothAlphaCutoff;   // texels below this alpha are holes
    float ClothMipAlphaScale; // alpha boost per mip level, keeps thin rope visible far away
    float ClothTranslucency;  // leaf back-light strength (0 for cloth)
    float ClothPad;
}

// Discards the pixel when the (mip-compensated) alpha is below the cutoff. alpha is the
// base colour alpha (texture alpha when the material has a texture, else 1).
void ClothClip(float alpha, float2 uv)
{
    const float lod = max(g_Texture.CalculateLevelOfDetail(g_SamplerState, uv), 0.0f);
    clip(alpha * (1.0f + lod * ClothMipAlphaScale) - ClothAlphaCutoff);
}

#endif // CLOTH_COMMON_HLSLI
