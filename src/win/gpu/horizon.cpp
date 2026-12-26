// 3.0.22-beta.11 (the owner 19.11: «я хочу панорамы горизонта в клиенте красивые»; core/horizon): Direct3D 12's horizon
// panorama - a 360° strip laid over the sky by skyPanorama (haze.cpp skyPass binds it). 3.0.24-beta.58 (the owner
// 28.11: «то что игрок описал, но для каждой карты и местности отдельно»; the real horizon): the strip baked on the CPU
// by win/gpu/horizon_baker (the map's real neighbours, or its climate off the world sheet) and copied in here a few
// rows a frame (core realhz::Show) - the card's bake (horizon_bake_ps) gone
#include <windows.h>
#include <d3d12.h>

#include <algorithm>
#include <cstring>

#include "core/effect_groups.hpp"
#include "core/game_camera.hpp"
#include "core/horizon.hpp"
#include "core/view3d.hpp"
#include "win/gpu/impl.hpp"
#include "win/log.hpp"

namespace uagfx::gpu {
namespace {

constexpr UINT64 kHorizonBytesAFrame = 4ull << 20;  // the rows a frame copies (a slot's upload buffer is 32 MB)

}  // namespace

bool Renderer::Impl::horizonTextures(int w, int h) {
    if (horizonTex[0] && horizonTex[1] && horizonW == w && horizonH == h) return true;
    for (ID3D12Resource*& t : horizonTex) {
        discard(t);
        t = nullptr;
    }
    horizonW = horizonH = 0;
    static const char* const kNames[2] = {"the horizon's land", "the horizon's light"};
    for (int k = 0; k < 2; ++k) {
        horizonTex[k] = createTexture2D(device, w, h, 1, DXGI_FORMAT_R8G8B8A8_UNORM, D3D12_RESOURCE_FLAG_NONE,
                                        D3D12_RESOURCE_STATE_COPY_DEST, nullptr);
        horizonState[k] = D3D12_RESOURCE_STATE_COPY_DEST;
        if (!horizonTex[k]) {
            LOG_ERROR("horizon: no video memory for its strip at %dx%d - the far land stays away", w, h);
            return false;
        }
        nameResource(horizonTex[k], kNames[k]);
        device->CreateShaderResourceView(horizonTex[k], nullptr, cpuSrvHandle(horizonSrv[k]));
    }
    horizonW = w;
    horizonH = h;
    return true;
}

bool Renderer::Impl::horizonUploadRows() {
    const int w = horizonPending.w;
    const UINT64 align = D3D12_TEXTURE_DATA_PITCH_ALIGNMENT;
    const UINT pitch = UINT((UINT64(w) * 4 + align - 1) / align * align);
    int layer = 0, row0 = 0, rows = 0;
    if (!horizonShow.next(int(std::max<UINT64>(1, kHorizonBytesAFrame / pitch)), layer, row0, rows)) return true;
    const Upload u = allocUpload(UINT64(pitch) * UINT64(rows), D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT);
    if (!u.cpu) return false;
    const std::vector<uint8_t>& from = layer == 0 ? horizonPending.land : horizonPending.light;
    for (int y = 0; y < rows; ++y)
        std::memcpy(u.cpu + size_t(y) * pitch, from.data() + size_t(row0 + y) * size_t(w) * 4, size_t(w) * 4);
    D3D12_TEXTURE_COPY_LOCATION src{}, to{};
    src.pResource = slots[slot].upload;
    src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    src.PlacedFootprint.Offset = u.offset;
    src.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    src.PlacedFootprint.Footprint.Width = UINT(w);
    src.PlacedFootprint.Footprint.Height = UINT(rows);
    src.PlacedFootprint.Footprint.Depth = 1;
    src.PlacedFootprint.Footprint.RowPitch = pitch;
    to.pResource = horizonTex[layer];
    to.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    to.SubresourceIndex = 0;
    transition(horizonTex[layer], horizonState[layer], D3D12_RESOURCE_STATE_COPY_DEST);
    list->CopyTextureRegion(&to, 0, UINT(row0), 0, &src, nullptr);
    horizonShow.advance(rows, GetTickCount64(), !mapPictures);
    if (!horizonShow.uploading) {
        LOG_INFO("horizon: %s - shown%s (%s, %dx%d)", horizonPending.ask.map.c_str(),
                 mapPictures ? "" : " from its first picture on",
                 horizonPending.real ? "its neighbours" : "its climate", horizonPending.w, horizonPending.h);
        horizonPending = HorizonBaker::Result{};  // its rows are on the card
    }
    return true;
}

// The strip of the map shown asked for, `key` its ask's text; false: none is drawn here
bool Renderer::Impl::askHorizon(std::string& key) {
    if (horizonFailed) return false;
    // 3.0.22-beta.17: hung as the sky's parts take it - by its name, or no land made past its edges (skyPartsNow)
    const OwnGround* own = mapWorld.ownGround();
    const bool hung = view3d::hungMap(mapName) || (own && own->outskirts.chunks.empty());
    if (!horizon::wanted(effects.skyPanorama, camera::wideView(), mapOutdoors, hung)) return false;
    const ground_heights::Ground* g = mapWorld.ground();
    if (!g || g->width <= 0 || g->height <= 0) return false;  // the map's ground not read yet: its size not known
    const horizon::Level level = horizon::levelForCard(effect_groups::cardLevel(true, adapterMb));
    // 3.0.24-beta.61: the near ring drawn in 3D - the strip leaves out what it draws
    const OwnGround* ringOf = nearRingDrawn() ? mapWorld.ownGround() : nullptr;
    const float nearCut = ringOf ? std::max(0.0f, ringOf->nearReach - float(std::max(ringOf->width, ringOf->height)) *
                                                                       ringOf->zoom * 0.5f)
                                 : 0.0f;
    const HorizonBaker::Ask a =
        horizonAsk(mapName, gameDir, effects.farLandmarks, effects.worldSea, level, *g, mapWorld.axes(),
                   mapWorld.world(), nearCut, ringOf ? &ringOf->end : nullptr);
    horizonBaker.ask(a);
    key = a.text();
    return true;
}

// The last one asked for taken, once its thread has it; true: rows of it to go up
bool Renderer::Impl::takeHorizon() {
    HorizonBaker::Result r;
    if (horizonBaker.take(r)) {
        if (!horizonTextures(r.w, r.h)) {
            horizonFailed = true;
            return false;
        }
        horizonShow.start(r.w, r.h, r.ask.text());
        horizonPending = std::move(r);
    }
    return horizonShow.uploading;
}

// Whether the strip on the card is the one asked for, all of it up - and how far it is eased in
void Renderer::Impl::showHorizon(const std::string& key) {
    horizonFade = horizonShow.fade(key, GetTickCount64());
    horizonShown = horizonFade > 0.0f && !horizonFailed;
}

void Renderer::Impl::horizonFrame() {
    horizonShown = false;
    std::string key;
    if (!askHorizon(key) || (takeHorizon() && !horizonUploadRows())) return;
    showHorizon(key);
}

}  // namespace uagfx::gpu
