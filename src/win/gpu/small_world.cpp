// 3.0.27-beta.72 (F175, core/small_world): the map's ground and houses drawn at a share of the picture's size and laid
// into it with their depth before the first character - for the weakest cards (the super-light mode)
#include <windows.h>

#include <d3d12.h>

#include <algorithm>

#include "core/d3d7.hpp"
#include "core/small_world.hpp"
#include "win/gpu/impl.hpp"
#include "win/log.hpp"

namespace uagfx::gpu {

void Renderer::Impl::releaseSmallWorld() {
    discard(smallWorld);
    discard(smallDepth);
    smallWorld = smallDepth = nullptr;
    smallWidth = smallHeight = 0;
}

// The pictures and the pass's pipeline for this size; false: the world drawn whole, as ever (told once a size)
bool Renderer::Impl::ensureSmallWorld() {
    const smallworld::Size size = smallworld::sizeOf(width, height, worldShare);
    if (size.width == smallWidth && size.height == smallHeight) return smallWorld != nullptr;
    releaseSmallWorld();
    smallWidth = size.width;
    smallHeight = size.height;
    if (!smallLiftPs) return false;  // its shader did not compile (logged at the start)
    if (!smallLiftPipeline) {
        D3D12_GRAPHICS_PIPELINE_STATE_DESC p =
            fullScreenPipeline(root, presentVs, smallLiftPs, DXGI_FORMAT_B8G8R8A8_UNORM, 1);
        p.DepthStencilState.DepthEnable = TRUE;
        p.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
        p.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_ALWAYS;
        p.DSVFormat = DXGI_FORMAT_D32_FLOAT;
        if (FAILED(device->CreateGraphicsPipelineState(&p, __uuidof(ID3D12PipelineState),
                                                       reinterpret_cast<void**>(&smallLiftPipeline)))) {
            smallLiftPipeline = nullptr;
            LOG_ERROR("the smaller world: its pipeline failed - the world is drawn whole");
            return false;
        }
    }
    if (smallSrv == kNoSrv) smallSrv = allocSrv();
    if (smallDepthSrv == kNoSrv) smallDepthSrv = allocSrv();
    if (smallSrv == kNoSrv || smallDepthSrv == kNoSrv ||
        !createTarget(size.width, size.height, 1, smallWorld, smallDepth))
        return false;
    nameResource(smallWorld, "the smaller world");
    nameResource(smallDepth, "the smaller world, its depth");
    smallState = D3D12_RESOURCE_STATE_RENDER_TARGET;
    smallDepthState = D3D12_RESOURCE_STATE_DEPTH_WRITE;
    device->CreateRenderTargetView(smallWorld, nullptr, rtvHandle(kRtvSmall));
    device->CreateShaderResourceView(smallWorld, nullptr, cpuSrvHandle(smallSrv));
    D3D12_DEPTH_STENCIL_VIEW_DESC dv{};
    dv.Format = DXGI_FORMAT_D32_FLOAT;
    dv.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
    device->CreateDepthStencilView(smallDepth, &dv, dsvHandle(kDsvSmall));
    D3D12_SHADER_RESOURCE_VIEW_DESC sv{};
    sv.Format = DXGI_FORMAT_R32_FLOAT;
    sv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    sv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    sv.Texture2D.MipLevels = 1;
    device->CreateShaderResourceView(smallDepth, &sv, cpuSrvHandle(smallDepthSrv));
    LOG_INFO("the smaller world: the map's ground and houses drawn at %dx%d (%.0f %% of the %dx%d picture), the "
             "characters, the effects and the interface at the picture's own pixels - Direct3D 12",
             size.width, size.height, worldShare * 100.0, width, height);
    return true;
}

// The picture cleared whole: may its ground and houses go into the small one. Nothing is drawn there before the first
// of them comes - the login and the loading screens have none
void Renderer::Impl::noteSmallWorld(const ClearCmd& c) {
    smallMay = (c.flags & 3) == 3 && smallworld::wanted(worldShare, upscale, int(samples), width, height);
    smallClear[0] = float((c.argb >> 16) & 255) / 255.0f;
    smallClear[1] = float((c.argb >> 8) & 255) / 255.0f;
    smallClear[2] = float(c.argb & 255) / 255.0f;
    smallClear[3] = 1.0f;
    smallClearZ = c.z;
    if (!smallMay && smallWorld && worldShare >= 1.0) {  // the mode switched off
        releaseSmallWorld();
        LOG_INFO("the smaller world: off, the world drawn whole");
    }
}

void Renderer::Impl::placeSmallViewport() {
    smallViewport = D3D12_VIEWPORT{0.0f, 0.0f, float(smallWidth), float(smallHeight), gameViewport.minZ,
                                   gameViewport.maxZ};
    const Rect r = scaleRect(gameViewport.rect, scale * smallShare);
    const LONG left = std::max(r.left, 0), top = std::max(r.top, 0);
    smallScissor = D3D12_RECT{left, top, std::max<LONG>(left, std::min(r.right, smallWidth)),
                              std::max<LONG>(top, std::min(r.bottom, smallHeight))};
}

// Does a draw of the world go into the small picture - its first one opens it
bool Renderer::Impl::drawnSmall() {
    if (smallOpen || !smallMay) return smallOpen;
    smallMay = false;
    if (!ensureSmallWorld()) return false;
    smallOpen = true;
    smallShare = worldShare;
    placeSmallViewport();
    bindPass(kPassSmall);
    list->ClearRenderTargetView(rtvHandle(kRtvSmall), smallClear, 0, nullptr);
    list->ClearDepthStencilView(dsvHandle(kDsvSmall), D3D12_CLEAR_FLAG_DEPTH, smallClearZ, 0, 0, nullptr);
    return true;
}

// The ground and the houses done: into the whole picture with their depth, every pixel of it. What is drawn from here
// on goes straight there. False: a new list could not begin
bool Renderer::Impl::liftSmallWorld() {
    smallMay = false;
    if (!smallOpen) return true;
    crumb("the smaller world into the picture");
    StageSetup linearClamp;
    linearClamp.addressU = linearClamp.addressV = d3d7::TADDRESS_CLAMP;
    linearClamp.magFilter = d3d7::TFG_LINEAR;
    linearClamp.minFilter = d3d7::TFN_LINEAR;
    linearClamp.mipFilter = d3d7::TFP_NONE;
    if (!makeRoom(linearClamp, linearClamp, 0)) return false;  // first: a new list starts before the pass
    smallOpen = false;
    const D3D12_GPU_DESCRIPTOR_HANDLE samplers = samplerTable(linearClamp, linearClamp, 0);
    const D3D12_GPU_DESCRIPTOR_HANDLE pictures = textureTable(smallSrv, smallDepthSrv);
    transition(smallWorld, smallState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    transition(smallDepth, smallDepthState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    transition(target, targetState, D3D12_RESOURCE_STATE_RENDER_TARGET);
    transition(depth, depthState, D3D12_RESOURCE_STATE_DEPTH_WRITE);
    const D3D12_CPU_DESCRIPTOR_HANDLE rtv = rtvHandle(kRtvTarget), dsv = dsvHandle();
    const D3D12_VIEWPORT vp{0.0f, 0.0f, float(width), float(height), 0.0f, 1.0f};
    const D3D12_RECT whole{0, 0, width, height};
    list->OMSetRenderTargets(1, &rtv, FALSE, &dsv);
    list->RSSetViewports(1, &vp);
    list->RSSetScissorRects(1, &whole);
    list->SetGraphicsRootSignature(root);
    list->SetPipelineState(smallLiftPipeline);
    Constants c{};
    c.sourceClamp[0] = float(smallWidth);
    c.sourceClamp[1] = float(smallHeight);
    c.footprint = float(smallShare);
    list->SetGraphicsRoot32BitConstants(kRootConstants, kConstantCount, &c, 0);
    list->SetGraphicsRootDescriptorTable(kRootTextures, pictures);
    list->SetGraphicsRootDescriptorTable(kRootSamplers, samplers);
    list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    list->DrawInstanced(3, 1, 0, 0);
    boundPipeline = nullptr;  // the next draws bind everything again
    boundTextures = boundSamplers = ~0ull;
    pass = kPassNone;
    sceneDepthFresh = false;
    return true;
}

}  // namespace uagfx::gpu
