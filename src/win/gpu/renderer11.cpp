#include "win/gpu/renderer11.hpp"

#include <d3d11.h>
#include <d3dcompiler.h>
#include <dxgi1_2.h>
#include <dxgi1_5.h>

#include <algorithm>
#include <utility>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>

#include "core/grass3d.hpp"
#include "core/holiday_tree.hpp"
#include "core/snow_light.hpp"
#include "core/snowdrifts.hpp"
#include "core/grass_card.hpp"
#include "core/cast_look.hpp"
#include "core/cave_look.hpp"
#include "core/mage_looks.hpp"
#include "core/ai_copy_blend.hpp"
#include "core/ai/kinds.hpp"
#include "core/d3d7.hpp"
#include "core/d3d_map.hpp"
#include "core/daylight.hpp"
#include "core/living.hpp"
#include "core/outdoors.hpp"
#include "core/effect_exe.hpp"
#include "core/effect_light.hpp"
#include "core/portal.hpp"
#include "core/foliage.hpp"
#include "core/full_colour.hpp"
#include "core/light_mode.hpp"
#include "core/game_camera.hpp"
#include "core/town_windows.hpp"
#include "core/view3d.hpp"
#include "core/pipeline_key.hpp"
#include "core/png_write.hpp"
#include "core/shot_spec.hpp"
#include "core/region_look.hpp"
#include "win/gpu/wall_clock.hpp"
#include "core/climate.hpp"
#include "core/effect_groups.hpp"
#include "core/sprite_exe.hpp"
#include "core/scale.hpp"
#include "core/shader_cache.hpp"
#include "core/step_tiles.hpp"
#include "core/twin_grid.hpp"
#include "core/quad_batch.hpp"
#include "core/water.hpp"
#include "core/window_plan.hpp"
#include "core/layout.hpp"
#include "core/texel_check.hpp"
#include "win/gpu/adapters.hpp"
#include "win/gpu/ai11.hpp"
#include "win/gpu/models_dump.hpp"
#include "win/gpu/shader_compile.hpp"
#include "win/gpu/shaders.hpp"
#include "win/gpu/sharp_art_stats.hpp"
#include "win/gpu/draw_constants.hpp"
#include "win/log.hpp"
#include "win/paths.hpp"

namespace uagfx::gpu {
namespace {

template <typename T>
void drop(T*& p) {
    if (p) p->Release();
    p = nullptr;
}

// 3.0.20-beta.82: a file of these bytes (the texel check's pictures); false when nothing went
bool writeBytes(const std::string& path, const std::string& bytes) {
    if (bytes.empty()) return false;
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    const bool written = std::fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size();
    return std::fclose(f) == 0 && written;
}

const char* const kFrameEnd = "(the frame's end)";  // 3.0.5-beta.2: [debug] profile's last mark of a frame

// 3.0.5-beta.2: a part of the processor's work added to `ms` as it ends ([debug] profile; nothing when not `on`)
struct PartTime {
    double* ms;
    double perMs;
    LARGE_INTEGER start{};
    PartTime(bool on, double& total, double qpcPerMs) : ms(on ? &total : nullptr), perMs(qpcPerMs) {
        if (ms) QueryPerformanceCounter(&start);
    }
    ~PartTime() {
        if (!ms) return;
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        *ms += double(now.QuadPart - start.QuadPart) / perMs;
    }
    PartTime(const PartTime&) = delete;
    PartTime& operator=(const PartTime&) = delete;
};

// Direct3D 11.0 clears whole views: a part of the target is cleared by a triangle of the colour at the depth.
const char* const kClearSource = R"HLSL(
cbuffer ClearParams : register(b0) {
    float4 clearColor;
    float clearZ;
};
float4 clear_vs(uint id : SV_VertexID) : SV_Position {
    float2 t = float2((id << 1) & 2, id & 2);
    return float4(t * float2(2, -2) + float2(-1, 1), clearZ, 1);
}
float4 clear_ps() : SV_Target { return clearColor; }
)HLSL";

// A shader this renderer wants, by its place in the list (compileShaders)
struct Want {
    ShaderWant of;
    bool optional = false;  // 0.99: an effect's - without it the effect is not drawn, the game is
    bool safe = false;      // 2.2.2: made without the newest features (UAGFX_SAFE)
    bool ready = false;     // 3.0.27-beta.77: from the update's own file
    std::vector<uint8_t> code{};
};
std::vector<Want> wantsOf(const char* vs, const char* ps) {
    const char* text = shaderSource();
    return {
        {{"draw_vs", vs, text}}, {{"draw_ps", ps, text}}, {{"present_vs", vs, text}}, {{"present_ps", ps, text}},
        {{"clear_vs", vs, kClearSource}}, {{"clear_ps", ps, kClearSource}},
        {{"grade_ps", ps, text}},  // 0.59: the colours (Effects page)
        {{"shadow_vs", vs, text}}, {{"shadow_ps", ps, text}},  // 0.60.1
        {{"shadow_blur_ps", ps, text}}, {{"shadow_apply_ps", ps, text}}, {{"torch_light_ps", ps, text}},  // 0.61
        {{"night_ps", ps, text}},  // 0.63
        {{"water_vs", vs, text}, true}, {{"water_ps", ps, text}, true},  // 0.99
        {{"draw_glow_ps", ps, text}, true}, {{"water_glow_ps", ps, text}, true}, {{"glow_down_ps", ps, text}, true},
        {{"glow_up_ps", ps, text}, true}, {{"glow_add_ps", ps, text}, true},  // 1.0
        {{"firefly_ps", ps, text}, true},  // 1.0.1
        {{"material_ps", ps, text}, true},  // 1.14
        {{"draw_lean_ps", ps, text, true}, true},  // 2.5
        {{"draw_glow_lean_ps", ps, text, true}, true},
        {{"mist_ps", ps, text}, true},  // 2.5: the mists, the sky, the weather
        {{"weather_ps", ps, text}, true}, {{"ao_ps", ps, text}, true},  // 2.5.1: the soft shadows
        {{"ao_blur_ps", ps, text}, true}, {{"ao_apply_ps", ps, text}, true},
        {{"torch_fire_ps", ps, text}, true},  // 2.5.2: the new flame, the maps' dust
        {{"dust_ps", ps, text}, true}, {{"bloom_down_ps", ps, text}, true},  // 2.5.2: the bloom, the map's fade
        {{"dof_blur_ps", ps, text}, true}, {{"bloom_apply_ps", ps, text}, true},
        {{"steps_ps", ps, text}, true},  // 2.5.2: the footprints, the smoke, the lava
        {{"smoke_ps", ps, text}, true}, {{"smoke_glow_ps", ps, text}, true}, {{"lava_ps", ps, text}, true},
        {{"lava_glow_ps", ps, text}, true},
        {{"heat_ps", ps, text}, true},  // 2.5.3: the heat haze, the forest's beams
        {{"ray_ps", ps, text}, true}, {{"ray_glow_ps", ps, text}, true},
        {{"embers_ps", ps, text}, true},  // 2.5.3: sparks, floors' reflections, splashes
        {{"floor_reflect_ps", ps, text}, true}, {{"half_over_ps", ps, text}, true}, {{"splash_ps", ps, text}, true},
        {{"ground_life_ps", ps, text}, true},  // 2.5.4: the living ground, the grass
        {{"grass_ps", ps, text}, true}, {{"critters_vs", vs, text}, true},  // 2.5.4: the living world
        {{"critters_ps", ps, text}, true},
        {{"shafts_ps", ps, text}, true},  // 2.5.5: the shafts (2.7.10: the flare gone)
        {{"mirror_vs", vs, text}, true},  // 2.5.9: the world's reflections in the water
        {{"mirror_ps", ps, text}, true}, {{"portal_draw_ps", ps, text}, true},  // 2.7.54: the map warps shaded anew
        {{"portal_draw_glow_ps", ps, text}, true},
        {{"world_grade_ps", ps, text}, true},  // 3.0.5-beta.4: made larger and coloured
        {{"grass_mask_ps", ps, text}, true},  // 3.0.5-beta.12: where roots can stand
        {{"seam_vs", vs, text}, true},  // 3.0.5-beta.13: the seams on the card
        {{"weather_vs", vs, text}, true},  // 3.0.5-beta.19: the weather's quads
        {{"weather_quad_ps", ps, text}, true},
        {{"grass_tiles_ps", ps, text}, true},  // 3.0.5-beta.20: the grass's tiles
        {{"grass_near_ps", ps, text}, true}, {{"ao_depth_ps", ps, text}, true},  // 3.0.5-beta.21: the shadows' depths
        {{"torch_shadow_vs", vs, text}, true},  // 3.0.16-beta.35: the torches' shadows
        {{"torch_shadow_ps", ps, text}, true},
        {{"sky3d_ps", ps, text}, true},  // 3.0.19-beta.6: the 3D view's sky and haze
        {{"meadow_vs", vs, text}, true},  // 3.0.19-beta.37: the 3D view's grass
        {{"meadow_ps", ps, text}, true},  // (3.0.20-beta.47: a meadow)
        {{"weather3d_vs", vs, text}, true},  // 3.0.19-beta.40: the 3D view's weather
        {{"weather3d_ps", ps, text}, true},
        {{"model_vs", vs, text}, true},  // 3.0.20-beta.10: the game's still models
        {{"leaf_vs", vs, text}, true},  // 3.0.20-beta.34: their leaves
        {{"meadow_roots_ps", ps, text}, true},  // 3.0.20-beta.47: the 3D grass's roots
        {{"sky3d_haze_ps", ps, text}, true},  // 3.0.20-beta.48: the 3D sky's haze apart
        {{"meadow_hold_ps", ps, text}, true},  // 3.0.24-beta.110: the 3D grass's roots held
        {{"meadow_near_ps", ps, text}, true},  // 3.0.24-beta.124: the nearest blade
        {{"water_sky_ps", ps, text}, true},  // 3.0.24-beta.129: the sky the water reflects
        {{"holiday_vs", vs, text}, true},  // 3.0.25-beta.6: the holiday's lights
        {{"holiday_ps", ps, text}, true},
        {{"snow_light_down_ps", ps, text}, true},  // 3.0.28-beta.1: the picture's light for the snow
        {{"snow_light_wide_ps", ps, text}, true}, {{"snow_light_ps", ps, text}, true},
        {{"plain_ps", ps, text}, true},  // 3.0.28-beta.32: a copy of one tap
        {{"anime_light_ps", ps, text}, true}, {{"anime_ps", ps, text}, true},  // 3.0.29-beta.4
        {{"drawn_ps", ps, text}, true},  // 3.0.29-beta.8
        {{"ground_vs", vs, text}, true},  // 3.0.29-beta.27: the world past the map's edges (own_world11.cpp)
    };
}

struct ClearConstants {
    float color[4];
    float z;
    float pad[3];
};

constexpr UINT kConstantBytes = (sizeof(Constants) + 15) / 16 * 16;

D3D11_BOX boxOf(const Rect& r) { return D3D11_BOX{UINT(r.left), UINT(r.top), 0, UINT(r.right), UINT(r.bottom), 1}; }

std::string levelName(unsigned level) {  // D3D_FEATURE_LEVEL 0xb000 -> "11_0"
    return std::to_string((level >> 12) & 15) + "_" + std::to_string((level >> 8) & 15);
}

// 0.89: a B8G8R8A8 texture's bytes with its levels (the pool's measure)
size_t textureBytes(int width, int height, int levels) {
    size_t bytes = 0;
    for (int i = 0; i < levels; ++i) bytes += size_t(std::max(1, width >> i)) * size_t(std::max(1, height >> i)) * 4;
    return bytes;
}

}  // namespace

Renderer11::~Renderer11() {
    if (timing_ && ctx_ && !lost_) {  // 0.46.1: the frames still on their way, then the GPU's time since the last line
        for (UINT i = 0; i < kTimedFrames; ++i) readTimes((timeSlot_ + i) % kTimedFrames, true);
        logGpu(GetTickCount64());
    }
    delete ai_;  // its thread first: it makes textures on the device
    ai_ = nullptr;
    stopVariants();  // 2.5.16: its thread too
    if (ctx_) ctx_->ClearState();
    releaseSwapChain();
    dropWindowPictures();  // 3.0.29-beta.36
    for (auto& t : textures_) {
        dropMaterial(t.second);  // 1.14
        dropDrawn(t.second);     // 3.0.29-beta.8
        drop(t.second.flat);     // 2.5.20
        drop(t.second.srv);
        drop(t.second.texture);
    }
    for (Pooled& p : pool_) {  // 0.89
        drop(p.srv);
        drop(p.texture);
    }
    pool_.clear();
    drop(white_.srv);
    drop(white_.texture);
    dropWorld();  // 2.5.16
    dropTarget(target_);
    dropTarget(game_);
    dropTarget(scene_);
    dropTarget(day_);  // 2.7.47
    drop(dsv_);
    drop(depth_);
    drop(staging_);
    for (auto& b : blends_) drop(b.second);
    for (auto& d : depths_) drop(d.second);
    for (auto& r : rasters_) drop(r.second);
    for (auto& s : samplers_) drop(s.second);
    for (FrameTimes& f : times_) {
        drop(f.disjoint);
        for (ID3D11Query*& q : f.stamps) drop(q);
        for (auto& pair : f.effect)
            for (ID3D11Query*& q : pair) drop(q);
    }
    profileDrop();  // 3.0.5-beta.2
    if (batch_.open())  // 0.90: the views a gathered call held
        for (ID3D11ShaderResourceView* v : issue_.srvs)
            if (v) v->Release();
    drop(vertices_);
    drop(indices_);
    drop(quadIndices_);
    drop(constants_);
    drop(clearConstants_);
    for (ID3D11InputLayout*& l : layout_) drop(l);
    drop(drawVs_);
    drop(drawPs_);
    drop(waterVs_);  // 0.99
    drop(waterPs_);
    drop(fireflyPs_);  // 1.0.1
    drop(materialPs_);  // 1.14
    drop(drawGlowPs_);  // 1.0
    drop(drawLeanPs_);  // 2.5
    drop(drawGlowLeanPs_);
    drop(mistPs_);
    drop(sky3dPs_);  // 3.0.19-beta.6
    drop(sky3dHazePs_);  // 3.0.20-beta.48
    drop(weatherPs_);
    drop(aoPs_);  // 2.5.1
    drop(aoBlurPs_);
    drop(aoApplyPs_);
    dropTarget(aoTarget_[0]);
    dropTarget(aoTarget_[1]);
    drop(torchFirePs_);  // 2.5.2
    drop(portalDrawPs_);  // 2.7.54
    drop(portalDrawGlowPs_);
    drop(dustPs_);
    drop(bloomDownPs_);
    drop(dofBlurPs_);
    drop(bloomApplyPs_);
    dropTarget(bloom_[0]);
    dropTarget(bloom_[1]);
    drop(stepsPs_);
    drop(stepsDataSrv_);
    drop(stepsData_);
    drop(trampleSrv_);  // 2.6.8
    drop(trampleData_);
    drop(troddenSrv_);  // 3.0.25-beta.3
    drop(troddenData_);
    drop(snowHoldSrv_);  // 3.0.27-beta.51
    drop(snowHoldData_);
    drop(vaultSrv_);  // 3.0.19-beta.32
    drop(vaultData_);
    drop(vaultRockSrv_);  // 3.0.20-beta.54
    drop(vaultRock_);
    drop(roomsSrv_);  // 3.0.20-beta.57
    drop(roomsMap_);
    drop(smokePs_);
    drop(smokeGlowPs_);
    drop(lavaPs_);
    drop(lavaGlowPs_);
    drop(heatPs_);  // 2.5.3
    drop(heatDataSrv_);
    drop(heatData_);
    drop(rayPs_);
    drop(rayGlowPs_);
    drop(embersPs_);
    drop(embersDataSrv_);
    drop(embersData_);
    drop(floorReflectPs_);
    drop(halfOverPs_);
    dropTarget(floor_);
    drop(splashPs_);
    drop(groundLifePs_);  // 2.5.4
    for (ID3D11PixelShader*& p : snowLightPs_) drop(p);  // 3.0.28-beta.1
    for (Target& t : snowLight_) dropTarget(t);
    drop(grassPs_);
    drop(grassMaskPs_);  // 3.0.5-beta.12
    dropTarget(grassMask_);
    drop(aoDepthPs_);  // 3.0.5-beta.21
    dropTarget(aoDepth_);
    drop(grassTilesPs_);  // 3.0.5-beta.20
    drop(grassNearPs_);
    dropTarget(grassTiles_);
    dropTarget(horizon_[0]);  // 3.0.22-beta.11: up again on the next device
    dropTarget(horizon_[1]);
    horizonPending_ = HorizonBaker::Result{};  // 3.0.24-beta.58: read again from the cache
    horizonShow_ = realhz::Show{};
    horizonBaker_.again();
    horizonShown_ = horizonFailed_ = false;
    drop(groundCellsSrv_);
    drop(groundCellsData_);
    drop(crittersVs_);  // 2.5.4
    drop(grass3dVs_);  // 3.0.19-beta.37
    drop(grass3dPs_);
    drop(grass3dRootsPs_);  // 3.0.20-beta.47
    dropTarget(grass3dRoots_);
    dropTarget(grass3dRootsLast_);  // 3.0.24-beta.108
    dropTarget(grass3dRootsNow_);  // 3.0.24-beta.110
    drop(grass3dHoldPs_);
    drop(grass3dNearestPs_);  // 3.0.24-beta.124
    drop(waterSkyPs_);  // 3.0.24-beta.129
    dropTarget(waterSky_);
    dropTarget(grass3dNearest_);
    drop(nearestBlend_);
    drop(grassCardSampler_);  // 3.0.24-beta.111
    drop(grassCardSrv_);
    drop(grassCard_);
    grassCardFailed_ = false;
    grass3dLastMap_.clear();
    drop(weather3dVs_);  // 3.0.19-beta.40
    drop(weather3dPs_);
    drop(crittersPs_);
    drop(crittersDataSrv_);
    drop(crittersData_);
    drop(holidayVs_);  // 3.0.25-beta.6
    drop(holidayPs_);
    drop(holidayDataSrv_);
    drop(holidayData_);
    drop(shaftsPs_);
    dropTarget(shafts_);  // 2.5.7
    drop(hillsSrv_);  // 2.5.9
    drop(hillsData_);
    drop(seamVertices_);
    drop(seamIndices_);
    drop(seamVs_);  // 3.0.5-beta.13
    drop(weatherVs_);  // 3.0.5-beta.19
    drop(weatherQuadPs_);
    drop(seamLayout_);
    for (SeamSlots11& s : seamSlots_) {
        drop(s.vertexSrv);
        drop(s.vertices);
        drop(s.indexSrv);
        drop(s.indices);
    }
    drop(seamInstances_);
    drop(modelVs_);  // 3.0.20-beta.10
    drop(leafVs_);   // 3.0.20-beta.34
    drop(modelLayout_);
    drop(modelFacesSrv_);
    drop(modelFaces_);
    drop(modelInstances_);
    drop(leafVertices_);  // 3.0.20-beta.13
    drop(wallVertices_);  // 3.0.23-beta.8
    for (CardMesh11* m : {&own_.ground, &own_.models}) {  // 3.0.29-beta.27
        drop(m->srv);
        drop(m->buffer);
    }
    own_ = OwnWorld11{};
    drop(groundVs_);
    drop(ownIndices_);
    drop(ownVertices_);
    drop(ownWaterIndices_);
    drop(mirrorVs_);
    drop(mirrorPs_);
    drop(mirrorLayout_);
    drop(mirrorVb_);
    drop(torchShadowVs_);  // 3.0.16-beta.35
    drop(torchShadowPs_);
    drop(torchShadowLayout_);
    drop(shadowAtlasSrv_);
    drop(shadowAtlasDsv_);
    drop(shadowAtlas_);
    drop(torchShadowVb_);
    dropTarget(mirror_);
    drop(mirrorDsv_);
    drop(mirrorDepth_);
    drop(waterGlowPs_);
    drop(glowDownPs_);
    drop(glowUpPs_);
    drop(glowAddPs_);
    dropTarget(glow_);
    for (Target& t : glowChain_) dropTarget(t);
    drop(depthCopySrv_);
    drop(depthCopyDsv_);
    drop(depthCopy_);
    drop(presentVs_);
    drop(presentPs_);
    drop(gradePs_);
    drop(worldGradePs_);  // 3.0.5-beta.4
    drop(plainPs_);  // 3.0.28-beta.32
    drop(animeFlatPs_);  // 3.0.29-beta.4
    drop(animePs_);
    drop(drawnPs_);  // 3.0.29-beta.8
    for (Target& t : anime_) dropTarget(t);
    drop(torchLightPs_);
    drop(nightPs_);
    drop(lightDataSrv_);
    drop(lightData_);
    drop(shadowVs_);
    drop(shadowPs_);
    drop(shadowBlurPs_);
    drop(shadowApplyPs_);
    drop(shadowLayout_);
    drop(shadowVb_);
    drop(depthSrv_);
    drop(readOnlyDsv_);
    drop(maxBlend_);
    drop(mulBlend_);
    for (Target& m : shadowMask_) dropTarget(m);
    drop(clearVs_);
    drop(clearPs_);
    drop(factory_);
    drop(ctx_);
    drop(device_);
    // dll_ stays loaded: the game closes DirectDraw when it changes modes and opens it again.
}

void Renderer11::failed(const char* what, long hr) {
    if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET ||
        (device_ && FAILED(device_->GetDeviceRemovedReason()))) {
        if (!lost_)
            LOG_ERROR("Direct3D 11: %s - the graphics card was lost (0x%08lx, reason 0x%08lx); the picture stops here, "
                      "restart the game",
                      what, static_cast<unsigned long>(hr),
                      static_cast<unsigned long>(device_ ? device_->GetDeviceRemovedReason() : 0));
        lost_ = true;
        return;
    }
    if (failures_[{what, hr}]++ == 0)
        LOG_ERROR("Direct3D 11: %s failed: 0x%08lx", what, static_cast<unsigned long>(hr));
}

bool Renderer11::create(const std::string& shaderCache, const std::string& readyShaders, Renderer::StartSink sink,
                        void* sinkContext,
                        std::string& error) {
    dll_ = LoadLibraryA("d3d11.dll");
    const auto createDevice = dll_ ? reinterpret_cast<PFN_D3D11_CREATE_DEVICE>(
                                         reinterpret_cast<void*>(GetProcAddress(dll_, "D3D11CreateDevice")))
                                   : nullptr;
    if (!createDevice) {
        error = "d3d11.dll is missing";
        return false;
    }
    // 11_1 first where the runtime knows it (E_INVALIDARG where it does not: Windows 7 without its platform update).
    const D3D_FEATURE_LEVEL levels[4] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1,
                                         D3D_FEATURE_LEVEL_10_0};
    D3D_FEATURE_LEVEL got = D3D_FEATURE_LEVEL_10_0;
    const auto make = [&](IDXGIAdapter* a) {
        const D3D_DRIVER_TYPE type = a ? D3D_DRIVER_TYPE_UNKNOWN : D3D_DRIVER_TYPE_HARDWARE;
        HRESULT r = createDevice(a, type, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, levels, 4, D3D11_SDK_VERSION,
                                 &device_, &got, &ctx_);
        if (r == E_INVALIDARG)
            r = createDevice(a, type, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, levels + 1, 3, D3D11_SDK_VERSION,
                             &device_, &got, &ctx_);
        return r;
    };
    // 0.50.1: the fast card of several (a laptop's NVIDIA or AMD, not its integrated Intel), else Windows' first.
    HRESULT hr = E_FAIL;
    std::vector<AdapterFacts> all;
    const auto createFactory = reinterpret_cast<HRESULT(WINAPI*)(REFIID, void**)>(
        reinterpret_cast<void*>(GetProcAddress(LoadLibraryA("dxgi.dll"), "CreateDXGIFactory1")));
    IDXGIFactory1* listing = nullptr;
    if (createFactory && SUCCEEDED(createFactory(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&listing)))) {
        std::vector<IDXGIAdapter1*> adapters = orderedAdapters(listing, &all);
        for (IDXGIAdapter1* a : adapters) {
            hr = make(a);
            if (SUCCEEDED(hr) && device_ && ctx_) break;
            drop(ctx_);
            drop(device_);
        }
        releaseAdapters(adapters);
        listing->Release();
    }
    if (FAILED(hr) || !device_ || !ctx_) hr = make(nullptr);
    if (FAILED(hr) || !device_ || !ctx_) {
        char text[96];
        std::snprintf(text, sizeof text, "no Direct3D 11 device of feature level 10_0 or better (0x%08lx)",
                      static_cast<unsigned long>(hr));
        error = text;
        return false;
    }
    level_ = unsigned(got);
    IDXGIDevice* dxgi = nullptr;
    IDXGIAdapter* adapter = nullptr;
    if (SUCCEEDED(device_->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void**>(&dxgi))) &&
        SUCCEEDED(dxgi->GetAdapter(&adapter))) {
        DXGI_ADAPTER_DESC d{};
        if (SUCCEEDED(adapter->GetDesc(&d))) {
            char name[256];
            const int n = WideCharToMultiByte(CP_UTF8, 0, d.Description, -1, name, sizeof name, nullptr, nullptr);
            adapter_ = n > 0 ? std::string(name) : std::string();
            software_ = d.VendorId == 0x1414 && d.DeviceId == 0x8C;
        }
        adapter->GetParent(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&factory_));
    }
    drop(adapter);
    drop(dxgi);
    if (all.size() > 1) LOG_INFO("graphics cards: %s - Direct3D 11 on %s", adaptersText(all).c_str(), adapter_.c_str());
    if (!factory_) {
        error = "no DXGI factory of the Direct3D 11 device";
        return false;
    }
    UINT support = 0;
    bgraVertices_ = SUCCEEDED(device_->CheckFormatSupport(DXGI_FORMAT_B8G8R8A8_UNORM, &support)) &&
                    (support & D3D11_FORMAT_SUPPORT_IA_VERTEX_BUFFER);
    // 2.5.20: super-light's 16-bit world - B5G6R5 is optional before Windows 8 (its 11.1 runtime)
    const UINT world16 = D3D11_FORMAT_SUPPORT_TEXTURE2D | D3D11_FORMAT_SUPPORT_RENDER_TARGET |
                         D3D11_FORMAT_SUPPORT_SHADER_SAMPLE | D3D11_FORMAT_SUPPORT_BLENDABLE;
    UINT depth16 = 0;
    // 3.0.28-beta.33: not with no card - a picture of its own, copied into the frame's
    world16Ok_ = !software_ && SUCCEEDED(device_->CheckFormatSupport(DXGI_FORMAT_B5G6R5_UNORM, &support)) &&
                 (support & world16) == world16 &&
                 SUCCEEDED(device_->CheckFormatSupport(DXGI_FORMAT_D16_UNORM, &depth16)) &&
                 (depth16 & D3D11_FORMAT_SUPPORT_DEPTH_STENCIL);
    if (!compileShaders(shaderCache, readyShaders, sink, sinkContext, error)) return false;
    // The game's draws' and copies' constants, a part's clear's.
    D3D11_BUFFER_DESC b{};
    b.ByteWidth = kConstantBytes;
    b.Usage = D3D11_USAGE_DYNAMIC;
    b.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    b.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(device_->CreateBuffer(&b, nullptr, &constants_))) {
        error = "no constant buffer";
        return false;
    }
    b.ByteWidth = sizeof(ClearConstants);
    if (FAILED(device_->CreateBuffer(&b, nullptr, &clearConstants_))) {
        error = "no constant buffer";
        return false;
    }
    // 0.90: the quads' index pattern (core/draw_batch.hpp); without it each quad is drawn by itself as before
    const std::vector<uint16_t> quads = batch::quadIndices(batch::kMaxQuads);
    D3D11_BUFFER_DESC q{};
    q.ByteWidth = UINT(quads.size() * sizeof(uint16_t));
    q.Usage = D3D11_USAGE_IMMUTABLE;
    q.BindFlags = D3D11_BIND_INDEX_BUFFER;
    const D3D11_SUBRESOURCE_DATA quadData{quads.data(), 0, 0};
    if (FAILED(device_->CreateBuffer(&q, &quadData, &quadIndices_))) {
        quadIndices_ = nullptr;
        LOG_INFO("Direct3D 11: no index pattern for the quads - each of the game's draws goes by itself");
    }
    // A texture the game has not given (or not yet): white, as Direct3D 7 reads a missing one (states.md §5).
    D3D11_TEXTURE2D_DESC t{};
    t.Width = t.Height = 1;
    t.MipLevels = t.ArraySize = 1;
    t.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    t.SampleDesc.Count = 1;
    t.Usage = D3D11_USAGE_IMMUTABLE;
    t.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    const uint32_t whitePixel = 0xFFFFFFFF;
    const D3D11_SUBRESOURCE_DATA init{&whitePixel, 4, 4};
    if (FAILED(device_->CreateTexture2D(&t, &init, &white_.texture)) ||
        FAILED(device_->CreateShaderResourceView(white_.texture, nullptr, &white_.srv))) {
        error = "no texture of one white pixel";
        return false;
    }
    white_.width = white_.height = 1;
    // 0.46.1: the GPU's time a frame - a disjoint query and its timestamps for each of the frames in flight.
    timing_ = true;
    for (FrameTimes& f : times_) {
        D3D11_QUERY_DESC q{D3D11_QUERY_TIMESTAMP_DISJOINT, 0};
        timing_ = timing_ && SUCCEEDED(device_->CreateQuery(&q, &f.disjoint));
        q.Query = D3D11_QUERY_TIMESTAMP;
        for (ID3D11Query*& t : f.stamps) timing_ = timing_ && SUCCEEDED(device_->CreateQuery(&q, &t));
        for (auto& pair : f.effect)  // 0.89
            for (ID3D11Query*& t : pair) timing_ = timing_ && SUCCEEDED(device_->CreateQuery(&q, &t));
    }
    LOG_INFO("Direct3D 11: %s, feature level %s%s", adapter_.c_str(), levelName(level_).c_str(),
             bgraVertices_ ? "" : ", vertex colours turned around for it");
    return true;
}

std::vector<ShaderWant> shaderWants11() {
    std::vector<ShaderWant> all;
    for (const Want& w : wantsOf("vs_5_0", "ps_5_0")) all.push_back(w.of);
    return all;
}

bool Renderer11::compileShaders(const std::string& cacheFile, const std::string& readyFile, Renderer::StartSink sink,
                                void* sinkContext, std::string& error) {
    // Shader model 5 at feature level 11_0 and up - the shaders Direct3D 12 compiles too; 4 below it.
    const bool sm5 = level_ >= unsigned(D3D_FEATURE_LEVEL_11_0);
    const char* vs = sm5 ? "vs_5_0" : level_ >= unsigned(D3D_FEATURE_LEVEL_10_1) ? "vs_4_1" : "vs_4_0";
    const char* ps = sm5 ? "ps_5_0" : level_ >= unsigned(D3D_FEATURE_LEVEL_10_1) ? "ps_4_1" : "ps_4_0";
    std::vector<Want> wants = wantsOf(vs, ps);
    LARGE_INTEGER freq, t0, t1;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&t0);
    const uint64_t textKey = shader_cache::keyOf(shaderSource()), clearKey = shader_cache::keyOf(kClearSource);
    const auto keyOf = [&](const Want& w) { return w.of.source == kClearSource ? clearKey : textKey; };
    // 3.0.27-beta.77 (F182): the update's own first (shader model 5's), then the last start's
    const std::vector<shader_cache::Shader> ready = readShaders(readyFile);
    std::string keptText;
    if (!cacheFile.empty()) win::readTextFile(cacheFile, keptText);
    const std::vector<uint8_t> keptBytes(keptText.begin(), keptText.end());
    const std::vector<shader_cache::Shader> kept = shader_cache::unpack(keptBytes);
    int readyTaken = 0, reused = 0, missing = 0;
    for (Want& w : wants) {
        const auto from = [&](const std::vector<shader_cache::Shader>& all) {
            for (const shader_cache::Shader& s : all)
                if (s.key == keyOf(w) && shader_cache::matches(s, w.of.entry, w.of.profile, w.safe)) w.code = s.code;
            return !w.code.empty();
        };
        if (from(ready)) {
            w.ready = true;
            ++readyTaken;
        } else if (from(kept)) {
            if (w.safe) noteSafeShader();  // 2.2.2: kept from a start that made it so
            ++reused;
        } else {
            ++missing;
        }
    }
    if (sink) sink(sinkContext, start::Progress{missing ? start::Stage::ShadersBuild : start::Stage::ShadersLoad, 0,
                                                missing});
    if (missing) {
        HMODULE compiler = LoadLibraryA("d3dcompiler_47.dll");
        if (!compiler) compiler = LoadLibraryA("d3dcompiler_43.dll");  // the DirectX runtime of 2010 (Windows 7)
        const auto compile = compiler ? reinterpret_cast<pD3DCompile>(
                                            reinterpret_cast<void*>(GetProcAddress(compiler, "D3DCompile")))
                                      : nullptr;
        if (!compile) {
            error = "d3dcompiler_47.dll is missing (Windows 7: the update KB4019990 or the DirectX runtime has it)";
            return false;
        }
        int done = 0;
        for (Want& w : wants) {
            if (!w.code.empty()) continue;
            const ShaderMade m = compileShader(compile, w.of);
            if (m.code.empty() && w.optional) {  // 0.99
                LOG_ERROR("Direct3D 11: shader %s did not compile - its effect is not drawn: %s", w.of.entry,
                          errorLine(m.said).c_str());
                continue;
            }
            if (m.code.empty()) {
                error = std::string("shader ") + w.of.entry + " (" + w.of.profile + "): " + errorLine(m.said);
                return false;
            }
            if (m.safe) {
                LOG_ERROR("Direct3D 11: shader %s compiled without the newest features", w.of.entry);
                noteSafeShader();
            }
            w.code = m.code;
            w.safe = m.safe;
            if (sink) sink(sinkContext, start::Progress{start::Stage::ShadersBuild, ++done, missing});
        }
    }
    // What the file keeps: this start's own shaders and (2.5.16) the draw shaders of the game's states, those whose own
    // draw shader is the same
    std::vector<shader_cache::Shader> own;
    for (const Want& w : wants)
        if (!w.ready && !w.code.empty())
            own.push_back({w.of.entry, shader_cache::profileOf(w.of.profile, w.safe), w.code, keyOf(w)});
    shader_variants::BaseKeys stateKeys;
    stateKeys.of[int(shader_variants::Base::Full)] = shader_cache::keyOfState(wants[1].code, shaderSource());
    stateKeys.of[int(shader_variants::Base::Lean)] = shader_cache::keyOfState(wants[22].code, shaderSource());
    stateKeys.of[int(shader_variants::Base::Glow)] = shader_cache::keyOfState(wants[15].code, shaderSource());
    stateKeys.of[int(shader_variants::Base::GlowLean)] = shader_cache::keyOfState(wants[23].code, shaderSource());
    const std::vector<shader_variants::State> states = shader_variants::stillGood(kept, ps, stateKeys);
    {
        std::vector<shader_cache::Shader> all = own;
        for (const shader_variants::State& s : states) all.push_back(s.shader);
        const std::vector<uint8_t> now = shader_cache::toWrite(keptBytes, all);
        if (!now.empty() && !cacheFile.empty())
            win::writeFileAtomic(cacheFile, now.data(), now.size());  // another client starting reads it whole or not
    }
    QueryPerformanceCounter(&t1);
    LOG_INFO("Direct3D 11: shaders (%s): %d ready with the update, %d kept from the last start, %d compiled, "
             "in %.0f ms",
             ps, readyTaken, reused, missing, double(t1.QuadPart - t0.QuadPart) * 1000.0 / double(freq.QuadPart));
    const auto vsOf = [&](const Want& w, ID3D11VertexShader*& out) {
        return SUCCEEDED(device_->CreateVertexShader(w.code.data(), w.code.size(), nullptr, &out));
    };
    const auto psOf = [&](const Want& w, ID3D11PixelShader*& out) {
        return SUCCEEDED(device_->CreatePixelShader(w.code.data(), w.code.size(), nullptr, &out));
    };
    if (!vsOf(wants[0], drawVs_) || !psOf(wants[1], drawPs_) || !vsOf(wants[2], presentVs_) ||
        !psOf(wants[3], presentPs_) || !vsOf(wants[4], clearVs_) || !psOf(wants[5], clearPs_) ||
        !psOf(wants[6], gradePs_) || !vsOf(wants[7], shadowVs_) || !psOf(wants[8], shadowPs_) ||
        !psOf(wants[9], shadowBlurPs_) || !psOf(wants[10], shadowApplyPs_) || !psOf(wants[11], torchLightPs_) ||
        !psOf(wants[12], nightPs_)) {
        error = "the shaders' code was refused";
        return false;
    }
    if (wants[13].code.empty() || wants[14].code.empty() || !vsOf(wants[13], waterVs_) || !psOf(wants[14], waterPs_)) {
        drop(waterVs_);  // 0.99: the water as the game draws it
        drop(waterPs_);
    }
    ID3D11PixelShader** glows[5] = {&drawGlowPs_, &waterGlowPs_, &glowDownPs_, &glowUpPs_, &glowAddPs_};  // 1.0
    for (int k = 0; k < 5; ++k)
        if (wants[15 + k].code.empty() || !psOf(wants[15 + k], *glows[k])) *glows[k] = nullptr;
    if (wants[20].code.empty() || !psOf(wants[20], fireflyPs_)) fireflyPs_ = nullptr;  // 1.0.1
    if (wants[21].code.empty() || !psOf(wants[21], materialPs_)) materialPs_ = nullptr;  // 1.14
    if (wants[22].code.empty() || !psOf(wants[22], drawLeanPs_)) drawLeanPs_ = nullptr;  // 2.5
    if (wants[23].code.empty() || !psOf(wants[23], drawGlowLeanPs_)) drawGlowLeanPs_ = nullptr;
    if (wants[24].code.empty() || !psOf(wants[24], mistPs_)) mistPs_ = nullptr;  // 2.5
    if (wants[25].code.empty() || !psOf(wants[25], weatherPs_)) weatherPs_ = nullptr;
    if (wants[26].code.empty() || !psOf(wants[26], aoPs_)) aoPs_ = nullptr;  // 2.5.1
    if (wants[27].code.empty() || !psOf(wants[27], aoBlurPs_)) aoBlurPs_ = nullptr;
    if (wants[28].code.empty() || !psOf(wants[28], aoApplyPs_)) aoApplyPs_ = nullptr;
    if (wants[29].code.empty() || !psOf(wants[29], torchFirePs_)) torchFirePs_ = nullptr;  // 2.5.2
    if (wants[30].code.empty() || !psOf(wants[30], dustPs_)) dustPs_ = nullptr;
    if (wants[31].code.empty() || !psOf(wants[31], bloomDownPs_)) bloomDownPs_ = nullptr;
    if (wants[32].code.empty() || !psOf(wants[32], dofBlurPs_)) dofBlurPs_ = nullptr;
    if (wants[33].code.empty() || !psOf(wants[33], bloomApplyPs_)) bloomApplyPs_ = nullptr;
    if (wants[34].code.empty() || !psOf(wants[34], stepsPs_)) stepsPs_ = nullptr;
    if (wants[35].code.empty() || !psOf(wants[35], smokePs_)) smokePs_ = nullptr;
    if (wants[36].code.empty() || !psOf(wants[36], smokeGlowPs_)) smokeGlowPs_ = nullptr;
    if (wants[37].code.empty() || !psOf(wants[37], lavaPs_)) lavaPs_ = nullptr;
    if (wants[38].code.empty() || !psOf(wants[38], lavaGlowPs_)) lavaGlowPs_ = nullptr;
    if (wants[39].code.empty() || !psOf(wants[39], heatPs_)) heatPs_ = nullptr;  // 2.5.3
    if (wants[40].code.empty() || !psOf(wants[40], rayPs_)) rayPs_ = nullptr;
    if (wants[41].code.empty() || !psOf(wants[41], rayGlowPs_)) rayGlowPs_ = nullptr;
    if (wants[42].code.empty() || !psOf(wants[42], embersPs_)) embersPs_ = nullptr;
    if (wants[43].code.empty() || !psOf(wants[43], floorReflectPs_)) floorReflectPs_ = nullptr;
    if (wants[44].code.empty() || !psOf(wants[44], halfOverPs_)) halfOverPs_ = nullptr;
    if (wants[45].code.empty() || !psOf(wants[45], splashPs_)) splashPs_ = nullptr;
    if (wants[46].code.empty() || !psOf(wants[46], groundLifePs_)) groundLifePs_ = nullptr;  // 2.5.4
    if (wants[47].code.empty() || !psOf(wants[47], grassPs_)) grassPs_ = nullptr;
    if (wants[48].code.empty() || !vsOf(wants[48], crittersVs_)) crittersVs_ = nullptr;
    if (wants[49].code.empty() || !psOf(wants[49], crittersPs_)) crittersPs_ = nullptr;
    if (wants[50].code.empty() || !psOf(wants[50], shaftsPs_)) shaftsPs_ = nullptr;
    if (wants[51].code.empty() || !vsOf(wants[51], mirrorVs_)) mirrorVs_ = nullptr;  // 2.5.9
    if (wants[52].code.empty() || !psOf(wants[52], mirrorPs_)) mirrorPs_ = nullptr;
    if (wants[53].code.empty() || !psOf(wants[53], portalDrawPs_)) portalDrawPs_ = nullptr;  // 2.7.54
    if (wants[54].code.empty() || !psOf(wants[54], portalDrawGlowPs_)) portalDrawGlowPs_ = nullptr;
    if (wants[55].code.empty() || !psOf(wants[55], worldGradePs_)) worldGradePs_ = nullptr;  // 3.0.5-beta.4
    if (wants[56].code.empty() || !psOf(wants[56], grassMaskPs_)) grassMaskPs_ = nullptr;  // 3.0.5-beta.12
    if (wants[57].code.empty() || !vsOf(wants[57], seamVs_)) seamVs_ = nullptr;  // 3.0.5-beta.13
    if (wants[58].code.empty() || !vsOf(wants[58], weatherVs_)) weatherVs_ = nullptr;  // 3.0.5-beta.19
    if (wants[59].code.empty() || !psOf(wants[59], weatherQuadPs_)) weatherQuadPs_ = nullptr;
    if (wants[60].code.empty() || !psOf(wants[60], grassTilesPs_)) grassTilesPs_ = nullptr;  // 3.0.5-beta.20
    if (wants[61].code.empty() || !psOf(wants[61], grassNearPs_)) grassNearPs_ = nullptr;
    if (wants[62].code.empty() || !psOf(wants[62], aoDepthPs_)) aoDepthPs_ = nullptr;  // 3.0.5-beta.21
    if (wants[63].code.empty() || !vsOf(wants[63], torchShadowVs_)) torchShadowVs_ = nullptr;  // 3.0.16-beta.35
    if (wants[64].code.empty() || !psOf(wants[64], torchShadowPs_)) torchShadowPs_ = nullptr;
    if (wants[65].code.empty() || !psOf(wants[65], sky3dPs_)) sky3dPs_ = nullptr;  // 3.0.19-beta.6
    if (wants[66].code.empty() || !vsOf(wants[66], grass3dVs_)) grass3dVs_ = nullptr;  // 3.0.19-beta.37
    if (wants[67].code.empty() || !psOf(wants[67], grass3dPs_)) grass3dPs_ = nullptr;
    if (wants[68].code.empty() || !vsOf(wants[68], weather3dVs_)) weather3dVs_ = nullptr;  // 3.0.19-beta.40
    if (wants[69].code.empty() || !psOf(wants[69], weather3dPs_)) weather3dPs_ = nullptr;
    if (wants[70].code.empty() || !vsOf(wants[70], modelVs_)) modelVs_ = nullptr;  // 3.0.20-beta.10
    if (wants[71].code.empty() || !vsOf(wants[71], leafVs_)) leafVs_ = nullptr;  // 3.0.20-beta.34
    if (wants[72].code.empty() || !psOf(wants[72], grass3dRootsPs_)) grass3dRootsPs_ = nullptr;  // 3.0.20-beta.47
    if (wants[73].code.empty() || !psOf(wants[73], sky3dHazePs_)) sky3dHazePs_ = nullptr;  // 3.0.20-beta.48
    if (wants[74].code.empty() || !psOf(wants[74], grass3dHoldPs_)) grass3dHoldPs_ = nullptr;  // 3.0.24-beta.110
    if (wants[75].code.empty() || !psOf(wants[75], grass3dNearestPs_)) grass3dNearestPs_ = nullptr;  // .124
    if (wants[76].code.empty() || !psOf(wants[76], waterSkyPs_)) waterSkyPs_ = nullptr;  // 3.0.24-beta.129
    if (wants[77].code.empty() || !vsOf(wants[77], holidayVs_)) holidayVs_ = nullptr;  // 3.0.25-beta.6
    if (wants[78].code.empty() || !psOf(wants[78], holidayPs_)) holidayPs_ = nullptr;
    if (wants[82].code.empty() || !psOf(wants[82], plainPs_)) plainPs_ = nullptr;  // 3.0.28-beta.32
    if (wants[83].code.empty() || !psOf(wants[83], animeFlatPs_)) animeFlatPs_ = nullptr;  // 3.0.29-beta.4
    if (wants[84].code.empty() || !psOf(wants[84], animePs_)) animePs_ = nullptr;
    if (wants[85].code.empty() || !psOf(wants[85], drawnPs_)) drawnPs_ = nullptr;  // 3.0.29-beta.8
    // 3.0.29-beta.27: its uint4 buffers and clip distances - level 11's
    if (!sm5 || wants[86].code.empty() || !vsOf(wants[86], groundVs_)) groundVs_ = nullptr;
    for (int k = 0; k < 3; ++k)  // 3.0.28-beta.1
        if (wants[79 + k].code.empty() || !psOf(wants[79 + k], snowLightPs_[k])) snowLightPs_[k] = nullptr;
    if (!wants[1].safe && !wants[22].safe)  // 2.5.16: none where the player's compiler took the draw shader badly
        startVariants(cacheFile, ps, stateKeys, std::move(own), states);
    {  // 0.60.1: the shadows' quads (actor_shadows11.cpp): a place, the texture's coordinates, alpha and depth, feet
        const D3D11_INPUT_ELEMENT_DESC layout[4] = {
            {"POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
            {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 16, D3D11_INPUT_PER_VERTEX_DATA, 0},
            {"TEXCOORD", 1, DXGI_FORMAT_R32G32_FLOAT, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0},
            {"TEXCOORD", 2, DXGI_FORMAT_R32G32_FLOAT, 0, 32, D3D11_INPUT_PER_VERTEX_DATA, 0},
        };
        if (FAILED(device_->CreateInputLayout(layout, 4, wants[7].code.data(), wants[7].code.size(), &shadowLayout_)))
            shadowLayout_ = nullptr;
    }
    // FVF 0x1C4 has one UV set: TEXCOORD1 reads the same bytes as TEXCOORD0 (as pipeline.cpp has it).
    const DXGI_FORMAT colour = bgraVertices_ ? DXGI_FORMAT_B8G8R8A8_UNORM : DXGI_FORMAT_R8G8B8A8_UNORM;
    for (int two = 0; two < 2; ++two) {
        const D3D11_INPUT_ELEMENT_DESC layout[5] = {
            {"POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
            {"COLOR", 0, colour, 0, 16, D3D11_INPUT_PER_VERTEX_DATA, 0},
            {"COLOR", 1, colour, 0, 20, D3D11_INPUT_PER_VERTEX_DATA, 0},
            {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0},
            {"TEXCOORD", 1, DXGI_FORMAT_R32G32_FLOAT, 0, two ? 32u : 24u, D3D11_INPUT_PER_VERTEX_DATA, 0},
        };
        if (FAILED(device_->CreateInputLayout(layout, 5, wants[0].code.data(), wants[0].code.size(),
                                              &layout_[two]))) {
            error = "the vertices' layout was refused";
            return false;
        }
    }
    if (seamVs_) {  // 3.0.5-beta.13: the seams' pieces on the card - an instance each (its slot, its fog), seam_vs
        const D3D11_INPUT_ELEMENT_DESC layout[1] = {
            {"TEXCOORD", 0, DXGI_FORMAT_R32G32B32A32_UINT, 0, 0, D3D11_INPUT_PER_INSTANCE_DATA, 1}};
        if (FAILED(device_->CreateInputLayout(layout, 1, wants[57].code.data(), wants[57].code.size(), &seamLayout_)))
            seamLayout_ = nullptr;
    }
    if (modelVs_) {  // 3.0.20-beta.10: the game's still models' faces on the card - an instance each (its number)
        const D3D11_INPUT_ELEMENT_DESC layout[1] = {
            {"TEXCOORD", 0, DXGI_FORMAT_R32_UINT, 0, 0, D3D11_INPUT_PER_INSTANCE_DATA, 1}};
        if (FAILED(device_->CreateInputLayout(layout, 1, wants[70].code.data(), wants[70].code.size(), &modelLayout_)))
            modelLayout_ = nullptr;
    }
    if (torchShadowVs_) {  // 3.0.16-beta.35: the casters' corners as the mirror's (torch_shadows11.cpp)
        const D3D11_INPUT_ELEMENT_DESC layout[3] = {
            {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
            {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
            {"COLOR", 0, colour, 0, 20, D3D11_INPUT_PER_VERTEX_DATA, 0}};
        if (FAILED(device_->CreateInputLayout(layout, 3, wants[63].code.data(), wants[63].code.size(),
                                              &torchShadowLayout_)))
            torchShadowLayout_ = nullptr;
    }
    if (mirrorVs_) {  // 2.5.9: the mirror's corners (mirror11.cpp) - x y z, u v, the game's colour
        const D3D11_INPUT_ELEMENT_DESC layout[3] = {
            {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
            {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
            {"COLOR", 0, colour, 0, 20, D3D11_INPUT_PER_VERTEX_DATA, 0}};
        if (FAILED(device_->CreateInputLayout(layout, 3, wants[51].code.data(), wants[51].code.size(),
                                              &mirrorLayout_)))
            mirrorLayout_ = nullptr;
    }
    return true;
}

bool Renderer11::makeTarget(Target& t, int width, int height, DXGI_FORMAT format) {
    D3D11_TEXTURE2D_DESC d{};
    d.Width = UINT(width);
    d.Height = UINT(height);
    d.MipLevels = d.ArraySize = 1;
    d.Format = format;
    d.SampleDesc.Count = 1;
    d.Usage = D3D11_USAGE_DEFAULT;
    d.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    HRESULT hr = device_->CreateTexture2D(&d, nullptr, &t.texture);
    if (SUCCEEDED(hr)) hr = device_->CreateRenderTargetView(t.texture, nullptr, &t.rtv);
    if (SUCCEEDED(hr)) hr = device_->CreateShaderResourceView(t.texture, nullptr, &t.srv);
    if (FAILED(hr)) {
        failed("a target", hr);
        dropTarget(t);
        return false;
    }
    t.width = width;
    t.height = height;
    t.format = format;
    return true;
}

void Renderer11::dropTarget(Target& t) {
    drop(t.srv);
    drop(t.rtv);
    drop(t.texture);
    t.width = t.height = 0;
    t.format = DXGI_FORMAT_UNKNOWN;
}

bool Renderer11::copyScene() {
    if (scene_.width != target_.width || scene_.height != target_.height || scene_.format != target_.format) {
        dropTarget(scene_);
        if (!makeTarget(scene_, target_.width, target_.height, target_.format)) return false;
    }
    ctx_->CopyResource(scene_.texture, target_.texture);
    return true;
}

bool Renderer11::makeDepth(int width, int height, ID3D11Texture2D*& depth, ID3D11DepthStencilView*& dsv,
                           bool sixteen) {
    D3D11_TEXTURE2D_DESC d{};
    d.Width = UINT(width);
    d.Height = UINT(height);
    d.MipLevels = d.ArraySize = 1;
    // 0.60.1: readable too (the characters' shadows read the ground's depth): typeless, a D32 view to draw with
    d.Format = sixteen ? DXGI_FORMAT_R16_TYPELESS : DXGI_FORMAT_R32_TYPELESS;
    d.SampleDesc.Count = 1;
    d.Usage = D3D11_USAGE_DEFAULT;
    d.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
    HRESULT hr = device_->CreateTexture2D(&d, nullptr, &depth);
    D3D11_DEPTH_STENCIL_VIEW_DESC v{};
    v.Format = sixteen ? DXGI_FORMAT_D16_UNORM : DXGI_FORMAT_D32_FLOAT;
    v.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
    if (SUCCEEDED(hr)) hr = device_->CreateDepthStencilView(depth, &v, &dsv);
    if (FAILED(hr)) {
        failed("a depth buffer", hr);
        drop(dsv);
        drop(depth);
        return false;
    }
    return true;
}

bool Renderer11::makeStaging(int width, int height) {
    drop(staging_);
    D3D11_TEXTURE2D_DESC d{};
    d.Width = UINT(width);
    d.Height = UINT(height);
    d.MipLevels = d.ArraySize = 1;
    d.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    d.SampleDesc.Count = 1;
    d.Usage = D3D11_USAGE_STAGING;
    d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    const HRESULT hr = device_->CreateTexture2D(&d, nullptr, &staging_);
    if (FAILED(hr)) failed("the frame's read-back copy", hr);
    return SUCCEEDED(hr);
}

bool Renderer11::setTarget(int width, int height) {
    if (lost_ || width <= 0 || height <= 0) return false;
    if (width == gameWidth_ && height == gameHeight_ && target_.texture) return true;
    exitWorld();  // 2.5.16: the picture's own set back, the world's of the old size gone
    dropWorld();
    scaled_ = false;  // the start-up calibration draws at the game's size again
    ctx_->ClearState();
    targetBound_ = false;
    dropTarget(target_);
    dropTarget(game_);
    drop(dsv_);
    drop(depth_);
    gameWidth_ = gameHeight_ = 0;
    if (!makeTarget(target_, width, height) || !makeDepth(width, height, depth_, dsv_) ||
        !makeTarget(game_, width, height) || !makeStaging(width, height)) {
        dropTarget(target_);
        dropTarget(game_);
        drop(dsv_);
        drop(depth_);
        return false;
    }
    gameWidth_ = width;
    gameHeight_ = height;
    scale_ = 1.0;  // until the first present (stage 3 spec §3): the start-up calibration sees DX7's picture
    gameViewport_ = ViewportCmd{Rect{0, 0, width, height}, 0.0f, 1.0f};
    const float black[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    ctx_->ClearRenderTargetView(target_.rtv, black);
    ctx_->ClearDepthStencilView(dsv_, D3D11_CLEAR_DEPTH, 1.0f, 0);
    LOG_INFO("render target %dx%d (Direct3D 11)", width, height);
    return true;
}

bool Renderer11::setScale(double k, int targetWidth, int targetHeight) {
    if (lost_ || !target_.texture || targetWidth <= 0 || targetHeight <= 0) return false;
    exitWorld();  // 2.5.16: the picture's own set (the frame's world made larger into it) before its size changes
    if (k == scale_ && targetWidth == target_.width && targetHeight == target_.height) return true;
    Target next;
    ID3D11Texture2D* depth = nullptr;
    ID3D11DepthStencilView* dsv = nullptr;
    if (!makeTarget(next, targetWidth, targetHeight) || !makeDepth(targetWidth, targetHeight, depth, dsv)) {
        dropTarget(next);
        return false;
    }
    // The back buffer keeps its picture across a present: the old target is stretched into the new one.
    const float all[4] = {0.0f, 0.0f, float(target_.width), float(target_.height)};
    blit(target_.srv, target_.width, target_.height, all, next.rtv, Rect{0, 0, targetWidth, targetHeight},
         targetWidth, targetHeight, -1.0f);
    ctx_->OMSetRenderTargets(0, nullptr, nullptr);
    dropTarget(target_);
    drop(dsv_);
    drop(depth_);
    target_ = next;
    depth_ = depth;
    dsv_ = dsv;
    scale_ = k;
    targetBound_ = false;
    ctx_->ClearDepthStencilView(dsv_, D3D11_CLEAR_DEPTH, 1.0f, 0);
    LOG_DEBUG("render target %dx%d: %.3f times the game's %dx%d (Direct3D 11)", targetWidth, targetHeight, k,
              gameWidth_, gameHeight_);
    return true;
}

uint32_t Renderer11::createTexture(int width, int height, int levels) {
    if (!device_ || width <= 0 || height <= 0) return 0;
    Texture t;
    t.width = width;
    t.height = height;
    t.levels = std::max(1, levels);
    for (size_t i = 0; i < pool_.size(); ++i) {  // 0.89: one the game let go of this size and levels
        const Pooled& p = pool_[i];
        if (p.width != width || p.height != height || p.levels != t.levels) continue;
        t.texture = p.texture;
        t.srv = p.srv;
        t.pooled = true;  // 3.0.20-beta.82: the texel check tells it
        pooledBytes_ -= textureBytes(width, height, t.levels);
        pool_.erase(pool_.begin() + long(i));
        ++stats_.reused;
        const uint32_t id = nextTexture_++;
        textures_.emplace(id, t);
        return id;
    }
    ++stats_.made;
    D3D11_TEXTURE2D_DESC d{};
    d.Width = UINT(width);
    d.Height = UINT(height);
    d.MipLevels = UINT(t.levels);
    d.ArraySize = 1;
    d.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    d.SampleDesc.Count = 1;
    d.Usage = D3D11_USAGE_DEFAULT;
    d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    HRESULT hr = device_->CreateTexture2D(&d, nullptr, &t.texture);
    if (SUCCEEDED(hr)) hr = device_->CreateShaderResourceView(t.texture, nullptr, &t.srv);
    if (FAILED(hr)) {
        failed("a texture", hr);
        drop(t.srv);
        drop(t.texture);
        return 0;
    }
    const uint32_t id = nextTexture_++;
    textures_.emplace(id, t);
    return id;
}

bool Renderer11::createTextureAs(uint32_t id, int width, int height, int levels) {
    if (!id || textures_.count(id)) return false;
    const uint32_t made = createTexture(width, height, levels);
    if (!made) return false;
    const auto it = textures_.find(made);
    Texture t = std::move(it->second);
    textures_.erase(it);
    textures_.emplace(id, std::move(t));
    return true;
}

ID3D11ShaderResourceView* Renderer11::flatView(Texture& t) {
    const int level = light::flatLevel(t.width, t.height, t.levels, t.transparent);
    if (level <= 0 || !t.texture) return nullptr;
    if (t.flat && t.flatLevel == level) return t.flat;
    drop(t.flat);
    D3D11_SHADER_RESOURCE_VIEW_DESC v{};
    v.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    v.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    v.Texture2D.MostDetailedMip = UINT(level);
    v.Texture2D.MipLevels = UINT(t.levels - level);
    if (FAILED(device_->CreateShaderResourceView(t.texture, &v, &t.flat))) t.flat = nullptr;
    t.flatLevel = level;
    return t.flat;
}

void Renderer11::releaseTexture(uint32_t id) {  // Direct3D 11 keeps it while queued work still reads it
    const auto it = textures_.find(id);
    if (it == textures_.end()) return;
    if (ai_) ai_->forget(id);
    laterLooks_.drop(id);  // 3.0.20-beta.20
    objectTextures_.forget(id);  // 0.61
    ++stats_.freed;
    // 0.89: a small one kept for the game's next of its size (32 MB of them at most) - a new surface's levels are
    // uploaded whole before it is first drawn (TextureLevels starts with all of them to upload), the old picture gone
    dropMaterial(it->second);  // 1.14
    dropDrawn(it->second);     // 3.0.29-beta.8
    drop(it->second.flat);     // 2.5.20
    const Texture& t = it->second;
    const size_t bytes = textureBytes(t.width, t.height, t.levels);
    if (t.width * t.height <= 512 * 512 && pooledBytes_ + bytes <= (size_t(32) << 20) && pool_.size() < 256) {
        pool_.push_back(Pooled{t.texture, t.srv, t.width, t.height, t.levels});
        pooledBytes_ += bytes;
    } else {
        drop(it->second.srv);
        drop(it->second.texture);
    }
    textures_.erase(it);
}

// The record's vertices and indices, once for all its draws - colours turned to R8G8B8A8 where the card takes no
// B8G8R8A8 vertices.
bool Renderer11::fillBuffer(ID3D11Buffer*& buffer, UINT& capacity, UINT bind, const void* data, size_t bytes,
                            const FrameRecord* swizzle) {
    if (!bytes) return true;
    if (bytes > capacity) {
        drop(buffer);
        UINT size = std::max<UINT>(capacity, 1u << 20);
        while (size < bytes) size *= 2;
        D3D11_BUFFER_DESC d{};
        d.ByteWidth = size;
        d.Usage = D3D11_USAGE_DYNAMIC;
        d.BindFlags = bind;
        d.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        const HRESULT hr = device_->CreateBuffer(&d, nullptr, &buffer);
        if (FAILED(hr)) {
            failed("a geometry buffer", hr);
            capacity = 0;
            return false;
        }
        capacity = size;
    }
    D3D11_MAPPED_SUBRESOURCE m{};
    const HRESULT hr = ctx_->Map(buffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &m);
    if (FAILED(hr)) {
        failed("writing the geometry", hr);
        return false;
    }
    std::memcpy(m.pData, data, bytes);
    if (swizzle) {
        auto* v = static_cast<uint8_t*>(m.pData);
        for (const DrawCmd& d : swizzle->draws()) {
            const size_t stride = FrameRecord::stride(d.fvf);
            for (uint32_t i = 0; i < d.vertexCount && d.vertexOffset + (i + 1) * stride <= bytes; ++i)
                for (size_t at : {size_t(16), size_t(20)})
                    std::swap(v[d.vertexOffset + i * stride + at], v[d.vertexOffset + i * stride + at + 2]);
        }
    }
    ctx_->Unmap(buffer, 0);
    return true;
}

bool Renderer11::uploadGeometry(const FrameRecord& rec) {
    const std::vector<uint8_t>& v = withoutBand(rec);  // 3.0.29-beta.27: the ring's band drawn healed
    const std::vector<uint16_t>& i = rec.indices();
    return fillBuffer(vertices_, vertexBytes_, D3D11_BIND_VERTEX_BUFFER, v.data(), v.size(),
                      bgraVertices_ ? nullptr : &rec) &&
           fillBuffer(indices_, indexBytes_, D3D11_BIND_INDEX_BUFFER, i.data(), i.size() * sizeof(uint16_t), nullptr);
}

void Renderer11::setConstants(const Constants& c) {
    // 0.88: most of the game's draws in a row share their constants - what the buffer holds already is not written
    if (stateCache_ && constantsKnown_ && std::memcmp(&c, &constantsNow_, sizeof c) == 0) {
        stats_.spared += 2;  // 0.89: a map and an unmap spared
        return;
    }
    stats_.calls += 2;
    D3D11_MAPPED_SUBRESOURCE m{};
    if (FAILED(ctx_->Map(constants_, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
        constantsKnown_ = false;
        return;
    }
    std::memcpy(m.pData, &c, sizeof c);
    ctx_->Unmap(constants_, 0);
    constantsNow_ = c;
    constantsKnown_ = true;
}

ID3D11BlendState* Renderer11::blendState(bool enable, uint32_t src, uint32_t dst, uint8_t writeMask) {
    const uint64_t key = uint64_t(enable) | uint64_t(src) << 1 | uint64_t(dst) << 9 | uint64_t(writeMask) << 17;
    const auto it = blends_.find(key);
    if (it != blends_.end()) return it->second;
    D3D11_BLEND_DESC d{};
    D3D11_RENDER_TARGET_BLEND_DESC& b = d.RenderTarget[0];
    b.BlendEnable = enable ? TRUE : FALSE;
    b.SrcBlend = D3D11_BLEND(src);
    b.DestBlend = D3D11_BLEND(dst);
    b.BlendOp = D3D11_BLEND_OP_ADD;
    b.SrcBlendAlpha = D3D11_BLEND_ONE;  // the target's alpha is never read (DESTALPHA reads 1): as Direct3D 12's
    b.DestBlendAlpha = D3D11_BLEND_ZERO;
    b.BlendOpAlpha = D3D11_BLEND_OP_ADD;
    b.RenderTargetWriteMask = writeMask;
    ID3D11BlendState* s = nullptr;
    const HRESULT hr = device_->CreateBlendState(&d, &s);
    if (FAILED(hr)) failed("a blend state", hr);
    blends_.emplace(key, s);
    return s;
}

ID3D11DepthStencilState* Renderer11::depthState(bool enable, bool write, uint32_t func) {
    const uint64_t key = uint64_t(enable) | uint64_t(write) << 1 | uint64_t(func) << 2;
    const auto it = depths_.find(key);
    if (it != depths_.end()) return it->second;
    D3D11_DEPTH_STENCIL_DESC d{};
    d.DepthEnable = enable ? TRUE : FALSE;
    d.DepthWriteMask = write ? D3D11_DEPTH_WRITE_MASK_ALL : D3D11_DEPTH_WRITE_MASK_ZERO;
    d.DepthFunc = D3D11_COMPARISON_FUNC(func);
    ID3D11DepthStencilState* s = nullptr;
    const HRESULT hr = device_->CreateDepthStencilState(&d, &s);
    if (FAILED(hr)) failed("a depth state", hr);
    depths_.emplace(key, s);
    return s;
}

ID3D11RasterizerState* Renderer11::rasterState(uint32_t cull, bool behind) {
    const uint32_t key = cull | (behind ? 0x100u : 0u);
    const auto it = rasters_.find(key);
    if (it != rasters_.end()) return it->second;
    D3D11_RASTERIZER_DESC d{};
    d.FillMode = D3D11_FILL_SOLID;
    d.CullMode = D3D11_CULL_MODE(cull);
    d.FrontCounterClockwise = FALSE;
    d.DepthBias = behind ? 256 : 0;  // 2.6.3 (pipeline.cpp): one step of the game's 16-bit Z in the D32
    d.DepthClipEnable = TRUE;
    d.ScissorEnable = TRUE;  // the game's viewport clips its pre-transformed vertices
    ID3D11RasterizerState* s = nullptr;
    const HRESULT hr = device_->CreateRasterizerState(&d, &s);
    if (FAILED(hr)) failed("a rasterizer state", hr);
    rasters_.emplace(key, s);
    return s;
}

ID3D11SamplerState* Renderer11::samplerState(const StageSetup& st, int aniso) {
    const d3dmap::Sampler m = d3dmap::samplerOf(st, aniso);
    const uint64_t key = uint64_t(m.filter) | uint64_t(m.addressU) << 8 | uint64_t(m.addressV) << 12 |
                         uint64_t(m.maxAnisotropy) << 16 | uint64_t(m.mips) << 21 | uint64_t(st.borderColor) << 22;
    const auto it = samplers_.find(key);
    if (it != samplers_.end()) return it->second;
    D3D11_SAMPLER_DESC d{};
    d.Filter = D3D11_FILTER(m.filter);
    d.AddressU = D3D11_TEXTURE_ADDRESS_MODE(m.addressU);
    d.AddressV = D3D11_TEXTURE_ADDRESS_MODE(m.addressV);
    d.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    d.MaxAnisotropy = m.maxAnisotropy;
    d.ComparisonFunc = D3D11_COMPARISON_NEVER;
    std::memcpy(d.BorderColor, m.border, sizeof d.BorderColor);
    d.MinLOD = 0.0f;
    d.MaxLOD = m.mips ? D3D11_FLOAT32_MAX : 0.0f;
    ID3D11SamplerState* s = nullptr;
    const HRESULT hr = device_->CreateSamplerState(&d, &s);
    if (FAILED(hr)) failed("a sampler", hr);
    samplers_.emplace(key, s);
    return s;
}

// Pre-transformed vertices carry their screen position: the Direct3D 7 viewport only clips them and gives the depth
// range. So the viewport is the whole target and the game's viewport becomes the scissor rectangle.
void Renderer11::applyViewport() {
    const D3D11_VIEWPORT vp{0.0f, 0.0f, float(target_.width), float(target_.height), gameViewport_.minZ,
                            gameViewport_.maxZ};
    ctx_->RSSetViewports(1, &vp);
    const Rect r = scaleRect(gameViewport_.rect, scale_);
    const LONG left = std::max<LONG>(r.left, 0), top = std::max<LONG>(r.top, 0);
    const D3D11_RECT scissor{left, top, std::max<LONG>(left, std::min<LONG>(r.right, target_.width)),
                             std::max<LONG>(top, std::min<LONG>(r.bottom, target_.height))};
    ctx_->RSSetScissorRects(1, &scissor);
}

void Renderer11::bindTarget() {
    if (targetBound_) return;
    bound_.valid = false;  // 0.88: another pass bound its own since
    ID3D11RenderTargetView* rtvs[2] = {target_.rtv, glowActive_ ? glow_.rtv : nullptr};  // 1.0: the glow too
    ctx_->OMSetRenderTargets(glowActive_ ? 2 : 1, rtvs, dsv_);
    applyViewport();
    ctx_->VSSetShader(drawVs_, nullptr, 0);
    ctx_->PSSetShader(drawPs_, nullptr, 0);
    ctx_->VSSetConstantBuffers(0, 1, &constants_);
    ctx_->PSSetConstantBuffers(0, 1, &constants_);
    targetBound_ = true;
}

void Renderer11::blit(ID3D11ShaderResourceView* src, int srcWidth, int srcHeight, const float srcRect[4],
                      ID3D11RenderTargetView* dst, const Rect& dstRect, int dstWidth, int dstHeight, float sharpen,
                      ID3D11PixelShader* ps, const float grade[7]) {
    if (!src || !dst || dstRect.empty() || srcWidth <= 0 || srcHeight <= 0) return;
    targetBound_ = false;  // the game's draws bind theirs again
    ID3D11ShaderResourceView* none[2] = {nullptr, nullptr};
    ctx_->PSSetShaderResources(0, 2, none);
    ctx_->OMSetRenderTargets(1, &dst, nullptr);
    const D3D11_VIEWPORT vp{float(dstRect.left), float(dstRect.top), float(dstRect.width()), float(dstRect.height()),
                            0.0f, 1.0f};
    ctx_->RSSetViewports(1, &vp);
    const D3D11_RECT clip{std::max<LONG>(dstRect.left, 0), std::max<LONG>(dstRect.top, 0),
                          std::min<LONG>(dstRect.right, dstWidth), std::min<LONG>(dstRect.bottom, dstHeight)};
    ctx_->RSSetScissorRects(1, &clip);
    Constants c{};
    c.sourceRect[0] = srcRect[0] / float(srcWidth);
    c.sourceRect[1] = srcRect[1] / float(srcHeight);
    c.sourceRect[2] = srcRect[2] / float(srcWidth);
    c.sourceRect[3] = srcRect[3] / float(srcHeight);
    // No tap from beyond the source rectangle reaches the copy's edges (stage 3 review M6).
    c.sourceClamp[0] = (srcRect[0] + 0.5f) / float(srcWidth);
    c.sourceClamp[1] = (srcRect[1] + 0.5f) / float(srcHeight);
    c.sourceClamp[2] = std::max(srcRect[0] + 0.5f, srcRect[2] - 0.5f) / float(srcWidth);
    c.sourceClamp[3] = std::max(srcRect[1] + 0.5f, srcRect[3] - 0.5f) / float(srcHeight);
    c.footprint = std::max((srcRect[2] - srcRect[0]) / float(dstRect.width()),
                           (srcRect[3] - srcRect[1]) / float(dstRect.height()));
    c.sharpen = sharpen;
    if (grade) std::copy(grade, grade + 7, c.reproject);  // 3.0.5-beta.4: world_grade_ps's r0-r6
    setConstants(c);
    StageSetup linearClamp;
    linearClamp.addressU = linearClamp.addressV = d3d7::TADDRESS_CLAMP;
    linearClamp.magFilter = d3d7::TFG_LINEAR;
    linearClamp.minFilter = d3d7::TFN_LINEAR;
    linearClamp.mipFilter = d3d7::TFP_NONE;
    ID3D11SamplerState* sampler = samplerState(linearClamp, 0);
    ctx_->OMSetBlendState(blendState(false, d3d7::BLEND_ONE, d3d7::BLEND_ZERO, D3D11_COLOR_WRITE_ENABLE_ALL), nullptr,
                          0xFFFFFFFF);
    ctx_->OMSetDepthStencilState(depthState(false, false, d3d7::CMP_ALWAYS), 0);
    ctx_->RSSetState(rasterState(d3d7::CULL_NONE));
    ctx_->IASetInputLayout(nullptr);
    ctx_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx_->VSSetShader(presentVs_, nullptr, 0);
    const bool plain = plainPs_ && sharpen < 0.0f && c.footprint <= 1.0001f;  // 3.0.28-beta.32
    ctx_->PSSetShader(ps ? ps : plain ? plainPs_ : presentPs_, nullptr, 0);
    ctx_->VSSetConstantBuffers(0, 1, &constants_);
    ctx_->PSSetConstantBuffers(0, 1, &constants_);
    ctx_->PSSetShaderResources(0, 1, &src);
    ctx_->PSSetSamplers(0, 1, &sampler);
    ctx_->Draw(3, 0);
    ctx_->PSSetShaderResources(0, 2, none);  // the source may be drawn into next
}

void Renderer11::clear(const ClearCmd& c) {
    const Rect t = scaleRect(c.rect, scale_);  // game pixels -> target pixels
    const Rect r{std::max(t.left, 0), std::max(t.top, 0), std::min(t.right, target_.width),
                 std::min(t.bottom, target_.height)};
    if (r.empty() || !(c.flags & 3)) return;
    const float colour[4] = {float((c.argb >> 16) & 255) / 255.0f, float((c.argb >> 8) & 255) / 255.0f,
                             float(c.argb & 255) / 255.0f, 1.0f};
    if (r.left == 0 && r.top == 0 && r.right == target_.width && r.bottom == target_.height) {
        if (c.flags & 1) ctx_->ClearRenderTargetView(target_.rtv, colour);  // D3DCLEAR_TARGET
        if (c.flags & 2) ctx_->ClearDepthStencilView(dsv_, D3D11_CLEAR_DEPTH, c.z, 0);  // D3DCLEAR_ZBUFFER
        return;
    }
    // A part: a triangle over the target, clipped to it, writing the colour and (or) the depth.
    bindTarget();
    targetBound_ = false;  // its shaders and constants are the clear's for now
    const D3D11_VIEWPORT vp{0.0f, 0.0f, float(target_.width), float(target_.height), 0.0f, 1.0f};
    ctx_->RSSetViewports(1, &vp);
    const D3D11_RECT scissor{r.left, r.top, r.right, r.bottom};
    ctx_->RSSetScissorRects(1, &scissor);
    D3D11_MAPPED_SUBRESOURCE m{};
    if (FAILED(ctx_->Map(clearConstants_, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) return;
    ClearConstants k{};
    std::memcpy(k.color, colour, sizeof colour);
    k.z = c.z;
    std::memcpy(m.pData, &k, sizeof k);
    ctx_->Unmap(clearConstants_, 0);
    const bool depth = (c.flags & 2) != 0;
    ctx_->OMSetBlendState(blendState(false, d3d7::BLEND_ONE, d3d7::BLEND_ZERO,
                                     (c.flags & 1) ? D3D11_COLOR_WRITE_ENABLE_ALL : 0),
                          nullptr, 0xFFFFFFFF);
    ctx_->OMSetDepthStencilState(depthState(depth, depth, d3d7::CMP_ALWAYS), 0);
    ctx_->RSSetState(rasterState(d3d7::CULL_NONE));
    ctx_->IASetInputLayout(nullptr);
    ctx_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx_->VSSetShader(clearVs_, nullptr, 0);
    ctx_->PSSetShader(clearPs_, nullptr, 0);
    ctx_->VSSetConstantBuffers(0, 1, &clearConstants_);
    ctx_->PSSetConstantBuffers(0, 1, &clearConstants_);
    ctx_->Draw(3, 0);
}

void Renderer11::upload(const FrameRecord& rec, const UploadCmd& u) {
    const auto it = textures_.find(u.texture);
    if (it == textures_.end() || u.rect.empty()) return;
    const Texture& t = it->second;
    const int level = int(u.level);
    const int w = std::max(1, t.width >> level), h = std::max(1, t.height >> level);
    if (level >= t.levels || u.rect.left < 0 || u.rect.top < 0 || u.rect.right > w || u.rect.bottom > h) return;
    const D3D11_BOX box = boxOf(u.rect);
    ctx_->UpdateSubresource(t.texture, UINT(level), &box, rec.pixels().data() + u.pixels, UINT(u.rect.width()) * 4,
                            0);
    if (level == 0) {  // 3.0.20-beta.82: what of level 0 went up since the texture was made (the texel check)
        ++it->second.sent0;
        if (u.rect.left == 0 && u.rect.top == 0 && u.rect.right == t.width && u.rect.bottom == t.height)
            it->second.sentWhole0 = true;
    }
    stats_.uploaded += uint64_t(u.rect.width()) * uint64_t(u.rect.height()) * 4;  // 0.89
    if (level == 0) {  // 2.5.20: super-light's flat textures keep the shape of one with transparent texels
        const uint32_t* px = rec.pixels().data() + u.pixels;
        const size_t n = size_t(u.rect.width()) * size_t(u.rect.height());
        uint32_t all = 0xFFFFFFFFu;  // every texel ANDed: its alpha 255 only if each one's is (no branch a texel)
        for (size_t i = 0; i < n; ++i) all &= px[i];
        const bool clear = (all >> 24) != 0xFF;
        const bool whole = u.rect.left == 0 && u.rect.top == 0 && u.rect.right == t.width && u.rect.bottom == t.height;
        it->second.transparent = clear || (!whole && it->second.transparent);
    }
    const bool whole =
        level == 0 && u.rect.left == 0 && u.rect.top == 0 && u.rect.right == t.width && u.rect.bottom == t.height;
    const bool spriteCache = u.slotCount > 0 || !it->second.cells.empty();
    // 3.0.20-beta.20: a whole texture of the game's (not a sprite cache) - its looks and the AI pack's work after its
    // upload (workLater11); its copy of the old pixels let go now
    bool later = false;
    if (whole && !u.own) {  // 3.0.20-beta.36: its uploads numbered - the looks' thread answers later
        it->second.looksSerial = ++looksSerialNext_;
        if (!it->second.looksFirst) it->second.looksFirst = it->second.looksSerial;
    }
    if (whole && !u.own && !spriteCache && !(ai_ && ai_->atlas(u.texture))) {
        if (ai_) ai_->rewritten(u.texture);
        later = laterLooks_.push(u, rec.pixels().data() + u.pixels, false, it->second.looksSerial);
        if (later)
            ++laterQueued_;
        else
            ++laterAtOnce_;  // the queue full: at once, as before
    }
    if (whole && !u.own && !later) {  // 3.0.18-beta.178: a number's sharp copy - no fire, light or leaves
        it->second.leafy = foliage::leafyTexture(rec.pixels().data() + u.pixels, t.width, t.height,  // 0.64
                                                 spriteCache);  // 2.6.19
        it->second.crown = foliage::animeLeaves(rec.pixels().data() + u.pixels, t.width, t.height,
                                                it->second.leafy, spriteCache);
        it->second.windows = spriteCache ? townwin::kUnknown  // 3.0.29-beta.36
                                         : townwin::ofUpload(u, rec.pixels().data() + u.pixels, t.width, t.height);
        // 2.5.1: a whole picture - how much it looks like fire, or lights in its own colour (as device.cpp upload)
        it->second.fire = effect_light::fireOf(rec.pixels().data() + u.pixels, t.width, t.height,
                                               it->second.fireColour);
        it->second.light = effect_light::lightOf(rec.pixels().data() + u.pixels, t.width, t.height,
                                                 it->second.lightColour);
    }
    if (u.slotCount) spriteCellsWritten(it->second.cells, rec.slots().data() + u.firstSlot, u.slotCount);  // 0.60.1
    if (ai_ && !u.own && !later) {  // 0.47: its key, or the sprite cache's new frames with their sources
        std::vector<uint32_t> game;  // 2.5.18: the texels the pack knows it by
        ai_->noteUpload(u.texture, t.width, t.height, u, full_colour::aiTexels(u, rec.pixels().data() + u.pixels, game),
                        u.slotCount ? rec.slots().data() + u.firstSlot : nullptr, u.slotCount,
                        rec.pixels().data());  // 2.5.23: a dyed frame's own colours
    }
}

// 3.0.20-beta.20: the whole textures' work kept from their uploads (laterLooks_), the oldest first, `budgetMs` of it a
// picture - their looks and the AI pack's key; a texture let go or of another size since: its work dropped
void Renderer11::workLater11(double budgetMs) {
    if (looksWorker_.running()) {  // 3.0.20-beta.36: on a thread of its own - here only what it made goes in
        workLaterTaken11(budgetMs);
        return;
    }
    if (!laterLooks_.size()) return;
    LARGE_INTEGER start, now;
    QueryPerformanceCounter(&start);
    uploadlater::Job j;
    while (laterLooks_.take(j)) {
        const auto it = textures_.find(j.upload.texture);
        if (it != textures_.end() && it->second.width == j.upload.rect.width() &&
            it->second.height == j.upload.rect.height()) {
            Texture& t = it->second;
            const uint32_t* px = j.pixels.data();
            t.leafy = foliage::leafyTexture(px, t.width, t.height, j.spriteCache);
            t.crown = foliage::animeLeaves(px, t.width, t.height, t.leafy, j.spriteCache);
            t.windows = townwin::ofUpload(j.upload, px, t.width, t.height);  // 3.0.29-beta.36
            t.fire = effect_light::fireOf(px, t.width, t.height, t.fireColour);
            t.light = effect_light::lightOf(px, t.width, t.height, t.lightColour);
            if (ai_) {
                std::vector<uint32_t> game;  // 2.5.18: the texels the pack knows it by
                const uint32_t* texels = full_colour::aiTexels(j.upload, px, game);
                ai_->noteUpload(j.upload.texture, t.width, t.height, j.upload, texels, nullptr, 0, px);
            }
        }
        QueryPerformanceCounter(&now);
        if (double(now.QuadPart - start.QuadPart) / qpcPerMs_ >= budgetMs) break;
    }
    QueryPerformanceCounter(&now);
    laterMostMs_ = std::max(laterMostMs_, double(now.QuadPart - start.QuadPart) / qpcPerMs_);
}

// 3.0.20-beta.36 (as device.cpp's workLaterTaken): the looks' thread's work - handed it as it has room, what it made
// taken into the textures still of those pixels and to the AI pack, `budgetMs` of it a picture
void Renderer11::workLaterTaken11(double budgetMs) {
    uploadlater::Job j;
    while (looksWorker_.room() && laterLooks_.take(j)) looksWorker_.give(std::move(j), ai_ != nullptr);
    LARGE_INTEGER start, now;
    QueryPerformanceCounter(&start);
    uploadlater::Looks l;
    bool any = false;
    while (looksWorker_.take(l)) {
        any = true;
        const auto it = textures_.find(l.texture);
        // 3.0.20-beta.45: of any upload of this texture's own - a write behind too (as device.cpp)
        if (it != textures_.end() && uploadlater::takes(it->second.looksFirst, it->second.looksSerial, l.serial) &&
            it->second.width == l.width && it->second.height == l.height) {
            Texture& t = it->second;
            t.leafy = l.leafy;
            t.crown = l.crown;
            t.windows = l.windows;  // 3.0.29-beta.36
            t.fire = l.fire;
            t.light = l.light;
            std::copy(l.fireColour, l.fireColour + 3, t.fireColour);
            std::copy(l.lightColour, l.lightColour + 3, t.lightColour);
            if (ai_)  // its key worked out there (none: the pack came on since - here)
                ai_->noteUpload(l.texture, t.width, t.height, l.upload, l.texels(), nullptr, 0, l.pixels.data(),
                                l.aiKey.empty() ? nullptr : &l.aiKey);
        }
        QueryPerformanceCounter(&now);
        if (double(now.QuadPart - start.QuadPart) / qpcPerMs_ >= budgetMs) break;
    }
    if (!any) return;
    while (looksWorker_.room() && laterLooks_.take(j)) looksWorker_.give(std::move(j), ai_ != nullptr);
    QueryPerformanceCounter(&now);
    laterMostMs_ = std::max(laterMostMs_, double(now.QuadPart - start.QuadPart) / qpcPerMs_);
}

void Renderer11::writeTarget(const FrameRecord& rec, const WriteTargetCmd& w) {
    const Rect r = w.rect;
    if (r.empty() || r.left < 0 || r.top < 0 || r.right > gameWidth_ || r.bottom > gameHeight_) return;
    const D3D11_BOX box = boxOf(r);
    const uint32_t* px = rec.pixels().data() + w.pixels;
    if (target_.width == gameWidth_ && target_.height == gameHeight_) {  // the game's size: straight in
        ctx_->UpdateSubresource(target_.texture, 0, &box, px, UINT(r.width()) * 4, 0);
        return;
    }
    // A larger target (stage 3 spec §5): the game's pixels into the helper of its size, stretched in.
    ctx_->UpdateSubresource(game_.texture, 0, &box, px, UINT(r.width()) * 4, 0);
    const float from[4] = {float(r.left), float(r.top), float(r.right), float(r.bottom)};
    blit(game_.srv, gameWidth_, gameHeight_, from, target_.rtv, scaleRect(r, scale_), target_.width, target_.height,
         -1.0f);
}

void Renderer11::draw(const FrameRecord& rec, const DrawCmd& d) {
    if (d.vertexCount == 0 || !geometry_) return;
    if (d.primitive != d3d7::PT_TRIANGLELIST && d.primitive != d3d7::PT_TRIANGLESTRIP) {
        static bool logged = false;  // the client only draws lists and strips (states.md §4)
        if (!logged) LOG_INFO("primitive type %u not drawn", static_cast<unsigned>(d.primitive));
        logged = true;
        return;
    }
    const size_t stride = FrameRecord::stride(d.fvf);
    if (d.vertexOffset + size_t(d.vertexCount) * stride > rec.vertexBytes().size() ||
        (d.indexCount && size_t(d.firstIndex) + d.indexCount > rec.indices().size()))
        return;
    const DrawSetup& s = rec.states()[d.state];
    // 3.0.16-beta.35: [effects] body_stamp (body_stamp11.cpp) - a character's sprite gathered for the depth; the
    // gathered ones put down at the next draw of something else
    const bool innerPass = seamPass_ || darknessPass_ || silhouettePass_ || stampPass_ || modelPass_ || ownPass_;
    // 3.0.20-beta.59 (R-4Q8PHP; as Direct3D 12's draw.cpp): a blended draw of the game's in another room - not drawn
    if (!innerPass && !s.ui && s.blend && inAnotherRoom(rec, d)) return;
    // 3.0.20-beta.24 (R-UAEQ32: in the 3D view a character's parts against the sky not drawn): without it the
    // characters' sprites and wings gathered all the world long, put down at its end - the 3D sky goes where nothing
    // has a depth (as draw.cpp's); what is drawn after them stays over them
    const bool stampsByHand = effects_.bodyStamp && remaster();
    const bool skyStamps = !stampsByHand && sky3dPs_ && camera::wideView();
    if (!innerPass && stampsByHand && !s.ui) {
        if (stampable(rec, d, s)) noteStamp(rec, d, s);
        else if (!stampRec_.draws().empty()) applyStamps();
    } else if (!innerPass && skyStamps && !s.ui) {
        if (stampable(rec, d, s)) noteStamp(rec, d, s);
    } else if (!innerPass && !stampRec_.draws().empty()) {
        applyStamps();
    }
    // 2.6.18: blindness's darkness waits for the world's effects (applyDarkness)
    if (!seamPass_ && !darknessPass_ && !s.ui && d.effect == uint8_t(effect_exe::Kind::Darkness) && !darknessLaid_) {
        noteDarkness(rec, d, s);
        return;
    }
    // 3.0.20-beta.10 (the owner's «делай все сразу»): the game's model state of the picture from its first model draw
    // and the fog of its world draws; the game's still models by us (game_models11.cpp) at the world's first blended
    // draw or the interface - before the seams' strips over the ground; 3.0.20-beta.12: and before the interface's
    // passes over the world (the torches' light and shadows, the night, the colours) when no blended draw came first
    if (!innerPass && !s.ui && s.zWrite && !s.blend && d.effect == 0) {
        if (d.fvf == d3d7::FVF_TL1 && !modelLikeTaken_) {
            modelLike_ = s;
            modelLikeKnown_ = modelLikeTaken_ = true;
        }
        if (d.fvf == d3d7::FVF_TL2 && !own_.likeKnown) own_.like = s, own_.likeKnown = true;  // 3.0.29-beta.27
        if (d.fvf == d3d7::FVF_TL1 || d.fvf == d3d7::FVF_TL2) noteModelFog(rec, d);
    }
    if (!innerPass && !modelsDone_ && (s.ui || s.blend)) {
        flushBatch();
        drawGameModels11();
        drawFlatWalls11();  // 3.0.23-beta.8: the 3D view's room walls, with the world's opaque draws
        drawOwnWorld11();   // 3.0.29-beta.27: and what lies past the map's edges
    }
    // 3.0.29-beta.27: its water with no blended draw of the world's before the interface - over the sky, which goes
    // where nothing has a depth
    if (!innerPass && s.ui && own_.drawn && !own_.waterDrawn) {
        flushBatch();
        if (!skyFillDone_ && sky3dPs_ && sky3dHazePs_ && camera::wideView() && cameraValid_) skyPass(true);
        drawOwnWater11(rec, size_t(&d - rec.draws().data()));
    }
    timeDraws(s.ui, true);  // 2.5.15: the world's and the interface's spans on the card
    // 0.59: the colours over the world, before the interface's first draw (as Direct3D 12's applyGrade); 0.61: the
    // torches' light before them
    // 0.90: a pass of the driver's own draws over what the game drew so far: the gathered call goes first
    if (s.ui && worldDrawn_ && (!stepsDone_ || !nightDone_ || !lightDone_ || !floorDone_ || !mistDone_ ||
                                !sky3dDone_ || !holidayDone_ || !shaftsDone_ || !heatDone_ || !bloomDone_ ||
                                !gradeDone_ || !weatherDone_ || !darknessLaid_ || !silhouetteLaid_))
        flushBatch();
    if (s.ui && worldDrawn_ && !stepsDone_) applySteps();  // 2.5.2: on the ground, under the night
    if (s.ui && worldDrawn_ && !nightDone_) applyNight();  // 0.63: the lights shine out of it
    if (s.ui && worldDrawn_ && !lightDone_) {
        applyTorchLight();
        applyEmbers();    // 2.5.3: the skills' sparks about the places it gathered
        applyCritters();  // 2.5.4: the living world, the embers shining out of the night
    }
    if (s.ui && worldDrawn_ && !floorDone_) applyFloorReflections();  // 2.5.3: lit, before the mists
    if (s.ui && worldDrawn_ && !mistDone_) applyMist();  // 2.5: over the ground, before the colours
    if (s.ui && worldDrawn_ && !sky3dDone_) applySky3d();  // 3.0.19-beta.6: the 3D view's sky and haze
    if (s.ui && worldDrawn_ && !holidayDone_) applyHoliday();  // 3.0.25-beta.6: the garlands, the fireworks
    if (s.ui && worldDrawn_ && !shaftsDone_) applyShafts();  // 2.5.5: the light in the air
    if (s.ui && worldDrawn_ && !heatDone_) applyHeat();  // 2.5.3: the hot air over all of that
    if (s.ui && worldDrawn_ && !bloomDone_) applyBloom();  // 2.5.2: before the colours (ao.cpp finishWorld)
    if (s.ui && worldDrawn_ && !gradeDone_) applyGrade();
    if (s.ui && worldDrawn_ && !flies_.empty()) applyFireflies();  // 1.0.1: with the torches' light
    if (s.ui && worldDrawn_ && !weatherDone_) applyWeather();  // 2.5: in front of all of it
    if (s.ui && !silhouetteLaid_) applySilhouette();  // 3.0.13-beta.30: the character's shape over what hides it
    if (s.ui && !darknessLaid_) applyDarkness();  // 2.6.18: blindness's darkness over all of it
    if (s.ui && glowDrawn_) addGlow();  // 1.0: the world's glow onto it, before the interface
    if (s.ui && inWorld_) pmark("the world made larger");  // 3.0.5-beta.4: [debug] profile's own span
    if (s.ui) exitWorld();              // 2.5.16: the world made larger into the picture, the interface sharp
    if (s.ui) timeDraws(true, false);   // 2.5.15: the interface's span after the world's effects
    // 1.0: from the world's first draw that adds light, its draws write into the glow too
    if (!stampPass_ && !s.ui && s.blend && s.dstBlend == d3d7::BLEND_ONE && !glowActive_ && glowWanted())
        startGlow();
    const bool toGlow = !s.ui && glowActive_ && d.effect != uint8_t(effect_exe::Kind::Aura) &&  // 1.25
                        d.effect != uint8_t(effect_exe::Kind::HitFlash) &&  // 3.0.17-beta.22: no white dome
                        !effect_exe::isCasting(d.effectId);                                          // 2.7.39
    // 2.5.2: a torch's layers - the glow and (torch_flame) the flame drawn anew once the world is (takeTorch)
    if (!seamPass_ && !stampPass_ && !s.ui && d.vertexCount == 4 && !objectTextures_.empty() && effects_.torch &&
        takeTorch(rec, d))
        return;
    // 2.6.12: the torches off, the game's flames (drawn as it has them) still show the embers where the fires are
    if (!seamPass_ && !s.ui && d.vertexCount == 4 && !objectTextures_.empty() && !effects_.torch && crittersNeedFire())
        noteCritterFlame(rec, d);
    // 2.7.54 (as draw.cpp): a draw of a map warp - its rings, floor or sparks - shaded anew where the game draws it;
    // the light round it (2.5.3) by its floor's middle (notePortal)
    const portal::Part warp = !s.ui && d.effect == uint8_t(effect_exe::Kind::Portal)
                                  ? portal::partOf(int(d.effectId), s.blend, s.srcBlend, s.dstBlend, d.vertexCount)
                                  : portal::Part::None;
    const bool warpDrawn = portal::reshaded(warp) && newPortalWanted();  // 2.7.55: its rings and floor
    if (warpDrawn && warpsToldMap_ != map_) {  // once a map, for the reports
        warpsToldMap_ = map_;
        LOG_INFO("portals: the warps shaded anew on %s (Direct3D 11)", map_.c_str());
    }
    if (warp == portal::Part::Floor && portalsWanted()) notePortal(rec, d);
    // 2.5.2: a character's round shadow - its feet followed for the footprints and the ripples (as draw.cpp)
    if (!s.ui && d.effect == uint8_t(effect_exe::Kind::Shadow) && (stepKind() || ripplesWanted() || crittersNeedFeet()))
        noteFoot(rec, d);
    // 2.5.1: the fire of skills (as draw.cpp): an added picture that looks like fire, or one that lights in its own
    // colour - not the maps' objects (their own); 2.7.21: an orb of light whatever its blend
    float orb[3];
    const bool orbDraw = !s.ui && s.blend && effect_light::orbOf(d.effectId, orb);
    if (orbDraw && fireWanted() && !stampPass_) noteFire(rec, d, 1.0f, orb, true);
    if (!stampPass_ && !s.ui && s.blend && s.dstBlend == d3d7::BLEND_ONE && !orbDraw && fireWanted() &&
        d.texture[0]) {
        const auto ft = textures_.find(d.texture[0]);
        const bool mine = (d.effect == uint8_t(effect_exe::Kind::None) ||
                           d.effect == uint8_t(effect_exe::Kind::Skill)) &&
                          !effect_exe::isCasting(d.effectId);  // 2.7.39 (draw.cpp)
        if (ft != textures_.end() && ft->second.fire > 0.15f && mine) {
            noteFire(rec, d, ft->second.fire, ft->second.fireColour);
        } else if (ft != textures_.end() && effects_.skillColours && ft->second.light > skillLightFloor() && mine &&
                   (objectTextures_.empty() || objectTextures_.of(d.texture[0]) == objects::Kind::None)) {
            noteFire(rec, d, ft->second.light, ft->second.lightColour);
        }
    }
    // 1.0.1: a firefly the game draws - drawn anew at the interface instead
    if (!s.ui && d.effect == uint8_t(effect_exe::Kind::Firefly) && firefliesWanted() && takeFirefly(rec, d)) return;
    // 2.7.40 (draw.cpp): the game's own snow where ours falls
    const bool ownWeather = effects_.weather && effects_.weatherAmount > 0 && weatherPs_;
    if (!s.ui && weather::hidesGameEffect(weather_, ownWeather, d.effectId)) return;
    if (!s.ui) worldDrawn_ = true;
    // 0.60.1: the characters' shadows, before the first blended draw after the ground (as draw.cpp does)
    if (!s.ui && d.fvf == d3d7::FVF_TL2) groundDrawn_ = true;
    // 2.5.4: the grass's next cells; 2.5.9 the next frame's smooth hills, this frame's seams
    if (!seamPass_ && !ownPass_ && !s.ui && d.fvf == d3d7::FVF_TL2 && s.zWrite &&
        (grassWanted() || grass3dWanted() || hillsWanted() || seamsWanted()))  // 3.0.19-beta.37: the 3D grass's too
        noteGround(rec, d);
    // 2.5.9 (draw.cpp 1.16): an opaque draw of the world into the next frame's mirror
    // 3.0.16-beta.35: also the torches' shadows' casters (this frame's)
    if (!seamPass_ && !modelPass_ && !ownPass_ && !s.ui && !s.blend && s.zEnable && s.zWrite &&
        (mirrorCollecting() || shadowCollecting()))
        noteCaster(rec, d, s);
    // 3.0.16-beta.35: a character standing, for the torches' shadows (torch_shadows11.cpp)
    if (!innerPass && !s.ui && s.blend && d.vertexCount == 4 && d.texture[0] && shadowCollecting())
        noteStanding(rec, d);
    // 2.5.9 (draw.cpp 1.9): the seams' strips at the first blended draw of the world, before the soft shadows - drawn
    // by this function (seamPass_), which makes no notes and no passes for them
    if (!seamPass_ && !ownPass_ && !s.ui && s.blend && !seamsDone_ && seamsWanted() && !groundTris_.empty()) {
        flushBatch();
        pmark("ground seams' strips");  // 3.0.5-beta.13: [debug] profile's own span
        applySeams();
        pmark(effectName11(kTimeWorld11));
    }
    const bool passes = !seamPass_ && !ownPass_ && !s.ui && s.blend && groundDrawn_;  // before the characters
    if (passes && !aoDone_ && aoWanted()) {  // 2.5.1: before the characters (draw.cpp)
        flushBatch();
        applyAo();
    }
    if (passes && !groundLifeDone_ && groundLifeWanted() && cameraValid_) {  // 2.5.4
        flushBatch();
        applyGroundLife();
    }
    // 3.0.20-beta.48 (as Direct3D 12's draw.cpp): the 3D view's sky where nothing is drawn, before the world's
    // blended draws - an effect, an item, a blade of grass against it stays over it
    if (passes && !skyFillDone_ && sky3dPs_ && sky3dHazePs_ && camera::wideView() && cameraValid_) {
        flushBatch();
        skyPass(true);
    }
    if (passes && !grassDone_ && grassWanted()) {  // 2.5.4: under the characters
        flushBatch();
        applyGrass();
    }
    if (passes && !grass3dDone_ && grass3dWanted()) {  // 3.0.19-beta.37: the 3D view's, under the characters too
        flushBatch();
        applyGrass3d();
    }
    if (passes && !animeDone_ && animeWanted()) {  // 3.0.29-beta.4: all of that as if drawn
        flushBatch();
        applyAnime();
    }
    if (passes && !shadowsDone_ && shadowsWanted()) {
        flushBatch();  // 0.90
        applyActorShadows(rec, size_t(&d - rec.draws().data()));
    }
    // 3.0.25-beta.13 ([effects] season_breath): the players' mouths from the same draw on, once a frame
    if (passes && !breathNoted_ && breathWanted()) noteBreath(rec, size_t(&d - rec.draws().data()));
    // 3.0.25-beta.42 ([effects] footprints_by_gait): the round shadows' gaits likewise, before the first one's foot
    if (passes && !gaitsNoted_ && gaitsWanted()) noteGaits(rec, size_t(&d - rec.draws().data()));
    // 3.0.29-beta.27: the sea past the map's edges and the far water before the game's own sorted list (draw.cpp's)
    if (!innerPass && !s.ui && s.blend && !s.zWrite && own_.drawn && !own_.waterDrawn)
        drawOwnWater11(rec, size_t(&d - rec.draws().data()));
    bindTarget();
    // Stage 6: a window tile whose twin was made at this scale is drawn from the twin, a texel per target pixel.
    const bool twin = d.twin && s.ui && twinMatches(d.twinScale, scale_) && textures_.count(d.twin);
    const Texture* t[2] = {&white_, &white_};
    for (int i = 0; i < 2; ++i) {
        const uint32_t id = i == 0 && twin ? d.twin : d.texture[i];
        const auto it = id ? textures_.find(id) : textures_.end();
        if (it != textures_.end())
            t[i] = &it->second;
        else if (id)
            noteDrawnWhite(id, i);  // 3.0.19-beta.43
    }
    // 0.47: AI textures - a texture with a picture of its own is drawn from it (the world's; the interface's big
    // pictures), its mip levels sampled also where the game uses none: four times the texels would shimmer.
    ID3D11ShaderResourceView* srvs[2] = {t[0]->srv, t[1]->srv};
    StageSetup sampled[2] = {s.stage[0], s.stage[1]};
    bool aiDrawn[2] = {false, false};
    bool addedSprite = false;  // 3.0.19-beta.5: an actor's frame added as light - the game's own picture
    const bool aiHere = !s.ui || aiInterfaceAt(scale_);  // 0.89: not the interface at the game's own size
    if (ai_ && aiHere && !ownPass_) {
        for (int i = 0; i < 2 && !(d.twin && s.ui); ++i) {
            // 2.2.2: a sprite cache's by the kind of the cell drawn
            const uint8_t source = t[i]->cells.empty() ? 0
                                                       : spriteSourceOf(t[i]->cells, t[i]->width, t[i]->height,
                                                                        rec.vertexBytes(), d.vertexOffset, stride,
                                                                        d.vertexCount);
            ID3D11ShaderResourceView* copy = t[i] != &white_ ? ai_->copyOf(d.texture[i], s.ui, source) : nullptr;
            if (!copy) continue;
            // 3.0.19-beta.5 (R-P75FMG, core/ai_copy_blend.hpp): an actor's frame added as light - Assumptio's glow
            // of the body and the head - keeps the game's own picture
            if (!t[i]->cells.empty() && aicopy::gameOwnWhenAdded(source, s.ui, s.blend, s.dstBlend)) {
                addedSprite = true;
                continue;
            }
            srvs[i] = copy;
            aiDrawn[i] = true;
            if (sampled[i].mipFilter != d3d7::TFP_POINT && sampled[i].mipFilter != d3d7::TFP_LINEAR)
                sampled[i].mipFilter = d3d7::TFP_LINEAR;
        }
        if (!s.ui) {  // what the draw shows: the ground, its lightmap, a sprite, an effect, the rest of the world
            ai::DrawFacts facts;
            facts.uvSets = d.fvf == d3d7::FVF_TL2 ? 2 : 1;
            facts.additive = s.blend && s.dstBlend == d3d7::BLEND_ONE;
            facts.flatQuad = d.vertexCount == 4 && ai::flatQuad(rec.vertexBytes().data() + d.vertexOffset, stride,
                                                                d.vertexCount, d.indexCount);
            for (int i = 0; i < 2; ++i) {
                if (!d.texture[i] || t[i] == &white_) continue;
                facts.stage = i;
                ai_->noteWorldUse(d.texture[i], ai::drawKind(facts));
            }
        } else if (!twin && d.texture[0] && t[0] != &white_) {
            ai_->noteUiUse(d.texture[0]);
        }
    }
    // 3.0.20-beta.68 (core/sharp_art, the owner's item 7; gpu/draw.cpp): a skill's painted picture - from the driver's
    // copy four times larger, where the pack's AI picture of it is not drawn; smooth through the copy's levels
    bool artDrawn = false;
    if (d.sharpArt && !(d.twin && s.ui)) {
        const auto art = aiDrawn[0] ? textures_.end() : textures_.find(d.sharpArt);
        if (art != textures_.end() && art->second.srv) {
            srvs[0] = art->second.srv;
            artDrawn = true;
            sampled[0].magFilter = d3d7::TFG_LINEAR;
            sampled[0].minFilter = d3d7::TFN_LINEAR;
            sampled[0].mipFilter = d3d7::TFP_LINEAR;
        }
        sharpArt_.note(artDrawn, aiDrawn[0], "Direct3D 11");
    }
    // 3.0.19-beta.43: the ground's first texture, for the log; 3.0.22-beta.10 (R-3SA4RB, core/ground_light.hpp): and
    // its light map (stage 1) - checked against the game's memory once a map and at a report
    if (!s.ui && !ownPass_ && d.fvf == d3d7::FVF_TL2) {
        const auto sourceOf = [&](int i) {
            return !d.texture[i]     ? groundlight::Source::None
                   : t[i] == &white_ ? groundlight::Source::Gone
                   : aiDrawn[i]      ? groundlight::Source::Copy
                                     : groundlight::Source::Game;
        };
        const groundlight::Source s0 = sourceOf(0), s1 = sourceOf(1);
        const bool smooth = effects_.smoothLight && t[1]->width == 256 && t[1]->height == 256;  // as c.stage1 below
        groundlight::note(stats_.ground, s0, s1, s.stage[1].colorOp, smooth);
        groundlight::note(groundMap_, s0, s1, s.stage[1].colorOp, smooth);
        const bool due = !groundMapChecked_ && groundChecks_ < kGroundChecks && GetTickCount64() - groundMapAt_ >= 3000;
        if (groundAsked_ || due) {
            const bool pictures = groundAsked_;
            groundAsked_ = false;
            groundMapChecked_ = true;
            if (!pictures) ++groundChecks_;
            checkGroundLight(d, t[1] == &white_ ? nullptr : t[1], s1, pictures);
        }
    }
    // 2.5.20: super-light - the ground's and the models' textures as their colour alone (light::kFlatWorld); the
    // sprites, the effects and the interface as they are
    if ((light_ & light::kFlatWorld) && !s.ui && !twin && d.texture[0] && t[0] != &white_) {
        ai::DrawFacts facts;
        facts.uvSets = d.fvf == d3d7::FVF_TL2 ? 2 : 1;
        facts.additive = s.blend && s.dstBlend == d3d7::BLEND_ONE;
        facts.flatQuad = d.vertexCount == 4 && ai::flatQuad(rec.vertexBytes().data() + d.vertexOffset, stride,
                                                            d.vertexCount, d.indexCount);
        const ai::Kind kind = ai::drawKind(facts);
        const auto it = textures_.find(d.texture[0]);
        if ((kind == ai::Kind::Ground || kind == ai::Kind::Objects) && it != textures_.end())
            if (ID3D11ShaderResourceView* flat = flatView(it->second)) {
                srvs[0] = flat;
                aiDrawn[0] = false;
            }
    }
    Constants c{};
    c.targetSize[0] = float(target_.width);
    c.targetSize[1] = float(target_.height);
    packStage(s.stage[0], d.keyed[0], c.stage0);
    packStage(s.stage[1], d.keyed[1], c.stage1);
    const bool own = !seamPass_ && !darknessPass_ && !silhouettePass_ && !stampPass_ && !ownPass_;
    if (own && (holeFlags_ & 2) && d.texture[0]) {  // 3.0.13-beta.30: [effects] silhouette (draw.cpp's)
        const auto st = textures_.find(d.texture[0]);
        if (ownSprite(rec, d, s, hole_, st != textures_.end() && !st->second.cells.empty())) noteSilhouette(rec, d, s);
    }
    if (silhouettePass_) {
        std::copy(hole_, hole_ + 8, c.hole);
    }
    // 2.5.2: the ground's lightmap (its 256x256 atlas of 8x8 cells) sampled smoothly (as draw.cpp, 0.22.6) - the
    // weak set's own, never set here until now
    if (effects_.smoothLight && !s.ui && d.fvf == d3d7::FVF_TL2 &&
        ((t[1]->width == 256 && t[1]->height == 256) ||
         (ownPass_ && d.texture[1] && d.texture[1] == own_.atlas)))
        c.stage1[1] |= 1u << 25;
    c.alphaTest = s.alphaTest ? uint32_t(s.alphaFunc) | uint32_t(s.alphaRef) << 8 | 1u << 16 : 0u;
    // 3.0.15-beta.4 (beta.2-.3 set these before the line above wrote alphaTest anew: the game's look stayed)
    // 3.0.15-beta.2: [effects] new_casting (draw.cpp's)
    if (d.effectId == castlook::kRingId || d.effectId == castlook::kCircleId) {
        c.alphaTest |= d.effectId == castlook::kRingId ? 1u << 24 : 1u << 25;
        c.twin[0] = 0.0f;
        c.twin[3] = waterTime();
    }
    // 3.0.15-beta.8, .11: [effects] mage_effects' parts (core/mage_looks.hpp, shaders.cpp mageLayer/mageSolid) - the
    // element's colours in reproject 3-11 (core, edge, deep; motion only otherwise, not a material's or leaves')
    if (magelook::isOurs(d.effectId)) {
        const magelook::Part part = magelook::partOfId(d.effectId);
        c.alphaTest |= part == magelook::Part::Layer   ? 1u << 26
                       : part == magelook::Part::Solid ? 1u << 27
                       : part == magelook::Part::Orb   ? (1u << 26 | 1u << 28)  // 3.0.16-beta.10: both - the spheres
                       : part == magelook::Part::Flame ? (1u << 27 | 1u << 28)  // 3.0.16-beta.24: Fire Wall
                       : part == magelook::Part::Soft  ? (1u << 26 | 1u << 27)  // 3.0.16-beta.27: mage_soft
                                                       : 1u << 28;
        const magelook::Palette pal = magelook::paletteOf(magelook::elementOfId(d.effectId));
        for (int k = 0; k < 3; ++k) {
            c.reproject[3 + k] = pal.core[k];
            c.reproject[6 + k] = pal.edge[k];
            c.reproject[9 + k] = pal.deep[k];
        }
    }
    c.fogEnable = gameFogDrawn(s.fog, effects_.noGameFog, outdoors_, camera::wideView()) ? 1u : 0u;  // .24-b67
    c.fogColor[0] = float((s.fogColor >> 16) & 255) / 255.0f;
    c.fogColor[1] = float((s.fogColor >> 8) & 255) / 255.0f;
    c.fogColor[2] = float(s.fogColor & 255) / 255.0f;
    c.fogColor[3] = gameFogShare(effects_.thinDungeonFog, outdoors_, camera::wideView());  // 3.0.29-beta.18
    if (c.fogEnable == 1 && !s.ui) {  // 3.0.22-beta.19: the world's fog, for the 3D sky's horizon
        frameFogSeen_ = true;
        std::copy(c.fogColor, c.fogColor + 3, frameFog_);
    }
    c.colorKey = s.colorKey ? 1u : 0u;
    c.uiMode = uint32_t(uiFilterMode(s.ui, scale_, uiSharp_ ? UiFilter::Sharp : UiFilter::Smooth));
    // the AI's picture has the detail the game's pixels lack: sampled as it is; 3.0.18-beta.178: a sharp copy too
    if (aiDrawn[0] || d.sharpCopy || artDrawn) c.uiMode = 0;
    if (d.effect == uint8_t(effect_exe::Kind::Panel)) c.uiMode = 0;  // 3.0.3-beta.8: at the target's pixels
    // 3.0.20-beta.70 (the owner's pick 2 of the camera's options; shade()'s nearFade, gpu/draw.cpp)
    if (view3d::nearFades(effects_.nearFade3d, camera::wideView(), s.ui, d.overAll)) c.alphaTest |= 1u << 29;
    if (twin) {  // the tile's first game pixel is the window's place plus the tile's (spec §6)
        float quad[4];
        uiPixels(rec, d, quad);
        c.uiMode = 3;
        c.twin[0] = float(tileOrigin(int(quad[0]) - d.twinTile[0], d.twinTile[0], scale_, d.twinScale));
        c.twin[1] = float(tileOrigin(int(quad[1]) - d.twinTile[1], d.twinTile[1], scale_, d.twinScale));
        c.twin[2] = float(t[0]->width);
        c.twin[3] = float(t[0]->height);
    } else if (c.uiMode != 0) {
        uiPixels(rec, d, c.uiPixels);
    }
    c.scale = float(scale_);
    if (!s.ui && d.fvf == d3d7::FVF_TL2 && c.uiMode == 0 && effects_.relief && effects_.reliefStrength > 0) {
        c.stage1[1] |= 1u << 26;  // 0.71: the ground's relief (as draw.cpp)
        c.uiPixels[0] = float(std::clamp(effects_.reliefStrength, 0, 200)) / 100.0f;
        c.uiPixels[1] = t[0] ? float(t[0]->width) : 0.0f;  // 1.5.10: the game's texels, also under an AI picture
        // 2.6.7 (draw.cpp): the projection for shade()'s seen - else 0 without the materials, the hills, the seams
        const camera::Projection p = camera::projectionFor(gameWidth_, gameHeight_);
        const float proj[6] = {p.f0, p.f1, p.cx, p.cy, p.nearZ, p.farZ};
        std::memcpy(c.projection, proj, sizeof proj);
    }
    // 2.6.19 (draw.cpp): leaves as the game draws a tree's - alpha-tested, not blended: never a sprite or an effect
    const bool leaves = !s.ui && !twin && c.uiMode == 0 && t[0] && t[0]->leafy && d.fvf != d3d7::FVF_TL2 && !s.blend &&
                        !ownPass_ && !leafPass_;  // 3.0.20-beta.34: the card's leaves' look worked out from their box
    float swayTop = 0.0f, swayBottom = 0.0f;  // 0.64: leaves in the wind (as draw.cpp)
    if (leaves && effects_.foliage && effects_.foliageStrength > 0 && yExtent(rec, d, swayTop, swayBottom)) {
        const unsigned long long now = GetTickCount64();
        if (!clockStart_) clockStart_ = now;
        c.twin[0] = foliage::kSwing * float(effects_.foliageStrength) / 100.0f;  // 2.7.30
        // 3.0.20-beta.48 (as Direct3D 12's): in the 3D view as far in the world wherever the tree stands
        if (camera::wideView())
            c.twin[0] = foliage::swingAt(c.twin[0], firstDepth(rec, d), camera::fovNow());
        c.twin[1] = swayBottom;
        c.twin[2] = swayBottom - swayTop;
        c.twin[3] = float(double(now - clockStart_) / 1000.0);
    }
    if (leaves) {  // 1.7: the trees
        const LeafLook l = leafLookNow();
        leafShading(rec, d, l, c);
        if (effects_.leafFall) noteCrown(rec, d);  // 2.5.4: the leaves falling from it (the living world)
    }
    // 0.99, the modern water (as draw.cpp): a cell of the map's water by water_vs/water_ps, from the picture and the
    // depth before the frame's first water; without them as the game draws it.
    bool water = false;
    // 3.0.24-beta.78: a run of cells gathered by the driver (core/quad_batch) alike
    const bool newWater = effects_.water && waterVs_ && waterPs_;
    if (!s.ui && (newWater || own_.oneSea) && cameraValid_ && d.fvf == d3d7::FVF_TL1 && ownWater_ != 2 &&
        (ownWater_ == 1 || water::cellsShaped(d.vertexCount, d.indexCount)) && s.blend &&
        s.srcBlend == d3d7::BLEND_SRCALPHA && s.dstBlend == d3d7::BLEND_INVSRCALPHA &&
        (ownWater_ == 1 ||
         (d.vertexOffset + 4 * stride <= rec.vertexBytes().size() &&
          water::isWaterCells(rec.vertexBytes().data() + d.vertexOffset, stride, d.vertexCount, d.indexCount,
                              d.primitive == d3d7::PT_TRIANGLESTRIP)))) {
        if (!ownWater_ && own_.oneSea) return;  // 3.0.29-beta.27: one sea with what lies past the edges - ours
        water = newWater && (!toGlow || waterGlowPs_) && copyForWater();  // 1.0: in the glow, its own glow shader
    }
    if (water && !waterTiming_) {  // 3.0.24-beta.53: a later run of the water's - timed with the water's
        flushBatch();
        if (!waterMore_) effectBegin(kTimeWaterMore11), waterMore_ = true;
        waterTiming_ = true;
    }
    if (waterTiming_ && !water) endWaterTiming();  // 3.0.24-beta.42: the water's own draws timed with its copies
    // 3.0.29-beta.28 (TestHD 30.12, Alberta with the world's reflections off: no sea at all): the water's sky map drawn
    // into a target of its own (copyForWater) - the frame's first water went there with it
    if (water) bindTarget();
    if (water && !ownWater_) noteWaterLevel(rec, d);  // 2.5.4: the creatures' water level; 2.7.2: the grass's
    if (water && !mirrorDone_ && waterLevelKnown_ && mirrorCollecting() && !mirrorCasters_.empty()) {
        applyMirror();  // 2.5.9 (draw.cpp 1.16): the world mirrored, before the frame's first water
        bindTarget();
    }
    if (water) {  // the game's camera, the waves' time and the page's settings (water_ps)
        std::memcpy(c.reproject, viewToWorld_, sizeof c.reproject);
        const camera::Projection p = camera::projectionFor(gameWidth_, gameHeight_);
        const float proj[6] = {p.f0, p.f1, p.cx, p.cy, p.nearZ, p.farZ};
        std::memcpy(c.projection, proj, sizeof proj);
        c.sharpen = waterTime();
        c.footprint = float(effects_.waterWaves) / 100.0f;
        c.twin[0] = float(effects_.waterReflections) / 100.0f;
        c.twin[1] = float(effects_.waterClarity) / 100.0f;
        // 1.7: the water's life (water_ps waterLife); 2.5.9 and its parts - the foam, the glints, the light on the
        // bed (Direct3D 12's since 2.4, never set here until now)
        c.twin[3] = waterLife();
        if (mirrorMade_) c.stage0[1] |= 1u << 27;  // 2.5.9 (draw.cpp 1.16): the world mirrored (t5)
        if (waterSkyReady_ && waterSky_.srv) c.stage0[1] |= 1u << 30;  // 3.0.24-beta.129: its sky map (t1)
        if (camera::wideView() && c.fogEnable == 0) {  // 3.0.19-beta.41: the 3D view's horizon its sky (water_ps)
            const float night = float(std::clamp(effects_.nightNow, 0, 100)) / 100.0f;
            const view3d::Sky sky = view3d::skyOf(night, !outdoors_, overcastNow(), weather::gloomy(map_));
            std::copy(sky.horizon, sky.horizon + 3, c.fogColor);
            c.fogColor[3] = 2.0f;
            // 3.0.20-beta.32: the sky it reflects (draw.cpp's)
            c.hole[0] = night;
            // 3.0.20-beta.49: 1 under the open sky, and the sky's parts (stars, the moon, the dawn's glow)
            c.hole[1] = outdoors_ ? 1.0f + float(waterSkyParts()) : 0.0f;  // 3.0.20-beta.72: the far ranges too
            float toSun[3] = {0.0f, 0.0f, 0.0f};
            if (outdoors_ && skySun(toSun)) std::copy(toSun, toSun + 3, c.hole + 4);  // 3.0.22-beta.15
        }
        if (const SeaRidge& ridge = seaRidgeNow(); ridge.wide > 0.0f) {  // 3.0.29-beta.34: in the ripples' free places
            c.uiPixels[3] = ridge.half[0];
            c.sourceRect[3] = ridge.half[1];
            c.sourceClamp[3] = ridge.wide;
        }
        if (ripplesWanted()) {  // 2.5.2 (draw.cpp 0.94): the three newest steps (x, z, age), one in each free vector
            float* slot[3] = {c.uiPixels, c.sourceRect, c.sourceClamp};
            int n = 0;
            const float now = waterTime();
            const std::deque<footsteps::Step>& steps = footTracker_.steps();
            for (auto it = steps.rbegin(); it != steps.rend() && n < 3; ++it) {
                const float age = now - it->born;
                if (age < 0.0f || age > kRippleLife) continue;
                slot[n][0] = it->x;
                slot[n][1] = it->z;
                slot[n][2] = age;
                ++n;
            }
            c.twin[2] = float(n);
        }
        if (!waterCells_++) LOG_INFO("water: the map's water found, drawn anew (Direct3D 11)");
    }
    // 2.5.2: a puff of the chimneys' smoke (smoke_ps, draw.cpp 0.24) and a cell of lava (lava_ps, 0.31) by their own
    // shaders: the camera backwards, the time, the density or the brightness; the lava lights around it
    bool smoke = false, lava = false;
    if (!s.ui && !water && smokeWanted() && d.vertexCount == 4 && !objectTextures_.empty() &&
        objectTextures_.of(d.texture[0]) == objects::Kind::Smoke)
        smoke = d.vertexOffset + 4 * stride <= rec.vertexBytes().size();
    if (!s.ui && !water && !smoke && lavaWanted() && d.fvf == d3d7::FVF_TL1 &&
        (d.vertexCount == 4 || ownWater_ == 2) && s.blend &&
        s.srcBlend == d3d7::BLEND_SRCALPHA && s.dstBlend == d3d7::BLEND_INVSRCALPHA && lavaMap()) {
        lava = ownWater_ == 2 ||
               (d.vertexOffset + 4 * stride <= rec.vertexBytes().size() &&
                water::isLavaQuad(rec.vertexBytes().data() + d.vertexOffset, stride, d.vertexCount, d.indexCount,
                                  d.primitive == d3d7::PT_TRIANGLESTRIP));
        if (lava && !ownWater_) noteLava(rec, d);
        if (lava && !lavaLogged_) LOG_INFO("lava: %s's drawn as living lava (Direct3D 11)", map_.c_str());
        lavaLogged_ = lavaLogged_ || lava;
    }
    if (smoke || lava) {
        static const float kSame[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};  // the camera unknown: the view itself
        std::memcpy(c.reproject, cameraValid_ ? viewToWorld_ : kSame, sizeof c.reproject);
        const camera::Projection p = camera::projectionFor(gameWidth_, gameHeight_);
        const float proj[6] = {p.f0, p.f1, p.cx, p.cy, p.nearZ, p.farZ};
        std::memcpy(c.projection, proj, sizeof proj);
        c.twin[3] = waterTime();
    }
    if (smoke) {  // its depth (the quad's), the density
        float rhw = 0.0f;
        for (size_t k = 0; k < 4; ++k) {
            float w = 0.0f;
            std::memcpy(&w, rec.vertexBytes().data() + d.vertexOffset + k * stride + 12, sizeof w);
            rhw += w * 0.25f;
        }
        c.twin[0] = rhw > 0.0f ? 1.0f / rhw : 1.0f;
        c.footprint = float(std::clamp(effects_.smokeDensity, 0, 200)) / 100.0f;
        if (!smokeLogged_) LOG_INFO("smoke: the chimneys' smoke drawn anew (Direct3D 11)");
        smokeLogged_ = true;
    }
    if (lava) c.footprint = float(std::clamp(effects_.lavaBrightness, 0, 200)) / 100.0f;
    // 2.5.3: a face of one of the forest's beams of light (ray_ps, draw.cpp 0.30): its middle and foot noted for the
    // dust and the light where it falls
    const bool ray = !s.ui && !water && !smoke && !lava && d.effect == uint8_t(effect_exe::Kind::Ray) && raysWanted() &&
                     d.vertexOffset + size_t(d.vertexCount) * stride <= rec.vertexBytes().size();
    if (ray) {
        noteRay(rec, d);
        static const float kSame[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};
        std::memcpy(c.reproject, cameraValid_ ? viewToWorld_ : kSame, sizeof c.reproject);
        const camera::Projection p = camera::projectionFor(gameWidth_, gameHeight_);
        const float proj[6] = {p.f0, p.f1, p.cx, p.cy, p.nearZ, p.farZ};
        std::memcpy(c.projection, proj, sizeof proj);
        c.twin[3] = waterTime();
        c.footprint = float(std::clamp(effects_.raysBrightness, 0, 200)) / 100.0f;
        if (!raysLogged_) LOG_INFO("rays: the forest's light drawn anew (Direct3D 11)");
        raysLogged_ = true;
    }
    if (warpDrawn) {  // 2.7.54 (draw.cpp): the part, the time and the strength
        c.sourceRect[3] = float(int(warp));
        c.twin[3] = waterTime();
        c.footprint = float(std::clamp(effects_.portalsStrength, 0, 200)) / 100.0f;
    }
    // 0.67, soft particles (as draw.cpp): an effect facing the screen fades where it goes into the ground; the
    // depth read while it is tested only.
    const bool adds = s.blend && s.dstBlend == d3d7::BLEND_ONE;
    // 1.0: its colour into the glow - light it adds, or a factor it multiplies the light under it by (as draw.cpp)
    if (toGlow && (adds || (s.blend && (s.srcBlend == d3d7::BLEND_ZERO || s.srcBlend == d3d7::BLEND_DESTCOLOR))))
        c.alphaTest |= 1u << 19;
    if (toGlow && adds && d.effect == uint8_t(effect_exe::Kind::Skill)) c.alphaTest |= 1u << 22;  // 2.7.36
    // 2.7.38 (draw.cpp): a skill's added light laid over softly, the target's colour its factor
    const bool softAdd = effect_exe::softAdd(effects_.skillsSoft, !s.ui && adds, d.effect, s.srcBlend);
    if (softAdd && s.srcBlend == d3d7::BLEND_SRCALPHA) c.alphaTest |= 1u << 23;
    // 3.0.26-beta.19 ([effects] season_halo, gpu/draw.cpp): an actor's frame added as light where the winter's snow
    // lies laid over in gold - source alpha over its inverse (the blend below), the colour by bit 30 (3.0.26-beta.22
    // alone light blue)
    bool tintHalo = false;
    if (!s.ui && adds && effects_.seasonHalo && !t[0]->cells.empty()) {
        const uint8_t source = spriteSourceOf(t[0]->cells, t[0]->width, t[0]->height, rec.vertexBytes(),
                                              d.vertexOffset, stride, d.vertexCount);
        tintHalo = aicopy::tintOnSnow(true, snowGroundShown(), source, s.ui, s.blend, s.dstBlend);
    }
    if (tintHalo) {
        c.alphaTest |= 1u << 30;
        if (haloToldMap_ != map_) {
            haloToldMap_ = map_;
            LOG_INFO("Assumptio: an actor's frame added as light over the winter's snow - laid over in gold (%s, "
                     "Direct3D 11)", map_.c_str());
        }
    }
    // 3.0.11-beta.197: an HD copy added with the source's factor one - its colour times its alpha (gpu/draw.cpp)
    // 3.0.20-beta.68: a painted picture's copy likewise
    if (aicopy::colourTimesAlpha(aiDrawn[0] || artDrawn, s.blend, s.srcBlend)) {
        c.alphaTest |= 1u << 23;
        static int told = 0;
        if (aiDrawn[0] && told < 5) {
            ++told;
            LOG_INFO("AI textures: an HD copy added with the source's factor one (its alpha unused) - its colour times "
                     "its alpha (Direct3D 11, destination factor %u)", unsigned(s.dstBlend));
        }
    }
    if (addedSprite) {  // 3.0.19-beta.5 (R-P75FMG, gpu/draw.cpp): what else the frame added as light takes
        checkAddedTexels(rec, d, stride);  // 3.0.20-beta.82 (R-9VCE45)
        static int told = 0;
        if (told < 3) {
            ++told;
            LOG_INFO("AI textures: a sprite frame added as light (Assumptio's glow of the body and the head) drawn "
                     "from the game's own picture, not its HD copy - Direct3D 11, blend %u/%u, effect %u, the shaders' "
                     "bits 0x%08x, into the glow %d; stage 0 colour %u (%u, %u), alpha %u (%u, %u)",
                     unsigned(s.srcBlend), unsigned(s.dstBlend), unsigned(d.effectId), unsigned(c.alphaTest),
                     toGlow ? 1 : 0, unsigned(s.stage[0].colorOp), unsigned(s.stage[0].colorArg1),  // .146
                     unsigned(s.stage[0].colorArg2), unsigned(s.stage[0].alphaOp), unsigned(s.stage[0].alphaArg1),
                     unsigned(s.stage[0].alphaArg2));
        }
    }
    if (toGlow) glowDrawn_ = true;
    const bool effectDraw = effect_exe::softEffect(adds, d.effect);  // 2.7.13: not a hit flash
    const bool soft = !water && !smoke && !lava && !ray && !warpDrawn && !s.ui && effects_.softParticles &&
                      d.vertexCount == 4 &&
                      s.blend && s.zEnable &&
                      !s.zWrite && effectDraw && s.srcBlend != d3d7::BLEND_ZERO &&
                      s.srcBlend != d3d7::BLEND_DESTCOLOR &&
                      ai::flatQuad(rec.vertexBytes().data() + d.vertexOffset, stride, d.vertexCount, d.indexCount) &&
                      depthViews();
    if (soft) {
        c.alphaTest |= 1u << 20;
        if (s.srcBlend == d3d7::BLEND_ONE) c.alphaTest |= 1u << 21;
        const camera::Projection p = camera::projectionFor(gameWidth_, gameHeight_);
        const float proj[6] = {p.f0, p.f1, p.cx, p.cy, p.nearZ, p.farZ};
        std::memcpy(c.projection, proj, sizeof proj);
    }
    // 1.14, the materials (as draw.cpp): a draw of the ground or a model (it writes depth, not a sprite, not leaves,
    // not an effect) - its texture's material made first (materials11.cpp), then read with it (t2).
    ID3D11ShaderResourceView* mat = nullptr;
    if (materialsWanted() && !handWanted() &&
        !s.ui && !water && !smoke && !lava && !ray && !soft && !adds && !twin && !d.twin &&
        (s.zWrite || seamPass_ || ownSoft_) && t[0] != &white_ &&
        !t[0]->leafy && c.uiMode == 0 &&
        !(d.vertexCount == 4 &&
          ai::flatQuad(rec.vertexBytes().data() + d.vertexOffset, stride, d.vertexCount, d.indexCount))) {
        Texture& own = textures_.find(d.texture[0])->second;
        if (ensureMaterial(own, srvs[0])) mat = own.matSrv;
        bindTarget();  // a material made just now bound its own
    }
    if (mat) materialConstants(d.fvf == d3d7::FVF_TL2, c);
    ID3D11ShaderResourceView* panes = nullptr;  // 3.0.29-beta.36: a town's house - its marked windows (t5)
    // 3.0.29-beta.8 (draw.cpp): the anime world - the picture as drawn anew by the card
    if (drawnWanted() && !s.ui && !water && !smoke && !lava && !ray && !soft && !adds && !twin && !d.twin &&
        !artDrawn && (s.zWrite || seamPass_ || ownSoft_) && t[0] != &white_ && t[0]->cells.empty() && c.uiMode == 0 &&
        !(d.vertexCount == 4 &&
          ai::flatQuad(rec.vertexBytes().data() + d.vertexOffset, stride, d.vertexCount, d.indexCount))) {
        Texture& own = textures_.find(d.texture[0])->second;
        if (handWanted() && !leavesOf(own)) {  // 3.0.29-beta.13: always from the game's own picture
            if (ensureHand(own, own.srv, d.fvf == d3d7::FVF_TL2)) {
                srvs[0] = own.drawnSrv;
                if (!leafPass_) {  // theirs: r6-r11 a crown's copy's turn
                    mat = own.linesSrv;  // t2
                    handConstants(d.fvf == d3d7::FVF_TL2, c);
                }
                sampled[0].mipFilter = d3d7::TFP_LINEAR;
            }
        } else if (ensureDrawn(own, srvs[0], d.fvf == d3d7::FVF_TL2)) {
            srvs[0] = own.drawnSrv;
            sampled[0].mipFilter = d3d7::TFP_LINEAR;
        }
        bindTarget();  // one made just now bound its own
    }
    if (mat && d.texture[0]) {  // its material or its drawing's lines: 1 its windows in t5, 2 known to have none lit
        const auto walls = textures_.find(d.texture[0]);
        if (walls != textures_.end() && walls->second.windows >= 0) {
            panes = windowsOf(walls->second);
            c.uiPixels[2] = windowsLit();
            c.uiPixels[3] = panes ? 1.0f : 2.0f;
        }
    }
    // 2.5.5 (draw.cpp 1.17): a sprite of the game's sprite cache (a character, a monster) facing the screen, blended
    // over - lit by the sun from its silhouette's sides
    if (!mat && effects_.spriteLight && effects_.spriteLightStrength > 0 && !s.ui && !water && !smoke && !lava &&
        !ray && !warpDrawn && !adds && !d.twin && c.uiMode == 0 && s.blend && d.vertexCount == 4 && t[0] != &white_ &&
        !t[0]->cells.empty() && !t[0]->leafy &&
        ai::flatQuad(rec.vertexBytes().data() + d.vertexOffset, stride, d.vertexCount, d.indexCount))
        spriteConstants(c, t[0]->width);
    // 3.0.16-beta.29 (draw.cpp): [effects] sharp_sprites - a player's, a monster's or an NPC's sprite as squares of
    // its pixels (shaders.cpp sharpTexel)
    if (!mat && effects_.sharpSprites && !s.ui && s.blend && c.uiMode == 0 && d.vertexCount == 4 &&
        t[0] != &white_ && !t[0]->cells.empty() && !t[0]->leafy &&
        ai::flatQuad(rec.vertexBytes().data() + d.vertexOffset, stride, d.vertexCount, d.indexCount)) {
        const uint8_t* q = rec.vertexBytes().data() + d.vertexOffset;
        float u0 = 0.0f, v0 = 0.0f;
        for (int k = 0; k < 4; ++k) {
            float uv[2];
            std::memcpy(uv, q + size_t(k) * stride + 24, sizeof uv);
            u0 += uv[0] * 0.25f;
            v0 += uv[1] * 0.25f;
        }
        const uint8_t from = spriteSourceAt(t[0]->cells, t[0]->width, t[0]->height, u0, v0);
        if (from == uint8_t(sprite_exe::Source::Player) || from == uint8_t(sprite_exe::Source::Monster) ||
            from == uint8_t(sprite_exe::Source::Npc))
            c.stage0[1] |= 1u << 29;
    }
    // 2.5.9 (draw.cpp 1.15): smooth hills - a draw of the ground (its own or a seam's strip) reads the corners'
    // normals (t3)
    const bool hilly = hillsWanted() && !ownPass_ && !s.ui && d.fvf == d3d7::FVF_TL2 && !water && !d.twin &&
                       (s.zWrite || seamPass_) && ensureHills();
    if (hilly) hillsConstants(c);
    if (modelPass_) {  // 3.0.20-beta.10: the game's still models on the card - the camera, the projection, the fog
        const camera::Projection p = camera::projectionFor(gameWidth_, gameHeight_);
        const float proj[6] = {p.f0, p.f1, p.cx, p.cy, p.nearZ, p.farZ};
        std::memcpy(c.projection, proj, sizeof proj);
        if (!leafPass_) {
            std::memcpy(c.reproject, viewToWorld_, sizeof c.reproject);
        } else {  // 3.0.20-beta.34: the card's leaves - their camera from modelFaces_ (holeF), r0-r5 their look
            const Constants& l = leafLook_;
            std::copy(l.twin, l.twin + 4, c.twin);
            std::copy(l.sourceRect, l.sourceRect + 4, c.sourceRect);
            std::copy(l.uiPixels, l.uiPixels + 3, c.uiPixels);
            std::copy(l.sourceClamp, l.sourceClamp + 4, c.sourceClamp);
            std::copy(l.reproject, l.reproject + 12, c.reproject);  // 3.0.20-beta.51: r6-r11 a crown's copy's turn
            c.stage1[1] |= l.stage1[1] & (1u << 27);
        }
        const uint32_t tint = modelFog_.specularRgb();
        const uint32_t matricesAt = leafPass_ ? modelMatricesKept_ : modelMatrices_;
        float bits, matrices, camera;
        std::memcpy(&bits, &tint, sizeof bits);
        std::memcpy(&matrices, &matricesAt, sizeof matrices);  // 3.0.20-beta.14: holeG, the moving ones' matrices
        std::memcpy(&camera, &modelCameraAt_, sizeof camera);
        const float fog[8] = {modelFog_.fogA(), modelFog_.fogB(), bits, 0.0f, matrices, 0.0f, 0.0f,
                              leafPass_ ? camera : 0.0f};  // holeZ 0
        std::memcpy(c.hole, fog, sizeof fog);
    }
    if (groundDraw_.count) groundConstants11(c);  // 3.0.29-beta.27
    if (seamPass_) {  // 2.5.9 (draw.cpp 1.9): a strip across a seam - its alpha from the noise over the world
        c.stage1[1] |= 1u << 31;
        const camera::Projection p = camera::projectionFor(gameWidth_, gameHeight_);
        const float proj[6] = {p.f0, p.f1, p.cx, p.cy, p.nearZ, p.farZ};
        std::memcpy(c.projection, proj, sizeof proj);
        std::memcpy(c.reproject, viewToWorld_, sizeof c.reproject);
    }
    // 3.0.5-beta.3: [debug] profile - back to this draw's own span after the passes it set off (the night, the colours
    // at the interface's first draw; the soft shadows, the grass at the world's first blended one)
    // 3.0.5-beta.14: the seams' strips on the card stay in their own span (the world's took them in beta.13)
    if (!seamPass_) pmark(effectName11(s.ui ? kTimeUi11 : kTimeWorld11));
    // 0.90: the draw call's state; the draw goes on the gathered call when it is the same and its vertices follow
    Issue is;
    is.c = c;
    const int aniso = s.ui ? 0 : anisotropy_;
    if ((light_ & light::kPointMips) && !s.ui)  // 2.5.20: super-light - one mip level a texel, not two blended
        for (StageSetup& st : sampled)
            if (st.mipFilter == d3d7::TFP_LINEAR) st.mipFilter = d3d7::TFP_POINT;
    is.samplers[0] = samplerState(sampled[0], aniso);
    is.samplers[1] = samplerState(sampled[1], aniso);
    const uint8_t srcBlend = tintHalo  ? uint8_t(d3d7::BLEND_SRCALPHA)  // 3.0.26-beta.19
                             : softAdd ? uint8_t(d3d7::BLEND_INVDESTCOLOR)  // 2.7.38
                                       : s.srcBlend;
    const uint8_t dstBlend = tintHalo ? uint8_t(d3d7::BLEND_INVSRCALPHA) : s.dstBlend;
    is.blend = blendState(s.blend, d3dmap::blendOf(srcBlend, d3d7::BLEND_ONE),
                          d3dmap::blendOf(dstBlend, d3d7::BLEND_ZERO),
                          D3D11_COLOR_WRITE_ENABLE_RED | D3D11_COLOR_WRITE_ENABLE_GREEN |
                              D3D11_COLOR_WRITE_ENABLE_BLUE);
    is.depth = depthState(s.zEnable, s.zWrite, d3dmap::compareOf(s.zFunc));
    // 2.6.3: a model a step of the game's 16-bit Z behind the ground (pipeline_key.hpp behindGround); the 16-bit
    // world's D16 has that step itself
    is.raster = rasterState(d3dmap::cullOf(s.cull), behindGround(s, d.fvf, groundDrawn_) &&
                                                        !((light_ & light::kWorld16) && world16Ok_));
    is.srvs[0] = srvs[0];
    is.srvs[1] = water && waterSkyReady_ && waterSky_.srv ? waterSky_.srv : srvs[1];  // 3.0.24-beta.129: its sky map
    is.srvs[2] = mat;
    is.srvs[3] = hilly ? hillsSrv_ : nullptr;  // 2.5.9
    is.srvs[4] = panes;  // 3.0.29-beta.36
    is.layout = layout_[d.fvf == d3d7::FVF_TL2 ? 1 : 0];
    is.vs = water ? waterVs_ : drawVs_;
    if (seamPass_ && seamDraw_.count) {  // 3.0.5-beta.13: the seams' pieces on the card, an instance each
        is.vs = seamVs_;
        is.layout = seamLayout_;
        is.seam = seamDraw_;
    }
    if (modelPass_ && modelDraw_.count) {  // 3.0.20-beta.10: the game's still models' faces, an instance each
        is.vs = leafPass_ && leafVs_ ? leafVs_ : modelVs_;  // 3.0.20-beta.34: their leaves' own
        is.layout = modelLayout_;
        is.model = modelDraw_;
    }
    if (groundDraw_.count) {  // 3.0.29-beta.27: the world past the map's edges - ground_vs reads its vertices
        is.vs = groundVs_;
        is.layout = nullptr;
        is.ground = groundDraw_;
    }
    // 2.5: a draw whose constants carry none of the world's extras takes the lean shader (as draw.cpp)
    const bool lean = !water && !smoke && !lava && !ray && !warpDrawn &&
                      (c.stage1[1] & (1u << 26 | 1u << 27 | 1u << 28 | 1u << 30 | 1u << 31)) == 0 &&
                      (c.stage0[1] & (1u << 26 | 1u << 28 | 1u << 31)) == 0 && (c.alphaTest & 1u << 20) == 0;
    is.ps = water    ? (toGlow ? waterGlowPs_ : waterPs_)
            : smoke  ? (toGlow ? smokeGlowPs_ : smokePs_)  // 2.5.2
            : lava   ? (toGlow ? lavaGlowPs_ : lavaPs_)
            : ray    ? (toGlow ? rayGlowPs_ : rayPs_)  // 2.5.3
            : warpDrawn ? (toGlow ? portalDrawGlowPs_ : portalDrawPs_)  // 2.7.54
            : toGlow ? (lean && drawGlowLeanPs_ ? drawGlowLeanPs_ : drawGlowPs_)
                     : lean && drawLeanPs_ ? drawLeanPs_ : drawPs_;
    if (!water && !smoke && !lava && !ray && !warpDrawn) {  // 2.5.16: the shader made for this state, once it is
        using shader_variants::Base;
        const Base base = toGlow ? (lean && drawGlowLeanPs_ ? Base::GlowLean : Base::Glow)
                                 : (lean && drawLeanPs_ ? Base::Lean : Base::Full);
        if (ID3D11PixelShader* own = variantOf(base, is.c)) is.ps = own;
    }
    is.primitive = d.primitive;
    is.firstIndex = d.firstIndex;
    is.indexCount = d.indexCount;
    batch::Draw shape{batch::kindOf(d.primitive, d.vertexCount, d.indexCount != 0), d.vertexOffset, d.vertexCount,
                      uint32_t(stride)};
    // By itself as before: merging off, a soft particle (its depth bound for it alone), quads without the pattern.
    if (!mergeDraws_ || soft || (shape.kind == batch::Kind::Quads && !quadIndices_) || is.seam.count ||
        is.model.count || is.ground.count)
        shape.kind = batch::Kind::Single;
    ++stats_.draws;
    if (batch_.joins(shape) && is.sameState(issue_)) {
        batch_.add(shape);
        return;
    }
    flushBatch();
    ID3D11RenderTargetView* rtvs[2] = {target_.rtv, glowActive_ ? glow_.rtv : nullptr};  // 1.0: and the glow
    const UINT rtvCount = glowActive_ ? 2 : 1;
    if (soft) {  // the depth read, not written, while it is tested
        ctx_->OMSetRenderTargets(rtvCount, rtvs, readOnlyDsv_);
        ctx_->PSSetShaderResources(3, 1, &depthSrv_);
    }
    issue_ = is;
    for (ID3D11ShaderResourceView* v : issue_.srvs)
        if (v) v->AddRef();  // held while gathered: an AI copy put away in the meantime stays alive for it
    batch_.start(shape);
    if (shape.kind == batch::Kind::Single) flushBatch();
    if (soft) {  // the depth written again by the next draws
        ID3D11ShaderResourceView* none = nullptr;
        ctx_->PSSetShaderResources(3, 1, &none);
        ctx_->OMSetRenderTargets(rtvCount, rtvs, dsv_);
    }
}

bool Renderer11::Issue::sameState(const Issue& o) const {
    return vs == o.vs && ps == o.ps && blend == o.blend && depth == o.depth && raster == o.raster &&
           samplers[0] == o.samplers[0] &&
           samplers[1] == o.samplers[1] && srvs[0] == o.srvs[0] && srvs[1] == o.srvs[1] && srvs[2] == o.srvs[2] &&
           srvs[3] == o.srvs[3] && srvs[4] == o.srvs[4] && layout == o.layout &&
           std::memcmp(&c, &o.c, sizeof c) == 0;
}

// 0.90: the gathered draws as one draw call - the quads through their index pattern, a list as it is, a draw by
// itself as the game made it. 0.88: only what differs from the last call's is called (bound_).
// 3.0.5-beta.2: under [debug] profile its time counted - Direct3D 11's calls for the game's draws
void Renderer11::flushBatch() {
    if (!profileOn_ || !batch_.open()) return flushGathered();
    LARGE_INTEGER a, b;
    QueryPerformanceCounter(&a);
    flushGathered();
    QueryPerformanceCounter(&b);
    if (inDraw_) flushInDraw_ += b.QuadPart - a.QuadPart;
    ProfileFrame& f = pframes_[pslot_];
    if (f.open) f.calls += profileMs(b.QuadPart - a.QuadPart);
}

void Renderer11::flushGathered() {
    if (!batch_.open()) return;
    const Issue& is = issue_;
    const batch::Kind kind = batch_.kind();
    setConstants(is.c);
    const D3D11_PRIMITIVE_TOPOLOGY topology = kind == batch::Kind::Single && is.primitive == d3d7::PT_TRIANGLESTRIP
                                                  ? D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP
                                                  : D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
    const bool all = !bound_.valid || !stateCache_;
    unsigned issued = 1, spared = 0;  // 0.89: counted for the log (the draw itself is one)
    const auto need = [&](bool differs) {
        ++(differs ? issued : spared);
        return differs;
    };
    if (is.ps && (is.ps == waterPs_ || is.ps == waterGlowPs_)) {
        // 0.99: the picture and the depth under the water (t2, t3) - 2.5.9: in the glow too (water_glow_ps read none
        // until now); the world mirrored (t5)
        ID3D11ShaderResourceView* under[2] = {scene_.srv, depthCopySrv_};
        ctx_->PSSetShaderResources(2, 2, under);
        ID3D11ShaderResourceView* mirrored = mirrorMade_ ? mirror_.srv : nullptr;
        ctx_->PSSetShaderResources(5, 1, &mirrored);
    } else {
        if (is.srvs[2]) ctx_->PSSetShaderResources(2, 1, &is.srvs[2]);  // 1.14: the material (t2), with each call
        if (is.srvs[3]) ctx_->PSSetShaderResources(3, 1, &is.srvs[3]);  // 2.5.9: the hills' normals (t3)
        if (is.srvs[4]) ctx_->PSSetShaderResources(5, 1, &is.srvs[4]);  // 3.0.29-beta.36: the wall's windows (t5)
    }
    if (need(all || is.vs != bound_.vs)) ctx_->VSSetShader(is.vs, nullptr, 0);  // 0.99: the water's, or the game's
    if (need(all || is.ps != bound_.ps)) ctx_->PSSetShader(is.ps, nullptr, 0);
    if (need(all || is.blend != bound_.blend)) ctx_->OMSetBlendState(is.blend, nullptr, 0xFFFFFFFF);
    if (need(all || is.depth != bound_.depth)) ctx_->OMSetDepthStencilState(is.depth, 0);
    if (need(all || is.raster != bound_.raster)) ctx_->RSSetState(is.raster);
    if (need(all || is.samplers[0] != bound_.samplers[0] || is.samplers[1] != bound_.samplers[1]))
        ctx_->PSSetSamplers(0, 2, is.samplers);
    if (need(all || is.srvs[0] != bound_.srvs[0] || is.srvs[1] != bound_.srvs[1]))
        ctx_->PSSetShaderResources(0, 2, is.srvs);
    if (need(all || is.layout != bound_.layout)) ctx_->IASetInputLayout(is.layout);
    if (need(all || unsigned(topology) != bound_.topology)) ctx_->IASetPrimitiveTopology(topology);
    // The record's vertices lie one draw after another: the buffer stays bound at the phase of the call's first
    // vertex within its stride, the call starting at its vertex number - bound again only when the stride or the
    // phase changes (a draw of the other vertex kind in between).
    UINT strideBytes = batch_.stride(), phase = batch_.firstByte() % strideBytes,
         first = batch_.firstByte() / strideBytes;
    ID3D11Buffer* vertices = vertices_;
    if (is.seam.count) {  // 3.0.5-beta.13: the seams' pieces on the card - their instances, their slots for seam_vs
        vertices = seamInstances_;
        strideBytes = 16;
        phase = 0;
        ID3D11ShaderResourceView* slots[2] = {seamSlots_[is.seam.size].vertexSrv, seamSlots_[is.seam.size].indexSrv};
        ctx_->VSSetShaderResources(6, 2, slots);
    }
    if (is.model.count) {  // 3.0.20-beta.10: the game's still models' faces - their numbers, the faces for model_vs
        vertices = modelInstances_;
        strideBytes = 4;
        phase = 0;
        ctx_->VSSetShaderResources(6, 1, &modelFacesSrv_);
    }
    if (is.ground.count)  // 3.0.29-beta.27: its own vertices or the models'
        ctx_->VSSetShaderResources(6, 1, is.ground.models ? &own_.models.srv : &own_.ground.srv);
    if (need(all || vertices != bound_.vertexBuffer || strideBytes != bound_.stride || phase != bound_.phase))
        ctx_->IASetVertexBuffers(0, 1, &vertices, &strideBytes, &phase);
    ID3D11Buffer* indices = kind == batch::Kind::Quads ? quadIndices_
                            : kind == batch::Kind::Single && is.indexCount ? indices_
                                                                           : nullptr;
    if (is.seam.count) {
        ctx_->DrawInstanced(is.seam.corners, is.seam.count, 0, is.seam.first);
    } else if (is.model.count) {
        ctx_->DrawInstanced(3, is.model.count, 0, is.model.first);
    } else if (is.ground.count) {
        if (need(all || ownIndices_ != bound_.indexBuffer))
            ctx_->IASetIndexBuffer(ownIndices_, DXGI_FORMAT_R32_UINT, 0);
        bound_.indexBuffer = ownIndices_;
        ctx_->DrawIndexed(is.ground.count, is.ground.first, 0);
    } else if (indices) {
        if (need(all || indices != bound_.indexBuffer)) ctx_->IASetIndexBuffer(indices, DXGI_FORMAT_R16_UINT, 0);
        bound_.indexBuffer = indices;
        if (kind == batch::Kind::Quads)
            ctx_->DrawIndexed(batch_.vertices() / 4 * 6, 0, INT(first));
        else
            ctx_->DrawIndexed(is.indexCount, is.firstIndex, INT(first));
    } else {
        if (all) bound_.indexBuffer = nullptr;
        ctx_->Draw(batch_.vertices(), first);
    }
    ++stats_.batches;
    stats_.calls += issued;
    stats_.spared += spared;
    bound_.valid = true;
    bound_.vs = is.vs;
    bound_.ps = is.ps;
    bound_.blend = is.blend;
    bound_.depth = is.depth;
    bound_.raster = is.raster;
    bound_.samplers[0] = is.samplers[0];
    bound_.samplers[1] = is.samplers[1];
    bound_.srvs[0] = is.srvs[0];
    bound_.srvs[1] = is.srvs[1];
    bound_.layout = is.layout;
    bound_.topology = unsigned(topology);
    bound_.vertexBuffer = vertices;
    bound_.stride = strideBytes;
    bound_.phase = phase;
    for (ID3D11ShaderResourceView* v : issue_.srvs)
        if (v) v->Release();  // bound now: Direct3D holds them
    batch_.close();
}

// 0.99: before the frame's first water - its picture and depth so far copied (once a frame); false: no water anew.
bool Renderer11::copyForWater() {
    if (waterCopied_) return waterReady_;
    waterCopied_ = true;
    waterReady_ = false;
    if (!depth_ || !target_.texture) return false;
    flushBatch();  // the draws before the water go into the copies
    // 2.5.9: not the draws before them; 3.0.24-beta.42: the copies and the water's own draws after them (as Direct3D 12's)
    effectBegin(kTimeWater11);
    waterTiming_ = true;
    D3D11_TEXTURE2D_DESC dd{};
    depth_->GetDesc(&dd);
    const bool sixteen = dd.Format == DXGI_FORMAT_R16_TYPELESS;  // 2.5.21: the 16-bit world's depth copied as it is
    D3D11_TEXTURE2D_DESC cd{};
    if (depthCopy_) depthCopy_->GetDesc(&cd);
    if (!depthCopy_ || cd.Width != dd.Width || cd.Height != dd.Height || cd.Format != dd.Format) {
        drop(depthCopySrv_);
        drop(depthCopyDsv_);
        drop(depthCopy_);
        if (!makeDepth(int(dd.Width), int(dd.Height), depthCopy_, depthCopyDsv_, sixteen)) {
            endWaterTiming();
            return false;
        }
        D3D11_SHADER_RESOURCE_VIEW_DESC v{};
        v.Format = sixteen ? DXGI_FORMAT_R16_UNORM : DXGI_FORMAT_R32_FLOAT;
        v.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        v.Texture2D.MipLevels = 1;
        if (FAILED(device_->CreateShaderResourceView(depthCopy_, &v, &depthCopySrv_))) {
            depthCopySrv_ = nullptr;
            endWaterTiming();
            return false;
        }
    }
    ID3D11ShaderResourceView* none[2] = {nullptr, nullptr};
    ctx_->PSSetShaderResources(2, 2, none);  // neither copy bound while it is written
    if (!copyScene()) {
        endWaterTiming();
        return false;
    }
    ctx_->CopyResource(depthCopy_, depth_);
    waterReady_ = true;
    waterSkyReady_ = drawWaterSky();  // 3.0.24-beta.129
    return true;
}

// 3.0.24-beta.129 (Direct3D 12's drawWaterSky): the sky the water reflects, once a frame into kSkyMapW x kSkyMapH -
// in the 3D view under the open sky; false: none (each water pixel works its sky out as before)
bool Renderer11::drawWaterSky() {
    if (!camera::wideView() || !outdoors_ || !waterSkyPs_ || waterSkyFailed_) return false;
    constexpr int kW = water::kSkyMapW, kH = water::kSkyMapH;
    if (!waterSky_.texture && !makeTarget(waterSky_, kW, kH, DXGI_FORMAT_R8G8B8A8_UNORM)) {
        waterSkyFailed_ = true;
        LOG_ERROR("water (Direct3D 11): no memory for the sky map - each water pixel works its sky out as before");
        return false;
    }
    Constants c{};
    const float night = float(std::clamp(effects_.nightNow, 0, 100)) / 100.0f;
    const view3d::Sky sky = view3d::skyOf(night, !outdoors_, overcastNow(), weather::gloomy(map_));
    std::copy(sky.horizon, sky.horizon + 3, c.fogColor);
    c.fogColor[3] = 2.0f;
    c.hole[0] = night;
    c.hole[1] = 1.0f + float(waterSkyParts());
    float toSun[3] = {0.0f, 0.0f, 0.0f};
    if (skySun(toSun)) std::copy(toSun, toSun + 3, c.hole + 4);
    c.sharpen = waterTime();
    c.targetSize[0] = float(kW);
    c.targetSize[1] = float(kH);
    maskPass(waterSkyPs_, waterSky_, c, scene_.srv, nullptr);
    targetBound_ = false;  // the next draw binds the target, the viewport and the game's shaders again
    return true;
}

void Renderer11::endWaterTiming() {  // 3.0.24-beta.42
    if (!waterTiming_) return;
    waterTiming_ = false;
    flushBatch();  // the water's draws batched so far go before the timestamp
    effectEnd(waterMore_ ? kTimeWaterMore11 : kTimeWater11);  // 3.0.24-beta.53
}

// 2.5.9 (draw.cpp waterLife): water_ps's bits - 2 a swamp's bubbles (1 the fish and 4 the surf's swash gone in 2.7.2);
// the water's own parts, each a box of its own since 2.4: 8 the foam along the shore, 16 the sun's glints, 32 the
// light on the bed
float Renderer11::waterLife() const {
    // 3.0.25-beta.5 (the seasons page's 12, 14): bits 7-10 the lakes' and rivers' ice, 11-14 the sea's winter
    const int ice = int(std::lround(iceNow() * 15.0f)), sea = int(std::lround(winterSeaNow() * 15.0f));
    return float((effects_.swamp && place_.swamp ? 2 : 0) + (effects_.waterFoam ? 8 : 0) +
                 (effects_.waterGlints ? 16 : 0) + (effects_.caustics ? 32 : 0) +
                 (effects_.lean ? 64 : 0) +  // 3.0.24-beta.43: a weak card's reflections in fewer steps
                 (ice << 7) + (sea << 11) +
                 (effects_.anime && effects_.animeWater ? 1 << 15 : 0) + (outdoors_ ? 1 << 16 : 0));  // .29-beta.10
}

// 3.0.25-beta.5 (the owner 9.12 «делай все, все нравится» - the seasons page, items 5, 12-19): as Direct3D 12's
// (weather.cpp)
int Renderer11::monthShown() const { return seasons::monthFor(effects_.season, trees::monthNow()); }

weather::Now Renderer11::weatherNow() const {
    if (!effects_.weather || effects_.weatherAmount <= 0 || !weatherPs_) return weather::Now{weather::Kind::None};
    const bool lies = effects_.seasons && outdoors_ && year_.snow > 0.0f;
    const climate::Winter land = climate::of(map_);  // 3.0.25-beta.15: the light snow between the snowfalls
    const float flurry =
        effects_.seasons && effects_.seasonFlurries ? weather::flurryFor(land, wallSeconds()) : 0.0f;
    return weather::now(weather_, effects_.seasons && effects_.seasonSnowfall,
                        effects_.seasons && effects_.seasonBlizzard, lies, land == climate::Winter::Heavy,
                        wallSeconds(), flurry);
}

void Renderer11::takeWeather() {
    weatherChosen_ = weather::chosen(effects_.weatherKind, map_);
    weather_ =
        weather::drawnKind(effects_.weatherKind, map_, monthShown(), effects_.seasons && effects_.seasonSnowfall);
    if (effects_.weather && effects_.seasons && effects_.seasonSnowfall && outdoors_ && year_.snow > 0.0f &&
        weather_ == weather::Kind::None) {  // the testers' clock: when the schedule's snow comes here next
        const double wait = weather::untilSnowfall(wallSeconds());
        if (wait <= 0.0)
            LOG_INFO("weather: the winter's snowfall over %s now (Direct3D 11)", map_.c_str());
        else
            LOG_INFO("weather: the winter's next snowfall over %s in %d min (Direct3D 11)", map_.c_str(),
                     int(wait / 60.0 + 0.5));
    }
    if (effects_.weather && effects_.seasons && effects_.seasonFlurries && outdoors_ && year_.snow > 0.0f &&
        weather_ == weather::Kind::None)  // 3.0.25-beta.15
        LOG_INFO("weather: a light snow over %s between the snowfalls%s (Direct3D 11)", map_.c_str(),
                 climate::of(map_) == climate::Winter::Light ? " - now and then (a light winter)"
                 : weather::flurryFor(climate::of(map_), 0.0) > 0.0f ? " - all the time"
                                                                      : " - none here");
}

seasons::Look Renderer11::yearShown() const {
    if (!effects_.seasons || !effects_.seasonSnowfall || !effects_.seasonDrifts || !outdoors_) return year_;
    return seasons::withFallen(year_, seasons::fallenAt(wallSeconds()));
}

bool Renderer11::coolWanted() const {
    return effects_.seasons && effects_.seasonCool && outdoors_ && year_.snow > 0.0f;
}

float Renderer11::winterLight() const {  // 3.0.25-beta.15: as Direct3D 12's (weather.cpp); .16 its room
    if (!effects_.seasons || !effects_.seasonLight || !outdoors_) return 0.0f;
    const region_look::Look look = region_look::of(map_, effects_.regionLooks ? effects_.regionLooksStrength : 0);
    return seasons::winterLightOf(year_.snow, seasons::winterRoomOf(look.tint));
}

float Renderer11::winterSky() const {
    return effects_.seasons && effects_.seasonSky && outdoors_ ? std::clamp(year_.snow / 0.5f, 0.0f, 1.0f) : 0.0f;
}

// a sixth of the map's outline under its water at least: a sea; 3.0.25-beta.10 (Izlude's sea iced over as a lake): the
// outline inside the frame of flat ground many maps' files ring them with (core ground_heights::seaRimUnderWater)
bool Renderer11::seaWater() const {
    if (seaOf_ != map_) {
        const ground_heights::Ground* g = mapWorld_.ground();
        const rsw::World* w = mapWorld_.world();
        if (!g || !w) return false;  // not read yet: no ice, no sea till it is
        const float rim = w->waterKnown ? ground_heights::seaRimUnderWater(*g, w->waterLevel) : 0.0f;
        seaKept_ = rim >= 1.0f / 6.0f;
        seaOf_ = map_;
        LOG_INFO("water: %s's a %s (%.2f of its outline under the water, Direct3D 11)", map_.c_str(),
                 seaKept_ ? "sea" : "lake or river (no sea)", double(rim));
    }
    return seaKept_;
}

// 3.0.29-beta.34: the ridge under the water round the map (core ground_heights::seaRidge), once a map when it is read
const SeaRidge& Renderer11::seaRidgeNow() const {
    const ground_heights::Ground* g = mapWorld_.ground();
    const rsw::World* w = mapWorld_.world();
    if (seaRidgeOf_ != map_ && g && w) {
        seaRidgeOf_ = map_;
        const int cells = w->waterKnown ? ground_heights::seaRidge(*g, w->waterLevel) : 0;
        seaRidgeKept_ = SeaRidge{{float(g->width) * g->zoom * 0.5f, float(g->height) * g->zoom * 0.5f},
                             float(cells) * g->zoom};
        if (cells) LOG_INFO("water: %s's sea has a ridge under it round the map, %d cells wide - seen as its bed",
                            map_.c_str(), cells);
    }
    static const SeaRidge kNone;
    return seaRidgeOf_ == map_ ? seaRidgeKept_ : kNone;
}

float Renderer11::iceNow() const {
    if (!effects_.seasons || !effects_.seasonIce || !outdoors_) return 0.0f;
    const float ice = climate::iceIn(climate::of(map_), year_.snow);
    return ice > 0.0f && mapWorld_.ground() && !seaWater() ? ice : 0.0f;
}

float Renderer11::winterSeaNow() const {
    if (!effects_.seasons || !effects_.seasonSea || !outdoors_ || year_.snow <= 0.0f) return 0.0f;
    return seaWater() ? std::clamp(year_.snow / 0.5f, 0.0f, 1.0f) : 0.0f;
}

float Renderer11::waterTime() {
    LARGE_INTEGER now, freq;
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&freq);
    if (!waterClock_.QuadPart) waterClock_ = now;
    return float(double(now.QuadPart - waterClock_.QuadPart) / double(freq.QuadPart));
}

void Renderer11::setCamera(bool valid, const float view[12], float targetZ) {
    float v4[16], inv[16];
    camera::affine4(view, v4);
    cameraValid_ = valid && camera::inverse4(v4, inv);
    cameraTargetZ_ = cameraValid_ ? targetZ : 0.0f;  // 2.5: the low fog's and the land's height
    if (cameraValid_)
        for (int r = 0; r < 4; ++r)
            for (int c = 0; c < 3; ++c) viewToWorld_[3 * r + c] = inv[4 * r + c];
}

bool Renderer11::depthViews() {
    if (!depth_) return false;
    D3D11_TEXTURE2D_DESC desc{};
    depth_->GetDesc(&desc);
    const bool sixteen = desc.Format == DXGI_FORMAT_R16_TYPELESS;  // 2.5.20: super-light's world
    if (depthSrvOf_ != depth_) {
        drop(depthSrv_);
        D3D11_SHADER_RESOURCE_VIEW_DESC v{};
        v.Format = sixteen ? DXGI_FORMAT_R16_UNORM : DXGI_FORMAT_R32_FLOAT;
        v.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        v.Texture2D.MipLevels = 1;
        depthSrvOf_ = depth_;
        if (FAILED(device_->CreateShaderResourceView(depth_, &v, &depthSrv_))) depthSrv_ = nullptr;
    }
    if (readOnlyDsvOf_ != depth_) {
        drop(readOnlyDsv_);
        D3D11_DEPTH_STENCIL_VIEW_DESC v{};
        v.Format = sixteen ? DXGI_FORMAT_D16_UNORM : DXGI_FORMAT_D32_FLOAT;
        v.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
        v.Flags = D3D11_DSV_READ_ONLY_DEPTH;
        readOnlyDsvOf_ = depth_;
        if (FAILED(device_->CreateDepthStencilView(depth_, &v, &readOnlyDsv_))) readOnlyDsv_ = nullptr;
    }
    return depthSrv_ && readOnlyDsv_;
}

bool Renderer11::ensureWorld() {
    // 2.5.20: super-light's 16-bit world has a set of its own at any scale
    const bool sixteen = (light_ & light::kWorld16) && world16Ok_;
    if (inWorld_ || lost_ || !scaled_ || !target_.texture || (worldScale_ > 0.995 && !sixteen)) return false;
    const double k = scale_ * worldScale_;
    const int w = std::max(16, int(std::lround(gameWidth_ * k))), h = std::max(16, int(std::lround(gameHeight_ * k)));
    if (w > target_.width || h > target_.height || (!sixteen && (w == target_.width || h == target_.height)))
        return false;
    world_.scale = k;
    if (world_.target.texture && world_.target.width == w && world_.target.height == h && world_.sixteen == sixteen)
        return true;
    dropWorld();
    if (!makeTarget(world_.target, w, h, sixteen ? DXGI_FORMAT_B5G6R5_UNORM : DXGI_FORMAT_B8G8R8A8_UNORM) ||
        !makeDepth(w, h, world_.depth, world_.dsv, sixteen)) {
        dropWorld();
        worldScale_ = 1.0;  // no memory for it: the world drawn whole from now on
        if (sixteen) world16Ok_ = false;
        return false;
    }
    world_.sixteen = sixteen;
    LOG_INFO("Direct3D 11: the world drawn at %dx%d (%.0f %% of the picture's %dx%d)%s and made larger, the interface "
             "at the picture's pixels ([quality] world_scale)", w, h, worldScale_ * 100.0, target_.width,
             target_.height, sixteen ? ", 16-bit (super-light)" : "");
    return true;
}

void Renderer11::swapWorld() {
    std::swap(target_, world_.target);
    std::swap(depth_, world_.depth);
    std::swap(dsv_, world_.dsv);
    std::swap(depthSrv_, world_.depthSrv);  // each set keeps its own views (depthViews makes them once)
    std::swap(depthSrvOf_, world_.depthSrvOf);
    std::swap(readOnlyDsv_, world_.readOnlyDsv);
    std::swap(readOnlyDsvOf_, world_.readOnlyDsvOf);
    std::swap(scale_, world_.scale);
    inWorld_ = !inWorld_;
    targetBound_ = false;
}

void Renderer11::enterWorld() {
    if (!ensureWorld()) return;
    flushBatch();
    swapWorld();
}

void Renderer11::exitWorld() {
    if (!inWorld_) return;
    flushBatch();
    glowActive_ = glowDrawn_ = false;  // a glow begun and never drawn into (one drawn was added before this)
    swapWorld();
    const Target& world = world_.target;
    const float all[4] = {0.0f, 0.0f, float(world.width), float(world.height)};
    if (gradeLater_) {  // 3.0.5-beta.4: its colours put off to here - on the way, in the same pass (world_grade_ps)
        gradeLater_ = false;
        const float grade[7] = {float(std::clamp(effects_.gradeSaturation, 0, 200)) / 100.0f,
                                float(std::clamp(effects_.gradeContrast, 50, 150)) / 100.0f,
                                float(std::clamp(effects_.gradeBrightness, 50, 150)) / 100.0f,
                                float(std::clamp(effects_.gradeWarmth, 0, 100) - 50) / 50.0f,
                                float(std::clamp(effects_.gradeVignette, 0, 100)) / 100.0f,
                                float(target_.width), float(target_.height)};
        blit(world.srv, world.width, world.height, all, target_.rtv, Rect{0, 0, target_.width, target_.height},
             target_.width, target_.height, -1.0f, worldGradePs_, grade);
    } else {
        blit(world.srv, world.width, world.height, all, target_.rtv, Rect{0, 0, target_.width, target_.height},
             target_.width, target_.height, worldSharpen_);
    }
    ctx_->OMSetRenderTargets(0, nullptr, nullptr);
    ctx_->ClearDepthStencilView(dsv_, D3D11_CLEAR_DEPTH, 1.0f, 0);  // the interface's own (its draws mostly keep none)
}

void Renderer11::dropWorld() {
    if (inWorld_) swapWorld();
    dropTarget(world_.target);
    drop(world_.depthSrv);
    drop(world_.readOnlyDsv);
    drop(world_.dsv);
    drop(world_.depth);
    world_.depthSrvOf = world_.readOnlyDsvOf = nullptr;
}

void Renderer11::execute(const FrameRecord& record) {
    casterDraws_.clear();  // 3.0.20-beta.37: never a draw of an older record's (each worked out at the frame's end)
    casterRec_ = nullptr;
    if (lost_ || !target_.texture || record.empty()) return;
    easeYear();  // 3.0.22-beta.24: the year changing in sight
    LARGE_INTEGER started;  // 0.89: the processor's time in drawing, for the log
    QueryPerformanceCounter(&started);
    profileOpen();  // 3.0.5-beta.2
    timeBegin();
    if (!frameOpen_) {  // 2.5.16: the frame's clear and its world on the world's picture (world_scale)
        frameOpen_ = true;
        if (lightWanted_ != light_) {  // 2.5.20: the light modes' flags, between frames (no world set is in use)
            if ((lightWanted_ ^ light_) & light::kWorld16) dropWorld();
            light_ = lightWanted_;
        }
        enterWorld();
    }
    {
        PartTime t(profileOn_ && pframes_[pslot_].open, pframes_[pslot_].geometry, qpcPerMs_);  // 3.0.5-beta.2
        geometry_ = uploadGeometry(record);
    }
    {  // 3.0.20-beta.20: the whole textures' work kept from earlier uploads - a picture's share, more while many wait
        PartTime t(profileOn_ && pframes_[pslot_].open, pframes_[pslot_].textures, qpcPerMs_);
        workLater11(laterLooks_.size() > 128 || laterLooks_.bytes() > (32u << 20) ? 4.0 : 1.5);
    }
    targetBound_ = false;
    const bool kindTimed = stats_.frames % kKindEvery == 0;  // 3.0.20-beta.39: this picture's draws by kind
    if (kindTimed) ++stats_.kindFrames;
    for (const Command& c : record.commands()) {
        if (c.type != Cmd::Draw) flushBatch();  // 0.90: the game's draws before it go first
        switch (c.type) {
            case Cmd::Clear:
                pmark("clears");
                clear(record.clears()[c.index]);
                break;
            case Cmd::Viewport:
                gameViewport_ = record.viewports()[c.index];
                if (targetBound_) applyViewport();
                break;
            case Cmd::Upload: {
                pmark("the game's textures written");
                PartTime t(profileOn_ && pframes_[pslot_].open, pframes_[pslot_].textures, qpcPerMs_);
                upload(record, record.uploads()[c.index]);
                break;
            }
            case Cmd::WriteTarget:
                pmark("the game's pixels written");
                writeTarget(record, record.writes()[c.index]);
                break;
            case Cmd::Draw:
                if (profileOn_) {
                    profiledDraw(record, record.draws()[c.index]);
                } else if (kindTimed) {  // 3.0.20-beta.39: by its kind (Direct3D 12's)
                    const DrawCmd& d = record.draws()[c.index];
                    const DrawSetup& s = record.states()[d.state];
                    const int kind = s.ui ? 0 : d.effect ? 4 : !s.blend ? (d.fvf == d3d7::FVF_TL2 ? 1 : 2)
                                                                        : d.vertexCount == 4 ? 3 : 5;
                    LARGE_INTEGER from, to;
                    QueryPerformanceCounter(&from);
                    draw(record, d);
                    QueryPerformanceCounter(&to);
                    stats_.kindTicks[kind] += to.QuadPart - from.QuadPart;
                    ++stats_.kindDraws[kind];
                } else {
                    draw(record, record.draws()[c.index]);
                }
                break;
        }
    }
    flushCasters11();  // 3.0.20-beta.37: the casters noted, worked out on the frame's threads
    casterDraws_.clear();
    casterRec_ = nullptr;
    flushBatch();
    geometry_ = false;
    pmark("(the game's own work in between)");  // 3.0.5-beta.2: until the driver's next work of the frame
    timeEnd();
    LARGE_INTEGER ended;
    QueryPerformanceCounter(&ended);
    stats_.ticks += ended.QuadPart - started.QuadPart;
    recentCpuTicks_ += ended.QuadPart - started.QuadPart;  // 3.0.24-beta.36
}

bool Renderer11::readTarget(std::vector<uint32_t>& argb) {
    if (lost_ || !target_.texture || !staging_) return false;
    exitWorld();  // 2.5.16: the game reads the whole picture (the rest of the frame drawn on it)
    ID3D11Texture2D* source = target_.texture;
    if (target_.width != gameWidth_ || target_.height != gameHeight_) {
        // The client reads its own size: the target shrunk into the helper first (stage 3 spec §5).
        const float all[4] = {0.0f, 0.0f, float(target_.width), float(target_.height)};
        blit(target_.srv, target_.width, target_.height, all, game_.rtv, Rect{0, 0, gameWidth_, gameHeight_},
             gameWidth_, gameHeight_, -1.0f);
        ctx_->OMSetRenderTargets(0, nullptr, nullptr);
        source = game_.texture;
    }
    ctx_->CopyResource(staging_, source);
    D3D11_MAPPED_SUBRESOURCE m{};
    const HRESULT hr = ctx_->Map(staging_, 0, D3D11_MAP_READ, 0, &m);
    if (FAILED(hr)) {
        failed("reading the frame back", hr);
        return false;
    }
    argb.resize(size_t(gameWidth_) * size_t(gameHeight_));
    for (int y = 0; y < gameHeight_; ++y)
        std::memcpy(argb.data() + size_t(y) * size_t(gameWidth_),
                    static_cast<const uint8_t*>(m.pData) + size_t(y) * m.RowPitch, size_t(gameWidth_) * 4);
    ctx_->Unmap(staging_, 0);
    return true;
}

void Renderer11::releaseSwapChain() {
    drop(backRtv_);
    drop(swap_);
    swapWindow_ = nullptr;
    swapWidth_ = swapHeight_ = 0;
}

bool Renderer11::ensureSwapChain(HWND window, UINT width, UINT height, bool wantTearing) {
    if (swap_ && window == swapWindow_ && width == swapWidth_ && height == swapHeight_) return true;
    if (!swap_ && width == failedWidth_ && height == failedHeight_ && !swapRetry_.mayTry(GetTickCount64()))
        return false;
    targetBound_ = false;
    ctx_->OMSetRenderTargets(0, nullptr, nullptr);
    drop(backRtv_);
    HRESULT hr = S_OK;
    if (swap_ && window == swapWindow_) {  // the window changed size
        hr = swap_->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, swapFlags_);
        if (FAILED(hr)) {
            failed("swap chain resize", hr);
            releaseSwapChain();
        }
    } else {
        releaseSwapChain();
        ctx_->Flush();
        // Windows 10: the flip model, tearing where it is allowed; 8: the flip model; 7: the old copy model.
        IDXGIFactory2* f2 = nullptr;
        IDXGIFactory5* f5 = nullptr;
        BOOL allow = FALSE;
        if (wantTearing &&
            SUCCEEDED(factory_->QueryInterface(__uuidof(IDXGIFactory5), reinterpret_cast<void**>(&f5))) &&
            FAILED(f5->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &allow, sizeof allow)))
            allow = FALSE;
        drop(f5);
        hr = E_FAIL;
        const char* model = "copy";
        // 3.0.28-beta.14 (the owner's Windows Server over a remote desktop): the card in software keeps to the copy
        // model - in the flip one its pictures wait for a desktop nobody looks at, and with all of them given away
        // the next texture's upload waited for good (the game hung, twice 28.12)
        if (!software_ &&
            SUCCEEDED(factory_->QueryInterface(__uuidof(IDXGIFactory2), reinterpret_cast<void**>(&f2)))) {
            for (const DXGI_SWAP_EFFECT effect : {DXGI_SWAP_EFFECT_FLIP_DISCARD, DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL}) {
                DXGI_SWAP_CHAIN_DESC1 d{};
                d.Width = width;
                d.Height = height;
                d.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
                d.SampleDesc.Count = 1;
                d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
                // 2.5.14: three - with two, the next frame's buffer is the one on screen until the display takes the
                // new one, and a card slower than the display waited for it each frame: 20 ms of work became 33
                // (R-A327CX, an HD 6570 at 24-31 fps, its "GPU" time the frame's to the tenth of a millisecond)
                d.BufferCount = 3;
                d.SwapEffect = effect;
                d.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
                d.Flags = effect == DXGI_SWAP_EFFECT_FLIP_DISCARD && allow ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0;
                IDXGISwapChain1* sc1 = nullptr;
                hr = f2->CreateSwapChainForHwnd(device_, window, &d, nullptr, nullptr, &sc1);
                if (SUCCEEDED(hr)) {
                    swap_ = sc1;
                    swapFlags_ = d.Flags;
                    tearing_ = d.Flags != 0;
                    model = effect == DXGI_SWAP_EFFECT_FLIP_DISCARD ? "flip" : "flip (sequential)";
                    break;
                }
            }
            drop(f2);
        }
        if (!swap_) {
            DXGI_SWAP_CHAIN_DESC d{};
            d.BufferDesc.Width = width;
            d.BufferDesc.Height = height;
            d.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
            d.SampleDesc.Count = 1;
            d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
            d.BufferCount = 1;
            d.OutputWindow = window;
            d.Windowed = TRUE;
            d.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
            hr = factory_->CreateSwapChain(device_, &d, &swap_);
            swapFlags_ = 0;
            tearing_ = false;
        }
        if (FAILED(hr) || !swap_) {
            failed("swap chain creation", hr);
            drop(swap_);
        } else {
            factory_->MakeWindowAssociation(window, DXGI_MWA_NO_ALT_ENTER);
            swapWindow_ = window;
            LOG_INFO("swap chain %ux%u (Direct3D 11, %s model%s)", width, height, model,
                     tearing_ ? ", tearing allowed" : "");
        }
    }
    ID3D11Texture2D* back = nullptr;
    if (swap_) hr = swap_->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&back));
    if (swap_ && SUCCEEDED(hr)) hr = device_->CreateRenderTargetView(back, nullptr, &backRtv_);
    drop(back);
    if (!swap_ || FAILED(hr)) {
        if (swap_) failed("the swap chain's picture", hr);
        releaseSwapChain();
        failedWidth_ = width;
        failedHeight_ = height;
        swapRetry_.failed(GetTickCount64());
        return false;
    }
    swapWidth_ = width;
    swapHeight_ = height;
    failedWidth_ = failedHeight_ = 0;
    swapRetry_.succeeded();
    return true;
}

// 3.0.28-beta.15: the frame into the window's picture as it is; false: not of one kind (then drawn into it)
bool Renderer11::copyShown() {
    ID3D11Resource* back = nullptr;
    ID3D11Texture2D* into = nullptr;
    if (backRtv_) backRtv_->GetResource(&back);
    if (back) back->QueryInterface(__uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&into));
    drop(back);
    if (!into) return false;
    D3D11_TEXTURE2D_DESC a{}, b{};
    into->GetDesc(&a);
    target_.texture->GetDesc(&b);
    const bool same = a.Width == b.Width && a.Height == b.Height && a.Format == b.Format &&
                      a.SampleDesc.Count == b.SampleDesc.Count && a.MipLevels == b.MipLevels;
    if (same) ctx_->CopyResource(into, target_.texture);
    drop(into);
    return same;
}

void Renderer11::present(HWND window, int outputWidth, int outputHeight, const Rect& source,
                         const PresentOptions& options) {
    LARGE_INTEGER started;  // 0.89: the processor's time in drawing (not the waits for the frame's turn)
    QueryPerformanceCounter(&started);
    if (lost_) {  // no Present waits for vblank: keep the game's loop from spinning
        Sleep(15);
        return;
    }
    if (ai_) ai_->work();  // 0.47: the AI textures' pictures read meanwhile go in
    collectVariants();     // 2.5.16: the draw shaders made meanwhile
    mapWorld_.setEaves(garlandsWanted() || iciclesWanted());  // 3.0.25-beta.6: a town's garlands (.13 icicles)
    mapWorld_.setDriftPosts(driftPostsWanted());  // 3.0.25-beta.35: the posts' feet for the drifts' heaps
    mapWorld_.setSnowHold(snowHoldWanted());      // 3.0.27-beta.51
    ownWorldFrame();       // 2.5.1: the map's file read meanwhile (poll); 3.0.29-beta.27: the maps round it
    trodden_.poll(troddenWanted(), mapWorld_);  // 3.0.25-beta.3: the map's trodden paths asked, taken
    if (!target_.texture || !window || source.empty()) return;
    // 3.0.28-beta.15 (the owner's machine with no card: 7 ms of a frame's 30 for the sharp picture into the window):
    // the software card gives its picture as it is, Windows stretches it
    const bool asItIs = software_ && source.left == 0 && source.top == 0 && source.width() == gameWidth_ &&
                        source.height() == gameHeight_ &&
                        fillsWindow(gameWidth_, gameHeight_, outputWidth, outputHeight);
    if (asItIs) outputWidth = int(target_.width), outputHeight = int(target_.height);
    if (!ensureSwapChain(window, UINT(std::max(1, outputWidth)), UINT(std::max(1, outputHeight)),
                         options.allowTearing)) {
        Sleep(15);
        return;
    }
    profileOpen();  // 3.0.5-beta.2: a frame without a record of the game's opens here
    timeBegin();
    effectEnd(kTimeWorld11);  // 2.5.15: a frame without an interface ends its world here
    effectEnd(kTimeUi11);
    // Fit the source into the window, keeping its shape, on whole pixels: bars where the shapes differ.
    const Rect fit = fitPicture(source.width(), source.height(), int(swapWidth_), int(swapHeight_));
    if (!(fit == picture_)) {
        picture_ = fit;
        LOG_DEBUG("picture %dx%d of the game shown as %dx%d at %d,%d in the %ux%u window", source.width(),
                  source.height(), fit.width(), fit.height(), fit.left, fit.top, swapWidth_, swapHeight_);
    }
    if (!stampRec_.draws().empty()) applyStamps();  // 3.0.20-beta.24: the 3D view's characters before its sky
    // 3.0.5-beta.2: each pass its span ([debug] profile; the timed ones by their effect's name)
    if (worldDrawn_ && !stepsDone_) {
        pmark(effectName11(kTimeSteps11));
        applySteps();  // 2.5.2
    }
    if (worldDrawn_ && !nightDone_) {
        pmark(effectName11(kTimeNight11));
        applyNight();  // 0.63
    }
    if (worldDrawn_ && !lightDone_) {
        pmark(effectName11(kTimeLight11));
        applyTorchLight();  // 0.61
        pmark("embers");
        applyEmbers();      // 2.5.3
        pmark("living creatures");
        applyCritters();    // 2.5.4
    }
    if (worldDrawn_ && !floorDone_) {
        pmark(effectName11(kTimeFloor11));
        applyFloorReflections();  // 2.5.3
    }
    if (worldDrawn_ && !mistDone_) {
        pmark(effectName11(kTimeMist11));
        applyMist();  // 2.5
    }
    if (worldDrawn_ && !sky3dDone_) {  // 3.0.19-beta.6
        // 3.0.22-beta.42 (the owner's graphics test R-GGW5Z2: «mists 3.61» with the effects off): the sky's own mark -
        // it was counted into the mists' (they end at once when off)
        pmark("the sky and the horizon");
        applySky3d();
    }
    if (worldDrawn_ && !holidayDone_) {  // 3.0.25-beta.6
        pmark("holiday lights");
        applyHoliday();
    }
    if (worldDrawn_ && !shaftsDone_) {
        pmark(effectName11(kTimeShafts11));
        applyShafts();  // 2.5.5
    }
    if (worldDrawn_ && !heatDone_) {
        pmark(effectName11(kTimeHeat11));
        applyHeat();  // 2.5.3
    }
    if (!flies_.empty()) {
        pmark("fireflies");
        applyFireflies();  // 1.0.1
    }
    if (worldDrawn_ && !bloomDone_) {
        pmark(effectName11(kTimeBloom11));
        applyBloom();  // 2.5.2
    }
    if (worldDrawn_ && !gradeDone_) {
        pmark(effectName11(kTimeGrade11));
        applyGrade();  // 0.59: a frame without an interface
    }
    if (worldDrawn_ && !weatherDone_) {
        pmark(effectName11(kTimeWeather11));
        applyWeather();  // 2.5
    }
    if (!silhouetteLaid_) {
        pmark("the character's silhouette");
        applySilhouette();  // 3.0.13-beta.30
    }
    if (!darknessLaid_) {
        pmark("blindness's darkness");
        applyDarkness();  // 2.6.18
    }
    if (glowDrawn_) {
        pmark(effectName11(kTimeGlow11));
        addGlow();  // 1.0: likewise
    }
    pmark("the world made larger");
    exitWorld();  // 2.5.16: a frame without an interface: its world made larger now
    frameOpen_ = false;
    scaled_ = true;  // the start-up calibration is over by the first present (stage 3 spec §4.3)
    // the world made larger plainly, one tap a pixel (3.0.5-beta.4, R-DEYFZY: a Radeon 610M - the world at 75 % made
    // larger 6-7 ms by Catmull-Rom and CAS, 45 taps a pixel, while drawing it smaller saved 1.5-2: the light modes'
    // way since 2.5.22 for every smaller world now); the interface stays sharp at the picture's pixels
    worldSharpen_ = -1.0f;
    // The source is in game pixels: into target pixels by each axis' own ratio (2.5.16: the picture's, the world's
    // smaller one made larger into it by now).
    const auto tx = [this](int x) { return float(double(x) * target_.width / gameWidth_); };
    const auto ty = [this](int y) { return float(double(y) * target_.height / gameHeight_); };
    const float from[4] = {tx(source.left), ty(source.top), tx(source.right), ty(source.bottom)};
    // 2.5.14: the window's buffer last, outside the card's timed work - its first use waits until the display lets
    // go of it, and that wait was counted as the card's (keep_fps turned effects off for it)
    // 3.0.25-beta.21: a held frame ([interface] seamless_maps, a map's load) leaves the window's picture as it is
    if (!options.hold) {
        timeEnd();
        pmark("the window's picture cleared (the display letting go of it)");
        const bool copied = asItIs && copyShown();
        const float black[4] = {0.0f, 0.0f, 0.0f, 1.0f};
        if (!copied) ctx_->ClearRenderTargetView(backRtv_, black);
        timeBegin();
        pmark("the picture into the window");
        if (!copied)
            blit(target_.srv, target_.width, target_.height, from, backRtv_, fit, int(swapWidth_), int(swapHeight_),
                 options.sharpen);
    }
    ctx_->OMSetRenderTargets(0, nullptr, nullptr);
    if (!options.screenshot.empty() && !options.hold) saveScreenshot(options.screenshot);  // 0.54
    pmark("the next frame's preparations");
    gradeDone_ = worldDrawn_ = false;  // 0.59: the next frame
    gradeLater_ = false;  // 3.0.5-beta.4
    groundDrawn_ = shadowsDone_ = false;  // 0.60.1
    aoDone_ = false;  // 2.5.1
    animeDone_ = false;  // 3.0.29-beta.4
    fireSparks_.clear();
    lightDone_ = nightDone_ = dayKept_ = dayWanted_ = false;  // 0.61, 0.63, 2.7.47, 3.0.5-beta.20
    mistDone_ = weatherDone_ = false;  // 2.5
    sky3dDone_ = false;  // 3.0.19-beta.6
    holidayDone_ = false;  // 3.0.25-beta.6
    breathNoted_ = false;  // 3.0.25-beta.13
    gaitsNoted_ = false;   // 3.0.25-beta.42
    skyFillDone_ = false;  // 3.0.20-beta.48
    frameFogSeen_ = false;  // 3.0.22-beta.19
    frameRoom_ = -1;       // 3.0.20-beta.59
    bloomDone_ = stepsDone_ = false;  // 2.5.2
    heatDone_ = floorDone_ = false;  // 2.5.3
    heatSpots_.clear();
    embers_.clear();
    groundLifeDone_ = grassDone_ = waterLevelNoted_ = false;  // 2.5.4
    dropStaleWaterNote();  // 3.0.25-beta.43
    grass3dDone_ = false;  // 3.0.19-beta.37
    frameCrowns_.clear();
    critterFires_.clear();
    critterFlames_.clear();  // 2.6.12
    darknessRec_.reset();  // 2.6.18
    darknessLaid_ = false;
    silhouetteRec_.reset();  // 3.0.13-beta.30
    silhouetteRaw_.reset();  // 3.0.17-beta.24
    silhouetteLaid_ = false;
    shaftsDone_ = false;  // 2.5.5
    shaftLights_ = 0;
    updateWind();
    if ((grassWanted() || grass3dWanted()) && !groundTris_.empty()) {  // the next frame's; 3.0.1-beta.3: the beds too
        groundCells_ = ground_cells::build(groundTris_);
        dropHalls();  // 3.0.18-beta.252: no grass on the halls' floors
        grass_beds::addTo(groundCells_, mapWorld_.beds());
    }
    if (hillsWanted()) hillsGrid_ = hills::build(groundTris_);  // 2.5.9: the next frame's smooth hills
    groundTris_.clear();
    groundGroups_.clear();  // 2.5.9: the seams' groups
    groundTextures_.clear();
    groundCellsUp_ = false;
    hillsUp_ = hillsTried_ = seamsDone_ = false;
    modelsDone_ = modelLikeTaken_ = false;  // 3.0.20-beta.10: the next picture's
    own_.drawn = own_.ringDrawn = own_.waterDrawn = own_.oneSea = own_.seaPast = false;  // 3.0.29-beta.27
    own_.bend = {};
    modelFog_.beginFrame();
    modelFogVertices_ = 0;
    if (modelsNow_.frame().dump) {  // 3.0.20-beta.22: «Записати моделі навколо» - this frame's nodes near the player
        const map::Axes axes = mapWorld_.axes().known() ? mapWorld_.axes() : map::Axes{1, 1, 1};
        dumpModelsAround(
            modelsNow_.frame(), [this](uint32_t id) { return modelCards_.node(id); },
            [this](uint32_t id) {
                uint32_t faces = 0;
                if (const auto* runs = modelCards_.runsOfNode(id))
                    for (const gamemodels::CardRun& r : *runs) faces += r.count;
                return faces;
            },
            viewToWorld_, camera::projectionFor(gameWidth_, gameHeight_), mapWorld_.world(), axes,
            [this](const std::function<void(const gamemodels::Node&)>& each) { modelCards_.each(each); });
    }
    modelsNow_.presented();
    if (mirrorCollecting()) {  // 2.5.9: this frame's opaque world for the next one's mirror
        mirrorVerts_.swap(casterVerts_);
        mirrorCasters_.swap(casters_);
    }
    casterVerts_.clear();
    casters_.clear();
    standing_.clear();  // 3.0.16-beta.35
    stampRec_.reset();
    mirrorDone_ = mirrorMade_ = false;
    if (!frameFeet_.empty()) {  // 2.5.2: this frame's feet (as Direct3D 12's newPicture)
        footTracker_.update(frameFeet_, waterTime(), stepLife(), effects_.footprintsByGait);  // 3.0.25-beta.42
        frameFeet_.clear();
    }
    frameGaits_.clear();
    endWaterTiming();  // 3.0.24-beta.42: before the frame's queries close
    waterCopied_ = waterReady_ = false;  // 0.99
    waterSkyReady_ = false;  // 3.0.24-beta.129
    waterMore_ = false;                  // 3.0.24-beta.53
    materialsMade_ = 0;  // 1.14
    drawnPicturesFrame();  // 3.0.29-beta.8
    windowPicturesFrame();  // 3.0.29-beta.36
    flames_.clear();
    timeEnd();
    ProfileFrame* closed = profileClose();  // 3.0.5-beta.2: the frame closed now - its waits come below
    LARGE_INTEGER ended;  // 0.89
    QueryPerformanceCounter(&ended);
    stats_.ticks += ended.QuadPart - started.QuadPart;
    recentCpuTicks_ += ended.QuadPart - started.QuadPart;  // 3.0.24-beta.36
    ++stats_.frames;
    ++groundMapFrames_;  // 3.0.22-beta.10
    timeFrame();
    double unmeasured = 0.0;  // 3.0.5-beta.2: the waits of a frame [debug] profile did not measure
    {
        PartTime t(closed != nullptr, closed ? closed->pacer : unmeasured, qpcPerMs_);
        pacer_.wait(options.fpsLimit, options.pacerSleeps);  // 0.85: kept to the frame
    }
    if (options.hold) return;  // 3.0.25-beta.21: not shown - the window keeps the world's last picture
    const UINT sync = options.vsync ? 1 : 0;
    const UINT flags = !options.vsync && options.allowTearing && tearing_ ? DXGI_PRESENT_ALLOW_TEARING : 0;
    HRESULT hr = S_OK;
    {
        PartTime t(closed != nullptr, closed ? closed->presented : unmeasured, qpcPerMs_);
        LARGE_INTEGER a, b;
        QueryPerformanceCounter(&a);
        hr = swap_->Present(sync, flags);
        QueryPerformanceCounter(&b);
        static const double ticksPerMs = [] {  // 3.0.19-beta.8 (qpcPerMs_ is the profile's, set with it alone)
            LARGE_INTEGER f;
            QueryPerformanceFrequency(&f);
            return double(f.QuadPart) / 1000.0;
        }();
        if (ticksPerMs > 0.0) recentPresentMs_ += double(b.QuadPart - a.QuadPart) / ticksPerMs;
    }
    if (FAILED(hr))
        failed("Present", hr);
    else if (hr == DXGI_STATUS_OCCLUDED)
        Sleep(15);  // the window is covered: Present does not wait for vblank
}

// 3.0.27-beta.52 (as Direct3D 12's, ao.cpp): the light of the time (core night_look) - 3.0.25-beta.16: the winter's
// cool look less in a cold region
night_look::Look Renderer11::nightLookNow() const {
    const region_look::Look look = region_look::of(map_, effects_.regionLooks ? effects_.regionLooksStrength : 0);
    const seasons::Cool cool =
        coolWanted() ? seasons::coolOf(year_.snow, seasons::winterRoomOf(look.tint)) : seasons::Cool{};
    return night_look::of(effects_, look, cool, winterLight());
}

// 0.59: the Effects page's colours on Direct3D 11 - grade_ps from a copy of the picture into it, RGB only (as
// Direct3D 12's Impl::applyGrade).
void Renderer11::applyNight() {  // 0.63: as the colours, night_ps by its strength now
    EffectSpan span(*this, kTimeNight11);  // 0.89
    nightDone_ = true;
    const bool night = effects_.nightNow > 0, day = effects_.dayCycle && effects_.dayNow >= 0;
    const region_look::Look look = region_look::of(map_, effects_.regionLooks ? effects_.regionLooksStrength : 0);
    // 2.5.21: the region's look only when it changes the picture - with region_looks off this was a pass for nothing
    // on every map of a region, and with super-light's 16-bit world (no copy of it into scene_) a black world
    // 3.0.25-beta.5 (the seasons page's 19): and the winter's cool look while the snow lies
    if ((!night && !day && !region_look::changes(look) && !coolWanted() && winterLight() <= 0.0f) || !nightPs_ ||
        !target_.texture)
        return;
    Constants c{};
    const night_look::Look now = nightLookNow();
    nightTo(c, now);
    c.uiPixels[0] = float(target_.width);
    c.uiPixels[1] = float(target_.height);
    // 2.7.20: the moon's beams (ao.cpp's applyNight) - night_ps by the depth, kept to the map
    const bool beams =
        night && effects_.moonLight && effects_.moonBeams && outdoors_ && cameraValid_ && depthViews();
    if (beams) {
        const camera::Projection proj = camera::projectionFor(gameWidth_, gameHeight_);
        const float pv[6] = {proj.f0, proj.f1, proj.cx, proj.cy, proj.nearZ, proj.farZ};
        std::copy(pv, pv + 6, c.projection);
        std::copy(viewToWorld_, viewToWorld_ + 12, c.reproject);
        c.scale = float(scale_);
        c.sourceRect[1] = 1.0f;
        c.sourceRect[2] = waterTime();
    }
    if (!copyScene()) return;
    // 2.7.47: the picture before the night for the light after it - 3.0.5-beta.20: copied by the light's pass when it
    // has light to draw (applyTorchLight), a frame without any spared the copy
    dayWanted_ = torchesWanted();
    nightLook_ = c;
    // 3.0.20-beta.48: the 3D view's sky is in the picture already - night_ps leaves it (after the look is kept)
    const bool skyLaid = skyFillDone_ && camera::wideView() && depthViews();
    // 3.0.29-beta.27 (as ao.cpp's): the sea past the last of its bed has nothing drawn under it, as the sky has -
    // known by the eye's way, the night's
    const bool farSea = skyLaid && cameraValid_ && waterLevelKnown_ && own_.waterDrawn && own_.seaPast;
    c.fogColor[0] = skyLaid ? 1.0f : 0.0f;
    c.fogColor[1] = now.winterLight;  // 3.0.25-beta.15: Lutie's winter light
    c.fogColor[3] = windowPics_.empty() ? 0.0f : windowsLit();  // 3.0.29-beta.37: a marked town's
    std::copy(now.cool, now.cool + 3, c.sourceClamp);  // 3.0.25-beta.16: the cool look's
    if (farSea) {
        const camera::Projection proj = camera::projectionFor(gameWidth_, gameHeight_);
        const float pv[6] = {proj.f0, proj.f1, proj.cx, proj.cy, proj.nearZ, proj.farZ};
        std::copy(pv, pv + 6, c.projection);
        std::copy(viewToWorld_, viewToWorld_ + 12, c.reproject);
        c.scale = float(scale_);
        c.fogColor[2] = 1.0f;
        float level[3];
        seaLevelsTo(level);
        c.hole[0] = level[0];
        c.hole[1] = own_.seaRim.half[0];
        c.hole[2] = own_.seaRim.half[1];
        c.hole[3] = own_.bend.from;
        c.hole[4] = own_.bend.k;
        c.hole[5] = level[1];
        c.hole[6] = level[2];
    }
    worldPass(nightPs_, c, 2, 0, beams || skyLaid ? depthSrv_ : nullptr);  // the copy just made
}

// 2.7.47: the picture before the night (scene_, the copy applyNight has just made) kept in day_ with the look night_ps
// gives it (c: its tint, the region's saturation) - the light gives a surface its own colours from it
void Renderer11::keepDay(const Constants& c) {
    if (day_.width != scene_.width || day_.height != scene_.height || day_.format != scene_.format) {
        dropTarget(day_);
        if (!makeTarget(day_, scene_.width, scene_.height, scene_.format)) return;  // lit in the night's colours
    }
    ctx_->CopyResource(day_.texture, scene_.texture);
    std::copy(c.twin, c.twin + 3, dayTint_);
    daySaturation_ = c.sourceRect[3];
    dayKept_ = true;
}

void Renderer11::applyGrade() {
    gradeDone_ = true;
    if (!effects_.grade || !gradePs_ || !target_.texture) return;
    // 3.0.5-beta.4 (R-DEYFZY): the world drawn smaller - its colours in the pass that makes it larger (exitWorld),
    // unless something is drawn over the world before that (gradeNow): what was drawn over the colours stays so
    if (inWorld_ && worldGradePs_) {
        gradeLater_ = true;
        return;
    }
    gradePass();
}

void Renderer11::gradeNow() {
    if (!gradeLater_) return;
    gradeLater_ = false;
    gradePass();
}

void Renderer11::gradePass() {
    EffectSpan span(*this, kTimeGrade11);  // 0.89
    Constants c{};
    c.sharpen = float(std::clamp(effects_.gradeSaturation, 0, 200)) / 100.0f;
    c.footprint = float(std::clamp(effects_.gradeContrast, 50, 150)) / 100.0f;
    c.twin[0] = float(std::clamp(effects_.gradeBrightness, 50, 150)) / 100.0f;
    c.twin[1] = float(std::clamp(effects_.gradeWarmth, 0, 100) - 50) / 50.0f;
    c.twin[2] = float(std::clamp(effects_.gradeVignette, 0, 100)) / 100.0f;
    c.uiPixels[0] = float(target_.width);
    c.uiPixels[1] = float(target_.height);
    worldPass(gradePs_, c);
}

// A pass over the world from a copy of it (scene_, t2) into it, RGB only: the colours (0.59), the night (0.63).
void Renderer11::worldPass(ID3D11PixelShader* ps, const Constants& c, int copy, int blend,
                           ID3D11ShaderResourceView* depth, ID3D11ShaderResourceView* t0,
                           ID3D11ShaderResourceView* t1, const RECT* clip, ID3D11ShaderResourceView* t5) {
    if (copy == 1 && !copyScene()) return;
    targetBound_ = false;
    ID3D11ShaderResourceView* none[4] = {nullptr, nullptr, nullptr, nullptr};
    ctx_->PSSetShaderResources(0, 4, none);
    ctx_->OMSetRenderTargets(1, &target_.rtv, nullptr);
    const D3D11_VIEWPORT vp{0.0f, 0.0f, float(target_.width), float(target_.height), 0.0f, 1.0f};
    ctx_->RSSetViewports(1, &vp);
    const D3D11_RECT all{0, 0, target_.width, target_.height};
    ctx_->RSSetScissorRects(1, clip ? clip : &all);  // 2.5.3: only these pixels when given
    setConstants(c);
    // 1: over by its alpha; 2: the picture times it (blend ZERO, SRCCOLOR - the shadows); 3: added; 4: premultiplied
    // over (ONE, INVSRCALPHA); 0: written whole
    const uint32_t src = blend == 1 ? d3d7::BLEND_SRCALPHA : blend == 2 ? d3d7::BLEND_ZERO : d3d7::BLEND_ONE;
    const uint32_t dst = blend == 1 || blend == 4 ? d3d7::BLEND_INVSRCALPHA
                         : blend == 2             ? d3d7::BLEND_SRCCOLOR
                         : blend == 3             ? d3d7::BLEND_ONE
                                                  : d3d7::BLEND_ZERO;
    ctx_->OMSetBlendState(blendState(blend != 0, src, dst,
                                     D3D11_COLOR_WRITE_ENABLE_RED | D3D11_COLOR_WRITE_ENABLE_GREEN |
                                         D3D11_COLOR_WRITE_ENABLE_BLUE),
                          nullptr, 0xFFFFFFFF);
    ctx_->OMSetDepthStencilState(depthState(false, false, d3d7::CMP_ALWAYS), 0);
    ctx_->RSSetState(rasterState(d3d7::CULL_NONE));
    ctx_->IASetInputLayout(nullptr);
    ctx_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx_->VSSetShader(presentVs_, nullptr, 0);
    ctx_->PSSetShader(ps, nullptr, 0);
    ctx_->VSSetConstantBuffers(0, 1, &constants_);
    ctx_->PSSetConstantBuffers(0, 1, &constants_);
    passSamplers();
    if (t0) ctx_->PSSetShaderResources(0, 1, &t0);            // tex0 : register(t0) - a mask of its own
    if (t1) ctx_->PSSetShaderResources(1, 1, &t1);            // tex1 : register(t1) - a list of its own
    if (t5) ctx_->PSSetShaderResources(5, 1, &t5);            // 2.5.4: register(t5) - the ground's cells
    if (copy != 0) ctx_->PSSetShaderResources(2, 1, &scene_.srv);  // sceneColor : register(t2)
    if (depth) ctx_->PSSetShaderResources(3, 1, &depth);     // sceneDepth : register(t3)
    ctx_->Draw(3, 0);
    ctx_->PSSetShaderResources(0, 4, none);
    if (t5) ctx_->PSSetShaderResources(5, 1, none);
    if (clip) ctx_->RSSetScissorRects(1, &all);
}

void Renderer11::passSamplers() {
    StageSetup linearClamp;
    linearClamp.addressU = linearClamp.addressV = d3d7::TADDRESS_CLAMP;
    linearClamp.magFilter = d3d7::TFG_LINEAR;
    linearClamp.minFilter = d3d7::TFN_LINEAR;
    linearClamp.mipFilter = d3d7::TFP_NONE;
    ID3D11SamplerState* samplers[2] = {samplerState(linearClamp, 0), samplerState(linearClamp, 0)};
    ctx_->PSSetSamplers(0, 2, samplers);
}

void Renderer11::maskPass(ID3D11PixelShader* ps, const Target& into, const Constants& c,
                          ID3D11ShaderResourceView* t0, ID3D11ShaderResourceView* depth,
                          ID3D11ShaderResourceView* t2, ID3D11ShaderResourceView* t1, ID3D11ShaderResourceView* t5,
                          const RECT* clip) {
    targetBound_ = false;  // the next draw binds the target, the viewport and the game's shaders again
    ID3D11ShaderResourceView* none[4] = {nullptr, nullptr, nullptr, nullptr};
    ctx_->PSSetShaderResources(0, 4, none);
    ctx_->OMSetRenderTargets(1, &into.rtv, nullptr);
    const D3D11_VIEWPORT vp{0.0f, 0.0f, float(into.width), float(into.height), 0.0f, 1.0f};
    ctx_->RSSetViewports(1, &vp);
    const D3D11_RECT all{0, 0, into.width, into.height};
    ctx_->RSSetScissorRects(1, clip ? clip : &all);
    setConstants(c);
    // 2.5.7: all four channels, as Direct3D 12's (fullScreenPipeline): the alpha was never written - half_over_ps
    // reads it (none: nothing laid over), so the floors' reflections (2.5.3) could not show on Direct3D 11
    ctx_->OMSetBlendState(blendState(false, d3d7::BLEND_ONE, d3d7::BLEND_ZERO, D3D11_COLOR_WRITE_ENABLE_ALL), nullptr,
                          0xFFFFFFFF);
    ctx_->OMSetDepthStencilState(depthState(false, false, d3d7::CMP_ALWAYS), 0);
    ctx_->RSSetState(rasterState(d3d7::CULL_NONE));
    ctx_->IASetInputLayout(nullptr);
    ctx_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx_->VSSetShader(presentVs_, nullptr, 0);
    ctx_->PSSetShader(ps, nullptr, 0);
    ctx_->VSSetConstantBuffers(0, 1, &constants_);
    ctx_->PSSetConstantBuffers(0, 1, &constants_);
    passSamplers();
    ID3D11ShaderResourceView* views[4] = {t0, t1, t2, depth};
    ctx_->PSSetShaderResources(0, 4, views);
    if (t5) ctx_->PSSetShaderResources(5, 1, &t5);  // 3.0.5-beta.12: the grass's ground cells (grass_mask_ps)
    ctx_->Draw(3, 0);
    ctx_->PSSetShaderResources(0, 4, none);
    if (t5) ctx_->PSSetShaderResources(5, 1, none);
    if (clip) ctx_->RSSetScissorRects(1, &all);
}

// 2.5.2 (actor_shadows.cpp noteFoot): a character's round shadow - its middle in the world, the feet this frame
void Renderer11::noteFoot(const FrameRecord& rec, const DrawCmd& d) {
    if (!cameraValid_ || d.vertexCount != 4 || frameFeet_.size() >= 256) return;
    const size_t stride = FrameRecord::stride(d.fvf);
    if (d.vertexOffset + 4 * stride > rec.vertexBytes().size()) return;
    const uint8_t* q = rec.vertexBytes().data() + d.vertexOffset;
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f, rhw = 0.0f;
    for (int i = 0; i < 4; ++i) {
        float xyzw[4];
        std::memcpy(xyzw, q + size_t(i) * stride, sizeof xyzw);
        x0 = std::min(x0, xyzw[0]);
        x1 = std::max(x1, xyzw[0]);
        y0 = std::min(y0, xyzw[1]);
        y1 = std::max(y1, xyzw[1]);
        rhw += xyzw[3] * 0.25f;
    }
    if (rhw <= 0.0f) return;
    const camera::Projection proj = camera::projectionFor(gameWidth_, gameHeight_);
    const float* m = viewToWorld_;
    const float vz = 1.0f / rhw, vx = ((x0 + x1) * 0.5f - proj.cx) * vz / proj.f0,
                vy = ((y0 + y1) * 0.5f - proj.cy) * vz / proj.f1;
    // 3.0.25-beta.42: its gait, of the layers on it this frame (noteGaits); not told, its walker's own
    const gait::Gait g =
        gaitsWanted() ? gait::at(frameGaits_, uint32_t(&d - rec.draws().data())) : gait::Gait::Unknown;
    frameFeet_.push_back(footsteps::Foot(map::Point{vx * m[0] + vy * m[3] + vz * m[6] + m[9],
                                                    vx * m[1] + vy * m[4] + vz * m[7] + m[10],
                                                    vx * m[2] + vy * m[5] + vz * m[8] + m[11]},
                                         g));
}

// 2.5.2 (torches.cpp noteLava): a cell of lava - its middle in the view, for the light it gives
void Renderer11::noteLava(const FrameRecord& rec, const DrawCmd& d) {
    if (lavaCells_.size() >= 4096) return;
    const size_t stride = FrameRecord::stride(d.fvf);
    const camera::Projection p = camera::projectionFor(gameWidth_, gameHeight_);
    FireSpark11 s{};
    float rhw = 0.0f;
    for (uint32_t i = 0; i < 4; ++i) {
        float xyzw[4];
        std::memcpy(xyzw, rec.vertexBytes().data() + d.vertexOffset + size_t(i) * stride, sizeof xyzw);
        s.gameX += xyzw[0] * 0.25f;
        s.gameY += xyzw[1] * 0.25f;
        rhw += xyzw[3] * 0.25f;
    }
    if (rhw <= 0.0f) return;
    const float vz = 1.0f / rhw;
    s.view[0] = (s.gameX - p.cx) * vz / p.f0;
    s.view[1] = (s.gameY - p.cy) * vz / p.f1;
    s.view[2] = vz;
    s.strength = 1.0f;
    lavaCells_.push_back(s);
}

// 2.5.2: as Direct3D 12's applySteps (ao.cpp) - the steps' list (steps_ps's t1: two texels a step, its place and
// way, then its age) over the ground, blended by its alpha.
void Renderer11::applySteps() {
    EffectSpan span(*this, kTimeSteps11);
    stepsDone_ = true;
    const int kind = stepKind();
    const std::deque<footsteps::Step>& steps = footTracker_.steps();
    if (!kind || steps.empty() || !cameraValid_ || !target_.texture || !depthViews()) return;
    // 3.0.5-beta.9 (R-VMPQKX: 4.1 ms of a Radeon 610M's frame): the screen's tiles each with the steps that may show in
    // it (core/step_tiles.hpp) - steps_ps goes through its pixel's tile's steps alone, only where any shows
    const camera::Projection proj = camera::projectionFor(gameWidth_, gameHeight_);
    step_tiles::View view;
    std::copy(viewToWorld_, viewToWorld_ + 12, view.viewToWorld);
    view.f0 = proj.f0;
    view.f1 = proj.f1;
    view.cx = proj.cx;
    view.cy = proj.cy;
    view.nearZ = proj.nearZ;
    view.scale = float(scale_);
    view.width = target_.width;
    view.height = target_.height;
    const step_tiles::Tiles tiles = step_tiles::build(steps, view);
    if (tiles.empty()) return;  // none on the screen
    if (!stepsData_) {
        D3D11_TEXTURE2D_DESC d{};
        d.Width = UINT(step_tiles::kTexelsPerRow);
        d.Height = UINT(1 + step_tiles::kMaxRows);
        d.MipLevels = d.ArraySize = 1;
        d.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
        d.SampleDesc.Count = 1;
        d.Usage = D3D11_USAGE_DEFAULT;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        if (FAILED(device_->CreateTexture2D(&d, nullptr, &stepsData_)) ||
            FAILED(device_->CreateShaderResourceView(stepsData_, nullptr, &stepsDataSrv_))) {
            drop(stepsData_);
            LOG_ERROR("footprints: no memory for their list (Direct3D 11): none");
            drop(stepsPs_);  // not tried again
            return;
        }
    }
    const UINT pitch = UINT(step_tiles::kTexelsPerRow * 4 * sizeof(float));
    stepsTexels_.resize(size_t(step_tiles::kTexelsPerRow) * 4 * size_t(1 + tiles.rows));
    const size_t n = step_tiles::fill(steps, waterTime(), stepLife(), tiles, stepsTexels_.data());
    const D3D11_BOX rows{0, 0, 0, UINT(step_tiles::kTexelsPerRow), UINT(1 + tiles.rows), 1};
    ctx_->UpdateSubresource(stepsData_, 0, &rows, stepsTexels_.data(), pitch, 0);
    Constants c{};
    const float pv[6] = {proj.f0, proj.f1, proj.cx, proj.cy, proj.nearZ, proj.farZ};
    std::copy(pv, pv + 6, c.projection);
    std::copy(viewToWorld_, viewToWorld_ + 12, c.reproject);
    c.scale = float(scale_);
    c.uiPixels[0] = float(target_.width);
    c.uiPixels[1] = float(target_.height);
    c.footprint = float(n);
    c.twin[0] = float(kind);
    c.twin[1] = float(tiles.columns);  // twinY by twinW tiles
    c.twin[2] = float(tiles.rows);
    if (kind == 1 && winterSnowLies()) c.sourceRect[0] = yearShown().snow;  // 3.0.25-beta.4: where the winter's lies
    if (!stepsLogged_)
        LOG_INFO("footprints: %s on %s (Direct3D 11, tiles of %d pixels, %dx%d)", kind == 1 ? "in the snow"
                                                                                  : kind == 2 ? "in the sand"
                                                                                              : "dust",
                 map_.c_str(), step_tiles::kTile, tiles.columns, tiles.rows);
    stepsLogged_ = true;
    const RECT clip{tiles.x0, tiles.y0, tiles.x1, tiles.y1};
    worldPass(stepsPs_, c, 0, 1, depthSrv_, nullptr, stepsDataSrv_, &clip);
}

// 2.5.3: as Direct3D 12's applyHeat (heat.cpp) - the spots of heat the torches' pass gathered (a texel each in
// heat_ps's t1) and the desert far off: the picture read from its copy a little aside, cut to where they are.
void Renderer11::applyHeat() {
    EffectSpan span(*this, kTimeHeat11);
    heatDone_ = true;
    std::vector<HeatSpot11> spots;
    spots.swap(heatSpots_);
    const float desertAmount =
        heatWanted() && effects_.desertHeat && desert_ && cameraValid_ ? 0.35f * heatUser() : 0.0f;
    const float wave = waveNow();  // 3.0.16-beta.37: [effects] hallucination_wave
    if ((spots.empty() && desertAmount <= 0.0f && wave <= 0.0f) || !heatPs_ || !target_.texture || !depthViews())
        return;
    constexpr size_t kMaxHeat = 32;
    if (!heatData_) {
        D3D11_TEXTURE2D_DESC d{};
        d.Width = UINT(kMaxHeat);
        d.Height = 1;
        d.MipLevels = d.ArraySize = 1;
        d.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
        d.SampleDesc.Count = 1;
        d.Usage = D3D11_USAGE_DEFAULT;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        if (FAILED(device_->CreateTexture2D(&d, nullptr, &heatData_)) ||
            FAILED(device_->CreateShaderResourceView(heatData_, nullptr, &heatDataSrv_))) {
            drop(heatData_);
            LOG_ERROR("heat haze: no memory for its list (Direct3D 11): none");
            drop(heatPs_);  // not tried again
            return;
        }
    }
    const int w = target_.width, h = target_.height;
    std::sort(spots.begin(), spots.end(), [](const HeatSpot11& a, const HeatSpot11& b) {
        return std::fabs(a.strength) > std::fabs(b.strength);
    });
    if (spots.size() > kMaxHeat) spots.resize(kMaxHeat);
    float data[kMaxHeat][4] = {};
    float x0 = float(w), y0 = float(h), x1 = 0.0f, y1 = 0.0f;
    for (size_t i = 0; i < spots.size(); ++i) {
        const HeatSpot11& s = spots[i];
        data[i][0] = s.x;
        data[i][1] = s.y;
        data[i][2] = s.radius;
        data[i][3] = std::clamp(s.strength, -1.5f, 1.5f);  // the player's setting is in it; below 0 a swirl
        x0 = std::min(x0, s.x - s.radius * 1.2f);
        x1 = std::max(x1, s.x + s.radius * 1.2f);
        y0 = std::min(y0, s.y - s.radius * 2.0f);  // the hot air rises
        y1 = std::max(y1, s.y + s.radius * 0.6f);
    }
    D3D11_RECT clip{0, 0, w, h};
    if (desertAmount <= 0.0f && wave <= 0.0f)
        clip = D3D11_RECT{LONG(std::max(0.0f, std::floor(x0))), LONG(std::max(0.0f, std::floor(y0))),
                          LONG(std::min(float(w), std::ceil(x1))), LONG(std::min(float(h), std::ceil(y1)))};
    if (clip.right <= clip.left || clip.bottom <= clip.top) return;
    ctx_->UpdateSubresource(heatData_, 0, nullptr, data, UINT(sizeof data), 0);
    Constants c{};
    const camera::Projection proj = camera::projectionFor(gameWidth_, gameHeight_);
    const float pv[6] = {proj.f0, proj.f1, proj.cx, proj.cy, proj.nearZ, proj.farZ};
    std::copy(pv, pv + 6, c.projection);
    c.scale = float(scale_);
    c.uiPixels[0] = float(w);
    c.uiPixels[1] = float(h);
    c.footprint = float(spots.size());
    c.twin[0] = desertAmount;
    c.twin[1] = wave;
    c.sharpen = waterTime();
    if (!heatLogged_)
        LOG_INFO("heat haze: %u spots of heat%s (Direct3D 11)", unsigned(spots.size()), desert_ ? ", the desert" : "");
    heatLogged_ = true;
    worldPass(heatPs_, c, 1, 0, depthSrv_, nullptr, heatDataSrv_, &clip);
}

// 2.5.3 (torches.cpp notePortal): a portal's draw, for its light round it - 2.7.54: a triangle of a map warp's floor,
// its middle the corner all its triangles share (portal::floorMiddle), in the view and on the screen
void Renderer11::notePortal(const FrameRecord& rec, const DrawCmd& d) {
    if (portalSparks_.size() >= 64 || d.vertexCount != 3) return;
    const std::vector<uint8_t>& v = rec.vertexBytes();
    const size_t stride = FrameRecord::stride(d.fvf);
    if (stride < 32 || d.vertexOffset + 3 * stride > v.size()) return;
    portal::Corner c[3];
    for (uint32_t i = 0; i < 3; ++i) {
        float xyzw[4], uv[2];
        std::memcpy(xyzw, v.data() + d.vertexOffset + size_t(i) * stride, sizeof xyzw);
        std::memcpy(uv, v.data() + d.vertexOffset + size_t(i) * stride + 24, sizeof uv);
        c[i] = portal::Corner{xyzw[0], xyzw[1], xyzw[3], uv[1]};
    }
    portal::Corner m{};
    if (!portal::floorMiddle(c, m) || m.rhw <= 0.0f) return;
    for (const FireSpark11& o : portalSparks_)  // its other triangles: the same middle
        if (std::fabs(o.gameX - m.x) < 0.5f && std::fabs(o.gameY - m.y) < 0.5f) return;
    float reach = 0.0f;  // its rim's way from the middle on the screen
    for (const portal::Corner& k : c) reach = std::max(reach, std::hypot(k.x - m.x, k.y - m.y));
    const camera::Projection p = camera::projectionFor(gameWidth_, gameHeight_);
    FireSpark11 s{};
    s.gameX = m.x;
    s.gameY = m.y;
    const float vz = 1.0f / m.rhw;
    s.view[0] = (s.gameX - p.cx) * vz / p.f0;
    s.view[1] = (s.gameY - p.cy) * vz / p.f1;
    s.view[2] = vz;
    s.strength = 2.0f * reach;  // its size on the screen, game pixels
    s.left = s.right = m.x;  // where it stands: its middle (portal::anchorOf)
    s.bottom = m.y;
    portalSparks_.push_back(s);
}

// 2.5.3 (torches.cpp noteRay): a face of one of the forest's beams - its middle, and its foot (the end its texture's
// v reaches 1 at, the ground) - in the view
void Renderer11::noteRay(const FrameRecord& rec, const DrawCmd& d) {
    if (rayParts_.size() >= 512) return;
    const std::vector<uint8_t>& v = rec.vertexBytes();
    const size_t stride = FrameRecord::stride(d.fvf);
    const uint32_t n = std::min<uint32_t>(d.vertexCount, 64);
    const camera::Projection p = camera::projectionFor(gameWidth_, gameHeight_);
    RayPart11 r{};
    float sx = 0.0f, sy = 0.0f;
    int all = 0, feet = 0;
    for (uint32_t i = 0; i < n; ++i) {
        const uint8_t* q = v.data() + d.vertexOffset + size_t(i) * stride;
        float xyzw[4], uv[2];
        std::memcpy(xyzw, q, sizeof xyzw);
        std::memcpy(uv, q + 24, sizeof uv);
        if (xyzw[3] <= 0.0f) continue;
        const float vz = 1.0f / xyzw[3];
        const float view[3] = {(xyzw[0] - p.cx) * vz / p.f0, (xyzw[1] - p.cy) * vz / p.f1, vz};
        for (int k = 0; k < 3; ++k) r.middle[k] += view[k];
        sx += xyzw[0];
        sy += xyzw[1];
        ++all;
        if (uv[1] >= 0.5f) {
            for (int k = 0; k < 3; ++k) r.foot[k] += view[k];
            ++feet;
        }
    }
    if (all == 0 || feet == 0) return;
    for (int k = 0; k < 3; ++k) {
        r.middle[k] /= float(all);
        r.foot[k] /= float(feet);
    }
    r.gameX = sx / float(all);
    r.gameY = sy / float(all);
    rayParts_.push_back(r);
}

// 2.5.3: as Direct3D 12's applyEmbers (torches.cpp) - the places the torches' pass gathered (two texels each in
// embers_ps's t1), the sparks added on, cut to them.
void Renderer11::applyEmbers() {
    std::vector<Ember11> places;
    places.swap(embers_);
    if (places.empty() || !embersPs_ || !target_.texture) return;
    constexpr size_t kMaxEmbers = 24;
    if (!embersData_) {
        D3D11_TEXTURE2D_DESC d{};
        d.Width = UINT(kMaxEmbers * 2);
        d.Height = 1;
        d.MipLevels = d.ArraySize = 1;
        d.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
        d.SampleDesc.Count = 1;
        d.Usage = D3D11_USAGE_DEFAULT;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        if (FAILED(device_->CreateTexture2D(&d, nullptr, &embersData_)) ||
            FAILED(device_->CreateShaderResourceView(embersData_, nullptr, &embersDataSrv_))) {
            drop(embersData_);
            drop(embersPs_);  // not tried again
            return;
        }
    }
    float data[kMaxEmbers * 2][4] = {};
    float x0 = 1e30f, y0 = 1e30f, x1 = -1e30f, y1 = -1e30f;
    const size_t n = std::min(places.size(), kMaxEmbers);
    for (size_t i = 0; i < n; ++i) {
        const Ember11& e = places[i];
        data[2 * i][0] = e.x;
        data[2 * i][1] = e.y;
        data[2 * i][2] = e.size;
        data[2 * i][3] = e.strength;
        std::copy(e.colour, e.colour + 3, data[2 * i + 1]);
        data[2 * i + 1][3] = e.fire ? 1.0f : 0.0f;
        x0 = std::min(x0, e.x - 3.0f * e.size);
        y0 = std::min(y0, e.y - 3.0f * e.size);
        x1 = std::max(x1, e.x + 3.0f * e.size);
        y1 = std::max(y1, e.y + 3.0f * e.size);
    }
    const int w = target_.width, h = target_.height;
    const D3D11_RECT lit{LONG(std::max(0.0f, std::floor(x0))), LONG(std::max(0.0f, std::floor(y0))),
                         LONG(std::min(float(w), std::ceil(x1))), LONG(std::min(float(h), std::ceil(y1)))};
    if (lit.right <= lit.left || lit.bottom <= lit.top) return;
    ctx_->UpdateSubresource(embersData_, 0, nullptr, data, UINT(sizeof data), 0);
    Constants c{};
    c.scale = float(scale_);
    c.uiPixels[0] = float(w);
    c.uiPixels[1] = float(h);
    c.footprint = float(n);
    c.sharpen = waterTime();
    worldPass(embersPs_, c, 0, 3, nullptr, nullptr, embersDataSrv_, &lit);
}

// 2.5.3: as Direct3D 12's applyFloorReflections (haze.cpp) - the floors reflect what stands on them, indoors and in
// the rain: worked out at half the size from the picture's copy and its depth (floor_reflect_ps), laid over smoothly
// (half_over_ps, premultiplied).
void Renderer11::applyFloorReflections() {
    EffectSpan span(*this, kTimeFloor11);  // 2.5.9
    floorDone_ = true;
    const float amount = floorReflectAmount();
    if ((amount <= 0.0f && !wetWanted()) || !cameraValid_ || !target_.texture || !depthViews()) return;
    const int w = target_.width, h = target_.height;
    const int hw = std::max(1, (w + 1) / 2), hh = std::max(1, (h + 1) / 2);
    if (floor_.width != hw || floor_.height != hh) {
        dropTarget(floor_);
        if (!makeTarget(floor_, hw, hh)) {
            LOG_ERROR("floor reflections: no video memory at %dx%d (Direct3D 11): none", hw, hh);
            halfOverPs_ = nullptr;  // not tried again (the object stays until the end)
            return;
        }
    }
    if (!copyScene()) return;
    Constants c{};
    const camera::Projection proj = camera::projectionFor(gameWidth_, gameHeight_);
    const float pv[6] = {proj.f0, proj.f1, proj.cx, proj.cy, proj.nearZ, proj.farZ};
    std::copy(pv, pv + 6, c.projection);
    std::copy(viewToWorld_, viewToWorld_ + 12, c.reproject);
    c.scale = float(scale_);
    c.uiPixels[0] = float(w);
    c.uiPixels[1] = float(h);
    c.twin[0] = amount;
    c.twin[1] = wetWanted() ? 1.0f : 0.0f;
    c.twin[2] = float(std::clamp(effects_.nightNow, 0, 100)) / 100.0f;  // 2.7.36: the puddles' sky darker at night
    c.sharpen = waterTime();  // the drops' rings in the puddles
    if (!floorLogged_) LOG_INFO("floor reflections: on %s, at %dx%d (Direct3D 11)", map_.c_str(), hw, hh);
    floorLogged_ = true;
    maskPass(floorReflectPs_, floor_, c, nullptr, depthSrv_, scene_.srv);
    worldPass(halfOverPs_, c, 0, 4, nullptr, floor_.srv);
}

// 3.0.25-beta.43 (draw.cpp dropStaleWaterNote): a level noted before the map's file was read not its water - dropped
void Renderer11::dropStaleWaterNote() {
    const rsw::World* rw = mapWorld_.world();
    const bool fileKnown = rw && rw->waterKnown;
    if (!water::staleNote(waterLevelKnown_, waterLevel_, waterTop_, fileKnown, fileKnown ? rw->waterLevel : 0.0f,
                          fileKnown ? rw->waveHeight : 0.0f))
        return;
    if (farWaterMap_ != map_) farWaterMap_ = map_, farWaterTold_ = 0;
    if (farWaterTold_ < 3) {
        ++farWaterTold_;
        LOG_INFO("water: the level noted %.2f (the highest %.2f) on %s not its water at %.2f (the file's, waves %.2f) "
                 "- dropped (Direct3D 11)", waterLevel_, waterTop_, map_.c_str(), rw->waterLevel, rw->waveHeight);
    }
    waterLevelKnown_ = false;
}

// 2.5.4 (draw.cpp noteWaterLevel): the water's height in the world, from a cell of it - once a frame
void Renderer11::noteWaterLevel(const FrameRecord& rec, const DrawCmd& d) {
    if (!cameraValid_ || waterLevelNoted_) return;
    const std::vector<uint8_t>& v = rec.vertexBytes();
    if (d.vertexOffset + 16 > v.size()) return;
    float xyzw[4];
    std::memcpy(xyzw, v.data() + d.vertexOffset, sizeof xyzw);
    if (xyzw[3] <= 0.0f) return;
    const camera::Projection p = camera::projectionFor(gameWidth_, gameHeight_);
    const float* m = viewToWorld_;
    const float vz = 1.0f / xyzw[3], vx = (xyzw[0] - p.cx) * vz / p.f0, vy = (xyzw[1] - p.cy) * vz / p.f1;
    float ys[4] = {vx * m[1] + vy * m[4] + vz * m[7] + m[10], 0.0f, 0.0f, 0.0f};
    int seen = 1;
    // 2.7.3 (draw.cpp noteWaterLevel): the highest any corner has come on this map - the grass's line, steady while
    // the waves lift the water and let it fall
    const size_t stride = FrameRecord::stride(d.fvf);
    float top = ys[0];
    for (uint32_t k = 1; k < 4 && k < d.vertexCount; ++k) {
        if (d.vertexOffset + k * stride + 16 > v.size()) break;
        float c[4];
        std::memcpy(c, v.data() + d.vertexOffset + k * stride, sizeof c);
        if (c[3] <= 0.0f) continue;
        const float cz = 1.0f / c[3], cx = (c[0] - p.cx) * cz / p.f0, cy = (c[1] - p.cy) * cz / p.f1;
        ys[seen] = cx * m[1] + cy * m[4] + cz * m[7] + m[10];
        top = std::min(top, ys[seen++]);  // up is -y
    }
    // 3.0.25-beta.43 (draw.cpp noteWaterLevel): a corner far from the map's file's level is not its water - nothing
    // noted from this draw; told three times a map
    const rsw::World* rw = mapWorld_.world();
    const bool fileKnown = rw && rw->waterKnown;
    for (int k = 0; k < seen; ++k) {
        if (water::ofMapsWater(ys[k], fileKnown, fileKnown ? rw->waterLevel : 0.0f, fileKnown ? rw->waveHeight : 0.0f))
            continue;
        if (farWaterMap_ != map_) farWaterMap_ = map_, farWaterTold_ = 0;
        if (farWaterTold_ < 3) {
            ++farWaterTold_;
            LOG_INFO("water: a draw's corners far from %s's water at %.2f (the file's, waves %.2f) - %.1f %.1f "
                     "%.1f %.1f (%d seen): not its water, nothing noted from it (%u vertices, %u indices, primitive "
                     "%u; its first on the screen %.0f,%.0f w %.5f; the eye %.0f,%.0f,%.0f; the 3D view %s) "
                     "(Direct3D 11)",
                     map_.c_str(), rw->waterLevel, rw->waveHeight, ys[0], ys[1], ys[2], ys[3], seen, d.vertexCount,
                     d.indexCount, unsigned(d.primitive), xyzw[0], xyzw[1], xyzw[3], m[9], m[10], m[11],
                     camera::wideView() ? "on" : "off");
        }
        return;
    }
    waterLevel_ = ys[0];
    waterTop_ = waterLevelKnown_ ? std::min(waterTop_, top) : top;
    waterLevelNoted_ = waterLevelKnown_ = true;
    // 3.0.24-beta.107 (draw.cpp noteWaterLevel): the mirror's plane the map's still water, not the corner seen
    const float corner = waterLevel_;
    waterLevel_ = water::mirrorPlane(corner, rw && rw->waterKnown, rw ? rw->waterLevel : 0.0f,
                                     rw ? rw->waveHeight : 0.0f);
    if (planeToldFor_ != map_) {
        planeToldFor_ = map_;
        LOG_INFO("water: the mirror's plane %.2f on %s (the file's level %s%.2f, waves %.2f; the corner seen %.2f)",
                 waterLevel_, map_.c_str(), rw && rw->waterKnown ? "" : "unknown ", rw ? rw->waterLevel : 0.0f,
                 rw ? rw->waveHeight : 0.0f, corner);
    }
}

// 2.5.4 (ground.cpp noteGround): a draw of the ground - its triangles in the world, for the grass's cells
// 3.0.28-beta.1: as Direct3D 12's (ao.cpp) - the small pictures the snow's light is taken from
bool Renderer11::ensureSnowLight() {
    if (snowLightFailed_ || !snowLightPs_[0] || !snowLightPs_[1] || !snowLightPs_[2]) return false;
    const snowlight::Size quarter = snowlight::quarterOf(target_.width, target_.height);
    const snowlight::Size wide = snowlight::wideOf(target_.width, target_.height);
    for (int i = 0; i < 3; ++i) {
        const snowlight::Size s = i == 1 ? wide : quarter;
        Target& t = snowLight_[i];
        if (t.texture && t.width == s.width && t.height == s.height) continue;
        dropTarget(t);
        if (!makeTarget(t, s.width, s.height)) {
            LOG_ERROR("snow: no video memory for its light's %dx%d picture (Direct3D 11) - no winter's snow is drawn",
                      s.width, s.height);
            snowLightFailed_ = true;  // not tried again
            return false;
        }
    }
    return true;
}

// 2.5.4: as Direct3D 12's applyGroundLife (ao.cpp) - ground_life_ps from the picture's copy and its depth, blended
void Renderer11::applyGroundLife() {
    groundLifeDone_ = true;
    // 3.0.5-beta.16 (R-APBSRU): [debug] profile's own span - the soft shadows' held it (5.6 ms of «Високі»'s, the
    // shadows themselves 3.3); 3.0.24-beta.53 (item 13): its own timed span, keep_fps's cost of it
    if (!groundLifeWanted() || !cameraValid_ || !target_.texture || !depthViews()) return;
    EffectSpan span(*this, kTimeGroundLife11);
    Constants c{};
    const camera::Projection proj = camera::projectionFor(gameWidth_, gameHeight_);
    const float pv[6] = {proj.f0, proj.f1, proj.cx, proj.cy, proj.nearZ, proj.farZ};
    std::copy(pv, pv + 6, c.projection);
    std::copy(viewToWorld_, viewToWorld_ + 12, c.reproject);
    c.scale = float(scale_);
    c.uiPixels[0] = float(target_.width);
    c.uiPixels[1] = float(target_.height);
    c.twin[0] = effects_.sandDrift && place_.sand ? 1.0f : 0.0f;
    c.twin[2] = effects_.wetWalls && place_.cave ? 1.0f : 0.0f;
    if (seasonsShown()) {  // the season's snow and grass, each a box of its own
        // 3.0.25-beta.5: the snowfall's on it; 3.0.28-beta.1: lit by its small pictures
        c.sourceRect[0] =
            effects_.seasonSnow && yearShown().snow > 0.0f && ensureSnowLight() ? yearShown().snow : 0.0f;
        c.sourceRect[2] = effects_.seasonGrass ? year_.dry : 0.0f;
        c.sourceRect[3] = effects_.seasonGrass ? year_.lush : 0.0f;
    }
    // 3.0.25-beta.11 (as ao.cpp's): no snow under the water - its line the grass's; .y set with the snow alone
    if (c.sourceRect[0] > 0.0f) {
        c.sourceRect[1] = water::snowWaterLine(waterLevelKnown_, waterTop_);
        if (own_.bend.k > 0.0f) {  // 3.0.29-beta.27 (ao.cpp's): that line on the far land as it lies unbent
            c.targetSize[0] = own_.bend.from;
            c.targetSize[1] = own_.bend.k * float(mapWorld_.axes().known() ? mapWorld_.axes().y : 1);
        }
        if (waterLevelKnown_ && snowLineToldFor_ != map_) {
            snowLineToldFor_ = map_;
            LOG_INFO("snow: none under %s's water - its line %.2f (up is -y, Direct3D 11)", map_.c_str(),
                     double(c.sourceRect[1]));
        }
    }
    if (rainWetShown()) c.sourceClamp[2] = 1.0f;
    // 3.0.25-beta.5 (the seasons page's 5): the thaw's wet ground, its puddles - as the rain's
    if (seasonsShown() && effects_.seasonDrifts) c.sourceClamp[2] = std::max(c.sourceClamp[2], year_.wet);
    if (windShared()) {  // 2.5.5: the sand drifts the shared wind's way
        c.uiPixels[2] = windNow_.x;
        c.uiPixels[3] = windNow_.z;
    }
    c.sharpen = waterTime();
    // 3.0.25-beta.3: the trodden paths (as ao.cpp's) - t1 their cells, twin.y on, twin.w a cell's side;
    // 3.0.25-beta.4: twin.y the ways shown (groundWays), the winter's roads and paths too
    ID3D11ShaderResourceView* paths = nullptr;
    const int ways = groundWays();
    if (ways && uploadTrodden()) {
        paths = troddenSrv_;
        c.twin[1] = float(ways);
        c.twin[3] = trodden::kCellSide;
        c.sourceClamp[0] = float(troddenWidth_);
        c.sourceClamp[1] = float(troddenHeight_);
    }
    // 3.0.27-beta.51 (F87): the ground's own hold of the snow (core/snow_hold), t0
    const bool hold = snowHoldWanted() && uploadSnowHold();
    if (hold) tellSnowHold(*mapWorld_.snowHold(), c);
    // 3.0.25-beta.15 (as ao.cpp's): the roads, the roofs and the paths eased in from their cells' coming
    c.sourceClamp[3] = waysClock_.at(paths != nullptr, wallSeconds());
    // 3.0.25-beta.35 (as ao.cpp's): the winter's drifts (core snowdrifts) - holeX, holeY, holeH, holeZ, holeF, the
    // map's wind in holeG and holeUy, the way to the sun in fogColor
    if (c.sourceRect[0] > 0.0f) {
        const bool cells = (ways & 16) && paths != nullptr;
        const snowdrifts::Look d = snowdrifts::lookOf(
            cells && effects_.seasonSnowdrifts, cells && effects_.seasonDriftPosts, effects_.seasonSnowRipples,
            cells ? effects_.seasonRoadSnow : 0, effects_.seasonDriftHeight, c.sourceRect[0], snowdrifts::windOf(map_),
            effects_.seasonRoadRipples);
        // 3.0.25-beta.44 (as ao.cpp's): the ripples wait for the map's cells (holeH); the roads' too (holeUz)
        const float ripples = snowdrifts::ripplesNow(d.ripples, winterWays(), troddenFailed_, c.sourceClamp[3]);
        const float hole[8] = {d.walls, d.posts, ripples, d.road, d.windX, d.windZ, d.roadRipples, d.deep};
        std::copy(hole, hole + 8, c.hole);
        float toSun[3];
        if (mapSun(toSun)) {
            std::copy(toSun, toSun + 3, c.fogColor);
            c.fogColor[3] = 1.0f;
        }
        // 3.0.25-beta.36 (as ao.cpp's): told once the cells came, again when the parts on change; 3.0.25-beta.37:
        // waiting by the parts wanting them (groundWays 0 until the cells are made)
        const bool waiting = winterWays() && driftCells() && !troddenFailed_ && !cells;
        const int told = snowdrifts::toldOf(d, waiting, c.fogColor[3] > 0.0f);
        if (!waiting && told == 0) driftsTold_ = 0;
        if (told != 0 && (told != driftsTold_ || driftsToldFor_ != map_)) {
            driftsToldFor_ = map_;
            driftsTold_ = told;
            LOG_INFO("snowdrifts: on %s - by the walls %.2f, round the posts %.2f, ripples %.2f%s, the roads %s; "
                     "the wind toward x %.2f, z %.2f; the sun %s (Direct3D 11)",
                     map_.c_str(), double(d.walls), double(d.posts), double(d.ripples),
                     d.roadRipples > 0.0f ? " (on the roads too)" : "",
                     d.road == 1.0f ? "sunk" : d.road == 2.0f ? "with banks" : "as they were", double(d.windX),
                     double(d.windZ), c.fogColor[3] > 0.0f ? "the map's" : "not known (from above)");
        }
    }
    // 3.0.25-beta.41 (the owner 11.12 «да, ёлку оставь зелёной»): Lutie's tree left as the game paints it (its own
    // snow on its branches) - its trunk's foot in the world and its size in stage0.xy, stage1.xy as floats (the pass
    // reads no draw state; core holiday::crownAt its cone)
    float tree[4];
    if (c.sourceRect[0] > 0.0f &&
        holiday::treeInWorld(holiday::treeOn(map_, holidayTreeShown()), mapWorld_.axes(), tree)) {
        std::memcpy(&c.stage0[0], &tree[0], 4);
        std::memcpy(&c.stage0[1], &tree[1], 4);
        std::memcpy(&c.stage1[0], &tree[2], 4);
        std::memcpy(&c.stage1[1], &tree[3], 4);
        if (treeGreenToldFor_ != map_) {
            treeGreenToldFor_ = map_;
            LOG_INFO("snow: none on Lutie's tree on %s - its trunk's foot at %.1f, %.1f, %.1f in the world, its size "
                     "%.2f%s",
                     map_.c_str(), double(tree[0]), double(tree[2]), double(tree[1]), double(tree[3]),
                     " (Direct3D 11)");
        }
    }
    if (waysClock_.cameNow)
        LOG_INFO("living ground: %s's %s from now - the cells came %.1f s after the map showed (Direct3D 11)",
                 map_.c_str(), c.sourceRect[0] > 0.0f ? "roads, roofs and paths under the snow" : "trodden paths",
                 waysClock_.cameAfter);
    if (!groundLifeLogged_)
        LOG_INFO("living ground: on %s (%s%s%s%s, Direct3D 11), the snow %.2f%s%s%s", map_.c_str(),
                 c.twin[0] > 0.0f   ? "sand"
                 : c.twin[2] > 0.0f ? "damp walls"
                                    : "nothing of its own",
                 seasonsShown() ? ", the season" : "",
                 rainWetShown()             ? ", wet in the rain"
                 : c.sourceClamp[2] > 0.0f ? ", the thaw's wet ground"
                                            : "",
                 (ways & 1) && paths ? ", the trodden paths" : "", double(c.sourceRect[0]),
                 (ways & 2) && paths ? ", its roads packed" : "",
                 (ways & 4) && paths ? ", the paths trodden in it" : "",
                 (ways & 8) && paths ? ", the roofs white" : "");  // 3.0.25-beta.6
    groundLifeLogged_ = true;
    if (!copyScene()) return;
    const bool lit = c.sourceRect[0] > 0.0f;
    if (lit) {  // 3.0.28-beta.1
        Constants l{};
        l.scale = c.scale;
        l.uiPixels[0] = float(target_.width);
        l.uiPixels[1] = float(target_.height);
        l.uiPixels[2] = float(snowLight_[0].width);
        l.uiPixels[3] = float(snowLight_[0].height);
        maskPass(snowLightPs_[0], snowLight_[0], l, nullptr, nullptr, scene_.srv);
        maskPass(snowLightPs_[1], snowLight_[1], l, snowLight_[0].srv, nullptr);
        maskPass(snowLightPs_[2], snowLight_[2], l, snowLight_[0].srv, nullptr, nullptr, snowLight_[1].srv);
    }
    worldPass(groundLifePs_, c, 2, 1, depthSrv_, hold ? snowHoldSrv_ : nullptr, paths, nullptr,
              lit ? snowLight_[2].srv : nullptr);
}

// 3.0.25-beta.3: as Direct3D 12's uploadTrodden (ao.cpp) - the map's trodden paths onto the card once made
bool Renderer11::uploadTrodden() {
    const TroddenWorker::Made* m = trodden_.made();
    if (!m || m->texels.empty() || troddenFailed_) return false;
    const int w = m->mask.w, h = m->mask.h;
    if (!trodden_.fresh() && troddenData_ && w == troddenWidth_ && h == troddenHeight_) return true;
    if (m->texels.size() != size_t(w) * size_t(h) * 4) return false;  // 3.0.25-beta.35: four floats a cell
    if (!uploadCells(troddenData_, troddenSrv_, troddenWidth_, troddenHeight_, m->texels.data(), w, h,
                     "trodden paths")) {
        troddenFailed_ = true;  // not tried again
        return false;
    }
    trodden_.uploaded();
    LOG_INFO("trodden paths: %s's %dx%d cells on the card (Direct3D 11)", map_.c_str(), w, h);
    return true;
}

// 3.0.27-beta.51: as Direct3D 12's (ao.cpp)
bool Renderer11::uploadSnowHold() {
    const snowhold::Map* m = mapWorld_.snowHold();
    if (!m || snowHoldFailed_) return false;
    if (snowHoldData_ && snowHoldKey_ == mapWorld_.snowHoldKey()) return true;
    if (m->texels.size() != size_t(m->stride) * size_t(m->rows) * 4) return false;
    if (!uploadCells(snowHoldData_, snowHoldSrv_, snowHoldWidth_, snowHoldHeight_, m->texels.data(), m->stride,
                     m->rows, "snow hold")) {
        snowHoldFailed_ = true;
        return false;
    }
    snowHoldKey_ = mapWorld_.snowHoldKey();
    LOG_INFO("snow: %s's ground's hold of it on the card, %dx%d cells, the land's past it %dx%d (Direct3D 11)",
             map_.c_str(), m->width, m->height, m->landWidth, m->landHeight);
    return true;
}

bool Renderer11::uploadCells(ID3D11Texture2D*& data, ID3D11ShaderResourceView*& srv, int& width, int& height,
                             const float* texels, int w, int h, const char* what) {
    if (!data || w != width || h != height) {
        drop(srv);
        drop(data);
        D3D11_TEXTURE2D_DESC d{};
        d.Width = UINT(w);
        d.Height = UINT(h);
        d.MipLevels = d.ArraySize = 1;
        d.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
        d.SampleDesc.Count = 1;
        d.Usage = D3D11_USAGE_DEFAULT;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        if (FAILED(device_->CreateTexture2D(&d, nullptr, &data)) ||
            FAILED(device_->CreateShaderResourceView(data, nullptr, &srv))) {
            drop(srv);
            drop(data);
            LOG_ERROR("%s: no video memory for %s's %dx%d cells (Direct3D 11) - none drawn", what, map_.c_str(), w, h);
            return false;
        }
        width = w;
        height = h;
    }
    ctx_->UpdateSubresource(data, 0, nullptr, texels, UINT(w) * 16, 0);
    return true;
}

// 2.6.8: as Direct3D 12's uploadTrample (ao.cpp) - the steps' hold on the blades made into its grid and texture
bool Renderer11::uploadTrample() {
    if (trampleFailed_) return false;
    trample::build(footTracker_.steps(), waterTime(), stepLife(), trample_);
    if (trample_.texels.empty()) return false;
    constexpr UINT side = UINT(trample::Grid::kSide);
    if (!trampleData_) {
        D3D11_TEXTURE2D_DESC d{};
        d.Width = d.Height = side;
        d.MipLevels = d.ArraySize = 1;
        d.Format = DXGI_FORMAT_R8G8B8A8_SNORM;
        d.SampleDesc.Count = 1;
        d.Usage = D3D11_USAGE_DEFAULT;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        if (FAILED(device_->CreateTexture2D(&d, nullptr, &trampleData_)) ||
            FAILED(device_->CreateShaderResourceView(trampleData_, nullptr, &trampleSrv_))) {
            drop(trampleData_);
            trampleFailed_ = true;  // not tried again
            LOG_ERROR("grass: no memory for the steps' grid (Direct3D 11): the blades stand where steps were");
            return false;
        }
    }
    ctx_->UpdateSubresource(trampleData_, 0, nullptr, trample_.texels.data(), side * 4, 0);
    return true;
}

// 2.5.4: as Direct3D 12's applyGrass (ao.cpp) - grass_ps from the picture's copy and its depth, blended over; the
// steps bend it (t1: 2.6.8 their hold's grid, uploadTrample), the map's ground only (t5, its cells' heights from the
// last frame).
// 3.0.19-beta.37 (the owner: «сделай»): as Direct3D 12's applyGrass3d (ao.cpp) - the 3D view's grass, blades in the
// world round the eye, a triangle each (grass3d_vs reads the picture's copy t2, its depth t3, the steps t1, the
// ground's cells t5), over the world by their alpha
void Renderer11::applyGrass3d() {
    EffectSpan span(*this, kTimeGrass11);
    grass3dDone_ = true;
    if (!grass3dWanted() || !target_.texture || !depthViews()) return;
    // 3.0.27-beta.79 (F188, Direct3D 12's applyGrass3d): a new map's first picture, none of its ground known yet
    if (!ground_cells::known(groundCells_) || !copyScene()) return;
    const grass3d::Grid grid = grass3d::gridFor(effects_.grassThin);
    const camera::Projection proj = camera::projectionFor(gameWidth_, gameHeight_);
    Constants c{};
    const float pv[6] = {proj.f0, proj.f1, proj.cx, proj.cy, proj.nearZ, proj.farZ};
    std::copy(pv, pv + 6, c.projection);
    std::copy(viewToWorld_, viewToWorld_ + 12, c.reproject);
    const int w = target_.width, ht = target_.height;
    c.targetSize[0] = float(w);
    c.targetSize[1] = float(ht);
    c.scale = float(scale_);
    c.uiPixels[0] = float(w);
    c.uiPixels[1] = float(ht);
    c.uiPixels[3] = waterLevelKnown_ ? waterTop_ + 0.05f : 1e9f;  // no blades under the water
    const bool held = uploadTrample();
    if (held) {
        c.footprint = 1.0f;
        c.fogColor[0] = trample_.originX;
        c.fogColor[1] = trample_.originZ;
        c.fogColor[2] = 1.0f / trample_.cell;
        c.fogColor[3] = float(trample::Grid::kSide);
    }
    c.fogEnable = effects_.anime && effects_.animeLeaves ? 1u : 0u;  // 3.0.29-beta.10: grass_ps, meadow_ps
    c.twin[0] = float(grid.side);
    c.twin[1] = grid.step;
    // 3.0.20-beta.27: grass_ps's flowers (as Direct3D 12's applyGrass3d); 3.0.20-beta.29 every half unit's root
    c.twin[2] = float(std::clamp(effects_.grassAmount, 0, 100)) / 100.0f;
    c.twin[3] = float(grid.rings);  // 3.0.20-beta.25
    if (effects_.flowers && place_.flowers >= 0) c.uiPixels[2] = 0.12f;
    c.sharpen = waterTime();
    if (windShared()) {
        c.sourceRect[2] = windNow_.x * windNow_.strength;
        c.sourceRect[3] = windNow_.z * windNow_.strength;
    }
    const ground_cells::Grid& g = groundCells_;  // the map's own ground (as applyGrass's)
    if (!groundCellsData_) {  // applyGrass makes it - not drawn in the 3D view
        D3D11_TEXTURE2D_DESC d{};
        d.Width = d.Height = UINT(ground_cells::kMostSide);
        d.MipLevels = d.ArraySize = 1;
        d.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;  // 3.0.24-beta.120: the corners too (ground_cells::packed)
        d.SampleDesc.Count = 1;
        d.Usage = D3D11_USAGE_DEFAULT;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        if (FAILED(device_->CreateTexture2D(&d, nullptr, &groundCellsData_)) ||
            FAILED(device_->CreateShaderResourceView(groundCellsData_, nullptr, &groundCellsSrv_)))
            drop(groundCellsData_);
    }
    if (groundCellsSrv_ && !groundCellsUp_) {
        const D3D11_BOX box{0, 0, 0, UINT(g.width), UINT(g.height), 1};
        const std::vector<float> cellsPacked = ground_cells::packed(g);
        ctx_->UpdateSubresource(groundCellsData_, 0, &box, cellsPacked.data(), UINT(g.width) * 4 * sizeof(float), 0);
        groundCellsUp_ = true;
    }
    ID3D11ShaderResourceView* cells = groundCellsUp_ ? groundCellsSrv_ : nullptr;
    if (cells) {
        c.sourceClamp[0] = g.originX;
        c.sourceClamp[1] = g.originZ;
        c.sourceClamp[2] = 1.0f / g.side;
        c.sourceClamp[3] = float(g.width) + 1024.0f * float(g.height);
    }
    if (!ensureGrassCard()) return;  // 3.0.24-beta.111: no cards' picture - no grass in the 3D view
    if (grass3dLogged_ != map_) {
        grass3dLogged_ = map_;
        LOG_INFO("3D grass: on %s - a meadow of cards: %u clumps round the eye in %d rings, %.1f apart at first (%.0f "
                 "in all), %u crossed cards a clump near and %u further off, each root found once a frame (%dx%d, "
                 "Direct3D 11)%s",
                 map_.c_str(), grid.clumps(), grid.rings, double(grid.step), double(grid.reach()),
                 grass3d::kCardsNear, grass3d::kCardsFar, grid.side, grid.side * grid.rings,
                 cells ? ", on the map's own ground" : "");
    }
    // 3.0.20-beta.47 (the meadow, as Direct3D 12's applyGrass3d): the roots first, each once - a texel of their
    // picture (four floats); then the tufts from it
    if (grass3dRoots_.width != grid.side || grass3dRoots_.height != grid.side * grid.rings) {
        dropTarget(grass3dRoots_);
        dropTarget(grass3dRootsLast_);  // 3.0.24-beta.108
        dropTarget(grass3dRootsNow_);  // 3.0.24-beta.110
        grass3dLastMap_.clear();
        if (!makeTarget(grass3dRoots_, grid.side, grid.side * grid.rings, DXGI_FORMAT_R32G32B32A32_FLOAT)) {
            LOG_ERROR("3D grass: no video memory for its roots at %dx%d - no grass in the 3D view (Direct3D 11)",
                      grid.side, grid.side * grid.rings);
            drop(grass3dRootsPs_);  // not tried again
            return;
        }
        // the last frame's and the frame's own beside it - none (no memory, no pass): the frame's own as before
        if (grass3dHoldPs_ &&
            (!makeTarget(grass3dRootsLast_, grid.side, grid.side * grid.rings, DXGI_FORMAT_R32G32B32A32_FLOAT) ||
             !makeTarget(grass3dRootsNow_, grid.side, grid.side * grid.rings, DXGI_FORMAT_R32G32B32A32_FLOAT))) {
            dropTarget(grass3dRootsLast_);
            dropTarget(grass3dRootsNow_);
        }
    }
    // 3.0.24-beta.108, 3.0.24-beta.110 (Direct3D 12's applyGrass3d): the frame's own roots, then held from frame to
    // frame (meadow_hold_ps; hole 0-1 the eye the last ones were found from, 2 one while they hold) - the two held
    // pictures swapped, the last frame's read, the other held into
    const float* eye = viewToWorld_ + 9;
    // 3.0.24-beta.127 (Direct3D 12's applyGrass3d): the grid's rings from camera::grassCentre, the eye's when not
    // known; hole 4-5
    float centre[3] = {eye[0], eye[1], eye[2]};
    camera::grassCentre(centre[0], centre[2]);
    c.hole[4] = centre[0];
    c.hole[5] = centre[2];
    const bool hold = grass3dHoldPs_ && grass3dRootsNow_.texture && grass3dRootsLast_.texture;
    bool history = false;
    if (hold) {
        std::swap(grass3dRoots_, grass3dRootsLast_);
        const float dx = centre[0] - grass3dLastEye_[0], dz = centre[2] - grass3dLastEye_[2];
        // 3.0.24-beta.122 (the owner: «надо режче мышку водить»): a flick of the view moves the eye past 25
        history = !grass3dLastMap_.empty() && grass3dLastMap_ == map_ && grass3dLastSide_ == grid.side &&
                  grass3dLastRings_ == grid.rings && grass3dLastStep_ == grid.step && dx * dx + dz * dz < 60.0f * 60.0f;
    }
    // 3.0.25-beta.4 (Direct3D 12's applyGrass3d): the winter's straw - sourceRect.x, t0 the map's cells, hole 6-7
    ID3D11ShaderResourceView* roots0 = nullptr;
    c.sourceRect[1] = autumnMeadow();  // 3.0.25-beta.7: the bright autumn's yellowing (the roots' pass's alone)
    if (const float winter = winterMeadow(); winter > 0.0f) {
        c.sourceRect[0] = winter;
        if (troddenMade() && uploadTrodden()) {
            roots0 = troddenSrv_;
            c.hole[6] = float(troddenWidth_);
            c.hole[7] = float(troddenHeight_);
        }
    }
    maskPass(grass3dRootsPs_, hold ? grass3dRootsNow_ : grass3dRoots_, c, roots0, depthSrv_, scene_.srv,
             held ? trampleSrv_ : nullptr, cells);
    if (hold) {
        c.hole[0] = grass3dLastEye_[0];
        c.hole[1] = grass3dLastEye_[2];
        c.hole[2] = history ? 1.0f : 0.0f;
        maskPass(grass3dHoldPs_, grass3dRoots_, c, grass3dRootsNow_.srv, nullptr, nullptr,
                 history ? grass3dRootsLast_.srv : grass3dRootsNow_.srv, nullptr);
        c.hole[0] = c.hole[1] = c.hole[2] = 0.0f;
        std::copy(centre, centre + 3, grass3dLastEye_);  // 3.0.24-beta.127: the centre's
        grass3dLastMap_ = map_;
        grass3dLastSide_ = grid.side;
        grass3dLastRings_ = grid.rings;
        grass3dLastStep_ = grid.step;
    }
    // 3.0.27-beta.79 (F190, Direct3D 12's applyGrass3d): the tufts' flowers in the map's colours, not the yellowing
    c.sourceRect[1] = float(std::max(place_.flowers, 0));
    targetBound_ = false;  // the next draw binds the target, the viewport and the game's shaders again
    ID3D11ShaderResourceView* none[6] = {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
    ctx_->PSSetShaderResources(0, 6, none);
    ctx_->OMSetRenderTargets(1, &target_.rtv, nullptr);
    const D3D11_VIEWPORT vp{0.0f, 0.0f, float(w), float(ht), 0.0f, 1.0f};
    ctx_->RSSetViewports(1, &vp);
    const D3D11_RECT whole{0, 0, w, ht};
    ctx_->RSSetScissorRects(1, &whole);
    setConstants(c);
    ctx_->OMSetDepthStencilState(depthState(false, false, d3d7::CMP_ALWAYS), 0);
    ctx_->RSSetState(rasterState(d3d7::CULL_NONE));
    ctx_->IASetInputLayout(nullptr);
    ctx_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx_->VSSetShader(grass3dVs_, nullptr, 0);
    ctx_->VSSetConstantBuffers(0, 1, &constants_);
    ctx_->PSSetConstantBuffers(0, 1, &constants_);
    passSamplers();
    ctx_->PSSetSamplers(1, 1, &grassCardSampler_);  // 3.0.24-beta.111: the cards' picture with its mips
    ID3D11ShaderResourceView* views[6] = {grass3dRoots_.srv, grassCardSrv_, scene_.srv, depthSrv_, nullptr, nullptr};
    (void)cells;
    // 3.0.24-beta.124 (the owner: «мигает ... надо режче мышку водить»): the nearest blade each pixel shows first
    // (meadow_near_ps into its own picture, blend MIN), then only it laid there (meadow_ps, t5, holeZ 1) - the overlaps
    // no longer by the rows' order, which turned with the view
    if (grass3dNearestPs_ && ensureGrass3dNearest(w, ht)) {
        const float farAway[4] = {1e6f, 0.0f, 0.0f, 0.0f};
        ctx_->ClearRenderTargetView(grass3dNearest_.rtv, farAway);
        ctx_->OMSetRenderTargets(1, &grass3dNearest_.rtv, nullptr);
        ctx_->OMSetBlendState(nearestBlend_, nullptr, 0xFFFFFFFF);
        ctx_->PSSetShader(grass3dNearestPs_, nullptr, 0);
        ctx_->VSSetShaderResources(0, 6, views);
        ctx_->PSSetShaderResources(0, 6, views);
        ctx_->Draw(grid.vertices(), 0);
        ctx_->PSSetShaderResources(0, 6, none);
        ctx_->OMSetRenderTargets(1, &target_.rtv, nullptr);
        views[5] = grass3dNearest_.srv;
        c.hole[3] = 1.0f;
        setConstants(c);
    }
    ctx_->OMSetBlendState(blendState(true, d3d7::BLEND_SRCALPHA, d3d7::BLEND_INVSRCALPHA,
                                     D3D11_COLOR_WRITE_ENABLE_RED | D3D11_COLOR_WRITE_ENABLE_GREEN |
                                         D3D11_COLOR_WRITE_ENABLE_BLUE),
                          nullptr, 0xFFFFFFFF);
    ctx_->PSSetShader(grass3dPs_, nullptr, 0);
    ctx_->VSSetShaderResources(0, 6, views);  // the clumps from their roots' picture; the picture's depth hides them
    ctx_->PSSetShaderResources(0, 6, views);
    ctx_->Draw(grid.vertices(), 0);
    ctx_->PSSetShaderResources(0, 6, none);
    ctx_->VSSetShaderResources(0, 6, none);
}

// 3.0.24-beta.124 (Direct3D 12's ensureGrass3dNearest): the nearest blade's picture (R32_FLOAT, the target's size)
// and its blend (MIN); false when they cannot be made - the blades laid by their order as before (logged once)
bool Renderer11::ensureGrass3dNearest(int w, int h) {
    if (grass3dNearestFailed_) return false;
    if (!nearestBlend_) {
        D3D11_BLEND_DESC d{};
        D3D11_RENDER_TARGET_BLEND_DESC& b = d.RenderTarget[0];
        b.BlendEnable = TRUE;
        b.SrcBlend = b.DestBlend = D3D11_BLEND_ONE;
        b.BlendOp = D3D11_BLEND_OP_MIN;
        b.SrcBlendAlpha = b.DestBlendAlpha = D3D11_BLEND_ONE;
        b.BlendOpAlpha = D3D11_BLEND_OP_MIN;
        b.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_RED;
        if (FAILED(device_->CreateBlendState(&d, &nearestBlend_))) {
            nearestBlend_ = nullptr;
            grass3dNearestFailed_ = true;
            LOG_ERROR("3D grass (Direct3D 11): the nearest blade's blend failed - laid by their order as before");
            return false;
        }
    }
    if (grass3dNearest_.texture && grass3dNearest_.width == w && grass3dNearest_.height == h) return true;
    dropTarget(grass3dNearest_);
    if (!makeTarget(grass3dNearest_, w, h, DXGI_FORMAT_R32_FLOAT)) {
        grass3dNearestFailed_ = true;
        LOG_ERROR("3D grass (Direct3D 11): no memory for the nearest blade's picture at %dx%d - laid by their order",
                  w, h);
        return false;
    }
    LOG_INFO("3D grass (Direct3D 11): the nearest blade a pixel shows found first (%dx%d)", w, h);
    return true;
}

// 3.0.24-beta.111 (Direct3D 12's ensureGrassCard): the cards' picture (core grass_card) with its mips and its sampler,
// made once; false when they cannot be made (logged once: no grass in the 3D view)
bool Renderer11::ensureGrassCard() {
    if (grassCard_ && grassCardSrv_ && grassCardSampler_) return true;
    if (grassCardFailed_) return false;
    const std::vector<grass_card::Level> levels = grass_card::make();
    D3D11_TEXTURE2D_DESC d{};
    d.Width = UINT(levels[0].width);
    d.Height = UINT(levels[0].height);
    d.MipLevels = UINT(levels.size());
    d.ArraySize = 1;
    d.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    d.SampleDesc.Count = 1;
    d.Usage = D3D11_USAGE_IMMUTABLE;
    d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    std::vector<D3D11_SUBRESOURCE_DATA> data(levels.size());
    for (size_t k = 0; k < levels.size(); ++k) {
        data[k].pSysMem = levels[k].rgba.data();
        data[k].SysMemPitch = UINT(levels[k].width) * 4u;
    }
    D3D11_SAMPLER_DESC s{};
    s.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    s.AddressU = s.AddressV = s.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    s.MaxAnisotropy = 1;
    s.ComparisonFunc = D3D11_COMPARISON_NEVER;
    s.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(device_->CreateTexture2D(&d, data.data(), &grassCard_)) ||
        FAILED(device_->CreateShaderResourceView(grassCard_, nullptr, &grassCardSrv_)) ||
        FAILED(device_->CreateSamplerState(&s, &grassCardSampler_))) {
        drop(grassCardSampler_);
        drop(grassCardSrv_);
        drop(grassCard_);
        grassCardFailed_ = true;  // not tried again
        LOG_ERROR("3D grass: no video memory for its cards' picture - no grass in the 3D view (Direct3D 11)");
        return false;
    }
    LOG_INFO("3D grass: the cards' picture %dx%d, %zu levels (Direct3D 11)", levels[0].width, levels[0].height,
             levels.size());
    return true;
}

void Renderer11::applyGrass() {
    EffectSpan span(*this, kTimeGrass11);  // 2.5.9
    grassDone_ = true;
    if (!grassWanted() || !target_.texture || !depthViews()) return;
    const camera::Projection proj = camera::projectionFor(gameWidth_, gameHeight_);
    Constants c{};
    const float pv[6] = {proj.f0, proj.f1, proj.cx, proj.cy, proj.nearZ, proj.farZ};
    std::copy(pv, pv + 6, c.projection);
    std::copy(viewToWorld_, viewToWorld_ + 12, c.reproject);
    const float k = float(scale_);
    c.scale = k;
    c.uiPixels[0] = float(target_.width);
    c.uiPixels[1] = float(target_.height);
    const bool held = uploadTrample();  // 2.6.8: the steps' hold read from its grid, not each step at every pixel
    if (held) {
        c.footprint = 1.0f;
        c.fogColor[0] = trample_.originX;
        c.fogColor[1] = trample_.originZ;
        c.fogColor[2] = 1.0f / trample_.cell;
        c.fogColor[3] = float(trample::Grid::kSide);
    }
    // 2.6.8: Direct3D 11 is a weak card's (an HD 6570's grass cost 22 ms, R-9K2F6E): the roots on every second row
    // only - each blade still found, the search half as long
    c.uiPixels[2] = 2.0f;
    c.uiPixels[3] = waterLevelKnown_ ? waterTop_ + 0.05f : 1e9f;  // 2.7.2: no blades under the water (grass_ps)
    c.twin[0] = std::clamp(std::round(1.6f * proj.f0 * k / 350.0f), 4.0f, 16.0f);  // Classic+'s longest blade
    c.twin[1] = 0.65f * float(std::clamp(effects_.grassAmount, 0, 100)) / 100.0f;
    c.fogEnable = effects_.anime && effects_.animeLeaves ? 1u : 0u;  // 3.0.29-beta.10: grass_ps, meadow_ps
    c.sharpen = waterTime();
    if (effects_.flowers && place_.flowers >= 0) {  // flowers among the blades, in the patches only
        c.twin[2] = 0.12f;
        c.sourceRect[1] = float(place_.flowers);
    }
    const int minute = effects_.dayNow >= 0 ? effects_.dayNow : living::localMinute();  // 2.6.11
    if (effects_.dew) c.twin[3] = living::dew(minute) * (1.0f - float(std::clamp(effects_.nightNow, 0, 100)) / 100.0f);
    if (windShared()) {  // 2.5.5: the shared wind's way times its strength
        c.sourceRect[2] = windNow_.x * windNow_.strength;
        c.sourceRect[3] = windNow_.z * windNow_.strength;
    }
    // The map's ground only: the cells' grid (sourceClamp), their heights (t5) - uploaded once a frame
    const ground_cells::Grid& g = groundCells_;
    const bool grid = ground_cells::known(g);
    if (grid && !groundCellsData_) {
        D3D11_TEXTURE2D_DESC d{};
        d.Width = d.Height = UINT(ground_cells::kMostSide);
        d.MipLevels = d.ArraySize = 1;
        d.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;  // 3.0.24-beta.120: the corners too (ground_cells::packed)
        d.SampleDesc.Count = 1;
        d.Usage = D3D11_USAGE_DEFAULT;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        if (FAILED(device_->CreateTexture2D(&d, nullptr, &groundCellsData_)) ||
            FAILED(device_->CreateShaderResourceView(groundCellsData_, nullptr, &groundCellsSrv_))) {
            drop(groundCellsData_);
            LOG_ERROR("grass: no memory for the ground's heights (Direct3D 11): on every green pixel");
        }
    }
    if (grid && groundCellsSrv_ && !groundCellsUp_) {
        const D3D11_BOX box{0, 0, 0, UINT(g.width), UINT(g.height), 1};
        const std::vector<float> cellsPacked = ground_cells::packed(g);
        ctx_->UpdateSubresource(groundCellsData_, 0, &box, cellsPacked.data(), UINT(g.width) * 4 * sizeof(float), 0);
        groundCellsUp_ = true;
    }
    if (grid && groundCellsUp_) {
        c.sourceClamp[0] = g.originX;
        c.sourceClamp[1] = g.originZ;
        c.sourceClamp[2] = 1.0f / g.side;
        c.sourceClamp[3] = float(g.width) + 1024.0f * float(g.height);
    }
    ID3D11ShaderResourceView* cells = grid && groundCellsUp_ ? groundCellsSrv_ : nullptr;
    // 3.0.5-beta.12 (the grass 10 ms of a Radeon 610M's frame): first where a blade's root can stand at all - each
    // pixel once (grass_mask_ps); grass_ps reads it (t0) before anything else of a root
    // 3.0.5-beta.16: half as tall - the roots on every second row only (uiPixels.z 2), its row j the picture's 2j.
    // 3.0.5-beta.20: under its rows the picture's 8 x 8 tiles that can reach a marked root (grass_near_ps)
    bool masked = false;
    const int maskHeight = (target_.height + 1) / 2;
    const int tilesWide = (target_.width + 7) / 8, tilesHigh = (target_.height + 7) / 8;
    if (grassMaskPs_ && grassTilesPs_ && grassNearPs_ && copyScene()) {
        if (grassMask_.width != target_.width || grassMask_.height != maskHeight + tilesHigh) {
            dropTarget(grassMask_);
            dropTarget(grassTiles_);
            if (!makeTarget(grassMask_, target_.width, maskHeight + tilesHigh, DXGI_FORMAT_R8_UNORM) ||
                !makeTarget(grassTiles_, tilesWide, tilesHigh, DXGI_FORMAT_R8_UNORM)) {
                LOG_ERROR("grass: no video memory for its mask (Direct3D 11) - no grass");
                grassMaskPs_ = nullptr;  // not tried again
            }
        }
        if (grassMaskPs_) {
            pmark("grass's roots");  // 3.0.5-beta.16: [debug] profile's own span - the mask apart from the blades
            const D3D11_RECT roots{0, 0, target_.width, maskHeight};
            maskPass(grassMaskPs_, grassMask_, c, nullptr, depthSrv_, scene_.srv, nullptr, cells, &roots);
            // the tiles with a marked root, then each tile's reach: below within the longest blade, aside within
            // the sway at its most (grass_ps: its wave, the steps' lean, the shared wind's)
            Constants tc = c;
            const float wind = std::hypot(c.sourceRect[2], c.sourceRect[3]);
            const float sway = std::ceil((0.75f + 0.35f * wind) * c.twin[0]) + 1.0f;
            tc.reproject[0] = std::ceil(sway / 8.0f);
            tc.reproject[1] = std::floor((7.0f + sway) / 8.0f);
            tc.reproject[2] = std::floor((7.0f + c.twin[0]) / 8.0f);
            tc.reproject[3] = float(maskHeight);
            maskPass(grassTilesPs_, grassTiles_, tc, grassMask_.srv, nullptr);
            const D3D11_RECT reach{0, maskHeight, tilesWide, maskHeight + tilesHigh};
            maskPass(grassNearPs_, grassMask_, tc, grassTiles_.srv, nullptr, nullptr, nullptr, nullptr, &reach);
            c.sourceRect[0] = 1.0f;
            masked = true;
        }
    }
    pmark(effectName11(kTimeGrass11));
    if (!masked) return;  // 3.0.5-beta.17: grass_ps takes its roots from the mask alone
    if (!grassLogged_)
        LOG_INFO("grass: on %s, blades up to %.0f pixels%s, their roots on every second row%s (Direct3D 11)",
                 map_.c_str(), c.twin[0], cells ? ", on the map's ground only" : "",
                 (", the roots that can be one marked first at " + std::to_string(grassMask_.width) + "x" +
                  std::to_string(grassMask_.height)).c_str());
    grassLogged_ = true;
    // copy 2: the picture's copy the mask was made from (made above), not made again
    worldPass(grassPs_, c, 2, 1, depthSrv_, grassMask_.srv, held ? trampleSrv_ : nullptr, nullptr, cells);
}

// 3.0.18-beta.252 (R-9UNG8S): the halls' floors (MapWorld::insideAt) out of the grass's ground, once known
void Renderer11::dropHalls() {
    // 3.0.20-beta.46 (R-HGTAKK): nor on the cells whose own texture is not green, where known (ground.cpp's)
    if (mapWorld_.bareKnown())
        ground_cells::dropWhere(groundCells_, [this](float x, float z) { return mapWorld_.bareAt(x, z); });
    // 3.0.25-beta.3 ([effects] trodden_grass): nor on the trodden paths' middles, thinned unevenly at their edges
    if (effects_.troddenGrass && grass_)
        if (const TroddenWorker::Made* t = trodden_.made())
            ground_cells::dropWhere(groundCells_, [t](float x, float z) { return trodden::thinned(t->mask, x, z); });
    if (!mapWorld_.hallsKnown()) return;
    const size_t n =
        ground_cells::dropWhere(groundCells_, [this](float x, float z) { return mapWorld_.insideAt(x, z); });
    if (n == 0 || hallsLogged_) return;
    hallsLogged_ = true;
    LOG_INFO("grass: none on %s's halls' floors (their textures of the game's «inside» folders, a carpet, tiles) - %u "
             "of the %dx%d cells about the camera (Direct3D 11)", map_.c_str(), unsigned(n), groundCells_.width,
             groundCells_.height);
}

// 2.5.4 (critters.cpp noteCrown): a tree's leaves drawn - its crown in the world, for the leaves falling from it
void Renderer11::noteCrown(const FrameRecord& rec, const DrawCmd& d) {
    if (!cameraValid_ || frameCrowns_.size() >= 32) return;
    const std::vector<uint8_t>& v = rec.vertexBytes();
    const size_t stride = FrameRecord::stride(d.fvf);
    float x0 = 1e30f, y0 = 1e30f, x1 = -1e30f, y1 = -1e30f, rhw = 0.0f;
    uint32_t n = 0;
    for (uint32_t i = 0; i < d.vertexCount && d.vertexOffset + (i + 1) * stride <= v.size(); ++i, ++n) {
        float xyzw[4];
        std::memcpy(xyzw, v.data() + d.vertexOffset + i * stride, sizeof xyzw);
        x0 = std::min(x0, xyzw[0]);
        y0 = std::min(y0, xyzw[1]);
        x1 = std::max(x1, xyzw[0]);
        y1 = std::max(y1, xyzw[1]);
        rhw += xyzw[3];
    }
    if (!n || rhw <= 0.0f || x1 - x0 < 8.0f) return;
    rhw /= float(n);
    const camera::Projection p = camera::projectionFor(gameWidth_, gameHeight_);
    const float* m = viewToWorld_;
    const float vz = 1.0f / rhw, vx = ((x0 + x1) * 0.5f - p.cx) * vz / p.f0, vy = ((y0 + y1) * 0.5f - p.cy) * vz / p.f1;
    critters::Crown crown;
    crown.centre = critters::Point{vx * m[0] + vy * m[3] + vz * m[6] + m[9], vx * m[1] + vy * m[4] + vz * m[7] + m[10],
                                   vx * m[2] + vy * m[5] + vz * m[8] + m[11]};
    crown.radius = std::clamp((x1 - x0) * 0.5f * vz / p.f0, 1.0f, 12.0f);
    frameCrowns_.push_back(crown);
}

// 2.5.4: as Direct3D 12's applyCritters (critters.cpp) - the creatures moved on about the player (the point the
// camera looks at), turned to the screen into four texels each (t1) and drawn as quads by critters_vs, premultiplied
// over the picture, hidden by its depth (t3).
void Renderer11::applyCritters() {
    std::vector<critters::Crown> crowns;
    crowns.swap(frameCrowns_);
    std::vector<critters::Point> fires;
    fires.swap(critterFires_);
    std::vector<torch::Flame> flames;  // 2.6.12: the game's own, the torches off (noteCritterFlame)
    flames.swap(critterFlames_);
    const critters::Switches on = critterSwitches();
    if (!crittersVs_ || !crittersPs_ || !on.any() || !cameraValid_ || !target_.texture || !depthViews()) return;
    const float now = waterTime();
    critters::Frame f;
    f.flyingSize = camera::wideView() ? critters::kFlyingWide : 1.0f;  // 3.0.20-beta.48 (as Direct3D 12's)
    f.now = double(now);
    f.dt = crittersTime_ > 0.0f ? std::clamp(now - crittersTime_, 0.0f, 0.1f) : 0.0f;
    crittersTime_ = now;
    const float* m = viewToWorld_;
    const camera::Projection proj = camera::projectionFor(gameWidth_, gameHeight_);
    for (const torch::Flame& fl : flames) {
        critters::Point at;
        if (fires.size() < 32 && critters::fireOf(fl, proj, m, at)) fires.push_back(at);
    }
    float stands[3];  // 3.0.27-beta.45: the player's own place (critters.cpp)
    if (camera::characterPlace(m, cameraTargetZ_, stands)) {
        f.centre = critters::Point{stands[0], stands[1], stands[2]};
        f.centreKnown = true;
    } else {  // else the feet nearest the middle of the screen (the view's z axis)
        float nearest = 1e30f;
        for (const map::Point& p : frameFeet_) {
            const float x = p.x - m[9], y = p.y - m[10], z = p.z - m[11];
            const float along = x * m[6] + y * m[7] + z * m[8];
            const float off = x * x + y * y + z * z - along * along;
            if (along > 0.0f && off < nearest) {
                nearest = off;
                f.centre = critters::Point{p.x, p.y, p.z};
                f.centreKnown = true;
            }
        }
    }
    if (!f.centreKnown) return;
    float best = 1e30f;
    for (const map::Point& p : frameFeet_) {  // the player's feet: the ground's height there
        f.feet.push_back(critters::Point{p.x, p.y, p.z});
        const float dist = std::hypot(p.x - f.centre.x, p.z - f.centre.z);
        if (dist < best && dist < 6.0f) {
            best = dist;
            f.centre.y = p.y;
        }
    }
    // 3.0.25-beta.43 (critters.cpp applyCritters): a step where the map's own ground lies over its water (the file's)
    // by more than a unit splashes nothing - told three times a map when its height noted would have
    const rsw::World* rw = mapWorld_.world();
    const map::Axes axes = mapWorld_.axes();
    const bool fileWater = rw && rw->waterKnown && axes.known();
    const float fileLevel = fileWater ? float(axes.y) * rw->waterLevel : 0.0f;
    for (const footsteps::Step& s : footTracker_.steps()) {
        if (s.born <= crittersStepsSeen_) continue;
        float ground = 0.0f;
        const bool groundKnown = fileWater && mapWorld_.groundAt(s.x, s.z, ground);
        if (critters::dryGround(groundKnown, ground, fileWater, fileLevel)) {
            if (drySplashMap_ != map_) drySplashMap_ = map_, drySplashTold_ = 0;
            if (waterLevelKnown_ && critters::wades(s.y, waterLevel_) && drySplashTold_ < 3) {
                ++drySplashTold_;
                LOG_INFO("splashes: none from a step on dry ground on %s at %.0f,%.0f - its height noted %.1f, the "
                         "map's ground there %.1f, its water %.1f (the file's); the water's level noted %.1f "
                         "(Direct3D 11)",
                         map_.c_str(), s.x, s.z, s.y, ground, fileLevel, waterLevel_);
            }
            continue;
        }
        f.steps.push_back(critters::Point{s.x, s.y, s.z});
    }
    for (const footsteps::Step& s : footTracker_.steps()) crittersStepsSeen_ = std::max(crittersStepsSeen_, s.born);
    f.fires = std::move(fires);
    f.crowns = std::move(crowns);
    f.waterKnown = waterLevelKnown_;
    f.waterLevel = waterLevel_;
    const int minute = effects_.dayNow >= 0 ? effects_.dayNow : living::localMinute();  // 2.6.11
    f.day = living::daytime(minute);
    f.night = float(std::clamp(effects_.nightNow, 0, 100)) / 100.0f;
    critterWorld_.update(on, f);
    const std::vector<critters::Sprite>& all = critterWorld_.sprites();
    // 2.7.18 (critters.cpp): the fireflies in the grass light the ground under them - for the next lights' pass
    nightGlows_.clear();
    if (effects_.firefliesLight)
        for (const critters::Sprite& s : all)
            if (s.kind == critters::Firefly && s.p1 * s.alpha > 0.05f && nightGlows_.size() < 24)
                nightGlows_.push_back(NightGlow11{map::Point{s.at.x, s.at.y, s.at.z}, s.p1 * s.alpha});
    const bool shafts = effects_.underwater && place_.underwater;
    if (all.empty() && !shafts) return;
    if (!crittersData_) {
        D3D11_TEXTURE2D_DESC d{};
        d.Width = UINT(critters::kMaxSprites * 4);
        d.Height = 1;
        d.MipLevels = d.ArraySize = 1;
        d.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
        d.SampleDesc.Count = 1;
        d.Usage = D3D11_USAGE_DEFAULT;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        if (FAILED(device_->CreateTexture2D(&d, nullptr, &crittersData_)) ||
            FAILED(device_->CreateShaderResourceView(crittersData_, nullptr, &crittersDataSrv_))) {
            drop(crittersData_);
            LOG_ERROR("living creatures: no memory for their list (Direct3D 11): none");
            drop(crittersPs_);  // not tried again
            return;
        }
    }
    // The world back into the view: the inverse of viewToWorld's 3 x 3 (its rows the view's axes in the world).
    const float a = m[0], b = m[1], c3 = m[2], d = m[3], e = m[4], g = m[5], h = m[6], i = m[7], k = m[8];
    const float det = a * (e * k - g * i) - b * (d * k - g * h) + c3 * (d * i - e * h);
    if (std::fabs(det) < 1e-8f) return;
    const float inv[9] = {(e * k - g * i) / det, (c3 * i - b * k) / det, (b * g - c3 * e) / det,
                          (g * h - d * k) / det, (a * k - c3 * h) / det, (c3 * d - a * g) / det,
                          (d * i - e * h) / det, (b * h - a * i) / det, (a * e - b * d) / det};
    const float k0 = float(scale_);
    const auto toView = [&](const critters::Point& w, float out[3]) {
        const float x = w.x - m[9], y = w.y - m[10], z = w.z - m[11];
        out[0] = x * inv[0] + y * inv[3] + z * inv[6];
        out[1] = x * inv[1] + y * inv[4] + z * inv[7];
        out[2] = x * inv[2] + y * inv[5] + z * inv[8];
    };
    const auto toScreen = [&](const float v[3], float& sx, float& sy) {
        sx = (v[0] / v[2] * proj.f0 + proj.cx) * k0 + 0.5f;
        sy = (v[1] / v[2] * proj.f1 + proj.cy) * k0 + 0.5f;
    };
    const float squash = std::clamp(std::fabs(m[7]), 0.2f, 1.0f);  // a circle on the ground seen from the camera
    const int w = target_.width, ht = target_.height;
    static float data[critters::kMaxSprites * 4][4];
    std::memset(data, 0, sizeof data);
    size_t n = 0;
    float x0 = 1e30f, y0 = 1e30f, x1 = -1e30f, y1 = -1e30f;
    for (const critters::Sprite& s : all) {
        if (n >= critters::kMaxSprites) break;
        float v[3];
        toView(s.at, v);
        if (v[2] < proj.nearZ + 1.0f) continue;
        float sx, sy;
        toScreen(v, sx, sy);
        const float size = s.size * proj.f0 * k0 / v[2];
        if (sx < -4.0f * size || sy < -4.0f * size || sx > float(w) + 4.0f * size || sy > float(ht) + 4.0f * size)
            continue;
        float* t0 = data[4 * n];
        t0[0] = sx;
        t0[1] = sy;
        t0[2] = std::max(size, 1.0f);
        t0[3] = v[2];
        float* t1 = data[4 * n + 1];
        t1[0] = float(s.kind);
        t1[1] = s.p1;
        t1[2] = s.p2;
        t1[3] = s.alpha;
        float* t2 = data[4 * n + 2];
        if (s.headingX != 0.0f || s.headingZ != 0.0f) {  // the heading turned to the screen
            float tip[3];
            toView(critters::Point{s.at.x + s.headingX, s.at.y, s.at.z + s.headingZ}, tip);
            if (tip[2] > proj.nearZ) {
                float tx, ty;
                toScreen(tip, tx, ty);
                t2[0] = std::atan2(ty - sy, tx - sx);
            }
        }
        t2[1] = squash;
        if (s.kind == critters::Dragonfly && waterLevelKnown_) {  // over the water only: its point on the surface
            float q[3];
            toView(critters::Point{s.at.x, waterLevel_, s.at.z}, q);
            if (q[2] > proj.nearZ) {
                float* t3 = data[4 * n + 3];
                toScreen(q, t3[0], t3[1]);
                t3[2] = q[2];
                t3[3] = 1.0f;
            }
        }
        x0 = std::min(x0, sx - 3.0f * size);
        y0 = std::min(y0, sy - 3.0f * size);
        x1 = std::max(x1, sx + 3.0f * size);
        y1 = std::max(y1, sy + 3.0f * size);
        ++n;
    }
    if (shafts && n < critters::kMaxSprites) {  // the light from above under the sea, over the whole picture
        data[4 * n][2] = 1.0f;
        data[4 * n + 1][0] = 13.0f;
        data[4 * n + 1][3] = 1.0f;
        ++n;
    }
    if (!n) return;
    D3D11_RECT clip{0, 0, w, ht};
    if (!shafts) {
        clip.left = LONG(std::clamp(x0, 0.0f, float(w)));
        clip.top = LONG(std::clamp(y0, 0.0f, float(ht)));
        clip.right = LONG(std::clamp(x1 + 1.0f, 0.0f, float(w)));
        clip.bottom = LONG(std::clamp(y1 + 1.0f, 0.0f, float(ht)));
        if (clip.right <= clip.left || clip.bottom <= clip.top) return;
    }
    ctx_->UpdateSubresource(crittersData_, 0, nullptr, data, UINT(sizeof data), 0);
    Constants c{};
    const float pv[6] = {proj.f0, proj.f1, proj.cx, proj.cy, proj.nearZ, proj.farZ};
    std::copy(pv, pv + 6, c.projection);
    c.targetSize[0] = float(w);
    c.targetSize[1] = float(ht);
    c.scale = k0;
    c.uiPixels[0] = float(w);
    c.uiPixels[1] = float(ht);
    c.sharpen = now;
    c.twin[2] = 1.0f - 0.65f * f.night;  // the creatures' light
    if (!crittersLogged_) LOG_INFO("living creatures: on %s (Direct3D 11)", map_.c_str());
    crittersLogged_ = true;
    targetBound_ = false;  // the next draw binds the target, the viewport and the game's shaders again
    ID3D11ShaderResourceView* none[4] = {nullptr, nullptr, nullptr, nullptr};
    ctx_->PSSetShaderResources(0, 4, none);
    ctx_->OMSetRenderTargets(1, &target_.rtv, nullptr);
    const D3D11_VIEWPORT vp{0.0f, 0.0f, float(w), float(ht), 0.0f, 1.0f};
    ctx_->RSSetViewports(1, &vp);
    ctx_->RSSetScissorRects(1, &clip);
    setConstants(c);
    ctx_->OMSetBlendState(blendState(true, d3d7::BLEND_ONE, d3d7::BLEND_INVSRCALPHA,
                                     D3D11_COLOR_WRITE_ENABLE_RED | D3D11_COLOR_WRITE_ENABLE_GREEN |
                                         D3D11_COLOR_WRITE_ENABLE_BLUE),
                          nullptr, 0xFFFFFFFF);
    ctx_->OMSetDepthStencilState(depthState(false, false, d3d7::CMP_ALWAYS), 0);
    ctx_->RSSetState(rasterState(d3d7::CULL_NONE));
    ctx_->IASetInputLayout(nullptr);
    ctx_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx_->VSSetShader(crittersVs_, nullptr, 0);
    ctx_->PSSetShader(crittersPs_, nullptr, 0);
    ctx_->VSSetConstantBuffers(0, 1, &constants_);
    ctx_->PSSetConstantBuffers(0, 1, &constants_);
    passSamplers();
    ctx_->VSSetShaderResources(1, 1, &crittersDataSrv_);  // the vertex shader places the quads from the list
    ID3D11ShaderResourceView* views[4] = {nullptr, crittersDataSrv_, nullptr, depthSrv_};
    ctx_->PSSetShaderResources(0, 4, views);
    ctx_->Draw(UINT(6 * n), 0);
    ctx_->PSSetShaderResources(0, 4, none);
    ctx_->VSSetShaderResources(1, 1, none);
    const D3D11_RECT whole{0, 0, w, ht};
    ctx_->RSSetScissorRects(1, &whole);
}

// 2.5.5 (actor_shadows.cpp): the way to the map's light from its file, as the client turns it - when its axes are known
bool Renderer11::mapSun(float toSun[3]) const {
    const rsw::World* w = mapWorld_.world();
    const map::Axes axes = mapWorld_.axes();
    if (!w || !w->lightKnown || !axes.known()) return false;
    float way[3];  // 3.0.7-beta.4 (actor_shadows.cpp): as uaRO.exe turns the file's (rsw::lightWay)
    rsw::lightWay(w->lightLongitude, w->lightLatitude, way);
    toSun[0] = float(axes.x) * -way[0];
    toSun[1] = -way[1];
    toSun[2] = float(axes.z) * -way[2];
    return true;
}

float Renderer11::sunHeight() const {
    float toSun[3];
    if (!effects_.dayCycle && mapSun(toSun))
        return std::clamp(std::asin(std::clamp(-toSun[1], -1.0f, 1.0f)), 15.0f * 0.0174533f, 70.0f * 0.0174533f);
    const daylight::Light day = daylight::at(effects_.dayCycle ? effects_.dayNow : -1);
    return std::clamp(50.0f / day.length * 0.55f, 15.0f, 70.0f) * 0.0174533f;
}

void Renderer11::sunGround(float out[3]) const {
    float toSun[3];
    if (mapSun(toSun)) {
        const float len = std::sqrt(toSun[0] * toSun[0] + toSun[2] * toSun[2]);
        if (len > 1e-4f) {
            out[0] = -toSun[0] / len;
            out[1] = 0.0f;
            out[2] = -toSun[2] / len;
            return;
        }
    }
    const daylight::Light l = daylight::at(effects_.dayCycle ? effects_.dayNow : -1);
    const float len = std::max(std::sqrt(l.shadow[0] * l.shadow[0] + l.shadow[1] * l.shadow[1]), 1e-4f);
    out[0] = l.shadow[0] / len;
    out[1] = 0.0f;
    out[2] = l.shadow[1] / len;
}

void Renderer11::sunOnScreen(float out[2]) const {
    const daylight::Light l = daylight::at(effects_.dayCycle ? effects_.dayNow : -1);
    out[0] = l.shadow[0];
    out[1] = l.shadow[1];
    if (!cameraValid_) return;
    float g[3];
    sunGround(g);
    const float* m = viewToWorld_;
    const float sx = g[0] * m[0] + g[1] * m[1] + g[2] * m[2], sy = g[0] * m[3] + g[1] * m[4] + g[2] * m[5];
    const float len = std::sqrt(sx * sx + sy * sy);
    if (len < 1e-4f) return;
    out[0] = sx / len;
    out[1] = sy / len;
}

void Renderer11::spriteConstants(Constants& c, int gameWidth) const {  // 2.5.5 (sun_map.cpp)
    c.stage0[1] |= 1u << 28;
    float sun[2];
    sunOnScreen(sun);
    const float height = outdoors_ ? sunHeight() : 1.2f;
    c.twin[0] = -sun[0];
    c.twin[1] = -sun[1];
    c.twin[2] = std::sin(height) * 0.6f;
    const float night = float(std::clamp(effects_.nightNow, 0, 100)) / 100.0f;
    c.uiPixels[0] = float(std::clamp(effects_.spriteLightStrength, 0, 200)) / 100.0f;
    c.uiPixels[1] = outdoors_ ? 1.0f - 0.8f * night : 0.3f;
    c.uiPixels[2] = float(gameWidth);  // 2.6.3: its edge in the game's texels, also under an AI picture
}

// 2.5.5 (weather.cpp updateWind): the shared wind now and what it has carried since the last frame
void Renderer11::updateWind() {
    const float now = waterTime();
    float dt = windClock_ < 0.0f ? 0.0f : now - windClock_;
    if (dt < 0.0f) dt = 0.0f;
    windClock_ = now;
    windNow_ = wind::at(double(now));
    const float* m = viewToWorld_;
    const float axis = std::sqrt(m[0] * m[0] + m[2] * m[2]);
    windScreenX_ = cameraValid_ && axis > 1e-4f ? (windNow_.x * m[0] + windNow_.z * m[2]) / axis : 0.0f;
    const float s = windNow_.strength;
    weatherDrift_.advance(windScreenX_ * s * 60.0f, 0.0f, dt);
    if (windShared()) {  // 3.0.19-beta.40: the 3D view's weather blown in the world
        const float k = s * weather3d::kWindUnits * dt;
        weather3dDrift_[0] = std::fmod(weather3dDrift_[0] + windNow_.x * k, weather3d::kDriftRound);
        weather3dDrift_[1] = std::fmod(weather3dDrift_[1] + windNow_.z * k, weather3d::kDriftRound);
    }
}

// 2.5.5: as Direct3D 12's applyShafts (haze.cpp) - the light in the air about this frame's lights (the torches'
// pass's list, lightData_) and, under the open sky, rays from where the sky shows past the map's edge, added
void Renderer11::applyShafts() {
    EffectSpan span(*this, kTimeShafts11);
    shaftsDone_ = true;
    if (!shaftsPs_ || !halfOverPs_ || !effects_.shafts || effects_.shaftsStrength <= 0 || !cameraValid_ ||
        !target_.texture || !depthViews() || (shaftLights_ <= 0 && !(outdoors_ && effects_.skyRays)))
        return;
    const int w = target_.width, h = target_.height;
    const float user = float(std::clamp(effects_.shaftsStrength, 0, 200)) / 100.0f;
    const float night = float(std::clamp(effects_.nightNow, 0, 100)) / 100.0f;
    Constants c{};
    const camera::Projection proj = camera::projectionFor(gameWidth_, gameHeight_);
    const float pv[6] = {proj.f0, proj.f1, proj.cx, proj.cy, proj.nearZ, proj.farZ};
    std::copy(pv, pv + 6, c.projection);
    std::copy(viewToWorld_, viewToWorld_ + 12, c.reproject);
    c.scale = float(scale_);
    c.uiPixels[0] = float(w);
    c.uiPixels[1] = float(h);
    c.footprint = float(shaftLights_);
    c.twin[0] = 0.22f * user * (1.0f + 0.6f * night);  // the glow shows more in the dark
    c.twin[1] = outdoors_ && effects_.skyRays ? 0.5f * user * (1.0f - night) * (1.0f - overcastNow()) : 0.0f;
    float sun[2];
    sunOnScreen(sun);
    c.sourceRect[0] = float(w) * (0.5f - sun[0] * 1.6f);
    c.sourceRect[1] = float(h) * (0.5f - sun[1] * 1.6f);
    c.sourceRect[2] = 1.0f;
    c.twin[2] = float(skillAirFirst_);  // 2.7.36: the skills' lights, a third of the glow (haze.cpp)
    c.twin[3] = float(skillAirEnd_);
    if (camera::wideView()) {  // 3.0.27-beta.52: less of the rays before what is far (as Direct3D 12's)
        const float ends = std::max(camera::sightNow(), own_.ringDrawn ? ownMostDepth() : 0.0f);  // 3.0.29-beta.27
        const view3d::RaysFade fade = view3d::raysFade(own_.bend.k > 0.0f ? own_.bend.horizon : ends);
        c.hole[0] = fade.from;
        c.hole[1] = fade.to;
    }
    // 2.5.7: at half the size into a target of its own (a quarter of the rays' depth reads), added over smoothly
    const int hw = std::max(1, (w + 1) / 2), hh = std::max(1, (h + 1) / 2);
    if (shafts_.width != hw || shafts_.height != hh) {
        dropTarget(shafts_);
        if (!makeTarget(shafts_, hw, hh)) {
            LOG_ERROR("light in the air: no video memory at %dx%d (Direct3D 11): none", hw, hh);
            shaftsPs_ = nullptr;  // not tried again (the object stays until the end)
            return;
        }
    }
    c.sourceRect[3] = 2.0f;
    const float none[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    ctx_->ClearRenderTargetView(shafts_.rtv, none);
    maskPass(shaftsPs_, shafts_, c, nullptr, depthSrv_, nullptr, shaftLights_ > 0 ? lightDataSrv_ : nullptr);
    worldPass(halfOverPs_, c, 0, 3, nullptr, shafts_.srv);
}

float Renderer11::mapFadeNow() {
    if (!effects_.mapFade || fadeStart_ < 0.0f) return 1.0f;
    const float t = (waterTime() - fadeStart_) / 0.7f;
    return t >= 1.0f ? 1.0f : t <= 0.0f ? 0.0f : t * t * (3.0f - 2.0f * t);
}

// 2.5.2: as Direct3D 12's applyBloom (ao.cpp) - the bright parts at a quarter of the size (bloom_down_ps), blurred
// across and down twice (dof_blur_ps), added onto the picture with the map's fade
// (bloom_apply_ps, from the picture's copy).
void Renderer11::applyBloom() {
    EffectSpan span(*this, kTimeBloom11);
    bloomDone_ = true;
    if (!bloomWanted() || !target_.texture) return;
    const int w = target_.width, h = target_.height;
    const int qw = std::max(1, (w + 3) / 4), qh = std::max(1, (h + 3) / 4);
    for (Target& t : bloom_)
        if (t.width != qw || t.height != qh) {
            dropTarget(t);
            if (!makeTarget(t, qw, qh)) {
                LOG_ERROR("bloom: no video memory at %dx%d (Direct3D 11): it stays off", qw, qh);
                bloomApplyPs_ = nullptr;  // not tried again
                return;
            }
        }
    if (!copyScene()) return;
    Constants c{};
    c.uiPixels[0] = float(w);
    c.uiPixels[1] = float(h);
    c.uiPixels[2] = float(qw);
    c.uiPixels[3] = float(qh);
    c.footprint = 0.88f;  // the bright parts: over this
    const bool bloom = effects_.bloom && effects_.bloomStrength > 0;
    c.sharpen = bloom ? 0.6f * float(std::clamp(effects_.bloomStrength, 0, 200)) / 100.0f : 0.0f;
    c.twin[3] = mapFadeNow();
    if (bloom) {
        maskPass(bloomDownPs_, bloom_[0], c, nullptr, nullptr, scene_.srv);
        for (int k = 0; k < 4; ++k) {  // across, down, then again twice as wide
            const int i = k % 2;
            c.sourceRect[0] = i == 0 ? float(1 + k / 2) : 0.0f;
            c.sourceRect[1] = i == 0 ? 0.0f : float(1 + k / 2);
            maskPass(dofBlurPs_, bloom_[1 - i], c, bloom_[i].srv, nullptr);
        }
    }
    if (!bloomLogged_) LOG_INFO("bloom: %dx%d for the %dx%d picture (Direct3D 11)", qw, qh, w, h);
    bloomLogged_ = true;
    worldPass(bloomApplyPs_, c, 2, 0, nullptr, bloom ? bloom_[0].srv : nullptr);
}

// 3.0.29-beta.4: the world as if drawn, as Direct3D 12's applyAnime (ao.cpp)
void Renderer11::applyAnime() {
    EffectSpan span(*this, kTimeAnime11);
    animeDone_ = true;
    if (!target_.texture || !depthViews()) return;
    const int w = target_.width, h = target_.height;
    const int qw = (w + 3) / 4, qh = (h + 3) / 4;
    for (Target& t : anime_)
        if (t.width != qw || t.height != qh) {
            dropTarget(t);
            if (!makeTarget(t, qw, qh, DXGI_FORMAT_R16G16B16A16_FLOAT)) {
                LOG_ERROR("the anime world: no video memory at %dx%d (Direct3D 11): it stays off", w, h);
                animePs_ = nullptr;  // not tried again (the object stays until the end)
                return;
            }
        }
    if (!copyScene()) return;
    Constants c{};
    const camera::Projection proj = camera::projectionFor(gameWidth_, gameHeight_);
    const float pv[6] = {proj.f0, proj.f1, proj.cx, proj.cy, proj.nearZ, proj.farZ};
    std::copy(pv, pv + 6, c.projection);
    c.scale = float(scale_);
    c.uiPixels[0] = float(w);
    c.uiPixels[1] = float(h);
    c.sharpen = float(std::clamp(effects_.animeLines, 0, 100)) / 100.0f;
    c.twin[0] = std::clamp(float(h) / 1264.0f, 0.5f, 2.5f);
    c.twin[2] = camera::wideView() ? 1.0f : 0.0f;
    if (cameraValid_) {
        std::copy(viewToWorld_, viewToWorld_ + 12, c.reproject);
        float toSun[3];
        if (mapSun(toSun)) {
            const float len = std::sqrt(toSun[0] * toSun[0] + toSun[1] * toSun[1] + toSun[2] * toSun[2]);
            for (int k = 0; k < 3; ++k) c.sourceClamp[k] = toSun[k] / std::max(len, 1e-4f);
            c.sourceClamp[3] = 1.0f;
        }
    }
    c.hole[0] = waterTime();
    c.hole[1] = effects_.animeLeaves ? 1.0f : 0.0f;  // 3.0.29-beta.10
    for (int i = 0; i < 3; ++i) {
        c.twin[1] = float(i);
        c.targetSize[0] = float(qw);
        c.targetSize[1] = float(qh);
        maskPass(animeFlatPs_, anime_[i & 1], c, i ? anime_[1 - (i & 1)].srv : scene_.srv, depthSrv_);
    }
    c.twin[1] = outdoors_ ? 1.0f : 0.0f;
    c.hole[2] = overcastNow();  // 3.0.29-beta.18
    c.fogColor[3] = windowPics_.empty() ? 0.0f : windowsLit();  // 3.0.29-beta.40 (ao.cpp)
    if (!animeLogged_) LOG_INFO("the anime world: %dx%d (Direct3D 11)", w, h);
    animeLogged_ = true;
    worldPass(animePs_, c, 2, 0, depthSrv_, anime_[0].srv);
}

// 2.5.1: the soft shadows (ao_ps, ao_blur_ps, ao_apply_ps) as Direct3D 12's ao.cpp draws them - a mask at a half
// (a quarter of a big picture) of the size from the depth, blurred across and down, multiplied into the picture.
void Renderer11::applyAo() {
    EffectSpan span(*this, kTimeAo11);
    aoDone_ = true;
    if (!aoWanted() || !target_.texture || !depthViews()) return;
    const int w = target_.width, h = target_.height;
    const int div = w >= 3000 ? 4 : 2;
    const int aw = std::max(1, (w + div - 1) / div), ah = std::max(1, (h + div - 1) / div);
    for (Target& t : aoTarget_)
        if (t.width != aw || t.height != ah) {
            dropTarget(t);
            if (!makeTarget(t, aw, ah, DXGI_FORMAT_R8_UNORM)) {
                LOG_ERROR("shadows: no video memory for them at %dx%d (Direct3D 11)", aw, ah);
                aoApplyPs_ = nullptr;  // not tried again (the object stays until the end)
                return;
            }
        }
    if (aoDepth_.width != aw || aoDepth_.height != ah) {  // 3.0.5-beta.21: their pixels' view depths
        dropTarget(aoDepth_);
        if (!makeTarget(aoDepth_, aw, ah, DXGI_FORMAT_R32_FLOAT)) {
            LOG_ERROR("shadows: no video memory for their depths at %dx%d (Direct3D 11)", aw, ah);
            aoApplyPs_ = nullptr;
            return;
        }
    }
    Constants c{};
    const camera::Projection proj = camera::projectionFor(gameWidth_, gameHeight_);
    const float pv[6] = {proj.f0, proj.f1, proj.cx, proj.cy, proj.nearZ, proj.farZ};
    std::copy(pv, pv + 6, c.projection);
    c.scale = float(scale_);
    c.uiPixels[0] = float(w);
    c.uiPixels[1] = float(h);
    c.uiPixels[2] = float(aw);
    c.uiPixels[3] = float(ah);
    c.footprint = 1.5f + 7.5f * float(std::clamp(effects_.aoSize, 0, 100)) / 100.0f;  // world units
    c.sharpen = float(std::clamp(effects_.aoStrength, 0, 100)) / 100.0f;
    // 3.0.5-beta.21: each of their pixels' view depth once (ao_depth_ps), read by the shadows (t0) and the blur (t1)
    maskPass(aoDepthPs_, aoDepth_, c, nullptr, depthSrv_);
    maskPass(aoPs_, aoTarget_[0], c, aoDepth_.srv, depthSrv_);
    for (int i = 0; i < 2; ++i) {  // across, then down
        c.sourceRect[0] = i == 0 ? 1.0f : 0.0f;
        c.sourceRect[1] = i == 0 ? 0.0f : 1.0f;
        maskPass(aoBlurPs_, aoTarget_[1 - i], c, aoTarget_[i].srv, depthSrv_, nullptr, aoDepth_.srv);
    }
    if (!aoLogged_) LOG_INFO("shadows: %dx%d, from the depth of the %dx%d picture (Direct3D 11)", aw, ah, w, h);
    aoLogged_ = true;
    worldPass(aoApplyPs_, c, false, 2, nullptr, aoTarget_[0].srv);
}

// 2.5: the low mists (mist_ps) as Direct3D 12's applyMist (haze.cpp) - the morning's over the fields and the towns,
// a swamp's - at the ground's height at the character (2.6.8: the far haze and the dungeons' dark and fog gone).
void Renderer11::applyMist() {
    EffectSpan span(*this, kTimeMist11);
    mistDone_ = true;
    const living::Place place = living::placeOf(map_, outdoors_, season_ == trees::Season::Autumn);
    const int minute = effects_.dayNow >= 0 ? effects_.dayNow : living::localMinute();  // 2.6.11
    const float morning = effects_.morningFog && outdoors_ && !desert_ ? living::morningFog(minute) : 0.0f;
    const bool swampy = effects_.swamp && place.swamp;
    if (!mistPs_ || (morning <= 0.0f && !swampy) || !cameraValid_ || !target_.texture || !depthViews()) return;
    Constants c{};
    const camera::Projection proj = camera::projectionFor(gameWidth_, gameHeight_);
    const float pv[6] = {proj.f0, proj.f1, proj.cx, proj.cy, proj.nearZ, proj.farZ};
    std::copy(pv, pv + 6, c.projection);
    std::copy(viewToWorld_, viewToWorld_ + 12, c.reproject);
    c.scale = float(scale_);
    c.uiPixels[0] = float(target_.width);
    c.uiPixels[1] = float(target_.height);
    if (swampy) {  // 2.5.3 (haze.cpp 1.7): a swamp's mist, always
        static const float kMurk[3] = {0.62f, 0.68f, 0.55f};
        std::copy(kMurk, kMurk + 3, c.sourceRect);
        c.sourceRect[3] = 0.3f;
    }
    if (morning * 0.6f > c.sourceRect[3]) {  // the morning's, thicker
        static const float kMist[3] = {0.84f, 0.87f, 0.9f};
        std::copy(kMist, kMist + 3, c.sourceRect);
        c.sourceRect[3] = std::min(1.0f, morning * 0.6f);
    }
    float stands[3];  // 3.0.27-beta.45: the character's own place, not the 3D view's axis at its depth (haze.cpp)
    if (camera::characterPlace(viewToWorld_, cameraTargetZ_, stands)) {  // the low fog at the ground's height there
        c.sourceClamp[0] = stands[1];
        c.sourceClamp[1] = 1.0f;
    }
    c.sourceClamp[2] = waterLevel_;  // 3.0.27-beta.44: over the water on its face, not on its bed
    c.sourceClamp[3] = waterLevelKnown_ ? 1.0f : 0.0f;
    if (waterLevelKnown_ && own_.waterDrawn && own_.seaPast) {  // 3.0.29-beta.27 (haze.cpp's): over the sea past the
        c.sourceClamp[3] = 2.0f;                                // edges, no bed under it, at its own level
        seaLevelsTo(c.hole);
    }
    c.sharpen = waterTime();
    if (!mistLogged_)
        LOG_INFO("mists: %s over %s (Direct3D 11)", swampy ? "a swamp's" : "the morning's", map_.c_str());
    mistLogged_ = true;
    worldPass(mistPs_, c, false, 1, depthSrv_);
}

// 3.0.19-beta.6 (the 3D view; Direct3D 12's haze.cpp applySky3d): the sky where nothing is drawn, a haze to it over
// what is, by its distance - the game's camera from behind or the eyes sees past all the game ever drew
bool Renderer11::skySun(float toSun[3]) const {
    float way[3];
    if (!mapSun(way)) return false;
    view3d::skySun(effects_.dayCycle ? effects_.dayNow : -1, way, toSun);
    return true;
}

int Renderer11::skyPartsNow() const {
    // 3.0.20-beta.72: a map hung in the sky by its name; 3.0.29-beta.27: by its land, the sea past it, where read
    const OwnGround* own = mapWorld_.ownGround();
    const bool hung = view3d::hungMap(map_) || (own && own->outskirts.chunks.empty());
    const float grey = overcastNow();  // 3.0.29-beta.18: a rain's clouds - no first star through them
    return view3d::skyParts(effects_.skyStars, effects_.skyMoon, effects_.skyDawn,
                            view3d::rangesFor(effects_.skyRanges, outdoors_, hung, own && !own->seaFrame.empty(),
                                              place_.sand, place_.snow),
                            effects_.dayCycle) |  // 3.0.22-beta.15: the moon opposite the moving sun
           view3d::winterPart(winterSky()) |     // 3.0.25-beta.5: the winter's sky and land
           // 3.0.25-beta.46: the first star on its evening
           (grey > 0.0f ? view3d::overcastPart(grey) : firstStarPartNow()) |
           (effects_.anime ? view3d::kAnimeSkyPart : 0);
}

int Renderer11::waterSkyParts() const {  // 3.0.27-beta.59 (haze.cpp's): what the water mirrors of it
    const int parts = skyPartsNow();
    return horizonShown_ && horizonFade_ >= 0.5f ? view3d::withoutRanges(parts) : parts;
}

void Renderer11::applySky3d() {  // the haze over what is drawn, at the world's end
    sky3dDone_ = true;
    if (!skyFillDone_) skyPass(true);  // no blended draw this picture: the sky now
    skyPass(false);
}

// 3.0.20-beta.48: the sky where nothing is drawn (fill; before the world's blended draws) or the haze over what is
void Renderer11::skyPass(bool fill) {
    if (fill) skyFillDone_ = true;
    if (!sky3dPs_ || !sky3dHazePs_ || !camera::wideView() || !cameraValid_ || !target_.texture || !depthViews())
        return;
    if (fill) horizonFrame();  // 3.0.22-beta.11: the horizon's strip (3.0.24-beta.58: its next rows up)
    Constants c{};
    const camera::Projection proj = camera::projectionFor(gameWidth_, gameHeight_);
    const float pv[6] = {proj.f0, proj.f1, proj.cx, proj.cy, proj.nearZ, proj.farZ};
    std::copy(pv, pv + 6, c.projection);
    std::copy(viewToWorld_, viewToWorld_ + 12, c.reproject);
    c.scale = float(scale_);
    c.uiPixels[0] = float(target_.width);
    c.uiPixels[1] = float(target_.height);
    // 3.0.20-beta.49: the open sky's parts - stars, the moon, the dawn's glow (as Direct3D 12's)
    c.uiPixels[2] = float(skyPartsNow());  // 3.0.20-beta.72: and the far ranges
    const float night = float(std::clamp(effects_.nightNow, 0, 100)) / 100.0f;
    const bool vault = !outdoors_;
    const view3d::Sky sky = view3d::skyOf(night, vault, overcastNow(), weather::gloomy(map_));
    std::copy(sky.horizon, sky.horizon + 3, c.sourceRect);
    c.sourceRect[3] = view3d::hazeReach(sky.reach, camera::sightNow());  // 3.0.19-beta.24: whole at the sight
    if (own_.ringDrawn)  // 3.0.29-beta.27: at the end of what is drawn past it
        c.sourceRect[3] = std::max(c.sourceRect[3], ownMostDepth() - view3d::kHazeWholePast);
    if (const float storm = vault ? 0.0f : sandStormNow(); storm > 0.0f) {  // 3.0.22-beta.23: a sandstorm's air
        c.sourceRect[3] *= 1.0f - 0.75f * storm;
        const float sand[3] = {0.70f, 0.56f, 0.38f};
        for (int k = 0; k < 3; ++k) c.sourceRect[k] += (sand[k] - c.sourceRect[k]) * 0.85f * storm;
    } else if (const float blizzard = vault ? 0.0f : weatherNow().blizzard; blizzard > 0.0f) {
        // 3.0.25-beta.5 (the seasons page's 16): a blizzard's air - the sight short, the horizon the snow's
        c.sourceRect[3] *= 1.0f - 0.7f * blizzard;
        const float snow[3] = {0.80f, 0.83f, 0.87f};
        for (int k = 0; k < 3; ++k) c.sourceRect[k] += (snow[k] - c.sourceRect[k]) * 0.8f * blizzard;
    }
    float toSun[3] = {0.0f, 0.0f, 0.0f};
    if (!vault && skySun(toSun)) std::copy(toSun, toSun + 3, c.sourceClamp);  // 3.0.22-beta.15: by the clock
    if (!vault && frameFogSeen_) {  // 3.0.22-beta.19 (R-QB3SBW): the game's fog over the horizon
        for (int k = 0; k < 3; ++k)  // 3.0.29-beta.18: under a rain's clouds most of it their grey
            c.fogColor[k] = frameFog_[k] + (sky.horizon[k] - frameFog_[k]) * 0.65f * overcastNow();
        c.fogColor[3] = 1.0f;
    }
    c.twin[0] = night;
    c.twin[1] = vault ? 1.0f : 0.0f;
    if (!vault)  // 3.0.29-beta.27: no veil over the land where it bends under the horizon
        c.twin[2] = own_.bend.k > 0.0f && !effects_.view3dHaze && sandStormNow() <= 0.0f &&
                            weatherNow().blizzard <= 0.0f
                        ? 1.0f
                        : 0.0f;
    c.sharpen = waterTime();
    // 3.0.19-beta.32: as Direct3D 12's
    const int room = vault ? roomNow() : 0;  // 3.0.20-beta.57 (R-J3GKD9; as Direct3D 12's)
    ID3D11ShaderResourceView* vaultT = vault && (fill || room) ? vaultTexture() : nullptr;
    ID3D11ShaderResourceView* rockT = nullptr;  // 3.0.20-beta.54
    if (vaultT) {
        const map::Axes axes = mapWorld_.axes();
        c.footprint = 1.0f;
        c.fogColor[0] = vaultMap_.zoom;
        c.fogColor[1] = float(vaultMap_.width);
        c.fogColor[2] = float(vaultMap_.height);
        c.fogColor[3] = float(axes.y);
        c.twin[2] = float(axes.x);
        c.twin[3] = float(axes.z);
        // 3.0.19-beta.38 (R-S3NQBF): its rock by the map's own light (sourceClamp - no sun under a vault)
        const rsw::World* rw = mapWorld_.world();
        const float none[3] = {0, 0, 0};
        const bool lit = rw && rw->lightKnown;
        const float* ambient = rw ? rw->lightAmbient : none;
        const float* diffuse = rw ? rw->lightDiffuse : none;
        cave_vault::rockOf(lit, ambient, diffuse, c.sourceClamp);
        // 3.0.20-beta.52: a ceiling's height (0: a vault); 3.0.20-beta.57: over each room's floor - far over them here
        c.sourceClamp[3] = vaultMap_.perRoom ? 1e6f : vaultMap_.ceiling;
        if (vaultMap_.ceiling <= 0.0f) {  // 3.0.24-beta.11 (core/cave_look; as Direct3D 12's): Comodo's cave
            const cave_look::Look look =
                cave_look::forMap(map_, {effects_.caveRift, effects_.caveCrystals, effects_.caveGrotto});
            cave_look::pack(look, c.hole[7], c.uiPixels[3]);
            float sun[3] = {0.0f, 0.0f, 0.0f};  // 3.0.24-beta.13: the sun through the rift by the clock
            if ((look.parts & cave_look::kRift) && skySun(sun)) {
                std::memcpy(&c.stage0[0], &sun[0], 4);
                std::memcpy(&c.stage0[1], &sun[1], 4);
                std::memcpy(&c.stage1[0], &sun[2], 4);
            }
            if (look.on() && caveLookLogged_ != map_) {
                caveLookLogged_ = map_;
                LOG_INFO("3D sky: %s's cave - parts %u ([view3d] cave_rift, cave_crystals, cave_grotto; Direct3D 11)",
                         map_.c_str(), unsigned(look.parts));
            }
        }
        if (room && vaultMap_.ceiling > 0.0f) {  // 3.0.20-beta.57: the rooms a cell (t0), the player's
            if (ID3D11ShaderResourceView* roomsT = roomsTexture()) {
                rockT = roomsT;
                c.hole[6] = float(room);
            }
        }
        // 3.0.20-beta.54 (as Direct3D 12's): a ceiling in its walls' colour; a vault in the map's own rock
        if (vaultMap_.ceiling > 0.0f) {
            float walls[3];
            const bool known = mapWorld_.wallsColour(walls);
            cave_vault::ceilingColour(known, walls, lit, ambient, diffuse, c.sourceClamp);
        } else if (effects_.vaultRock && mapWorld_.vaultRock().known) {
            const MapWorld::VaultRock& rock = mapWorld_.vaultRock();
            float light[3];
            cave_vault::rockLight(lit, ambient, diffuse, light);
            rockT = vaultRockTexture();
            if (rockT) {
                std::copy(rock.mean, rock.mean + 3, c.hole);
                c.hole[3] = float(rock.patch.width);
                c.hole[4] = float(vaultRockLevels_);
                c.hole[5] = rock.texels;
                std::copy(light, light + 3, c.sourceClamp);
            } else {
                for (int k = 0; k < 3; ++k) c.sourceClamp[k] = std::clamp(rock.mean[k] * light[k], 0.04f, 0.9f);
            }
        }
    }
    if (fill && sky3dLogged_ != map_) {
        sky3dLogged_ = map_;
        LOG_INFO("3D sky: on %s - %s, the night %.2f (Direct3D 11, field of view %.0f)", map_.c_str(),
                 vault ? "a dark vault" : "the open sky", night, camera::fovNow());
    }
    ID3D11ShaderResourceView* t0 = rockT;
    ID3D11ShaderResourceView* t1 = vaultT;
    // 3.0.22-beta.11 (core/horizon): the region's land drawn by the card - under the open sky t0 and t1 are free
    if (!vault && horizonShown_) {
        t1 = horizon_[0].srv;
        t0 = horizon_[1].srv;
        c.uiPixels[2] = float(skyPartsNow() | view3d::kPanoramaPart);
        c.hole[0] = horizonFade_;
        c.hole[1] = own_ground::bendDip(own_.bend);  // 3.0.29-beta.27: its feet on the bent land
        c.hole[7] = float(effects_.waterReflections) / 100.0f;  // 3.0.27-beta.59: its sea's mirror (haze.cpp)
        skyNightTo(c, nightLookNow());  // 3.0.27-beta.52: its land in the light of the time
    }
    worldPass(fill ? sky3dPs_ : sky3dHazePs_, c, false, 1, depthSrv_, t0, t1);
}

// 3.0.24-beta.58 (the real horizon; as Direct3D 12's horizon.cpp): the baked strip's next rows copied in - a few
// megabytes a frame, the land's rows then the light's (core realhz::Show)
void Renderer11::horizonUploadRows() {
    const int w = horizonPending_.w;
    int layer = 0, row0 = 0, rows = 0;
    if (!horizonShow_.next(std::max(1, int((4u << 20) / (unsigned(w) * 4u))), layer, row0, rows)) return;
    const std::vector<uint8_t>& from = layer == 0 ? horizonPending_.land : horizonPending_.light;
    const D3D11_BOX box{0, UINT(row0), 0, UINT(w), UINT(row0 + rows), 1};
    ctx_->UpdateSubresource(horizon_[layer].texture, 0, &box, from.data() + size_t(row0) * size_t(w) * 4,
                            UINT(w) * 4, 0);
    horizonShow_.advance(rows, GetTickCount64());
    if (!horizonShow_.uploading) {
        LOG_INFO("horizon: %s - shown (%s, %dx%d; Direct3D 11)", horizonPending_.ask.map.c_str(),
                 horizonPending_.real ? "its neighbours" : "its climate", horizonPending_.w, horizonPending_.h);
        horizonPending_ = HorizonBaker::Result{};  // its rows are on the card
    }
}

// 3.0.24-beta.58: Direct3D 11's strip at the middle level (4096 x 384) - the CPU bakes it now, the card's weak level
// was its bake's cost
void Renderer11::horizonFrame() {
    horizonShown_ = false;
    if (horizonFailed_) return;
    const OwnGround* own = mapWorld_.ownGround();
    const bool hung = view3d::hungMap(map_) || (own && own->outskirts.chunks.empty());
    if (!horizon::wanted(effects_.skyPanorama, camera::wideView(), outdoors_, hung)) return;
    const ground_heights::Ground* g = mapWorld_.ground();
    if (!g || g->width <= 0 || g->height <= 0) return;  // the map's ground not read yet: its size not known
    const horizon::Level level = horizon::levelForCard(2);
    // 3.0.29-beta.27: the strip leaves out what is drawn past the edges
    const OwnGround* ring = ownShown();
    const float nearCut =
        ring ? std::max(0.0f, ring->nearReach - float(std::max(ring->width, ring->height)) * ring->zoom * 0.5f) : 0.0f;
    const HorizonBaker::Ask a =
        horizonAsk(map_, gameDir_, effects_.farLandmarks, effects_.worldSea, level, *g, mapWorld_.axes(),
                   mapWorld_.world(), nearCut, ring ? &ring->end : nullptr);
    horizonBaker_.ask(a);
    HorizonBaker::Result r;
    if (horizonBaker_.take(r)) {
        if (horizon_[0].width != r.w || horizon_[0].height != r.h || !horizon_[0].texture || !horizon_[1].texture) {
            for (Target& t : horizon_) dropTarget(t);
            if (!makeTarget(horizon_[0], r.w, r.h, DXGI_FORMAT_R8G8B8A8_UNORM) ||
                !makeTarget(horizon_[1], r.w, r.h, DXGI_FORMAT_R8G8B8A8_UNORM)) {
                horizonFailed_ = true;
                LOG_ERROR("horizon: no video memory for its strip at %dx%d - the far land stays away (Direct3D 11)",
                          r.w, r.h);
                return;
            }
        }
        horizonShow_.start(r.w, r.h, r.ask.text());
        horizonPending_ = std::move(r);
    }
    if (horizonShow_.uploading) horizonUploadRows();
    horizonFade_ = horizonShow_.fade(a.text(), GetTickCount64());
    horizonShown_ = horizonFade_ > 0.0f;
}

// 3.0.20-beta.57 (R-J3GKD9; haze.cpp's): the room the player stands in, 0 none; the rooms a cell on the card
int Renderer11::roomNow() const {
    const rooms::Map* rooms = mapWorld_.rooms();
    if (!rooms || rooms->count < 2 || !effects_.oneRoom3d || !effects_.ceiling3d || !cameraValid_ ||
        !mapWorld_.axes().known() || !cave_vault::ceilingFor(map_, outdoors_))
        return 0;
    const float* m = viewToWorld_;
    const float tz = cameraTargetZ_ > 0.0f ? cameraTargetZ_ : 0.0f;
    const map::Axes axes = mapWorld_.axes();
    return rooms::roomAt(*rooms, (tz * m[6] + m[9]) * float(axes.x), (tz * m[8] + m[11]) * float(axes.z));
}

bool Renderer11::inAnotherRoom(const FrameRecord& rec, const DrawCmd& d) {
    if (frameRoom_ < 0) frameRoom_ = camera::wideView() && !outdoors_ ? roomNow() : 0;
    const rooms::Map* rooms = mapWorld_.rooms();
    if (frameRoom_ <= 0 || !rooms) return false;
    const std::vector<uint8_t>& v = rec.vertexBytes();
    const size_t stride = FrameRecord::stride(d.fvf);
    const size_t looked = size_t(std::min<uint32_t>(d.vertexCount, 4)) * stride;
    if (!d.vertexCount || stride < 16 || d.vertexOffset + looked > v.size()) return false;
    const camera::Projection p = camera::projectionFor(gameWidth_, gameHeight_);
    const map::Axes axes = mapWorld_.axes();
    const int room = rooms::roomOfDraw(*rooms, v.data() + d.vertexOffset, stride, d.vertexCount, viewToWorld_, p.f0,
                                       p.f1, p.cx, p.cy, axes.x, axes.z);
    return room != 0 && room != frameRoom_;
}

ID3D11ShaderResourceView* Renderer11::roomsTexture() {
    const rooms::Map* rooms = mapWorld_.rooms();
    const uint64_t key = mapWorld_.laidKey();
    if (roomsFailed_ || !key || !rooms || rooms->width <= 0 || rooms->height <= 0 ||
        rooms->widened.size() < size_t(rooms->width) * size_t(rooms->height))
        return nullptr;
    if (key == roomsKey_ && roomsSrv_) return roomsSrv_;
    drop(roomsSrv_);
    drop(roomsMap_);
    roomsKey_ = 0;
    D3D11_TEXTURE2D_DESC d{};
    d.Width = UINT(rooms->width);
    d.Height = UINT(rooms->height);
    d.MipLevels = d.ArraySize = 1;
    d.Format = DXGI_FORMAT_R8_UNORM;
    d.SampleDesc.Count = 1;
    d.Usage = D3D11_USAGE_IMMUTABLE;
    d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA data{};
    data.pSysMem = rooms->widened.data();
    data.SysMemPitch = UINT(rooms->width);
    if (FAILED(device_->CreateTexture2D(&d, &data, &roomsMap_)) ||
        FAILED(device_->CreateShaderResourceView(roomsMap_, nullptr, &roomsSrv_))) {
        drop(roomsSrv_);
        drop(roomsMap_);
        roomsFailed_ = true;  // not tried again
        LOG_ERROR("3D sky: no memory for the map's rooms (Direct3D 11) - all of them drawn");
        return nullptr;
    }
    roomsKey_ = key;
    LOG_INFO("3D sky: on %s the room the player stands in drawn alone - %d rooms on the map ([view3d] one_room, "
             "Direct3D 11)", map_.c_str(), rooms->count);
    return roomsSrv_;
}

// 3.0.20-beta.54: the map's own rock's patch on the card, its levels too - once a map (haze.cpp's)
ID3D11ShaderResourceView* Renderer11::vaultRockTexture() {
    const MapWorld::VaultRock& rock = mapWorld_.vaultRock();
    const uint64_t key = mapWorld_.laidKey();
    if (vaultRockFailed_ || !key || rock.patch.levels.empty() || rock.patch.width <= 0) return nullptr;
    if (key == vaultRockKey_ && vaultRockSrv_) return vaultRockSrv_;
    drop(vaultRockSrv_);
    drop(vaultRock_);
    vaultRockKey_ = 0;
    const int side = rock.patch.width;
    std::vector<D3D11_SUBRESOURCE_DATA> data;  // the levels of the sizes the card expects
    while (data.size() < rock.patch.levels.size()) {
        const int size = std::max(side >> int(data.size()), 1);
        const std::vector<uint32_t>& level = rock.patch.levels[data.size()];
        if (level.size() != size_t(size) * size_t(size)) break;
        D3D11_SUBRESOURCE_DATA one{};
        one.pSysMem = level.data();
        one.SysMemPitch = UINT(size) * 4;
        data.push_back(one);
    }
    if (data.empty()) return nullptr;
    D3D11_TEXTURE2D_DESC d{};
    d.Width = d.Height = UINT(side);
    d.MipLevels = UINT(data.size());
    d.ArraySize = 1;
    d.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    d.SampleDesc.Count = 1;
    d.Usage = D3D11_USAGE_IMMUTABLE;
    d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(device_->CreateTexture2D(&d, data.data(), &vaultRock_)) ||
        FAILED(device_->CreateShaderResourceView(vaultRock_, nullptr, &vaultRockSrv_))) {
        drop(vaultRockSrv_);
        drop(vaultRock_);
        vaultRockFailed_ = true;  // not tried again
        LOG_ERROR("3D sky: no memory for the vault's rock (%dx%d, Direct3D 11) - the vault's own stone", side, side);
        return nullptr;
    }
    vaultRockKey_ = key;
    vaultRockLevels_ = int(data.size());
    LOG_INFO("3D sky: %s's vault in the map's own rock - a patch of %dx%d texels with %d levels, %.1f units of the "
             "world across, laid as a mosaic ([view3d] vault_rock, Direct3D 11)", map_.c_str(), side, side,
             vaultRockLevels_, double(float(side) / std::max(rock.texels, 1e-3f)));
    return vaultRockSrv_;
}

ID3D11ShaderResourceView* Renderer11::vaultTexture() {
    // 3.0.20-beta.52 (as Direct3D 12's): a dungeon's vault or, in a house or a hall, a ceiling
    const bool dungeon = cave_vault::forMap(map_);
    const bool wanted = dungeon ? effects_.caveVault
                                : effects_.ceiling3d && cave_vault::ceilingFor(map_, outdoors_);
    if (vaultFailed_ || !wanted) return nullptr;
    const uint64_t key = mapWorld_.laidKey();
    if (!key || !mapWorld_.ground()) return nullptr;
    if (key != vaultKey_) {
        vaultKey_ = key;
        vaultUploaded_ = false;
        size_t met = 0;  // 3.0.20-beta.46 (R-3T9MZC): down to the posts that reach its walls' height (haze.cpp's)
        if (!dungeon) {
            vaultMade_ = cave_vault::buildCeiling(*mapWorld_.ground(), mapWorld_.wallsHeight(), mapWorld_.rooms(),
                                                  vaultMap_);
            if (vaultMade_)
                LOG_INFO("3D sky: %s - a ceiling at %.0f over its floors %.0f (its walls' top %.0f, by its models "
                         "%.0f), %dx%d heights (Direct3D 11)", map_.c_str(), vaultMap_.ceiling, vaultMap_.floorLevel,
                         vaultMap_.wallTop, mapWorld_.wallsHeight(), vaultMap_.width, vaultMap_.height);
        } else {
            vaultMade_ = cave_vault::build(*mapWorld_.ground(), mapWorld_.posts(), vaultMap_, &met);
        }
        if (vaultMade_ && dungeon)
            LOG_INFO("3D sky: %s - a vault over its passages, its relief mirrored about its walls' top %.0f (its "
                     "floors %.0f), %dx%d heights %.1f apart; it comes down to %zu of the map's %zu posts (Direct3D "
                     "11)", map_.c_str(), vaultMap_.wallTop, vaultMap_.floorLevel, vaultMap_.width,
                     vaultMap_.height, double(vaultMap_.zoom), met, mapWorld_.posts().size());
    }
    if (!vaultMade_) return nullptr;
    if (!vaultUploaded_) {
        D3D11_TEXTURE2D_DESC was{};
        if (vaultData_) vaultData_->GetDesc(&was);
        if (!vaultData_ || int(was.Width) != vaultMap_.width || int(was.Height) != vaultMap_.height) {
            drop(vaultSrv_);
            drop(vaultData_);
            D3D11_TEXTURE2D_DESC d{};
            d.Width = UINT(vaultMap_.width);
            d.Height = UINT(vaultMap_.height);
            d.MipLevels = d.ArraySize = 1;
            d.Format = DXGI_FORMAT_R32_FLOAT;
            d.SampleDesc.Count = 1;
            d.Usage = D3D11_USAGE_DEFAULT;
            d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            if (FAILED(device_->CreateTexture2D(&d, nullptr, &vaultData_)) ||
                FAILED(device_->CreateShaderResourceView(vaultData_, nullptr, &vaultSrv_))) {
                drop(vaultSrv_);
                drop(vaultData_);
                vaultFailed_ = true;  // not tried again
                LOG_ERROR("3D sky: no memory for the vault's heights (Direct3D 11) - the dark sky in the dungeons");
                return nullptr;
            }
        }
        ctx_->UpdateSubresource(vaultData_, 0, nullptr, vaultMap_.up.data(), UINT(vaultMap_.width) * 4, 0);
        vaultUploaded_ = true;
    }
    return vaultSrv_;
}

// 2.5: the weather (weather_ps) as Direct3D 12's weather.cpp - the map's snow, rain, leaves or sand in three layers,
// or the motes (the pollen outdoors, the dust indoors); the shared wind and the lit dust stay Direct3D 12's.
float Renderer11::overcastNow() const {  // 3.0.29-beta.18 (Direct3D 12's)
    const bool wanted = effects_.overcast && effects_.weather && effects_.weatherAmount > 0 && outdoors_;
    return weather::overcast(wanted, weather_);
}

float Renderer11::sandStormNow() const {  // 3.0.22-beta.23 (Direct3D 12's)
    if (!effects_.sandstorm || !effects_.weather || effects_.weatherAmount <= 0 || weather_ != weather::Kind::Sand)
        return 0.0f;
    return weather::stormAt(wallSeconds());
}

void Renderer11::applyWeather() {
    EffectSpan span(*this, kTimeWeather11);
    weatherDone_ = true;
    // 3.0.25-beta.5 (the seasons page's 15, 16): the map's own weather, or the schedule's snow where the land's winter
    // lays snow (as much of it as has come), a heavy winter's blizzard in it
    const weather::Now sky = weatherNow();
    const bool own = sky.kind != weather::Kind::None;
    const bool snowShown = effects_.seasons && effects_.seasonSnow;  // 3.0.25-beta.9: no pollen over the snow
    const bool motes = !own && effects_.motes && effects_.motesAmount > 0 && !map_.empty() &&
                       (outdoors_ ? effects_.pollen && seasons::pollenIn(year_, snowShown) : effects_.indoorDust);
    if (!weatherPs_ || (!own && !motes) || !target_.texture) return;
    gradeNow();  // 3.0.5-beta.4: the colours put off meet the world before the weather, as before
    Constants c{};
    c.scale = float(scale_);
    c.uiPixels[0] = float(target_.width);
    c.uiPixels[1] = float(target_.height);
    c.twin[0] = float(int(sky.kind));
    c.footprint = float(std::clamp(effects_.weatherAmount, 0, 200)) / 100.0f * sky.amount;
    if (motes) {  // 0.70: kinds 5 (pollen) and 6 (dust); the pollen fewer at night
        const float night = float(std::clamp(effects_.nightNow, 0, 100)) / 100.0f;
        c.twin[0] = outdoors_ ? 5.0f : 6.0f;
        c.footprint = float(std::clamp(effects_.motesAmount, 0, 200)) / 100.0f;
        if (outdoors_) c.footprint *= 1.0f - 0.7f * night;
    }
    c.sharpen = waterTime();
    if (cameraValid_) {  // the camera's place along the view's own across and down, in game pixels nearby
        const camera::Projection proj = camera::projectionFor(gameWidth_, gameHeight_);
        const float* m = viewToWorld_;
        const float perUnit = proj.f0 / 250.0f;
        c.sourceRect[0] = (m[9] * m[0] + m[10] * m[1] + m[11] * m[2]) * perUnit;
        c.sourceRect[1] = (m[9] * m[3] + m[10] * m[4] + m[11] * m[5]) * perUnit;
    }
    // 3.0.22-beta.23 (Direct3D 12's): a sandstorm now and then - its air thick, its grains more
    if (const float storm = motes ? 0.0f : sandStormNow(); storm > 0.0f) {
        c.twin[2] = storm;
        c.footprint *= 1.0f + 3.0f * storm;
        if (!stormTold_) LOG_INFO("weather: a sandstorm over %s ([effects] sandstorm)", map_.c_str());
        stormTold_ = true;
    } else {
        stormTold_ = false;
    }
    // 3.0.25-beta.5 (item 16): a heavy winter's blizzard - its snow thick and fast on the wind (its white air after)
    if (sky.blizzard > 0.0f) {
        c.footprint *= 1.0f + 2.0f * sky.blizzard;
        if (!blizzardTold_) LOG_INFO("weather: a blizzard over %s ([effects] season_blizzard)", map_.c_str());
        blizzardTold_ = true;
    } else {
        blizzardTold_ = false;
    }
    if (own && sky.kind != weather_) {
        if (!snowfallTold_)
            LOG_INFO("weather: the winter's snowfall over %s ([effects] season_snowfall)", map_.c_str());
        snowfallTold_ = true;
    } else {
        snowfallTold_ = false;
    }
    // 3.0.5-beta.19: the particles as small quads, each layer's cells over the picture (weather_vs) - sand over the
    // whole picture as before (its air)
    const int kind = int(c.twin[0] + 0.5f);
    const bool quads = kind != int(weather::Kind::Sand) && weatherVs_ && weatherQuadPs_;
    // 3.0.19-beta.40: in the 3D view the particles in the world round the eye (core/weather3d) - sand's air as it is
    const weather3d::Field field = weather3d::fieldOf(kind, c.footprint);
    const bool inWorld = camera::wideView() && effects_.weather3d && cameraValid_ && field.count > 0 &&
                         weather3dVs_ && weather3dPs_ && depthViews() && copyScene();
    const weather::QuadCells cells =
        weather::quadCells(kind, float(target_.width) / c.scale, float(target_.height) / c.scale);
    const uint32_t particles = cells.count[0] + cells.count[1] + cells.count[2];
    if (!weatherLogged_)
        LOG_INFO("weather: %s over %s%s (Direct3D 11)",
                 motes ? (outdoors_ ? "pollen" : "dust")
                       : sky.kind == weather::Kind::Snow   ? "snow"
                         : sky.kind == weather::Kind::Rain ? "rain"
                         : sky.kind == weather::Kind::Leaves ? "leaves"
                                                             : "sand",
                 map_.c_str(), quads ? (", " + std::to_string(particles) + " cells' particles as quads").c_str() : "");
    weatherLogged_ = true;
    if (windShared()) {  // 2.5.5: blown along the screen by the shared wind
        c.sourceRect[2] = weatherDrift_.x;
        c.sourceRect[3] = windScreenX_ * windNow_.strength * 60.0f * (1.0f + 2.0f * sky.blizzard);
    }
    if (inWorld) {
        applyWeather3d(kind, field);
    } else if (quads) {
        c.reproject[0] = float(cells.count[0]);
        c.reproject[1] = float(cells.count[0] + cells.count[1]);
        for (int layer = 0; layer < 3; ++layer) c.reproject[2 + layer] = float(cells.across[layer]);
        targetBound_ = false;  // the next draw binds the target, the viewport and the game's shaders again
        ID3D11ShaderResourceView* none[4] = {nullptr, nullptr, nullptr, nullptr};
        ctx_->PSSetShaderResources(0, 4, none);
        ctx_->OMSetRenderTargets(1, &target_.rtv, nullptr);
        const D3D11_VIEWPORT vp{0.0f, 0.0f, float(target_.width), float(target_.height), 0.0f, 1.0f};
        ctx_->RSSetViewports(1, &vp);
        const D3D11_RECT all{0, 0, target_.width, target_.height};
        ctx_->RSSetScissorRects(1, &all);
        setConstants(c);
        ctx_->OMSetBlendState(blendState(true, d3d7::BLEND_SRCALPHA, d3d7::BLEND_INVSRCALPHA,
                                         D3D11_COLOR_WRITE_ENABLE_RED | D3D11_COLOR_WRITE_ENABLE_GREEN |
                                             D3D11_COLOR_WRITE_ENABLE_BLUE),
                              nullptr, 0xFFFFFFFF);
        ctx_->OMSetDepthStencilState(depthState(false, false, d3d7::CMP_ALWAYS), 0);
        ctx_->RSSetState(rasterState(d3d7::CULL_NONE));
        ctx_->IASetInputLayout(nullptr);
        ctx_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx_->VSSetShader(weatherVs_, nullptr, 0);
        ctx_->PSSetShader(weatherQuadPs_, nullptr, 0);
        ctx_->VSSetConstantBuffers(0, 1, &constants_);
        ctx_->PSSetConstantBuffers(0, 1, &constants_);
        passSamplers();
        ctx_->Draw(6 * particles, 0);
    } else {
        worldPass(weatherPs_, c, false, 1);
    }
    if (sky.blizzard > 0.0f) {  // 3.0.25-beta.5: the blizzard's white air over its snow (weather_ps's kind 7)
        Constants air = c;
        air.twin[0] = 7.0f;
        air.twin[2] = sky.blizzard;
        air.twin[3] = float(std::clamp(effects_.nightNow, 0, 100)) / 100.0f;  // dimmer by night
        worldPass(weatherPs_, air, false, 1);
    }
    // 2.5.3 (weather.cpp 0.64): the rain's splashes on the ground, where it is known (the camera read)
    if (motes || sky.kind != weather::Kind::Rain || !effects_.rainSplashes || !cameraValid_ || !splashPs_ ||
        !depthViews())
        return;
    const camera::Projection proj = camera::projectionFor(gameWidth_, gameHeight_);
    const float pv[6] = {proj.f0, proj.f1, proj.cx, proj.cy, proj.nearZ, proj.farZ};
    std::copy(pv, pv + 6, c.projection);
    std::copy(viewToWorld_, viewToWorld_ + 12, c.reproject);
    worldPass(splashPs_, c, 0, 1, depthSrv_);
}

// 3.0.19-beta.40: as Direct3D 12's applyWeather3d (weather.cpp) - the 3D view's weather, particles in the world round
// the eye (weather3d_vs reads the picture's copy t2 for the dust's light, weather3d_ps the depth t3), blended over
void Renderer11::applyWeather3d(int kind, const weather3d::Field& f) {
    const camera::Projection proj = camera::projectionFor(gameWidth_, gameHeight_);
    Constants c{};
    const float pv[6] = {proj.f0, proj.f1, proj.cx, proj.cy, proj.nearZ, proj.farZ};
    std::copy(pv, pv + 6, c.projection);
    std::copy(viewToWorld_, viewToWorld_ + 12, c.reproject);
    const int w = target_.width, ht = target_.height;
    c.targetSize[0] = float(w);
    c.targetSize[1] = float(ht);
    c.scale = float(scale_);
    c.uiPixels[0] = float(w);
    c.uiPixels[1] = float(ht);
    c.twin[0] = float(kind);
    c.twin[1] = f.side;
    c.twin[2] = f.high;
    c.twin[3] = f.half;
    c.sourceRect[0] = weather3dDrift_[0] * f.blown;
    c.sourceRect[1] = weather3dDrift_[1] * f.blown;
    c.sourceRect[2] = f.fall;
    c.sourceRect[3] = f.streak;
    if (windShared()) {  // the rain's slant: the wind's way, units a second
        c.fogColor[0] = windNow_.x * windNow_.strength * weather3d::kWindUnits * f.blown;
        c.fogColor[1] = windNow_.z * windNow_.strength * weather3d::kWindUnits * f.blown;
    }
    c.footprint = 1.0f;
    c.sharpen = waterTime();
    if (weather3dLogged_ != map_) {
        weather3dLogged_ = map_;
        LOG_INFO("3D weather: kind %d over %s - %u particles in the world round the eye (a box %.0f wide, %.0f high, "
                 "Direct3D 11)", kind, map_.c_str(), f.count, double(f.side), double(f.high));
    }
    targetBound_ = false;  // the next draw binds the target, the viewport and the game's shaders again
    ID3D11ShaderResourceView* none[4] = {nullptr, nullptr, nullptr, nullptr};
    ctx_->PSSetShaderResources(0, 4, none);
    ctx_->OMSetRenderTargets(1, &target_.rtv, nullptr);
    const D3D11_VIEWPORT vp{0.0f, 0.0f, float(w), float(ht), 0.0f, 1.0f};
    ctx_->RSSetViewports(1, &vp);
    const D3D11_RECT whole{0, 0, w, ht};
    ctx_->RSSetScissorRects(1, &whole);
    setConstants(c);
    ctx_->OMSetBlendState(blendState(true, d3d7::BLEND_SRCALPHA, d3d7::BLEND_INVSRCALPHA,
                                     D3D11_COLOR_WRITE_ENABLE_RED | D3D11_COLOR_WRITE_ENABLE_GREEN |
                                         D3D11_COLOR_WRITE_ENABLE_BLUE),
                          nullptr, 0xFFFFFFFF);
    ctx_->OMSetDepthStencilState(depthState(false, false, d3d7::CMP_ALWAYS), 0);
    ctx_->RSSetState(rasterState(d3d7::CULL_NONE));
    ctx_->IASetInputLayout(nullptr);
    ctx_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx_->VSSetShader(weather3dVs_, nullptr, 0);
    ctx_->PSSetShader(weather3dPs_, nullptr, 0);
    ctx_->VSSetConstantBuffers(0, 1, &constants_);
    ctx_->PSSetConstantBuffers(0, 1, &constants_);
    passSamplers();
    ID3D11ShaderResourceView* views[4] = {nullptr, nullptr, scene_.srv, depthSrv_};
    ctx_->VSSetShaderResources(0, 4, views);  // the dust's light under it
    ctx_->PSSetShaderResources(0, 4, views);  // the depth hides it
    ctx_->Draw(f.vertices(), 0);
    ctx_->PSSetShaderResources(0, 4, none);
    ctx_->VSSetShaderResources(0, 4, none);
}

// 3.0.19-beta.43 (R-XHRKGN, R-MMMP29): as Direct3D 12's (draw.cpp) - a draw's texture that is not there (let go, or
// never made) is drawn with the white one
void Renderer11::noteDrawnWhite(uint32_t id, int stage) {
    if (whiteTold_.size() >= 12 || std::find(whiteTold_.begin(), whiteTold_.end(), id) != whiteTold_.end()) return;
    whiteTold_.push_back(id);
    LOG_INFO("Direct3D 11: texture %u is not there - drawn white (stage %d)%s", id, stage,
             whiteTold_.size() == 12 ? "; no more of these told" : "");
}

void Renderer11::saveScreenshot(const std::string& path) {
    ID3D11Texture2D* back = nullptr;
    if (!swap_ || FAILED(swap_->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&back)))) return;
    D3D11_TEXTURE2D_DESC d{};
    back->GetDesc(&d);
    d.Usage = D3D11_USAGE_STAGING;
    d.BindFlags = 0;
    d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    d.MiscFlags = 0;
    ID3D11Texture2D* staging = nullptr;
    bool ok = false;
    if (SUCCEEDED(device_->CreateTexture2D(&d, nullptr, &staging))) {
        ctx_->CopyResource(staging, back);
        D3D11_MAPPED_SUBRESOURCE m{};
        if (SUCCEEDED(ctx_->Map(staging, 0, D3D11_MAP_READ, 0, &m))) {
            ok = shotspec::write(path, static_cast<const uint8_t*>(m.pData), int(d.Width), int(d.Height),
                                 m.RowPitch);  // 3.0.11-beta.273: a part too
            ctx_->Unmap(staging, 0);
        }
    }
    drop(staging);
    drop(back);
    if (ok)
        LOG_INFO("screenshot: %s (%ux%u)", path.c_str(), d.Width, d.Height);
    else
        LOG_ERROR("screenshot: %s could not be saved", path.c_str());
}

void Renderer11::finish() {
    if (ctx_) ctx_->Flush();
}

bool Renderer11::startAi(const std::string& gameDir, const AiSettings& settings) {
    if (ai_ || !device_) return ai_ != nullptr;
    IDXGIDevice* dxgi = nullptr;
    IDXGIAdapter* adapter = nullptr;
    if (SUCCEEDED(device_->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void**>(&dxgi))))
        dxgi->GetAdapter(&adapter);
    drop(dxgi);
    ai_ = new Ai11(device_, ctx_, adapter);
    drop(adapter);
    ai_->setIconSink(iconSink_, iconContext_);
    std::string error;
    if (!ai_->start(gameDir, settings, error)) {
        LOG_ERROR("AI textures: %s; they stay off", error.c_str());
        delete ai_;
        ai_ = nullptr;
        return false;
    }
    return true;
}

void Renderer11::setAiShown(uint8_t kinds, uint8_t sprites) {
    if (ai_) {
        ai_->shown = kinds != 0;
        ai_->kindsShown = kinds;
        ai_->spritesShown = sprites;
    }
}

void Renderer11::requestIcon(uint64_t key, int width, int height, const uint32_t* argb) {
    if (ai_) ai_->noteIcon(key, width, height, argb);
}

void Renderer11::setIconSink(Renderer::IconSink sink, void* context) {
    iconSink_ = sink;
    iconContext_ = context;
    if (ai_) ai_->setIconSink(sink, context);
}

void Renderer11::timeBegin() {
    if (!timing_ || untimed_) return;
    FrameTimes& f = times_[timeSlot_];
    if (!f.open) {  // the frame's first work
        if (!readTimes(timeSlot_, false)) {  // the slot's frame of 4 frames ago is still on the GPU
            untimed_ = true;
            return;
        }
        ctx_->Begin(f.disjoint);
        f.open = true;
        f.used = 0;
        f.effectBegun = f.effectEnded = 0;  // 0.89
    }
    if (f.inSpan || f.used + 2 > kStamps) return;  // no stamps left: timeEnd stretches the last span
    ctx_->End(f.stamps[f.used]);
    f.inSpan = true;
}

void Renderer11::timeEnd() {
    if (!timing_ || untimed_) return;
    FrameTimes& f = times_[timeSlot_];
    if (!f.open) return;
    if (f.inSpan) {
        ctx_->End(f.stamps[f.used + 1]);
        f.used += 2;
        f.inSpan = false;
    } else if (f.used >= 2) {
        ctx_->End(f.stamps[f.used - 1]);  // the last span ends here now
    }
}

void Renderer11::timeFrame() {
    if (!timing_) return;
    FrameTimes& f = times_[timeSlot_];
    if (!untimed_ && f.open) {
        if (f.inSpan) timeEnd();
        ctx_->End(f.disjoint);
        f.open = false;
        f.pending = true;
        timeSlot_ = (timeSlot_ + 1) % kTimedFrames;
    }
    untimed_ = false;
    const ULONGLONG now = GetTickCount64();
    if (!recentSince_) recentSince_ = now;
    if (now - recentSince_ >= 500 && recentFrames_) {  // 2.2.1: twice a second, for the frame counter
        static const char* const kPasses[kEffectTimes11] = {"actor_shadows", "lights", "night", "grade",
                                                             "mist", "weather", "ao", "bloom",
                                                             "steps", "heat", "shafts",
                                                             "glow", "water", "floor", "grass", "world",
                                                             "interface", "water_more", "ground_life",
                                                             "anime"};
        recent_.gpuMs = recentMs_ / recentFrames_;
        recent_.presentMs = recentPresentMs_ / recentFrames_;  // 3.0.19-beta.8 (core/present_watch)
        recentPresentMs_ = 0.0;
        static const double qpcPerMs = [] {  // 3.0.24-beta.36: the drawing's processor time a frame
            LARGE_INTEGER f;
            QueryPerformanceFrequency(&f);
            return double(f.QuadPart) / 1000.0;
        }();
        recent_.cpuMs = qpcPerMs > 0.0 ? double(recentCpuTicks_) / qpcPerMs / recentFrames_ : 0.0;
        recentCpuTicks_ = 0;
        recent_.loading = ai_ && ai_->pending() > 0;  // 3.0.6-beta.3: the AI textures' pictures of what is drawn
        recent_.effects.clear();
        for (int e = 0; e < kEffectTimes11; ++e) {
            // the effects' costs (keep_fps, the console) and the world's (2.5.16: keep_fps turns the world's
            // extras off when it is the world that is slow), not the interface's
            if (recentEffectMs_[e] > 0.0 && e != kTimeUi11)
                recent_.effects[kPasses[e]] = recentEffectMs_[e] / recentFrames_;
            recentEffectMs_[e] = 0.0;
        }
        ++recent_.serial;
        recentMs_ = 0.0;
        recentFrames_ = 0;
        recentSince_ = now;
    }
    if (!gpuSince_) gpuSince_ = now;
    if (now - gpuSince_ >= 30000) logGpu(now);
}

// A frame's spans summed into the count; false while its work is still on the GPU (wait: up to 0.1 s for it).
bool Renderer11::readTimes(UINT slot, bool wait) {
    FrameTimes& f = times_[slot];
    if (!f.pending) return true;
    D3D11_QUERY_DATA_TIMESTAMP_DISJOINT d{};
    HRESULT hr = ctx_->GetData(f.disjoint, &d, sizeof d, wait ? 0 : D3D11_ASYNC_GETDATA_DONOTFLUSH);
    for (int i = 0; wait && hr == S_FALSE && i < 100; ++i) {
        Sleep(1);
        hr = ctx_->GetData(f.disjoint, &d, sizeof d, 0);
    }
    if (hr == S_FALSE) return false;
    f.pending = false;
    if (FAILED(hr) || d.Disjoint || !d.Frequency) return true;  // the GPU's clock changed meanwhile: not counted
    UINT64 ticks = 0;
    for (UINT i = 0; i + 1 < f.used; i += 2) {
        UINT64 a = 0, b = 0;
        if (ctx_->GetData(f.stamps[i], &a, sizeof a, D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK ||
            ctx_->GetData(f.stamps[i + 1], &b, sizeof b, D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK)
            return true;
        if (b > a) ticks += b - a;
    }
    gpuMs_ += double(ticks) * 1000.0 / double(d.Frequency);
    ++gpuFrames_;
    recentMs_ += double(ticks) * 1000.0 / double(d.Frequency);  // 2.2.1
    ++recentFrames_;
    for (int e = 0; e < kEffectTimes11; ++e) {  // 0.89: the effects' own spans
        if (!(f.effectEnded >> e & 1)) continue;
        UINT64 a = 0, b = 0;
        if (ctx_->GetData(f.effect[e][0], &a, sizeof a, D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK &&
            ctx_->GetData(f.effect[e][1], &b, sizeof b, D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK && b > a) {
            const int into = e == kTimeWaterMore11 ? int(kTimeWater11) : e;  // 3.0.24-beta.53: the water's
            effectMs_[into] += double(b - a) * 1000.0 / double(d.Frequency);
            recentEffectMs_[into] += double(b - a) * 1000.0 / double(d.Frequency);
        }
    }
    return true;
}

// 2.5.15: the world's span from the frame's first world draw to its first interface draw (before: true there), the
// interface's from after the world's effects drawn at that draw (before: false) to the present - what the gathered
// draws so far did goes before each stamp; the world's effects fall between the two (their own spans tell them).
void Renderer11::timeDraws(bool ui, bool before) {
    if (!timing_ || untimed_) return;
    const FrameTimes& f = times_[timeSlot_];
    if (!f.open) return;
    const bool worldBegun = (f.effectBegun >> kTimeWorld11 & 1) != 0, uiBegun = (f.effectBegun >> kTimeUi11 & 1) != 0;
    if (!ui && !worldBegun && !uiBegun) {
        flushBatch();
        effectBegin(kTimeWorld11);
    } else if (ui && before && worldBegun && !(f.effectEnded >> kTimeWorld11 & 1)) {
        flushBatch();
        effectEnd(kTimeWorld11);
    } else if (ui && !before && !uiBegun) {
        flushBatch();
        effectBegin(kTimeUi11);
    }
}

void Renderer11::effectBegin(EffectTime11 e) {
    pmark(effectName11(e));  // 3.0.5-beta.2: [debug] profile's span
    if (!timing_ || untimed_) return;
    FrameTimes& f = times_[timeSlot_];
    if (!f.open || (f.effectBegun >> e & 1)) return;
    ctx_->End(f.effect[e][0]);
    f.effectBegun |= 1u << e;
}

void Renderer11::effectEnd(EffectTime11 e) {
    if (!timing_ || untimed_) return;
    FrameTimes& f = times_[timeSlot_];
    // 3.0.24-beta.53: the water's later runs' end written anew at each run's end (the last one's read)
    if (!f.open || !(f.effectBegun >> e & 1) || ((f.effectEnded >> e & 1) && e != kTimeWaterMore11)) return;
    ctx_->End(f.effect[e][1]);
    f.effectEnded |= 1u << e;
}

void Renderer11::logGpu(ULONGLONG now) {
    if (gpuFrames_ && gpuSince_) {
        LOG_INFO("GPU: %.2f ms of work a frame (%u frames in %.0f s)", gpuMs_ / gpuFrames_, gpuFrames_,
                 double(now - gpuSince_) / 1000.0);
        // 0.89: the effects one by one, as Direct3D 12's log has them
        static const char* const kNames[kEffectTimes11] = {"characters' shadows", "torches' light", "night",
                                                            "colour", "mists", "weather", "soft shadows",
                                                            "bloom", "footprints", "heat haze",
                                                            "light in the air",
                                                            "glow", "water's copies",
                                                            "floor reflections", "grass", "", "", "",
                                                            "living ground"};
        if (effectMs_[kTimeWorld11] > 0.0 || effectMs_[kTimeUi11] > 0.0)  // 2.5.15
            LOG_INFO("GPU: the game's world %.2f ms a frame (the effects drawn amid it too), its interface %.2f ms",
                     effectMs_[kTimeWorld11] / gpuFrames_, effectMs_[kTimeUi11] / gpuFrames_);
        std::string effects;
        for (int e = 0; e < kEffectTimes11; ++e) {
            if (effectMs_[e] <= 0.0 || drawsTimer(e)) continue;
            char part[64];
            std::snprintf(part, sizeof part, "%s%s %.2f ms", effects.empty() ? "" : ", ", kNames[e],
                          effectMs_[e] / gpuFrames_);
            effects += part;
        }
        if (!effects.empty()) LOG_INFO("GPU: effects a frame - %s", effects.c_str());
    }
    // 0.89: what the frames asked of the processor and the driver
    if (stats_.frames && gpuSince_) {
        LARGE_INTEGER freq;
        QueryPerformanceFrequency(&freq);
        const double n = double(stats_.frames), seconds = double(now - gpuSince_) / 1000.0;
        LOG_INFO("Direct3D 11: %.0f draws a frame in %.0f draw calls, %.0f calls to the driver (%.0f spared), %.2f "
                 "ms of the processor in drawing; the game's textures %llu made, %llu reused, %llu freed, %u alive "
                 "(%u MB kept for reuse); %.1f MB uploaded a second",
                 double(stats_.draws) / n, double(stats_.batches) / n, double(stats_.calls) / n,
                 double(stats_.spared) / n,
                 double(stats_.ticks) * 1000.0 / double(freq.QuadPart) / n,
                 static_cast<unsigned long long>(stats_.made), static_cast<unsigned long long>(stats_.reused),
                 static_cast<unsigned long long>(stats_.freed), static_cast<unsigned>(textures_.size()),
                 static_cast<unsigned>(pooledBytes_ >> 20),
                 seconds > 0 ? double(stats_.uploaded) / 1048576.0 / seconds : 0.0);
        if (stats_.kindFrames) {  // 3.0.20-beta.39 (the owner's «6,7,8,9», 9): as Direct3D 12's
            static const char* const kKindNames[6] = {"the interface", "the ground", "the world's solid",
                                                      "quads (sprites, items)", "effects", "other blended"};
            std::string kinds;
            const double timed = double(stats_.kindFrames);
            for (int k = 0; k < 6; ++k) {
                if (!stats_.kindDraws[k]) continue;
                char part[96];
                std::snprintf(part, sizeof part, "%s%s %.0f draws %.2f ms", kinds.empty() ? "" : ", ", kKindNames[k],
                              double(stats_.kindDraws[k]) / timed,
                              double(stats_.kindTicks[k]) * 1000.0 / double(freq.QuadPart) / timed);
                kinds += part;
            }
            if (!kinds.empty())
                LOG_INFO("Direct3D 11: the game's draws a frame by kind, the processor's time (every %llu-th picture "
                         "timed) - %s", static_cast<unsigned long long>(kKindEvery), kinds.c_str());
        }
        if (modelsDrawnFrames_)  // 3.0.20-beta.10
            LOG_INFO("Direct3D 11: the game's models drawn by us on the card in %llu pictures - %.0f faces a picture, "
                     "%.0f nodes (%.0f of them moving, by their matrices), %.1f of the frame's nodes unknown; %zu "
                     "nodes, %zu faces on the card",
                     static_cast<unsigned long long>(modelsDrawnFrames_),
                     double(modelsDrawnFaces_) / double(modelsDrawnFrames_),
                     double(modelsDrawnNodes_) / double(modelsDrawnFrames_),
                     double(modelsDrawnMoving_) / double(modelsDrawnFrames_),
                     double(modelsUnknown_) / double(modelsDrawnFrames_), modelCards_.nodes(),
                     size_t(modelCards_.faces()));
        modelsDrawnFrames_ = modelsDrawnFaces_ = modelsDrawnNodes_ = modelsUnknown_ = modelsDrawnMoving_ = 0;
        if (laterQueued_ || laterAtOnce_)  // 3.0.20-beta.20
            LOG_INFO("Direct3D 11: %llu whole textures of the game's looked at after their upload (%zu waiting, "
                     "%.1f MB), %llu at once (the queue full); %.2f ms at most a picture on them",
                     static_cast<unsigned long long>(laterQueued_), laterLooks_.size(),
                     double(laterLooks_.bytes()) / 1048576.0, static_cast<unsigned long long>(laterAtOnce_),
                     laterMostMs_);
        laterQueued_ = laterAtOnce_ = 0;
        laterMostMs_ = 0;
        // 3.0.19-beta.43 (R-XHRKGN): the ground's draws by their textures - told while any went WHITE (3.0.22-beta.10:
        // the light map's stage too, core/ground_light.hpp)
        if (groundlight::white(stats_.ground))
            LOG_INFO("Direct3D 11: the ground's draws a frame, some drawn WHITE - %s",
                     groundlight::text(stats_.ground, n).c_str());
    }
    stats_ = Stats{};
    for (double& ms : effectMs_) ms = 0.0;
    gpuMs_ = 0.0;
    gpuFrames_ = 0;
    gpuSince_ = now;
}

const char* Renderer11::effectName11(int e) {
    static const char* const kNames[kEffectTimes11] = {"characters' shadows", "torches' light", "night",
                                                        "colour", "mists", "weather", "soft shadows",
                                                        "bloom", "footprints", "heat haze",
                                                        "light in the air", "glow", "water's copies",
                                                        "floor reflections", "grass", "the game's world",
                                                        "the game's interface", "water's later draws",
                                                        "living ground"};
    return e >= 0 && e < kEffectTimes11 ? kNames[e] : "?";
}

// 3.0.5-beta.2: the gathered draws before it go to the card first, so that they fall into the span they belong to
void Renderer11::pmark(const char* name) {
    if (!profileOn_) return;
    ProfileFrame& f = pframes_[pslot_];
    const bool last = name == kFrameEnd;
    if (!f.open || (f.used && f.names[f.used - 1] == name) || f.used + (last ? 1 : 2) > kMarks11) return;
    flushBatch();
    ctx_->End(f.stamps[f.used]);
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    f.cpu[f.used] = now.QuadPart;
    f.names[f.used] = name;
    ++f.used;
}

void Renderer11::profileOpen() {
    if (lost_ || pframes_[pslot_].open) return;
    if (profileWanted_ != profileOn_ && !profileFailed_) {  // between frames
        profileDrop();
        if (profileWanted_) {
            LARGE_INTEGER freq;
            QueryPerformanceFrequency(&freq);
            qpcPerMs_ = double(freq.QuadPart) / 1000.0;
            bool made = true;
            for (ProfileFrame& f : pframes_) {
                D3D11_QUERY_DESC q{D3D11_QUERY_TIMESTAMP_DISJOINT, 0};
                made = made && SUCCEEDED(device_->CreateQuery(&q, &f.disjoint));
                q.Query = D3D11_QUERY_TIMESTAMP;
                for (ID3D11Query*& t : f.stamps) made = made && SUCCEEDED(device_->CreateQuery(&q, &t));
            }
            if (!made) {
                profileDrop();
                profileFailed_ = true;
                LOG_INFO("profile: Direct3D 11 made no time stamps for the frame's spans - not measured");
                return;
            }
            profileOn_ = true;
            profileSince_ = GetTickCount64();
            LOG_INFO("profile: Direct3D 11 - each frame cut into spans by the card's time stamps, the tally every "
                     "10 s");
        }
    }
    if (!profileOn_) return;
    ProfileFrame& f = pframes_[pslot_];
    profileRead(pslot_);  // its frame of 4 frames ago
    if (f.pending) return;  // still on the card: this frame is not measured
    ctx_->Begin(f.disjoint);
    f.open = true;
    f.used = 0;
    f.frameMs = f.drawsOwn = f.calls = f.geometry = f.textures = f.pacer = f.presented = 0.0;
    pmark("the frame's start");
}

Renderer11::ProfileFrame* Renderer11::profileClose() {
    if (!profileOn_) return nullptr;
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    const double since = lastClosed_ ? profileMs(now.QuadPart - lastClosed_) : 0.0;
    lastClosed_ = now.QuadPart;
    ProfileFrame& f = pframes_[pslot_];
    if (!f.open) return nullptr;
    pmark(kFrameEnd);  // the last stamp: no span after it
    ctx_->End(f.disjoint);
    f.open = false;
    f.pending = true;
    f.frameMs = since;
    pslot_ = (pslot_ + 1) % kTimedFrames;
    const ULONGLONG tick = GetTickCount64();
    bool log = false;
    std::string tag;
    if (pflush_.due(double(tick - profileSince_), log, tag)) {  // 3.0.5-beta.6: or at the graphics test's cuts
        if (log)
            for (const std::string& line : pwindow_.lines("Direct3D 11", double(tick - profileSince_) / 1000.0, tag))
                LOG_INFO("%s", line.c_str());
        pwindow_.clear();
        profileSince_ = tick;
    }
    return &f;
}

void Renderer11::profileRead(UINT slot) {
    ProfileFrame& f = pframes_[slot];
    if (!f.pending) return;
    D3D11_QUERY_DATA_TIMESTAMP_DISJOINT d{};
    if (ctx_->GetData(f.disjoint, &d, sizeof d, D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK) return;  // not yet
    f.pending = false;
    if (d.Disjoint || !d.Frequency || f.used < 2 || f.frameMs <= 0.0) return;
    UINT64 t[kMarks11] = {};
    for (UINT i = 0; i < f.used; ++i)
        if (ctx_->GetData(f.stamps[i], &t[i], sizeof t[i], D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK) return;
    const double perMs = double(d.Frequency) / 1000.0;
    for (UINT i = 0; i + 1 < f.used; ++i)
        pwindow_.span(f.names[i], t[i + 1] >= t[i] ? double(t[i + 1] - t[i]) / perMs : 0.0,
                      profileMs(f.cpu[i + 1] - f.cpu[i]));
    pwindow_.cpu("the game's draws - the driver's own work", f.drawsOwn);
    pwindow_.cpu("the game's draws - Direct3D 11's calls", f.calls);
    pwindow_.cpu("the game's geometry uploaded", f.geometry);
    pwindow_.cpu("the game's textures written", f.textures);
    pwindow_.cpu("the frame limit's wait", f.pacer);
    pwindow_.cpu("Present's wait", f.presented);
    pwindow_.frame(f.frameMs);
}

void Renderer11::profileDrop() {
    for (ProfileFrame& f : pframes_) {
        drop(f.disjoint);
        for (ID3D11Query*& q : f.stamps) drop(q);
        f.used = 0;
        f.open = f.pending = false;
    }
    profileOn_ = false;
    lastClosed_ = 0;
    pslot_ = 0;
    pwindow_.clear();
    pflush_.reset();
}

void Renderer11::profiledDraw(const FrameRecord& rec, const DrawCmd& d) {
    ProfileFrame& f = pframes_[pslot_];
    pmark(effectName11(rec.states()[d.state].ui ? kTimeUi11 : kTimeWorld11));
    LARGE_INTEGER a, b;
    QueryPerformanceCounter(&a);
    inDraw_ = true;
    flushInDraw_ = 0;
    draw(rec, d);
    inDraw_ = false;
    QueryPerformanceCounter(&b);
    if (f.open) f.drawsOwn += profileMs(b.QuadPart - a.QuadPart - flushInDraw_);
}

// 3.0.20-beta.82 (R-9VCE45 «В готелі такий силует», core/texel_check.hpp): Assumptio's glow takes the game's own
// picture of the frame (3.0.19-beta.5) and showed the hotel's bricks where it is see-through - the card's texels of the
// frame against the game's memory, the first kTexelChecks times a game; the first one's both as pictures for a report
void Renderer11::checkAddedTexels(const FrameRecord& rec, const DrawCmd& d, size_t stride) {
    if (texelChecks_ >= kTexelChecks || !gameTexels_ || !d.texture[0]) return;
    const auto it = textures_.find(d.texture[0]);
    if (it == textures_.end() || !it->second.texture) return;
    const Texture& t = it->second;
    const Rect r = texelcheck::rectOf(rec.vertexBytes(), d.vertexOffset, stride, d.vertexCount, t.width, t.height);
    if (r.empty() || size_t(r.width()) * size_t(r.height()) > kMostCheckedTexels) return;
    ++texelChecks_;
    std::vector<uint32_t> card, game;
    if (!readTexels(t, r, card) || !gameTexels_(gameTexelsContext_, d.texture[0], r, game) ||
        game.size() != card.size()) {
        LOG_INFO("texel check (Direct3D 11): Assumptio's glow - its frame %dx%d at %d,%d of a %dx%d texture not read "
                 "from %s",
                 r.width(), r.height(), r.left, r.top, t.width, t.height,
                 card.empty() ? "the card" : "the game's memory");
        return;
    }
    const texelcheck::Compare c = texelcheck::compare(game.data(), card.data(), card.size());
    std::string pictures;
    if (texelChecks_ == 1) {
        const std::string dir = win::gameDir();
        const bool saved =
            writeBytes(layout::join(dir, layout::kTexelCheckCard), texelcheck::bmpOf(card.data(), r.width(),
                                                                                       r.height())) &&
            writeBytes(layout::join(dir, layout::kTexelCheckGame), texelcheck::bmpOf(game.data(), r.width(),
                                                                                       r.height()));
        pictures = saved ? "; both as pictures: uaro-graphics\\logs\\texel-check-card.bmp, texel-check-game.bmp"
                         : "; its pictures could not be written";
    }
    LOG_INFO("texel check (Direct3D 11): Assumptio's glow - its frame %dx%d at %d,%d of a %dx%d texture: %u of its %u "
             "texels on the card apart from the game's memory - %u seen on the card where the game's are see-through "
             "(their mean #%08X), %u the other way round; the card's texture %s, its level 0 sent whole since: %s "
             "(%u uploads of it)%s",
             r.width(), r.height(), r.left, r.top, t.width, t.height, unsigned(c.differ), unsigned(c.texels),
             unsigned(c.cardOnly), unsigned(c.cardOnlyMean), unsigned(c.gameOnly),
             t.pooled ? "taken from the pool (one the game let go of)" : "made new", t.sentWhole0 ? "yes" : "NO",
             unsigned(t.sent0), pictures.c_str());
}

// 3.0.22-beta.10 (R-3SA4RB «Вийшов з пронти і такий баг»: the ground one flat white on the R7 M370 laptop, the third
// time, though its own textures were there - core/ground_light.hpp): the game draws the ground as light.rgb + light.a x
// the rest (stage 1, op 18), so a light map not there, or a white one, makes it white. The map's ground draws by their
// stages' textures, and this draw's light map on the card against the game's memory; at a report both as pictures
void Renderer11::checkGroundLight(const DrawCmd& d, const Texture* light, groundlight::Source source, bool pictures) {
    const std::string tally = groundlight::text(groundMap_, double(std::max<uint64_t>(groundMapFrames_, 1)));
    const char* when = pictures ? "at a report" : "3 s into the map";
    if (!light || !light->texture) {
        LOG_INFO("ground light (Direct3D 11): %s's ground %s - this draw's light map (texture %u) %s, drawn WHITE; the "
                 "map's ground a frame: %s",
                 map_.c_str(), when, unsigned(d.texture[1]),
                 source == groundlight::Source::None ? "none given" : "not there", tally.c_str());
        return;
    }
    const Texture& t = *light;
    const Rect r{0, 0, t.width, t.height};
    std::vector<uint32_t> card, game;
    const bool whole = !r.empty() && size_t(t.width) * size_t(t.height) <= kMostLightTexels;
    const bool cardRead = whole && readTexels(t, r, card);
    const bool gameRead = whole && gameTexels_ && gameTexels_(gameTexelsContext_, d.texture[1], r, game) &&
                          game.size() == size_t(t.width) * size_t(t.height);
    const auto sum = [](const char* where, bool read, const std::vector<uint32_t>& texels) {
        char out[160];
        if (!read) {
            std::snprintf(out, sizeof out, "%s not read", where);
        } else {
            const texelcheck::Light l = texelcheck::lightOf(texels.data(), texels.size());
            std::snprintf(out, sizeof out, "%s its mean #%08X, white %u, clear %u", where, unsigned(l.mean),
                          unsigned(l.white), unsigned(l.clear));
        }
        return std::string(out);
    };
    std::string apart = "not set side by side";
    if (cardRead && gameRead)
        apart = std::to_string(texelcheck::apart(game.data(), card.data(), card.size())) + " of its " +
                std::to_string(card.size()) + " texels apart";
    std::string saved;
    if (pictures) {
        const std::string dir = win::gameDir();
        const int w = std::max(1, t.width / 2), h = std::max(1, t.height / 2);
        const auto write = [&](const char* name, bool read, const std::vector<uint32_t>& texels) {
            return read && writeBytes(layout::join(dir, name),
                                      texelcheck::bmpOf(texelcheck::halved(texels.data(), t.width, t.height).data(),
                                                        w, h));
        };
        const bool a = write(layout::kGroundLightCard, cardRead, card);
        const bool b = write(layout::kGroundLightGame, gameRead, game);
        saved = a || b ? std::string("; as pictures (half their side): ") + (a ? "ground-light-card.bmp" : "") +
                             (a && b ? ", " : "") + (b ? "ground-light-game.bmp" : "")
                       : "; its pictures not written";
    }
    LOG_INFO("ground light (Direct3D 11): %s's ground %s - this draw's light map %dx%d (texture %u, %s): %s; %s; %s; "
             "the card's texture %s, its level 0 sent whole since: %s (%u uploads of it); the map's ground a frame: "
             "%s%s",
             map_.c_str(), when, t.width, t.height, unsigned(d.texture[1]),
             source == groundlight::Source::Copy ? "drawn from an HD copy" : "drawn as the game's",
             sum("on the card", cardRead, card).c_str(), sum("in the game's memory", gameRead, game).c_str(),
             apart.c_str(), t.pooled ? "taken from the pool (one the game let go of)" : "made new",
             t.sentWhole0 ? "yes" : "NO", unsigned(t.sent0), tally.c_str(), saved.c_str());
}

// 3.0.20-beta.82: level 0's texels of r as the card holds them (ARGB, the B8G8R8A8 texels as they lie)
bool Renderer11::readTexels(const Texture& t, const Rect& r, std::vector<uint32_t>& out) {
    out.clear();
    if (!t.texture || r.empty()) return false;
    D3D11_TEXTURE2D_DESC d{};
    d.Width = UINT(r.width());
    d.Height = UINT(r.height());
    d.MipLevels = 1;
    d.ArraySize = 1;
    d.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    d.SampleDesc.Count = 1;
    d.Usage = D3D11_USAGE_STAGING;
    d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ID3D11Texture2D* staging = nullptr;
    if (FAILED(device_->CreateTexture2D(&d, nullptr, &staging))) return false;
    const D3D11_BOX box{UINT(r.left), UINT(r.top), 0, UINT(r.right), UINT(r.bottom), 1};
    ctx_->CopySubresourceRegion(staging, 0, 0, 0, 0, t.texture, 0, &box);
    D3D11_MAPPED_SUBRESOURCE m{};
    const bool mapped = SUCCEEDED(ctx_->Map(staging, 0, D3D11_MAP_READ, 0, &m));
    if (mapped) {
        const size_t w = size_t(r.width());
        out.resize(w * size_t(r.height()));
        for (int y = 0; y < r.height(); ++y)
            std::memcpy(out.data() + size_t(y) * w, static_cast<const uint8_t*>(m.pData) + size_t(y) * m.RowPitch,
                        w * 4);
        ctx_->Unmap(staging, 0);
    }
    drop(staging);
    return mapped;
}

}  // namespace uagfx::gpu
