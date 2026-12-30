#include <windows.h>

#include <d3d12.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include "core/d3d7.hpp"
#include "core/frame.hpp"
#include "core/game_camera.hpp"
#include "core/put_up.hpp"
#include "core/sun_shadows.hpp"
#include "win/gpu/impl.hpp"
#include "win/log.hpp"

namespace uagfx::gpu {
namespace {

constexpr UINT kSunStride = sun_shadows::kCasterFloats * sizeof(float);
constexpr uint64_t kSunPiece = 2ull << 20;  // bytes of them put up at a time, about: a millisecond's work at the most

// the rows of `bytes` each a piece holds
int rowsAPiece(uint64_t bytes) { return int(std::max<uint64_t>(kSunPiece / bytes, 1)); }

// the ground's lightmaps there to be made without their painted shadows (a 32-bit renderer lets them go)
bool lightKept(const OwnGround& g) {
    const terrain::Atlas& a = g.atlas;
    return !g.sunless.tops.empty() && a.width > 0 && a.height > 0 &&
           a.argb.size() >= size_t(a.width) * size_t(a.height);
}

// a buffer in the card's own memory, to be copied into
ID3D12Resource* cardBuffer(ID3D12Device* device, UINT64 bytes) {
    D3D12_HEAP_PROPERTIES heap{};
    heap.Type = D3D12_HEAP_TYPE_DEFAULT;
    D3D12_RESOURCE_DESC desc{};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    desc.Width = bytes;
    desc.Height = 1;
    desc.DepthOrArraySize = 1;
    desc.MipLevels = 1;
    desc.Format = DXGI_FORMAT_UNKNOWN;
    desc.SampleDesc.Count = 1;
    desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    ID3D12Resource* made = nullptr;
    if (FAILED(device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_COPY_DEST,
                                               nullptr, __uuidof(ID3D12Resource), reinterpret_cast<void**>(&made))))
        return nullptr;
    return made;
}

}  // namespace

// 3.0.27-beta.78 (F183): a picture's, or a pause's, share of the shadows' parts - by core/put_up, as the own world's
struct Renderer::Impl::SunTurn {
    Impl& m;
    putup::Now now;
    double bytes = 0.0;
    LARGE_INTEGER began{};

    SunTurn(Impl& impl, int inList) : m(impl) {
        now.first = m.mapPictures == 1;
        now.most = m.putMost;
        now.inList = inList;
        QueryPerformanceCounter(&began);
    }
    // whether there is time for `more` bytes, and room - in the map's first picture always (allocUpload makes it): the
    // own ground is under way in this list, it cannot go on in another
    bool takes(uint64_t more) {
        const Slot& s = m.slots[m.slot];
        now.ms = msSince(began);
        now.room = now.first ? ~0ull : s.size - std::min(s.used, s.size);
        return putup::next(now, more) == putup::Go::Put;
    }
    void put(uint64_t those) { ++now.inList, bytes += double(those); }
};

// The ground's light without its painted shadows, the own ground drawn with it while the shadows are; true: all up
bool Renderer::Impl::putSunlessLight(const OwnGround& g, SunTurn& turn) {
    OwnState& o = ownState;
    if (!o.atlasSunless) {
        o.atlasSunless = ownTexture(g.atlas.width, g.atlas.height, 1);
        o.atlasSunlessRow = 0;
        if (!o.atlasSunless) {
            LOG_ERROR("sun shadows: no memory on the card for the ground's light without the painted shadows - off");
            sunShadowsFailed = true;
            return false;
        }
    }
    Texture& light = textures[o.atlasSunless];
    const uint64_t row = uint64_t(g.atlas.width) * 4;
    while (o.atlasSunlessRow < g.atlas.height) {
        const int rows = std::min(rowsAPiece(row), g.atlas.height - o.atlasSunlessRow);
        const uint64_t bytes = row * uint64_t(rows);
        const auto fill = [&](uint8_t* to, size_t pitch) {
            sun_shadows::sunlessRows(g.atlas, g.sunless, o.atlasSunlessRow, rows, reinterpret_cast<uint32_t*>(to),
                                     pitch / 4);
        };
        if (!turn.takes(bytes) || !putRows(light.resource, light.state, DXGI_FORMAT_B8G8R8A8_UNORM, g.atlas.width,
                                           o.atlasSunlessRow, rows, fill))
            return false;
        turn.put(bytes);
        o.atlasSunlessRow += rows;
    }
    return true;
}

