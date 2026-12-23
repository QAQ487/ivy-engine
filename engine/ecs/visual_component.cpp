#include "engine/scene/scene_loader.h"
#include "engine/debug_draw/debug_ofstream.h"
/*****************************************************
 * File: engine/components/visual_component.cpp
 * Project: d3d11_engine
 * Author: Terry Yeung
 * Created: 2026-03-13
 *****************************************************/

#include "visual_component.h"

#include "model_asset_cache.h"
#include "visual_emission.h"
#include "engine/debug_draw/debug_ofstream.h"
#include "engine/rendering/culling/anim_cull_math.h"
#include "engine/rendering/culling/lod_state.h"
#include "engine/scene/render_settings.h"
#include "engine/rendering/model/model_util.h"
#include "engine/rendering/model/root_motion.h"

#include "libraries/nlohmann/json.hpp"

#include <algorithm>
#include <cmath>

namespace {

// Same file written with other slashes or letter case.
bool SameAssetPath(std::string a, std::string b) {
    std::replace(a.begin(), a.end(), '\\', '/');
    std::replace(b.begin(), b.end(), '\\', '/');
    return _stricmp(a.c_str(), b.c_str()) == 0;
}

DirectX::XMFLOAT4 ReadFloat4(const nlohmann::json& j, const DirectX::XMFLOAT4& fallback) {
    if (!j.is_array() || j.size() < 3)
        return fallback;
    return DirectX::XMFLOAT4(
        j[0].get<float>(),
        j[1].get<float>(),
        j[2].get<float>(),
        j.size() >= 4 ? j[3].get<float>() : 1.0f);
}

DirectX::XMFLOAT2 ReadFloat2(const nlohmann::json& j, const DirectX::XMFLOAT2& fallback) {
    if (!j.is_array() || j.size() < 2)
        return fallback;
    return DirectX::XMFLOAT2(j[0].get<float>(), j[1].get<float>());
}

nlohmann::json ToJson(const DirectX::XMFLOAT4& v) {
    return nlohmann::json::array({ v.x, v.y, v.z, v.w });
}

nlohmann::json ToJson(const DirectX::XMFLOAT2& v) {
    return nlohmann::json::array({ v.x, v.y });
}

} // namespace

Model3D* VisualComponent::GetFromCache(const std::string& path) {
    if (path.empty()) return nullptr;
    return ModelAssetCache::Instance().GetModel(path);
}

void VisualComponent::EnsureAnimInstance() {
    if (m_animInstance || !playAnimation || modelPath.empty() || !m_animationsLoaded)
        return;

    Model3D* shared = GetFromCache(modelPath);
    if (!shared)
        return;

    m_animInstance = Model3D::CreateAnimInstanceFrom(*shared);
    if (m_animInstance)
        m_animInstancePath = modelPath;
}

Model3D* VisualComponent::GetRealModel() const {
    if (modelPath.empty())
        return nullptr;
    if (!playAnimation)
        return GetFromCache(modelPath);

    // Stale per-instance copy after modelPath change (e.g. editor mesh swap).
    if (m_animInstance && m_animationsLoaded && modelPath != m_animInstancePath) {
        auto* self = const_cast<VisualComponent*>(this);
        self->m_animInstance.reset();
        self->m_animationsLoaded = false;
        self->m_triedAnimClips.clear();
        self->m_animInstancePath.clear();
    }

    if (m_animInstance && m_animationsLoaded)
        return m_animInstance.get();

    auto* self = const_cast<VisualComponent*>(this);
    self->EnsureAnimationsLoaded();
    return m_animInstance.get();
}

Model3D* VisualComponent::GetLodModel(int level) const {
    if (level > 0 && level <= static_cast<int>(lods.size())) {
        if (Model3D* lod = GetFromCache(lods[static_cast<size_t>(level - 1)].modelPath))
            return lod;
    }
    return GetRealModel();
}

void VisualComponent::ReleaseSurfaceFxTexture() {
    if (m_surfaceFxSRV) {
        m_surfaceFxSRV->Release();
        m_surfaceFxSRV = nullptr;
    }
    m_surfaceFxLoadedPath.clear();
}

