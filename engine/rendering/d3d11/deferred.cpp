/**===========================================================================

 File   :  [deferred.cpp]
 -----------------------------------------------------------------------------
 G-buffer, fullscreen lighting pass and G-buffer preview. See deferred.h.

 ===========================================================================**/
#include "deferred.h"

#include "renderer.h"
#include "shader.h"
#include "engine/core/content_path.h"
#include "engine/debug_draw/debug_ofstream.h"
#include "engine/scene/render_settings.h"

#include <cstdio>
#include <fstream>
#include <vector>

namespace {
	enum Target { kAlbedo, kNormal, kPosition, kEmission, kTargetCount };
	constexpr int kPreviewCount = 3; // the preview shows albedo, normal and position
	constexpr DXGI_FORMAT kFormats[kTargetCount] = {
		DXGI_FORMAT_R8G8B8A8_UNORM,     // base colour, specular strength
		DXGI_FORMAT_R16G16B16A16_FLOAT, // signed world normal, shininess
		DXGI_FORMAT_R32G32B32A32_FLOAT, // world position, surface flag
		DXGI_FORMAT_R11G11B10_FLOAT,    // emission, above 1 for bloom
	};
	constexpr UINT kSrvSlot = 16; // t16..t19, clear of the lit shaders' slots
	constexpr UINT kPreviewCbSlot = 10;
	constexpr float kPositionPreviewScale = 0.1f; // 10 world units = full colour

	struct PreviewCB {
		float srcOffset[2];
		float srcSize[2];
		float srcStep[2];
		float scale;
		float hasMask;
	};
	static_assert(sizeof(PreviewCB) == 32, "PreviewCB must match GBufferPreviewPS.hlsl");

	ID3D11Device* g_dev = nullptr;
	ID3D11DeviceContext* g_ctx = nullptr;
	ID3D11VertexShader* g_vsFullscreen = nullptr;
	ID3D11PixelShader* g_psGeometry = nullptr;
	ID3D11PixelShader* g_psLighting = nullptr;
	ID3D11PixelShader* g_psPreview = nullptr;
	ID3D11Buffer* g_cbPreview = nullptr;
	bool g_ready = false;

	ID3D11Texture2D* g_tex[kTargetCount] = {};
	ID3D11RenderTargetView* g_rtv[kTargetCount] = {};
	ID3D11ShaderResourceView* g_srv[kTargetCount] = {};
	UINT g_width = 0;
	UINT g_height = 0;

	bool g_geometryActive = false;
	ID3D11RenderTargetView* g_savedRTV = nullptr;
	ID3D11DepthStencilView* g_savedDSV = nullptr;
	ID3D11BlendState* g_savedBlend = nullptr;
	FLOAT g_savedBlendFactor[4] = {};
	UINT g_savedSampleMask = 0xffffffff;

	template <class T>
	void Release(T*& p) {
		if (p) { p->Release(); p = nullptr; }
	}

	bool ReadCso(const char* romPath, std::vector<char>& out) {
		std::ifstream f(content_path::ReadableFileCurrent(romPath), std::ios::binary | std::ios::ate);
		if (!f) {
			char msg[256];
			std::snprintf(msg, sizeof(msg),
				"[Deferred] cannot open %s (build the project to generate .cso files); deferred shading disabled\n",
				romPath);
			hal::DebugWriteA(msg);
			return false;
		}
		out.resize(static_cast<size_t>(f.tellg()));
		f.seekg(0, std::ios::beg);
		f.read(out.data(), static_cast<std::streamsize>(out.size()));
		return static_cast<bool>(f) && !out.empty();
	}

	bool LoadPS(const char* romPath, ID3D11PixelShader** out) {
		std::vector<char> data;
		return ReadCso(romPath, data)
			&& SUCCEEDED(g_dev->CreatePixelShader(data.data(), data.size(), nullptr, out));
	}

	void ReleaseTargets() {
		for (int i = 0; i < kTargetCount; ++i) {
			Release(g_srv[i]);
			Release(g_rtv[i]);
			Release(g_tex[i]);
		}
		g_width = g_height = 0;
	}

	// Same size as the back buffer: the targets share its depth buffer.
	bool EnsureTargets() {
		const UINT w = static_cast<UINT>(GetBackBufferWidth());
		const UINT h = static_cast<UINT>(GetBackBufferHeight());
		if (w == 0 || h == 0) return false;
		if (g_tex[0] && w == g_width && h == g_height) return true;

		ReleaseTargets();
		for (int i = 0; i < kTargetCount; ++i) {
			D3D11_TEXTURE2D_DESC td {};
			td.Width = w;
			td.Height = h;
			td.MipLevels = 1;
			td.ArraySize = 1;
			td.Format = kFormats[i];
			td.SampleDesc.Count = 1;
			td.Usage = D3D11_USAGE_DEFAULT;
			td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
			if (FAILED(g_dev->CreateTexture2D(&td, nullptr, &g_tex[i]))
				|| FAILED(g_dev->CreateRenderTargetView(g_tex[i], nullptr, &g_rtv[i]))
				|| FAILED(g_dev->CreateShaderResourceView(g_tex[i], nullptr, &g_srv[i]))) {
				ReleaseTargets();
				return false;
			}
		}
		g_width = w;
		g_height = h;
		return true;
	}

	void DrawFullscreen(ID3D11PixelShader* ps) {
		g_ctx->IASetInputLayout(nullptr);
		g_ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		g_ctx->VSSetShader(g_vsFullscreen, nullptr, 0);
		g_ctx->PSSetShader(ps, nullptr, 0);
		SetDepthEnable(false);
		g_ctx->Draw(3, 0);
		SetDepthEnable(true);
	}