// The casters' buffers made; false: none - nothing casts there, or no memory on the card for them
bool Renderer::Impl::beginSunBuffers(const OwnGround& g, const sun_shadows::Casters& casters) {
    if (sunGoing.begun) return sunVertices != nullptr;
    sunGoing.begun = true;
    discard(sunVertices);
    discard(sunIndices);
    sunVertices = sunIndices = nullptr;
    sunTopsUp = false;
    sunRuns = casters.runs;
    if (sunRuns.empty()) return false;
    sunVertexBytes = casters.vertices.size() * sizeof(float);
    sunIndexBytes = casters.indices.size() * sizeof(uint32_t);
    sunVertices = cardBuffer(device, sunVertexBytes);
    sunIndices = cardBuffer(device, sunIndexBytes);
    if (!sunVertices || !sunIndices) {
        LOG_ERROR("sun shadows: no memory on the card for %s's casters (%.1f MB) - none on this map", g.map.c_str(),
                  double(sunVertexBytes + sunIndexBytes) / 1048576.0);
        releaseCom(sunVertices);
        releaseCom(sunIndices);
        return false;
    }
    nameResource(sunVertices, "sun shadows' vertices");
    nameResource(sunIndices, "sun shadows' indices");
    return true;
}

// `all` bytes into one of them, `up` of them there already; true: whole, to be read as `last`
bool Renderer::Impl::putSunBuffer(ID3D12Resource* into, const void* from, uint64_t all, uint64_t& up,
                                  D3D12_RESOURCE_STATES last, SunTurn& turn) {
    while (up < all) {
        const uint64_t bytes = std::min(all - up, kSunPiece);
        if (!turn.takes(bytes)) return false;
        const Upload u = allocUpload(bytes, 16);
        if (!u.cpu) return false;
        std::memcpy(u.cpu, static_cast<const uint8_t*>(from) + up, size_t(bytes));
        flushDraws();  // the draws gathered so far before the copies
        list->CopyBufferRegion(into, up, slots[slot].upload, u.offset, bytes);
        turn.put(bytes);
        up += bytes;
        // (in this list alone it is in its copies' state: a buffer has none between two)
        D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_COPY_DEST;
        if (up == all) transition(into, state, last);
    }
    return true;
}

