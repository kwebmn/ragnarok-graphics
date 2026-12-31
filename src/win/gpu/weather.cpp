#include <windows.h>

#include "win/gpu/wall_clock.hpp"

#include <d3d12.h>

#include <algorithm>
#include <cmath>

#include "core/climate.hpp"
#include "core/game_camera.hpp"
#include "core/region_look.hpp"
#include "core/trees.hpp"
#include "win/gpu/impl.hpp"
#include "win/log.hpp"

namespace uagfx::gpu {

// 0.39: blended over the target (its samples) or the world under DLSS (one sample) by its alpha.
ID3D12PipelineState* Renderer::Impl::weatherPipeline(UINT n) {
    return alphaPipeline(weatherPs, weatherPipelines, n, "weather");
}

// Blended over by its alpha, RGB only (the weather, 0.64 the rain's splashes); null, and ps dropped, when it fails.
ID3D12PipelineState* Renderer::Impl::alphaPipeline(ID3DBlob*& ps, ID3D12PipelineState* (&pipelines)[4], UINT n,
                                                   const char* what) {
    return blendPipeline(ps, pipelines, n, what, 0);
}

// 0.73: added on, RGB only (the light in the air)
ID3D12PipelineState* Renderer::Impl::addPipeline(ID3DBlob*& ps, ID3D12PipelineState* (&pipelines)[4], UINT n,
                                                 const char* what) {
    return blendPipeline(ps, pipelines, n, what, 1);
}

// 0.77: multiplied onto the picture, RGB only (the sun's shadows)
ID3D12PipelineState* Renderer::Impl::mulPipeline(ID3DBlob*& ps, ID3D12PipelineState* (&pipelines)[4], UINT n,
                                                 const char* what) {
    return blendPipeline(ps, pipelines, n, what, 2);
}

ID3D12PipelineState* Renderer::Impl::blendPipeline(ID3DBlob*& ps, ID3D12PipelineState* (&pipelines)[4], UINT n,
                                                   const char* what, int mode, ID3DBlob* vs) {
    const UINT code = n >= 8 ? 3 : n >= 4 ? 2 : n >= 2 ? 1 : 0;
    if (pipelines[code] || !ps) return pipelines[code];
    D3D12_GRAPHICS_PIPELINE_STATE_DESC p =
        fullScreenPipeline(root, vs ? vs : presentVs, ps, DXGI_FORMAT_B8G8R8A8_UNORM, 1u << code);
    D3D12_RENDER_TARGET_BLEND_DESC& b = p.BlendState.RenderTarget[0];
    b.BlendEnable = TRUE;
    b.SrcBlend = mode == 1 || mode == 3 ? D3D12_BLEND_ONE : mode == 2 ? D3D12_BLEND_ZERO : D3D12_BLEND_SRC_ALPHA;
    b.DestBlend = mode == 1 ? D3D12_BLEND_ONE : mode == 2 ? D3D12_BLEND_SRC_COLOR : D3D12_BLEND_INV_SRC_ALPHA;
    b.BlendOp = D3D12_BLEND_OP_ADD;
    b.SrcBlendAlpha = mode == 4 ? D3D12_BLEND_ONE : D3D12_BLEND_ZERO;  // 3.0.20-beta.26: 4 its coverage laid in
    b.DestBlendAlpha = mode == 4 ? D3D12_BLEND_INV_SRC_ALPHA : D3D12_BLEND_ONE;
    b.BlendOpAlpha = D3D12_BLEND_OP_ADD;
    b.LogicOp = D3D12_LOGIC_OP_NOOP;
    b.RenderTargetWriteMask =
        mode == 4 ? D3D12_COLOR_WRITE_ENABLE_ALL
                  : D3D12_COLOR_WRITE_ENABLE_RED | D3D12_COLOR_WRITE_ENABLE_GREEN | D3D12_COLOR_WRITE_ENABLE_BLUE;
    if (FAILED(device->CreateGraphicsPipelineState(&p, __uuidof(ID3D12PipelineState),
                                                   reinterpret_cast<void**>(&pipelines[code])))) {
        LOG_ERROR("%s: the pipeline onto %u samples failed: none", what, 1u << code);
        pipelines[code] = nullptr;
        releaseCom(ps);  // not tried again
    }
    return pipelines[code];
}

float Renderer::Impl::sandStormNow() const {
    if (!effects.sandstorm || !effects.weather || mapWeather != weather::Kind::Sand || !mapWeatherWanted()) return 0.0f;
    return weather::stormAt(wallSeconds());
}

float Renderer::Impl::overcastNow() const {
    return weather::overcast(effects.overcast && mapWeatherWanted(), mapWeather);
}

// The world drawn and finished: the map's weather over it, in three layers from far to near - each moved by the
// camera's own moves a little (the near one the most), so that it hangs in the air rather than on the screen.
bool Renderer::Impl::applyWeather() {
    weatherDone = true;  // tried once a frame, whatever comes of it
    EffectTime timing(*this, kTimeWeather);  // 0.39.2
    if (!ensureScene("weather")) return true;
    ID3D12PipelineState* pso = weatherPipeline(upscale ? 1 : samples);
    if (!pso) return true;
    const int w = sceneWidth, h = sceneHeight;
    Constants c{};
    c.scale = float(upscale ? worldScale : scale);
    c.uiPixels[0] = float(w);
    c.uiPixels[1] = float(h);
    // 3.0.25-beta.5 (the seasons page's 15, 16): the map's own weather, or the schedule's snow where the land's winter
    // lays snow (as much of it as has come), a heavy winter's blizzard in it
    const weather::Now sky = weatherNow();
    c.twin[0] = float(int(sky.kind));
    c.footprint = float(std::clamp(effects.weatherAmount, 0, 200)) / 100.0f * sky.amount;
    // 0.70: no weather of the map's own - motes, weather_ps's kinds 5 (pollen) and 6 (dust); the pollen fewer at night
    const bool motes = sky.kind == weather::Kind::None;
    if (motes) {
        const float night = float(std::clamp(effects.nightNow, 0, 100)) / 100.0f;
        c.twin[0] = mapOutdoors ? 5.0f : 6.0f;
        c.footprint = float(std::clamp(effects.motesAmount, 0, 200)) / 100.0f;
        if (mapOutdoors) c.footprint *= 1.0f - 0.7f * night;
    }
    c.sharpen = waterTime();
    if (viewToWorldValid) {  // the camera's place along the view's own across and down, in game pixels nearby
        const camera::Projection proj = camera::projectionFor(gameWidth, gameHeight);
        const float* m = viewToWorld;
        const float perUnit = proj.f0 / 250.0f;
        c.sourceRect[0] = (m[9] * m[0] + m[10] * m[1] + m[11] * m[2]) * perUnit;
        c.sourceRect[1] = (m[9] * m[3] + m[10] * m[4] + m[11] * m[5]) * perUnit;
    }
    if (windShared()) {  // 1.22: blown along the screen by the shared wind
        c.sourceRect[2] = weatherDrift.x;
        c.sourceRect[3] = windScreenX * windNow.strength * 60.0f;
    }
    // 3.0.22-beta.23 (the owner 19.11 «возьми»): a sandstorm now and then - its air thick (weather_ps), its grains
    // more and faster
    if (const float storm = motes ? 0.0f : sandStormNow(); storm > 0.0f) {
        c.twin[2] = storm;
        c.footprint *= 1.0f + 3.0f * storm;
        c.sourceRect[3] *= 1.0f + 2.0f * storm;
        if (!stormTold) LOG_INFO("weather: a sandstorm over %s ([effects] sandstorm)", mapName.c_str());
        stormTold = true;
    } else {
        stormTold = false;
    }
    // 3.0.25-beta.5 (item 16): a heavy winter's blizzard - its snow thick and fast on the wind, its air white over it
    // (weather_ps's kind 7)
    if (sky.blizzard > 0.0f) {
        c.footprint *= 1.0f + 2.0f * sky.blizzard;
        c.sourceRect[3] *= 1.0f + 2.0f * sky.blizzard;
        if (!blizzardTold) LOG_INFO("weather: a blizzard over %s ([effects] season_blizzard)", mapName.c_str());
        blizzardTold = true;
    } else {
        blizzardTold = false;
    }
    if (!motes && sky.kind != mapWeather) {
        if (!snowfallTold)
            LOG_INFO("weather: the winter's snowfall over %s ([effects] season_snowfall)", mapName.c_str());
        snowfallTold = true;
    } else {
        snowfallTold = false;
    }
    if (motes && !mapOutdoors && effects.litDust) {  // 1.23: the dust shows in the light (weather_ps)
        if (!copySceneColor()) return false;
        c.twin[1] = 1.0f;
    }
    // 3.0.5-beta.19: the particles as small quads, each layer's cells over the picture (weather_vs) - sand over the
    // whole picture as before (its air)
    const int kind = int(c.twin[0] + 0.5f);
    ID3D12PipelineState* quads = kind == int(weather::Kind::Sand) || !weatherVs
                                     ? nullptr
                                     : blendPipeline(weatherQuadPs, weatherQuadPipelines, upscale ? 1 : samples,
                                                     "weather's particles", 0, weatherVs);
    // 3.0.19-beta.40: in the 3D view the particles in the world round the eye (core/weather3d) - sand's air as it is
    const weather3d::Field field = weather3d::fieldOf(kind, c.footprint);
    const bool inWorld = camera::wideView() && effects.weather3d && viewToWorldValid && field.count > 0 &&
                         weather3dVs && weather3dPs;
    const weather::QuadCells cells = weather::quadCells(kind, float(w) / c.scale, float(h) / c.scale);
    const uint32_t particles = cells.count[0] + cells.count[1] + cells.count[2];
    if (!weatherLogged)
        LOG_INFO("weather: %s over %s%s", motes ? (mapOutdoors ? "pollen" : "dust") : weatherName(sky.kind),
                 mapName.c_str(),
                 quads ? (", " + std::to_string(particles) + " cells' particles as quads").c_str() : "");
    weatherLogged = true;
    if (inWorld) {
        if (!applyWeather3d(kind, field)) return false;
    } else if (quads) {
        c.reproject[0] = float(cells.count[0]);
        c.reproject[1] = float(cells.count[0] + cells.count[1]);
        for (int layer = 0; layer < 3; ++layer) c.reproject[2 + layer] = float(cells.across[layer]);
        if (!worldPass(quads, w, h, c, sceneColorSrv, false, kNoSrv, nullptr, 6 * particles)) return false;
    } else if (!(worldPass(pso, w, h, c, sceneColorSrv, false))) {
        return false;
    }
    if (sky.blizzard > 0.0f) {  // 3.0.25-beta.5: the blizzard's white air over its snow
        Constants air = c;
        air.twin[0] = 7.0f;
        air.twin[2] = sky.blizzard;
        air.twin[3] = float(std::clamp(effects.nightNow, 0, 100)) / 100.0f;  // dimmer by night
        if (!worldPass(pso, w, h, air, sceneColorSrv, false)) return false;
    }
    // 0.64: the rain's splashes on the ground, where it is known (the camera read)
    ID3D12PipelineState* splash = alphaPipeline(splashPs, splashPipelines, upscale ? 1 : samples, "rain's splashes");
    if (motes || sky.kind != weather::Kind::Rain || !effects.rainSplashes || !viewToWorldValid || !splash)
        return true;  // 2.4: the splashes a box of their own
    if (!copySceneDepth()) return false;
    const camera::Projection proj = camera::projectionFor(gameWidth, gameHeight);
    const float pv[6] = {proj.f0, proj.f1, proj.cx, proj.cy, proj.nearZ, proj.farZ};
    std::copy(pv, pv + 6, c.projection);
    std::copy(viewToWorld, viewToWorld + 12, c.reproject);
    if (upscale) {
        c.jitter[0] = jitter[0];
        c.jitter[1] = jitter[1];
    }
    return worldPass(splash, w, h, c, sceneColorSrv, true);
}

// 3.0.19-beta.40 (the owner's «делаем все по порядку»: in the 3D view the weather fell as flat layers over the
// picture): the 3D view's weather - particles in the world round the eye (weather3d_vs: a box the world's own they
// repeat in, falling, blown by the shared wind; a quad each, the rain's a streak), hidden behind what is nearer (the
// depth's copy), blended over by their alpha; the dust lit by the picture's copy under it
bool Renderer::Impl::applyWeather3d(int kind, const weather3d::Field& f) {
    ID3D12PipelineState* pso =
        blendPipeline(weather3dPs, weather3dPipelines, upscale ? 1 : samples, "3D weather", 0, weather3dVs);
    if (!pso) return true;
    if (!copySceneDepth() || !copySceneColor()) return false;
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
    c.twin[0] = float(kind);
    c.twin[1] = f.side;
    c.twin[2] = f.high;
    c.twin[3] = f.half;
    c.sourceRect[0] = weather3dDrift[0] * f.blown;
    c.sourceRect[1] = weather3dDrift[1] * f.blown;
    c.sourceRect[2] = f.fall;
    c.sourceRect[3] = f.streak;
    if (windShared()) {  // the rain's slant: the wind's way, units a second
        c.fogColor[0] = windNow.x * windNow.strength * weather3d::kWindUnits * f.blown;
        c.fogColor[1] = windNow.z * windNow.strength * weather3d::kWindUnits * f.blown;
    }
    c.footprint = 1.0f;
    c.sharpen = waterTime();
    if (weather3dLogged != mapName) {
        weather3dLogged = mapName;
        LOG_INFO("3D weather: kind %d over %s - %u particles in the world round the eye (a box %.0f wide, %.0f high)",
                 kind, mapName.c_str(), f.count, double(f.side), double(f.high));
    }
    return worldPass(pso, w, h, c, sceneColorSrv, true, kNoSrv, nullptr, f.vertices());
}

// 3.0.25-beta.5 (the owner 9.12 «делай все, все нравится» - the seasons page, items 5, 12-19)
int Renderer::Impl::monthShown() const { return seasons::monthFor(effects.season, trees::monthNow()); }

weather::Now Renderer::Impl::weatherNow() const {
    if (!effects.weather || effects.weatherAmount <= 0 || !weatherPs) return weather::Now{weather::Kind::None};
    const bool lies = effects.seasons && mapOutdoors && mapYear.snow > 0.0f;
    // 3.0.25-beta.15 (the owner 10.12, the winter page's 5 «сразу»): a light snow between the snowfalls
    const climate::Winter land = climate::of(mapName);
    const float flurry =
        effects.seasons && effects.seasonFlurries ? weather::flurryFor(land, wallSeconds()) : 0.0f;
    return weather::now(mapWeather, effects.seasons && effects.seasonSnowfall,
                        effects.seasons && effects.seasonBlizzard, lies, land == climate::Winter::Heavy,
                        wallSeconds(), flurry);
}

void Renderer::Impl::takeWeather() {
    mapWeatherChosen = weather::chosen(effects.weatherKind, mapName);
    mapWeather =
        weather::drawnKind(effects.weatherKind, mapName, monthShown(), effects.seasons && effects.seasonSnowfall);
    // the testers' clock: when the schedule's snow comes here next
    if (effects.weather && effects.seasons && effects.seasonSnowfall && mapOutdoors && mapYear.snow > 0.0f &&
        mapWeather == weather::Kind::None) {
        const double wait = weather::untilSnowfall(wallSeconds());
        if (wait <= 0.0)
            LOG_INFO("weather: the winter's snowfall over %s now", mapName.c_str());
        else
            LOG_INFO("weather: the winter's next snowfall over %s in %d min", mapName.c_str(), int(wait / 60.0 + 0.5));
    }
    if (effects.weather && effects.seasons && effects.seasonFlurries && mapOutdoors && mapYear.snow > 0.0f &&
        mapWeather == weather::Kind::None)  // 3.0.25-beta.15
        LOG_INFO("weather: a light snow over %s between the snowfalls%s", mapName.c_str(),
                 climate::of(mapName) == climate::Winter::Light ? " - now and then (a light winter)"
                 : weather::flurryFor(climate::of(mapName), 0.0) > 0.0f ? " - all the time"
                                                                         : " - none here");
}

seasons::Look Renderer::Impl::yearShown() const {
    if (!effects.seasons || !effects.seasonSnowfall || !effects.seasonDrifts || !mapOutdoors) return mapYear;
    return seasons::withFallen(mapYear, seasons::fallenAt(wallSeconds()));
}

bool Renderer::Impl::coolWanted() const {
    return effects.seasons && effects.seasonCool && mapOutdoors && mapYear.snow > 0.0f;
}

// 3.0.25-beta.15 (the owner 10.12, the winter page's 6 «сразу»): the winter's light as Lutie's while the snow lies;
// 3.0.25-beta.16: less where the region's own look is cold already (seasons::winterRoomOf - none in Lutie itself)
float Renderer::Impl::winterLight() const {
    if (!effects.seasons || !effects.seasonLight || !mapOutdoors) return 0.0f;
    const region_look::Look look = region_look::of(mapName, effects.regionLooks ? effects.regionLooksStrength : 0);
    return seasons::winterLightOf(mapYear.snow, seasons::winterRoomOf(look.tint));
}

float Renderer::Impl::winterSky() const {
    return effects.seasons && effects.seasonSky && mapOutdoors ? std::clamp(mapYear.snow / 0.5f, 0.0f, 1.0f) : 0.0f;
}

// the map's water a sea's: a sixth of its outline under its water at least - a river runs out at two places of it, a
// lake none; 3.0.25-beta.10 (Izlude's sea iced over as a lake): the outline inside the frame of flat ground many maps'
// files ring them with (core ground_heights::seaRimUnderWater)
bool Renderer::Impl::seaWater() const {
    if (seaOf != mapName) {
        const ground_heights::Ground* g = mapWorld.ground();
        const rsw::World* w = mapWorld.world();
        if (!g || !w) return false;  // not read yet: no ice, no sea till it is
        const float rim = w->waterKnown ? ground_heights::seaRimUnderWater(*g, w->waterLevel) : 0.0f;
        seaKept = rim >= 1.0f / 6.0f;
        seaOf = mapName;
        LOG_INFO("water: %s's a %s (%.2f of its outline under the water)", mapName.c_str(),
                 seaKept ? "sea" : "lake or river (no sea)", double(rim));
    }
    return seaKept;
}

// 3.0.29-beta.34: the ridge under the water round the map (core ground_heights::seaRidge), once a map when it is read
const SeaRidge& Renderer::Impl::seaRidgeNow() const {
    const ground_heights::Ground* g = mapWorld.ground();
    const rsw::World* w = mapWorld.world();
    if (seaRidgeOf != mapName && g && w) {
        seaRidgeOf = mapName;
        const int cells = w->waterKnown ? ground_heights::seaRidge(*g, w->waterLevel) : 0;
        seaRidge = SeaRidge{{float(g->width) * g->zoom * 0.5f, float(g->height) * g->zoom * 0.5f},
                             float(cells) * g->zoom};
        if (cells) LOG_INFO("water: %s's sea has a ridge under it round the map, %d cells wide - seen as its bed",
                            mapName.c_str(), cells);
    }
    static const SeaRidge kNone;
    return seaRidgeOf == mapName ? seaRidge : kNone;
}

float Renderer::Impl::iceNow() const {
    if (!effects.seasons || !effects.seasonIce || !mapOutdoors) return 0.0f;
    const float ice = climate::iceIn(climate::of(mapName), mapYear.snow);
    return ice > 0.0f && mapWorld.ground() && !seaWater() ? ice : 0.0f;
}

float Renderer::Impl::winterSeaNow() const {
    if (!effects.seasons || !effects.seasonSea || !mapOutdoors || mapYear.snow <= 0.0f) return 0.0f;
    return seaWater() ? std::clamp(mapYear.snow / 0.5f, 0.0f, 1.0f) : 0.0f;
}

const char* weatherName(weather::Kind k) {
    switch (k) {
    case weather::Kind::Snow: return "snow";
    case weather::Kind::Rain: return "rain";
    case weather::Kind::Leaves: return "leaves";
    case weather::Kind::Sand: return "sand";
    default: return "none";
    }
}

// 1.22: the shared wind now (core/wind.hpp) and what it has carried since the last frame: the weather along the
// screen (pixels).
void Renderer::Impl::updateWind() {
    const float now = waterTime();
    float dt = windClock < 0.0f ? 0.0f : now - windClock;
    if (dt < 0.0f) dt = 0.0f;  // the clock went round its hour
    windClock = now;
    windNow = wind::at(double(now));
    const float* m = viewToWorld;
    const float axis = std::sqrt(m[0] * m[0] + m[2] * m[2]);
    windScreenX = axis > 1e-4f ? (windNow.x * m[0] + windNow.z * m[2]) / axis : 0.0f;
    const float s = windNow.strength;
    weatherDrift.advance(windScreenX * s * 60.0f, 0.0f, dt);
    if (windShared()) {  // 3.0.19-beta.40: the 3D view's weather blown in the world
        const float k = s * weather3d::kWindUnits * dt;
        weather3dDrift[0] = std::fmod(weather3dDrift[0] + windNow.x * k, weather3d::kDriftRound);
        weather3dDrift[1] = std::fmod(weather3dDrift[1] + windNow.z * k, weather3d::kDriftRound);
    }
}

}  // namespace uagfx::gpu