ID3D11ShaderResourceView* VisualComponent::GetSurfaceFxSRV() {
    if (surfaceFxTexturePath.empty())
        return nullptr;

    if (m_surfaceFxSRV && m_surfaceFxLoadedPath == surfaceFxTexturePath)
        return m_surfaceFxSRV;

    ReleaseSurfaceFxTexture();

    const std::wstring wide = Utf8ToWide(surfaceFxTexturePath.c_str());
    ID3D11ShaderResourceView* srv = nullptr;
    if (LoadTextureWIC_SRV(wide.c_str(), &srv) && srv) {
        m_surfaceFxSRV = srv;
        m_surfaceFxLoadedPath = surfaceFxTexturePath;
    }
    return m_surfaceFxSRV;
}

void VisualComponent::ReleaseEmissionMap() {
    if (m_emissionMapSRV) {
        m_emissionMapSRV->Release();
        m_emissionMapSRV = nullptr;
    }
    m_emissionMapTriedPath.clear();
}

ID3D11ShaderResourceView* VisualComponent::GetEmissionMapSRV() {
    if (m_emissionMapTriedPath == emissionMapPath)
        return m_emissionMapSRV;

    ReleaseEmissionMap();
    m_emissionMapTriedPath = emissionMapPath;
    if (emissionMapPath.empty())
        return nullptr;

    const std::wstring wide = Utf8ToWide(emissionMapPath.c_str());
    ID3D11ShaderResourceView* srv = nullptr;
    if (LoadTextureWIC_SRV(wide.c_str(), &srv) && srv)
        m_emissionMapSRV = srv;
    else
        hal::DebugWriteA(("[VisualComponent] Cannot load emission map (no glow): " + emissionMapPath + "\n").c_str());
    return m_emissionMapSRV;
}

void VisualComponent::OnDetach() {
    m_animInstance.reset();
    m_animInstancePath.clear();
    ReleaseSurfaceFxTexture();
    ReleaseEmissionMap();
}

void VisualComponent::OnReset() {
    lodLastLevel = -1;
    m_animInstance.reset();
    m_animInstancePath.clear();
    m_animationsLoaded = false;
    m_triedAnimClips.clear();
    ReleaseSurfaceFxTexture();
    ReleaseEmissionMap();
}

void VisualComponent::EnsureAnimationsLoaded() {
    Model3D* shared = GetFromCache(modelPath);
    if (!shared) return;

    bool addedAny = false;
    for (const auto& [name, path] : animationPaths) {
        if (name.empty() || path.empty())
            continue;
        if (shared->HasAnimation(name)) {
            // Clip names are shared per model, so this object plays the other file.
            const std::string* loaded = shared->AnimationSource(name);
            if (loaded && !SameAssetPath(*loaded, path) && m_triedAnimClips.insert(name).second) {
                const std::string msg = "[Visual] clip '" + name + "' of " + modelPath
                    + " is already " + *loaded + "; " + path
                    + " is ignored. Give it another clip name.\n";
                hal::DebugWriteA(msg.c_str());
            }
            continue;
        }
        // A missing FBX used to retry Import every frame and rebuild the
        // skinned instance ? that cut FPS in half after adding pickup.
        if (!m_triedAnimClips.insert(name).second)
            continue;
        shared->EnsureAnimation(name, path.c_str());
        if (shared->HasAnimation(name))
            addedAny = true;
    }

    // Anim-instance m_animScenes is a snapshot of shared at create time.
    // Rebuild when this component registers new clips, or when shared gained
    // a clip (from another VisualComponent) that this instance still lacks.
    bool instanceMissingClip = false;
    if (m_animInstance) {
        for (const auto& [name, path] : animationPaths) {
            if (name.empty())
                continue;
            if (shared->HasAnimation(name) && !m_animInstance->HasAnimation(name)) {
                instanceMissingClip = true;
                break;
            }
        }
    }

    // Another component may have loaded clips onto the shared asset after this
    // instance was created. Merge without a full instance rebuild (BakeSkinning).
    if (instanceMissingClip && m_animInstance && m_animationsLoaded && !addedAny) {
        m_animInstance->MergeAnimScenesFrom(*shared);
        instanceMissingClip = false;
    }

    const bool needInstance =
        playAnimation && (!m_animationsLoaded || addedAny || instanceMissingClip);
    if (needInstance) {
        const std::string clipToRestore = activeClip;
        m_animInstance.reset();
        m_animationsLoaded = true;
        EnsureAnimInstance();
        if (Model3D* playback = m_animInstance.get()) {
            if (!clipToRestore.empty() && playback->HasAnimation(clipToRestore))
                playback->PlayAnimation(clipToRestore);
            else
                playback->PlayAnimation("");
        }
        return;
    }

    if (!m_animationsLoaded) {
        m_animationsLoaded = true;
        Model3D* playback = GetRealModel();
        if (!playback) return;
        if (!activeClip.empty() && playback->HasAnimation(activeClip))
            PlayClip(activeClip);
    }
}

