#include <windows.h>

#include <d3d12.h>

#include "core/drawn_picture.hpp"
#include "win/gpu/impl.hpp"
#include "win/log.hpp"

namespace uagfx::gpu {

// 3.0.29-beta.8, [effects] anime_drawn: the pictures of the anime world's ground, houses and trees drawn anew on the
// card (drawn_ps), once each, from the picture drawn (the game's or the AI's) - so that a wall's lines stand on the
// wall and never crawl, and no file is remade. A share of the frame's texels at a time; the picture as it was until
// then. The smaller levels are halves of the first, its holes the picture's own.
namespace {
constexpr uint64_t kShare = 3u << 20, kShareSmall = 1u << 20;  // texels a frame
}

void Renderer::Impl::dropDrawn(Texture& t) {
    if (!t.drawn) return;
    drawnCount.gone(uint64_t(t.drawn->GetDesc().Width) * t.drawn->GetDesc().Height * 16 / 3);
    discard(t.drawn, t.drawnRoom);
    t.drawnRoom = Place{};
    freeSrv.push_back(t.drawnSrv);
    t.drawn = nullptr;
    t.drawnSrv = 0;
    t.drawnFor = nullptr;
}

void Renderer::Impl::drawnPicturesFrame() {
    if (drawnCount.next())
        LOG_INFO("the anime world: %u pictures drawn anew so far, %llu MB on the card", drawnCount.made,
                 static_cast<unsigned long long>(drawnCount.bytes >> 20));
    if (drawnWanted() || !drawnCount.bytes) return;
    for (auto& t : textures) dropDrawn(t.second);  // switched off: their memory back
    drawnCount.bytes = 0;
}

bool Renderer::Impl::ensureDrawn(uint32_t id, Texture& t, bool fromAi, bool ground) {
    ID3D12Resource* source = fromAi ? t.ai : t.resource;
    if (!source) return false;
    if (t.drawn && t.drawnFor == source && t.drawnLeaves == t.leafy) return true;
    const bool large = adapterMb >= 7000;  // a card with room for them at full size
    const D3D12_RESOURCE_DESC sd = source->GetDesc();
    const drawnpic::Plan plan = drawnpic::planFor(int(sd.Width), int(sd.Height), large ? 1024 : 512);
    if (!drawnCount.room(plan.texels, large ? kShare : kShareSmall)) return false;  // the rest in the next frames
    if (!drawnPso) {
        D3D12_GRAPHICS_PIPELINE_STATE_DESC p =
            fullScreenPipeline(root, presentVs, drawnPs, DXGI_FORMAT_R8G8B8A8_UNORM, 1);
        if (FAILED(device->CreateGraphicsPipelineState(&p, __uuidof(ID3D12PipelineState),
                                                       reinterpret_cast<void**>(&drawnPso)))) {
            LOG_ERROR("the anime world: the drawn pictures' pipeline failed: the pictures as they are");
            drawnPso = nullptr;
            releaseCom(drawnPs);
            return false;
        }
    }
    drawnCount.take(plan);
    crumb("drawn pictures");
    dropDrawn(t);
    Place place;
    ID3D12Resource* made = pictureTexture(
        kRowReliefs, texture2D(plan.width, plan.height, plan.levels, DXGI_FORMAT_R8G8B8A8_UNORM,
                               D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET, 1),
        D3D12_RESOURCE_STATE_RENDER_TARGET, place);
    const UINT srvIndex = made ? allocSrv() : kNoSrv;
    const UINT levelSrv = srvIndex != kNoSrv ? allocSrv() : kNoSrv;  // of one level, for the next one's pass
    if (levelSrv == kNoSrv) {
        if (srvIndex != kNoSrv) freeSrv.push_back(srvIndex);
        if (made) discard(made, place);
        return false;
    }
    nameResource(made, ("texture " + std::to_string(id) + " drawn anew").c_str());
    device->CreateShaderResourceView(made, nullptr, cpuSrvHandle(srvIndex));
    t.drawn = made;
    t.drawnRoom = place;
    t.drawnSrv = srvIndex;
    t.drawnLeaves = t.leafy;
    const UINT sourceSrv = fromAi ? t.aiSrv : t.srv;
    if (fromAi)
        transition(t.ai, t.aiState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    else
        transition(t.resource, t.state, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    flushDraws();
    StageSetup wrap;  // the pictures tile
    wrap.addressU = wrap.addressV = d3d7::TADDRESS_WRAP;
    wrap.magFilter = d3d7::TFG_LINEAR;
    wrap.minFilter = d3d7::TFN_LINEAR;
    wrap.mipFilter = d3d7::TFP_LINEAR;
    const auto levelRead = [&](int level) {
        D3D12_RESOURCE_BARRIER b{};
        b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        b.Transition.pResource = made;
        b.Transition.Subresource = UINT(level);
        b.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
        b.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        list->ResourceBarrier(1, &b);
    };
    bool whole = true;
    for (int level = 0; level < plan.levels; ++level) {
        D3D12_RENDER_TARGET_VIEW_DESC rd{};
        rd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        rd.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
        rd.Texture2D.MipSlice = UINT(level);
        device->CreateRenderTargetView(made, &rd, rtvHandle(kRtvMaterial));  // read as the pass is recorded
        Constants c{};
        c.sourceRect[2] = c.sourceRect[3] = 1.0f;
        c.uiPixels[0] = plan.step / float(sd.Width);
        c.uiPixels[1] = plan.step / float(sd.Height);
        c.uiPixels[2] = plan.stepLevel;
        c.uiPixels[3] = plan.ownLevel + float(level);
        c.sharpen = t.leafy ? 2.0f : ground ? 1.0f : 0.0f;
        c.footprint = level ? 1.0f : 0.0f;
        if (level) {
            D3D12_SHADER_RESOURCE_VIEW_DESC vd{};
            vd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            vd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
            vd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
            vd.Texture2D.MostDetailedMip = UINT(level - 1);
            vd.Texture2D.MipLevels = 1;
            device->CreateShaderResourceView(made, &vd, cpuSrvHandle(levelSrv));  // copied as the pass is recorded
        }
        D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_RENDER_TARGET;
        if (!effectPass(drawnPso, made, state, rtvHandle(kRtvMaterial), std::max(1, plan.width >> level),
                        std::max(1, plan.height >> level), c, level ? levelSrv : sourceSrv, false, sourceSrv, nullptr,
                        3, kNoSrv, &wrap)) {
            whole = false;
            break;
        }
        levelRead(level);
    }
    freeSrv.push_back(levelSrv);
    if (!whole) {
        dropDrawn(t);  // tried again later
        return false;
    }
    t.drawnFor = source;
    return true;
}

}  // namespace uagfx::gpu
