// GBufferPreviewPS.hlsl
// Draws one G-buffer texture into a small quad (FullscreenVS in a small viewport).

cbuffer PreviewCB : register(b10)
{
    float2 SrcOffset; // game viewport top-left, texels
    float2 SrcSize;   // game viewport size, texels
    float2 SrcStep;   // source texels per output pixel
    float  Scale;     // colour multiplier for surface texels
    float  HasMask;   // > 0: only texels with a > 0.5 are surface (position target)
}

Texture2D g_Source : register(t16);

float4 main(float4 pos : SV_POSITION, float2 uv : TEXCOORD0) : SV_Target
{
    // 3x3 box filter by hand: linear filtering of 32-bit float targets is optional.
    const float2 last = SrcOffset + SrcSize - 1.0f;
    float3 sum = float3(0, 0, 0);
    [unroll] for (int y = -1; y <= 1; ++y)
    {
        [unroll] for (int x = -1; x <= 1; ++x)
        {
            const float2 p = SrcOffset + uv * SrcSize + float2(x, y) * SrcStep / 3.0f;
            const float4 c = g_Source.Load(int3(int2(clamp(p, SrcOffset, last)), 0));
            sum += saturate((HasMask > 0.0f && c.a < 0.5f) ? c.rgb : c.rgb * Scale);
        }
    }
    return float4(sum / 9.0f, 1.0f);
}
