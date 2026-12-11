#include <windows.h>

#include <d3d12.h>

#include <algorithm>
#include <cstring>
#include <string>

#include "core/game_camera.hpp"
#include "core/holiday.hpp"
#include "core/holiday_tree.hpp"
#include "core/holiday_sprites.hpp"
#include "core/outdoors.hpp"
#include "core/view3d.hpp"
#include "win/gpu/impl.hpp"
#include "win/log.hpp"

namespace uagfx::gpu {

// 3.0.25-beta.6 (the owner 9.12 «делай все, все нравится» - the seasons page's 21 and 23): the holiday's lights -
// a town's garlands along its roofs (MapWorld::garlands, [effects] holiday_garlands) and the new year's fireworks
// ([effects] holiday_fireworks) - turned to the screen (core/holiday_sprites) and added over the world by
// holiday_vs/holiday_ps, before the bloom. The days by the computer's calendar and clock (core/holiday)

namespace {

struct Clock {
    int month = 1, day = 1, hour = 0, minute = 0;
    double second = 0.0;
};

Clock localClock() {
    SYSTEMTIME t;
    GetLocalTime(&t);
    return Clock{int(t.wMonth), int(t.wDay), int(t.wHour), int(t.wMinute),
                 double(t.wSecond) + double(t.wMilliseconds) / 1000.0};
}

}  // namespace

bool Renderer::Impl::garlandsWanted() const {
    if (!effects.seasons || !effects.holidayGarlands || !mapOutdoors || !town(mapName)) return false;
    const Clock c = localClock();
    return holiday::on(effects.holiday, c.month, c.day);
}

// 3.0.25-beta.41: as win/updates_hook puts the tree into Prontera's map - the seasons on, [effects] holiday_tree, the
// holiday's days; 3.0.25-beta.46 the five towns' by [effects] holiday_town_trees
bool Renderer::Impl::holidayTreeShown() const {
    if (!effects.seasons || !holiday::treeShown(mapName, effects.holidayTree, effects.holidayTownTrees)) return false;
    const Clock c = localClock();
    return holiday::on(effects.holiday, c.month, c.day);
}

// 3.0.25-beta.46 (the owner 12.12 «делай 1,4,5,6» - the Christmas ideas' 5): the first star of the Holy Supper in the
// 3D sky - [effects] holiday_star with the seasons on, under the open sky, on its evening by the computer's calendar;
// over where the map's sun sets (view3d::firstStarPart; skyAlong draws it as the night comes)
int Renderer::Impl::firstStarPartNow() const {
    if (!effects.seasons || !effects.holidayStar || !mapOutdoors) return 0;
    const Clock c = localClock();
    if (!holiday::firstStarOn(effects.holiday, c.month, c.day, c.hour)) return 0;
    float way[3] = {0.0f, 0.0f, 0.0f};
    const bool lit = mapSun(way);
    const int part = view3d::firstStarPart(effects.dayCycle, way);
    if (firstStarToldFor != mapName) {
        firstStarToldFor = mapName;
        LOG_INFO("3D sky: the first star over %s - %d of 256 round the horizon (%s), as the night comes",
                 mapName.c_str(), part >> view3d::kFirstStarShift,
                 !lit ? "no light known" : effects.dayCycle ? "where the sun sets at 20:00" : "by the map's light");
    }
    return part;
}

// 3.0.25-beta.46 (the owner 12.12 «делай 1,4,5,6» - the Christmas ideas' 1): Santa's sleigh - [effects]
// holiday_sleigh with the seasons on, the holiday's days by the computer's calendar, the night come (nightNow)
bool Renderer::Impl::sleighWanted() const {
    if (!effects.seasons || !effects.holidaySleigh || effects.nightNow < sleigh::kNightFrom) return false;
    const Clock c = localClock();
    return holiday::on(effects.holiday, c.month, c.day);
}

float Renderer::Impl::fireworksNow() const {
    if (!effects.seasons || !effects.holidayFireworks || !mapOutdoors) return 0.0f;
    const Clock c = localClock();
    return holiday::fireworksAt(effects.holiday, c.month, c.day, c.hour, c.minute, c.second);
}

bool Renderer::Impl::iciclesWanted() const {
    return effects.seasons && effects.seasonIcicles && mapOutdoors && mapYear.snow > 0.0f && town(mapName);
}

bool Renderer::Impl::breathWanted() const {
    return effects.seasons && effects.seasonBreath && mapOutdoors && mapYear.snow > 0.0f;
}

// 3.0.25-beta.13: the players' mouths this frame - their round shadows and sprites in the record from `from` on (the
// sprite caches' cells as the textures hold them now), into the world - and the breath followed on
breath::TextureOf Renderer::Impl::spriteCellsOf() {
    return [this](uint32_t id, breath::TextureCells& t) {
        const auto it = textures.find(id);
        if (it == textures.end()) return false;
        t.cells = &it->second.spriteCells;
        t.width = it->second.width;
        t.height = it->second.height;
        return true;
    };
}

void Renderer::Impl::noteBreath(const FrameRecord& rec, size_t from) {
    breathNoted = true;
    if (!viewToWorldValid) return;
    const std::vector<breath::Mouth> mouths =
        breath::mouthsOf(rec, from, spriteCellsOf(), viewToWorld, camera::projectionFor(gameWidth, gameHeight));
    breathTracker.update(mouths, float(effectSeconds()), windNow.x * windNow.strength, windNow.z * windNow.strength);
    if (breathLoggedMap != mapName && !mouths.empty()) {
        breathLoggedMap = mapName;
        LOG_INFO("breath: on %s - %u characters breathing in the frost", mapName.c_str(), unsigned(mouths.size()));
    }
}

// 3.0.25-beta.42 ([effects] footprints_by_gait): the frame's round shadows from `from` on with the gaits of the
// layers standing on them (core/gait) - noteFoot takes each shadow's by its draw; told once a map that shows one not
// on its feet
void Renderer::Impl::noteGaits(const FrameRecord& rec, size_t from) {
    gaitsNoted = true;
    frameGaits = gait::shadowsOf(rec, from, spriteCellsOf());
    if (gaitsLoggedMap == mapName) return;
    unsigned by[5] = {};
    for (const gait::ShadowGait& s : frameGaits) ++by[std::min(size_t(s.gait), size_t(4))];
    if (!by[2] && !by[3] && !by[4]) return;
    gaitsLoggedMap = mapName;
    LOG_INFO("footprints by gait on %s: %u round shadows - %u on feet, %u hopping, %u crawling, %u flying, %u not "
             "known",
             mapName.c_str(), unsigned(frameGaits.size()), by[1], by[2], by[3], by[4], by[0]);
}

bool Renderer::Impl::holidayDue() const {
    if (holidayDone || !groundDrawn || !holidayVs || !holidayPs) return false;
    return (garlandsWanted() && !mapWorld.garlands().empty()) || fireworksNow() > 0.0f ||
           (iciclesWanted() && !mapWorld.icicles().empty()) ||  // 3.0.25-beta.13
           (breathWanted() && !breathTracker.puffs().empty());
}

bool Renderer::Impl::applyHoliday() {
    holidayDone = true;
    crumb("holiday lights");
    if (!viewToWorldValid) return true;
    const bool wantGarlands = garlandsWanted();
    const float fireworks = fireworksNow();
    static const std::vector<garlands::Bulb> kNone;
    const std::vector<garlands::Bulb>& bulbs = wantGarlands ? mapWorld.garlands() : kNone;
    const float* m = viewToWorld;
    holiday_sprites::View v;
    v.viewToWorld = m;
    v.proj = camera::projectionFor(gameWidth, gameHeight);
    v.scale = float(upscale ? worldScale : scale);
    v.jitterX = upscale ? jitter[0] : 0.0f;
    v.jitterY = upscale ? jitter[1] : 0.0f;
    v.width = sceneWidth;
    v.height = sceneHeight;
    v.wide = camera::wideView();
    v.axes = mapWorld.axes();
    if (cameraValid && cameraTargetZ > 0.0f) {  // the point the camera looks at: the character
        const float tz = cameraTargetZ;
        v.centre[0] = tz * m[6] + m[9];
        v.centre[1] = tz * m[7] + m[10];
        v.centre[2] = tz * m[8] + m[11];
        v.centreKnown = true;
    }
    static holiday_sprites::Frame frame;  // 120 KB: not on the stack
    const float night = float(std::clamp(effects.nightNow, 0, 100)) / 100.0f;
    holiday_sprites::Winter winter;  // 3.0.25-beta.13
    if (iciclesWanted()) winter.icicles = &mapWorld.icicles();
    if (breathWanted()) winter.puffs = &breathTracker.puffs();
    holiday_sprites::build(v, bulbs, winter, night, effectSeconds(), fireworks, frame);
    if (holidayLoggedMap != mapName || (fireworks > 0.0f) != holidayFireworksLogged) {
        holidayLoggedMap = mapName;
        holidayFireworksLogged = fireworks > 0.0f;
        LOG_INFO("holiday lights: on %s - %u garland bulbs (%u in sight), %u icicles (%u in sight)%s", mapName.c_str(),
                 unsigned(bulbs.size()), frame.bulbs, winter.icicles ? unsigned(winter.icicles->size()) : 0u,
                 frame.icicles, fireworks > 0.0f ? ", the fireworks" : "");
    }
    if (!frame.count) return true;
    if (!ensureScene("holiday lights")) return true;
    ID3D12PipelineState* pso = holidayPipeline(upscale ? 1 : samples);
    if (!pso) return true;
    if (!holidayData) {
        holidayData = createTexture2D(device, int(holiday_sprites::kMost * 3), 1, 1, DXGI_FORMAT_R32G32B32A32_FLOAT,
                                      D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_COPY_DEST, nullptr);
        holidayDataSrv = holidayData ? allocSrv() : kNoSrv;
        if (!holidayData || holidayDataSrv == kNoSrv) {
            LOG_ERROR("holiday lights: no memory for their list: none");
            releaseCom(holidayData);
            releaseCom(holidayPs);  // not tried again
            return true;
        }
        holidayDataState = D3D12_RESOURCE_STATE_COPY_DEST;
        device->CreateShaderResourceView(holidayData, nullptr, cpuSrvHandle(holidayDataSrv));
    }
    const UINT bytes = UINT(frame.count * 3 * sizeof frame.data[0]);
    const UINT pitch = (bytes + D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1) & ~UINT(D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1);
    const Upload u = allocUpload(pitch, D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT);
    if (!u.cpu) return true;
    std::memcpy(u.cpu, frame.data, bytes);
    D3D12_TEXTURE_COPY_LOCATION src{}, to{};
    src.pResource = slots[slot].upload;
    src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    src.PlacedFootprint.Offset = u.offset;
    src.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
    src.PlacedFootprint.Footprint.Width = UINT(frame.count * 3);
    src.PlacedFootprint.Footprint.Height = 1;
    src.PlacedFootprint.Footprint.Depth = 1;
    src.PlacedFootprint.Footprint.RowPitch = pitch;
    to.pResource = holidayData;
    to.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    if (!copySceneDepth()) return false;
    transition(holidayData, holidayDataState, D3D12_RESOURCE_STATE_COPY_DEST);
    list->CopyTextureRegion(&to, 0, 0, 0, &src, nullptr);
    // read by the vertex shader (the quads' places) and the pixel shader
    transition(holidayData, holidayDataState,
               D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    Constants c{};
    const camera::Projection& proj = v.proj;
    const float pv[6] = {proj.f0, proj.f1, proj.cx, proj.cy, proj.nearZ, proj.farZ};
    std::copy(pv, pv + 6, c.projection);
    c.scale = v.scale;
    c.jitter[0] = v.jitterX;
    c.jitter[1] = v.jitterY;
    const int w = sceneWidth, ht = sceneHeight;
    c.uiPixels[0] = float(w);
    c.uiPixels[1] = float(ht);
    D3D12_RECT clip{LONG(std::clamp(frame.x0, 0.0f, float(w))), LONG(std::clamp(frame.y0, 0.0f, float(ht))),
                    LONG(std::clamp(frame.x1 + 1.0f, 0.0f, float(w))),
                    LONG(std::clamp(frame.y1 + 1.0f, 0.0f, float(ht)))};
    if (clip.right <= clip.left || clip.bottom <= clip.top) return true;
    const UINT vertices = UINT(6 * frame.count);
    if (upscale)
        return effectPass(pso, world, worldState, rtvHandle(kRtvWorld), w, ht, c, sceneColorSrv, true, holidayDataSrv,
                          &clip, vertices);
    return effectPass(pso, target, targetState, rtvHandle(kRtvTarget), w, ht, c, sceneColorSrv, true, holidayDataSrv,
                      &clip, vertices);
}

// Added over the world (its alpha 0: the lights' colours added), the quads holiday_vs makes - onto the target
// (B8G8R8A8, its samples) or the upscaled world
ID3D12PipelineState* Renderer::Impl::holidayPipeline(UINT n) {
    const UINT code = n >= 8 ? 3 : n >= 4 ? 2 : n >= 2 ? 1 : 0;
    if (holidayPipelines[code] || !holidayPs || !holidayVs) return holidayPipelines[code];
    D3D12_GRAPHICS_PIPELINE_STATE_DESC p =
        fullScreenPipeline(root, holidayVs, holidayPs, DXGI_FORMAT_B8G8R8A8_UNORM, 1u << code);
    D3D12_RENDER_TARGET_BLEND_DESC& b = p.BlendState.RenderTarget[0];
    b.BlendEnable = TRUE;
    b.SrcBlend = D3D12_BLEND_ONE;
    b.DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
    b.BlendOp = D3D12_BLEND_OP_ADD;
    b.SrcBlendAlpha = D3D12_BLEND_ZERO;
    b.DestBlendAlpha = D3D12_BLEND_ONE;
    b.BlendOpAlpha = D3D12_BLEND_OP_ADD;
    b.LogicOp = D3D12_LOGIC_OP_NOOP;
    b.RenderTargetWriteMask =
        D3D12_COLOR_WRITE_ENABLE_RED | D3D12_COLOR_WRITE_ENABLE_GREEN | D3D12_COLOR_WRITE_ENABLE_BLUE;
    if (FAILED(device->CreateGraphicsPipelineState(&p, __uuidof(ID3D12PipelineState),
                                                   reinterpret_cast<void**>(&holidayPipelines[code])))) {
        LOG_ERROR("holiday lights: the pipeline onto %u samples failed: none", 1u << code);
        holidayPipelines[code] = nullptr;
        releaseCom(holidayPs);  // not tried again
    }
    return holidayPipelines[code];
}

}  // namespace uagfx::gpu