	void UnbindSrvs() {
		ID3D11ShaderResourceView* nulls[kTargetCount] = {};
		g_ctx->PSSetShaderResources(kSrvSlot, kTargetCount, nulls);
	}
} // namespace

namespace Deferred {

	bool Initialize(ID3D11Device* device, ID3D11DeviceContext* context) {
		Finalize();
		g_dev = device;
		g_ctx = context;
		if (!g_dev || !g_ctx) return false;

		D3D11_BUFFER_DESC bd {};
		bd.Usage = D3D11_USAGE_DEFAULT;
		bd.ByteWidth = sizeof(PreviewCB);
		bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;

		std::vector<char> vs;
		g_ready = ReadCso("rom/shader/FullscreenVS.cso", vs)
			&& SUCCEEDED(g_dev->CreateVertexShader(vs.data(), vs.size(), nullptr, &g_vsFullscreen))
			&& LoadPS("rom/shader/GBufferPS.cso", &g_psGeometry)
			&& LoadPS("rom/shader/DeferredLightingPS.cso", &g_psLighting)
			&& LoadPS("rom/shader/GBufferPreviewPS.cso", &g_psPreview)
			&& SUCCEEDED(g_dev->CreateBuffer(&bd, nullptr, &g_cbPreview));
		if (!g_ready) Finalize();
		return g_ready;
	}

	void Finalize() {
		if (g_geometryActive) EndGeometryPass();
		ReleaseTargets();
		Release(g_cbPreview);
		Release(g_psPreview);
		Release(g_psLighting);
		Release(g_psGeometry);
		Release(g_vsFullscreen);
		g_ready = false;
		g_dev = nullptr;
		g_ctx = nullptr;
	}

	bool IsReady() { return g_ready; }

	bool BeginGeometryPass() {
		if (!g_ready || g_geometryActive || !EnsureTargets()) return false;

		g_ctx->OMGetRenderTargets(1, &g_savedRTV, &g_savedDSV);
		g_ctx->OMGetBlendState(&g_savedBlend, g_savedBlendFactor, &g_savedSampleMask);

		g_ctx->OMSetRenderTargets(kTargetCount, g_rtv, g_savedDSV);
		// The scene's alpha blending would mix the data stored in the alpha channels.
		g_ctx->OMSetBlendState(nullptr, nullptr, 0xffffffff);

		// Empty texels show the background colour in the preview; alpha 0 = no surface.
		const DirectX::XMFLOAT4& cc = RenderSettings_GetConst().clearColor;
		const float clear[4] = { cc.x, cc.y, cc.z, 0.0f };
		for (int i = 0; i < kPreviewCount; ++i)
			g_ctx->ClearRenderTargetView(g_rtv[i], clear);
		const float black[4] = {};
		g_ctx->ClearRenderTargetView(g_rtv[kEmission], black);

		g_geometryActive = true;
		return true;
	}

	void EndGeometryPass() {
		if (!g_geometryActive) return;
		g_geometryActive = false;
		g_ctx->OMSetRenderTargets(1, &g_savedRTV, g_savedDSV);
		g_ctx->OMSetBlendState(g_savedBlend, g_savedBlendFactor, g_savedSampleMask);
		Release(g_savedRTV);
		Release(g_savedDSV);
		Release(g_savedBlend);
	}

	bool IsGeometryPassActive() { return g_geometryActive; }

	void BindGeometryShader() { g_ctx->PSSetShader(g_psGeometry, nullptr, 0); }

	void DrawLighting() {
		if (!g_ready || g_geometryActive || !g_srv[0]) return;

		// Shadow, light and material buffers, samplers and cascade maps of the lit shaders.
		Shader3D_Begin(Shader3DVariant::Standard);
		Shader_SetWorldMatrix(DirectX::XMMatrixIdentity());
		MATERIAL material {};
		material.Ambient = { 0.30f, 0.28f, 0.25f, 0.6f }; // ground bounce, as InitMaterialDefaults (model.cpp)
		Shader_SetMaterial(material);

		g_ctx->PSSetShaderResources(kSrvSlot, kTargetCount, g_srv);
		DrawFullscreen(g_psLighting);
		UnbindSrvs();
	}

	void DrawPreview(float viewX, float viewY, float viewWidth, float viewHeight) {
		if (!g_ready || !g_srv[0] || viewWidth < 3.0f || viewHeight < 3.0f) return;

		const float w = viewWidth / 3.0f;
		const float h = viewHeight / 3.0f;
		g_ctx->PSSetConstantBuffers(kPreviewCbSlot, 1, &g_cbPreview);
		for (int i = 0; i < kPreviewCount; ++i) {
			const bool position = (i == kPosition);
			const PreviewCB cb {
				{ viewX, viewY }, { viewWidth, viewHeight }, { viewWidth / w, viewHeight / h },
				position ? kPositionPreviewScale : 1.0f, position ? 1.0f : 0.0f,
			};
			g_ctx->UpdateSubresource(g_cbPreview, 0, nullptr, &cb, 0, 0);
			g_ctx->PSSetShaderResources(kSrvSlot, 1, &g_srv[i]);
			SetRenderViewport(viewX, viewY + h * i, w, h);
			DrawFullscreen(g_psPreview);
		}
		UnbindSrvs();
		SetRenderViewport(viewX, viewY, viewWidth, viewHeight);
	}

} // namespace Deferred
