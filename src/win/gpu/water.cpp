#include <windows.h>

#include <d3d12.h>

#include "core/d3d7.hpp"
#include "core/game_camera.hpp"
#include "core/view3d.hpp"
#include "core/water.hpp"
#include "win/gpu/impl.hpp"
#include "win/log.hpp"

namespace uagfx::gpu {

// The target's depth is R32 typeless (createTarget): D32 to draw with, R32 for the water to read.
void Renderer::Impl::makeDepthViews(UINT n) {
    D3D12_DEPTH_STENCIL_VIEW_DESC dv{};
    dv.Format = DXGI_FORMAT_D32_FLOAT;
    dv.ViewDimension = n > 1 ? D3D12_DSV_DIMENSION_TEXTURE2DMS : D3D12_DSV_DIMENSION_TEXTURE2D;
    device->CreateDepthStencilView(depth, &dv, dsvHandle());
    D3D12_SHADER_RESOURCE_VIEW_DESC sv{};
    sv.Format = DXGI_FORMAT_R32_FLOAT;
    sv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    if (n > 1) {
        sv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2DMS;
    } else {
        sv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        sv.Texture2D.MipLevels = 1;
    }
    device->CreateShaderResourceView(depth, &sv, cpuSrvHandle(depthTargetSrv));
    depthState = D3D12_RESOURCE_STATE_DEPTH_WRITE;
}

void Renderer::Impl::releaseScene() {
    sceneDepthFresh = false;
    Slot& s = slots[slot];  // what the open list recorded may still read them
    if (sceneColor) s.garbage.push_back(sceneColor);
    if (sceneDepth) s.garbage.push_back(sceneDepth);
    if (dayColor) s.garbage.push_back(dayColor);  // 2.7.47: made again at the new size when wanted
    sceneColor = sceneDepth = dayColor = nullptr;
    dayKept = dayFailed = false;
    sceneWidth = sceneHeight = 0;
    waterReady = false;
}

// 3.0.6-beta.2: the effects' seconds never go round - the new map's fade, the steps, the torches kept and the
// creatures take ages from them (the hour round left the world black on a map entered later in the hour)
double Renderer::Impl::effectSeconds() {
    LARGE_INTEGER now, freq;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&now);
    return effectClock.seconds(now.QuadPart, freq.QuadPart);
}

float Renderer::Impl::waterTime() { return effect_clock::forShaders(effectSeconds()); }  // the floats' precision

// The copies of the world's picture and depth at its own size (the target's, or under DLSS the world drawn
// smaller), and the depth copy's pipelines; false when they cannot be made at this size (logged once).
bool Renderer::Impl::ensureScene(const char* user) {
    const int w = upscale ? renderWidth : width;
    const int h = upscale ? renderHeight : height;
    if (!depthCopyPs || !depthCopyMsPs || w <= 0 || h <= 0 || !open) return false;
    if (sceneColor && w == sceneWidth && h == sceneHeight) return true;
    if (sceneFailed && w == sceneWidth && h == sceneHeight) return false;
    releaseScene();
    sceneWidth = w;
    sceneHeight = h;
    sceneFailed = true;  // until everything below is made
    D3D12_GRAPHICS_PIPELINE_STATE_DESC p{};
    p.pRootSignature = root;
    p.VS = {presentVs->GetBufferPointer(), presentVs->GetBufferSize()};
    p.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    p.SampleMask = UINT_MAX;
    p.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    p.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    p.RasterizerState.DepthClipEnable = TRUE;
    p.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    p.NumRenderTargets = 1;
    p.RTVFormats[0] = DXGI_FORMAT_R32_FLOAT;
    p.SampleDesc.Count = 1;
    for (ID3D12PipelineState** pso : {&depthCopyPipeline, &depthCopyMsPipeline}) {
        if (*pso) continue;
        ID3DBlob* ps = pso == &depthCopyPipeline ? depthCopyPs : depthCopyMsPs;
        p.PS = {ps->GetBufferPointer(), ps->GetBufferSize()};
        if (FAILED(device->CreateGraphicsPipelineState(&p, __uuidof(ID3D12PipelineState),
                                                       reinterpret_cast<void**>(pso)))) {
            *pso = nullptr;
            LOG_ERROR("%s: the depth copy's pipeline failed: it stays off", user);
            return false;
        }
    }
    D3D12_CLEAR_VALUE farthest{};
    farthest.Format = DXGI_FORMAT_R32_FLOAT;
    farthest.Color[0] = 1.0f;
    sceneColor = createTexture2D(device, w, h, 1, DXGI_FORMAT_B8G8R8A8_UNORM, D3D12_RESOURCE_FLAG_NONE,
                                 D3D12_RESOURCE_STATE_COPY_DEST, nullptr);
    sceneDepthFresh = false;
    sceneDepth = createTexture2D(device, w, h, 1, DXGI_FORMAT_R32_FLOAT, D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET,
                                 D3D12_RESOURCE_STATE_RENDER_TARGET, &farthest);
    if (!sceneColor || !sceneDepth) {
        LOG_ERROR("%s: no video memory for a copy of the %dx%d picture: it stays off at this size", user, w, h);
        releaseScene();
        sceneWidth = w;  // remembered as failed
        sceneHeight = h;
        return false;
    }
    sceneColorState = D3D12_RESOURCE_STATE_COPY_DEST;
    sceneDepthState = D3D12_RESOURCE_STATE_RENDER_TARGET;
    device->CreateShaderResourceView(sceneColor, nullptr, cpuSrvHandle(sceneColorSrv));
    device->CreateShaderResourceView(sceneDepth, nullptr, cpuSrvHandle(sceneDepthSrv));
    device->CreateRenderTargetView(sceneDepth, nullptr, rtvHandle(kRtvSceneDepth));
    sceneFailed = false;
    LOG_INFO("%s: the picture and its depth are copied at %dx%d", user, w, h);
    return true;
}

