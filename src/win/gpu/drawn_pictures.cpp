#include <windows.h>

#include <d3d12.h>

#include <algorithm>
#include <cmath>
#include <cstring>

#include "core/anime_paving.hpp"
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
constexpr uint64_t kHandShare = 5u << 18, kHandShareSmall = 1u << 18;  // 3.0.29-beta.13: far dearer a texel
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
    if (!t.lines) return;
    drawnCount.gone(uint64_t(t.lines->GetDesc().Width) * t.lines->GetDesc().Height * 16 / 3);
    discard(t.lines, t.linesRoom);
    t.linesRoom = Place{};
    freeSrv.push_back(t.linesSrv);
    t.lines = nullptr;
    t.linesSrv = 0;
}

void Renderer::Impl::drawnPicturesFrame() {
    if (drawnCount.next())
        LOG_INFO("the anime world: %u pictures drawn anew so far, %llu MB on the card", drawnCount.made,
                 static_cast<unsigned long long>(drawnCount.bytes >> 20));
    if (drawnWanted() || !drawnCount.bytes) return;
    for (auto& t : textures) dropDrawn(t.second);  // switched off: their memory back
    drawnCount.bytes = 0;
}

bool Renderer::Impl::drawnReady() {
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
    return true;
}

bool Renderer::Impl::ensureDrawn(uint32_t id, Texture& t, bool fromAi, bool ground) {
    ID3D12Resource* source = fromAi ? t.ai : t.resource;
    if (!source) return false;
    if (t.drawn && !t.lines && t.drawnFor == source && t.drawnLeaves == leavesOf(t)) return true;
    const bool large = adapterMb >= 7000;  // a card with room for them at full size
    const D3D12_RESOURCE_DESC sd = source->GetDesc();
    const drawnpic::Plan plan = drawnpic::planFor(int(sd.Width), int(sd.Height), large ? 1024 : 512);
    if (!drawnCount.room(plan.texels, large ? kShare : kShareSmall)) return false;  // the rest in the next frames
    if (!drawnReady()) return false;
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
    t.drawnLeaves = leavesOf(t);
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
        c.sharpen = leavesOf(t) ? 2.0f : ground ? 1.0f : 0.0f;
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

// 3.0.29-beta.13, [effects] anime_hand: the picture taken apart by drawn_ps's passes - always the game's own, at
// its own size (the AI's larger one adds the cracks and grain a drawing leaves out, and costs four times as much): its
// clean colours into t.drawn, how far each point is from a line into t.lines. Three pictures to work in, let go after.
bool Renderer::Impl::ensureHand(uint32_t id, Texture& t, bool ground) {
    ID3D12Resource* source = t.resource;
    if (!source) return false;
    if (t.drawn && t.lines && t.drawnFor == source) return true;
    const D3D12_RESOURCE_DESC sd = source->GetDesc();
    hdPictures = hdPictures || std::max(int(sd.Width), int(sd.Height)) >= 1024;
    const bool large = adapterMb >= 7000, small_ = adapterMb < 3000;
    const drawnpic::HandPlan hand =
        drawnpic::handPlanFor(int(sd.Width), int(sd.Height), large ? 1024 : small_ ? 256 : 512, hdPictures);
    const drawnpic::Plan& plan = hand.plan;
    if (!drawnCount.room(hand.cost, large ? kHandShare : kHandShareSmall)) return false;
    if (!drawnReady()) return false;
    drawnCount.take(plan, hand.cost);
    crumb("hand-drawn pictures");
    dropDrawn(t);
    // work[0], [1], [2] of the parts' size, [3] the picture at the game's own size; made[0] the colours, [1] the lines
    // 3.0.29-beta.26: [1], [2] of the lines' full size - on a weak card twice its parts', [4] then in [1]'s place after
    struct Made {
        ID3D12Resource* res = nullptr;
        Place place;
        UINT srv = kNoSrv;
        D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_RENDER_TARGET;
    };
    Made work[5], made[2];
    const auto make = [&](Made& m, int w, int h, int levels) {
        m.res = pictureTexture(kRowReliefs, texture2D(w, h, levels, DXGI_FORMAT_R8G8B8A8_UNORM,
                                                      D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET, 1),
                               D3D12_RESOURCE_STATE_RENDER_TARGET, m.place);
        m.srv = m.res ? allocSrv() : kNoSrv;
        if (m.srv != kNoSrv) device->CreateShaderResourceView(m.res, nullptr, cpuSrvHandle(m.srv));
        return m.srv != kNoSrv;
    };
    const auto let = [&](Made& m) {
        if (m.srv != kNoSrv) freeSrv.push_back(m.srv);
        if (m.res) discard(m.res, m.place);
        m = Made{};
    };
    bool whole = true;
    for (int k = 0; k < 2; ++k) whole = whole && make(made[k], plan.width, plan.height, plan.levels);
    whole = whole && make(work[0], plan.width, plan.height, 1);
    for (int k = 1; k < 3; ++k) whole = whole && make(work[k], hand.fullWidth, hand.fullHeight, 1);
    if (hand.halved) whole = whole && make(work[4], plan.width, plan.height, 1);
    Made& fill = work[hand.halved ? 4 : 1];
    if (hand.shrunk) whole = whole && make(work[3], hand.baseWidth, hand.baseHeight, 1);
    const UINT levelSrv = whole ? allocSrv() : kNoSrv;
    whole = whole && levelSrv != kNoSrv;
    StageSetup wrap;  // the pictures tile
    wrap.addressU = wrap.addressV = d3d7::TADDRESS_WRAP;
    wrap.magFilter = d3d7::TFG_LINEAR;
    wrap.minFilter = d3d7::TFN_LINEAR;
    wrap.mipFilter = d3d7::TFP_LINEAR;
    const auto pass = [&](float what, Made& into, int level, UINT from, UINT with, float ownLevel) {
        D3D12_RENDER_TARGET_VIEW_DESC rd{};
        rd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        rd.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
        rd.Texture2D.MipSlice = UINT(level);
        device->CreateRenderTargetView(into.res, &rd, rtvHandle(kRtvMaterial));  // read as the pass is recorded
        Constants c{};
        c.sourceRect[2] = c.sourceRect[3] = 1.0f;
        c.uiPixels[0] = 1.0f / float(hand.baseWidth);
        c.uiPixels[1] = 1.0f / float(hand.baseHeight);
        c.uiPixels[2] = hand.halved ? 1.0f : 0.0f;
        c.uiPixels[3] = ownLevel;
        c.sharpen = ground ? 1.0f : t.leafy ? 2.0f : 0.0f;  // 2 a large leaf (3.0.29-beta.23)
        c.footprint = what;
        const D3D12_RESOURCE_DESC d = into.res->GetDesc();
        D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_RENDER_TARGET;
        return effectPass(drawnPso, into.res, state, rtvHandle(kRtvMaterial), std::max(1, int(d.Width) >> level),
                          std::max(1, int(d.Height) >> level), c, from, false, with, nullptr, 3, kNoSrv, &wrap);
    };
    const auto readLevel = [&](Made& m, int level) {
        D3D12_RESOURCE_BARRIER b{};
        b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        b.Transition.pResource = m.res;
        b.Transition.Subresource = UINT(level);
        b.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
        b.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        list->ResourceBarrier(1, &b);
    };
    const auto step = [&](float what, Made& into, UINT from, UINT with) {  // one of the pictures to work in
        if (!whole) return;
        transition(into.res, into.state, D3D12_RESOURCE_STATE_RENDER_TARGET);
        whole = pass(what, into, 0, from, with, 0.0f);
        transition(into.res, into.state, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    };
    const auto part = [&](float what, Made& into, UINT from, UINT with) {  // a part, its smaller levels halves
        for (int level = 0; whole && level < plan.levels; ++level) {
            if (level) {
                D3D12_SHADER_RESOURCE_VIEW_DESC vd{};
                vd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
                vd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
                vd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
                vd.Texture2D.MostDetailedMip = UINT(level - 1);
                vd.Texture2D.MipLevels = 1;
                device->CreateShaderResourceView(into.res, &vd, cpuSrvHandle(levelSrv));
            }
            whole = pass(level ? 1.0f : what, into, level, level ? levelSrv : from, level ? t.srv : with,
                         float(level) + std::log2(float(sd.Width) / float(plan.width)));
            if (whole) readLevel(into, level);
        }
    };
    if (whole) {
        transition(t.resource, t.state, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        flushDraws();
        UINT from = t.srv;
        if (hand.shrunk) {
            step(1.5f, work[3], t.srv, t.srv);
            from = work[3].srv;
        }
        step(2.0f, work[0], from, from);                // its way
        step(3.0f, work[1], from, work[0].srv);         // the lines across it
        step(4.0f, work[2], work[1].srv, work[0].srv);  // gathered along it
        step(5.0f, work[1], work[2].srv, work[0].srv);  // their middles
        part(6.0f, made[1], work[1].srv, work[1].srv);  // how far from one
        step(7.0f, fill, from, work[2].srv);            // the colours without them
        step(8.0f, work[0], fill.srv, fill.srv);
        step(8.0f, fill, work[0].srv, work[0].srv);
        part(9.0f, made[0], fill.srv, from);            // graded, the game's own strokes put back
    }
    for (Made& m : work) let(m);
    if (levelSrv != kNoSrv) freeSrv.push_back(levelSrv);
    if (!whole) {
        for (Made& m : made) let(m);
        return false;  // tried again later
    }
    nameResource(made[0].res, ("texture " + std::to_string(id) + " drawn by hand").c_str());
    nameResource(made[1].res, ("texture " + std::to_string(id) + " its lines").c_str());
    t.drawn = made[0].res;
    t.drawnRoom = made[0].place;
    t.drawnSrv = made[0].srv;
    t.lines = made[1].res;
    t.linesRoom = made[1].place;
    t.linesSrv = made[1].srv;
    t.drawnLeaves = false;
    t.drawnFor = source;
    return true;
}

// The constants of a draw drawn by hand (shade(): stage0's bit 31, stage1's 30 the ground, 29 its paving laid anew)
void Renderer::Impl::handConstants(bool ground, Constants& c) const {
    c.stage0[1] |= 1u << 31;
    c.stage1[1] &= ~(1u << 26);  // no relief from the picture's grain
    if (ground) c.stage1[1] |= 1u << 30;
    if (ground && effects.animePaving && mapOutdoors && viewToWorldValid)
        c.stage1[1] |= 1u << 29 | animepaving::kindOf(mapName) << animepaving::kBit;
    const camera::Projection p = camera::projectionFor(gameWidth, gameHeight);
    const float proj[6] = {p.f0, p.f1, p.cx, p.cy, p.nearZ, p.farZ};
    std::memcpy(c.projection, proj, sizeof proj);
    static const float kSame[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
    std::memcpy(c.reproject, viewToWorldValid ? viewToWorld : kSame, sizeof c.reproject);
}

}  // namespace uagfx::gpu