void VisualComponent::PlayClip(const std::string& clipName) {
    PlayClip(clipName, true);
}

void VisualComponent::PlayClip(const std::string& clipName, bool loop) {
    EnsureAnimationsLoaded();

    const std::string resolvedClip =
        (clipName.empty() || clipName == "base") ? std::string() : clipName;
    activeClip = resolvedClip;

    Model3D* model = GetRealModel();
    if (!model) return;

    model->SetLoop(loop);

    const bool hasAnim = resolvedClip.empty() ? true : model->HasAnimation(resolvedClip);
    if (model->GetActiveClip() == resolvedClip)
        return;

    m_lastAnimSpeed = 0.0f;

    if (resolvedClip.empty())
        model->PlayAnimation("");
    else if (hasAnim)
        model->PlayAnimation(resolvedClip);

    model->SetLoop(loop);
}

void VisualComponent::CrossFadeClip(const std::string& clipName, bool loop, float fadeSeconds, bool alignRoot) {
    EnsureAnimationsLoaded();

    const std::string resolvedClip =
        (clipName.empty() || clipName == "base") ? std::string() : clipName;
    Model3D* model = GetRealModel();
    if (!model || model->GetActiveClip() == resolvedClip
        || (!resolvedClip.empty() && !model->HasAnimation(resolvedClip))) {
        PlayClip(clipName, loop);  // same clip or nothing to fade to: plain PlayClip rules
        return;
    }

    activeClip = resolvedClip;
    m_lastAnimSpeed = 0.0f;
    model->CrossFadeAnimation(resolvedClip, static_cast<double>(fadeSeconds), alignRoot);
    model->SetLoop(loop);
}

float VisualComponent::GetActiveClipDuration() const {
    Model3D* model = GetRealModel();
    if (!model)
        return 0.0f;
    return static_cast<float>(model->GetAnimDurationSec());
}

void VisualComponent::SetAnimationSpeed(float speed) {
    if (speed == m_lastAnimSpeed)
        return;
    m_lastAnimSpeed = speed;

    Model3D* model = GetRealModel();
    if (!model)
        return;
    model->SetAnimationSpeed(static_cast<double>(speed));
}

bool VisualComponent::TryGetClipRootDelta(const std::string& clipName, DirectX::XMFLOAT3& out) {
    out = {0.0f, 0.0f, 0.0f};
    if (!playAnimation)
        return false;
    if (!m_animInstance || !m_animationsLoaded)
        EnsureAnimationsLoaded();
    Model3D* model = GetRealModel();
    return model && model->TryGetClipRootDelta(clipName, out);
}

void VisualComponent::Update(double elapsed_time) {
    if(SceneLoader_Is2D()) return;
    if (!playAnimation) return;

    if (!m_animInstance || !m_animationsLoaded)
        EnsureAnimationsLoaded();

    Model3D* model = GetRealModel();
    if (!model) return;
    model->SetRootMotionInPlace(rootMotionInPlace);

    // Never skip before a few real evaluations: a Visual that is culled from its very first
    // frame (cull distance, off-screen spawn) must still get a valid skin palette before it
    // can be skipped, or it would draw with an unposed palette when it first comes into view.
    constexpr int kMinPoseUpdatesBeforeSkip = 3;
    if (m_poseUpdateCount >= kMinPoseUpdatesBeforeSkip
        && anim_cull::ShouldSkipPose(RenderSettings_GetConst().animCullingEnabled,
            lastConsideredSerial, lastDrawnSerial, Lod_GetFrameSerial())) {
        // Not drawn by the main camera or any shadow cascade last frame: keep the
        // clip phase moving but skip bone sampling, skinning and palette upload.
        model->AdvanceAnimationTime(elapsed_time);
        Lod_RecordAnimSkipped();
        return;
    }

    Lod_RecordAnimUpdated();
    model->UpdateAnimation(elapsed_time);
    if (m_poseUpdateCount < 1000)
        ++m_poseUpdateCount;
}

