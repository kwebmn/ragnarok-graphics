#include <windows.h>

#include <d3d12.h>

#include <algorithm>
#include <utility>
#include <cmath>
#include <cstring>

#include "core/grass3d.hpp"
#include "core/holiday_tree.hpp"
#include "core/snow_light.hpp"
#include "core/snowdrifts.hpp"
#include "core/grass_card.hpp"
#include "core/d3d7.hpp"
#include "core/game_camera.hpp"
#include "core/lightning.hpp"
#include "core/region_look.hpp"
#include "core/step_tiles.hpp"
#include "core/water.hpp"
#include "win/gpu/impl.hpp"
#include "win/gpu/wall_clock.hpp"  // 3.0.25-beta.15: the ways' clock
#include "win/log.hpp"

namespace uagfx::gpu {

D3D12_GRAPHICS_PIPELINE_STATE_DESC fullScreenPipeline(ID3D12RootSignature* root, ID3DBlob* vs, ID3DBlob* ps,
                                                      DXGI_FORMAT format, UINT samples) {
    D3D12_GRAPHICS_PIPELINE_STATE_DESC p{};
    p.pRootSignature = root;
    p.VS = {vs->GetBufferPointer(), vs->GetBufferSize()};
    p.PS = {ps->GetBufferPointer(), ps->GetBufferSize()};
    p.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    p.SampleMask = UINT_MAX;
    p.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    p.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    p.RasterizerState.DepthClipEnable = TRUE;
    p.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    p.NumRenderTargets = 1;
    p.RTVFormats[0] = format;
    p.SampleDesc.Count = samples;
    return p;
}

bool Renderer::Impl::effectPass(ID3D12PipelineState* pso, ID3D12Resource* dst, D3D12_RESOURCE_STATES& dstState,
                                D3D12_CPU_DESCRIPTOR_HANDLE dstRtv, int dstW, int dstH, Constants& c, UINT srv0,
                                bool scene, UINT srv1, const D3D12_RECT* clip, UINT vertices, UINT sceneT5,
                                const StageSetup* sampler1) {
    StageSetup linearClamp;
    linearClamp.addressU = linearClamp.addressV = d3d7::TADDRESS_CLAMP;
    linearClamp.magFilter = d3d7::TFG_LINEAR;
    linearClamp.minFilter = d3d7::TFN_LINEAR;
    linearClamp.mipFilter = d3d7::TFP_NONE;
    const StageSetup& s1 = sampler1 ? *sampler1 : linearClamp;  // 3.0.24-beta.111: the grass's cards' own
    if (!makeRoom(linearClamp, s1, 0, scene ? 5 : 2)) return false;  // before the pass records anything
    placeSamples(false);
    const D3D12_GPU_DESCRIPTOR_HANDLE samplers = samplerTable(linearClamp, s1, 0);
    const D3D12_GPU_DESCRIPTOR_HANDLE textures = textureTable(srv0, srv1 == kNoSrv ? srv0 : srv1);
    transition(dst, dstState, D3D12_RESOURCE_STATE_RENDER_TARGET);
    const D3D12_VIEWPORT vp{0.0f, 0.0f, float(dstW), float(dstH), 0.0f, 1.0f};
    const D3D12_RECT whole{0, 0, dstW, dstH};
    list->OMSetRenderTargets(1, &dstRtv, FALSE, nullptr);
    list->RSSetViewports(1, &vp);
    list->RSSetScissorRects(1, clip ? clip : &whole);
    list->SetGraphicsRootSignature(root);
    list->SetPipelineState(pso);
    c.targetSize[0] = float(dstW);
    c.targetSize[1] = float(dstH);
    list->SetGraphicsRoot32BitConstants(kRootConstants, kConstantCount, &c, 0);
    list->SetGraphicsRootDescriptorTable(kRootTextures, textures);
    list->SetGraphicsRootDescriptorTable(kRootSamplers, samplers);
    if (scene)
        list->SetGraphicsRootDescriptorTable(kRootScene,
                                             sceneTable(sceneColorSrv, sceneDepthSrv, sceneColorSrv, sceneT5));
    list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    list->DrawInstanced(vertices, 1, 0, 0);
    boundPipeline = nullptr;  // the next draws bind everything again
    boundTextures = boundSamplers = ~0ull;
    pass = kPassNone;
    return true;
}

void Renderer::Impl::releaseAo() {
    Slot& s = slots[slot];  // what the open list recorded may still read them
    for (ID3D12Resource*& r : aoTarget) {
        if (r) s.garbage.push_back(r);
        r = nullptr;
    }
    if (aoDepth) s.garbage.push_back(aoDepth);  // 3.0.5-beta.21
    aoDepth = nullptr;
    aoWidth = aoHeight = 0;
}

// The shadows' two half-sized R8 targets and the pipelines; false when they cannot be made (logged once a size).
bool Renderer::Impl::ensureAo(int w, int h) {
    if (!aoPs || !aoBlurPs || !aoApplyPs || !aoDepthPs) return false;  // its shaders did not compile (logged)
    if (!aoPipeline) {
        D3D12_GRAPHICS_PIPELINE_STATE_DESC p = fullScreenPipeline(root, presentVs, aoPs, DXGI_FORMAT_R8_UNORM, 1);
        if (FAILED(device->CreateGraphicsPipelineState(&p, __uuidof(ID3D12PipelineState),
                                                       reinterpret_cast<void**>(&aoPipeline))))
            aoPipeline = nullptr;
        p = fullScreenPipeline(root, presentVs, aoBlurPs, DXGI_FORMAT_R8_UNORM, 1);
        if (FAILED(device->CreateGraphicsPipelineState(&p, __uuidof(ID3D12PipelineState),
                                                       reinterpret_cast<void**>(&aoBlurPipeline))))
            aoBlurPipeline = nullptr;
        p = fullScreenPipeline(root, presentVs, aoDepthPs, DXGI_FORMAT_R32_FLOAT, 1);  // 3.0.5-beta.21
        if (FAILED(device->CreateGraphicsPipelineState(&p, __uuidof(ID3D12PipelineState),
                                                       reinterpret_cast<void**>(&aoDepthPipeline))))
            aoDepthPipeline = nullptr;
        if (!aoPipeline || !aoBlurPipeline || !aoDepthPipeline) {
            LOG_ERROR("shadows: their pipelines failed: they stay off");
            return false;
        }
    }
    // 0.39.3: a quarter of a big world's size (4K: 0.65 ms a frame at half) - its blur evens it out.
    const int div = w >= 3000 ? 4 : 2;
    const int aw = std::max(1, (w + div - 1) / div), ah = std::max(1, (h + div - 1) / div);
    if (aoTarget[0] && aw == aoWidth && ah == aoHeight) return true;
    if (aoFailed && aw == aoWidth && ah == aoHeight) return false;
    releaseAo();
    aoWidth = aw;
    aoHeight = ah;
    aoFailed = true;
    D3D12_CLEAR_VALUE open{};
    open.Format = DXGI_FORMAT_R8_UNORM;
    open.Color[0] = 1.0f;
    for (int i = 0; i < 2; ++i) {
        aoTarget[i] = createTexture2D(device, aw, ah, 1, DXGI_FORMAT_R8_UNORM, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET,
                                      D3D12_RESOURCE_STATE_RENDER_TARGET, &open);
        aoState[i] = D3D12_RESOURCE_STATE_RENDER_TARGET;
        if (!aoTarget[i]) {
            LOG_ERROR("shadows: no video memory for them at %dx%d: they stay off at this size", aw, ah);
            releaseAo();
            aoWidth = aw;  // remembered as failed
            aoHeight = ah;
            return false;
        }
        device->CreateRenderTargetView(aoTarget[i], nullptr, rtvHandle(kRtvAo + UINT(i)));
        device->CreateShaderResourceView(aoTarget[i], nullptr, cpuSrvHandle(aoSrv[i]));
    }
    // 3.0.5-beta.21: their pixels' view depths
    D3D12_CLEAR_VALUE depthClear{};
    depthClear.Format = DXGI_FORMAT_R32_FLOAT;
    aoDepth = createTexture2D(device, aw, ah, 1, DXGI_FORMAT_R32_FLOAT, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET,
                              D3D12_RESOURCE_STATE_RENDER_TARGET, &depthClear);
    aoDepthState = D3D12_RESOURCE_STATE_RENDER_TARGET;
    if (aoDepth && aoDepthSrv == kNoSrv) aoDepthSrv = allocSrv();
    if (!aoDepth || aoDepthSrv == kNoSrv) {
        LOG_ERROR("shadows: no video memory for their depths at %dx%d: they stay off at this size", aw, ah);
        releaseAo();
        aoWidth = aw;  // remembered as failed
        aoHeight = ah;
        return false;
    }
    device->CreateRenderTargetView(aoDepth, nullptr, rtvHandle(kRtvAoDepth));
    device->CreateShaderResourceView(aoDepth, nullptr, cpuSrvHandle(aoDepthSrv));
    aoFailed = false;
    LOG_INFO("shadows: %dx%d, from the depth of the %dx%d world", aw, ah, w, h);
    return true;
}

// Multiplied into the target (its samples) or the world under DLSS (one sample).
ID3D12PipelineState* Renderer::Impl::aoApplyPipeline(UINT n) {
    const UINT code = n >= 8 ? 3 : n >= 4 ? 2 : n >= 2 ? 1 : 0;
    if (aoApplyPipelines[code]) return aoApplyPipelines[code];
    D3D12_GRAPHICS_PIPELINE_STATE_DESC p =
        fullScreenPipeline(root, presentVs, aoApplyPs, DXGI_FORMAT_B8G8R8A8_UNORM, 1u << code);
    D3D12_RENDER_TARGET_BLEND_DESC& b = p.BlendState.RenderTarget[0];
    b.BlendEnable = TRUE;  // the picture times the shadow
    b.SrcBlend = D3D12_BLEND_ZERO;
    b.DestBlend = D3D12_BLEND_SRC_COLOR;
    b.BlendOp = D3D12_BLEND_OP_ADD;
    b.SrcBlendAlpha = D3D12_BLEND_ZERO;
    b.DestBlendAlpha = D3D12_BLEND_ONE;
    b.BlendOpAlpha = D3D12_BLEND_OP_ADD;
    b.LogicOp = D3D12_LOGIC_OP_NOOP;
    b.RenderTargetWriteMask =
        D3D12_COLOR_WRITE_ENABLE_RED | D3D12_COLOR_WRITE_ENABLE_GREEN | D3D12_COLOR_WRITE_ENABLE_BLUE;
    if (FAILED(device->CreateGraphicsPipelineState(&p, __uuidof(ID3D12PipelineState),
                                                   reinterpret_cast<void**>(&aoApplyPipelines[code])))) {
        LOG_ERROR("shadows: the pipeline onto %u samples failed", 1u << code);
        aoApplyPipelines[code] = nullptr;
    }
    return aoApplyPipelines[code];
}

bool Renderer::Impl::applyAo() {
    aoDone = true;  // tried once a frame, whatever comes of it
    EffectTime timing(*this, kTimeAo);  // 0.39.2
    if (!ensureScene("shadows")) return true;
    const int w = sceneWidth, h = sceneHeight;
    ID3D12PipelineState* apply = aoApplyPipeline(upscale ? 1 : samples);
    if (!ensureAo(w, h) || !apply) return true;
    if (!copySceneDepth()) return false;
    Constants c{};
    const camera::Projection proj = camera::projectionFor(gameWidth, gameHeight);
    const float pv[6] = {proj.f0, proj.f1, proj.cx, proj.cy, proj.nearZ, proj.farZ};
    std::copy(pv, pv + 6, c.projection);
    c.scale = float(upscale ? worldScale : scale);
    if (upscale) {
        c.jitter[0] = jitter[0];
        c.jitter[1] = jitter[1];
    }
    c.uiPixels[0] = float(w);
    c.uiPixels[1] = float(h);
    c.uiPixels[2] = float(aoWidth);
    c.uiPixels[3] = float(aoHeight);
    // A cell of the map is ten units: the shadows reach 1.5 to 9 of them from a corner.
    c.footprint = 1.5f + 7.5f * float(std::clamp(effects.aoSize, 0, 100)) / 100.0f;
    c.sharpen = float(std::clamp(effects.aoStrength, 0, 100)) / 100.0f;
    // 3.0.5-beta.21: each of their pixels' view depth once (ao_depth_ps), read by the shadows (t0) and the blur (t1)
    if (!effectPass(aoDepthPipeline, aoDepth, aoDepthState, rtvHandle(kRtvAoDepth), aoWidth, aoHeight, c,
                    sceneDepthSrv, true))
        return false;
    transition(aoDepth, aoDepthState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    if (!effectPass(aoPipeline, aoTarget[0], aoState[0], rtvHandle(kRtvAo), aoWidth, aoHeight, c, aoDepthSrv,
                    true))
        return false;
    for (int i = 0; i < 2; ++i) {  // across, then down
        transition(aoTarget[i], aoState[i], D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        c.sourceRect[0] = i == 0 ? 1.0f : 0.0f;
        c.sourceRect[1] = i == 0 ? 0.0f : 1.0f;
        if (!effectPass(aoBlurPipeline, aoTarget[1 - i], aoState[1 - i], rtvHandle(kRtvAo + UINT(1 - i)), aoWidth,
                        aoHeight, c, aoSrv[i], true, aoDepthSrv))
            return false;
    }
    transition(aoTarget[0], aoState[0], D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    return worldPass(apply, w, h, c, aoSrv[0], false);
}

void Renderer::Impl::releaseAnime() {
    Slot& s = slots[slot];  // what the open list recorded may still read them
    for (ID3D12Resource*& r : animeTarget) {
        if (r) s.garbage.push_back(r);
        r = nullptr;
    }
    animeWidth = animeHeight = 0;
}

bool Renderer::Impl::ensureAnime(int w, int h) {
    if (!animeFlatPipeline) {
        D3D12_GRAPHICS_PIPELINE_STATE_DESC p =
            fullScreenPipeline(root, presentVs, animeFlatPs, DXGI_FORMAT_R16G16B16A16_FLOAT, 1);
        if (FAILED(device->CreateGraphicsPipelineState(&p, __uuidof(ID3D12PipelineState),
                                                       reinterpret_cast<void**>(&animeFlatPipeline)))) {
            animeFlatPipeline = nullptr;
            LOG_ERROR("the anime world: its light's pipeline failed: it stays off");
            return false;
        }
    }
    if (w == animeWidth && h == animeHeight) return !animeFailed;
    releaseAnime();
    animeWidth = w;
    animeHeight = h;
    animeFailed = true;
    for (int i = 0; i < 2; ++i) {
        animeTarget[i] = createTexture2D(device, (w + 3) / 4, (h + 3) / 4, 1, DXGI_FORMAT_R16G16B16A16_FLOAT,
                                         D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET, D3D12_RESOURCE_STATE_RENDER_TARGET,
                                         nullptr);
        animeState[i] = D3D12_RESOURCE_STATE_RENDER_TARGET;
        if (animeSrv[i] == kNoSrv) animeSrv[i] = allocSrv();
        if (!animeTarget[i] || animeSrv[i] == kNoSrv) {
            LOG_ERROR("the anime world: no video memory at %dx%d: it stays off at this size", w, h);
            releaseAnime();
            animeWidth = w;  // remembered as failed
            animeHeight = h;
            return false;
        }
        device->CreateRenderTargetView(animeTarget[i], nullptr, rtvHandle(kRtvAnime + UINT(i)));
        device->CreateShaderResourceView(animeTarget[i], nullptr, cpuSrvHandle(animeSrv[i]));
    }
    animeFailed = false;
    LOG_INFO("the anime world: %dx%d", w, h);
    return true;
}

bool Renderer::Impl::applyAnime() {
    animeDone = true;  // tried once a frame, whatever comes of it
    EffectTime timing(*this, kTimeAnime);
    const UINT n = upscale ? 1 : samples;
    const UINT code = n >= 8 ? 3 : n >= 4 ? 2 : n >= 2 ? 1 : 0;
    if (!ensureScene("the anime world") || !ensureAnime(sceneWidth, sceneHeight)) return true;
    if (!animePipelines[code]) {
        D3D12_GRAPHICS_PIPELINE_STATE_DESC p =
            fullScreenPipeline(root, presentVs, animePs, DXGI_FORMAT_B8G8R8A8_UNORM, 1u << code);
        p.BlendState.RenderTarget[0].RenderTargetWriteMask =
            D3D12_COLOR_WRITE_ENABLE_RED | D3D12_COLOR_WRITE_ENABLE_GREEN | D3D12_COLOR_WRITE_ENABLE_BLUE;
        if (FAILED(device->CreateGraphicsPipelineState(&p, __uuidof(ID3D12PipelineState),
                                                       reinterpret_cast<void**>(&animePipelines[code])))) {
            animePipelines[code] = nullptr;
            LOG_ERROR("the anime world: the pipeline onto %u samples failed", 1u << code);
            return true;
        }
    }
    if (!copySceneColor() || !copySceneDepth()) return false;
    Constants c{};
    const camera::Projection proj = camera::projectionFor(gameWidth, gameHeight);
    const float pv[6] = {proj.f0, proj.f1, proj.cx, proj.cy, proj.nearZ, proj.farZ};
    std::copy(pv, pv + 6, c.projection);
    c.scale = float(upscale ? worldScale : scale);
    c.uiPixels[0] = float(sceneWidth);
    c.uiPixels[1] = float(sceneHeight);
    c.sharpen = float(std::clamp(effects.animeLines, 0, 100)) / 100.0f;
    c.twin[0] = std::clamp(float(sceneHeight) / 1264.0f, 0.5f, 2.5f);
    c.twin[2] = camera::wideView() ? 1.0f : 0.0f;
    if (viewToWorldValid) {
        std::copy(viewToWorld, viewToWorld + 12, c.reproject);
        float toSun[3];
        if (mapSun(toSun)) {  // where the map's own light and shadows come from
            const float len = std::sqrt(toSun[0] * toSun[0] + toSun[1] * toSun[1] + toSun[2] * toSun[2]);
            for (int k = 0; k < 3; ++k) c.sourceClamp[k] = toSun[k] / std::max(len, 1e-4f);
            c.sourceClamp[3] = 1.0f;
        }
    }
    c.hole[0] = waterTime();
    c.hole[1] = effects.animeLeaves ? 1.0f : 0.0f;  // 3.0.29-beta.10
    const int w = (sceneWidth + 3) / 4, h = (sceneHeight + 3) / 4;
    for (int i = 0; i < 3; ++i) {  // sun or shade: the picture's light, its means, the light a place needs
        c.twin[1] = float(i);
        const int to = i & 1;
        if (!effectPass(animeFlatPipeline, animeTarget[to], animeState[to], rtvHandle(kRtvAnime + UINT(to)), w, h, c,
                        i ? animeSrv[1 - to] : sceneColorSrv, true))
            return false;
        transition(animeTarget[to], animeState[to], D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    }
    c.twin[1] = mapOutdoors ? 1.0f : 0.0f;
    c.hole[2] = overcastNow();  // 3.0.29-beta.18
    c.fogColor[3] = windowPics.empty() ? 0.0f : windowsLit();  // 3.0.29-beta.40: the lit glass stays as it is
    if (snowGroundShown()) tellSnowTone(snowToneNow(), c);     // 3.0.29-beta.65: the ground's snow drawn for it
    return worldPass(animePipelines[code], sceneWidth, sceneHeight, c, animeSrv[0], true);
}

// Into the target (its samples) or the world under DLSS (one sample), as it is: the colours are made in the shader.
bool Renderer::Impl::applyGrade() {
    gradeDone = true;  // tried once a frame, whatever comes of it
    EffectTime timing(*this, kTimeGrade);  // 0.39.2
    const UINT n = upscale ? 1 : samples;
    const UINT code = n >= 8 ? 3 : n >= 4 ? 2 : n >= 2 ? 1 : 0;
    if (!gradePs || !ensureScene("colour")) return true;
    if (!gradePipelines[code]) {
        D3D12_GRAPHICS_PIPELINE_STATE_DESC p =
            fullScreenPipeline(root, presentVs, gradePs, DXGI_FORMAT_B8G8R8A8_UNORM, 1u << code);
        p.BlendState.RenderTarget[0].RenderTargetWriteMask =
            D3D12_COLOR_WRITE_ENABLE_RED | D3D12_COLOR_WRITE_ENABLE_GREEN | D3D12_COLOR_WRITE_ENABLE_BLUE;
        if (FAILED(device->CreateGraphicsPipelineState(&p, __uuidof(ID3D12PipelineState),
                                                       reinterpret_cast<void**>(&gradePipelines[code])))) {
            gradePipelines[code] = nullptr;
            LOG_ERROR("colour: the pipeline onto %u samples failed", 1u << code);
            return true;
        }
    }
    if (!copySceneColor()) return false;
    Constants c{};
    c.sharpen = float(std::clamp(effects.gradeSaturation, 0, 200)) / 100.0f;
    c.footprint = float(std::clamp(effects.gradeContrast, 50, 150)) / 100.0f;
    c.twin[0] = float(std::clamp(effects.gradeBrightness, 50, 150)) / 100.0f;
    c.twin[1] = float(std::clamp(effects.gradeWarmth, 0, 100) - 50) / 50.0f;
    c.twin[2] = float(std::clamp(effects.gradeVignette, 0, 100)) / 100.0f;
    c.uiPixels[0] = float(sceneWidth);
    c.uiPixels[1] = float(sceneHeight);
    return worldPass(gradePipelines[code], sceneWidth, sceneHeight, c, sceneColorSrv, true);
}

// 3.0.27-beta.52 (core night_look): the light of the time - the clock's night, its depth and moon (2.6.19, 2.7.16,
// 2.7.18), the time of day's tint (0.74), the region's look (0.79), the winter's
night_look::Look Renderer::Impl::nightLookNow() const {
    const region_look::Look look = region_look::of(mapName, effects.regionLooks ? effects.regionLooksStrength : 0);
    // 3.0.25-beta.5 (the seasons page's 19): the winter's cool look while the snow lies. 3.0.25-beta.16 (the desktop
    // check 10.12: the white snow lilac-blue, Geffen's past Lutie's own): less where the region's own look is cold
    // (seasons::winterRoomOf), its tint to night_ps apart - whole in the shade, half on the snow's light
    const seasons::Cool cool =
        coolWanted() ? seasons::coolOf(mapYear.snow, seasons::winterRoomOf(look.tint)) : seasons::Cool{};
    return night_look::of(effects, look, cool, winterLight());
}

// 0.63: the night (night_ps) - as the colours are made, from the picture's copy into it.
bool Renderer::Impl::applyNight() {
    nightDone = true;
    crumb("night");  // 3.0.5-beta.8: a span of its own (no switch to time it for: the clock's)
    const UINT n = upscale ? 1 : samples;
    const UINT code = n >= 8 ? 3 : n >= 4 ? 2 : n >= 2 ? 1 : 0;
    if (!nightPs || !ensureScene("night")) return true;
    if (!nightPipelines[code]) {
        D3D12_GRAPHICS_PIPELINE_STATE_DESC p =
            fullScreenPipeline(root, presentVs, nightPs, DXGI_FORMAT_B8G8R8A8_UNORM, 1u << code);
        p.BlendState.RenderTarget[0].RenderTargetWriteMask =
            D3D12_COLOR_WRITE_ENABLE_RED | D3D12_COLOR_WRITE_ENABLE_GREEN | D3D12_COLOR_WRITE_ENABLE_BLUE;
        if (FAILED(device->CreateGraphicsPipelineState(&p, __uuidof(ID3D12PipelineState),
                                                       reinterpret_cast<void**>(&nightPipelines[code])))) {
            nightPipelines[code] = nullptr;
            LOG_ERROR("night: the pipeline onto %u samples failed", 1u << code);
            return true;
        }
    }
    // 2.7.20: the moon's beams on the ground of the fields and the towns - night_ps by the depth, kept to the map
    const bool beams =
        effects.moonLight && effects.moonBeams && effects.nightNow > 0 && mapOutdoors && viewToWorldValid;
    // 3.0.20-beta.48: the 3D view's sky is in the picture already - night_ps leaves it (it has its own night)
    const bool skyLaid = skyFillDone && camera::wideView();
    if (!copySceneColor() || ((beams || skyLaid) && !copySceneDepth())) return false;
    // 3.0.27-beta.52 (alb2trea by night: the sea by the horizon bluer than the sea before it): the sea past the last of
    // its bed has nothing drawn under it, as the sky has - known by the eye's way (the shaders' meetsSea), the night's
    const bool farSea = skyLaid && viewToWorldValid && waterLevelKnown && ownState.waterDrawn && ownState.seaPast;
    Constants c{};
    if (beams || farSea) {
        const camera::Projection proj = camera::projectionFor(gameWidth, gameHeight);
        const float pv[6] = {proj.f0, proj.f1, proj.cx, proj.cy, proj.nearZ, proj.farZ};
        std::copy(pv, pv + 6, c.projection);
        std::copy(viewToWorld, viewToWorld + 12, c.reproject);
        c.scale = float(upscale ? worldScale : scale);
        if (upscale) {
            c.jitter[0] = jitter[0];
            c.jitter[1] = jitter[1];
        }
    }
    if (beams) {
        c.sourceRect[1] = 1.0f;
        c.sourceRect[2] = waterTime();
    }
    const night_look::Look look = nightLookNow();
    nightTo(c, look);
    c.sourceRect[0] = flashNow();  // 0.80
    c.uiPixels[0] = float(sceneWidth);
    c.uiPixels[1] = float(sceneHeight);
    // 2.7.47: the picture before the night for the lights after it - 3.0.5-beta.20: copied by the lights' pass when it
    // has lights to draw (applyTorches), a frame without any spared the copy
    dayWanted = torchDue();
    nightLook = c;
    c.fogColor[0] = skyLaid ? 1.0f : 0.0f;  // after the look is kept: the lights' pass has other use for it
    c.fogColor[1] = look.winterLight;       // 3.0.25-beta.15: Lutie's winter light
    c.fogColor[3] = windowPics.empty() ? 0.0f : windowsLit();  // 3.0.29-beta.37: a marked town's
    std::copy(look.cool, look.cool + 3, c.sourceClamp);  // 3.0.25-beta.16: the cool look's
    if (farSea) {
        c.fogColor[2] = 1.0f;
        float level[3];  // 3.0.27-beta.58: at its end, not ours - it goes over to the waters it meets
        seaLevelsTo(level);
        c.hole[0] = level[0];
        c.hole[1] = ownState.seaRim.half[0];
        c.hole[2] = ownState.seaRim.half[1];
        c.hole[3] = farBend.from;
        c.hole[4] = farBend.k;
        c.hole[5] = level[1];
        c.hole[6] = level[2];
    }
    return worldPass(nightPipelines[code], sceneWidth, sceneHeight, c, sceneColorSrv, true);
}

// 2.7.47: the picture before the night (the copy applyNight has just made) kept in dayColor with the look night_ps
// gives it (c: its tint, the region's saturation, the lightning) - the lights give a surface its own colours from it
void Renderer::Impl::keepDay(const Constants& c) {
    if (dayFailed) return;
    if (!dayColor) {
        dayColor = createTexture2D(device, sceneWidth, sceneHeight, 1, DXGI_FORMAT_B8G8R8A8_UNORM,
                                   D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_COPY_DEST, nullptr);
        if (!dayColor) {
            LOG_ERROR("lights: no video memory for the picture before the night at %dx%d: lit in the night's colours",
                      sceneWidth, sceneHeight);
            dayFailed = true;  // until the next size
            return;
        }
        dayColorState = D3D12_RESOURCE_STATE_COPY_DEST;
        device->CreateShaderResourceView(dayColor, nullptr, cpuSrvHandle(dayColorSrv));
    }
    transition(sceneColor, sceneColorState, D3D12_RESOURCE_STATE_COPY_SOURCE);
    transition(dayColor, dayColorState, D3D12_RESOURCE_STATE_COPY_DEST);
    list->CopyResource(dayColor, sceneColor);
    transition(dayColor, dayColorState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    transition(sceneColor, sceneColorState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    std::copy(c.twin, c.twin + 3, dayTint);
    daySaturation = c.sourceRect[3];
    dayFlash = c.sourceRect[0];
    dayKept = true;
}

float Renderer::Impl::flashNow() const {
    if (!effects.storms || !effects.weather || mapWeather != weather::Kind::Rain || !nightPs) return 0.0f;
    return lightning::flash(double(const_cast<Impl*>(this)->waterTime()));
}

// 2.6.8: the steps' hold on the blades (core/trample.hpp) made into its grid and copied to its texture - grass_ps went
// through up to 64 steps at every pixel (R-9K2F6E: the grass 22 ms of an HD 6570's frame)
bool Renderer::Impl::uploadTrample() {
    if (trampleFailed) return false;
    trample::build(footTracker.steps(), float(effectSeconds()), stepLife(), trample);  // 3.0.6-beta.2
    if (trample.texels.empty()) return false;
    constexpr UINT side = UINT(trample::Grid::kSide), pitch = side * 4;  // 512: rows a multiple of 256 apart
    if (!trampleData) {
        trampleData = createTexture2D(device, int(side), int(side), 1, DXGI_FORMAT_R8G8B8A8_SNORM,
                                      D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_COPY_DEST, nullptr);
        trampleSrv = trampleData ? allocSrv() : kNoSrv;
        if (!trampleData || trampleSrv == kNoSrv) {
            LOG_ERROR("grass: no memory for the steps' grid: the blades stand where steps were");
            releaseCom(trampleData);
            trampleFailed = true;  // not tried again
            return false;
        }
        trampleState = D3D12_RESOURCE_STATE_COPY_DEST;
        device->CreateShaderResourceView(trampleData, nullptr, cpuSrvHandle(trampleSrv));
    }
    const Upload u = allocUpload(UINT64(pitch) * side, D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT);
    if (!u.cpu) return false;
    std::memcpy(u.cpu, trample.texels.data(), trample.texels.size());
    D3D12_TEXTURE_COPY_LOCATION src{}, to{};
    src.pResource = slots[slot].upload;
    src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    src.PlacedFootprint.Offset = u.offset;
    src.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R8G8B8A8_SNORM;
    src.PlacedFootprint.Footprint.Width = side;
    src.PlacedFootprint.Footprint.Height = side;
    src.PlacedFootprint.Footprint.Depth = 1;
    src.PlacedFootprint.Footprint.RowPitch = pitch;
    to.pResource = trampleData;
    to.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    transition(trampleData, trampleState, D3D12_RESOURCE_STATE_COPY_DEST);
    list->CopyTextureRegion(&to, 0, 0, 0, &src, nullptr);
    transition(trampleData, trampleState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    return true;
}

// 3.0.19-beta.33 (the owner: «кстати, я так траву в 3д и не увидел»; core/grass3d): the 3D view's grass - blades in
// the world round the eye (3.0.20-beta.47: a meadow - meadow_roots_ps, meadow_vs), over the world by their alpha
// before the characters
bool Renderer::Impl::applyGrass3d() {
    grass3dDone = true;
    useOwnCells();  // 3.0.20-beta.41: over the own ground the whole map's cells (none of the game's ground noted)
    // 3.0.27-beta.79 (F188: Aldebaran after Alberta - tufts in the air for good): a new map's first picture, none of
    // its ground known yet (setMap let the last map's go) - no grass on it. Rooted by the last map's heights it stood
    // in the air, and a tuft whose true ground a wall hid from the eye was held there from then on
    if (!ground_cells::known(groundCells)) return true;
    EffectTime timing(*this, kTimeGrass);
    if (!ensureScene("3D grass")) return true;
    // 3.0.20-beta.26 (R-PKPE9D «впечатление что трава мигает», DLSS Quality): under DLSS the blades' coverage into its
    // mask as the characters' - their history taken by the ground's motion under them, the swaying ones flickered
    ID3D12PipelineState* pso = upscale ? blendPipeline(grass3dPs, grass3dMaskPipelines, 1, "3D grass", 4, grass3dVs)
                                       : blendPipeline(grass3dPs, grass3dPipelines, samples, "3D grass", 0, grass3dVs);
    if (!pso) return true;
    if (!copySceneColor() || !copySceneDepth()) return false;
    const bool held = uploadTrample();
    const int w = sceneWidth, h = sceneHeight;
    const grass3d::Grid grid = grass3d::gridFor(effects.grassThin);
    if (!ensureGrass3dRoots(grid.side, grid.side * grid.rings)) return true;
    Constants c{};
    const camera::Projection proj = camera::projectionFor(gameWidth, gameHeight);
    const float pv[6] = {proj.f0, proj.f1, proj.cx, proj.cy, proj.nearZ, proj.farZ};
    std::copy(pv, pv + 6, c.projection);
    std::copy(viewToWorld, viewToWorld + 12, c.reproject);
    c.scale = float(upscale ? worldScale : scale);
    if (upscale) {
        c.jitter[0] = jitter[0];
        c.jitter[1] = jitter[1];
    }
    c.uiPixels[0] = float(w);
    c.uiPixels[1] = float(h);
    c.uiPixels[3] = waterLevelKnown ? waterTop + 0.05f : 1e9f;  // no blades under the water
    if (held) {
        c.footprint = 1.0f;
        c.fogColor[0] = trample.originX;
        c.fogColor[1] = trample.originZ;
        c.fogColor[2] = 1.0f / trample.cell;
        c.fogColor[3] = float(trample::Grid::kSide);
    }
    c.fogEnable = effects.anime && effects.animeLeaves ? 1u : 0u;  // 3.0.29-beta.10: grass_ps, meadow_ps
    c.twin[0] = float(grid.side);
    c.twin[1] = grid.step;
    // 3.0.20-beta.27 (the owner: «и трава не такая как вид сверху»): grass_ps's flowers - their share of the roots
    // (the map's palette for the tufts below); 3.0.20-beta.29 (R-DWKJEN: the field thin) every half unit's root as
    // beta.26's, not grass_ps's 0.65 of them
    c.twin[2] = float(std::clamp(effects.grassAmount, 0, 100)) / 100.0f;
    c.twin[3] = float(grid.rings);  // 3.0.20-beta.25
    if (effects.flowers && mapPlace.flowers >= 0) c.uiPixels[2] = 0.12f;
    c.sharpen = waterTime();
    if (windShared()) {
        c.sourceRect[2] = windNow.x * windNow.strength;
        c.sourceRect[3] = windNow.z * windNow.strength;
    }
    UINT cells = kNoSrv;
    if (ensureGroundCells()) {
        const ground_cells::Grid& g = groundCells;
        c.sourceClamp[0] = g.originX;
        c.sourceClamp[1] = g.originZ;
        c.sourceClamp[2] = 1.0f / g.side;
        c.sourceClamp[3] = float(g.width) + 1024.0f * float(g.height);
        cells = groundCellsSrv;
    }
    if (!ensureGrassCard()) return true;  // 3.0.24-beta.111: no cards' picture - no grass in the 3D view
    if (grass3dLogged != mapName) {
        grass3dLogged = mapName;
        LOG_INFO("3D grass: on %s - a meadow of cards: %u clumps round the eye in %d rings, %.1f apart at first (%.0f "
                 "each way, %.0f in all), %u crossed cards a clump near and %u further off, each root found once a "
                 "frame (%dx%d)%s",
                 mapName.c_str(), grid.clumps(), grid.rings, double(grid.step), double(grid.reachOf(0)),
                 double(grid.reach()), grass3d::kCardsNear, grass3d::kCardsFar, grid.side, grid.side * grid.rings,
                 cells != kNoSrv ? ", on the map's own ground" : "");
    }
    // 3.0.24-beta.108 (the owner 30.11: «на стебле травы мигает цвет»), 3.0.24-beta.110: the roots first, each once -
    // a texel of their picture; then held from frame to frame (meadow_hold_ps: hole 0-1 the eye the last ones were
    // found from, 2 one while they hold) - the two held pictures swapped, the last frame's read, the other held into;
    // then the tufts from it
    const float* eye = viewToWorld + 9;
    // 3.0.24-beta.127 (the owner on .126: «мигает на скале», «трава которая впереди ... когда иду»): the grid's rings
    // and their thinning from camera::grassCentre (behind: by the character - from the eye 45 off the tufts round the
    // character thinned and came back as the camera swung), the eye's when not known; hole 4-5 (the meadow's shaders)
    float centre[3] = {eye[0], eye[1], eye[2]};
    camera::grassCentre(centre[0], centre[2]);
    c.hole[4] = centre[0];
    c.hole[5] = centre[2];
    const bool hold = grass3dHoldPipeline && grass3dRootsNow && grass3dRootsLast;
    bool history = false;
    if (hold) {
        std::swap(grass3dRoots, grass3dRootsLast);
        std::swap(grass3dRootsState, grass3dRootsLastState);
        std::swap(grass3dRootsSrv, grass3dRootsLastSrv);
        device->CreateRenderTargetView(grass3dRoots, nullptr, rtvHandle(kRtvGrassRoots));
        const float dx = centre[0] - grass3dLastEye[0], dz = centre[2] - grass3dLastEye[2];
        // 3.0.24-beta.122 (the owner: «надо режче мышку водить»): a flick of the view moves the eye past 25
        history = !grass3dLastMap.empty() && grass3dLastMap == mapName && grass3dLastSide == grid.side &&
                  grass3dLastRings == grid.rings && grass3dLastStep == grid.step && dx * dx + dz * dz < 60.0f * 60.0f;
    }
    ID3D12Resource* found = hold ? grass3dRootsNow : grass3dRoots;
    D3D12_RESOURCE_STATES& foundState = hold ? grass3dRootsNowState : grass3dRootsState;
    // 3.0.25-beta.4 (the owner 9.12 «делай все» - the seasons page's 8): the winter's straw - sourceRect.x the snow
    // lying, t0 the map's cells (none on a painted road), hole 6-7 how many across and down (0: not known)
    UINT roots0 = sceneColorSrv;
    c.sourceRect[1] = autumnMeadow();  // 3.0.25-beta.7: the bright autumn's yellowing (the roots' pass's alone)
    if (const float winter = winterMeadow(); winter > 0.0f) {
        c.sourceRect[0] = winter;
        if (troddenMade() && uploadTrodden()) {
            roots0 = troddenSrv;
            c.hole[6] = float(troddenWidth);
            c.hole[7] = float(troddenHeight);
        }
    }
    const uint32_t ownBlades = c.fogEnable;
    c.fogEnable = animeWanted() ? 1u : 0u;  // 3.0.29-beta.67: the winter's straw by the light it gets (winterStraw)
    if (!effectPass(grass3dRootsPipeline, found, foundState, rtvHandle(hold ? kRtvGrassRootsNow : kRtvGrassRoots),
                    grid.side, grid.side * grid.rings, c, roots0, true, held ? trampleSrv : sceneColorSrv,
                    nullptr, 3, cells))
        return false;
    c.fogEnable = ownBlades;
    transition(found, foundState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    if (hold) {
        if (history) transition(grass3dRootsLast, grass3dRootsLastState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        c.hole[0] = grass3dLastEye[0];
        c.hole[1] = grass3dLastEye[2];
        c.hole[2] = history ? 1.0f : 0.0f;
        if (!effectPass(grass3dHoldPipeline, grass3dRoots, grass3dRootsState, rtvHandle(kRtvGrassRoots), grid.side,
                        grid.side * grid.rings, c, grass3dRootsNowSrv, false,
                        history ? grass3dRootsLastSrv : grass3dRootsNowSrv))
            return false;
        transition(grass3dRoots, grass3dRootsState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        c.hole[0] = c.hole[1] = c.hole[2] = 0.0f;
        std::copy(centre, centre + 3, grass3dLastEye);  // 3.0.24-beta.127: the centre's
        grass3dLastMap = mapName;
        grass3dLastSide = grid.side;
        grass3dLastRings = grid.rings;
        grass3dLastStep = grid.step;
    }
    // 3.0.27-beta.79 (F190): the tufts' flowers in the map's colours (flowerColour) - the yellowing above stood in
    // their place since 3.0.25-beta.7: a meadow's flowers in Payon and in Amatsu, Payon's in every bright autumn
    c.sourceRect[1] = float(std::max(mapPlace.flowers, 0));
    // 3.0.24-beta.111: the clumps' cards (meadow_vs, meadow_ps) - the cards' picture t1, sampled by s1 with its mips
    StageSetup cardSampler;
    cardSampler.addressU = cardSampler.addressV = d3d7::TADDRESS_CLAMP;
    cardSampler.magFilter = d3d7::TFG_LINEAR;
    cardSampler.minFilter = d3d7::TFN_LINEAR;
    cardSampler.mipFilter = d3d7::TFP_LINEAR;
    // 3.0.24-beta.124 (the owner: «мигает ... надо режче мышку водить»): the nearest blade each pixel shows first
    // (meadow_near_ps into its own picture, the least depth kept), then only it laid there (meadow_ps, t5, holeZ 1) -
    // the overlaps no longer by the rows' order, which turned with the view
    UINT nearest = kNoSrv;
    if (ensureGrass3dNearest(w, h)) {
        transition(grass3dNearest, grass3dNearestState, D3D12_RESOURCE_STATE_RENDER_TARGET);
        const float farAway[4] = {1e6f, 0.0f, 0.0f, 0.0f};
        list->ClearRenderTargetView(rtvHandle(kRtvGrassNearest), farAway, 0, nullptr);
        if (effectPass(grass3dNearestPipeline, grass3dNearest, grass3dNearestState, rtvHandle(kRtvGrassNearest), w, h,
                       c, grass3dRootsSrv, true, grass3dCardSrv, nullptr, grid.vertices(), kNoSrv, &cardSampler)) {
            transition(grass3dNearest, grass3dNearestState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            nearest = grass3dNearestSrv;
            grass3dNearestLaid = true;  // 3.0.24-beta.127: DLSS's motion by them too (motion_ps)
        }
    }
    (void)cells;
    c.hole[3] = nearest != kNoSrv ? 1.0f : 0.0f;
    const bool drawn = worldPass(pso, w, h, c, grass3dRootsSrv, true, grass3dCardSrv, nullptr, grid.vertices(),
                                 nearest, &cardSampler);
    c.hole[3] = 0.0f;
    return drawn;
}

// 3.0.24-beta.124: the nearest blade's picture (R32_FLOAT, the world's size) and its pipeline (meadow_vs's clumps,
// meadow_near_ps, blend MIN); false when they cannot be made - the blades laid by their order as before (logged once)
bool Renderer::Impl::ensureGrass3dNearest(int w, int h) {
    if (!grass3dNearestPs || !grass3dVs || grass3dNearestFailed) return false;
    if (!grass3dNearestPipeline) {
        D3D12_GRAPHICS_PIPELINE_STATE_DESC p = fullScreenPipeline(root, grass3dVs, grass3dNearestPs,
                                                                  DXGI_FORMAT_R32_FLOAT, 1);
        D3D12_RENDER_TARGET_BLEND_DESC& b = p.BlendState.RenderTarget[0];
        b.BlendEnable = TRUE;
        b.SrcBlend = b.DestBlend = D3D12_BLEND_ONE;
        b.BlendOp = D3D12_BLEND_OP_MIN;
        b.SrcBlendAlpha = b.DestBlendAlpha = D3D12_BLEND_ONE;
        b.BlendOpAlpha = D3D12_BLEND_OP_MIN;
        b.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_RED;
        if (FAILED(device->CreateGraphicsPipelineState(&p, __uuidof(ID3D12PipelineState),
                                                       reinterpret_cast<void**>(&grass3dNearestPipeline)))) {
            grass3dNearestPipeline = nullptr;
            grass3dNearestFailed = true;
            LOG_ERROR("3D grass: the nearest blade's pipeline failed - the blades laid by their order as before");
            return false;
        }
    }
    if (grass3dNearest && w == grass3dNearestWidth && h == grass3dNearestHeight) return true;
    discard(grass3dNearest);
    grass3dNearest = nullptr;
    D3D12_CLEAR_VALUE farAway{};
    farAway.Format = DXGI_FORMAT_R32_FLOAT;
    farAway.Color[0] = 1e6f;
    grass3dNearest = createTexture2D(device, w, h, 1, DXGI_FORMAT_R32_FLOAT, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET,
                                     D3D12_RESOURCE_STATE_RENDER_TARGET, &farAway);
    grass3dNearestState = D3D12_RESOURCE_STATE_RENDER_TARGET;
    if (grass3dNearest && grass3dNearestSrv == kNoSrv) grass3dNearestSrv = allocSrv();
    if (!grass3dNearest || grass3dNearestSrv == kNoSrv) {
        discard(grass3dNearest);
        grass3dNearest = nullptr;
        grass3dNearestFailed = true;
        LOG_ERROR("3D grass: no video memory for the nearest blade's picture at %dx%d - laid by their order", w, h);
        return false;
    }
    grass3dNearestWidth = w;
    grass3dNearestHeight = h;
    nameResource(grass3dNearest, "3D grass, the nearest blade");
    device->CreateRenderTargetView(grass3dNearest, nullptr, rtvHandle(kRtvGrassNearest));
    device->CreateShaderResourceView(grass3dNearest, nullptr, cpuSrvHandle(grass3dNearestSrv));
    LOG_INFO("3D grass: the nearest blade a pixel shows found first (%dx%d) - the overlaps no longer by the order", w,
             h);
    return true;
}

// 3.0.24-beta.111 (the owner: the 3D grass «огромные стебли, не выглядит как трава, толстые очень» - way Б): the cards'
// picture (core grass_card) and its mips, uploaded once; false when it cannot be made (logged once: no grass in the
// 3D view)
bool Renderer::Impl::ensureGrassCard() {
    if (grass3dCard) return true;
    if (grass3dCardFailed) return false;
    const std::vector<grass_card::Level> levels = grass_card::make();
    grass3dCard = createTexture2D(device, levels[0].width, levels[0].height, int(levels.size()),
                                  DXGI_FORMAT_R8G8B8A8_UNORM, D3D12_RESOURCE_FLAG_NONE,
                                  D3D12_RESOURCE_STATE_COPY_DEST, nullptr);
    if (grass3dCard && grass3dCardSrv == kNoSrv) grass3dCardSrv = allocSrv();
    if (!grass3dCard || grass3dCardSrv == kNoSrv) {
        releaseCom(grass3dCard);
        grass3dCardFailed = true;  // not tried again
        LOG_ERROR("3D grass: no video memory for its cards' picture - no grass in the 3D view");
        return false;
    }
    grass3dCardState = D3D12_RESOURCE_STATE_COPY_DEST;
    nameResource(grass3dCard, "3D grass cards' picture");
    device->CreateShaderResourceView(grass3dCard, nullptr, cpuSrvHandle(grass3dCardSrv));
    for (size_t k = 0; k < levels.size(); ++k) {
        const grass_card::Level& l = levels[k];
        const UINT rowBytes = UINT(l.width) * 4u, pitch = (rowBytes + 255u) & ~255u;
        const Upload u = allocUpload(UINT64(pitch) * UINT64(l.height), D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT);
        if (!u.cpu) {  // tried again next frame
            releaseCom(grass3dCard);
            return false;
        }
        for (int y = 0; y < l.height; ++y)
            std::memcpy(u.cpu + size_t(y) * pitch, l.rgba.data() + size_t(y) * rowBytes, rowBytes);
        D3D12_TEXTURE_COPY_LOCATION src{}, to{};
        src.pResource = slots[slot].upload;
        src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        src.PlacedFootprint.Offset = u.offset;
        src.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        src.PlacedFootprint.Footprint.Width = UINT(l.width);
        src.PlacedFootprint.Footprint.Height = UINT(l.height);
        src.PlacedFootprint.Footprint.Depth = 1;
        src.PlacedFootprint.Footprint.RowPitch = pitch;
        to.pResource = grass3dCard;
        to.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        to.SubresourceIndex = UINT(k);
        list->CopyTextureRegion(&to, 0, 0, 0, &src, nullptr);
    }
    transition(grass3dCard, grass3dCardState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    LOG_INFO("3D grass: the cards' picture %dx%d, %zu levels", levels[0].width, levels[0].height, levels.size());
    return true;
}

// 3.0.20-beta.47: the 3D view's grass's roots' picture and its pipeline; false when they cannot be made (logged
// once: no grass in the 3D view)
bool Renderer::Impl::ensureGrass3dRoots(int w, int h) {
    if (!grass3dRootsPs || grass3dRootsFailed) return false;
    if (!grass3dRootsPipeline) {
        D3D12_GRAPHICS_PIPELINE_STATE_DESC p =
            fullScreenPipeline(root, presentVs, grass3dRootsPs, DXGI_FORMAT_R32G32B32A32_FLOAT, 1);
        if (FAILED(device->CreateGraphicsPipelineState(&p, __uuidof(ID3D12PipelineState),
                                                       reinterpret_cast<void**>(&grass3dRootsPipeline)))) {
            grass3dRootsPipeline = nullptr;
            grass3dRootsFailed = true;
            LOG_ERROR("3D grass: its roots' pipeline failed - no grass in the 3D view");
            return false;
        }
    }
    if (!grass3dHoldPipeline && grass3dHoldPs) {  // 3.0.24-beta.110: none - the frame's own roots as before
        D3D12_GRAPHICS_PIPELINE_STATE_DESC p =
            fullScreenPipeline(root, presentVs, grass3dHoldPs, DXGI_FORMAT_R32G32B32A32_FLOAT, 1);
        if (FAILED(device->CreateGraphicsPipelineState(&p, __uuidof(ID3D12PipelineState),
                                                       reinterpret_cast<void**>(&grass3dHoldPipeline)))) {
            grass3dHoldPipeline = nullptr;
            releaseCom(grass3dHoldPs);  // not tried again
            LOG_ERROR("3D grass: the pipeline holding its roots failed - each frame's own as before");
        }
    }
    if (grass3dRoots && w == grass3dRootsWidth && h == grass3dRootsHeight) return true;
    discard(grass3dRoots);
    grass3dRoots = nullptr;
    discard(grass3dRootsLast);  // 3.0.24-beta.108
    grass3dRootsLast = nullptr;
    discard(grass3dRootsNow);  // 3.0.24-beta.110
    grass3dRootsNow = nullptr;
    grass3dLastMap.clear();
    grass3dRootsWidth = w;
    grass3dRootsHeight = h;
    D3D12_CLEAR_VALUE none{};
    none.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
    grass3dRoots = createTexture2D(device, w, h, 1, DXGI_FORMAT_R32G32B32A32_FLOAT,
                                   D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET, D3D12_RESOURCE_STATE_RENDER_TARGET, &none);
    grass3dRootsState = D3D12_RESOURCE_STATE_RENDER_TARGET;
    // 3.0.24-beta.108: the last frame's beside it - none (no memory for it): the roots found anew each frame as before
    grass3dRootsLast = createTexture2D(device, w, h, 1, DXGI_FORMAT_R32G32B32A32_FLOAT,
                                       D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET, D3D12_RESOURCE_STATE_RENDER_TARGET,
                                       &none);
    grass3dRootsLastState = D3D12_RESOURCE_STATE_RENDER_TARGET;
    if (grass3dRootsLast && grass3dRootsLastSrv == kNoSrv) grass3dRootsLastSrv = allocSrv();
    if (grass3dRootsLast && grass3dRootsLastSrv == kNoSrv) {
        discard(grass3dRootsLast);
        grass3dRootsLast = nullptr;
    }
    if (grass3dRootsLast) nameResource(grass3dRootsLast, "3D grass roots, the last frame's");
    // 3.0.24-beta.110: the frame's own roots, before meadow_hold_ps holds them - none: they go straight to grass3dRoots
    if (grass3dRootsLast && grass3dHoldPipeline) {
        grass3dRootsNow = createTexture2D(device, w, h, 1, DXGI_FORMAT_R32G32B32A32_FLOAT,
                                          D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET, D3D12_RESOURCE_STATE_RENDER_TARGET,
                                          &none);
        grass3dRootsNowState = D3D12_RESOURCE_STATE_RENDER_TARGET;
        if (grass3dRootsNow && grass3dRootsNowSrv == kNoSrv) grass3dRootsNowSrv = allocSrv();
        if (grass3dRootsNow && grass3dRootsNowSrv == kNoSrv) {
            discard(grass3dRootsNow);
            grass3dRootsNow = nullptr;
        }
        if (grass3dRootsNow) {
            nameResource(grass3dRootsNow, "3D grass roots, the frame's own");
            device->CreateRenderTargetView(grass3dRootsNow, nullptr, rtvHandle(kRtvGrassRootsNow));
            device->CreateShaderResourceView(grass3dRootsNow, nullptr, cpuSrvHandle(grass3dRootsNowSrv));
        }
    }
    if (grass3dRoots && grass3dRootsSrv == kNoSrv) grass3dRootsSrv = allocSrv();
    if (!grass3dRoots || grass3dRootsSrv == kNoSrv) {
        discard(grass3dRoots);
        grass3dRoots = nullptr;
        grass3dRootsFailed = true;  // not tried again
        LOG_ERROR("3D grass: no video memory for its roots at %dx%d - no grass in the 3D view", w, h);
        return false;
    }
    nameResource(grass3dRoots, "3D grass roots");
    device->CreateRenderTargetView(grass3dRoots, nullptr, rtvHandle(kRtvGrassRoots));
    device->CreateShaderResourceView(grass3dRoots, nullptr, cpuSrvHandle(grass3dRootsSrv));
    if (grass3dRootsLast)
        device->CreateShaderResourceView(grass3dRootsLast, nullptr, cpuSrvHandle(grass3dRootsLastSrv));
    return true;
}

// 0.81: grass blades from the green ground (grass_ps), trodden down where the last frame's steps are.
bool Renderer::Impl::applyGrass() {
    grassDone = true;
    EffectTime timing(*this, kTimeGrass);
    if (!ensureScene("grass")) return true;
    ID3D12PipelineState* pso = alphaPipeline(grassPs, grassPipelines, upscale ? 1 : samples, "grass");
    if (!pso) return true;
    if (!copySceneColor() || !copySceneDepth()) return false;
    const bool held = uploadTrample();  // 2.6.8: the steps' hold read from its grid, not each step at every pixel
    const int w = sceneWidth, h = sceneHeight;
    Constants c{};
    const camera::Projection proj = camera::projectionFor(gameWidth, gameHeight);
    const float pv[6] = {proj.f0, proj.f1, proj.cx, proj.cy, proj.nearZ, proj.farZ};
    std::copy(pv, pv + 6, c.projection);
    std::copy(viewToWorld, viewToWorld + 12, c.reproject);
    const float k = float(upscale ? worldScale : scale);
    c.scale = k;
    if (upscale) {
        c.jitter[0] = jitter[0];
        c.jitter[1] = jitter[1];
    }
    c.uiPixels[0] = float(w);
    c.uiPixels[1] = float(h);
    // 2.7.29: at 4K the roots on every second row - half the work; 3.0.4-beta.35: so too the grass thinned (a card weak
    // by its memory's, keep_fps's first step: EffectSettings::grassThin)
    c.uiPixels[2] = effects.grassThin ? 2.0f : float(trample::rootRows(k));
    c.uiPixels[3] = waterLevelKnown ? waterTop + 0.05f : 1e9f;  // 2.7.2: no blades under the water (grass_ps)
    if (held) {
        c.footprint = 1.0f;
        c.fogColor[0] = trample.originX;
        c.fogColor[1] = trample.originZ;
        c.fogColor[2] = 1.0f / trample.cell;
        c.fogColor[3] = float(trample::Grid::kSide);
    }
    // The longest blade: about 1.6 units at the camera's usual distance.
    // 1.16.1: Classic+ (the weaker cards) at most 16 pixels a blade - the cost goes with it (28: 1.7 times)
    c.twin[0] = std::clamp(std::round(1.6f * proj.f0 * k / 350.0f), 4.0f, remaster() ? 28.0f : 16.0f);
    c.twin[1] = 0.65f * float(std::clamp(effects.grassAmount, 0, 100)) / 100.0f;
    c.fogEnable = effects.anime && effects.animeLeaves ? 1u : 0u;  // 3.0.29-beta.10: grass_ps, meadow_ps
    c.sharpen = waterTime();
    // 1.7: flowers among the blades, dew on their tips in the morning
    if (effects.flowers && mapPlace.flowers >= 0) {
        c.twin[2] = 0.12f;  // 1.8.3: in the patches only (grass_ps)
        c.sourceRect[1] = float(mapPlace.flowers);
    }
    if (effects.dew) c.twin[3] = living::dew(minuteNow()) *
                                 (1.0f - float(std::clamp(effects.nightNow, 0, 100)) / 100.0f);
    if (windShared()) {  // 1.22: the shared wind's way times its strength
        c.sourceRect[2] = windNow.x * windNow.strength;
        c.sourceRect[3] = windNow.z * windNow.strength;
    }
    // 2.2.1: the map's ground only (sourceClamp: the cells' grid, t5 their heights) - not the decks and bridges over it
    UINT cells = kNoSrv;
    if (ensureGroundCells()) {
        const ground_cells::Grid& g = groundCells;
        c.sourceClamp[0] = g.originX;
        c.sourceClamp[1] = g.originZ;
        c.sourceClamp[2] = 1.0f / g.side;
        c.sourceClamp[3] = float(g.width) + 1024.0f * float(g.height);
        cells = groundCellsSrv;
    }
    const UINT list1 = held ? trampleSrv : sceneColorSrv;
    // 3.0.5-beta.12: first where a blade's root can stand at all - each pixel once; grass_ps reads it (t0) before
    // anything else of a root. 3.0.5-beta.16: with the roots on every second row half as tall (its row j the
    // picture's 2j); a span of its own in [debug] profile
    // 3.0.5-beta.20: under its rows the picture's 8 x 8 tiles that can reach a marked root (grass_near_ps): grass_ps
    // leaves the others' pixels at once - a town's paving, a road, the sand
    const int maskHeight = c.uiPixels[2] > 1.5f ? (h + 1) / 2 : h;
    const int tilesWide = (w + 7) / 8, tilesHigh = (h + 7) / 8;
    crumb("grass's roots");
    bool masked = ensureGrassMask(w, maskHeight, tilesWide, tilesHigh);
    if (masked) {
        const D3D12_RECT roots{0, 0, w, maskHeight};
        masked = effectPass(grassMaskPipeline, grassMask, grassMaskState, rtvHandle(kRtvGrassMask), w,
                            maskHeight + tilesHigh, c, sceneColorSrv, true, list1, &roots, 3, cells);
    }
    if (masked) {  // the tiles with a marked root, then each tile's reach - below, aside within the sway at its most
        transition(grassMask, grassMaskState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        Constants tc = c;
        const float wind = std::hypot(c.sourceRect[2], c.sourceRect[3]);
        const float sway = std::ceil((0.75f + 0.35f * wind) * c.twin[0]) + 1.0f;
        tc.reproject[0] = std::ceil(sway / 8.0f);
        tc.reproject[1] = std::floor((7.0f + sway) / 8.0f);
        tc.reproject[2] = std::floor((7.0f + c.twin[0]) / 8.0f);
        tc.reproject[3] = float(maskHeight);
        masked = effectPass(grassTilesPipeline, grassTiles, grassTilesState, rtvHandle(kRtvGrassTiles), tilesWide,
                            tilesHigh, tc, grassMaskSrv, false);
        if (masked) {
            transition(grassTiles, grassTilesState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            const D3D12_RECT reach{0, maskHeight, tilesWide, maskHeight + tilesHigh};
            masked = effectPass(grassNearPipeline, grassMask, grassMaskState, rtvHandle(kRtvGrassMask), w,
                                maskHeight + tilesHigh, tc, grassTilesSrv, false, kNoSrv, &reach);
        }
    }
    crumb(passName(kTimeGrass).words);
    if (lost) return false;
    if (!masked) return true;  // 3.0.5-beta.17: grass_ps takes its roots from the mask alone
    transition(grassMask, grassMaskState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    c.sourceRect[0] = 1.0f;
    if (!grassLogged)
        LOG_INFO("grass: on %s, blades up to %.0f pixels%s%s%s", mapName.c_str(), c.twin[0],
                 cells != kNoSrv ? ", on the map's ground only" : "",
                 c.uiPixels[2] > 1.5f ? ", their roots on every second row" : "",
                 ", the roots that can be one marked first");
    grassLogged = true;
    return worldPass(pso, w, h, c, grassMaskSrv, true, list1, nullptr, 3, cells);
}

// 3.0.5-beta.12: the grass's mask - R8 at the scene's size, its render target view and its shader view; made again
// when the size changes, the old one freed once the lists that read it have run. 3.0.5-beta.20: the tiles' reach
// in rows of its own under the mask's, and the tiles with a marked root in a texture of their own
bool Renderer::Impl::ensureGrassMask(int w, int maskRows, int tilesWide, int tilesHigh) {
    if (!grassMaskPs || !grassTilesPs || !grassNearPs) return false;
    if (!grassMaskPipeline && !grassMaskFailed) {
        ID3DBlob* shaders[3] = {grassMaskPs, grassTilesPs, grassNearPs};
        ID3D12PipelineState** made[3] = {&grassMaskPipeline, &grassTilesPipeline, &grassNearPipeline};
        for (int k = 0; k < 3 && !grassMaskFailed; ++k) {
            D3D12_GRAPHICS_PIPELINE_STATE_DESC p =
                fullScreenPipeline(root, presentVs, shaders[k], DXGI_FORMAT_R8_UNORM, 1);
            if (FAILED(device->CreateGraphicsPipelineState(&p, __uuidof(ID3D12PipelineState),
                                                           reinterpret_cast<void**>(made[k])))) {
                *made[k] = nullptr;
                grassMaskFailed = true;
                LOG_ERROR("grass: its mask's pipelines failed - no grass");
            }
        }
        if (grassMaskFailed) {
            releaseCom(grassMaskPipeline);
            releaseCom(grassTilesPipeline);
            releaseCom(grassNearPipeline);
        }
    }
    if (!grassMaskPipeline || !grassTilesPipeline || !grassNearPipeline) return false;
    if (!grassTiles || tilesWide != grassTilesWidth || tilesHigh != grassTilesHeight) {
        discard(grassTiles);
        grassTilesWidth = tilesWide;
        grassTilesHeight = tilesHigh;
        D3D12_CLEAR_VALUE none{};
        none.Format = DXGI_FORMAT_R8_UNORM;
        grassTiles = createTexture2D(device, tilesWide, tilesHigh, 1, DXGI_FORMAT_R8_UNORM,
                                     D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET, D3D12_RESOURCE_STATE_RENDER_TARGET,
                                     &none);
        grassTilesState = D3D12_RESOURCE_STATE_RENDER_TARGET;
        if (grassTiles && grassTilesSrv == kNoSrv) grassTilesSrv = allocSrv();
        if (!grassTiles || grassTilesSrv == kNoSrv) {
            discard(grassTiles);
            grassTiles = nullptr;
            LOG_ERROR("grass: no video memory for its tiles at %dx%d - no grass", tilesWide, tilesHigh);
            return false;
        }
        nameResource(grassTiles, "grass tiles");
        device->CreateRenderTargetView(grassTiles, nullptr, rtvHandle(kRtvGrassTiles));
        device->CreateShaderResourceView(grassTiles, nullptr, cpuSrvHandle(grassTilesSrv));
    }
    const int h = maskRows + tilesHigh;
    if (grassMask && w == grassMaskWidth && h == grassMaskHeight) return true;
    discard(grassMask);
    grassMask = nullptr;
    grassMaskWidth = w;
    grassMaskHeight = h;
    D3D12_CLEAR_VALUE none{};
    none.Format = DXGI_FORMAT_R8_UNORM;
    grassMask = createTexture2D(device, w, h, 1, DXGI_FORMAT_R8_UNORM, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET,
                                D3D12_RESOURCE_STATE_RENDER_TARGET, &none);
    grassMaskState = D3D12_RESOURCE_STATE_RENDER_TARGET;
    if (!grassMask) {
        LOG_ERROR("grass: no video memory for its mask at %dx%d - no grass", w, h);
        return false;
    }
    if (grassMaskSrv == kNoSrv) grassMaskSrv = allocSrv();
    if (grassMaskSrv == kNoSrv) {
        discard(grassMask);
        grassMask = nullptr;
        return false;
    }
    nameResource(grassMask, "grass mask");
    device->CreateRenderTargetView(grassMask, nullptr, rtvHandle(kRtvGrassMask));
    device->CreateShaderResourceView(grassMask, nullptr, cpuSrvHandle(grassMaskSrv));
    LOG_INFO("grass: a mask of where roots can stand, %dx%d", w, h);
    return true;
}

void Renderer::Impl::releaseSnowLight() {
    for (ID3D12Resource*& r : snowLight) {
        if (r) slots[slot].garbage.push_back(r);  // what the open list recorded may still read them
        r = nullptr;
    }
    snowLightWidth = snowLightHeight = 0;
}

// 3.0.28-beta.1 (core/snow_light): the small pictures of the light round each place, and the passes that make them
bool Renderer::Impl::ensureSnowLight(int w, int h) {
    if (w == snowLightWidth && h == snowLightHeight) return !snowLightFailed;
    releaseSnowLight();
    snowLightWidth = w;
    snowLightHeight = h;
    snowLightFailed = true;
    ID3DBlob* const code[3] = {snowLightDownPs, snowLightWidePs, snowLightPs};
    const snowlight::Size quarter = snowlight::quarterOf(w, h), wide = snowlight::wideOf(w, h);
    for (int i = 0; i < 3; ++i) {
        if (!code[i]) return false;  // did not compile (logged at the start)
        if (!snowLightPipelines[i]) {
            D3D12_GRAPHICS_PIPELINE_STATE_DESC p =
                fullScreenPipeline(root, presentVs, code[i], DXGI_FORMAT_B8G8R8A8_UNORM, 1);
            if (FAILED(device->CreateGraphicsPipelineState(&p, __uuidof(ID3D12PipelineState),
                                                           reinterpret_cast<void**>(&snowLightPipelines[i])))) {
                snowLightPipelines[i] = nullptr;
                LOG_ERROR("snow: the pipeline of its light failed - no winter's snow is drawn");
                return false;
            }
        }
        const snowlight::Size s = i == 1 ? wide : quarter;
        if (snowLightSrv[i] == kNoSrv) snowLightSrv[i] = allocSrv();
        snowLight[i] = createTexture2D(device, s.width, s.height, 1, DXGI_FORMAT_B8G8R8A8_UNORM,
                                       D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET, D3D12_RESOURCE_STATE_RENDER_TARGET,
                                       nullptr);
        snowLightState[i] = D3D12_RESOURCE_STATE_RENDER_TARGET;
        if (!snowLight[i] || snowLightSrv[i] == kNoSrv) {
            LOG_ERROR("snow: no video memory for its light's %dx%d picture - no winter's snow is drawn", s.width,
                      s.height);
            return false;
        }
        device->CreateRenderTargetView(snowLight[i], nullptr, rtvHandle(kRtvSnowLight + UINT(i)));
        device->CreateShaderResourceView(snowLight[i], nullptr, cpuSrvHandle(snowLightSrv[i]));
    }
    snowLightFailed = false;
    LOG_INFO("snow: its light from a %dx%d and a %dx%d picture of the %dx%d one", quarter.width, quarter.height,
             wide.width, wide.height, w, h);
    return true;
}

bool Renderer::Impl::makeSnowLight(int w, int h) {
    const snowlight::Size quarter = snowlight::quarterOf(w, h), wide = snowlight::wideOf(w, h);
    Constants c{};
    c.scale = float(upscale ? worldScale : scale);
    c.uiPixels[0] = float(w);
    c.uiPixels[1] = float(h);
    c.uiPixels[2] = float(quarter.width);
    c.uiPixels[3] = float(quarter.height);
    for (int i = 0; i < 3; ++i) {
        const snowlight::Size s = i == 1 ? wide : quarter;
        const UINT from = i == 0 ? sceneColorSrv : snowLightSrv[0];
        if (!effectPass(snowLightPipelines[i], snowLight[i], snowLightState[i], rtvHandle(kRtvSnowLight + UINT(i)),
                        s.width, s.height, c, from, true, i == 2 ? snowLightSrv[1] : kNoSrv))
            return false;
        transition(snowLight[i], snowLightState[i], D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    }
    return true;
}

// 1.7: the living world's ground (ground_life_ps) - sand drifting over the desert, snow glittering, the walls of a damp
// cave glistening - blended over, before the characters.
bool Renderer::Impl::applyGroundLife() {
    groundLifeDone = true;
    EffectTime timing(*this, kTimeGroundLife);  // 3.0.24-beta.53 (item 13): its own cost for keep_fps
    if (!ensureScene("living ground")) return true;
    ID3D12PipelineState* pso = alphaPipeline(groundLifePs, groundLifePipelines, upscale ? 1 : samples, "living ground");
    if (!pso) return true;
    if (!copySceneColor() || !copySceneDepth()) return false;
    const int w = sceneWidth, h = sceneHeight;
    Constants c{};
    const camera::Projection proj = camera::projectionFor(gameWidth, gameHeight);
    const float pv[6] = {proj.f0, proj.f1, proj.cx, proj.cy, proj.nearZ, proj.farZ};
    std::copy(pv, pv + 6, c.projection);
    std::copy(viewToWorld, viewToWorld + 12, c.reproject);
    c.scale = float(upscale ? worldScale : scale);
    if (upscale) {
        c.jitter[0] = jitter[0];
        c.jitter[1] = jitter[1];
    }
    c.uiPixels[0] = float(w);
    c.uiPixels[1] = float(h);
    c.twin[0] = effects.sandDrift && mapPlace.sand ? 1.0f : 0.0f;
    c.twin[2] = effects.wetWalls && mapPlace.cave ? 1.0f : 0.0f;
    if (seasonsShown()) {  // 1.20; 2.4: the snow and the grass each a box of its own, autumn's leaves gone (.y 0)
        // 3.0.25-beta.5: the snowfall's on it; 3.0.28-beta.1: lit by its small pictures
        c.sourceRect[0] = effects.seasonSnow && yearShown().snow > 0.0f && ensureSnowLight(w, h) ? yearShown().snow
                                                                                                 : 0.0f;
        c.sourceRect[2] = effects.seasonGrass ? mapYear.dry : 0.0f;
        c.sourceRect[3] = effects.seasonGrass ? mapYear.lush : 0.0f;
    }
    // 3.0.25-beta.11 (the desktop check 9.12: Izlude's sea white): no snow under the water - its line the grass's
    // (core water::snowWaterLine); .y set with the snow alone
    if (c.sourceRect[0] > 0.0f) {
        c.sourceRect[1] = water::snowWaterLine(waterLevelKnown, waterTop);
        // 3.0.27-beta.34 (TestHD 18.12 over Izlude on .33: the far land past some way off green, white with
        // [view3d] world_bend 0): the bend of the far land (farBend, this picture's; core own_ground::bendDrop) for the
        // snow to measure that line on the land as it lies (the shaders' unbentY) - its k by the axes' y, the
        // world's places the shader's (targetSize: none of ground_life_ps's own)
        if (farBend.k > 0.0f && camera::wideView()) {  // (set as the own ground is made: kept from the 3D view)
            const map::Axes axes = mapWorld.axes().known() ? mapWorld.axes() : map::Axes{1, 1, 1};
            c.targetSize[0] = farBend.from;
            c.targetSize[1] = farBend.k * float(axes.y);
        }
        if (waterLevelKnown && snowLineToldFor != mapName) {
            snowLineToldFor = mapName;
            LOG_INFO("snow: none under %s's water - its line %.2f (up is -y)", mapName.c_str(),
                     double(c.sourceRect[1]));
        }
    }
    if (rainWetShown()) c.sourceClamp[2] = 1.0f;
    // 3.0.25-beta.5 (the seasons page's 5): the thaw's wet ground, its puddles - as the rain's
    if (seasonsShown() && effects.seasonDrifts) c.sourceClamp[2] = std::max(c.sourceClamp[2], mapYear.wet);
    if (windShared()) {  // 1.22: the sand drifts the shared wind's way
        c.uiPixels[2] = windNow.x;
        c.uiPixels[3] = windNow.z;
    }
    c.sharpen = waterTime();
    // 3.0.25-beta.3: the trodden paths - t1 their cells (the tread, the ground's height), twin.y on, twin.w a cell's
    // side, sourceClamp.xy the cells across and down. 3.0.25-beta.4: twin.y the ways shown (groundWays) - the winter's
    // roads and paths under its snow too
    UINT paths = kNoSrv;
    const int ways = groundWays();
    if (ways && uploadTrodden()) {
        paths = troddenSrv;
        c.twin[1] = float(ways);
        c.twin[3] = trodden::kCellSide;
        c.sourceClamp[0] = float(troddenWidth);
        c.sourceClamp[1] = float(troddenHeight);
    }
    // 3.0.27-beta.51 (F87): the ground's own hold of the snow (core/snow_hold), t0
    const bool hold = snowHoldWanted() && uploadSnowHold();
    if (hold) tellSnowHold(*mapWorld.snowHold(), c);
    if (c.sourceRect[0] > 0.0f) tellSnowTone(snowToneNow(), c);  // 3.0.29-beta.65
    // 3.0.25-beta.15 (the owner 10.12 «при загрузке кстати более белее и потом становится серее»): the map's cells
    // come 2-3.5 s after it shows (MapWorld's bare cells first) - its roads, roofs and paths were none until then,
    // all at once after; now eased in from their coming (sourceClamp.w, core trodden::WaysClock)
    c.sourceClamp[3] = waysClock.at(paths != kNoSrv, wallSeconds());
    // 3.0.25-beta.35 (the owner 11.12 on the drifts page /docs/snow-drifts/): the winter's drifts (core snowdrifts) -
    // holeX by the walls, holeY round the posts (their heights by the winter and season_drift_height), holeH the
    // wind's ripples, holeZ the roads' kind, holeF the winter's depth, holeG and holeUy the map's wind; fogColor the
    // way to the sun (w 1: known), the drifts' slopes lit by it
    if (c.sourceRect[0] > 0.0f) {
        const bool cells = (ways & 16) && paths != kNoSrv;
        const snowdrifts::Look d =
            snowdrifts::lookOf(cells && effects.seasonSnowdrifts, cells && effects.seasonDriftPosts,
                               effects.seasonSnowRipples, cells ? effects.seasonRoadSnow : 0, effects.seasonDriftHeight,
                               c.sourceRect[0], snowdrifts::windOf(mapName), effects.seasonRoadRipples);
        // 3.0.25-beta.44 (the owner 11.12 «1», «и 2»): the ripples wait for the map's cells, eased in with the ways
        // (holeH); over the packed roads and paths too when chosen (holeUz)
        const float ripples = snowdrifts::ripplesNow(d.ripples, winterWays(), troddenFailed, c.sourceClamp[3]);
        const float hole[8] = {d.walls, d.posts, ripples, d.road, d.windX, d.windZ, d.roadRipples, d.deep};
        std::copy(hole, hole + 8, c.hole);
        float toSun[3];
        if (mapSun(toSun)) {
            std::copy(toSun, toSun + 3, c.fogColor);
            c.fogColor[3] = 1.0f;
        }
        // 3.0.25-beta.36: told once the cells came (11.12 prt_fild08 told «by the walls 0.00» before them), again
        // when the parts on change (a setting, the sun coming known). 3.0.25-beta.37 (.36 still told «0.00» first):
        // waiting by the parts wanting them - groundWays is 0 until the trodden worker's cells are made
        const bool waiting = winterWays() && driftCells() && !troddenFailed && !cells;
        const int told = snowdrifts::toldOf(d, waiting, c.fogColor[3] > 0.0f);
        if (!waiting && told == 0) driftsTold = 0;
        if (told != 0 && (told != driftsTold || driftsToldFor != mapName)) {
            driftsToldFor = mapName;
            driftsTold = told;
            LOG_INFO("snowdrifts: on %s - by the walls %.2f, round the posts %.2f, ripples %.2f%s, the roads %s; "
                     "the wind toward x %.2f, z %.2f; the sun %s",
                     mapName.c_str(), double(d.walls), double(d.posts), double(d.ripples),
                     d.roadRipples > 0.0f ? " (on the roads too)" : "",
                     d.road == 1.0f ? "sunk" : d.road == 2.0f ? "with banks" : "as they were", double(d.windX),
                     double(d.windZ), c.fogColor[3] > 0.0f ? "the map's" : "not known (from above)");
        }
    }
    // 3.0.25-beta.41 (the owner 11.12 «да, ёлку оставь зелёной»): Lutie's tree left as the game paints it (its own
    // snow on its branches) - its trunk's foot in the world and its size in stage0.xy, stage1.xy as floats (the pass
    // reads no draw state; core holiday::crownAt its cone)
    float tree[4];
    if (c.sourceRect[0] > 0.0f &&
        holiday::treeInWorld(holiday::treeOn(mapName, holidayTreeShown()), mapWorld.axes(), tree)) {
        std::memcpy(&c.stage0[0], &tree[0], 4);
        std::memcpy(&c.stage0[1], &tree[1], 4);
        std::memcpy(&c.stage1[0], &tree[2], 4);
        std::memcpy(&c.stage1[1], &tree[3], 4);
        if (treeGreenToldFor != mapName) {
            treeGreenToldFor = mapName;
            LOG_INFO("snow: none on Lutie's tree on %s - its trunk's foot at %.1f, %.1f, %.1f in the world, its size "
                     "%.2f%s",
                     mapName.c_str(), double(tree[0]), double(tree[2]), double(tree[1]), double(tree[3]), "");
        }
    }
    if (waysClock.cameNow)
        LOG_INFO("living ground: %s's %s from now - the cells came %.1f s after the map showed", mapName.c_str(),
                 c.sourceRect[0] > 0.0f ? "roads, roofs and paths under the snow" : "trodden paths",
                 waysClock.cameAfter);
    if (!groundLifeLogged)
        LOG_INFO("living ground: on %s (%s%s%s%s), the snow %.2f%s%s%s", mapName.c_str(),
                 c.twin[0] > 0.0f   ? "sand"
                 : c.twin[2] > 0.0f ? "damp walls"
                                    : "nothing of its own",
                 seasonsShown() ? ", the season" : "",
                 rainWetShown()             ? ", wet in the rain"
                 : c.sourceClamp[2] > 0.0f ? ", the thaw's wet ground"
                                            : "",
                 (ways & 1) && paths != kNoSrv ? ", the trodden paths" : "", double(c.sourceRect[0]),
                 (ways & 2) && paths != kNoSrv ? ", its roads packed" : "",
                 (ways & 4) && paths != kNoSrv ? ", the paths trodden in it" : "",
                 (ways & 8) && paths != kNoSrv ? ", the roofs white" : "");  // 3.0.25-beta.6
    groundLifeLogged = true;
    const bool lit = c.sourceRect[0] > 0.0f;
    if (lit && !makeSnowLight(w, h)) return false;
    return worldPass(pso, w, h, c, hold ? snowHoldSrv : sceneColorSrv, true, paths, nullptr, 3,
                     lit ? snowLightSrv[2] : kNoSrv);
}

// 3.0.25-beta.3: the map's trodden paths (trodden_worker) onto the card once made - RG32F a .gat cell, the tread and
// the ground's height - in this frame's list. 3.0.25-beta.35: RGBA32F - the drifts third, the posts' heaps fourth
bool Renderer::Impl::uploadTrodden() {
    const TroddenWorker::Made* m = trodden.made();
    if (!m || m->texels.empty() || troddenFailed) return false;
    const int w = m->mask.w, h = m->mask.h;
    if (!trodden.fresh() && troddenData && w == troddenWidth && h == troddenHeight) return true;
    if (m->texels.size() != size_t(w) * size_t(h) * 4) return false;  // 3.0.25-beta.35: four floats a cell
    if (!uploadCells(troddenData, troddenState, troddenSrv, troddenWidth, troddenHeight, m->texels.data(), w, h,
                     "trodden paths")) {
        troddenFailed = !troddenData;  // no video memory for it: not tried again
        return false;
    }
    trodden.uploaded();
    LOG_INFO("trodden paths: %s's %dx%d cells on the card", mapName.c_str(), w, h);
    return true;
}

bool Renderer::Impl::uploadSnowHold() {
    const snowhold::Map* m = mapWorld.snowHold();
    if (!m || snowHoldFailed) return false;
    if (snowHoldData && snowHoldKey == mapWorld.snowHoldKey()) return true;
    if (m->texels.size() != size_t(m->stride) * size_t(m->rows) * 4) return false;
    // 3.0.28-beta.47: some 5 MB - not in the picture the world was taken from its reader in, nor in the next, the
    // ground's first pieces' (the snow as it was before the map was read; the map read again: at once)
    if (mapPictures > 1 && snowHoldOf != mapName && ownState.takenIn > 1 && mapPictures <= ownState.takenIn + 1)
        return false;
    LARGE_INTEGER from;
    QueryPerformanceCounter(&from);
    if (!uploadCells(snowHoldData, snowHoldState, snowHoldSrv, snowHoldWidth, snowHoldHeight, m->texels.data(),
                     m->stride, m->rows, "snow hold")) {
        snowHoldFailed = !snowHoldData;
        return false;
    }
    snowHoldKey = mapWorld.snowHoldKey();
    snowHoldOf = mapName;
    LOG_INFO("snow: %s's ground's hold of it on the card, %dx%d cells, the land's past it %dx%d, %.1f ms",
             mapName.c_str(), m->width, m->height, m->landWidth, m->landHeight, msSince(from));
    return true;
}

bool Renderer::Impl::uploadCells(ID3D12Resource*& data, D3D12_RESOURCE_STATES& state, UINT& srv, int& width,
                                 int& height, const float* texels, int w, int h, const char* what) {
    if (!makeCells(data, state, srv, width, height, w, h, what)) return false;
    if (!putCells(data, state, w, texels, 0, h)) return false;
    transition(data, state, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    return true;
}

bool Renderer::Impl::makeCells(ID3D12Resource*& data, D3D12_RESOURCE_STATES& state, UINT& srv, int& width, int& height,
                               int w, int h, const char* what) {
    if (data && w == width && h == height) return true;
    discard(data);
    data = createTexture2D(device, w, h, 1, DXGI_FORMAT_R32G32B32A32_FLOAT, D3D12_RESOURCE_FLAG_NONE,
                           D3D12_RESOURCE_STATE_COPY_DEST, nullptr);
    if (data && srv == kNoSrv) srv = allocSrv();
    if (!data || srv == kNoSrv) {
        LOG_ERROR("%s: no video memory for %s's %dx%d cells - none drawn", what, mapName.c_str(), w, h);
        releaseCom(data);
        return false;
    }
    state = D3D12_RESOURCE_STATE_COPY_DEST;
    width = w;
    height = h;
    nameResource(data, what);
    device->CreateShaderResourceView(data, nullptr, cpuSrvHandle(srv));
    return true;
}

bool Renderer::Impl::putCells(ID3D12Resource* data, D3D12_RESOURCE_STATES& state, int width, const float* texels,
                              int row, int rows) {
    const size_t bytes = size_t(width) * 16;
    return putRows(data, state, DXGI_FORMAT_R32G32B32A32_FLOAT, width, row, rows, [&](uint8_t* to, size_t pitch) {
        for (int y = 0; y < rows; ++y)
            std::memcpy(to + size_t(y) * pitch, texels + size_t(row + y) * size_t(width) * 4, bytes);
    });
}

bool Renderer::Impl::putRows(ID3D12Resource* into, D3D12_RESOURCE_STATES& state, DXGI_FORMAT format, int width,
                             int row, int rows, const std::function<void(uint8_t* to, size_t pitch)>& fill) {
    const UINT texel = format == DXGI_FORMAT_R32G32B32A32_FLOAT ? 16 : 4;
    const UINT pitch = (UINT(width) * texel + D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1) &
                       ~UINT(D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1);
    const Upload u = allocUpload(UINT64(pitch) * UINT64(rows), D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT);
    if (!u.cpu) return false;
    fill(u.cpu, pitch);
    D3D12_TEXTURE_COPY_LOCATION src{}, to{};
    src.pResource = slots[slot].upload;
    src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    src.PlacedFootprint.Offset = u.offset;
    src.PlacedFootprint.Footprint.Format = format;
    src.PlacedFootprint.Footprint.Width = UINT(width);
    src.PlacedFootprint.Footprint.Height = UINT(rows);
    src.PlacedFootprint.Footprint.Depth = 1;
    src.PlacedFootprint.Footprint.RowPitch = pitch;
    to.pResource = into;
    to.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    transition(into, state, D3D12_RESOURCE_STATE_COPY_DEST);
    list->CopyTextureRegion(&to, 0, UINT(row), 0, &src, nullptr);
    return true;
}

// 0.80: the steps the characters left - prints in the snow and the sand, dust on dry ground - onto the ground.
bool Renderer::Impl::applySteps() {
    stepsDone = true;
    EffectTime timing(*this, kTimeSteps);  // 3.0.5-beta.8: its own span (R-XCHNKD: 3.9 ms under «the game's interface»)
    const int kind = stepKind();
    const std::deque<footsteps::Step>& steps = footTracker.steps();
    if (steps.empty() || !viewToWorldValid || !ensureScene("footprints")) return true;
    // 3.0.5-beta.9 (R-VMPQKX): the screen's tiles each with the steps that may show in it (core/step_tiles.hpp) -
    // steps_ps goes through its pixel's tile's steps alone, only where any shows (the scissor)
    const int w = sceneWidth, h = sceneHeight;
    const camera::Projection proj = camera::projectionFor(gameWidth, gameHeight);
    step_tiles::View view;
    std::copy(viewToWorld, viewToWorld + 12, view.viewToWorld);
    view.f0 = proj.f0;
    view.f1 = proj.f1;
    view.cx = proj.cx;
    view.cy = proj.cy;
    view.nearZ = proj.nearZ;
    view.scale = float(upscale ? worldScale : scale);
    view.jitterX = upscale ? jitter[0] : 0.0f;
    view.jitterY = upscale ? jitter[1] : 0.0f;
    view.width = w;
    view.height = h;
    const step_tiles::Tiles tiles = step_tiles::build(steps, view);
    if (tiles.empty()) return true;  // none on the screen
    ID3D12PipelineState* pso = alphaPipeline(stepsPs, stepsPipelines, upscale ? 1 : samples, "footprints");
    if (!pso) return true;
    if (!stepsData) {
        stepsData = createTexture2D(device, step_tiles::kTexelsPerRow, 1 + step_tiles::kMaxRows, 1,
                                    DXGI_FORMAT_R32G32B32A32_FLOAT, D3D12_RESOURCE_FLAG_NONE,
                                    D3D12_RESOURCE_STATE_COPY_DEST, nullptr);
        stepsDataSrv = stepsData ? allocSrv() : kNoSrv;
        if (!stepsData || stepsDataSrv == kNoSrv) {
            LOG_ERROR("footprints: no memory for their list: none");
            releaseCom(stepsData);
            releaseCom(stepsPs);
            return true;
        }
        stepsDataState = D3D12_RESOURCE_STATE_COPY_DEST;
        device->CreateShaderResourceView(stepsData, nullptr, cpuSrvHandle(stepsDataSrv));
    }
    const UINT pitch = UINT(step_tiles::kTexelsPerRow * 4 * sizeof(float));  // 2048: a multiple of 256
    const UINT rows = UINT(1 + tiles.rows);
    const Upload u = allocUpload(size_t(pitch) * rows, D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT);
    if (!u.cpu) return true;
    const size_t n =  // 3.0.6-beta.2: the steps' clock, never round
        step_tiles::fill(steps, float(effectSeconds()), stepLife(), tiles, reinterpret_cast<float*>(u.cpu));
    D3D12_TEXTURE_COPY_LOCATION src{}, to{};
    src.pResource = slots[slot].upload;
    src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    src.PlacedFootprint.Offset = u.offset;
    src.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
    src.PlacedFootprint.Footprint.Width = UINT(step_tiles::kTexelsPerRow);
    src.PlacedFootprint.Footprint.Height = rows;
    src.PlacedFootprint.Footprint.Depth = 1;
    src.PlacedFootprint.Footprint.RowPitch = pitch;
    to.pResource = stepsData;
    to.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    if (!copySceneDepth()) return false;
    transition(stepsData, stepsDataState, D3D12_RESOURCE_STATE_COPY_DEST);
    list->CopyTextureRegion(&to, 0, 0, 0, &src, nullptr);
    transition(stepsData, stepsDataState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    Constants c{};
    const float pv[6] = {proj.f0, proj.f1, proj.cx, proj.cy, proj.nearZ, proj.farZ};
    std::copy(pv, pv + 6, c.projection);
    std::copy(viewToWorld, viewToWorld + 12, c.reproject);
    c.scale = float(upscale ? worldScale : scale);
    if (upscale) {
        c.jitter[0] = jitter[0];
        c.jitter[1] = jitter[1];
    }
    c.uiPixels[0] = float(w);
    c.uiPixels[1] = float(h);
    c.footprint = float(n);
    c.twin[0] = float(kind);
    c.twin[1] = float(tiles.columns);  // twinY by twinW tiles
    c.twin[2] = float(tiles.rows);
    if (kind == 1 && winterSnowLies()) c.sourceRect[0] = yearShown().snow;  // 3.0.25-beta.4: where the winter's lies
    if (!stepsLogged)
        LOG_INFO("footprints: %s on %s (tiles of %d pixels, %dx%d)", kind == 1 ? "in the snow"
                                                                     : kind == 2 ? "in the sand"
                                                                                 : "dust",
                 mapName.c_str(), step_tiles::kTile, tiles.columns, tiles.rows);
    stepsLogged = true;
    const UINT list1 = stepsDataSrv;
    const D3D12_RECT clip{tiles.x0, tiles.y0, tiles.x1, tiles.y1};
    return worldPass(pso, w, h, c, sceneColorSrv, true, list1, &clip);
}

void Renderer::Impl::releaseBloom() {
    Slot& s = slots[slot];  // what the open list recorded may still read them
    for (ID3D12Resource*& r : bloomTarget) {
        if (r) s.garbage.push_back(r);
        r = nullptr;
    }
    bloomWidth = bloomHeight = 0;
}

// 0.78: the bright parts at a quarter of the size, blurred twice each way, added (2.6.11: the filmic curve gone).
bool Renderer::Impl::applyBloom() {
    bloomDone = true;
    EffectTime timing(*this, kTimeBloom);
    const UINT n = upscale ? 1 : samples;
    const UINT code = n >= 8 ? 3 : n >= 4 ? 2 : n >= 2 ? 1 : 0;
    if (!ensureScene("bloom")) return true;
    const int w = sceneWidth, h = sceneHeight;
    if (!bloomDownPipeline) {
        D3D12_GRAPHICS_PIPELINE_STATE_DESC p =
            fullScreenPipeline(root, presentVs, bloomDownPs, DXGI_FORMAT_B8G8R8A8_UNORM, 1);
        if (FAILED(device->CreateGraphicsPipelineState(&p, __uuidof(ID3D12PipelineState),
                                                       reinterpret_cast<void**>(&bloomDownPipeline))))
            bloomDownPipeline = nullptr;
        p = fullScreenPipeline(root, presentVs, dofBlurPs, DXGI_FORMAT_B8G8R8A8_UNORM, 1);
        if (FAILED(device->CreateGraphicsPipelineState(&p, __uuidof(ID3D12PipelineState),
                                                       reinterpret_cast<void**>(&bloomBlurPipeline))))
            bloomBlurPipeline = nullptr;
        if (!bloomDownPipeline || !bloomBlurPipeline) {
            LOG_ERROR("bloom: its pipelines failed: it stays off");
            releaseCom(bloomDownPs);
            return true;
        }
    }
    if (!bloomApplyPipelines[code]) {
        D3D12_GRAPHICS_PIPELINE_STATE_DESC p =
            fullScreenPipeline(root, presentVs, bloomApplyPs, DXGI_FORMAT_B8G8R8A8_UNORM, 1u << code);
        p.BlendState.RenderTarget[0].RenderTargetWriteMask =
            D3D12_COLOR_WRITE_ENABLE_RED | D3D12_COLOR_WRITE_ENABLE_GREEN | D3D12_COLOR_WRITE_ENABLE_BLUE;
        if (FAILED(device->CreateGraphicsPipelineState(&p, __uuidof(ID3D12PipelineState),
                                                       reinterpret_cast<void**>(&bloomApplyPipelines[code])))) {
            bloomApplyPipelines[code] = nullptr;
            LOG_ERROR("bloom: the pipeline onto %u samples failed", 1u << code);
            return true;
        }
    }
    const int qw = std::max(1, (w + 3) / 4), qh = std::max(1, (h + 3) / 4);
    if (!bloomTarget[0] || qw != bloomWidth || qh != bloomHeight) {
        if (bloomFailed && qw == bloomWidth && qh == bloomHeight) return true;
        releaseBloom();
        bloomWidth = qw;
        bloomHeight = qh;
        bloomFailed = true;
        for (int i = 0; i < 2; ++i) {
            bloomTarget[i] = createTexture2D(device, qw, qh, 1, DXGI_FORMAT_B8G8R8A8_UNORM,
                                             D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET,
                                             D3D12_RESOURCE_STATE_RENDER_TARGET, nullptr);
            bloomState[i] = D3D12_RESOURCE_STATE_RENDER_TARGET;
            if (!bloomTarget[i]) {
                LOG_ERROR("bloom: no video memory at %dx%d: it stays off at this size", qw, qh);
                releaseBloom();
                bloomWidth = qw;
                bloomHeight = qh;
                return true;
            }
            device->CreateRenderTargetView(bloomTarget[i], nullptr, rtvHandle(kRtvBloom + UINT(i)));
            device->CreateShaderResourceView(bloomTarget[i], nullptr, cpuSrvHandle(bloomSrv[i]));
        }
        bloomFailed = false;
    }
    if (!copySceneColor()) return false;
    Constants c{};
    c.uiPixels[0] = float(w);
    c.uiPixels[1] = float(h);
    c.uiPixels[2] = float(qw);
    c.uiPixels[3] = float(qh);
    // The bright parts: over this. 0.83.1: was 0.72 and 1.4 times - a light paved square (Prontera's) bloomed whole
    // and went white; now only what is near white glows, and less.
    c.footprint = 0.88f;
    const bool bloom = effects.bloom && effects.bloomStrength > 0;
    c.sharpen = bloom ? 0.6f * float(std::clamp(effects.bloomStrength, 0, 200)) / 100.0f : 0.0f;
    c.twin[3] = mapFadeNow();
    if (bloom) {
        if (!effectPass(bloomDownPipeline, bloomTarget[0], bloomState[0], rtvHandle(kRtvBloom), qw, qh, c,
                        sceneColorSrv, true))
            return false;
        for (int k = 0; k < 4; ++k) {  // across, down, then again twice as wide
            const int i = k % 2;
            transition(bloomTarget[i], bloomState[i], D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            c.sourceRect[0] = i == 0 ? float(1 + k / 2) : 0.0f;
            c.sourceRect[1] = i == 0 ? 0.0f : float(1 + k / 2);
            const D3D12_CPU_DESCRIPTOR_HANDLE rtv = rtvHandle(kRtvBloom + UINT(1 - i));
            if (!effectPass(bloomBlurPipeline, bloomTarget[1 - i], bloomState[1 - i], rtv, qw, qh, c, bloomSrv[i],
                            true))
                return false;
        }
    }
    transition(bloomTarget[0], bloomState[0], D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    return worldPass(bloomApplyPipelines[code], w, h, c, bloomSrv[0], true);
}

bool Renderer::Impl::applyUnderBlended() {
    // 1.9: before the soft shadows. 3.0.29-beta.43: each its own span in the log (timed)
    if (seamsDue() && !timed(kCpuSeams, &Impl::applySeams)) return false;
    if (aoDue() && !timed(kCpuUnder, &Impl::applyAo)) return false;
    if (groundLifeDue() && !timed(kCpuUnder, &Impl::applyGroundLife)) return false;  // 1.7: under the grass
    // 3.0.20-beta.50 (a trial): the 3D view's real shadows over the world drawn so far - before the sky and the grass
    // (its blades take the ground's colour), before the characters
    if (sunShadowsDue() && !timed(kCpuUnder, &Impl::applySunShadows)) return false;
    // 3.0.20-beta.48: the 3D view's sky where nothing is drawn, before the world's blended draws - an effect, an item,
    // a blade of grass against it stays over it
    if (skyFillDue() && !timed(kCpuUnder, &Impl::applySkyFill)) return false;
    if (grassDue() && !timed(kCpuGrass, &Impl::applyGrass)) return false;      // 0.81: the grass under the characters
    if (grass3dDue() && !timed(kCpuGrass, &Impl::applyGrass3d)) return false;  // 3.0.19-beta.33: the 3D view's
    return !animeDue() || timed(kCpuAnime, &Impl::applyAnime);                 // 3.0.29-beta.4: all of that as if drawn
}

bool Renderer::Impl::finishWorld() {
    const auto over = [this](bool (Impl::*pass)()) { return timed(kCpuOver, pass); };  // 3.0.29-beta.43
    if (!liftSmallWorld()) return false;  // 3.0.27-beta.72: no blended draw came
    endWaterTiming();  // 3.0.24-beta.42: the world's last draws were its water
    if (!stampRec.draws().empty() && !applyStamps()) return false;  // 3.0.16-beta.25: the last sprites' shapes
    if (!applyUnderBlended()) return false;                   // no blended draw came - now
    if (stepsDue() && !over(&Impl::applySteps)) return false;  // 0.80: on the ground, under the night
    if (nightDue() && !over(&Impl::applyNight)) return false;  // 0.63: the night first - the lights shine out of it
    if (torchDue() && !over(&Impl::applyTorches)) return false;  // 0.23: lit and burning before the colours
    if (embersDue() && !over(&Impl::applyEmbers)) return false;  // 0.82: the skills' sparks
    if (crittersDue() && !over(&Impl::applyCritters)) return false;  // 1.7: the living world's creatures
    if (waterfallsDue() && !over(&Impl::applyWaterfalls)) return false;  // 0.65: those the game never shows
    if (floorReflectDue() && !over(&Impl::applyFloorReflections)) return false;  // 0.72: lit, before the mists
    if (mistDue() && !over(&Impl::applyMist)) return false;  // 0.34: far off and over the ground, before the colours
    if (sky3dDue() && !over(&Impl::applySky3d)) return false;  // 3.0.19-beta.6: the 3D view's sky and haze
    if (airshipsDue() && !over(&Impl::drawAirships)) return false;  // 3.0.24-beta.74: past the haze, their own
    if (sleighDue() && !over(&Impl::drawSleigh)) return false;  // 3.0.25-beta.46: Santa's, in the holiday's nights
    // 3.0.25-beta.6: a town's garlands read with it - their bulbs taken here (the torches' pass may not poll);
    // 3.0.25-beta.13: its icicles along the same eaves
    const bool wantEaves = garlandsWanted() || iciclesWanted();
    mapWorld.setEaves(wantEaves);
    mapWorld.setDriftPosts(driftPostsWanted());  // 3.0.25-beta.35: the posts' feet for the drifts' heaps
    mapWorld.setSnowHold(snowHoldWanted());      // 3.0.27-beta.51
    if (wantEaves || driftPostsWanted() || snowHoldWanted()) mapWorld.poll();
    if (holidayDue() && !over(&Impl::applyHoliday)) return false;  // garlands, fireworks, icicles, the breath
    if (shaftsDue() && !over(&Impl::applyShafts)) return false;  // 0.73: the light in the air
    if (heatDue() && !over(&Impl::applyHeat)) return false;  // 0.35: the hot air shimmering over all of that
    if (bloomDue() && !over(&Impl::applyBloom)) return false;  // 0.78: before the colours
    if (gradeDue() && !over(&Impl::applyGrade)) return false;  
    if (weatherDue() && !over(&Impl::applyWeather)) return false;  // 0.39: the weather in front of all of it, sharp
    if (!applySilhouette()) return false;  // 3.0.13-beta.30: the character's shape over what hides it
    return applyDarkness();  // 2.6.18: blindness's darkness over all of it
}

void Renderer::Impl::noteDarkness(const FrameRecord& rec, const DrawCmd& d, const DrawSetup& s) {
    const std::vector<uint8_t>& v = rec.vertexBytes();
    const std::vector<uint16_t>& ix = rec.indices();
    if (d.vertexOffset + size_t(d.vertexCount) * FrameRecord::stride(d.fvf) > v.size() ||
        size_t(d.firstIndex) + d.indexCount > ix.size())
        return;
    DrawCmd cmd = d;
    cmd.state = darknessRec.addState(s);
    darknessRec.draw(cmd, v.data() + d.vertexOffset, d.vertexCount, d.indexCount ? ix.data() + d.firstIndex : nullptr,
                     d.indexCount);
}

// 3.0.13-beta.30: a sprite of the character's, kept with the silhouette's state (draw_constants.hpp)
void Renderer::Impl::noteSilhouette(const FrameRecord& rec, const DrawCmd& d, const DrawSetup& s) {
    const std::vector<uint8_t>& v = rec.vertexBytes();
    const std::vector<uint16_t>& ix = rec.indices();
    if (silhouetteRaw.draws().size() >= 32 ||
        d.vertexOffset + size_t(d.vertexCount) * FrameRecord::stride(d.fvf) > v.size() ||
        size_t(d.firstIndex) + d.indexCount > ix.size())
        return;
    DrawCmd cmd = d;
    cmd.state = silhouetteRaw.addState(silhouetteSetup(s));
    // 3.0.17-beta.24: as drawn - moved nearer once all the character's sprites are in (buildSilhouettes)
    silhouetteRaw.draw(cmd, v.data() + d.vertexOffset, d.vertexCount, d.indexCount ? ix.data() + d.firstIndex : nullptr,
                       d.indexCount);
}

bool Renderer::Impl::applySilhouette() {
    if (silhouetteRaw.draws().empty()) return true;
    silhouetteRec.reset();
    buildSilhouettes(silhouetteRaw, hole, silhouetteRec);
    silhouetteRaw.reset();
    crumb("the character's silhouette");
    flushDraws();
    prepareGeometry(silhouetteRec);
    if (vertexBase) {
        silhouettePass = true;
        for (const DrawCmd& cmd : silhouetteRec.draws()) draw(silhouetteRec, cmd);
        silhouettePass = false;
    }
    geometryList = 0;
    silhouetteRec.reset();
    return !lost;
}

bool Renderer::Impl::applyDarkness() {
    darknessLaid = true;
    if (darknessRec.draws().empty()) return true;
    crumb("blindness's darkness");  // 3.0.5-beta.8: a span of its own
    flushDraws();  // the game's draws gathered so far are of its own vertices
    prepareGeometry(darknessRec);
    if (vertexBase) {
        darknessPass = true;
        for (const DrawCmd& cmd : darknessRec.draws()) draw(darknessRec, cmd);
        darknessPass = false;
    }
    geometryList = 0;  // the game's record's vertices go up again with its next draw
    darknessRec.reset();
    return !lost;
}

}  // namespace uagfx::gpu
