// LightShaftPS.hlsl
// Screen-space light shafts (render.lightShafts): march from each pixel towards the
// sun's screen position and gather the bright sky / haze around it. Whatever is dark in
// front of the sun (leaves, trunks) cuts the beams. Drawn at half resolution.

cbuffer LightShaftBuffer : register(b10)
{
	float2 SunUV;       // local viewport uv; may lie outside 0..1
	float Intensity;    // already faded for a sun behind the camera
	float Threshold;    // luminance below this emits nothing
	float3 ShaftColor;
	float Length;       // fraction of the way to the sun each pixel gathers over
	float2 UVOffset;    // PostRT region that holds the game viewport
	float2 UVScale;
	float Radius;       // only light this close to the sun (viewport heights) emits
	float Aspect;       // viewport width / height
	float2 Pad;
};

Texture2D sceneTex : register(t0);
SamplerState sampLinearClamp : register(s0);

static const int kSamples = 96;

float4 main(float4 pos : SV_POSITION, float2 uv : TEXCOORD0) : SV_TARGET
{
	const float2 stepUv = (SunUV - uv) * (Length / kSamples);
	// Per-pixel start offset turns sample banding into fine noise.
	const float jitter = frac(52.9829189 * frac(dot(pos.xy, float2(0.06711056, 0.00583715))));
	float2 p = uv + stepUv * jitter;

	float3 sum = 0.0;
	float weight = 1.0;
	float total = 0.0;
	for (int i = 0; i < kSamples; ++i)
	{
		if (all(p >= 0.0) && all(p <= 1.0))
		{
			const float3 c = sceneTex.SampleLevel(sampLinearClamp, UVOffset + p * UVScale, 0).rgb;
			const float lum = dot(c, float3(0.299, 0.587, 0.114));
			const float bright = saturate((lum - Threshold) / max(1.0 - Threshold, 0.02));
			const float nearSun = saturate(1.0 - length((p - SunUV) * float2(Aspect, 1.0)) / Radius);
			sum += c * (bright * nearSun * weight);
		}
		total += weight;
		weight *= 0.985;
		p += stepUv;
	}
	return float4(sum / total * ShaftColor * Intensity, 1.0);
}