std::string VisualComponent::Serialize() const {
    nlohmann::json j;
    j["model"] = modelPath;
    if (!proxyModelPath.empty())
        j["proxy_model"] = proxyModelPath;
    if (playAnimation)
        j["animate"] = true;
    if (!activeClip.empty())
        j["active_clip"] = activeClip;
    if (!animationPaths.empty())
        j["animations"] = animationPaths;
    if (!shaderOverride.empty())
        j["shader"] = shaderOverride;
    if (!lods.empty()) {
        nlohmann::json arr = nlohmann::json::array();
        for (const LodLevel& lod : lods) {
            nlohmann::json entry = { {"model", lod.modelPath}, {"maxDistance", lod.maxDistance} };
            if (lod.screenHeight > 0.0f)
                entry["screenHeight"] = lod.screenHeight;
            arr.push_back(std::move(entry));
        }
        j["lods"] = arr;
        if (lodScreenSize)
            j["lodMode"] = "screenSize";
    }
    if (cullDistance > 0.0f)
        j["cullDistance"] = cullDistance;
    if (shadowVolume)
        j["shadowVolume"] = true;
    if (vertexColors)
        j["vertexColors"] = true;
    if (rootMotionInPlace)
        j["rootMotion"] = root_motion::ModeName(root_motion::Mode::InPlace);
    if (alphaCutoff > 0.0f)
        j["alphaCutoff"] = alphaCutoff;
    if (translucency > 0.0f)
        j["translucency"] = translucency;
    visual_emission::Save(j, { emissionGlow.x, emissionGlow.y, emissionGlow.z }, emissionMapPath);
    if (reflection > 0.0f) {
        j["reflection"] = reflection;
        j["reflectionBlur"] = reflectionBlur;
    }
    if (hasSurfaceFx) {
        nlohmann::json sfx;
        if (!surfaceFxTexturePath.empty())
            sfx["texture"] = surfaceFxTexturePath;
        sfx["color1"] = ToJson(surfaceFx.Color1);
        sfx["color2"] = ToJson(surfaceFx.Color2);
        sfx["scroll_speed1"] = ToJson(surfaceFx.ScrollSpeed1);
        sfx["scroll_speed2"] = ToJson(surfaceFx.ScrollSpeed2);
        sfx["uv_scale"] = surfaceFx.UvScale;
        sfx["fresnel_power"] = surfaceFx.FresnelPower;
        sfx["emission_strength"] = surfaceFx.EmissionStrength;
        sfx["gradient_start"] = surfaceFx.GradientStart;
        sfx["gradient_end"] = surfaceFx.GradientEnd;
        sfx["edge_fade_start"] = surfaceFx.EdgeFadeStart;
        sfx["edge_fade_end"] = surfaceFx.EdgeFadeEnd;
        j["surface_fx"] = sfx;
    }
    return j.dump();
}