// The map's own tops (3.0.27-beta.60); true: up, or not to be told at all - none, no memory on the card
bool Renderer::Impl::putSunTops(const sun_shadows::Tops& tops, SunTurn& turn) {
    if (tops.texels.empty() || !makeCells(sunTops, sunTopsState, sunTopsSrv, sunTopsWidth, sunTopsHeight, tops.width,
                                          tops.height, "sun shadows' tops"))
        return true;
    int& up = sunGoing.topsRow;
    const uint64_t row = uint64_t(tops.width) * 16;
    while (up < tops.height) {
        const int rows = std::min(rowsAPiece(row), tops.height - up);
        const uint64_t bytes = row * uint64_t(rows);
        if (!turn.takes(bytes) || !putCells(sunTops, sunTopsState, tops.width, tops.texels.data(), up, rows))
            return false;
        turn.put(bytes);
        up += rows;
    }
    transition(sunTops, sunTopsState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    sunTopsUp = true;
    return true;
}

// All that casts them (core castersOf) - one buffer of vertices, one of indices - and the tops; true: all up. Worked
// out by the map's reader, or here where it was read without them
bool Renderer::Impl::putSunCasters(const OwnGround& g, SunTurn& turn) {
    SunGoing& s = sunGoing;
    if (s.done) return sunVertices != nullptr;
    if (!s.begun && !g.sunMade) s.casters = sunCastersOf(g), s.tops = sunTopsOf(g);
    const sun_shadows::Casters& casters = g.sunMade ? g.sunCasters : s.casters;
    const sun_shadows::Tops& tops = g.sunMade ? g.sunTops : s.tops;
    const bool cast = beginSunBuffers(g, casters);
    if (cast && !(putSunBuffer(sunVertices, casters.vertices.data(), sunVertexBytes, s.vertices,
                               D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER, turn) &&
                  putSunBuffer(sunIndices, casters.indices.data(), sunIndexBytes, s.indices,
                               D3D12_RESOURCE_STATE_INDEX_BUFFER, turn) &&
                  putSunTops(tops, turn)))
        return false;
    s.done = true;
    if (cast)
        LOG_INFO("sun shadows: %s's casters on the card - its ground's %zu vertices and its models' %zu, %zu triangles "
                 "in %zu runs, %.1f MB; its tops %s, %dx%d places (%.1f MB); worked out %s", g.map.c_str(),
                 g.distant.vertices.size(), g.models.vertices.size(), casters.indices.size() / 3, casters.runs.size(),
                 double(sunVertexBytes + sunIndexBytes) / 1048576.0, sunTopsUp ? "told" : "not told", tops.width,
                 tops.height, double(tops.texels.size() * sizeof(float)) / 1048576.0,
                 g.sunMade ? "with the map" : "by the renderer");
    s.casters = sun_shadows::Casters{};
    s.tops = sun_shadows::Tops{};
    mapWorld.sunUp();
    return cast;
}

bool Renderer::Impl::sunWaits(const OwnGround& g) const { return g.sunMade && sunShadowsSet() && lightKept(g); }

// 3.0.20-beta.50 (the owner's «делай 1-9», 2 - a trial of real shadows in the 3D view): what they need of a map onto
// the card. 3.0.27-beta.78 (F183; .76 on the owner's PC 26.12: 56 of the 128 ms of a load's longest record, the map's
// first picture): a piece at a time, as its world goes (putUpWorld) - in the load's pauses once that is up, what is
// left then in the pictures. True: all of them up, the shadows can be drawn
bool Renderer::Impl::putUpSun(const OwnGround& g, bool pause, int inList) {
    SunGoing& s = sunGoing;
    if (s.of != g.serial) s = SunGoing{}, s.of = g.serial;
    CpuTime putting(putTicks);
    SunTurn turn(*this, inList);
    const bool was = s.done, ready = putSunlessLight(g, turn) && putSunCasters(g, turn);
    s.ms += msSince(turn.began);
    s.bytes += turn.bytes;
    s.pausesBytes += pause ? turn.bytes : 0.0;
    if (s.done && !was)
        LOG_INFO("sun shadows: %s - %.1f MB of them put up in %.1f ms of the renderer's, %.1f MB while the map loaded",
                 g.map.c_str(), s.bytes / 1048576.0, s.ms, s.pausesBytes / 1048576.0);
    return ready;
}

// Whether they are drawn this picture: wanted, the own ground's pictures up, and all their own parts. The own ground is
// drawn with the light without the painted shadows when so - and the shadows must follow (sunShadowsDue)
bool Renderer::Impl::sunShadowsReady(const OwnGround& g) {
    const OwnState& o = ownState;
    // (its models' pictures up too - o.up: their holes cast none; the game's own ground kept - its walls or its ring
    // alone drawn: no shadows laid over it, 3.0.27-beta.78: and the ring keeps its painted ones as the game's does)
    if (!sunShadowsWanted() || !o.up || !o.atlas || g.serial != o.serial || g.wallsOnly || g.nearOnly) return false;
    if (!lightKept(g)) {
        if (sunShadowsLogged != g.map + "!") {
            sunShadowsLogged = g.map + "!";
            LOG_INFO("sun shadows: %s's lightmaps are not kept (a 32-bit renderer lets them go) - none on this map",
                     g.map.c_str());
        }
        return false;
    }
    return putUpSun(g, false, 0);
}

// The casters into the map of depths, from `box` (its places in c).
bool Renderer::Impl::drawSunMap(const OwnGround& g, const sun_shadows::Box& box, Constants& c) {
    StageSetup st;
    st.addressU = st.addressV = d3d7::TADDRESS_WRAP;
    st.magFilter = d3d7::TFG_LINEAR;
    st.minFilter = d3d7::TFN_LINEAR;
    st.mipFilter = d3d7::TFP_LINEAR;
    const int side = sun_shadows::kTexels;
    sunMapOf = 0;
    ++sunMapDrawn;
    flushDraws();
    transition(sunMap, sunMapState, D3D12_RESOURCE_STATE_DEPTH_WRITE);
    const D3D12_CPU_DESCRIPTOR_HANDLE dsv = dsvHandle(kDsvSun);
    list->OMSetRenderTargets(0, nullptr, FALSE, &dsv);
    list->ClearDepthStencilView(dsv, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);
    const D3D12_VIEWPORT vp{0.0f, 0.0f, float(side), float(side), 0.0f, 1.0f};
    const D3D12_RECT all{0, 0, side, side};
    const D3D12_VERTEX_BUFFER_VIEW vb{sunVertices->GetGPUVirtualAddress(), UINT(sunVertexBytes), kSunStride};
    const D3D12_INDEX_BUFFER_VIEW ib{sunIndices->GetGPUVirtualAddress(), UINT(sunIndexBytes), DXGI_FORMAT_R32_UINT};
    const auto lit = textures.find(ownState.atlas);  // a picture for a run without one (read by none)
    size_t draws = 0, holed = 0, missing = 0;
    boundPipeline = nullptr;
    for (const sun_shadows::CasterRun& run : sunRuns) {
        if (run.filler && ownState.fillerLeftOut) continue;  // 3.0.27-beta.24: as the picture has it
        UINT srv = kNoSrv;
        bool holes = false;
        if (run.texture >= 0 && size_t(run.texture) < ownState.modelIds.size()) {
            const auto tex = textures.find(ownState.modelIds[size_t(run.texture)]);
            if (tex != textures.end() && tex->second.resource) {
                transition(tex->second.resource, tex->second.state, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
                srv = tex->second.srv;
                holes = true;
            } else {
                ++missing;  // its picture not there now: whole, and the map drawn anew the next time
            }
        }
        if (srv == kNoSrv) {
            if (lit == textures.end() || !lit->second.resource) {
                ++missing;
                continue;
            }
            transition(lit->second.resource, lit->second.state, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            srv = lit->second.srv;
        }
        if (!makeRoom(st, st, 0, 2)) return false;
        const float footprint = holes ? 1.0f : 0.0f;
        // 3.0.27-beta.74: the state once - and again where makeRoom began another list (begin() leaves no pipeline)
        const bool anew = boundPipeline != sunCasterPso;
        if (anew) {
            list->OMSetRenderTargets(0, nullptr, FALSE, &dsv);
            list->SetGraphicsRootSignature(root);
            list->SetPipelineState(sunCasterPso);
            list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            list->IASetVertexBuffers(0, 1, &vb);
            list->IASetIndexBuffer(&ib);
            list->RSSetViewports(1, &vp);
            list->RSSetScissorRects(1, &all);
            list->SetGraphicsRootDescriptorTable(kRootSamplers, samplerTable(st, st, 0));
            boundPipeline = sunCasterPso;
        }
        if (anew || c.footprint != footprint) {
            c.footprint = footprint;
            list->SetGraphicsRoot32BitConstants(kRootConstants, kConstantCount, &c, 0);
        }
        list->SetGraphicsRootDescriptorTable(kRootTextures, textureTable(srv, srv));
        list->DrawIndexedInstanced(run.count, 1, run.first, 0, 0);
        ++draws;
        holed += holes ? 1 : 0;
    }
    transition(sunMap, sunMapState, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    boundPipeline = nullptr;  // the next draws bind everything again
    boundTextures = boundSamplers = ~0ull;
    pass = kPassNone;
    if (!missing) sunMapOf = sunGoing.of, sunMapFiller = ownState.fillerLeftOut, sunMapBox = box;
    if (sunShadowsLogged != g.map) {
        sunShadowsLogged = g.map;
        LOG_INFO("sun shadows: on %s - a map of %dx%d over %.0f units round the eye (%.2f a texel), %zu draws of the "
                 "casters (%zu with their pictures' holes), the way to the sun %.2f %.2f %.2f, the shade %.2f; the "
                 "ground's painted shadows out of its light, %s ([view3d] shadows, a trial)",
                 g.map.c_str(), side, side, double(2.0f * box.half), double(2.0f * box.half / float(side)), draws,
                 holed, double(box.toSun[0]), double(box.toSun[1]), double(box.toSun[2]), double(g.shade),
                 sunTopsUp ? "painted on again where its slopes and the far side of the box have them" : "whole");
    }
    return true;
}

// The map of depths from the sun's side, then the shadows over the picture (sun_shadow_ps, multiplied in).
bool Renderer::Impl::applySunShadows() {
    sunShadowsDone = true;
    crumb("sun shadows");
    const OwnGround* g = mapWorld.ownGround();
    if (!g || g->wallsOnly || g->nearOnly ||  // 3.0.23-beta.6: the walls alone (.24-beta.62: the ring) - no ground
        !sunVertices || !sunIndices || sunRuns.empty() || !ensureScene("sun shadows")) return true;
    ID3D12PipelineState* over = mulPipeline(sunShadowPs, sunShadowPipelines, upscale ? 1 : samples, "sun shadows");
    if (!over) return true;
    if (!sunCasterPso) {
        const D3D12_INPUT_ELEMENT_DESC layout[2] = {
            {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
            {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 12, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0}};
        D3D12_GRAPHICS_PIPELINE_STATE_DESC p{};
        p.pRootSignature = root;
        p.VS = {sunCasterVs->GetBufferPointer(), sunCasterVs->GetBufferSize()};
        p.PS = {sunCasterPs->GetBufferPointer(), sunCasterPs->GetBufferSize()};
        p.InputLayout = {layout, 2};
        p.SampleMask = UINT_MAX;
        p.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
        p.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
        p.RasterizerState.DepthClipEnable = FALSE;  // a caster nearer the sun than the box casts all the same
        p.RasterizerState.SlopeScaledDepthBias = 2.0f;
        p.DepthStencilState.DepthEnable = TRUE;
        p.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
        p.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_LESS;
        p.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        p.NumRenderTargets = 0;
        p.DSVFormat = DXGI_FORMAT_D32_FLOAT;
        p.SampleDesc.Count = 1;
        if (FAILED(device->CreateGraphicsPipelineState(&p, __uuidof(ID3D12PipelineState),
                                                       reinterpret_cast<void**>(&sunCasterPso)))) {
            LOG_ERROR("sun shadows: the casters' pipeline failed - off");
            sunCasterPso = nullptr;
            sunShadowsFailed = true;
            return true;
        }
    }
    const int side = sun_shadows::kTexels;
    if (!sunMap) {
        D3D12_CLEAR_VALUE clear{};
        clear.Format = DXGI_FORMAT_D32_FLOAT;
        clear.DepthStencil.Depth = 1.0f;
        sunMap = createTexture2D(device, side, side, 1, DXGI_FORMAT_R32_TYPELESS,
                                 D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL, D3D12_RESOURCE_STATE_DEPTH_WRITE, &clear);
        if (sunMap && sunMapSrv == kNoSrv) sunMapSrv = allocSrv();
        if (!sunMap || sunMapSrv == kNoSrv) {
            LOG_ERROR("sun shadows: no video memory for their map (%dx%d) - off", side, side);
            releaseCom(sunMap);
            sunShadowsFailed = true;
            return true;
        }
        nameResource(sunMap, "sun shadows' map");
        sunMapOf = 0;
        sunMapState = D3D12_RESOURCE_STATE_DEPTH_WRITE;
        D3D12_SHADER_RESOURCE_VIEW_DESC sv{};
        sv.Format = DXGI_FORMAT_R32_FLOAT;
        sv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        sv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        sv.Texture2D.MipLevels = 1;
        device->CreateShaderResourceView(sunMap, &sv, cpuSrvHandle(sunMapSrv));
        D3D12_DEPTH_STENCIL_VIEW_DESC dv{};
        dv.Format = DXGI_FORMAT_D32_FLOAT;
        dv.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
        device->CreateDepthStencilView(sunMap, &dv, dsvHandle(kDsvSun));
    }
    // the box round the eye, in the map file's places (the world's by the axes' signs)
    const map::Axes axes = mapWorld.axes().known() ? mapWorld.axes() : map::Axes{1, 1, 1};
    const float sign[3] = {float(axes.x), float(axes.y), float(axes.z)};
    float eye[3], ahead[3], focus[3];
    for (int k = 0; k < 3; ++k) {
        eye[k] = viewToWorld[9 + k] * sign[k];
        ahead[k] = viewToWorld[6 + k] * sign[k];
    }
    sun_shadows::focusOf(eye, ahead, sun_shadows::kHalf, focus);
    const sun_shadows::Box box = sun_shadows::boxAt(focus, g->toLight, sun_shadows::kHalf, sun_shadows::kDepth, side,
                                                    sun_shadows::kBoxStep);
    float aside[2];
    sun_shadows::asideOf(box, focus, aside);
    Constants c{};
    for (int k = 0; k < 3; ++k) {
        c.sourceRect[k] = box.right[k];
        c.sourceClamp[k] = box.up[k];
        c.fogColor[k] = box.toSun[k];
        c.twin[k] = box.middle[k];
    }
    c.sourceRect[3] = box.half;
    c.sourceClamp[3] = box.depth;
    // the map of depths: as it was drawn while the casters and the box are (3.0.27-beta.74, F179)
    const bool holds = sunMapOf && sunMapOf == sunGoing.of && sunMapFiller == ownState.fillerLeftOut &&
                       sun_shadows::sameBox(sunMapBox, box);
    if (!holds && !drawSunMap(*g, box, c)) return false;
    // the shadows over the picture
    if (!copySceneDepth()) return false;
    const int w = sceneWidth, h = sceneHeight;
    const camera::Projection proj = camera::projectionFor(gameWidth, gameHeight);
    const float pv[6] = {proj.f0, proj.f1, proj.cx, proj.cy, proj.nearZ, proj.farZ};
    std::copy(pv, pv + 6, c.projection);
    std::copy(viewToWorld, viewToWorld + 12, c.reproject);
    c.scale = float(upscale ? worldScale : scale);
    if (upscale) {
        c.jitter[0] = jitter[0];
        c.jitter[1] = jitter[1];
    }
    c.footprint = 0.0f;
    c.uiPixels[0] = float(w);
    c.uiPixels[1] = float(h);
    c.uiPixels[3] = float(side);
    // all of the map's own shade; 3.0.29-beta.18: softer by night and under a rain's clouds
    c.fogColor[3] = sun_shadows::shadeShare(float(std::clamp(effects.nightNow, 0, 100)) / 100.0f, overcastNow());
    c.twin[3] = g->shade;       // as dark as its makers painted theirs
    for (int k = 0; k < 3; ++k) c.hole[k] = sign[k];
    c.hole[3] = farBend.from;  // 3.0.27-beta.60 (F147): the land as it lies, before its bend
    c.hole[4] = farBend.k;
    c.hole[5] = aside[0], c.hole[6] = aside[1];  // 3.0.27-beta.74: their ends by the eye's own place, not the box's
    c.hole[7] = sunTopsUp ? 1.0f / g->zoom : 0.0f;  // the map's own tops told (t0); 0: each facet by its own way
    return worldPass(over, w, h, c, sunTopsUp ? sunTopsSrv : sunMapSrv, true, sunMapSrv);
}

}  // namespace uagfx::gpu
