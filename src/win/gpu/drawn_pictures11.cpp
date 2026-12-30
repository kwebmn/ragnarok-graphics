#include <d3d11.h>

#include "core/d3d7.hpp"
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

}  // namespace

// 3.0.29-beta.8, [effects] anime_drawn as Direct3D 12's (drawn_pictures.cpp): the pictures of the anime world's
// ground, houses and trees drawn anew on the card by drawn_ps, once each, a share of the frame's texels at a time.
void Renderer11::dropDrawn(Texture& t) {
    drop(t.drawnSrv);
    drop(t.drawn);
    t.drawnFor = nullptr;
}

void Renderer11::drawnPicturesFrame() {
    if (drawnCount_.next())
        LOG_INFO("the anime world: %u pictures drawn anew so far (Direct3D 11)", drawnCount_.made);
    if (drawnWanted() || !drawnCount_.bytes) return;
    for (auto& t : textures_) dropDrawn(t.second);  // switched off: their memory back
    drawnCount_.bytes = 0;
}

bool Renderer11::ensureDrawn(Texture& t, ID3D11ShaderResourceView* source, bool ground) {
    if (!source) return false;
    ID3D11Resource* res = nullptr;
    source->GetResource(&res);
    if (!res) return false;
    res->Release();  // the picture's texture stays alive while its view does: only compared and read here
    if (t.drawn && t.drawnFor == res && t.drawnLeaves == t.leafy) return true;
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
            c.sharpen = t.leafy ? 2.0f : ground ? 1.0f : 0.0f;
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
    t.drawnLeaves = t.leafy;
    return true;
}

}  // namespace uagfx::gpu
