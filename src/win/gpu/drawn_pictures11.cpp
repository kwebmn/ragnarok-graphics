#include <d3d11.h>

#include <algorithm>
#include <cmath>
#include <cstring>

#include "core/d3d7.hpp"
#include "core/anime_paving.hpp"
#include "core/drawn_picture.hpp"
#include "win/gpu/renderer11.hpp"
#include "win/log.hpp"

namespace uagfx::gpu {
namespace {

template <typename T>
void drop(T*& p) {
    if (p) p->Release();
    p = nullptr;
}

constexpr int kDrawnSide11 = 512;  // Direct3D 11 is for the weaker cards
constexpr uint64_t kDrawnShare11 = 1u << 20;
constexpr uint64_t kHandShare11 = 1u << 18;  // 3.0.29-beta.13: far dearer a texel

}  // namespace

// 3.0.29-beta.8, [effects] anime_drawn as Direct3D 12's (drawn_pictures.cpp): the pictures of the anime world's
// ground, houses and trees drawn anew on the card by drawn_ps, once each, a share of the frame's texels at a time.
void Renderer11::dropDrawn(Texture& t) {
    drop(t.drawnSrv);
    drop(t.drawn);
    drop(t.linesSrv);
    drop(t.lines);
    t.drawnFor = nullptr;
}

void Renderer11::drawnPicturesFrame() {
    if (drawnCount_.next())
        LOG_INFO("the anime world: %u pictures drawn anew so far (Direct3D 11)", drawnCount_.made);
    if (drawnWanted() || !drawnCount_.bytes) return;
    for (auto& t : textures_) dropDrawn(t.second);  // switched off: their memory back
    drawnCount_.bytes = 0;
}

void Renderer11::drawnState() {
    flushBatch();  // the gathered draws go before the pass binds its own
    targetBound_ = false;
    ID3D11ShaderResourceView* none[3] = {nullptr, nullptr, nullptr};
    ctx_->PSSetShaderResources(0, 3, none);
    ctx_->OMSetBlendState(blendState(false, d3d7::BLEND_ONE, d3d7::BLEND_ZERO, D3D11_COLOR_WRITE_ENABLE_ALL), nullptr,
                          0xFFFFFFFF);
    ctx_->OMSetDepthStencilState(depthState(false, false, d3d7::CMP_ALWAYS), 0);
    ctx_->RSSetState(rasterState(d3d7::CULL_NONE));
    ctx_->IASetInputLayout(nullptr);
    ctx_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx_->VSSetShader(presentVs_, nullptr, 0);
    ctx_->PSSetShader(drawnPs_, nullptr, 0);
    ctx_->VSSetConstantBuffers(0, 1, &constants_);
    ctx_->PSSetConstantBuffers(0, 1, &constants_);
    StageSetup clamp, wrap;
    clamp.magFilter = wrap.magFilter = d3d7::TFG_LINEAR;
    clamp.minFilter = wrap.minFilter = d3d7::TFN_LINEAR;
    clamp.mipFilter = d3d7::TFP_NONE;
    wrap.mipFilter = d3d7::TFP_LINEAR;
    clamp.addressU = clamp.addressV = d3d7::TADDRESS_CLAMP;
    wrap.addressU = wrap.addressV = d3d7::TADDRESS_WRAP;  // the pictures tile
    ID3D11SamplerState* samplers[2] = {samplerState(clamp, 0), samplerState(wrap, 0)};
    ctx_->PSSetSamplers(0, 2, samplers);
}

bool Renderer11::ensureDrawn(Texture& t, ID3D11ShaderResourceView* source, bool ground) {
    if (!source) return false;
    ID3D11Resource* res = nullptr;
    source->GetResource(&res);
    if (!res) return false;
    res->Release();  // the picture's texture stays alive while its view does: only compared and read here
    if (t.drawn && !t.lines && t.drawnFor == res && t.drawnLeaves == leavesOf(t)) return true;
    ID3D11Texture2D* picture = nullptr;
    if (FAILED(res->QueryInterface(__uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&picture))) || !picture)
        return false;
    D3D11_TEXTURE2D_DESC sd{};
    picture->GetDesc(&sd);
    picture->Release();
    const drawnpic::Plan plan = drawnpic::planFor(int(sd.Width), int(sd.Height), kDrawnSide11);
    if (!drawnCount_.room(plan.texels, kDrawnShare11)) return false;  // the rest in the next frames
    drawnCount_.take(plan);
    dropDrawn(t);
    D3D11_TEXTURE2D_DESC md{};
    md.Width = UINT(plan.width);
    md.Height = UINT(plan.height);
    md.MipLevels = UINT(plan.levels);
    md.ArraySize = 1;
    md.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    md.SampleDesc.Count = 1;
    md.Usage = D3D11_USAGE_DEFAULT;
    md.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(device_->CreateTexture2D(&md, nullptr, &t.drawn)) ||
        FAILED(device_->CreateShaderResourceView(t.drawn, nullptr, &t.drawnSrv))) {
        dropDrawn(t);
        return false;
    }
    drawnState();
    ID3D11ShaderResourceView* none[2] = {nullptr, nullptr};
    bool made = true;
    for (int level = 0; level < plan.levels && made; ++level) {
        D3D11_RENDER_TARGET_VIEW_DESC rd{};
        rd.Format = md.Format;
        rd.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
        rd.Texture2D.MipSlice = UINT(level);
        ID3D11RenderTargetView* rtv = nullptr;
        ID3D11ShaderResourceView* before = nullptr;
        if (level) {
            D3D11_SHADER_RESOURCE_VIEW_DESC vd{};
            vd.Format = md.Format;
            vd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
            vd.Texture2D.MostDetailedMip = UINT(level - 1);
            vd.Texture2D.MipLevels = 1;
            made = SUCCEEDED(device_->CreateShaderResourceView(t.drawn, &vd, &before));
        }
        made = made && SUCCEEDED(device_->CreateRenderTargetView(t.drawn, &rd, &rtv));
        if (made) {
            const int lw = std::max(1, plan.width >> level), lh = std::max(1, plan.height >> level);
            ctx_->OMSetRenderTargets(1, &rtv, nullptr);
            const D3D11_VIEWPORT vp{0.0f, 0.0f, float(lw), float(lh), 0.0f, 1.0f};
            ctx_->RSSetViewports(1, &vp);
            const D3D11_RECT clip{0, 0, LONG(lw), LONG(lh)};
            ctx_->RSSetScissorRects(1, &clip);
            Constants c{};
            c.targetSize[0] = float(lw);
            c.targetSize[1] = float(lh);
            c.sourceRect[2] = c.sourceRect[3] = 1.0f;
            c.uiPixels[0] = plan.step / float(sd.Width);
            c.uiPixels[1] = plan.step / float(sd.Height);
            c.uiPixels[2] = plan.stepLevel;
            c.uiPixels[3] = plan.ownLevel + float(level);
            c.sharpen = leavesOf(t) ? 2.0f : ground ? 1.0f : 0.0f;
            c.footprint = level ? 1.0f : 0.0f;
            setConstants(c);
            ID3D11ShaderResourceView* read[2] = {level ? before : source, source};
            ctx_->PSSetShaderResources(0, 2, read);
            ctx_->Draw(3, 0);
            ctx_->PSSetShaderResources(0, 2, none);
        }
        drop(rtv);
        drop(before);
    }
    ctx_->OMSetRenderTargets(0, nullptr, nullptr);
    if (!made) {
        dropDrawn(t);  // tried again later
        return false;
    }
    t.drawnFor = res;
    t.drawnLeaves = leavesOf(t);
    return true;
}

