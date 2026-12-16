// PostProcessPS.hlsl
// Post-process composite pixel shader.

cbuffer PostProcessBuffer : register(b10)
{
	float PP_RGBShift;     // shift amount in local (viewport) uv units
	float PP_MosaicBlocks; // blocks across viewport width
	float PP_Posterize;
	float PP_Noise;
	float PP_Grayscale;
	float PP_Contrast;
	float PP_Vignette;
	float PP_Scanline;
	float PP_Time;
	float PP_Flicker;
	float2 PP_UVOffset;    // PostRT region that holds the game viewport
	float2 PP_UVScale;
	float PP_BloomIntensity;
	float PP_BloomThreshold;
	float PP_BloomSpread;
	float PP_ShaftStrength; // 0 = no light shafts
};

Texture2D sceneTex : register(t0);
Texture2D bloomTex : register(t1);
Texture2D shaftTex : register(t2);
SamplerState sampLinearClamp : register(s0);

struct PS_IN
{
	float4 pos : SV_POSITION;
	float2 uv  : TEXCOORD0; // local 0..1 across the current D3D viewport
};

float2 ToTexUV(float2 localUv)
{
	return PP_UVOffset + localUv * PP_UVScale;
}

float2 MosaicUV(float2 uv, float blocks)
{
	float2 result = uv;
	if (blocks > 1.0)
	{
		float2 cell = float2(blocks, blocks);
		result = (floor(uv * cell) + 0.5) / cell;
	}
	return result;
}

float4 SampleRGBShift(float2 localUv, float shift)
{
	float2 dir = localUv - 0.5;
	float2 offset = dir * shift;
	float r = sceneTex.Sample(sampLinearClamp, ToTexUV(localUv + offset)).r;
	float g = sceneTex.Sample(sampLinearClamp, ToTexUV(localUv)).g;
	float b = sceneTex.Sample(sampLinearClamp, ToTexUV(localUv - offset)).b;
	float a = sceneTex.Sample(sampLinearClamp, ToTexUV(localUv)).a;
	return float4(r, g, b, a);
}

float Hash12(float2 p)
{
	float3 p3 = frac(float3(p.xyx) * 0.1031);
	p3 += dot(p3, p3.yzx + 33.33);
	return frac((p3.x + p3.y) * p3.z);
}

float Hash11(float n)
{
	return frac(sin(n) * 43758.5453123);
}

float3 ApplyContrast(float3 c, float k)
{
	float3 result = c;
	if (k > 0.0)
		result = (c - 0.5) * k + 0.5;
	return result;
}

float3 Posterize(float3 c, float steps)
{
	float3 result = c;
	if (steps > 0.0)
		result = floor(saturate(c) * steps) / steps;
	return result;
}

float3 ApplyGrayscale(float3 c, float amount)
{
	float3 result = c;
	if (amount > 0.0)
	{
		float lum = dot(c, float3(0.299, 0.587, 0.114));
		result = lerp(c, lum.xxx, amount);
	}
	return result;
}

float3 ApplyNoise(float3 c, float2 pixelPos, float amount, float time)
{
	float3 result = c;
	if (amount > 0.0)
	{
		float n = Hash12(pixelPos + time * 60.0);
		result = c + (n - 0.5) * amount;
	}
	return result;
}

float3 ApplyVignette(float3 c, float2 uv, float strength)
{
	float3 result = c;
	if (strength > 0.0)
	{
		float2 d = uv - 0.5;
		float r = length(d) * 1.41421356; // normalize so corners ~1
		float darken = saturate(r * r * strength);
		result = c * (1.0 - darken);
	}
	return result;
}

float3 ApplyScanline(float3 c, float2 pixelPos, float strength)
{
	float3 result = c;
	if (strength > 0.0)
	{
		float rowMod = (frac(pixelPos.y * 0.5) < 0.5) ? 1.0 : (1.0 - strength * 0.35);
		result = c * rowMod;
	}
	return result;
}

float4 main(PS_IN input) : SV_TARGET
{
	float2 localUv = input.uv;
	float2 muv = MosaicUV(localUv, PP_MosaicBlocks);

	float4 sampled;
	if (PP_RGBShift > 0.0)
		sampled = SampleRGBShift(muv, PP_RGBShift);
	else
		sampled = sceneTex.Sample(sampLinearClamp, ToTexUV(muv));

	float3 c = sampled.rgb;

	c = ApplyContrast(c, PP_Contrast);
	c = Posterize(c, PP_Posterize);
	c = ApplyGrayscale(c, PP_Grayscale);
	c = ApplyNoise(c, input.pos.xy, PP_Noise, PP_Time);
	c = ApplyVignette(c, localUv, PP_Vignette);
	c = ApplyScanline(c, input.pos.xy, PP_Scanline);

	if (PP_Flicker > 0.0)
	{
		float h = Hash11(PP_Time * 61.0);
		float dip = (h < 0.3) ? h / 0.3 : 0.0;
		c *= 1.0 - PP_Flicker * dip;
	}

	if (PP_BloomIntensity > 0.0)
	{
		float3 bloom = bloomTex.Sample(sampLinearClamp, localUv).rgb;
		c += bloom * PP_BloomIntensity;
	}

	if (PP_ShaftStrength > 0.0)
	{
		// Screen blend: shafts brighten haze and shadow without clipping highlights.
		const float3 shafts = shaftTex.Sample(sampLinearClamp, localUv).rgb;
		c = 1.0 - (1.0 - saturate(c)) * (1.0 - saturate(shafts));
	}

	// The composite is opaque: the scene target's alpha is not coverage (translucent passes
	// may leave it below 1), and the back buffer under the viewport holds only the clear
	// colour, so blending with it would wash those pixels out to the clear colour.
	return float4(c, 1.0);
}