// The world's depth so far into sceneDepth (a depth buffer cannot be resolved): with several samples the first.
bool Renderer::Impl::copySceneDepth() {
    // 0.39.2: once for as long as the depth stays as it is - nothing drawn since that writes it (each effect copied it
    // again: seven copies of a 4K depth a frame).
    if (sceneDepthFresh) return true;
    StageSetup linearClamp;
    linearClamp.addressU = linearClamp.addressV = d3d7::TADDRESS_CLAMP;
    linearClamp.magFilter = d3d7::TFG_LINEAR;
    linearClamp.minFilter = d3d7::TFN_LINEAR;
    linearClamp.mipFilter = d3d7::TFP_NONE;
    if (!makeRoom(linearClamp, linearClamp, 0, 3)) return false;  // a new list starts before the copy
    const bool several = !upscale && samples > 1;
    ID3D12Resource* d = upscale ? worldDepth : depth;
    transition(d, upscale ? worldDepthState : depthState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    transition(sceneDepth, sceneDepthState, D3D12_RESOURCE_STATE_RENDER_TARGET);
    placeSamples(false);
    const UINT src = upscale ? depthSrv : depthTargetSrv;
    const D3D12_GPU_DESCRIPTOR_HANDLE table =
        several ? sceneTable(sceneColorSrv, sceneColorSrv, src) : sceneTable(sceneColorSrv, src, sceneColorSrv);
    const D3D12_CPU_DESCRIPTOR_HANDLE rtv = rtvHandle(kRtvSceneDepth);
    const D3D12_VIEWPORT vp{0.0f, 0.0f, float(sceneWidth), float(sceneHeight), 0.0f, 1.0f};
    const D3D12_RECT clip{0, 0, sceneWidth, sceneHeight};
    list->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
    list->RSSetViewports(1, &vp);
    list->RSSetScissorRects(1, &clip);
    list->SetGraphicsRootSignature(root);
    list->SetPipelineState(several ? depthCopyMsPipeline : depthCopyPipeline);
    Constants c{};
    c.targetSize[0] = float(sceneWidth);
    c.targetSize[1] = float(sceneHeight);
    c.sourceRect[2] = c.sourceRect[3] = 1.0f;
    list->SetGraphicsRoot32BitConstants(kRootConstants, kConstantCount, &c, 0);
    list->SetGraphicsRootDescriptorTable(kRootScene, table);
    list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    list->DrawInstanced(3, 1, 0, 0);
    boundPipeline = nullptr;  // the next draws bind everything again
    boundTextures = boundSamplers = ~0ull;
    pass = kPassNone;
    transition(sceneDepth, sceneDepthState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    sceneDepthFresh = true;
    return true;
}

bool Renderer::Impl::copyScene() {
    if (waterCopied) return waterReady;
    waterCopied = true;
    effectBegin(kTimeWater);  // 0.39.2; 3.0.24-beta.42: the water's own draws after the copies too (endWaterTiming)
    waterTiming = true;
    waterReady = false;
    if (!waterVs || !waterPs || !waterGlowPs) {  // its shaders did not compile (logged at the start)
        endWaterTiming();
        return false;
    }
    if (!viewToWorldValid) {
        static bool logged = false;
        if (!logged) LOG_INFO("water: the game's camera is not known, so the water stays the game's");
        logged = true;
        endWaterTiming();
        return false;
    }
    if (!ensureScene("water")) {
        endWaterTiming();
        return false;
    }
    StageSetup linearClamp;
    linearClamp.addressU = linearClamp.addressV = d3d7::TADDRESS_CLAMP;
    linearClamp.magFilter = d3d7::TFG_LINEAR;
    linearClamp.minFilter = d3d7::TFN_LINEAR;
    linearClamp.mipFilter = d3d7::TFP_NONE;
    if (!makeRoom(linearClamp, linearClamp, 0, 3)) {  // a new list starts before the copies
        endWaterTiming();
        return false;
    }
    if (!copySceneColor() || !copySceneDepth()) {
        endWaterTiming();
        return false;
    }
    waterReady = true;
    waterSkyReady = drawWaterSky();  // 3.0.24-beta.129
    return true;
}

// 3.0.24-beta.129 (the owner's «делай 1-5», 3: «быстрее и не грузила карту»): the sky the water reflects, once a frame
// into kSkyMapW x kSkyMapH (water_sky_ps with the water draws' own sky: draw()'s) - in the 3D view under the open sky;
// false: none (each water pixel works its sky out as before)
bool Renderer::Impl::drawWaterSky() {
    if (!camera::wideView() || !mapOutdoors || !waterSkyPs || !presentVs || waterSkyFailed) return false;
    constexpr int kW = water::kSkyMapW, kH = water::kSkyMapH;
    if (!waterSkyPipeline) {
        D3D12_GRAPHICS_PIPELINE_STATE_DESC p =
            fullScreenPipeline(root, presentVs, waterSkyPs, DXGI_FORMAT_R8G8B8A8_UNORM, 1);
        if (FAILED(device->CreateGraphicsPipelineState(&p, __uuidof(ID3D12PipelineState),
                                                       reinterpret_cast<void**>(&waterSkyPipeline)))) {
            waterSkyPipeline = nullptr;
            waterSkyFailed = true;
            LOG_ERROR("water: the sky map's pipeline failed - each water pixel works its sky out as before");
            return false;
        }
    }
    if (!waterSky) {
        const D3D12_RESOURCE_FLAGS drawn = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
        waterSky = createTexture2D(device, kW, kH, 1, DXGI_FORMAT_R8G8B8A8_UNORM, drawn,
                                   D3D12_RESOURCE_STATE_RENDER_TARGET, nullptr);
        waterSkyState = D3D12_RESOURCE_STATE_RENDER_TARGET;
        if (waterSky && waterSkySrv == kNoSrv) waterSkySrv = allocSrv();
        if (!waterSky || waterSkySrv == kNoSrv) {
            discard(waterSky);
            waterSky = nullptr;
            waterSkyFailed = true;
            LOG_ERROR("water: no video memory for the sky map - each water pixel works its sky out as before");
            return false;
        }
        nameResource(waterSky, "water, the sky it reflects");
        device->CreateRenderTargetView(waterSky, nullptr, rtvHandle(kRtvWaterSky));
        device->CreateShaderResourceView(waterSky, nullptr, cpuSrvHandle(waterSkySrv));
        LOG_INFO("water: the sky it reflects drawn once a frame into %dx%d (water_sky_ps) - not worked out each pixel",
                 kW, kH);
    }
    Constants c{};
    const float night = float(std::clamp(effects.nightNow, 0, 100)) / 100.0f;
    const view3d::Sky sky = view3d::skyOf(night, !mapOutdoors, overcastNow(), weather::gloomy(mapName));
    std::copy(sky.horizon, sky.horizon + 3, c.fogColor);
    c.fogColor[3] = 2.0f;
    c.hole[0] = night;
    c.hole[1] = 1.0f + float(waterSkyParts());
    float toSun[3] = {0.0f, 0.0f, 0.0f};
    if (skySun(toSun)) std::copy(toSun, toSun + 3, c.hole + 4);
    c.sharpen = waterTime();
    c.targetSize[0] = float(kW);
    c.targetSize[1] = float(kH);
    transition(waterSky, waterSkyState, D3D12_RESOURCE_STATE_RENDER_TARGET);
    if (!effectPass(waterSkyPipeline, waterSky, waterSkyState, rtvHandle(kRtvWaterSky), kW, kH, c, sceneColorSrv,
                    false))
        return false;
    transition(waterSky, waterSkyState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    return true;
}

void Renderer::Impl::endWaterTiming() {  // 3.0.24-beta.42
    if (!waterTiming) return;
    waterTiming = false;
    flushDraws();  // the water's draws batched so far go before the timestamp
    effectEnd(waterMore ? kTimeWaterMore : kTimeWater);  // 3.0.24-beta.53: a later run's end written anew
}

bool Renderer::Impl::copySceneColor() {
    if (!open) return false;
    if (!upscale && samples > 1) {
        transition(target, targetState, D3D12_RESOURCE_STATE_RESOLVE_SOURCE);
        transition(sceneColor, sceneColorState, D3D12_RESOURCE_STATE_RESOLVE_DEST);
        list->ResolveSubresource(sceneColor, 0, target, 0, DXGI_FORMAT_B8G8R8A8_UNORM);
    } else {
        ID3D12Resource* src = upscale ? world : target;
        transition(src, upscale ? worldState : targetState, D3D12_RESOURCE_STATE_COPY_SOURCE);
        transition(sceneColor, sceneColorState, D3D12_RESOURCE_STATE_COPY_DEST);
        list->CopyResource(sceneColor, src);
    }
    transition(sceneColor, sceneColorState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    return true;
}

}  // namespace uagfx::gpu