// 3.0.29-beta.13, [effects] anime_hand as Direct3D 12's: the game's own picture (`source`: its view) taken apart into
// clean colours (t.drawn) and how far each point is from a line of the drawing (t.lines)
bool Renderer11::ensureHand(Texture& t, ID3D11ShaderResourceView* source, bool ground) {
    if (!source) return false;
    ID3D11Resource* res = nullptr;
    source->GetResource(&res);
    if (!res) return false;
    res->Release();
    if (t.drawn && t.lines && t.drawnFor == res) return true;
    ID3D11Texture2D* picture = nullptr;
    if (FAILED(res->QueryInterface(__uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&picture))) || !picture)
        return false;
    D3D11_TEXTURE2D_DESC sd{};
    picture->GetDesc(&sd);
    picture->Release();
    hdPictures_ = hdPictures_ || std::max(sd.Width, sd.Height) >= 1024;
    const drawnpic::HandPlan hand = drawnpic::handPlanFor(int(sd.Width), int(sd.Height), 256, hdPictures_);
    const drawnpic::Plan& plan = hand.plan;
    if (!drawnCount_.room(hand.cost, kHandShare11)) return false;  // the rest in the next frames
    drawnCount_.take(plan, hand.cost);
    dropDrawn(t);
    struct Made {
        ID3D11Texture2D* res = nullptr;
        ID3D11ShaderResourceView* srv = nullptr;
        int width = 0, height = 0;
    };
    Made work[5], made[2];
    const auto make = [&](Made& m, int w, int h, int levels) {
        D3D11_TEXTURE2D_DESC md{};
        md.Width = UINT(w);
        md.Height = UINT(h);
        md.MipLevels = UINT(levels);
        md.ArraySize = 1;
        md.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        md.SampleDesc.Count = 1;
        md.Usage = D3D11_USAGE_DEFAULT;
        md.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        m.width = w;
        m.height = h;
        return SUCCEEDED(device_->CreateTexture2D(&md, nullptr, &m.res)) &&
               SUCCEEDED(device_->CreateShaderResourceView(m.res, nullptr, &m.srv));
    };
    bool whole = true;
    for (int k = 0; k < 2; ++k) whole = whole && make(made[k], plan.width, plan.height, plan.levels);
    whole = whole && make(work[0], plan.width, plan.height, 1);  // as Direct3D 12's (.26)
    for (int k = 1; k < 3; ++k) whole = whole && make(work[k], hand.fullWidth, hand.fullHeight, 1);
    if (hand.halved) whole = whole && make(work[4], plan.width, plan.height, 1);
    Made& fill = work[hand.halved ? 4 : 1];
    if (hand.shrunk) whole = whole && make(work[3], hand.baseWidth, hand.baseHeight, 1);
    drawnState();
    ID3D11ShaderResourceView* none[2] = {nullptr, nullptr};
    const auto pass = [&](float what, Made& into, int level, ID3D11ShaderResourceView* from,
                          ID3D11ShaderResourceView* with) {
        if (!whole) return;
        D3D11_RENDER_TARGET_VIEW_DESC rd{};
        rd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        rd.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
        rd.Texture2D.MipSlice = UINT(level);
        ID3D11RenderTargetView* rtv = nullptr;
        whole = SUCCEEDED(device_->CreateRenderTargetView(into.res, &rd, &rtv));
        if (!whole) return;
        const int lw = std::max(1, into.width >> level), lh = std::max(1, into.height >> level);
        ctx_->OMSetRenderTargets(1, &rtv, nullptr);
        const D3D11_VIEWPORT vp{0.0f, 0.0f, float(lw), float(lh), 0.0f, 1.0f};
        ctx_->RSSetViewports(1, &vp);
        const D3D11_RECT clip{0, 0, LONG(lw), LONG(lh)};
        ctx_->RSSetScissorRects(1, &clip);
        Constants c{};
        c.targetSize[0] = float(lw);
        c.targetSize[1] = float(lh);
        c.sourceRect[2] = c.sourceRect[3] = 1.0f;
        c.uiPixels[0] = 1.0f / float(hand.baseWidth);
        c.uiPixels[1] = 1.0f / float(hand.baseHeight);
        c.uiPixels[2] = hand.halved ? 1.0f : 0.0f;
        c.uiPixels[3] = float(level) + std::log2(float(sd.Width) / float(plan.width));
        c.sharpen = ground ? 1.0f : t.leafy ? 2.0f : 0.0f;  // 2 a large leaf (3.0.29-beta.23)
        c.footprint = what;
        setConstants(c);
        ID3D11ShaderResourceView* read[2] = {from, with};
        ctx_->PSSetShaderResources(0, 2, read);
        ctx_->Draw(3, 0);
        ctx_->PSSetShaderResources(0, 2, none);
        ctx_->OMSetRenderTargets(0, nullptr, nullptr);
        drop(rtv);
    };
    const auto part = [&](float what, Made& into, ID3D11ShaderResourceView* from, ID3D11ShaderResourceView* with) {
        pass(what, into, 0, from, with);
        for (int level = 1; whole && level < plan.levels; ++level) {
            D3D11_SHADER_RESOURCE_VIEW_DESC vd{};
            vd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            vd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
            vd.Texture2D.MostDetailedMip = UINT(level - 1);
            vd.Texture2D.MipLevels = 1;
            ID3D11ShaderResourceView* before = nullptr;
            whole = SUCCEEDED(device_->CreateShaderResourceView(into.res, &vd, &before));
            pass(1.0f, into, level, before, source);
            drop(before);
        }
    };
    ID3D11ShaderResourceView* from = source;
    if (hand.shrunk) {
        pass(1.5f, work[3], 0, source, source);
        from = work[3].srv;
    }
    pass(2.0f, work[0], 0, from, from);                // its way
    pass(3.0f, work[1], 0, from, work[0].srv);         // the lines across it
    pass(4.0f, work[2], 0, work[1].srv, work[0].srv);  // gathered along it
    pass(5.0f, work[1], 0, work[2].srv, work[0].srv);  // their middles
    part(6.0f, made[1], work[1].srv, work[1].srv);     // how far from one
    pass(7.0f, fill, 0, from, work[2].srv);            // the colours without them
    pass(8.0f, work[0], 0, fill.srv, fill.srv);
    pass(8.0f, fill, 0, work[0].srv, work[0].srv);
    part(9.0f, made[0], fill.srv, from);  // graded, the game's own strokes put back
    ctx_->OMSetRenderTargets(0, nullptr, nullptr);
    for (Made& m : work) {
        drop(m.srv);
        drop(m.res);
    }
    if (!whole) {
        for (Made& m : made) {
            drop(m.srv);
            drop(m.res);
        }
        return false;  // tried again later
    }
    t.drawn = made[0].res;
    t.drawnSrv = made[0].srv;
    t.lines = made[1].res;
    t.linesSrv = made[1].srv;
    t.drawnFor = res;
    t.drawnLeaves = false;
    return true;
}

void Renderer11::handConstants(bool ground, Constants& c) const {  // as Direct3D 12's
    c.stage0[1] |= 1u << 31;
    c.stage1[1] &= ~(1u << 26);
    if (ground) c.stage1[1] |= 1u << 30;
    if (ground && effects_.animePaving && outdoors_ && cameraValid_)
        c.stage1[1] |= 1u << 29 | animepaving::kindOf(map_) << animepaving::kBit;
    const camera::Projection p = camera::projectionFor(gameWidth_, gameHeight_);
    const float proj[6] = {p.f0, p.f1, p.cx, p.cy, p.nearZ, p.farZ};
    std::memcpy(c.projection, proj, sizeof proj);
    static const float kSame[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
    std::memcpy(c.reproject, cameraValid_ ? viewToWorld_ : kSame, sizeof c.reproject);
}

}  // namespace uagfx::gpu