void VisualComponent::Deserialize(const std::string& jsonStr) {
    try {
        auto j = nlohmann::json::parse(jsonStr);

        modelPath      = j.value("model",       "");
        proxyModelPath = j.value("proxy_model", "");
        playAnimation  = j.value("animate",     false);
        activeClip     = j.value("active_clip", "");
        shaderOverride = j.value("shader", "");

        animationPaths.clear();
        if (j.contains("animations") && j["animations"].is_object()) {
            for (auto& [key, val] : j["animations"].items()) {
                if (val.is_string())
                    animationPaths[key] = val.get<std::string>();
            }
        }

        lods.clear();
        lodLastLevel = -1;
        lodScreenSize = j.contains("lodMode") && j["lodMode"].is_string()
            && j["lodMode"].get<std::string>() == "screenSize";
        if (j.contains("lods") && j["lods"].is_array()) {
            for (const auto& entry : j["lods"]) {
                if (!entry.is_object() || !entry.contains("model") || !entry["model"].is_string())
                    continue;
                LodLevel lod;
                lod.modelPath = entry["model"].get<std::string>();
                if (lod.modelPath.empty())
                    continue;
                if (entry.contains("maxDistance") && entry["maxDistance"].is_number()) {
                    const float d = entry["maxDistance"].get<float>();
                    lod.maxDistance = std::isfinite(d) ? std::max(d, 0.0f) : 0.0f;
                }
                if (entry.contains("screenHeight") && entry["screenHeight"].is_number()) {
                    const float h = entry["screenHeight"].get<float>();
                    lod.screenHeight = std::isfinite(h) ? std::min(std::max(h, 0.0f), 1.0f) : 0.0f;
                }
                lods.push_back(std::move(lod));
            }
            if (lodScreenSize) {
                // Largest on-screen size first: the first level to switch to is the biggest.
                std::stable_sort(lods.begin(), lods.end(),
                    [](const LodLevel& a, const LodLevel& b) { return a.screenHeight > b.screenHeight; });
            } else {
                std::stable_sort(lods.begin(), lods.end(),
                    [](const LodLevel& a, const LodLevel& b) { return a.maxDistance < b.maxDistance; });
            }
        }
        shadowVolume = j.contains("shadowVolume") && j["shadowVolume"].is_boolean()
            && j["shadowVolume"].get<bool>();
        vertexColors = j.contains("vertexColors") && j["vertexColors"].is_boolean()
            && j["vertexColors"].get<bool>();
        rootMotionInPlace = false;
        if (j.contains("rootMotion") && j["rootMotion"].is_string()) {
            root_motion::Mode mode = root_motion::Mode::Clip;
            if (root_motion::ParseMode(j["rootMotion"].get<std::string>(), mode))
                rootMotionInPlace = mode == root_motion::Mode::InPlace;
        }
        auto unitRange = [&j](const char* key, float maxValue) {
            if (!j.contains(key) || !j[key].is_number()) return 0.0f;
            const float v = j[key].get<float>();
            return std::isfinite(v) ? std::min(std::max(v, 0.0f), maxValue) : 0.0f;
        };
        alphaCutoff = unitRange("alphaCutoff", 1.0f);
        translucency = unitRange("translucency", 4.0f);
        reflection = unitRange("reflection", 1.0f);
        reflectionBlur = j.contains("reflectionBlur") ? unitRange("reflectionBlur", 1.0f) : 0.3f;
        const visual_emission::Rgb glow = visual_emission::Parse(j);
        emissionGlow = { glow[0], glow[1], glow[2], 0.0f };
        emissionMapPath = visual_emission::ParseMap(j);
        ReleaseEmissionMap();
        cullDistance = 0.0f;
        if (j.contains("cullDistance") && j["cullDistance"].is_number()) {
            const float d = j["cullDistance"].get<float>();
            cullDistance = std::isfinite(d) ? std::max(d, 0.0f) : 0.0f;
        }

        hasSurfaceFx = false;
        surfaceFxTexturePath.clear();
        surfaceFx = SURFACE_FX_PARAMS{};
        ReleaseSurfaceFxTexture();

        if (j.contains("surface_fx") && j["surface_fx"].is_object()) {
            const auto& sfx = j["surface_fx"];
            hasSurfaceFx = true;
            surfaceFxTexturePath = sfx.value("texture", "");
            if (sfx.contains("color1"))
                surfaceFx.Color1 = ReadFloat4(sfx["color1"], surfaceFx.Color1);
            if (sfx.contains("color2"))
                surfaceFx.Color2 = ReadFloat4(sfx["color2"], surfaceFx.Color2);
            if (sfx.contains("scroll_speed1"))
                surfaceFx.ScrollSpeed1 = ReadFloat2(sfx["scroll_speed1"], surfaceFx.ScrollSpeed1);
            if (sfx.contains("scroll_speed2"))
                surfaceFx.ScrollSpeed2 = ReadFloat2(sfx["scroll_speed2"], surfaceFx.ScrollSpeed2);
            surfaceFx.UvScale = sfx.value("uv_scale", surfaceFx.UvScale);
            surfaceFx.FresnelPower = sfx.value("fresnel_power", surfaceFx.FresnelPower);
            surfaceFx.EmissionStrength = sfx.value("emission_strength", surfaceFx.EmissionStrength);
            surfaceFx.GradientStart = sfx.value("gradient_start", surfaceFx.GradientStart);
            surfaceFx.GradientEnd = sfx.value("gradient_end", surfaceFx.GradientEnd);
            surfaceFx.EdgeFadeStart = sfx.value("edge_fade_start", surfaceFx.EdgeFadeStart);
            surfaceFx.EdgeFadeEnd = sfx.value("edge_fade_end", surfaceFx.EdgeFadeEnd);
        }

        if (shaderOverride == "surface_fx")
            hasSurfaceFx = true;

        m_animationsLoaded = false;
        m_triedAnimClips.clear();
        m_animInstance.reset();
    } catch (...) {
        hal::DebugWriteA("[VisualComponent] Deserialize: JSON parse error.\n");
    }
}
