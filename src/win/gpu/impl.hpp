#pragma once
#include <windows.h>

#include <d3d12.h>
#include <dxgi1_6.h>

#include <chrono>
#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <array>
#include <utility>
#include <vector>

#include "core/config.hpp"
#include "core/drawn_picture.hpp"
#include "core/airships.hpp"
#include "core/sleigh.hpp"
#include "core/breath.hpp"
#include "core/vessels.hpp"
#include "core/cave_vault.hpp"
#include "core/horizon.hpp"
#include "core/real_horizon_show.hpp"
#include "core/point_shadows.hpp"
#include "core/pick.hpp"
#include "core/effect_costs.hpp"
#include "core/footsteps.hpp"
#include "core/frame_pace.hpp"
#include "core/jerk_log.hpp"
#include "core/frame_profile.hpp"
#include "core/trample.hpp"
#include "core/frame.hpp"
#include "core/game_camera.hpp"
#include "core/portal.hpp"
#include "core/critters.hpp"
#include "core/draw_batch.hpp"
#include "core/kept_geometry.hpp"
#include "core/key_pair.hpp"
#include "core/scale.hpp"
#include "core/gpu_timing.hpp"
#include "core/ground_cells.hpp"
#include "core/hills.hpp"
#include "core/game_models_card.hpp"
#include "core/model_probe.hpp"
#include "core/next_map.hpp"
#include "core/upload_later.hpp"
#include "win/gpu/let_go.hpp"
#include "win/gpu/looks_worker.hpp"
#include "win/gpu/sharp_art_stats.hpp"
#include "win/gpu/threads.hpp"
#include "core/game_models_place.hpp"
#include "core/own_ground.hpp"
#include "core/own_ground_card.hpp"
#include "core/own_models.hpp"
#include "core/seams.hpp"
#include "core/seasons.hpp"
#include "core/weather3d.hpp"
#include "core/wind.hpp"
#include "core/living.hpp"
#include "core/first_use.hpp"
#include "core/heap_rooms.hpp"
#include "core/load_parts.hpp"
#include "core/log_once.hpp"
#include "core/retry_timer.hpp"
#include "core/made_of.hpp"
#include "core/bytes_mark.hpp"
#include "core/mirror_need.hpp"
#include "core/map_objects.hpp"
#include "core/outdoors.hpp"
#include "core/pipeline_key.hpp"
#include "core/shader_cache.hpp"
#include "core/shader_variants.hpp"
#include "core/weather.hpp"
#include "core/third_list.hpp"
#include "core/torch.hpp"
#include "core/effect_clock.hpp"
#include "core/heap_row.hpp"
#include "win/gpu/thread_run.hpp"
#include "win/gpu/draw_constants.hpp"
#include "win/gpu/frame_pacer.hpp"
#include "win/gpu/renderer.hpp"
#include "win/gpu/shaders.hpp"
#include "win/gpu/map_world.hpp"
#include "win/gpu/own_sea.hpp"
#include "win/gpu/room_seen.hpp"
#include "win/gpu/trodden_worker.hpp"
#include "win/gpu/horizon_baker.hpp"
#include "win/gpu/upscaler.hpp"
#include "win/qpc.hpp"

namespace uagfx::gpu {

class AiTextures;  // ai_textures.hpp

// A pipeline that draws one triangle over the viewport into a target of that format and samples (ao.cpp).
D3D12_GRAPHICS_PIPELINE_STATE_DESC fullScreenPipeline(ID3D12RootSignature* root, ID3DBlob* vs, ID3DBlob* ps,
                                                      DXGI_FORMAT format, UINT samples);

// 2.4.3: the resource's name for the log of a lost device (DRED names the allocation a page fault hit).
void nameResource(ID3D12Resource* r, const char* name);

D3D12_RESOURCE_DESC texture2D(int w, int h, int levels, DXGI_FORMAT format, D3D12_RESOURCE_FLAGS flags, UINT samples);
// A committed 2D texture in the default heap (device.cpp); null when it cannot be made.
ID3D12Resource* createTexture2D(ID3D12Device* device, int w, int h, int levels, DXGI_FORMAT format,
                                D3D12_RESOURCE_FLAGS flags, D3D12_RESOURCE_STATES state, const D3D12_CLEAR_VALUE* clear,
                                UINT samples = 1);

template <typename T>
void releaseCom(T*& p) {
    if (p) {
        p->Release();
        p = nullptr;
    }
}

inline double msSince(const LARGE_INTEGER& from) { return qpc::msSince(from.QuadPart); }

constexpr UINT kSlots = 3;              // submissions in flight at most (3.0.28-beta.23: slotsUsed of them)
constexpr UINT kMarks12 = 256;          // 3.0.5-beta.2: [debug] profile's marks a list (more stretch the last span)
// 0.39.2: the effects timed one by one, for the log; 0.76: the sky, the light in the air and the floors' reflections
// their own. 2.2.2: the sun's shadows' gone with them (2.1.4); 2.4.1: the new trees' too.
enum EffectTimer : UINT {
    kTimeAo, kTimeActorShadows, kTimeLights, kTimeMist, kTimeHeat, kTimeGrade, kTimeWeather,
    kTimeGlow, kTimeWater, kTimeShafts, kTimeFloor, kTimeBloom, kTimeGrass,
    kTimeSteps,      // 3.0.5-beta.8
    kTimeWaterMore,  // 3.0.24-beta.53: the water's later runs - their time the water's (effect_costs::timedInto)
    kTimeGroundLife,  // 3.0.24-beta.53: the living ground (the sand, the wet walls, the year, the rain's wet)
    kTimeAnime,       // 3.0.29-beta.4
    kEffectTimes
};
// 2.2.2: each timed pass's names, in the enum's order (core/effect_costs.hpp kTimedPasses: the key Costs know, the
// log's and the breadcrumbs' words)
static_assert(sizeof(effect_costs::kTimedPasses) / sizeof(effect_costs::kTimedPasses[0]) == kEffectTimes,
              "a name for each timed pass, in the enum's order");
inline const effect_costs::TimedPass& passName(UINT e) { return effect_costs::kTimedPasses[e]; }
// GPU timestamps a slot: its list, the upscale, the AI textures' work, (0.39.2) a pair an effect.
constexpr UINT kTimes = 6 + 2 * kEffectTimes;
constexpr UINT kCpuSrvCount = 65536;    // one SRV per texture (the client keeps thousands), the white one, the target
constexpr UINT kNoSrv = UINT(-1);       // allocSrv: the heap is full
constexpr UINT kGpuSrvCount = 32768 * kSlots;  // texture pairs bound for drawing: each slot's list has its own part
constexpr UINT kRingPerSlot = kGpuSrvCount / kSlots;
constexpr UINT kSamplerCount = 1024;    // cache of sampler pairs, two descriptors each
constexpr UINT64 kUploadSize = 32ull << 20;  // per slot; grows when one submission needs more
constexpr int kUpscaleGiveUp = 30;  // part 3: DLSS failing this many frames in a row is not used any more
constexpr UINT kMaxTorches = 32;    // 0.23: torches drawn anew in a frame; the rest as the game draws them
constexpr UINT kMaxLights = 64;     // 0.25: lights of the torches' pass - the torches' and the lamps'
constexpr UINT kMaxFireflies = 96;  // 0.28: fireflies drawn anew in a frame
constexpr size_t kFireflyLamps = 16;  // 3.0.7-beta.3: the maps' fireflies lighting as lamps, the nearest
constexpr UINT kMaxHeat = 32;       // 0.35: spots of heat haze in a frame

// Render target views: the target, the two swap chain buffers, the game-sized helper, a new target being filled;
// part 3 (DLSS): the world, its motion, the interface layer.
constexpr UINT kRtvTarget = 0;
constexpr UINT kRtvSwap = 1;
constexpr UINT kRtvGame = 3;
constexpr UINT kRtvNew = 4;
constexpr UINT kRtvWorld = 5;
constexpr UINT kRtvMotion = 6;
constexpr UINT kRtvLayer = 7;
constexpr UINT kRtvHudless = 8;  // frame generation: the picture without the interface, the interface
constexpr UINT kRtvUi = 9;
constexpr UINT kRtvGlow = 10;      // 0.18: the light the world's additive draws add
constexpr UINT kRtvUpscaled = 11;  // the upscaler's output, for the glow to be added to it
constexpr int kGlowLevels = 8;     // the glow's chain of smaller copies, the first half the world's size
constexpr UINT kRtvGlowChain = 12;
constexpr UINT kRtvSceneDepth = kRtvGlowChain + kGlowLevels;  // 0.19: the depth before the frame's first water
constexpr UINT kRtvAo = kRtvSceneDepth + 1;  // 0.20: the soft shadows' two targets
constexpr UINT kRtvBias = kRtvAo + 2;  // 0.22.3: DLSS's mask of pixels whose history it is not to take
constexpr UINT kRtvShadow = kRtvBias + 1;  // 0.32: the characters' shadows' two masks
constexpr UINT kRtvBloom = kRtvShadow + 2;  // 0.78: the bloom's two quarter-size targets
constexpr UINT kRtvFloor = kRtvBloom + 2;  // 0.86: the floors' reflections at half the size
constexpr UINT kRtvMaterial = kRtvFloor + 1;  // 1.8: a level of a texture's material, made anew for each
constexpr UINT kRtvMirror = kRtvMaterial + 1;  // 1.16: the world mirrored under the water
constexpr UINT kRtvTorch = kRtvMirror + 1;  // 2.5: the torches' buffer of light
constexpr UINT kRtvShafts = kRtvTorch + 1;  // 2.5.7: the light in the air at half the size
constexpr UINT kRtvGrassMask = kRtvShafts + 1;  // 3.0.5-beta.12: where a blade's root can stand (grass_mask_ps)
constexpr UINT kRtvGrassTiles = kRtvGrassMask + 1;  // 3.0.5-beta.20: the picture's 8 x 8 tiles with a marked root
constexpr UINT kRtvAoDepth = kRtvGrassTiles + 1;  // 3.0.5-beta.21: the soft shadows' pixels' view depths
constexpr UINT kRtvGrassRoots = kRtvAoDepth + 1;  // 3.0.20-beta.47: the 3D view's grass's roots (meadow_roots_ps)
constexpr UINT kRtvGrassRootsNow = kRtvGrassRoots + 1;  // 3.0.24-beta.110: the frame's own roots, before they are held
constexpr UINT kRtvGrassNearest = kRtvGrassRootsNow + 1;  // 3.0.24-beta.124: the nearest blade a pixel shows
constexpr UINT kRtvWaterSky = kRtvGrassNearest + 1;  // 3.0.24-beta.129: the sky the water reflects
constexpr UINT kRtvSmall = kRtvWaterSky + 1;  // 3.0.27-beta.72: the ground and the houses drawn smaller
constexpr UINT kRtvSnowLight = kRtvSmall + 1;  // 3.0.28-beta.1: the picture's light for the snow, three small ones
constexpr UINT kRtvAnime = kRtvSnowLight + 3;  // 3.0.29-beta.4: the world in patches, two of them
constexpr UINT kRtvCount = kRtvAnime + 2;  // (3.0.24-beta.58: the horizon's strip is copied in, not drawn)
constexpr UINT kDsvTarget = 0;  // depth views: the target's, the world's (DLSS)
constexpr UINT kDsvWorld = 1;
constexpr UINT kDsvSmall = 2;   // 3.0.27-beta.72: the smaller world's
constexpr UINT kDsvMirror = 3;  // 1.16: the mirrored world's depth
constexpr UINT kDsvShadow = 4;  // 3.0.16-beta.16: the torches' and lamps' shadows' atlas (torch_shadows.cpp)
constexpr UINT kDsvSun = 5;     // 3.0.20-beta.50: the 3D view's real shadows' map (sun_shadows.cpp)

// What the open command list draws into (bindPass); the glow's passes add its target as the second one (0.18).
enum Pass { kPassNone = 0, kPassTarget, kPassWorld, kPassLayer, kPassTargetGlow, kPassWorldGlow, kPassSmall };

constexpr UINT kRootConstants = 0;
constexpr UINT kRootTextures = 1;
constexpr UINT kRootSamplers = 2;
constexpr UINT kRootScene = 3;  // 0.19: t2-t4, the picture and its depth before the frame's first water

// Root constants; must match cbuffer Params in shaders.cpp.

// 3.0.27-beta.74 (F176): a texture's place in the card's shared heaps (core/heap_rooms) and in which row of them
struct Place : heaprooms::Room {
    uint8_t row = 0;  // Renderer::Impl::roomRows
};

struct Texture {
    ID3D12Resource* resource = nullptr;
    Place room;  // 3.0.27-beta.73: its place in the game's heaps; none: memory of its own
    int width = 0;
    int height = 0;
    int levels = 1;
    UINT srv = 0;  // index in the CPU SRV heap
    bool leafy = false;  // 0.64: leaves (core/foliage.hpp): swayed in the world
    bool crown = false;  // 3.0.29-beta.19: the anime world's leaves (foliage::animeLeaves)
    bool transparent = false;  // 3.0.28-beta.32: a texel of its level 0 not opaque (light::flatLevel)
    int16_t windows = -1;  // 3.0.29-beta.36: its marked windows (core/town_windows), -1 none known
    uint8_t holes = 0;   // 3.0.20-beta.61: its see-through share, percent (foliage::holesPercent) - the models' dump's
    D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_COPY_DEST;
    // AI textures (ai_textures.hpp): the network's version, drawn in the world instead while it is shown.
    ID3D12Resource* ai = nullptr;
    Place aiRoom;  // 3.0.27-beta.74: its place, as `room`
    D3D12_RESOURCE_STATES aiState = D3D12_RESOURCE_STATE_COPY_DEST;
    UINT aiSrv = 0;
    // Where it stands in: the world's draws, the interface's (0.14.1: the sprite cache's copy for the cursor, the
    // loading screen and other big pictures of the interface).
    uint8_t aiKind = 0xFF;  // 2.2.1: its AI picture's kind (ai::Kind) - shown while that kind is on; 0xFF unknown
    bool aiWorld = true;
    bool aiUi = false;
    bool aiHidden = false;  // 2.4.3: uaRO Studio's A/B (Ctrl+Shift+F7) - the game's own drawn, the copy kept
    // 0.26: how much its picture looks like fire (core/effect_light.hpp) and its colour - an effect drawn from it
    // lights around it.
    float fire = 0.0f;
    float fireColour[3] = {0, 0, 0};
    float light = 0.0f;  // 0.36: how much it lights in its own colour (core/effect_light.hpp: lightOf)
    float lightColour[3] = {0, 0, 0};
    uint32_t looksSerial = 0;  // 3.0.20-beta.36: its last whole upload's (the looks of older pixels not taken)
    uint32_t looksFirst = 0;   // 3.0.20-beta.45: its first whole upload's - the looks of its own uploads taken
    // 0.32: a sprite cache's cells and what each holds now (sprite_exe::Source) - the characters cast shadows.
    std::vector<SpriteCell> spriteCells;
    // 1.8: its material (materials.cpp) - relief, height, gloss - made from the picture matFor (the game's or the AI's)
    ID3D12Resource* mat = nullptr;
    Place matRoom;  // 3.0.27-beta.74: its place, as `room`
    D3D12_RESOURCE_STATES matState = D3D12_RESOURCE_STATE_RENDER_TARGET;
    UINT matSrv = 0;
    const void* matFor = nullptr;
    // 3.0.29-beta.8: its picture drawn anew for the anime world (drawn_pictures.cpp), from the picture drawnFor
    ID3D12Resource* drawn = nullptr;
    Place drawnRoom;
    UINT drawnSrv = 0;
    const void* drawnFor = nullptr;
    bool drawnLeaves = false;  // as leaves
    // 3.0.29-beta.13 ([effects] anime_hand): how far each point of it is from a line of the drawing
    ID3D12Resource* lines = nullptr;
    Place linesRoom;
    UINT linesSrv = 0;
};

// 0.26: a draw of a fire-coloured effect this frame: its middle in the view, how much it lights, its colour.
struct FireSpark {
    float view[3];
    float strength;
    float colour[3];
    float gameX, gameY;  // its middle on the screen, game pixels (gathered by place)
    bool orb = false;    // 2.7.21: an orb of light's (effect_light::orbOf) - lights as one, no heat nor sparks
    float left = 0.0f, right = 0.0f, bottom = 0.0f;  // 2.7.51: a portal's draw - its span on the screen
};

// 0.30: a face of one of the forest's beams of light drawn this frame - its middle and its foot (the end at the
// ground) in the view, and on the screen (game pixels) to gather them by place.
struct RayPart {
    float middle[3];
    float foot[3];
    float gameX, gameY;
};

// 0.35: a spot of heat this frame (a flame, burning skills, lava): its middle and radius in target pixels, how much
// (the player's setting in it). 0.38: a portal's swirl - strength below 0: the air turns about it instead of rising.
struct HeatSpot {
    float x, y, radius, strength;
};

// 0.39.1: a portal followed from frame to frame: its middle in the view and on the screen (game pixels), its size,
// how much it shows (fading in and out as its rings come and go).
using PortalTrack = portal::Track;  // 2.7.50: followed by core/portal.hpp

// 0.28: a firefly the game draws this frame (effect 45: its dot, a quad facing the screen) - drawn anew.
struct Firefly {
    float gameX, gameY;  // its middle, game pixels
    float rhw;           // the depth of its quad
    float size;          // the quad's side, game pixels
    float alpha;         // the game's fade of it
    float colour[3];     // fireflies::colourOf the game's tint
    float seed;          // 0-1, its primitive's own
};

struct Slot {
    ID3D12CommandAllocator* allocator = nullptr;
    ID3D12Resource* upload = nullptr;
    uint8_t* mapped = nullptr;
    UINT64 size = 0;
    UINT64 used = 0;
    LONGLONG frameFrom = 0;                  // 3.0.28-beta.23: a frame's last list - when its drawing began
    UINT64 fence = 0;                        // signalled when this slot's last submission finished
    std::vector<IUnknown*> garbage;          // let go once that fence has passed
    std::vector<Place> rooms;                // 3.0.27-beta.73: the places of those in the shared heaps
    bool timed = false;                      // its list's start and end times are in the timer's buffer
    bool upscaleTimed = false;               // and those of an upscale in it
    bool aiTimed = false;                    // and those of the AI textures' work in it
    UINT waterAsked = 0;  // 3.0.28-beta.26: the water's draws counted by the card in it
    uint32_t effectTimed = 0;                // 0.39.2: and those of these effects (1 << EffectTimer)
    // 3.0.5-beta.2: [debug] profile - its list's marks (Impl::profileMark): their names, the processor's clock
    UINT marked = 0;
    std::array<const char*, kMarks12> marks{};
    std::array<LONGLONG, kMarks12> markCpu{};
    bool looked = false, lookedWhole = false;  // 3.0.27-beta.71: of a frame looked at (Impl::looks); its last list
};

struct Upload {
    uint8_t* cpu;
    D3D12_GPU_VIRTUAL_ADDRESS gpu;
    UINT64 offset;  // in the slot's upload buffer
};

const char* weatherName(weather::Kind k);  // 0.39: for the log

struct Renderer::Impl {
    HMODULE d3d12 = nullptr;
    HMODULE dxgi = nullptr;
    HMODULE compiler = nullptr;
    std::string shaderCacheFile;  // 0.39.5: the shaders' code kept between starts (pipeline.cpp); "" none
    std::string shaderCacheOther;  // 3.0.24-beta.36: the other renderer's file, read for what this one's has not
    std::string shaderReadyFile;  // 3.0.27-beta.77: the update's own (layout kReadyShaders), read before both
    Renderer::StartSink startSink = nullptr;  // 0.40: told of the shaders loaded or compiled
    void* startContext = nullptr;
    IDXGIFactory4* factory = nullptr;
    ID3D12Device* device = nullptr;
    ID3D12CommandQueue* queue = nullptr;
    ID3D12GraphicsCommandList* list = nullptr;
    // Stage 4 review: sample positions - every sample at the pixel's centre for interface draws, whose edges fall on
    // pixel centres; null when the card cannot place samples, and then MSAA stays off.
    ID3D12GraphicsCommandList1* list1 = nullptr;
    // 1.9.4: breadcrumbs - each pass writes its number into crumbs as it starts and once what came before it is done
    // (WriteBufferImmediate); after a lost device the log names the pass the GPU stopped in.
    ID3D12GraphicsCommandList2* list2 = nullptr;
    ID3D12Resource* crumbs = nullptr;
    volatile uint32_t* crumbsMapped = nullptr;
    uint32_t crumbSeq = 0;
    const char* lastCrumb = nullptr;
    std::vector<const char*> crumbNames;
    void crumb(const char* what);
    std::string crumbsReport() const;
    bool centered = false;  // the open list has them at the centre now
    ID3D12Fence* fence = nullptr;
    HANDLE fenceEvent = nullptr;
    UINT64 fenceValue = 0;
    Slot slots[kSlots];
    UINT slot = 0;
    // 3.0.28-beta.23: [frames] third_list - three lists in flight for two (a frame is two of them: its drawing and its
    // present), so that a frame begins without a wait for the drawing of the one before; the slot sent last
    UINT slotsUsed = 2, slotSent = 0;
    bool thirdFailed = false, thirdWanted = false;
    bool thirdRoom = false;         // 3.0.28-beta.24 (core/third_list): the card has time left for it
    thirdlist::State thirdState;
    void useSlots(UINT n);      // between frames: the card waited out, the third one's things made or let go
    void letGoOf(Slot& s);      // what waited for the slot's fence, once it has passed
    LONGLONG frameFrom = 0;     // when this frame's drawing began, its wait for a slot too
    double readyMs = 0.0;       // from there to the card's end of the frame, the log's window
    uint32_t readyFrames = 0;
    UINT64 clockGpu = 0, clockCpu = 0;  // the queue's two clocks read together (GetClockCalibration)
    ULONGLONG clockAt = 0;
    bool open = false;
    // 2.4.3: a resource the GPU may still read goes once the list that could read it has run: the open list's slot,
    // or - no list open - the last submitted one's (its slot's begin() waits for that submission). Until now it went
    // to slots[slot] always, which between two lists is the slot about to begin: freed after a wait for the
    // submission before last only, while the last could still read it (R-TT5RVW: the device lost after an A/B).
    void discard(IUnknown* r) {
        if (r) slots[open ? slot : slotSent].garbage.push_back(r);
    }
    void discard(IUnknown* r, const Place& place) {  // 3.0.27-beta.74: and its place another's then
        discard(r);
        if (r && place) slots[open ? slot : slotSent].rooms.push_back(place);
    }
    LetGo<IUnknown> letGo{&letGoTold};  // 3.0.27-beta.73: the garbage of a slot, once its fence has passed
    static void letGoTold(const Gone& of);
    bool dred = false;  // 2.4.3: D3D12's device-removed data is on (page faults): dredReport() after a loss
    void dredReport();
    // 2.5: the game's draws gathered into fewer draw calls, as Direct3D 11 has done since 0.90 (core/draw_batch.hpp):
    // draws one after another with the same pipeline, tables and constants, their vertices one after another in the
    // record, go to the GPU as one call (the quads through the index pattern). A draw waits in pendingDraw until the
    // next one cannot join it, or until anything else is recorded - a barrier, a pass, a new list (flushDraws, from
    // transition, bindPass, makeRoom, submit...). [debug] merge_draws 0 sends each by itself, as before.
    struct PendingDraw {
        ID3D12PipelineState* pso = nullptr;
        uint64_t textureKey = 0;
        D3D12_GPU_DESCRIPTOR_HANDLE textures{}, samplers{}, scene{};
        bool hasScene = false;
        uint64_t sceneKey = 0;
        Constants c{};
        D3D_PRIMITIVE_TOPOLOGY topology = D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST;
        UINT indexCount = 0, firstIndex = 0;
        UINT card = 0;  // 3.0.20-beta.11: the game's still models' faces from the card - so many instances (model_vs)
        UINT ground = 0;  // 3.0.20-beta.23: the own ground from the card - so many 32-bit indices (ground_vs)
        bool water = false;  // 3.0.28-beta.26: its pixels counted by the card (waterAsk)
        bool sameState(const PendingDraw& o) const {
            return pso == o.pso && textureKey == o.textureKey && samplers.ptr == o.samplers.ptr &&
                   hasScene == o.hasScene && sceneKey == o.sceneKey && topology == o.topology &&
                   std::memcmp(&c, &o.c, sizeof c) == 0;
        }
    } pendingDraw;
    batch::Batch pendingBatch;
    bool mergeDraws = true;
    uint64_t lastTextureKey = ~0ull;  // the pair whose table lastTextures holds (copied once a list for each pair)
    D3D12_GPU_DESCRIPTOR_HANDLE lastTextures{};
    ID3D12Resource* quadIndices = nullptr;  // batch::quadIndices as an index buffer
    D3D12_RESOURCE_STATES quadIndicesState = D3D12_RESOURCE_STATE_COPY_DEST;
    bool quadIndicesFailed = false;
    uint32_t drawsGathered = 0, drawCalls = 0;  // since the last log line
    void flushDraws();         // the gathered draw call to the list
    bool ensureQuadIndices();  // the pattern in video memory; false: quads go one by one
    std::string adapter;
    uint64_t adapterMb = 0;  // 1.8: its own memory, for the remaster's automatic choice
    LogOnce failures;
    bool lost = false;  // the device was removed (driver crash, TDR): no more GPU work, the reason is in the log

    ID3D12DescriptorHeap* cpuSrv = nullptr;
    std::vector<UINT> freeSrv;
    std::vector<uint32_t> dying;  // released by the client; the record execute() plays next may still draw with them
    UINT nextSrv = 0;
    ID3D12DescriptorHeap* gpuSrv = nullptr;
    UINT ringSrv = 0;  // the next free place in this list's part of the ring, which starts at slot * kRingPerSlot
    ID3D12DescriptorHeap* samplerHeap = nullptr;
    std::unordered_map<KeyPair, UINT, KeyPairHash> samplerPairs;
    UINT nextSampler = 0;
    ID3D12DescriptorHeap* rtvHeap = nullptr;  // kRtv*
    ID3D12DescriptorHeap* dsvHeap = nullptr;
    UINT srvStep = 0;
    UINT samplerStep = 0;
    UINT rtvStep = 0;
    UINT dsvStep = 0;

    ID3D12Resource* target = nullptr;
    ID3D12Resource* depth = nullptr;
    D3D12_RESOURCE_STATES targetState = D3D12_RESOURCE_STATE_RENDER_TARGET;
    UINT targetSrv = 0;  // the target as one sample per pixel: itself, or `resolved` when it has several
    UINT samples = 1;    // stage 4: of the target and its depth
    int askedSamples = 0;  // the last count setScale was asked for: the msaa line once per change
    ID3D12Resource* resolved = nullptr;  // samples > 1: the target resolved, for showing and reading it
    D3D12_RESOURCE_STATES resolvedState = D3D12_RESOURCE_STATE_RESOLVE_DEST;
    int anisotropy = 0;           // stage 4: of world draws; 0 = off
    bool alphaToCoverage = false;  // stage 4
    bool xray = false;             // 2.3: uaRO Studio's X-ray - the world's and the interface's textures tinted
    // 2.7.8: [debug] seams_view - the ground seams' strips coloured (1), and over everything (2); seamOwnBand: the
    // strips' draw now is of the cells' own bands
    int seamsView = 0;
    bool seamOwnBand = false;
    // 2.3, uaRO Studio's pick (L2): the cursor's game pixel asked about - the next frame's records looked through, its
    // present writing the texture of the last draw found under it (2.3.1) - and the picked texture's picture off or
    // on (A/B).
    pick::Request pick;
    bool abWanted = false;
    // Part 3 (DLSS, uaro-render64.exe; upscaler.hpp): the world at the render size with a jitter, its depth and
    // motion, the upscaler's output at the target's size and the interface layer (premultiplied) that goes on top.
    Upscaler* upscaler = nullptr;
    AiTextures* ai = nullptr;  // AI textures, when on (startAiTextures)
    Renderer::IconSink iconSink = nullptr;  // where AI icons go (Renderer::setIconSink)
    void* iconContext = nullptr;
    // 3.0.24-beta.159 (Renderer::setLeftOutSink): where the near ring's left-out models are told; the ground (its
    // serial) last told of, 0: none
    Renderer::LeftOutSink leftOutSink = nullptr;
    void* leftOutContext = nullptr;
    uint32_t leftOutTold = 0;
    // 3.0.25-beta.29 (R-3GTWBA, Renderer::setUnknownModelsSink): the frame's game models not kept, told to the driver
    // (tellUnknownModels) - when next, the lines a map
    Renderer::UnknownModelsSink unknownSink = nullptr;
    void* unknownContext = nullptr;
    std::vector<uint32_t> unknownNow;
    uint64_t unknownNextMs = 0;
    uint32_t unknownLines = 0;
    bool upscale = false;  // on now
    ID3D12Resource* world = nullptr;
    ID3D12Resource* worldDepth = nullptr;  // R32 typeless: D32 to draw into, R32 to read
    ID3D12Resource* motion = nullptr;      // R16G16 float, target pixels
    ID3D12Resource* upscaled = nullptr;    // RGBA8, unordered access
    ID3D12Resource* layer = nullptr;
    // 0.22.3: R8 at the render size - the characters', monsters' and effects' coverage, which the world's draws of
    // them write into its alpha: DLSS takes no history there (they move by themselves, not with the camera).
    ID3D12Resource* biasMask = nullptr;
    D3D12_RESOURCE_STATES biasState = D3D12_RESOURCE_STATE_RENDER_TARGET;
    UINT biasSrv = 0;
    // 0.75, TAA (applyTaa): the motion read, the last result
    UINT motionSrv = 0, taaHistorySrv = 0;
    ID3D12Resource* taaHistory = nullptr;
    D3D12_RESOURCE_STATES taaHistoryState = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    ID3DBlob* taaPs = nullptr;
    ID3D12PipelineState* taaPipeline = nullptr;
    bool applyTaa(bool reset, bool masked);  // into upscaled, then kept as the history; false: not run
    ID3DBlob* maskPs = nullptr;
    ID3D12PipelineState* maskPipeline = nullptr;
    D3D12_RESOURCE_STATES worldState = D3D12_RESOURCE_STATE_RENDER_TARGET;
    D3D12_RESOURCE_STATES worldDepthState = D3D12_RESOURCE_STATE_DEPTH_WRITE;
    D3D12_RESOURCE_STATES motionState = D3D12_RESOURCE_STATE_RENDER_TARGET;
    D3D12_RESOURCE_STATES upscaledState = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
    D3D12_RESOURCE_STATES layerState = D3D12_RESOURCE_STATE_RENDER_TARGET;
    UINT depthSrv = 0, upscaledSrv = 0, layerSrv = 0, worldSrv = 0;
    int renderWidth = 0, renderHeight = 0;
    double worldScale = 1.0;  // game pixels -> world pixels
    D3D12_VIEWPORT worldViewport{};
    D3D12_RECT worldScissor{};
    float jitter[2] = {0, 0};  // world pixels, this frame
    uint32_t upscaleFrame = 0;
    bool worldDrawn = false;   // the world changed since the last upscale
    bool layerDrawn = false;   // the layer has something since its last clear
    bool frameEnded = true;    // presented: the next command starts a frame (the layer is cleared then)
    bool historyReset = true;  // the next upscale has no usable history
    bool upscaledValid = false;  // the last upscale ran: `upscaled` holds the world
    bool upscaledNow = false;    // ... since the last present: only then has frame generation this frame's inputs
    bool worldValid = false;     // `world` has been drawn into since the upscale targets were made
    bool generationFailed = false;  // its inputs could not be made at this size: not tried again
    UINT generationFailedW = 0, generationFailedH = 0;
    int upscaleFailures = 0;     // the upscale failed this many frames in a row
    bool dropUpscale = false;    // so many that it stops after this present
    bool cameraValid = false, prevCameraValid = false;
    float cameraTargetZ = 0;  // 1.4.2: the depth of the point the game's camera looks at (the character), 0 unknown
    float hole[8] = {};       // 3.0.13-beta.26: the hole round the character (setSeeThrough), zeros none
    uint8_t holeFlags = 0;    // .30: 1 fade_models, 2 silhouette
    float camera[12]{}, prevCamera[12]{};
    ID3DBlob* motionPs = nullptr;
    ID3DBlob* copyPs = nullptr;  // copy_ps: alpha kept
    ID3DBlob* plainPs = nullptr;  // 3.0.28-beta.32: plain_ps, one tap
    ID3D12PipelineState* motionPipeline = nullptr;
    ID3D12PipelineState* overPipeline = nullptr;  // the layer over the picture: premultiplied
    ID3D12PipelineState* copyPipeline = nullptr;  // the layer copied as it is, alpha kept (frame generation)
    // 0.18, the glow of effects (effects.cpp): world draws write the light they add into `glow` too, from the first
    // additive draw of a frame on; once the world is drawn that light is shrunk into the chain, blurred back up and
    // added to the picture - before the interface, or (DLSS) to the upscaled world.
    EffectSettings effects;
    ID3D12Resource* glow = nullptr;          // R11G11B10 float: the world target's size and samples
    ID3D12Resource* glowResolved = nullptr;  // with several samples: `glow` resolved
    D3D12_RESOURCE_STATES glowState = D3D12_RESOURCE_STATE_RENDER_TARGET;
    D3D12_RESOURCE_STATES glowResolvedState = D3D12_RESOURCE_STATE_RESOLVE_DEST;
    UINT glowSrv = 0, glowResolvedSrv = 0;
    int glowWidth = 0, glowHeight = 0;
    UINT glowSamples = 0;
    bool glowFailed = false;   // not made at this size and count: not tried again every frame
    ID3D12Resource* glowChain[kGlowLevels] = {};
    D3D12_RESOURCE_STATES glowChainState[kGlowLevels] = {};
    UINT glowChainSrv[kGlowLevels] = {};
    int glowChainWidth[kGlowLevels] = {}, glowChainHeight[kGlowLevels] = {};
    int glowLevels = 0;
    bool glowActive = false;  // this frame's world draws write into `glow` too
    bool glowDrawn = false;   // `glow` holds light not yet added to the picture
    ID3DBlob* drawGlowPs = nullptr;
    ID3DBlob* drawLeanPs = nullptr;  // 2.5: draw_ps / draw_glow_ps without the world's extras (UAGFX_LEAN)
    ID3DBlob* drawGlowLeanPs = nullptr;
    ID3DBlob* glowDownPs = nullptr;
    ID3DBlob* glowUpPs = nullptr;
    ID3DBlob* glowAddPs = nullptr;
    ID3D12PipelineState* glowDownPipeline = nullptr;
    ID3D12PipelineState* glowUpPipeline = nullptr;
    ID3D12PipelineState* glowAddPipelines[5] = {};  // onto the target of 1, 2, 4, 8 samples; onto the upscaled world
    ID3D12PipelineState* glowLightPipelines[5] = {};  // 0.20: the light on the surroundings, the same five
    // 0.19, modern water (water.cpp): the frame's picture and depth as they were before its first cell of water -
    // the map, its models and the characters are drawn by then - for the water's own shader.
    D3D12_RESOURCE_STATES depthState = D3D12_RESOURCE_STATE_DEPTH_WRITE;  // the target's depth
    UINT depthTargetSrv = 0;               // ... read as R32 (with several samples a multisample view)
    ID3D12Resource* sceneColor = nullptr;  // B8G8R8A8, the world's size, one sample
    ID3D12Resource* sceneDepth = nullptr;  // R32 float: the game's depth
    D3D12_RESOURCE_STATES sceneColorState = D3D12_RESOURCE_STATE_COPY_DEST;
    D3D12_RESOURCE_STATES sceneDepthState = D3D12_RESOURCE_STATE_RENDER_TARGET;
    UINT sceneColorSrv = 0, sceneDepthSrv = 0;
    int sceneWidth = 0, sceneHeight = 0;
    bool sceneFailed = false;  // not made at this size: the water stays the game's
    bool waterCopied = false;  // this frame's copy is made, or could not be
    bool waterReady = false;   // ... and the water is drawn from it
    // 3.0.24-beta.42 (the laptop's effects run: Alberta 33 fps with the water, 60 without - 15 ms of a Radeon 610M's
    // frame, while its timer said 1.4, the copies alone, and keep_fps took it for cheap): kTimeWater open from the
    // copies through the water's own draws after them, closed at the first draw that is no water (endWaterTiming)
    bool waterTiming = false;
    // 3.0.24-beta.53 (item 12: the game's water in several runs a frame, the first alone timed): a later run opens
    // kTimeWaterMore once - from its first draw, its end written anew at each later run's end
    bool waterMore = false;
    void endWaterTiming();
    int softCopied = 0;        // 0.67: the soft effects' depth: 1 copied this picture, -1 could not be
    float viewToWorld[12] = {};  // the camera backwards: the view's x, y and z axes in the world, then its place
    bool viewToWorldValid = false;
    ID3DBlob* waterVs = nullptr;
    ID3DBlob* waterPs = nullptr;
    ID3DBlob* waterGlowPs = nullptr;
    ID3DBlob* depthCopyPs = nullptr;
    ID3DBlob* depthCopyMsPs = nullptr;
    ID3D12PipelineState* depthCopyPipeline = nullptr;
    ID3D12PipelineState* depthCopyMsPipeline = nullptr;
    // 0.20, soft shadows (ao.cpp): from the depth of the map and its models once they are drawn - at the frame's
    // first blended draw of the world after its ground - multiplied into the picture before the characters.
    ID3D12Resource* aoTarget[2] = {};  // R8, half the world's size: the shadows, then blurred back and forth
    D3D12_RESOURCE_STATES aoState[2] = {};
    UINT aoSrv[2] = {};
    int aoWidth = 0, aoHeight = 0;
    bool aoFailed = false;
    bool aoDone = false;       // this frame's shadows are on the picture, or could not be
    bool groundDrawn = false;  // this frame has drawn ground (two UV sets): the map is there
    int mapPictures = 0;       // 3.0.27-beta.69: this map's with it, this one too (0: the loading picture's)
    void groundSeen() {
        mapPictures += groundDrawn ? 0 : 1;
        groundDrawn = true;
    }
    // 3.0.24-beta.65 (the full check 29.11: the 3D view black at gef_fild07 341,181, high over the map's edge looking
    // out): this picture's draws, the interface's of them - told for a 3D picture with none of the game's ground
    uint32_t frameDraws = 0, frameUiDraws = 0;
    std::string worldAloneMap;
    std::string worldAloneSkyMap;  // 3.0.24-beta.66: the map the sky over ours alone was told on
    int worldAloneTold = 0;
    DWORD worldAloneAt = 0;
    void tellWorldAlone();  // at the present, before the picture is put together
    ID3DBlob* aoPs = nullptr;
    ID3DBlob* aoBlurPs = nullptr;
    ID3DBlob* aoApplyPs = nullptr;
    ID3D12PipelineState* aoPipeline = nullptr;
    ID3D12PipelineState* aoBlurPipeline = nullptr;
    ID3D12PipelineState* aoApplyPipelines[4] = {};
    // 3.0.5-beta.21: each of their pixels' view depth once (ao_depth_ps, R32F at their size) for ao_ps and ao_blur_ps
    ID3DBlob* aoDepthPs = nullptr;
    ID3D12PipelineState* aoDepthPipeline = nullptr;
    ID3D12Resource* aoDepth = nullptr;
    D3D12_RESOURCE_STATES aoDepthState = D3D12_RESOURCE_STATE_RENDER_TARGET;
    UINT aoDepthSrv = kNoSrv;
    // 0.21, the picture's colours (ao.cpp): once a frame, with the shadows' timing but once the world is drawn.
    bool gradeDone = false;
    ID3DBlob* gradePs = nullptr;
    ID3D12PipelineState* gradePipelines[4] = {};  // into the target of 1, 2, 4, 8 samples (the world under DLSS: 1)
    bool nightDone = false;  // 0.63
    ID3DBlob* nightPs = nullptr;
    ID3D12PipelineState* nightPipelines[4] = {};
    // 2.7.47: the picture as it was before the night (applyNight copies it, keepDay) - the lights give a surface its
    // own colours back from it (torch_apply_ps, t1); dayKept this frame's, with the time of day's and the region's
    // tint, the region's saturation and the lightning night_ps gave it
    ID3D12Resource* dayColor = nullptr;  // as sceneColor
    D3D12_RESOURCE_STATES dayColorState = D3D12_RESOURCE_STATE_COPY_DEST;
    UINT dayColorSrv = 0;
    bool dayKept = false, dayFailed = false;
    float dayTint[3] = {1.0f, 1.0f, 1.0f}, daySaturation = 0.0f, dayFlash = 0.0f;
    void keepDay(const Constants& c);
    // 3.0.5-beta.20 (the user: «делай 1 и 2»): applyNight leaves the copy to the lights' pass - made there (sceneColor
    // still the picture before the night) only when it has lights to draw; nightLook: night_ps's look for it
    bool dayWanted = false;
    Constants nightLook{};
    // 0.22: the blur along one direction (dof_blur_ps) - the depth of field's, now the bloom's (2.6.11: the depth of
    // field gone at the player's word)
    ID3DBlob* dofBlurPs = nullptr;
    // 0.23, the torches (torches.cpp): the game's torch layers are not drawn - its glow not at all, its flames noted -
    // and drawn anew once the world is: their light into the picture, then each flame and the glow around it.
    objects::Textures objectTextures;      // 0.23.1, 0.24: the textures that are a frame of a map object
    MapWorld mapWorld;                      // 0.25: the map file - its lamps and the effects the game does not show
    std::vector<torch::Flame> torchFlames;  // this frame's
    // 2.5.4: this frame's flames as the torches' pass had them (the hidden ones too), for the embers rising from
    // them (critters.cpp) - torchFlames is taken by the pass, and the creatures came after it: none ever rose
    std::vector<torch::Flame> critterFlames;
    torch::Keeper torchKeeper;  // 2.6.17: the game's flames kept steady (core/torch.hpp)
    std::vector<FireSpark> fireSparks;      // 0.26: this frame's fire of skills
    std::vector<Firefly> fireflyDraws;      // 0.28: this frame's fireflies the game draws
    bool firefliesLogged = false;
    bool mapFirefliesLogged = false;
    bool mapGlowsLogged = false;
    bool torchDone = false;                 // this frame's are drawn, or could not be
    bool torchesLogged = false;
    bool torchesMergedLogged = false;  // 2.6.18: a torch's second effect taken as the same torch
    std::string uprightToldMap;  // 3.0.18-beta.191: the map the flames' true places were told for
    ID3D12Resource* torchData = nullptr;  // R32G32B32A32 float, a texel a torch: its light's place and strength
    D3D12_RESOURCE_STATES torchDataState = D3D12_RESOURCE_STATE_COPY_DEST;
    UINT torchDataSrv = 0;
    // 2.5: the light in two passes (shaders.cpp torch_light_vs): each light's quad adds into a buffer of light the
    // world's size (R16G16B16A16 float: colour times amount, amount), one pass turns it into the picture.
    ID3DBlob* torchLightVs = nullptr;
    ID3DBlob* torchAccumPs = nullptr;
    ID3DBlob* torchApplyPs = nullptr;
    ID3D12PipelineState* torchAccumPipeline = nullptr;
    ID3D12Resource* torchLight = nullptr;
    D3D12_RESOURCE_STATES torchLightState = D3D12_RESOURCE_STATE_RENDER_TARGET;
    UINT torchLightSrv = kNoSrv;  // 2.5.10: was 0 - see device.cpp, slot 0
    int torchLightW = 0, torchLightH = 0;
    bool torchLightFailed = false;
    bool ensureTorchLight(int w, int h);  // the buffer at this size; false: none (logged once)
    ID3DBlob* torchFirePs = nullptr;
    ID3DBlob* smokePs = nullptr;  // 0.24: the chimneys' smoke (draw.cpp), with the glow's second target and without
    ID3DBlob* smokeGlowPs = nullptr;
    ID3D12PipelineState* torchLightPipelines[4] = {};  // 2.5: the apply pass into the target of 1, 2, 4, 8 samples
    ID3D12PipelineState* torchFirePipelines[5] = {};   // the same, and the world under DLSS (its alpha the mask)
    // 2.7.54: the map warps' own draws shaded anew (draw.cpp, core/portal.hpp partOf), with the glow's second target
    ID3DBlob* portalDrawPs = nullptr;
    ID3DBlob* portalDrawGlowPs = nullptr;
    std::string warpsToldMap;  // the map they were last told for
    std::string stanceToldMap;  // 3.0.18-beta.6: the Taekwon stances' effects told (R-TH7Q4C) - on this map
    int stanceTold = 0;
    ID3DBlob* fireflyPs = nullptr;                      // 0.28: a firefly's dot and halo
    ID3D12PipelineState* fireflyPipelines[5] = {};     // as torchFirePipelines
    ID3DBlob* dustPs = nullptr;                         // 0.29: a cloud of the towers' dust
    ID3D12PipelineState* dustPipelines[5] = {};
    ID3DBlob* rayPs = nullptr;  // 0.30: a beam of the forest's light (draw.cpp), with the glow's second target
    ID3DBlob* rayGlowPs = nullptr;
    std::vector<RayPart> rayParts;  // 0.30: this frame's faces of the forest's beams: dust and light where they fall
    // 0.32, the characters' shadows (actor_shadows.cpp): their layers laid on the ground into a half-sized mask,
    // softened, multiplied into the picture before the characters are drawn.
    ID3DBlob* shadowVs = nullptr;
    ID3DBlob* shadowPs = nullptr;
    ID3DBlob* shadowBlurPs = nullptr;
    ID3DBlob* shadowApplyPs = nullptr;
    ID3D12PipelineState* shadowQuadPipeline = nullptr;
    ID3D12PipelineState* shadowBlurPipeline = nullptr;
    ID3D12PipelineState* shadowApplyPipelines[4] = {};
    ID3D12Resource* shadowMask[2] = {};
    D3D12_RESOURCE_STATES shadowMaskState[2] = {};
    UINT shadowMaskSrv[2] = {};
    int shadowMaskW = 0, shadowMaskH = 0;
    bool shadowMaskFailed = false;
    bool actorShadowsDone = false;   // this frame's are in, or could not be
    bool actorShadowsDrawn = false;  // and the game's round ones with them: not drawn on their own
    bool actorShadowsLogged = false;
    bool sceneDepthFresh = false;  // 0.39.2: sceneDepth holds the depth as it is now (copySceneDepth)
    bool mapOutdoors = false;  // the map is a field or a town (core/outdoors.hpp)
    // 3.0.18-beta.252 (R-9UNG8S «в замке трава плоская с отражением»): our grass grows here (core grassGrows) - on a
    // castle's grounds only once its halls' floors are known (MapWorld::hallsKnown), and never on them (dropHalls)
    bool mapGrass = false, mapCastle = false, hallsLogged = false;
    bool grassHere() const { return mapGrass && (!mapCastle || mapWorld.hallsKnown()); }
    float mapShine = 0.0f;     // 2.5.17: how much its floor reflects under a roof (core/outdoors.hpp floorShine)
    // 0.34, haze and fog (haze.cpp); 2.6.8: the far haze and the dungeons' dark and fog gone at the player's word -
    // the low mists left: the morning's over the fields and the towns, a swamp's.
    ID3DBlob* mistPs = nullptr;
    ID3D12PipelineState* mistPipelines[4] = {};
    bool mistDone = false;
    bool mistLogged = false;
    // 3.0.19-beta.6 (the 3D view, core/view3d; haze.cpp applySky3d): a sky where nothing is drawn, a haze to it
    ID3DBlob* sky3dPs = nullptr;
    ID3D12PipelineState* sky3dPipelines[4] = {};
    bool sky3dDone = false;
    // 3.0.20-beta.50 (the owner's «делай 1-9», 2 - a trial; core/sun_shadows, sun_shadows.cpp): real shadows in the 3D
    // view - the map's own models and ground (the own ground's, whole on the card in buffers of their own) seen from
    // the sun's side into a map of depths, laid over the picture before its blended draws; the own ground drawn with
    // its light without the painted shadows meanwhile ([view3d] shadows, off at first)
    ID3DBlob* sunCasterVs = nullptr;
    ID3DBlob* sunCasterPs = nullptr;
    ID3DBlob* sunShadowPs = nullptr;
    ID3D12PipelineState* sunCasterPso = nullptr;
    ID3D12PipelineState* sunShadowPipelines[4] = {};
    ID3D12Resource* sunMap = nullptr;
    D3D12_RESOURCE_STATES sunMapState = D3D12_RESOURCE_STATE_DEPTH_WRITE;
    UINT sunMapSrv = kNoSrv;
    ID3D12Resource* sunVertices = nullptr;  // x y z, u v a vertex: the ground's, then the models'
    ID3D12Resource* sunIndices = nullptr;   // the ground's in one run, then the models' a texture a run
    // their pictures the own ground's modelIds; 3.0.27-beta.24 (moc_fild12: a thin dark line along its south edge): the
    // makers' filler's cells none while the picture leaves them out (OwnState::fillerLeftOut), the near ring's healed
    // band drawn there instead
    std::vector<sun_shadows::CasterRun> sunRuns;
    uint64_t sunVertexBytes = 0, sunIndexBytes = 0;
    // 3.0.27-beta.78 (F183): a map's parts of them on their way onto the card, a piece at a time (putUpSun)
    struct SunGoing {
        uint32_t of = 0;                     // the own ground (its serial) whose they are; 0 none
        bool begun = false, done = false;    // the buffers made for them; all up - or none to be
        uint64_t vertices = 0, indices = 0;  // bytes of the buffers up so far
        int topsRow = 0;                     // rows of the tops
        sun_shadows::Tops tops;              // worked out here, the map read without them
        sun_shadows::Casters casters;
        double ms = 0.0, bytes = 0.0, pausesBytes = 0.0;  // the renderer's time; all of it; what the load's pauses took
    } sunGoing;
    // 3.0.27-beta.60 (F147): the same map's own tops for the pass (core sun_shadows::Tops) - the heights drawn, what of
    // the real shadow each place takes and the light painted there; none (the mesh cut another way): as before
    ID3D12Resource* sunTops = nullptr;
    D3D12_RESOURCE_STATES sunTopsState = D3D12_RESOURCE_STATE_COPY_DEST;
    UINT sunTopsSrv = kNoSrv;
    int sunTopsWidth = 0, sunTopsHeight = 0;
    bool sunTopsUp = false;
    bool sunShadowsFailed = false, sunShadowsDone = false, sunlessDrawn = false;
    std::string sunShadowsLogged;
    // wanted on this map (Set): the switch, the 3D view under the open sky, shaders made; and drawn (Wanted) in a
    // picture whose camera is known - a loading one's is not (3.0.27-beta.78)
    bool sunShadowsSet() const {
        return effects.sunShadows3d && !sunShadowsFailed && sunCasterVs && sunCasterPs && sunShadowPs &&
               camera::wideView() && mapOutdoors;
    }
    bool sunShadowsWanted() const { return sunShadowsSet() && viewToWorldValid; }
    bool sunShadowsReady(const OwnGround& g);  // wanted, and its buffers and the sunless light up: drawn this picture
    bool sunWaits(const OwnGround& g) const;   // what the map's reader worked out for them waits to go up
    bool putUpSun(const OwnGround& g, bool pause, int inList);  // as much of it as there is time for
    struct SunTurn;
    bool putSunlessLight(const OwnGround& g, SunTurn& turn);
    bool putSunCasters(const OwnGround& g, SunTurn& turn);
    bool beginSunBuffers(const OwnGround& g, const sun_shadows::Casters& casters);
    bool putSunBuffer(ID3D12Resource* into, const void* from, uint64_t all, uint64_t& up, D3D12_RESOURCE_STATES last,
                      SunTurn& turn);
    bool putSunTops(const sun_shadows::Tops& tops, SunTurn& turn);
    bool sunShadowsDue() const { return sunlessDrawn && !sunShadowsDone; }
    bool applySunShadows();  // once a picture, after the own ground, before the blended draws; false: lost
    // 3.0.27-beta.74 (F179): what sunMap holds - the casters of which own ground (its serial; 0: none, or not all of
    // them), the makers' filler left out or not, from which box - drawn anew when one of them is another
    uint32_t sunMapOf = 0;
    bool sunMapFiller = false;
    sun_shadows::Box sunMapBox;
    uint32_t sunMapDrawn = 0;  // the pictures of the minute it was drawn anew in (the own ground's line)
    bool drawSunMap(const OwnGround& g, const sun_shadows::Box& box, Constants& c);
    // 3.0.20-beta.48: the sky laid where nothing is drawn before the world's blended draws (they stay over it), the
    // haze over what is drawn at the world's end as before
    ID3DBlob* sky3dHazePs = nullptr;
    ID3D12PipelineState* sky3dHazePipelines[4] = {};
    bool skyFillDone = false;
    // 3.0.22-beta.19 (R-QB3SBW): the game's own fog this frame - drawn on the world (draw.cpp), over the 3D sky's
    // horizon
    bool frameFogSeen = false;
    float frameFog[3] = {0.0f, 0.0f, 0.0f};
    bool skyFillDue() const {
        return sky3dPs && sky3dHazePs && camera::wideView() && groundDrawn && !skyFillDone && viewToWorldValid;
    }
    bool applySkyFill();
    bool skyPass(bool fill);
    std::string sky3dLogged;  // the map it was told on
    std::string caveLookLogged;  // 3.0.24-beta.11
    // 0.73, light in the air (haze.cpp, shafts_ps): the torches' pass leaves its lights' count.
    ID3DBlob* shaftsPs = nullptr;
    // 2.5.7: drawn into a half-size target (no blending), then added over the world from it (half_over_ps)
    ID3D12PipelineState* shaftsHalfPipeline = nullptr;
    ID3D12PipelineState* halfAddPipelines[4] = {};
    ID3D12Resource* shaftsTarget = nullptr;
    D3D12_RESOURCE_STATES shaftsState = D3D12_RESOURCE_STATE_RENDER_TARGET;
    // 3.0.22-beta.11 (core/horizon; horizon.cpp): the horizon panorama's strip - [0] its land's colour and coverage
    // (the sky passes' t1), [1] the normal, the shadow and the haze (t0); 3.0.24-beta.58: baked on the CPU by the
    // baker's thread (the map's real neighbours), its rows copied in a few a frame (horizonShow)
    ID3D12Resource* horizonTex[2] = {nullptr, nullptr};
    D3D12_RESOURCE_STATES horizonState[2] = {D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_COPY_DEST};
    UINT horizonSrv[2] = {0, 0};
    int horizonW = 0, horizonH = 0;
    HorizonBaker horizonBaker;
    HorizonBaker::Result horizonPending;  // taken, its rows going up
    realhz::Show horizonShow;
    bool horizonShown = false, horizonFailed = false;
    float horizonFade = 0.0f;
    void horizonFrame();  // the sky's fill pass, first: the strip asked, taken, its next rows up; whether shown now
    bool askHorizon(std::string& key);
    bool takeHorizon();
    void showHorizon(const std::string& key);
    bool horizonLoads = false;  // 3.0.27-beta.71: asked for while the map loads, not all of it up yet (idle)
    bool horizonTextures(int w, int h);
    bool horizonUploadRows();  // false: no room in the frame's upload buffer (the next frame)
    UINT shaftsSrv = 0;
    int shaftsWidth = 0, shaftsHeight = 0;
    bool shaftsDone = false;
    UINT shaftLights = 0;
    UINT skillAirFirst = 0, skillAirEnd = 0;  // 2.7.36: the skills' lights in that list - a third of the air's glow
    // 0.72, reflections on the floor (haze.cpp, floor_reflect_ps).
    ID3DBlob* floorReflectPs = nullptr;
    ID3DBlob* halfOverPs = nullptr;  // 0.86: at half the size, then laid over
    ID3D12PipelineState* floorReflectPipeline = nullptr;
    ID3D12PipelineState* halfOverPipelines[4] = {};
    ID3D12Resource* floorTarget = nullptr;
    D3D12_RESOURCE_STATES floorState = D3D12_RESOURCE_STATE_RENDER_TARGET;
    UINT floorSrv = 0;
    int floorWidth = 0, floorHeight = 0;
    bool floorReflectDone = false;
    bool floorReflectLogged = false;
    // 0.35, heat haze (heat.cpp): the spots the torches' pass gathers, read aside from the picture's copy.
    ID3DBlob* heatPs = nullptr;
    ID3D12PipelineState* heatPipelines[4] = {};
    ID3D12Resource* heatData = nullptr;
    D3D12_RESOURCE_STATES heatDataState = D3D12_RESOURCE_STATE_COPY_DEST;
    UINT heatDataSrv = 0;
    std::vector<HeatSpot> heatSpots;
    std::vector<FireSpark> portalSparks;  // 0.38: this frame's portals' draws (their middles), gathered by place
    std::vector<PortalTrack> portalTracks;  // 0.39.1: the portals followed from frame to frame
    float portalTime = 0.0f;
    bool heatDone = false;
    bool heatLogged = false;
    bool mapDesert = false;  // core/outdoors.hpp
    // 0.39, the driver's own weather (weather.cpp) on the map's list (core/weather.hpp).
    ID3DBlob* weatherPs = nullptr;
    ID3D12PipelineState* weatherPipelines[4] = {};
    // 3.0.5-beta.19: the particles as small quads (weather_vs, weather_quad_ps) - not sand's
    ID3DBlob* weatherVs = nullptr;
    ID3DBlob* weatherQuadPs = nullptr;
    ID3D12PipelineState* weatherQuadPipelines[4] = {};
    // 3.0.19-beta.40: in the 3D view the particles in the world round the eye (weather3d_vs, weather3d_ps; core/
    // weather3d) - blown by the shared wind as far as weather3dDrift (world units, x and z) so far
    ID3DBlob* weather3dVs = nullptr;
    ID3DBlob* weather3dPs = nullptr;
    ID3DBlob* modelVs = nullptr;  // 3.0.20-beta.11: the game's still models from the card (game_models.cpp)
    ID3DBlob* groundVs = nullptr;  // 3.0.20-beta.23: the own ground from the card (own_ground.cpp)
    ID3DBlob* leafVs = nullptr;  // 3.0.20-beta.33: the game's models' leaves from the card (game_models.cpp)
    ID3D12PipelineState* weather3dPipelines[4] = {};
    std::string weather3dLogged;
    float weather3dDrift[2] = {0.0f, 0.0f};
    bool applyWeather3d(int kind, const weather3d::Field& field);  // false: lost
    ID3DBlob* splashPs = nullptr;  // 0.64: the rain's splashes
    ID3DBlob* waterfallPs = nullptr;  // 0.65: the maps' waterfalls (waterfalls.cpp)
    // 0.65: [display] hdr - the back buffer HDR10 (R10G10B10A2, PQ) where the window's monitor shows HDR
    bool hdrWanted = false, hdrOn = false, hdrDecided = false, blitHdr = false;
    float hdrHighlights = 1.0f;  // 3.0.26-beta.20: [display] hdr_highlights - 0..1 of the most over white
    DXGI_FORMAT swapFormat = DXGI_FORMAT_B8G8R8A8_UNORM;
    ID3D12PipelineState* presentHdrPipeline = nullptr;
    void decideHdr();
    ID3D12PipelineState* hdrPipeline();
    ID3D12PipelineState* waterfallPipelines[4] = {};
    bool waterfallsDone = false, waterfallsLogged = false;
    ID3D12PipelineState* splashPipelines[4] = {};
    bool weatherDone = false;
    bool weatherLogged = false;
    weather::Kind mapWeather = weather::Kind::None;
    weather::Kind mapWeatherChosen = weather::Kind::None;  // 3.0.25-beta.5: as chosen, before the season's change
    ID3DBlob* lavaPs = nullptr;     // 0.31: a cell of lava (draw.cpp), with the glow's second target
    ID3DBlob* lavaGlowPs = nullptr;
    std::string mapName;                    // the map the game shows (setMap)
    loadparts::Load mapLoad;                // 3.0.27-beta.72 (F176): what its load's time goes to, for the log
    trees::Season mapSeason = trees::Season::Green;  // 1.7: its trees' (core/trees.hpp)
    seasons::Look mapYear;  // 1.20: the year on its ground (core/seasons.hpp); 3.0.22-beta.24: as shown now
    // 3.0.22-beta.24 (the owner 19.11 «делай 1-4», 3): the year the map goes to - shown little by little
    // ([effects] season_fade, core seasons::ease); yearAt: the last step's time (steady seconds), -1 none yet
    seasons::Look yearTarget;
    double yearAt = -1.0;
    // 1.22: the shared wind (core/wind.hpp), once a frame (weather.cpp updateWind): its way in the world, its way on
    // the screen (the view's x axis), and what it has carried the weather (pixels) so far (2.7.17: the sky's clouds
    // gone with the sky)
    wind::Wind windNow;
    float windScreenX = 0.0f, windClock = -1.0f;
    wind::Drift weatherDrift;
    bool windShared() const { return effects.sharedWind && viewToWorldValid; }
    void updateWind();
    living::Place mapPlace;                          // 1.7: its small details (core/living.hpp)
    int minuteNow() const { return effects.dayNow >= 0 ? effects.dayNow : living::localMinute(); }  // 2.6.11
    LeafLook leafLook() const;  // 1.7: the trees' settings for leafShading (draw.cpp)
    std::vector<FireSpark> lavaCells;       // 0.31: this frame's cells of lava: their middles light around them
    bool lavaLogged = false;
    effect_clock::Clock effectClock;  // the waves' time starts with the first water
    uint64_t waterCells = 0;     // drawn as modern water this run, for the log
    HMODULE api = nullptr;  // setApi
    // GPU time (0.10.4): timestamps around every list and the upscale, read when the slot comes round again, and a
    // log line every half a minute - how much of each frame the card spends on the picture, and DLSS's part of it.
    ID3D12QueryHeap* timer = nullptr;  // kTimes per slot: list start and end, upscale's, AI textures'
    ID3D12Resource* timerBuffer = nullptr;
    const UINT64* timerData = nullptr;  // mapped for good
    UINT64 timerFrequency = 0;
    UINT64 gpuTicks = 0, upscaleTicks = 0, aiTicks = 0;
    uint32_t gpuFrames = 0;
    // 3.0.24-beta.44 (the laptop's effects run: the water ~14 ms in Alberta, more than its shader explains): the water's
    // draws in the 30 s and their faces' pixels (core/water quadArea) - drawn more than once if over the water seen
    uint64_t waterDrawTally = 0, waterOwnTally = 0;
    double waterAreaTally = 0.0;
    ULONGLONG gpuSince = 0;
    void readTimes(Slot& s, UINT index);  // the slot's last list has finished
    // 0.39.2: an effect's GPU time, between these two in one list (an effect that starts a new list is not timed).
    uint64_t effectTicks[kEffectTimes] = {};
    uint64_t effectSerial[kEffectTimes] = {};
    double effectMs[kEffectTimes] = {};  // 0.76: the last half minute's, ms a frame (Renderer::effectCosts)
    bool effectMsKnown = false;
    // 2.2.1: the last half second's, for the frame counter and the console (Renderer::gpuTiming)
    UINT64 recentGpu = 0, recentUpscale = 0, recentEffect[kEffectTimes] = {};
    uint32_t recentFrames = 0;
    ULONGLONG recentSince = 0;
    LONGLONG recentSwapMark = 0, recentCpuMark = 0;  // 3.0.19-beta.8: the present's and the drawing's, the half second
    GpuTiming recent;
    void effectBegin(EffectTimer e);
    void effectEnd(EffectTimer e);
    void noteGpuFrame();                   // after a present
    // 3.0.5-beta.2 (the user: «давай сделаем анализ, где именно идет больше всего расчетов»): [debug] profile - each
    // list cut into spans at marks (crumb()'s passes and the frame's own: clears, uploads, the picture put together,
    // into the window), a time stamp each resolved at submit and read as its slot comes round; the processor's clock
    // at each; the frames and the processor's waits at each present - the tally every 10 s (core/frame_profile.hpp)
    ID3D12QueryHeap* profileHeap = nullptr;  // kMarks12 a slot
    ID3D12Resource* profileBuffer = nullptr;
    const UINT64* profileData = nullptr;  // mapped for good
    bool profileWanted = false, profileOn = false, profileFailed = false;
    frame_profile::Window profileWindow;
    frame_profile::Flush profileFlush;  // 3.0.5-beta.6: every 10 s, or at the graphics test's cuts
    ULONGLONG profileSince = 0;
    LONGLONG profileShown = 0;  // the processor's clock at the last present
    LONGLONG profileSeen[5] = {};  // cpuTicks, fenceTicks, pacerTicks, swapTicks, reflexTicks then
    double qpcPerMs = 1.0;
    // 3.0.27-beta.71 (frame_profile::Looks): one frame in 31 cut into the same spans in every game - the card's in one
    // line of the log, with the others of its half minute
    frame_profile::Looks looks;
    frame_profile::Window lookedWindow;
    double lookedInterface = 0.0;  // 3.0.27-beta.73 (core/covered): the game's pixels under its interface's triangles
    bool looking = false;  // the frame being made is one of them
    void setProfile(bool on) { profileWanted = on; }
    bool marking() const { return profileOn || slots[slot].looked; }  // the list being made is cut into spans
    bool stampsMade();    // the stamps' heap and buffer, at the first need
    void profileStart();  // in begin(), between lists: on or off as asked
    void profileMark(const char* name);  // a span begins (the same name as the last: it goes on)
    void profileRead(Slot& s, UINT index);  // the slot's last list has finished
    void profilePresent();  // after a present
    void profileRelease();
    void (*onDevice)(void*, ID3D12Device*) = nullptr;  // setOnDevice
    void* onDeviceContext = nullptr;
    // Frame generation: the back buffer's picture without the interface and the interface alone (upscaler.hpp).
    ID3D12Resource* hudless = nullptr;
    ID3D12Resource* uiCopy = nullptr;
    D3D12_RESOURCE_STATES hudlessState = D3D12_RESOURCE_STATE_RENDER_TARGET;
    D3D12_RESOURCE_STATES uiCopyState = D3D12_RESOURCE_STATE_RENDER_TARGET;
    UINT hudlessSrv = 0, uiCopySrv = 0;
    UINT generationWidth = 0, generationHeight = 0;
    bool renderStarted = false;  // renderStart() told for this frame
    int width = 0;  // the target: the game's size times scale
    int height = 0;
    int gameWidth = 0;  // the client's size
    int gameHeight = 0;
    double scale = 1.0;  // k: game pixels -> target pixels (stage 3)
    bool uiSharp = true;  // [display] ui_filter = sharp
    ViewportCmd gameViewport;  // the client's viewport, in game pixels
    D3D12_VIEWPORT viewport{};
    D3D12_RECT scissor{};
    // The game-sized helper: the target shrunk for reading back, the client's pixels before they are stretched in.
    ID3D12Resource* gameSized = nullptr;
    D3D12_RESOURCE_STATES gameState = D3D12_RESOURCE_STATE_COPY_DEST;
    UINT gameSrv = 0;
    ID3D12Resource* readback = nullptr;
    // 0.54: the screenshot - the back buffer copied before Present, written after it
    ID3D12Resource* shotBuffer = nullptr;
    UINT64 shotSize = 0;
    UINT shotPitch = 0;
    int shotWidth = 0, shotHeight = 0;
    std::string shotPath;
    UINT64 readbackSize = 0;

    std::unordered_map<uint32_t, Texture> textures;
    // 3.0.18-beta.204 (R-7XY449: the ground white): a texture drawn that is not there is drawn white - told once each
    std::vector<uint32_t> whiteTold;
    void noteDrawnWhite(uint32_t id, int stage);
    uint32_t nextTexture = 1;
    uint32_t white = 0;

    ID3D12RootSignature* root = nullptr;
    ID3DBlob* drawVs = nullptr;
    ID3DBlob* drawPs = nullptr;
    ID3DBlob* presentVs = nullptr;
    ID3DBlob* presentPs = nullptr;
    ID3D12PipelineState* presentPipelines[4] = {};  // copies into a target of 1, 2, 4 or 8 samples (stage 4)
    std::unordered_map<uint64_t, ID3D12PipelineState*> pipelines;
    std::string pipelineFile;  // the saved keys (1B review M8): every new pipeline is added to it

    HWND window = nullptr;
    IDXGISwapChain3* swapChain = nullptr;
    ID3D12Resource* backBuffers[2] = {nullptr, nullptr};
    D3D12_RESOURCE_STATES backStates[2] = {D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_PRESENT};
    Rect picture;  // where present() last put the picture in the window, for the log
    UINT swapWidth = 0;
    UINT swapHeight = 0;
    UINT failedWidth = 0;  // a swap chain of this size could not be made: not retried every frame
    UINT failedHeight = 0;
    RetryTimer swapRetry{1000};  // that size is tried again after a second (stage 3 review M1)
    bool tearingSupported = false;
    HANDLE presentSurface = nullptr;  // part 3: a composition surface instead of the game's window
    bool surfaceNoted = false;        // the log has said frame generation stays off on it
    bool refused = false;             // the game's window took no swap chain from this process
    // 3.0.19-beta.9 (R-T8FGMM, [renderer] cross_present; gpu/cross_present.cpp): the frames shown through the card
    // the game's monitor hangs off when it is another than the one drawing (a laptop's AMD drawing, its screen on the
    // Intel: 201 ms in every present). backBuffers are then this card's own pictures; each frame is copied into a
    // buffer both cards see (a cross-adapter heap) and handed over by a shared fence; the screen's card copies it
    // into its swap chain's buffer and presents it.
    struct Cross {
        bool wanted = false;  // the option, as the present brought it
        bool on = false;      // the swap chain is the screen's card's now
        bool failed = false;  // its making failed once: the usual way until the option changes
        std::string card;     // the screen's card's name
        ID3D12Device* device = nullptr;
        ID3D12CommandQueue* queue = nullptr;
        ID3D12CommandAllocator* allocators[2] = {nullptr, nullptr};
        ID3D12GraphicsCommandList* list = nullptr;
        ID3D12Fence* fence = nullptr;  // that card's own work done
        HANDLE event = nullptr;
        UINT64 value = 0, done[2] = {0, 0};
        ID3D12Heap* heapHere = nullptr;  // the buffers both cards see: this card's view and that one's
        ID3D12Heap* heapThere = nullptr;
        ID3D12Resource* bufHere[2] = {nullptr, nullptr};
        ID3D12Resource* bufThere[2] = {nullptr, nullptr};
        ID3D12Fence* handHere = nullptr;  // the frame copied over: signalled here, waited for there
        ID3D12Fence* handThere = nullptr;
        UINT64 handed = 0;
        ID3D12Resource* back[2] = {nullptr, nullptr};  // the screen's card's swap chain buffers
        UINT pitch = 0, width = 0, height = 0;
        UINT index = 0;  // which of backBuffers this frame draws into
        int told = 0;
    } cross;
    bool crossDevice(HWND hwnd);              // the screen's card's device when it is another one; false: none
    bool crossBuffers(UINT w, UINT h);        // this size's pictures, shared buffers and the swap chain's buffers
    void crossReleaseBuffers();
    void crossRelease();                      // everything, the screen's card's device too
    void crossCopy(UINT index);               // in the frame's list: its picture into the shared buffer
    HRESULT crossPresent(UINT index, UINT sync, UINT flags);  // that card copies it into its buffer and presents
    FramePacer pacer;  // 0.85: [frames] fps_limit
    // 2.5.25: frame generation kept under the refresh of the window's monitor (core/frame_fit.hpp), asked again every
    // few seconds - the window may go to another monitor; and how Windows shows the swap chain, logged on a change
    int refreshHz = 0;
    ULONGLONG refreshAsked = 0;
    int fitLogged = -1;
    RECT presentationWindow{}, presentationMonitor{};  // as last logged: the client area and its monitor, real pixels
    ULONGLONG presentationAsked = 0;
    int pacedLimit(int fpsLimit);  // the pacer's for this present
    void notePresentation();       // after a present
    // 0.86: the processor's time in the driver's drawing (execute, present until its wait), for the log
    LONGLONG cpuTicks = 0;
    // 2.1.1: where a frame's time goes besides the drawing - waiting for the card (a slot's fence), the frame limit's
    // wait, the swap chain's present - for the log next to cpuTicks (the game's own wait is the bridge's, remote.cpp)
    LONGLONG fenceTicks = 0, pacerTicks = 0, swapTicks = 0;
    LONGLONG idleTicks = 0;  // 3.0.28-beta.47: the bridge's loop with no message of the game's; never begun anew
    // 3.0.29-beta.1: the frame's messages besides what the counters tell, by name; the counters as one began
    std::vector<std::pair<const char*, LONGLONG>> handledTicks;
    LONGLONG handlingKnown = 0;
    LONGLONG knownTicks() const { return cpuTicks + pacerTicks + swapTicks + reflexTicks; }
    // 3.0.27-beta.70 (F173): of cpuTicks the own world's pieces put up onto the card; the marks at the picture before's
    // turn for them, and the time this one has left (core/put_up mostMs)
    LONGLONG putTicks = 0, putMarkAt = 0, putMarkWork = 0;
    double putMost = 0.0;
    void takePutTime();
    bool idleWork() const;  // a new map's world waits to go up, the map not seen yet
    int idle();  // a little of it, the renderer's loop without a message: ms to wait for one before the next of it
    LONGLONG reflexTicks = 0;  // 2.5.26: Reflex's sleep after the present (Upscaler::afterPresent)
    // 3.0.19-beta.22 (R-8HBYXU «всеравно тормозит»: the drawing 11.8 ms a frame in the 3D view, no parts known): the
    // processor's time of the passes that read the game's draws or make the own world's, for the log next to cpuTicks
    // 3.0.20-beta.16 (R-GZDPF9: «the own ground» 4.28 ms with our models and their leaves in it): kCpuGameModels the
    // game's models by us wherever drawn (taken out of the own ground's), kCpuGameLeaves their leaves
    // 3.0.20-beta.18 (the owner's «ок», item 1 - R-DHG86V: «the own ground» the dearest of 29-66 long frames in 30 s,
    // 8.8-15.7 ms at most): its parts apart - its chunks made (their colours too), put into draws, the models past the
    // far plane, uploaded and drawn
    enum CpuPart { kCpuGroundNotes, kCpuCasters, kCpuOwnGroundNotes, kCpuOwnGround, kCpuOwnWater, kCpuOwnModelNotes,
                   kCpuActorShadows, kCpuGameModels, kCpuGameLeaves, kCpuOwnChunks, kCpuOwnDraws, kCpuFarModels,
                   kCpuOwnUpload, kCpuSeams, kCpuUnder, kCpuGrass, kCpuAnime, kCpuOver, kCpuParts };
    // 3.0.19-beta.26 (R-24ZKYP: «the rest» 9.7-11.7 ms): the record's parts around them - the vertices' upload, the
    // textures' uploads, the draws (with the parts above in them), the list's submit; the rest: the present's passes
    LONGLONG geometryTicks = 0, texturesTicks = 0, drawsTicks = 0, submitTicks = 0;
    LONGLONG cpuPartTicks[kCpuParts] = {};
    LONGLONG partsInDraws = 0;  // 3.0.29-beta.43: of them within the game's draws (drawsTicks)
    // 3.0.20-beta.37 (the owner's «6,7,8,9», 9): the game's draws' own work by their kind (without the parts above in
    // them) - which of them the renderer's thread spends «the game's draws themselves» on
    enum DrawKind { kKindUi, kKindGround, kKindSolid, kKindQuads, kKindEffects, kKindBlended, kDrawKinds };
    LONGLONG kindTicks[kDrawKinds] = {};
    uint64_t kindDraws[kDrawKinds] = {};
    LONGLONG partsNow() const {
        LONGLONG sum = 0;
        for (const LONGLONG t : cpuPartTicks) sum += t;
        return sum;
    }
    // 3.0.19-beta.51 (R-EWK4E4, core/frame_pace): the counters above at the last present - a frame's spans are their
    // growth since (zeroed with them every 30 s); its long frames for the log beside them; the last present a
    // loading picture's or one behind another window (the next one's time spans it - not counted either)
    struct PaceMarks {
        LONGLONG at = 0, cpu = 0, pacer = 0, swap = 0, reflex = 0, geometry = 0, textures = 0, draws = 0, submit = 0;
        LONGLONG parts[kCpuParts] = {};
        LONGLONG inDraws = 0;                       // 3.0.29-beta.43: partsInDraws
        LONGLONG card = 0;                          // 3.0.19-beta.52: fenceTicks
        LONGLONG idle = 0;                          // 3.0.28-beta.47: idleTicks
        uint64_t runCycles = 0, runTsc = 0;         // runCycles, runTsc
        uint32_t drawn = 0;                         // drawsGathered
    };
    // 3.0.19-beta.52 (R-GHP9SJ: the long frames' drawing slower in every part at once): the thread's cycles and the
    // time stamp counter's ticks over the same spans as cpuTicks (gpu/thread_run) - how much of its drawing it ran
    uint64_t runCycles = 0, runTsc = 0;
    PaceMarks paceMarks;
    framepace::DrawnTally paceTally;
    double paceUsual = 16.7;  // 3.0.28-beta.39: a usual frame's length, the jerks told of so far
    int jerksTold = 0;
    bool paceSkipped = true;
    void notePace(bool counts);  // at a present, after the swap chain's
    struct CpuTime {
        LONGLONG& total;
        LARGE_INTEGER start{};
        explicit CpuTime(LONGLONG& t) : total(t) { QueryPerformanceCounter(&start); }
        ~CpuTime() { stop(); }
        void stop() {
            if (!start.QuadPart) return;
            LARGE_INTEGER now;
            QueryPerformanceCounter(&now);
            total += now.QuadPart - start.QuadPart;
            start.QuadPart = 0;
        }
    };
    // 3.0.20-beta.16: a part timed within another's span - its time its own, taken out of the other's
    struct CpuTimeWithin {
        LONGLONG& own;
        LONGLONG& outer;
        LARGE_INTEGER start{};
        CpuTimeWithin(LONGLONG& mine, LONGLONG& around) : own(mine), outer(around) { QueryPerformanceCounter(&start); }
        ~CpuTimeWithin() { stop(); }
        void stop() {  // 3.0.20-beta.18: ended before its scope
            if (!start.QuadPart) return;
            LARGE_INTEGER now;
            QueryPerformanceCounter(&now);
            own += now.QuadPart - start.QuadPart;
            outer -= now.QuadPart - start.QuadPart;
            start.QuadPart = 0;
        }
    };

    // 3.0.29-beta.43 (the code audit 31.12: Morroc's 47-126 ms were «the game's draws themselves» in the log, the
    // strips of its seams in truth): a pass begun from within the game's draws - its time its part's, but for what
    // the parts it calls count themselves. For a pass that is due: the clock is not asked at each draw
    bool timed(CpuPart part, bool (Impl::*pass)()) {
        const LONGLONG before = partsNow();
        LARGE_INTEGER from, to;
        QueryPerformanceCounter(&from);
        const bool ok = (this->*pass)();
        QueryPerformanceCounter(&to);
        cpuPartTicks[part] += std::max<LONGLONG>(to.QuadPart - from.QuadPart - (partsNow() - before), 0);
        return ok;
    }

    // 3.0.27-beta.72 (F176): a stretch of a map's load noted by its kind; between the loads nothing is asked
    struct LoadNote {
        loadparts::Load* const load;
        const loadparts::Note kind;
        const uint32_t count;
        LARGE_INTEGER from{};
        LoadNote(loadparts::Load& of, loadparts::Note k, size_t n = 1)
            : load(of.going() ? &of : nullptr), kind(k), count(uint32_t(n)) {
            if (load) QueryPerformanceCounter(&from);
        }
        ~LoadNote();
        LoadNote(const LoadNote&) = delete;
        LoadNote& operator=(const LoadNote&) = delete;
    };

    // Geometry of the record being executed, copied into the upload buffer once per execute().
    D3D12_GPU_VIRTUAL_ADDRESS vertexBase = 0;
    D3D12_GPU_VIRTUAL_ADDRESS indexBase = 0;
    UINT indexBytes = 0;
    UINT64 listSerial = 0;    // counts the lists begin() opened
    UINT64 geometryList = 0;  // the list that geometry was uploaded for: a later list uploads it again
    // 3.0.28-beta.22: the game's record's, where they went up - taken again after a pass of ours put its own up
    geometry::Kept gameGeometry;
    void keepGeometry(const FrameRecord& rec);  // those just put up
    bool takeGeometry(const FrameRecord& rec);  // false: not this record's, or of another list
    UINT64 geometryAgain = 0, geometrySpared = 0;  // whole copies made again, and those spared (their bytes)
    bool geometryTold = false;
    // Bindings already set on the open command list (reset by begin()).
    ID3D12PipelineState* boundPipeline = nullptr;
    uint64_t boundTextures = ~0ull;
    uint64_t boundSamplers = ~0ull;
    int pass = kPassNone;

    // device.cpp
    bool begin();
    void submit();
    void waitSlot(Slot& s);
    void waitIdle();
    void retireDying();  // after execute() has submitted: the dying textures go with that submission
    void failed(uint32_t place, const char* what, HRESULT hr);
    bool createTarget(int w, int h, UINT n, ID3D12Resource*& rt, ID3D12Resource*& ds);
    bool createUpscaleTargets(int targetW, int targetH);  // part 3: false (and nothing kept) when it cannot
    void releaseUpscaleTargets();
    void stopUpscaling();  // for the rest of the run: the world at the target's size, without jitter
    void startFrame();   // the first command after a present: a clean interface layer
    bool composite();    // the world upscaled and the layer on top, into the target; false: lost
    void nextJitter();
    UINT supportedSamples(UINT want);  // the most samples up to `want` the card has for the target and its depth
    // The target with one sample per pixel, for blit() and copies: itself, or resolved into `resolved` (stage 4).
    struct Readable {
        ID3D12Resource* resource;
        D3D12_RESOURCE_STATES* state;
    };
    Readable readableTarget();
    bool scaled() const { return width != gameWidth || height != gameHeight; }
    void applyViewport();
    // false: there is no list to record into (the GPU is lost) - the caller stops too
    bool blit(ID3D12Resource* src, D3D12_RESOURCE_STATES& srcState, UINT srcSrv, int srcW, int srcH,
              const float srcRect[4], D3D12_CPU_DESCRIPTOR_HANDLE dst, const Rect& dstRect, int dstW, int dstH,
              float sharpen = -1.0f, UINT dstSamples = 1, bool over = false, bool copy = false);
    bool ensureGenerationTargets(UINT w, UINT h);  // frame generation's two back-buffer-sized textures
    bool growUpload(Slot& s, UINT64 size);
    Upload allocUpload(UINT64 size, UINT64 alignment);
    void transition(ID3D12Resource* r, D3D12_RESOURCE_STATES& state, D3D12_RESOURCE_STATES to);
    UINT allocSrv();
    D3D12_CPU_DESCRIPTOR_HANDLE cpuSrvHandle(UINT i) const;
    D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle(UINT i) const;
    D3D12_CPU_DESCRIPTOR_HANDLE dsvHandle(UINT i = kDsvTarget) const;
    bool ensureSwapChain(HWND hwnd, UINT w, UINT h, bool wantTearing);
    void releaseSwapChain();
    void clear(const ClearCmd& c);
    void setViewport(const ViewportCmd& v);
    void upload(const FrameRecord& rec, const UploadCmd& u);
    // its pixels, its sprite cells (u.slotCount of them), the record's all pixels (a dyed cell's own colours)
    void upload(const UploadCmd& u, const uint32_t* px, const SpriteCell* cells, const uint32_t* pixels);
    // 3.0.27-beta.78 (F183): a picture of ours straight from where it lies - until then the world's 200 MB were copied
    // into a record first. own: never the AI pack's; fullFrom: the pack knows it by that format's texels
    void uploadOurs(uint32_t texture, uint32_t level, const Rect& rect, const uint32_t* argb,
                    PixelFormat fullFrom = PixelFormat::Unknown, bool own = false);
    void uploadLevels(uint32_t texture, const OwnGround::Picture& p, bool own = false);  // all its levels
    void writeTarget(const FrameRecord& rec, const WriteTargetCmd& w);
    void bindTarget() { bindPass(kPassTarget); }
    // 3.0.27-beta.72 (small_world.cpp; core/small_world): the map's ground and houses drawn at a share of the picture's
    // size and laid into it with their depth before the world's first blended draw
    bool software = false;     // 3.0.28-beta.33: Windows' software adapter, no card
    double worldShare = 1.0;   // the share asked for (Renderer::setWorldScale); 1: whole
    bool smallMay = false;     // this picture's ground and houses may go there: cleared whole, none drawn yet
    bool smallOpen = false;    // they go there now
    double smallShare = 1.0;   // the share of the picture being drawn
    int smallWidth = 0, smallHeight = 0;  // the pictures' size; without pictures: could not be made at it
    float smallClear[4] = {0.0f, 0.0f, 0.0f, 1.0f}, smallClearZ = 1.0f;  // the game's own clear
    ID3D12Resource* smallWorld = nullptr;
    ID3D12Resource* smallDepth = nullptr;
    D3D12_RESOURCE_STATES smallState = D3D12_RESOURCE_STATE_COMMON, smallDepthState = D3D12_RESOURCE_STATE_COMMON;
    UINT smallSrv = kNoSrv, smallDepthSrv = kNoSrv;
    ID3DBlob* smallLiftPs = nullptr;
    ID3D12PipelineState* smallLiftPipeline = nullptr;
    D3D12_VIEWPORT smallViewport{};
    D3D12_RECT smallScissor{};
    void noteSmallWorld(const ClearCmd& c);
    void placeSmallViewport();
    bool ensureSmallWorld();
    bool drawnSmall();
    bool liftSmallWorld();
    void releaseSmallWorld();
    void bindPass(int p);
    void placeSamples(bool center);  // stage 4 review: at the centre for the interface, the card's default else
    void destroy();
    // pipeline.cpp
    bool createPipelines(std::string& error);
    ID3D12PipelineState* presentPipelineFor(UINT n);  // made the first time a target of n samples needs it
    ID3D12PipelineState* plainPipeline = nullptr;  // 3.0.28-beta.32: plain_ps, one sample; none: present_ps's
    ID3D12PipelineState* plainCopyPipeline();
    bool plainFailed = false;
    // aniso: the anisotropy of the pair's samplers, 0 for interface draws and copies (stage 4).
    // 3.0.28-beta.32: flat - the first one reads from that mip level down (super-light: light::flatLevel); 0 - all
    D3D12_GPU_DESCRIPTOR_HANDLE samplerTable(const StageSetup& s0, const StageSetup& s1, int aniso, float bias = 0.0f,
                                             int flat = 0);
    uint8_t lightFlags = 0;  // 3.0.28-beta.32: the light modes' (light::Flag)
    // 2.2.4: the mip bias of the world's textures now - under DLSS lower, for the picture's pixels (upscaleMipBias)
    float worldMipBias() const { return upscale ? upscaleMipBias(worldScale, scale) : 0.0f; }
    D3D12_GPU_DESCRIPTOR_HANDLE textureTable(UINT srv0, UINT srv1);
    // Before samplerTable and textureTable (and sceneTable: `descriptors` 5); false: lost.
    // 2.5: fromDraw - the game's draw itself: the draws gathered so far stay gathered (any other caller records a
    // pass: they go first)
    bool makeRoom(const StageSetup& s0, const StageSetup& s1, int aniso, UINT descriptors = 2, float bias = 0.0f,
                  bool fromDraw = false, int flat = 0);
    // 0.19, kRootScene; 3.0.20-beta.11: t6 - the game's still models' faces for model_vs (t2 when none)
    D3D12_GPU_DESCRIPTOR_HANDLE sceneTable(UINT t2, UINT t3, UINT t4, UINT t5 = kNoSrv, UINT t6 = kNoSrv);
    // 3.0.5-beta.3: `keyOut` - the pipeline's key (the state's own draw shader is chosen by it, variantPipeline)
    ID3D12PipelineState* pipelineFor(const DrawSetup& s, uint32_t fvf, bool coverage, bool toLayer = false,
                                     bool toGlow = false, bool water = false, bool mask = false,
                                     DrawShader shader = DrawShader::Game, bool lean = false,  // 2.5: draw_lean_ps
                                     uint64_t* keyOut = nullptr);
    bool createUpscalePipelines();  // the motion pass and the layer composite
    ID3D12PipelineState* pipelineForKey(uint64_t key);  // null when it cannot be built; remembered either way
    unsigned makePipelines(const std::vector<uint64_t>& keys);  // several at once, by as many threads as it returns
    // 3.0.5-beta.3: a key's pipeline as made - with `ps` in place of its own draw shader when given (variants12.cpp);
    // false when a shader it needs did not compile. Read-only: the variants' thread describes them too.
    bool describePipeline(const PipelineKey& k, D3D12_GRAPHICS_PIPELINE_STATE_DESC& p,
                          D3D12_INPUT_ELEMENT_DESC (&layout)[5], const D3D12_SHADER_BYTECODE* ps = nullptr) const;
    // 3.0.5-beta.3 (R-T4BZ6Q, R-8Q9FJP - a Radeon 610M: the login's picture 0.85 ms by Direct3D 11's draw shaders of
    // each state, 4.6 ms by the one for every state): the game's states get their own draw shaders here too
    // (core/shader_variants.hpp, as Direct3D 11's since 2.5.16) - made with their pipelines on a thread of their own
    // as the states come, the pipeline for every state drawing meanwhile; kept in the shader cache (variants12.cpp)
    struct VariantPso {
        uint64_t pipeline = 0;
        shader_variants::Key key;
        bool operator==(const VariantPso& o) const { return pipeline == o.pipeline && key == o.key; }
    };
    struct VariantPsoHash {
        size_t operator()(const VariantPso& v) const {
            return size_t(shader_variants::hashOf(v.key) ^ (v.pipeline * 0x9E3779B97F4A7C15ull));
        }
    };
    struct VariantMade {
        VariantPso which;
        ID3D12PipelineState* pso = nullptr;
    };
    bool variantsWanted = true;  // [debug] shader_variants
    bool variantsUsable = false;
    std::unordered_map<VariantPso, ID3D12PipelineState*, VariantPsoHash> variantPsos;  // null: asked, not made yet
    // the states' shaders' code - their thread's after the start
    std::unordered_map<shader_variants::Key, std::vector<uint8_t>, shader_variants::KeyHash> variantCode;
    std::vector<VariantPso> variantJobs;
    std::vector<VariantMade> variantDone;
    std::vector<shader_cache::Shader> cacheShaders;  // the cache's: the start's shaders and the states' made since
    shader_variants::BaseKeys variantKeys;  // 3.0.27-beta.77: what the states' are made from in this start
    CRITICAL_SECTION variantLock{};
    bool variantLockMade = false, variantStop = false;
    HANDLE variantThread = nullptr, variantWake = nullptr;
    unsigned variantsMade = 0, variantsLogged = 0;
    void startVariants(const shader_variants::BaseKeys& keys, std::vector<shader_cache::Shader> made,
                       const std::vector<shader_variants::State>& kept);
    ID3D12PipelineState* variantPipeline(uint64_t pipelineKey, const Constants& c);  // null: none (yet)
    void collectVariants();  // at a list's start: the pipelines made meanwhile
    void stopVariants();
    static DWORD WINAPI variantMain(void* self);
    void variantLoop();
    // draw.cpp
    void prepareGeometry(const FrameRecord& rec);
    void draw(const FrameRecord& rec, const DrawCmd& d);
    // effects.cpp (0.18)
    bool glowWanted() const { return effects.glow && effects.glowStrength > 0; }
    // From a world draw that adds light on: the glow target for the world being drawn, cleared; false when it cannot
    // be made (the glow stays off at this size).
    bool startGlow();
    void releaseGlow();
    void dropGlow();  // what `glow` holds goes unseen: the world it belonged to was cleared away
    // The light drawn so far onto the picture: `dst` of dstW x dstH (its RTV, format and samples). The glow is
    // ready for the next frame then. False: lost.
    bool addGlow(ID3D12Resource* dst, D3D12_RESOURCE_STATES& dstState, D3D12_CPU_DESCRIPTOR_HANDLE dstRtv, int dstW,
                 int dstH, UINT dstSamples, bool upscaledFormat);
    bool addGlowToTarget();  // without DLSS: before the interface, a present or a read of the picture
    bool createGlowPipelines();
    // water.cpp (0.19)
    bool waterWanted() const { return effects.water; }
    // Before the frame's first cell of water: its picture and depth so far copied; false (and the water the game's)
    // when the camera is not known or the copies cannot be made. Once a frame (waterCopied).
    bool copyScene();
    // The world's picture and depth copies at its size (`user` names the effect in the log); the depth copied.
    bool ensureScene(const char* user);
    bool copySceneDepth();
    void releaseScene();
    void makeDepthViews(UINT n);  // the target's depth: its D32 view and its R32 one
    // torches.cpp (0.23)
    bool torchWanted() const { return effects.torch; }
    bool smokeWanted() const { return effects.smoke && smokePs && smokeGlowPs; }  // 0.24
    bool lampsWanted() const { return effects.lamps; }  // 0.25
    bool fireWanted() const { return effects.fireLight && effects.fireLightStrength > 0; }  // 0.26
    // `amount` and `colour`: the picture's fire, or (0.36) its own light; 2.7.21: or an orb of light's (`orb`).
    void noteFire(const FrameRecord& rec, const DrawCmd& d, float amount, const float colour[3], bool orb = false);
    bool fireflyWanted() const { return effects.fireflies && effects.firefliesBrightness > 0 && fireflyPs; }  // 0.28
    bool takeFirefly(const FrameRecord& rec, const DrawCmd& d);  // one the game draws: true when it is not to be
    bool fireflyReady();  // its pipelines for this target
    // 0.29: the maps' hidden lights (core/map_glows.hpp), from the map's file.
    bool mapGlowsWanted() const { return effects.mapGlows && effects.mapGlowsBrightness > 0 && fireflyPs; }
    bool raysWanted() const { return effects.rays && rayPs && rayGlowPs; }  // 0.30
    bool lavaWanted() const { return effects.lava && lavaPs && lavaGlowPs; }  // 0.31
    // 0.31: the map has lava - its file says so (water type 4), or it is one of UaRO.grf's three that do.
    bool lavaMap() const {
        const rsw::World* w = mapWorld.world();
        return (w && w->waterType == 4) || mapName == "mag_dun01" || mapName == "mag_dun02" || mapName == "tak_run";
    }
    void noteLava(const FrameRecord& rec, const DrawCmd& d);
    bool actorShadowsWanted() const {  // 0.32
        return effects.actorShadows && effects.actorShadowsStrength > 0 && shadowVs && shadowPs && shadowBlurPs &&
               shadowApplyPs;
    }
    bool actorShadowsDue() const { return actorShadowsWanted() && groundDrawn && !actorShadowsDone; }
    bool applyActorShadows(const FrameRecord& rec, size_t draw);  // once a frame; false: lost
    bool ensureShadowMask(int w, int h);
    void releaseShadowMask();
    ID3D12PipelineState* shadowApplyPipeline(UINT samples);
    void noteSpriteCells(Texture& t, const SpriteCell* slots, uint32_t count);
    bool mistWanted() const {
        return mistPs && ((effects.morningFog && mapOutdoors && !mapDesert) || (effects.swamp && mapPlace.swamp));
    }
    bool mistDue() const { return mistWanted() && groundDrawn && !mistDone && viewToWorldValid; }
    bool applyMist();  // once a frame, the world drawn and lit; false: lost
    ID3D12PipelineState* mistPipeline(UINT samples);
    bool sky3dDue() const {  // 3.0.19-beta.6: the 3D view - the game's field of view wider than its own
        return sky3dPs && sky3dHazePs && camera::wideView() && groundDrawn && !sky3dDone && viewToWorldValid;
    }
    bool applySky3d();  // once a frame, after the mists; false: lost
    // 3.0.20-beta.72: the open sky's parts for skyAlong - the stars, the moon, the dawn's glow and the far ranges
    // along the horizon with their kind by the map (view3d::skyParts, rangesFor)
    int skyPartsNow() const;
    int waterSkyParts() const;  // 3.0.27-beta.59: those the water mirrors
    // 3.0.19-beta.32 (the concept's decision 4, core/cave_vault): a dungeon's vault for the 3D sky - its heights a
    // texture (a texel a cell, R32_FLOAT, sky3d_ps's t1) made of the map's ground once its axes are known; kNoSrv none
    UINT vaultTexture();
    cave_vault::Vault vaultMap;
    uint64_t vaultKey = 0;  // mapWorld.laidKey() it was made for
    bool vaultMade = false, vaultUploaded = false, vaultFailed = false;
    ID3D12Resource* vaultData = nullptr;
    D3D12_RESOURCE_STATES vaultState = D3D12_RESOURCE_STATE_COPY_DEST;
    UINT vaultSrv = kNoSrv;
    int vaultTexW = 0, vaultTexH = 0;
    // 3.0.20-beta.54 (the owner's «делай 1-9», 5, part 2): the map's own rock for its vault - MapWorld::vaultRock's
    // patch with its levels on the card (sky3d_ps rockMosaic's t0); kNoSrv: none
    UINT vaultRockTexture();
    ID3D12Resource* vaultRock = nullptr;
    D3D12_RESOURCE_STATES vaultRockState = D3D12_RESOURCE_STATE_COPY_DEST;
    UINT vaultRockSrv = kNoSrv;
    uint64_t vaultRockKey = 0;
    int vaultRockLevels = 0;
    bool vaultRockFailed = false;
    // 3.0.20-beta.57 (R-J3GKD9 «тут другие комнаты видны»): a house's rooms a cell on the card (core/rooms, their
    // widened numbers; sky3d_haze_ps's t0) and the room the player stands in this picture (0: none - all drawn)
    UINT roomsTexture(const SeenRoom& room);
    SeenRoom roomNow() const;             // room_seen.hpp
    const OwnGround* shellsHere() const;  // the own ground whose walls and ceilings are drawn in this view
    // 3.0.20-beta.59 (R-4Q8PHP «просматриваются порталы через стены»): a blended draw of the game's that stands in
    // another room - left out; this picture's room of the player asked once (-1: not yet)
    bool inAnotherRoom(const FrameRecord& rec, const DrawCmd& d);
    SeenRoom frameRoom{-1, false};
    // 3.0.20-beta.61 (R-HBPQ54 «зникли частини мосту», R-3W4TYM «теж моста немає», the owner's «дырка, которая
    // пробивает его насквозь»: faces of ours the frame lists and the processor counts as shown, not in the picture):
    // the models' dump looks at the picture itself (models_probe.cpp, core/model_probe) - the depth read back where
    // a face of each texture of our nodes near the player should be, right after our draw; those not there drawn
    // again in other ways, each looked at in turn: without the material, with the game's own picture (no HD copy),
    // without the alpha test, placed by the processor. Told in the log with the models' state. The dump's frame only
    struct ModelProbe {
        static constexpr int kSteps = 5;
        static constexpr size_t kMostPoints = 48;
        struct Run {
            uint32_t node = 0, texture = 0, first = 0, count = 0;
            size_t firstPoint = 0, points = 0;
            int there[kSteps] = {};  // of its points, after each step
            int nearer = 0;          // after our own draw: something stood in front
            float want[2] = {0.0f, 0.0f}, found = 0.0f;  // its first point not there: the face's depth, the one read
            bool missing = false;
        };
        std::vector<Run> runs;
        std::vector<modelprobe::Point> points;
        std::vector<float> depths;  // a step's, read back
        ID3D12Resource* buffer = nullptr;
        bool done = false;  // this picture's
        int flags = 0;      // draw()'s while a step draws: 1 the game's own picture, 2 no material
        FrameRecord rec;
        std::vector<uint32_t> packed;
        std::vector<UINT> counts;
    };
    ModelProbe modelProbe;
    SharpArtStats sharpArt;  // 3.0.20-beta.68
    // 3.0.22-beta.8 (R-QVKRKE: Assumptio's square on Direct3D 12 too; core/texel_check Seen): the first frames of
    // Assumptio's glow - the texels its draw samples copied into a readback buffer in its own list, read once that
    // list has run (its slot's next begin): the card's picture alone - this process holds no game memory
    struct TexelProbe {
        ID3D12Resource* buffer = nullptr;
        Rect rect;
        int textureWidth = 0, textureHeight = 0;
        UINT pitch = 0, slot = 0;
        bool pending = false;
        unsigned srcBlend = 0, dstBlend = 0, effect = 0;
        uint32_t bits = 0;
        bool glow = false;
    };
    static constexpr int kTexelProbes = 3;
    static constexpr size_t kMostProbedTexels = 34000;  // a picture under the report's 140 000 bytes an image
    TexelProbe texelProbe;
    int texelProbes = 0;  // made this game
    std::string gameDir;  // 3.0.22-beta.8: uaro-render64.exe's game folder (the probe's picture into its logs)
    void probeAddedTexels(const FrameRecord& rec, const DrawCmd& d, Texture& t, size_t stride, unsigned srcBlend,
                          unsigned dstBlend, uint32_t bits, bool glow);
    void readTexelProbe(UINT slotIndex);  // the slot's last list has finished
    void probeModels(const own_ground::Shading& fog);  // after our models are drawn; the dump's frame alone
    bool probeDepths();                                // the points' depths now into modelProbe.depths
    void probeAgain(int step, const own_ground::Shading& fog);
    uint64_t roomDrawsLeft = 0;
    ID3D12Resource* roomsMap = nullptr;
    D3D12_RESOURCE_STATES roomsState = D3D12_RESOURCE_STATE_COPY_DEST;
    UINT roomsSrv = kNoSrv;
    uint64_t roomsKey = 0;
    bool roomsFailed = false;
    std::string roomsLogged;
    // 0.72: indoors (a polished or wet floor) and in the rain; a field under a dry sky does not shine
    float floorReflectAmount() const {
        if (!effects.floorReflections || !floorReflectPs || !halfOverPs) return 0.0f;
        const float user = float(std::clamp(effects.floorReflectStrength, 0, 100)) / 100.0f;
        return mapWeather == weather::Kind::Rain && effects.weather ? std::min(1.0f, user * 1.6f)
               : mapOutdoors                                         ? 0.0f
                                                                     : user * mapShine;  // 2.5.17
    }
    // 0.97: the ground wet where it rains - darker, puddles mirroring - by the floor's own pass
    bool wetWanted() const {
        return effects.wetGround && effects.weather && mapWeather == weather::Kind::Rain && floorReflectPs &&
               halfOverPs;
    }
    bool floorReflectDue() const {
        return (floorReflectAmount() > 0.0f || wetWanted()) && groundDrawn && !floorReflectDone && viewToWorldValid;
    }
    bool applyFloorReflections();  // once a frame, the world drawn and lit; false: lost
    bool shaftsWanted() const { return effects.shafts && effects.shaftsStrength > 0 && shaftsPs; }
    bool shaftsDue() const {
        return shaftsWanted() && groundDrawn && !shaftsDone && viewToWorldValid &&
               (shaftLights > 0 || (mapOutdoors && effects.skyRays));  // 2.4: the sky's rays a box of their own
    }
    bool applyShafts();  // once a frame, after the mists and the sky; false: lost
    void sunOnScreen(float out[2]) const;  // 0.73: the way the sun's shadows fall on the screen (actor_shadows.cpp)
    void sunGround(float out[3]) const;  // 2.0.1: the way the shadows fall along the ground, fixed in the world
    // 2.1.3: the map's own sun (its file's light: the way its painted shadows fall), the way to it in the world (up
    // along -y); false when the file or the maps' axes are not known
    bool mapSun(float toSun[3]) const;
    // 3.0.22-beta.15: the 3D sky's sun - the map's own, round the day by the clock while the sun moves by it ([effects]
    // day_cycle; view3d::skySun) - the sky passes, the 3D view's water, the panorama
    bool skySun(float toSun[3]) const;
    // 3.0.22-beta.23 (the owner 19.11 «возьми»): how much of a sandstorm now - the sand's weather drawn, [effects]
    // sandstorm on (core weather::stormAt by the wall clock); 0 else
    float sandStormNow() const;
    float overcastNow() const;  // 3.0.29-beta.18: how much of a rain's overcast sky, 0-1 ([effects] overcast)
    bool stormTold = false;
    float sunHeight() const;  // 2.1.3: the sun above the horizon (radians) - the day's, or the map's without the cycle
    bool heatWanted() const { return effects.heat && effects.heatStrength > 0 && heatPs; }
    // 3.0.16-beta.37: [effects] hallucination_wave - how much the picture sways now (0-1): in over two seconds, out
    // over one (the frames' own clock)
    float waveLevel = 0.0f;
    double waveAt = 0.0;
    float waveNow() {
        const double now = double(GetTickCount64()) / 1000.0;
        const float step = float(std::clamp(now - waveAt, 0.0, 0.25));
        waveAt = now;
        const bool on = effects.hallucinationWave && effects.hallucinatingNow;
        waveLevel = std::clamp(waveLevel + (on ? step / 2.0f : -step), 0.0f, 1.0f);
        return waveLevel;
    }
    bool heatDue() const {
        return heatPs && groundDrawn && !heatDone &&
               (!heatSpots.empty() || (heatWanted() && mapDesert) || waveLevel > 0.0f ||
                (effects.hallucinationWave && effects.hallucinatingNow));
    }
    bool portalsWanted() const { return effects.portals && effects.portalsStrength > 0; }  // 0.38
    // 2.7.54: the new portal - the game's own draws of the map warps shaded anew where it draws them
    bool newPortalWanted() const { return portalsWanted() && effects.portalNew && portalDrawPs && portalDrawGlowPs; }
    bool portalGround(const PortalTrack& t, float out[3]) const;  // 2.7.51: its light's place
    float heatUser() const { return float(std::clamp(effects.heatStrength, 0, 200)) / 100.0f; }
    bool mapWeatherWanted() const {  // 0.39
        return effects.weather && effects.weatherAmount > 0 && weatherPs && mapWeather != weather::Kind::None;
    }
    // 0.70: motes in the air where the map has no weather - pollen under the open sky, dust elsewhere
    bool motesWanted() const {  // 2.4: the pollen outdoors and the dust indoors each a box of its own
        return effects.motes && effects.motesAmount > 0 && weatherPs && !mapName.empty() &&
               (mapOutdoors ? effects.pollen && seasons::pollenIn(mapYear, effects.seasons && effects.seasonSnow)
                            : effects.indoorDust);  // 3.0.25-beta.9: no pollen over the snow
    }
    bool weatherWanted() const {  // 3.0.25-beta.5: and the schedule's snow (weatherNow)
        return mapWeatherWanted() || motesWanted() || weatherNow().kind != weather::Kind::None;
    }
    bool weatherDue() const { return weatherWanted() && groundDrawn && !weatherDone; }
    bool applyWeather();  // once a frame, the world finished; false: lost
    ID3D12PipelineState* weatherPipeline(UINT samples);
    ID3D12PipelineState* alphaPipeline(ID3DBlob*& ps, ID3D12PipelineState* (&pipelines)[4], UINT samples,
                                       const char* what);  // 0.64
    ID3D12PipelineState* addPipeline(ID3DBlob*& ps, ID3D12PipelineState* (&pipelines)[4], UINT samples,
                                     const char* what);  // 0.73
    ID3D12PipelineState* mulPipeline(ID3DBlob*& ps, ID3D12PipelineState* (&pipelines)[4], UINT samples,
                                     const char* what);  // 0.77
    // mode: 0 by alpha, 1 added, 2 multiplied, 3 premultiplied (0.86); 4 (3.0.20-beta.26) by alpha, its alpha laid
    // into the target's too (DLSS's mask, as the characters'); vs: present_vs's full-screen triangle unless given
    // (3.0.5-beta.19: the weather's quads)
    ID3D12PipelineState* blendPipeline(ID3DBlob*& ps, ID3D12PipelineState* (&pipelines)[4], UINT samples,
                                       const char* what, int mode, ID3DBlob* vs = nullptr);
    void notePortal(const FrameRecord& rec, const DrawCmd& d);
    bool applyHeat();  // once a frame, after the torches' pass and the mists; false: lost
    ID3D12PipelineState* heatPipeline(UINT samples);
    void noteRay(const FrameRecord& rec, const DrawCmd& d);
    // An added-light pipeline of `ps` for this target (fireflies, dust); false (and `ps` dropped) when it fails.
    bool lightPipeline(ID3DBlob*& ps, ID3D12PipelineState* (&pipelines)[5], const char* what);
    bool torchDue() const {
        return !torchDone && (torchWanted() || lampsWanted() || fireflyWanted() || mapGlowsWanted() ||
                              !torchFlames.empty() || !fireSparks.empty() || !rayParts.empty() ||
                              !lavaCells.empty() || !portalSparks.empty() || !portalTracks.empty() ||
                              nightGlowsWanted());
    }
    // 2.7.18: the fireflies in the grass at night (the last creatures' pass, critters.cpp), each lighting the ground
    // under it a little in the lights' pass
    struct NightGlow {
        map::Point at;
        float lit;
    };
    std::vector<NightGlow> nightGlows;
    bool nightGlowsWanted() const { return effects.nightFireflies && effects.firefliesLight && !nightGlows.empty(); }
    // 2.7.19 (the user: «пускай освещают всякие скилы типа рувотч»): how much of its own light a skill's picture needs
    // to light around it - at night down to a small bright ball's (Ruwach's: a speck of pale blue, about 0.15)
    float skillLightFloor() const { return 0.2f - 0.14f * float(std::clamp(effects.nightNow, 0, 100)) / 100.0f; }
    float skillLightsTold = -1e9f;  // 2.7.20: the last log line of the skills' light at night
    bool takeTorch(const FrameRecord& rec, const DrawCmd& d);  // a torch layer: true when it is not to be drawn
    void noteCritterFlame(const FrameRecord& rec, const DrawCmd& d);  // 2.6.12: the torches off
    bool torchReady();     // the shaders, pipelines and the picture's copies are there
    bool applyTorches();   // once a frame (torchDone), the world drawn: before its colours; false: lost
    // A new picture (cleared, presented, another target): the world's effects are due again.
    // 2.6.22: the map's trees, place and year by the month of the season chosen (effects.season; core/seasons.hpp)
    // 3.0.22-beta.24: a new map takes its year at once, another season chosen on the same map goes there by easeYear
    void takeSeason(bool newMap = false) {
        mapSeason = trees::seasonOf(mapName, seasons::monthFor(effects.season, trees::monthNow()));
        yearTarget = yearOf(mapName, mapPlace);
        if (newMap) mapYear = yearTarget;
        mapPlace = seasons::withYear(mapPlace, yearTarget);  // 2.7.5: no insects in winter
        mapPlace = seasons::withTrees(mapPlace, treeSeasonShown());  // 3.0.25-beta.13: no leaves from rime
    }
    // a map's place and its year by the settings: the shown one's, 3.0.27-beta.69 the one's the player walks to
    seasons::Look yearOf(const std::string& map, living::Place& place) const {
        const int month = seasons::monthFor(effects.season, trees::monthNow());
        const bool open = outdoors(map);
        place = living::placeOf(map, open, trees::seasonOf(map, month) == trees::Season::Autumn);
        const seasons::Look year = seasons::of(map, month, open, place);
        return effects.seasons && effects.seasonAutumn ? seasons::withBrightAutumn(year, month) : year;  // .7
    }
    // 3.0.27-beta.69 (F168; core/next_map): the map the player walks to, the driver's word, "" none; four times a
    // second told to mapWorld, to be read ahead - once the shown one's world has stood whole for two seconds (till
    // then what was told stays), while the ring is in view and the computer has room for it (own_ground.cpp)
    std::string nextMap;
    // looked at last; the shown one's whole since, 0 not yet; none wanted since, 0 one is
    ULONGLONG nextMapAt = 0, nextMapCalm = 0, nextMapIdle = 0;
    bool nextMapTold = false;                  // mapWorld has one to read or to keep
    nextmap::WhyNot nextMapNot = nextmap::WhyNot::None;  // the log's
    void expectNextMap();
    MapWorld::Season seasonAsks(const std::string& map) const;  // of a map's read, by its year
    // once a frame: the year shown a step nearer the map's (a stall counts a quarter of a second at most)
    void easeYear() {
        const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
        const float seconds = yearAt < 0.0 ? 0.0f : float(std::min(now - yearAt, 0.25));
        yearAt = now;
        if (!seasons::same(mapYear, yearTarget))
            mapYear = seasons::ease(mapYear, yearTarget, seconds, float(effects.seasonFade));
    }
    bool ownShownLast = false;  // 3.0.19-beta.42: the last picture's ground the own one in place of the game's
    // 3.0.20-beta.4 (stage 2b): the frame's game models to draw (Msg::GameModelsFrame); whether the renderer could
    // draw them the last picture (its own ground drawn, the game's model state known) - the driver's word to leave them
    // out of the game's draw. 3.0.20-beta.7 (R-Y2JJKH): the frame's own until its present (gameModelsNow.presented) - a
    // new picture is started by a clear of the whole picture too, the frame's first draw after the list: not here
    gamemodels::FrameState gameModelsNow;
    // 3.0.24-beta.134 (R-DBYJYP «мигает отражение в воде», gef_fild07; measured with a still camera: the water by the
    // far shore 5.9 % of its pixels changing frame to frame, 0.01 % with «World reflections» off, the waves and one sea
    // no matter - the mirror's tree trunks there one frame, gone the next): the frame's casters handed to the next
    // frame's mirror once, at its present, all of them worked out. newPicture swapped them at the game's clear too, with
    // whatever had been noted by then - a part of a frame's, the mirror whole one frame and a part the next (Direct3D
    // 11 swaps at its present alone)
    void handCastersToMirror() {
        flushCasters();
        // 3.0.28-beta.25: none of the frame's wanted (core/mirror_need) - none kept of an older one either
        if (mirrorCollecting() && (!sunCasters.empty() || casterNeed.made)) {
            mirrorVerts.swap(sunVerts);
            mirrorCasters.swap(sunCasters);
        }
        casterNeed.made = false;
        casterLightsNow.swap(casterLights);
        casterLights.clear();
        waterSeen.frame();
    }
    void newPicture() {
        ownShownLast = ownState.frame && !ownState.wallsOnly && !ownState.nearOnly;  // .23-b6; .24-b62 the ring
        ownState.decided = ownState.frame = ownState.drawn = ownState.likeTaken = false;  // 3.0.4-beta.10
        ownState.roofed = false;  // 3.0.29-beta.63
        smallMay = smallOpen = false;  // 3.0.27-beta.72
        ownState.waterDrawn = ownState.waterGame = false;  // 3.0.4-beta.20
        ownState.oneSea = false;  // 3.0.24-beta.129
        gameAloneDrawn = gameLikeTaken = false;  // 3.0.20-beta.9
        airshipsDone = false;                    // 3.0.24-beta.74
        vesselsDone = false;                     // 3.0.24-beta.131
        sleighDone = false;                      // 3.0.25-beta.46
        bandMade = false;                        // 3.0.24-beta.86
        groundOf = nullptr;                      // 3.0.27-beta.74
        farBend = own_ground::Bend{};             // 3.0.24-beta.78
        gameFog.beginFrame();
        gameFogVertices = 0;
        ownState.shading.beginFrame();
        ownState.notesTurnMoved = false;  // 3.0.24-beta.77
        ownState.notesFlushes = 0;        // 3.0.27-beta.74
        // 3.0.4-beta.14; 3.0.4-beta.33: the game's model triangles noted in turn (3.0.4-beta.34: kept over the clear)
        ownState.modelsTurn.next(ownState.learning.changes(), ownState.learning.fresh());
        // off for 10 s (the switch) - its textures and the map's own ground let go; for less (Pause, to compare) kept
        // 3.0.22-beta.30 (the owner's video session: the sky black a moment after Pause): Pause's however long
        // 3.0.23-beta.6 (R-NCQWGU: the walls alone dropped each picture and made again of pictures let go - grey, 0
        // of 4 textures): kept while the 3D view wants the room walls; let go 10 s after, read again at its return
        // 3.0.24-beta.62: and while the near ring alone is wanted (the 3D view outdoors) - the map's pictures went up
        // once; its reads stop 10 s after it is not
        // 3.0.27-beta.71: by the settings and the view alone - a load's pictures have no camera, however long it is
        if (effects.held || ownAnySet()) {
            ownOffSince = 0;
        } else if (!ownOffSince) {
            ownOffSince = GetTickCount64();
        } else if (GetTickCount64() - ownOffSince > 10000) {
            if (ownState.serial) dropOwnGround();
            MapWorld::Settings none = mapWorld.settings();
            none.ownGround = none.walls = none.nearRing = none.landPast = false;
            mapWorld.setSettings(none);
        }
        expectNextMap();      // 3.0.27-beta.69
        waterCopied = false;  // 0.19: its water copies what is under it anew
        waterSkyReady = false;  // 3.0.24-beta.129: its sky map drawn anew with them
        waterTiming = false;  // 3.0.24-beta.42: one left open with the last frame's list goes untold
        waterMore = false;    // 3.0.24-beta.53
        darknessRec.reset();  // 2.6.18
        darknessLaid = false;
        silhouetteRec.reset();  // 3.0.13-beta.30
        silhouetteRaw.reset();  // 3.0.17-beta.24
        stampRec.reset();       // 3.0.16-beta.25
        animeDone = false;  // 3.0.29-beta.4
        aoDone = groundDrawn = gradeDone = torchDone = false;  // 0.20-0.23
        frameDraws = frameUiDraws = 0;  // 3.0.24-beta.65
        nightDone = false;  // 0.63
        dayKept = dayWanted = false;  // 2.7.47, 3.0.5-beta.20
        softCopied = 0;     // 0.67
        waterfallsDone = false;  // 0.65
        torchFlames.clear();
        fireSparks.clear();
        fireflyDraws.clear();
        critterFlames.clear();  // 2.5.4
        rayParts.clear();
        lavaCells.clear();
        actorShadowsDone = actorShadowsDrawn = false;
        sceneDepthFresh = false;
        mistDone = false;
        sky3dDone = false;  // 3.0.19-beta.6
        skyFillDone = false;  // 3.0.20-beta.48
        frameFogSeen = false;  // 3.0.22-beta.19
        sunShadowsDone = sunlessDrawn = false;  // 3.0.20-beta.50
        frameRoom.number = -1;  // 3.0.20-beta.59
        modelProbe.done = false;  // 3.0.20-beta.61
        floorReflectDone = false;  // 0.72
        bloomDone = false;  // 0.78
        stepsDone = false;  // 0.80
        if (!frameFeet.empty()) {  // 0.94: the last frame's feet (they were drawn with it)
            // 3.0.6-beta.2: never round; 3.0.25-beta.42: each one's print by its gait
            footTracker.update(frameFeet, float(effectSeconds()), stepLife(), effects.footprintsByGait);
            frameFeet.clear();
        }
        frameGaits.clear();  // 3.0.25-beta.42
        gaitsNoted = false;
        grassDone = false;  // 0.81
        grass3dDone = false;  // 3.0.19-beta.33
        grass3dNearestLaid = false;  // 3.0.24-beta.127
        groundLifeDone = false;  // 1.7
        trodden.poll(troddenWanted(), mapWorld);  // 3.0.25-beta.3: the map's trodden paths asked, taken
        crittersDone = false;
        holidayDone = false;  // 3.0.25-beta.6
        breathNoted = false;  // 3.0.25-beta.13
        materialsMade = 0;  // 1.8
        drawnPicturesFrame();  // 3.0.29-beta.8
        windowPicturesFrame();  // 3.0.29-beta.36
        // 1.15 smooth hills, 2.2.1 the grass's ground, 1.16 the mirror's casters: the last frame's for this one, built
        // at the present. 2.7.1: a frame's first clear (the game clears all of the picture as it starts a frame,
        // uaRO.exe 0x559750 -> 0x40d8c0) comes here too, with none of them - they are kept, not built of nothing (until
        // now: no smooth hills, no grass mask and no world in the water on Direct3D 12)
        if (hillsWanted() && !groundTris.empty()) hillsGrid = hills::build(groundTris);
        // 3.0.28-beta.22: not while the last picture's grass stood on the own ground's cells - the game's first draw of
        // its ground, noted before the own ground was decided, had them thrown away, copied and packed each picture
        const bool ownCellsStay = std::exchange(ownCellsUsed, false) && groundCellsFrom != 0;
        if (grassCellsWanted() && !groundTris.empty() && !ownCellsStay) {
            groundCells = ground_cells::build(groundTris);
            groundCellsFrom = 0;  // 3.0.20-beta.41: the last frame's of the game's ground, not the own ground's map
            groundCellsFresh = false;
            dropHalls();  // 3.0.18-beta.252: no grass on the halls' floors
            grass_beds::addTo(groundCells, mapWorld.beds());  // 3.0.1-beta.3: the flower beds' tops too
        }
        hillsUp = hillsTried = false;
        groundCellsUp = groundCellsTried = false;
        if (windShared()) updateWind();  // 1.22
        groundTris.clear();  // 1.9
        groundGroups.clear();
        groundTextures.clear();
        seamsDone = false;
        // 1.16: the last frame's casters for this one's mirror - 3.0.24-beta.134: handed over at the present alone
        // (handCastersToMirror), not here: the game's clear begins a picture too
        mirrorDone = mirrorMade = false;
        sunVerts.clear();  // 1.12
        sunCasters.clear();
        standingSprites.clear();  // 3.0.16-beta.18
        frameCrowns.clear();
        waterLevelNoted = false;
        dropStaleWaterNote();  // 3.0.25-beta.43
        shaftsDone = false;  // 0.73
        shaftLights = 0;
        heatDone = false;
        heatSpots.clear();
        portalSparks.clear();
        weatherDone = false;
    }
    // ao.cpp (0.20)
    bool aoWanted() const { return effects.ao && effects.aoStrength > 0; }
    bool aoDue() const { return aoWanted() && groundDrawn && !aoDone; }
    // 0.82: the skills' sparks (torches.cpp applyEmbers) - the places the torches' pass gathered the skills' fire at
    struct Ember {
        float x, y, size, strength, colour[3];
        bool fire;
    };
    std::vector<Ember> embers;
    ID3DBlob* embersPs = nullptr;
    ID3D12PipelineState* embersPipelines[4] = {};
    ID3D12Resource* embersData = nullptr;  // R32G32B32A32, two texels an ember place
    D3D12_RESOURCE_STATES embersDataState = D3D12_RESOURCE_STATE_COPY_DEST;
    UINT embersDataSrv = 0;
    static constexpr size_t kMaxEmbers = 24;
    bool embersDue() const { return effects.skillSparks && embersPs && !embers.empty(); }
    bool applyEmbers();  // after the torches' pass; false: lost
    // 1.7: the living world's creatures and particles (critters.cpp, critters_ps)
    critters::World critterWorld;
    std::vector<critters::Crown> frameCrowns;  // the trees' leaves drawn this frame
    ID3DBlob* crittersPs = nullptr;
    ID3DBlob* crittersVs = nullptr;
    ID3D12PipelineState* crittersPipeline(UINT samples);
    ID3D12PipelineState* crittersPipelines[4] = {};
    ID3D12Resource* crittersData = nullptr;  // R32G32B32A32, four texels a sprite
    D3D12_RESOURCE_STATES crittersDataState = D3D12_RESOURCE_STATE_COPY_DEST;
    UINT crittersDataSrv = 0;
    bool crittersDone = false, crittersLogged = false;
    // 3.0.25-beta.6: the holiday's lights (holiday.cpp, holiday_vs/holiday_ps) - the garlands and the fireworks
    ID3DBlob* holidayPs = nullptr;
    ID3DBlob* holidayVs = nullptr;
    ID3D12PipelineState* holidayPipeline(UINT samples);
    ID3D12PipelineState* holidayPipelines[4] = {};
    ID3D12Resource* holidayData = nullptr;  // R32G32B32A32, three texels a light
    D3D12_RESOURCE_STATES holidayDataState = D3D12_RESOURCE_STATE_COPY_DEST;
    UINT holidayDataSrv = 0;
    bool holidayDone = false, holidayFireworksLogged = false;
    std::string holidayLoggedMap;
    bool garlandsWanted() const { return garlandsIn(mapName); }  // the holiday's days ([effects] holiday_garlands)
    bool garlandsIn(const std::string& map) const;               // a town's
    float fireworksNow() const;   // the show's strength now (0 none)
    bool holidayTreeShown() const;  // 3.0.25-beta.41: Lutie's tree on Prontera's square ([effects] holiday_tree)
    std::string treeGreenToldFor;   // 3.0.25-beta.41: the map the snow left Lutie's tree alone on was told for
    // 3.0.25-beta.46 (the Christmas ideas' 5; [effects] holiday_star): the first star's sky part now (0: none) - the
    // seasons on, outdoors, its evening (core/holiday firstStarOn); its place by the map's light (view3d)
    int firstStarPartNow() const;
    mutable std::string firstStarToldFor;  // the map its place was told for
    // 3.0.25-beta.13 (the owner 9.12 «Зимние мелочи: сосульки по карнизам ... пар изо рта на морозе»): a town's
    // icicles while its snow lies ([effects] season_icicles); the players' breath where the snow lies outdoors
    // ([effects] season_breath) - their mouths noted from the frame's record once a frame (noteBreath, as the
    // characters' shadows walk it), their puffs followed by breathTracker
    bool iciclesWanted() const { return iciclesIn(mapName, mapYear); }
    bool iciclesIn(const std::string& map, const seasons::Look& year) const;
    bool breathWanted() const;
    bool breathDue() const { return breathWanted() && groundDrawn && !breathNoted; }
    void noteBreath(const FrameRecord& rec, size_t from);
    breath::TextureOf spriteCellsOf();  // 3.0.25-beta.42: the sprite caches' cells as the textures hold them now
    breath::Tracker breathTracker;
    bool breathNoted = false;
    std::string breathLoggedMap;
    bool holidayDue() const;
    bool applyHoliday();  // false: lost
    double crittersTime = 0.0;  // 3.0.6-beta.2: the effects' seconds, never round
    float crittersStepsSeen = 0.0f;
    critters::Switches critterSwitches() const;
    bool crittersWanted() const;
    bool crittersDue() const { return !crittersDone && groundDrawn && crittersWanted(); }
    bool crittersNeedFeet() const { return effects.splashes; }  // 3.0.25-beta.41: the birds gone
    bool crittersNeedFire() const { return effects.embers; }  // 2.6.12
    void noteCrown(const FrameRecord& rec, const DrawCmd& d);
    // 1.8: the materials (materials.cpp) and the remaster (effects.tier)
    ID3DBlob* materialPs = nullptr;
    ID3D12PipelineState* materialPso = nullptr;
    int materialsMade = 0;  // this frame
    bool materialsLogged = false;
    int materialSide = 512;
    ID3D12PipelineState* materialPipeline();
    bool ensureMaterial(uint32_t id, Texture& t, bool fromAi);  // false: not ready yet
    void dropMaterial(Texture& t);
    // 3.0.29-beta.8 ([effects] anime_drawn; drawn_pictures.cpp): the world's pictures drawn anew on the card
    ID3DBlob* drawnPs = nullptr;
    ID3D12PipelineState* drawnPso = nullptr;
    drawnpic::Counter drawnCount;
    bool drawnWanted() const { return effects.anime && effects.animeDrawn && drawnPs; }
    // 3.0.29-beta.13: ... taken apart into clean colours and lines, drawn by shade()'s handDrawn
    bool handWanted() const { return drawnWanted() && effects.animeHand; }
    bool hdPictures = false;  // one of an HD client's pictures seen (drawnpic::handPlanFor)
    bool ensureHand(uint32_t id, Texture& t, bool ground);  // false: not ready yet
    void handConstants(bool ground, Constants& c) const;
    void drawnPicturesFrame();
    // 3.0.29-beta.36: the towns' marked windows (core/town_windows, town_windows.cpp): their pictures by the table's
    // index, made as they are asked for, let go with the map and the night
    std::unordered_map<int, uint32_t> windowPics;
    std::vector<int> windowsAsked;
    int windowsLeft = 0;  // to be made this frame yet
    std::string windowsMap;
    float windowsLit() const;
    void windowPicturesFrame();
    void makeWindowPictures();
    UINT windowsOf(const Texture& t);  // its picture ready to be read (t5); kNoSrv: none
    bool drawnReady();  // its pipeline
    bool ensureDrawn(uint32_t id, Texture& t, bool fromAi, bool ground);  // false: not ready yet
    void dropDrawn(Texture& t);
    bool materialsWanted() const { return effects.materials && effects.materialsStrength > 0 && materialPs; }
    void materialConstants(bool ground, Constants& c) const;  // a draw with its material
    // 1.9: the ground's seams (seams.cpp) - the frame's ground cells in the world, then strips across their edges
    struct GroundGroup {
        DrawSetup state;
        uint32_t texture[2] = {0, 0};
        bool keyed[2] = {false, false};
    };
    std::vector<seams::Triangle> groundTris;
    std::vector<GroundGroup> groundGroups;
    std::vector<uint32_t> groundTextures;
    FrameRecord seamRec;
    // 2.6.18: blindness's darkness (effect_exe::Kind::Darkness) kept from its place among the world's draws and laid
    // over the world once its effects are drawn (finishWorld, applyDarkness): in its place the torches' light and
    // flames, the glow and the rest shone through it (R-MCVUC8). darknessLaid: this picture's is down - one after it
    // is drawn in its place.
    FrameRecord darknessRec;
    bool darknessPass = false, darknessLaid = false;
    // 3.0.13-beta.30: [effects] silhouette - the character's sprites, drawn again where something hides them
    FrameRecord silhouetteRec;
    FrameRecord silhouetteRaw;  // 3.0.17-beta.24: the character's sprites as the game drew them, this picture
    // 3.0.16-beta.25: [effects] body_stamp - the characters' sprites' shapes for the depth, gathered as the game draws
    // them, put down once a draw of something else comes (body_stamp.cpp)
    FrameRecord stampRec;
    bool stampPass = false, stampLogged = false;
    uint8_t characterSource(const FrameRecord& rec, const DrawCmd& d, const DrawSetup& s);  // 0 none
    void noteStamp(const FrameRecord& rec, const DrawCmd& d, const DrawSetup& s);
    bool stampable(const FrameRecord& rec, const DrawCmd& d, const DrawSetup& s);  // 3.0.20-beta.24: and wings
    bool applyStamps();  // false: lost
    bool silhouettePass = false;
    unsigned long long wayTold = 0;  // 3.0.27-beta.90 (F221): the followed way's draw last told
    int silhouetteTold = 0;  // the log's first sprites near the character
    void noteSilhouette(const FrameRecord& rec, const DrawCmd& d, const DrawSetup& s);
    bool applySilhouette();
    void noteDarkness(const FrameRecord& rec, const DrawCmd& d, const DrawSetup& s);
    bool applyDarkness();  // false: lost
    seams::Cache seamsCache;  // 2.5.11
    bool seamPass = false, seamsDone = false, seamsLogged = false;
    // 2.2.1: outdoors only - a dungeon's floor is tiles (Glast Heim's church: stone and black broken ones), whose
    // edges are meant straight: the wandering line spread the black over the stones as cracks, and blinked
    bool seamsWanted() const { return effects.groundSeams && viewToWorldValid && mapOutdoors; }
    // 1.15: smooth hills (hills.cpp, core/hills.hpp) - the last frame's ground's corners' normals, a texture of them
    // (R32_FLOAT, kMostSide a side) put up at the frame's first ground draw, read by the ground's draws (t3)
    hills::Grid hillsGrid;
    ID3D12Resource* hillsData = nullptr;
    D3D12_RESOURCE_STATES hillsDataState = D3D12_RESOURCE_STATE_COPY_DEST;
    UINT hillsDataSrv = 0;
    bool hillsUp = false, hillsTried = false, hillsLogged = false, hillsFailed = false;
    bool hillsWanted() const {
        return effects.smoothHills && effects.smoothHillsStrength > 0 && viewToWorldValid;
    }
    bool ensureHills();  // the texture holds this frame's grid; false: none this frame
    // 2.2.1: the ground's heights a cell (core/ground_cells.hpp) - the grass on the map's ground only (grass_ps, t5)
    ground_cells::Grid groundCells;
    ID3D12Resource* groundCellsData = nullptr;
    D3D12_RESOURCE_STATES groundCellsState = D3D12_RESOURCE_STATE_COPY_DEST;
    UINT groundCellsSrv = kNoSrv;
    bool groundCellsUp = false, groundCellsTried = false, groundCellsFailed = false, groundCellsLogged = false;
    void dropHalls();  // 3.0.18-beta.252: the halls' floors (MapWorld::insideAt) out of the grass's ground, once known
    void forgetGround();  // 3.0.27-beta.79: with the map
    bool grassCellsWanted() const {
        return effects.grass && effects.grassAmount > 0 && grassPs && grassHere() && viewToWorldValid;
    }
    bool ensureGroundCells();  // the texture holds this frame's cells; false: none this frame
    // 3.0.20-beta.41 (the audit of the 3D view's grass): over the own ground in the 3D view none of the game's ground
    // is noted (draw.cpp) and the grass's cells stayed those of the frames before - a part of the map, or another
    // map's. There the whole map's, from the own ground's meshes (ground_cells::ofMeshes), made once a map: ownCells
    // of the own ground ownCellsOf (by the axes ownCellsAxes); groundCellsFrom the own ground groundCells hold now (0:
    // the game's ground's), groundCellsFresh - their texture holds them already
    ground_cells::Grid ownCells;
    uint32_t ownCellsOf = 0, groundCellsFrom = 0;
    int ownCellsAxes = 0;
    unsigned ownCellsTrodden = 0;  // 3.0.25-beta.3: the trodden paths they were thinned by (TroddenWorker::serial)
    bool groundCellsFresh = false;
    bool ownCellsUsed = false;  // 3.0.28-beta.22: this picture's grass is on them (useOwnCells)
    void useOwnCells();
    void hillsConstants(Constants& c) const;
    void sunInWorld(float out[3]) const;  // the way to the sun (as the materials find it), up along -y
    bool seamsDue() const { return seamsHere() && !seamsDone && !groundTris.empty() && !ownState.frame; }
    // 3.0.29-beta.43: over the game's ground now - not in the 3D view while our own is on its way (core/put_up)
    bool seamsHere() const { return seamsWanted() && !ownGroundComing(); }
    bool ownGroundComing() const;
    void noteGround(const FrameRecord& rec, const DrawCmd& d);
    bool applySeams();  // once a frame, the ground drawn; false: lost
    // 3.0.4-beta.10 (the user: «сделай 1»): the own ground (own_ground.cpp) - the map's ground from its .gnd
    // (MapWorld::ownGround) drawn in place of the game's ground draws: smooth, its pictures in full colour, on past
    // the game's far plane; in the game's own colours and fog, learnt from its ground draws (own_ground::Shading),
    // which are noted and left out
    // 3.0.20-beta.38 (the owner's «6,7,8,9», 9): a part of the frame's ground notes, worked out on its threads
    // (flushOwnNotes) - its cells' corners and the colours they give them, its fog vertices, its walls
    struct OwnNotePart {
        struct Corner {
            float x, z;
            uint32_t diffuse;
            bool first;
            bool filler;  // 3.0.27-beta.45: the filler's colour (own_ground::coloursOf), not the land's
        };
        struct Wall {
            const DrawCmd* d = nullptr;
            float lo[2] = {}, hi[2] = {};
            uint32_t corners[4] = {};
            int cornersCount = 0;
            uint32_t count = 0;
        };
        std::vector<Corner> corners;
        std::vector<Wall> walls;
        own_ground::FogSums fog;
    };
    struct OwnState {
        uint32_t serial = 0;        // the ground (OwnGround::serial) its textures are of; 0 none
        std::vector<uint32_t> ids;  // the .gnd's textures (0: none - drawn white)
        // 3.0.20-beta.50: the lightmaps without the painted shadows (the trial of real shadows) - made when the
        // trial is on, put up a strip a picture after the rest; drawn with in place of `atlas` while its shadows are
        uint32_t atlasSunless = 0;
        int atlasSunlessRow = 0;
        uint32_t atlas = 0;         // the lightmaps'
        size_t texture = 0, level = 0;  // the next picture to put up, a few a frame
        int atlasRow = 0;
        bool up = false;            // all of them up
        bool groundUp = false;      // 3.0.4-beta.27: the ground's own (its textures, its lightmaps): drawn from then
        bool refused = false;       // 3.0.18-beta.204: a picture of it not made on the card - the game's ground
        struct GoingUp {  // 3.0.27-beta.69 (F169): how it went up onto the card (putUpWorld), for the log
            ULONGLONG from = 0;
            int pictures = 0, lists = 0;  // the pictures it took, the lists begun anew in them
            double ms = 0.0, most = 0.0;  // the renderer's time, a picture's most
            // 3.0.27-beta.70 (F173): the pauses of the map's load it went up in, their time and bytes; what of all the
            // time was the making of its textures
            int pauses = 0;
            double pausesMs = 0.0, making = 0.0;
            uint64_t pausesBytes = 0;
            heaprow::Row row;     // its textures in the last of ownHeaps
            bool noHeap = false;  // the system gave none: the rest with memory of their own
            uint64_t bytes = 0;
            double taking = 0.0, buffer = 0.0;  // 3.0.28-beta.47: taken from its reader, the ground's buffer made
        };
        GoingUp going;
        int takenIn = 0;  // 3.0.28-beta.47: the map's picture it was taken in (mapPictures)
        bool decided = false, frame = false, drawn = false;  // this picture's: drawn in place of the game's
        bool wallsOnly = false;  // 3.0.23-beta.6: this picture's own ground the room walls alone (OwnGround)
        bool nearOnly = false;   // 3.0.24-beta.62: the near ring alone (OwnGround::nearOnly)
        bool roofed = false;     // 3.0.29-beta.63: nothing open overhead in it (shells::Parts): no ceiling of the sky's
        bool likeKnown = false;     // 3.0.4-beta.16: kept over the pictures (the camera far out: none of the game's)
        bool likeTaken = false;     // this picture's taken
        DrawSetup like;             // the game's ground draw's state this picture
        own_ground::Shading shading;
        // 3.0.7-beta.3 (R-YXZM7Y): the game's walls against the light the own ground gives them, once in the log
        own_ground::WallCheck wallCheck;
        bool wallsTold = false;
        std::vector<const DrawCmd*> notes;  // 3.0.20-beta.38: the frame's ground draws noted, not worked out yet
        const FrameRecord* notesRec = nullptr;
        // 3.0.24-beta.77 (R-EE2R7D: the game's ground noted 1.24 ms a picture): its cells' colours a quarter a picture
        // in turn (their fog all of them) - all of them while many corners are new (a map's first pictures, new land)
        uint32_t notesTurn = 0, notesSeenAt = 0;
        // 3.0.27-beta.74 (F179): the same faces noted a quarter a picture till all of them are - the picture's first
        // notes, the later ones; the fog they gave, and how many times in the log's minute it was all that was needed
        struct NotesOf {
            Settled done;
            std::vector<own_ground::FogSums> fog;
        } notesOf[2];
        uint32_t notesFlushes = 0, notesKept = 0;
        bool notesTurnMoved = false, notesAllNow = true;
        std::vector<OwnNotePart> noteParts;
        std::string wallApartDraw;  // 3.0.18-beta.5: the first wall apart's draw, for the log
        FrameRecord rec;
        // 3.0.20-beta.20: the layers' textures' vertices go straight into rec's draws (Batch, PiecePlace below)
        std::vector<uint8_t> drawLayer;  // of each of rec's draws: the ground's layer (terrain::kGround ...) or
        static constexpr uint8_t kModelsLayer = 255;  // the models'
        // 3.0.20-beta.23: of each of rec's draws - its indices from the card (0: vertices of its own), ground_vs's bits
        std::vector<uint32_t> drawCard, drawBits;
        std::vector<uint32_t> cardRooms;  // the card's draws' places in rec, in the lists' order
        float cardMorph[2] = {0.0f, 0.0f};  // the smooth ground's easing the record was made with
        // 3.0.4-beta.12: each vertex's diffuse kept (the mesh's, the distant one's) and each chunk's up to date - made
        // again round the corners the game gives another colour (own_ground::Shading::takeChanged)
        std::vector<uint32_t> colours[3];  // 3.0.20-beta.30: the outskirts' third (core/outskirts.hpp)
        std::vector<uint8_t> fresh[3];
        // 3.0.19-beta.46 (the owner's «делай все»: the own ground 2.7 ms of the renderer's thread a frame on the fields
        // in the 3D view): the chunks in view this picture, and each one's pieces - a batch's vertices and its
        // indices from 0 - made on a few threads at once (ownChunk), then put into pending in the chunks' order
        struct ChunkJob {
            size_t k = 0;
            int which = 0;
            bool recolour = false;
            float nearest = 0.0f, farthest = 0.0f;  // 3.0.20-beta.23: its box's view depths (the squeeze's sides)
        };
        struct Piece {
            uint8_t layer = 0;
            size_t tex = 0;
            uint32_t vertexCount = 0, indexCount = 0;  // the batch's: pending's room asked as before
            std::vector<own_ground::Tl2> verts;
            std::vector<uint16_t> idx;
        };
        struct ChunkOut {
            std::vector<Piece> pieces;
            size_t used = 0;
        };
        // 3.0.20-beta.20 (the owner's «делай 1 и 2», 2 - «the own ground put into draws» 1.03 ms on the renderer's
        // thread alone, each piece copied twice): the pieces placed in the record's draws - a layer's texture's draws
        // (a new one past 65535 vertices as before), each piece's place in its draw; then copied there on the own
        // ground's threads
        struct Batch {
            uint8_t layer = 0;
            uint32_t tex = 0, vertices = 0, indices = 0, draw = 0;
        };
        struct PiecePlace {
            uint32_t job = 0, piece = 0, batch = 0, vertex = 0, index = 0;
        };
        std::vector<Batch> batches;
        std::vector<uint32_t> batchOrder;
        std::vector<PiecePlace> places;
        std::vector<uint32_t> currentBatch[terrain::kLayers];  // by layer, by texture: its draw now, ~0u none
        std::vector<ChunkJob> jobs;
        std::vector<ChunkOut> outs;
        std::vector<int32_t> chunkAt;  // a chunk's index by its square of cells (kChunk), -1 none
        int chunksWide = 0;
        std::vector<uint32_t> changed;
        std::vector<uint32_t> changedDark;  // 3.0.27-beta.45: the filler's corners ours take another colour at
        // 3.0.4-beta.14 (the user chose «Дома и деревья вдали»): the map's models past the game's far plane - their
        // textures (after the ground's in the pictures put up), their colours learnt from the game's own draws of them
        // near (own_models::Learning), the state of the game's model draws
        std::vector<uint32_t> modelIds;
        size_t modelTexture = 0, modelLevel = 0;
        own_models::Learning learning;
        bool modelLikeKnown = false;
        DrawSetup modelLike;
        uint32_t modelsAhead = 0;  // 3.0.27-beta.69: the pictures of ours before the game's first model of the map
        struct ModelPending {  // a texture's pieces of the models past the far plane, one draw
            std::vector<own_ground::Tl1> verts;
            std::vector<uint16_t> idx;
        };
        std::vector<ModelPending> modelPending;  // by texture
        // 3.0.24-beta.75 (R-EE2R7D): the chunks in view, then a thread's part of them (drawOwnModels)
        struct ModelSeen {
            uint32_t chunk = 0;
            float start = 0.0f;  // the view depth it is drawn from
            float nearest = 0.0f, farthest = 0.0f;  // 3.0.24-beta.77: its box's view depths (the card's sides)
        };
        struct ModelFull {  // a texture's piece of 65535 corners, kept whole
            size_t texture = 0;
            ModelPending piece;
        };
        struct ModelJob {
            std::vector<ModelPending> pending;  // by texture
            std::vector<ModelFull> full;
            size_t fullCount = 0, drawn = 0;
            std::vector<float> seen;
            std::vector<int32_t> putAt;
        };
        std::vector<ModelSeen> modelsInView;
        std::vector<ModelJob> modelJobs;
        own_models::NotingTurn modelsTurn;  // the game's model triangles noted this picture (3.0.4-beta.33: in turn)
        uint32_t modelFrames = 0;
        size_t modelsDrawn = 0;             // past the far plane, the last picture
        uint32_t frames = 0;        // drawn on this ground
        size_t cornersChanged = 0, chunksMade = 0;  // 3.0.4-beta.15: over the frames, for the log
        // 3.0.4-beta.15: what the record was made of last - the same again (the camera still, no colour new): it is
        // drawn again as it is, not made anew
        struct Made {
            float view[12] = {};
            int width = 0, height = 0;
            uint32_t serial = 0;
            bool blends = false, models = false;
            int seamsView = 0;
            size_t matched = 0;
            uint32_t fog[2] = {0, 0};
            DrawSetup like;
            uint64_t gameModels = 0;  // 3.0.20-beta.4: the frame's game models (their ids, factors, way) hashed
            bool onCard = false;      // 3.0.20-beta.23: its ground from the card
            bool sunless = false;     // 3.0.20-beta.50: its light without the painted shadows
            int hidePart = 0;         // 3.0.25-beta.30: [view3d] hide_part (a still camera kept the record before it)
            // 3.0.27-beta.17: the land past the edges (the near ring) drawn - its switches with a still camera
            bool outskirts = false;
            bool modelsByGame = false;  // 3.0.27-beta.69: its models in the game's own state, not in one made for them
            bool wide = false;  // 3.0.27-beta.58: in the 3D view - the steps' walls (OwnGround::stepsFrom) with it
            int room = 0;        // 3.0.29-beta.63: the room whose shells they are, 0 all; which of them
            uint8_t shells = 0;
            bool valid = false;
        } made;
        size_t gameTriangles = 0;  // 3.0.20-beta.4: the game's still models' in the record (drawGameModels)
        size_t gameNodes = 0, gameUnknown = 0;  // 3.0.20-beta.7: the list's nodes drawn, the ones it has not
        size_t madeChunks = 0, madeVertices = 0, madeTriangles = 0, reused = 0;
        // 3.0.4-beta.26: the smooth hills' light baked into the colours made - its sun (file places), its light all
        // round and its strength as they were made
        bool lightOn = false;
        // 3.0.27-beta.24: the makers' filler left out of the picture (the ring drawn) - left out of the sun's casters
        bool fillerLeftOut = false;
        float lightSun[3] = {0.0f, 0.0f, 0.0f}, lightAmbient = 0.0f, lightStrength = 0.0f;
        // 3.0.20-beta.80: the game's ground factors its walls' colours were made in (camera::groundFactors);
        // 3.0.27-beta.47: and its tops', the neighbours' and the land's
        float factors[3] = {1.0f, 1.0f, 1.0f};
        bool factorsMoved = false;  // this picture
        bool topsTold = false;      // 3.0.27-beta.47: the tops' colours against the file's, in the log once a map
        bool lightPending = false;  // 3.0.4-beta.28: chunks in view still in the light before it moved
        std::vector<float> cornerLight;  // 3.0.4-beta.30: the light at each corner of the cells (cornerLights)
        // 3.0.4-beta.27 (the reuse 0 % in R-35N5QN and later): why a picture was made anew - the camera, the corners'
        // colours, the mean, the light, the fog, the state, the models' colours, the rest; and the minute's own counts
        uint32_t anew[8] = {0, 0, 0, 0, 0, 0, 0, 0};
        uint32_t minuteFrames = 0, minuteReused = 0;
        // 3.0.20-beta.18: the minute's slowest picture made (ms) and its chunks given their colours anew; the most so
        double minuteSlowest = 0;
        uint32_t minuteSlowestRecoloured = 0, minuteMostRecoloured = 0, recolouredNow = 0;
        // 3.0.18-beta.189 (R-VHMGXR: the ground washed, the models not): the corners' mean last told and how many
        // times its jumps were told on this map
        uint32_t meanTold = 0;
        int meanJumpsTold = 0;
        int sinceMade = 0;  // 3.0.4-beta.32: pictures drawn again since the record was made (modelsColoursDue)
        double slowest = 0.0;       // ms, of the frames so far
        size_t most = 0;            // vertices, the most a frame
        // 3.0.4-beta.20 (the own ground on every map): the map's water past the game's far plane (OwnGround::water) -
        // the game's own water picture (this picture's, or the last one seen on the map), the state and colour of its
        // quads (lava's: the map's light); drawn before the picture's first of the game's own, or at the interface
        uint32_t waterTexture = 0, waterColour = 0;
        bool waterLikeKnown = false, waterDrawn = false, waterWaitLogged = false;
        // 3.0.24-beta.129 ([view3d] one_sea): the map's water drawn whole by us this frame (core terrain::waterFlat,
        // from the camera on) - the game's quads of it left out (draw())
        bool oneSea = false;
        bool seaPast = false;  // 3.0.27-beta.51: the sea past the map's edges drawn this picture (the mists over it)
        // 3.0.27-beta.52: how far out it goes from the map's middle (its frame's x and z), of which ground (its
        // serial);
        // 3.0.27-beta.58: and its level there, no longer one with ours
        own_ground::SeaRim seaRim;
        uint32_t seaRimOf = 0;
        bool waterGame = false;  // this picture's waterTexture the game's own (its first water quad)
        // 3.0.4-beta.23: the phase of the game's waves, read from its first water quad of a picture, and when
        int wavePhase = 0;
        bool wavePhaseKnown = false;
        ULONGLONG wavePhaseAt = 0;
        std::vector<uint32_t> waterIds;  // the map's own copies of the water's pictures (OwnGround::waterPictures)
        size_t waterPicture = 0, waterPictureLevel = 0;
        DrawSetup waterLike;
        FrameRecord waterRec;
        ownsea::Making waterMaking;  // 3.0.29-beta.27: own_sea.cpp, both renderers'
        size_t waterTriangles = 0, waterMost = 0;  // past the far plane: the last picture, the most in one
        // 3.0.27-beta.74 (F179): what waterRec was made of, whether to its end, how many times in the log's minute
        MadeOf waterMade;
        bool waterWhole = false;
        uint32_t waterAnew = 0;
        uint32_t waterFrames = 0;
    } ownState;
    uint32_t nextOwnTexture = 0xF0000000u;  // the driver's own textures, far above the game's (counted from 1)
    bool ownPass = false;
    bool softLand = false;  // 3.0.27-beta.46: draw() draws the land's soft pictures (terrain::kSoft)
    bool shellPass = false;  // 3.0.29-beta.64: ... the walls and ceilings we give a map's rooms (terrain::kShell)
    uint8_t ownWater = 0;  // 3.0.4-beta.20: the own far water's draws - 1 water, 2 lava - drawn as the game's own are
    ULONGLONG ownOffSince = 0;  // when it was turned off (GetTickCount64); 0 on
    // 3.0.27-beta.71 (F176): wanted by the settings and the view (Set) - drawn (Wanted) in a picture whose camera is
    // known: a loading one has none, the next map's world is taken and goes up there all the same
    bool viewKnown() const { return viewToWorldValid && gameWidth > 0 && gameHeight > 0; }
    bool ownGroundWanted() const { return effects.ownGround && viewKnown(); }
    // 3.0.23-beta.6 (the owner: «1, делай стены»): «Своя земля» off - the 3D view's room walls drawn by it all the same
    bool ownWallsSet() const;
    bool ownWallsWanted() const { return ownWallsSet() && viewKnown(); }
    // 3.0.24-beta.62 (the owner: «всем»): «Своя земля» off, the 3D view outdoors - its ground read for the near ring
    bool nearOnlySet() const;
    bool nearOnlyWanted() const { return nearOnlySet() && viewKnown(); }
    bool ownAnySet() const { return effects.ownGround || ownWallsSet() || nearOnlySet(); }
    bool ownAnyWanted() const { return ownAnySet() && viewKnown(); }
    bool ownSet(const OwnGround& g) const;  // this one, read whole, for its walls or for its ring alone
    uint32_t ownTexture(int width, int height, int levels, ID3D12Resource* made = nullptr);
    // 3.0.27-beta.73 (F176; texture_rooms.cpp, core/heap_rooms): the game's textures in shared heaps of the card's
    // memory. A place is the next texture's once the card is done with the one before (Slot::rooms, begin()); what is
    // made over another's texels waits in madeOver for its barrier, and zeros if need be, before the next record
    // 3.0.27-beta.74: their AI pictures and their reliefs (materials.cpp) too - a map left was ~1000 pieces of memory
    // of their own to let go. A row of heaps for each: what is drawn into may not lie with the rest (Direct3D 12's
    // first heap tier), and the game's small ones among the AI's, 16 times as large, would keep their heaps from
    // ever being empty
    struct RoomRow {
        heaprooms::Rooms rooms;
        std::vector<ID3D12Heap*> heaps;  // by the rooms' numbers
        bool none = false;               // the system had no such heap: till the next map each texture by itself
    };
    enum : uint8_t { kRowGame, kRowAi, kRowReliefs, kRows };
    RoomRow roomRows[kRows];
    ULONGLONG roomsSeen = 0;  // closeRooms(), GetTickCount64
    std::vector<firstuse::Made> madeOver;
    void sizeRooms();  // once the device is there: how large the heaps of each row are
    bool openRoomHeap(uint8_t row);
    // null: none there (a texture by itself, as the system gives it)
    ID3D12Resource* placedTexture(uint8_t row, const D3D12_RESOURCE_DESC& d, D3D12_RESOURCE_STATES state, Place& place);
    // one that the open list writes whole before anything reads it: in the shared heaps, else with memory of its own
    ID3D12Resource* pictureTexture(uint8_t row, const D3D12_RESOURCE_DESC& d, D3D12_RESOURCE_STATES state,
                                   Place& place);
    std::string roomWords() const;  // for the log: how much of them is taken
    void settleMade(const FrameRecord& record);
    void clearTexels(Texture& t);
    void closeRooms();  // the heaps empty for a while back to the system; at every list, looks once a second
    // 3.0.27-beta.70 (F173): a texture of the map's world in a heap of the card's memory after the one before it
    // (core/heap_row); null: none there - its memory its own, as the game's textures have it
    ID3D12Resource* worldTexture(const OwnGround& g, const OwnGround::Picture& p);
    std::vector<ID3D12Heap*> ownHeaps, dyingHeaps;  // the present world's; let go with its textures (retireDying)
    void dropOwnGround();
    void takeOwnGround(const OwnGround& g);  // the one read last in its place, none of it on the card yet
    bool prepareOwnGround();  // its textures made and put up, a few a frame; true: drawn this picture
    // 3.0.27-beta.69: them and its vertices, a picture's share (core/put_up); .70: `pause` - a pause's of the map's
    // load, `inList` pieces in the list already
    bool putUpWorld(const OwnGround& g, bool pause = false, int inList = 0);
    // 3.0.24-beta.61 (the near ring): whether the own ground draws the neighbours' real ground past the map this
    // picture (core/near_ring, the third mesh); how far off the own pass draws then (the ring's end), else the sight's
    bool nearRingDrawn() const;
    // 3.0.27-beta.16 (RO Classic+ idea 21): the view the ring is drawn in - the 3D view, or the game's own with
    // [view3d] near_maps_normal (core nearring::ringInView)
    bool ringView() const;
    void tellLeftOut();  // 3.0.24-beta.159: each present - the left-out models told as the ring comes and goes
    // 3.0.24-beta.156 (R-GHNBP2, malangdo): with the ring on, a map that has none drawn (off the world sheet) with its
    // own ground in the 3D view drawn as far as a ring would reach (own_ground::loneReach); farReachDrawn: either - the
    // own pass past the sight, the haze whole where it ends
    bool loneReachDrawn() const;
    bool farReachDrawn() const { return nearRingDrawn() || loneReachDrawn(); }
    float ownMostDepth() const;
    // 3.0.24-beta.78 (the owner: «есть какаято дымка - ее надо убрать», «вдали полосы»; [view3d] world_bend): this
    // picture's bend of the far land under the horizon (own_ground::bendFor) - in the 3D view outdoors with the own
    // world past the game's sight, from the sight to the land's horizon at kBendHorizon of where the world ends
    // (ownMostDepth); k 0: none. drawOwnGround makes it, newPicture lets it go
    own_ground::Bend farBend;
    static constexpr float kBendHorizon = 0.9f;
    own_ground::Bend farBendNow() const;
    // 3.0.27-beta.58 (F119): the level of the sea past the edges at its end - in the picture's middle, and how much
    // it differs at its left and its right side (the shaders' seaLevelAt); ours with none drawn
    void seaLevelsTo(float out[3]) const;
    void noteOwnGround(const FrameRecord& rec, const DrawCmd& d);
    void flushOwnNotes(LONGLONG* outer);  // 3.0.20-beta.38: the noted ones worked out (outer: the span it is in)
    void ownFactors();     // 3.0.27-beta.47: the game's ground factors of the moment, the chunks' colours made in them
    void tellOwnTops();    // 3.0.27-beta.47: the game's corners against the file's, in the log
    // 3.0.24-beta.86 (R-B5URTU's left): the game's ground faces over our edge band (OwnGround::bandCells) flattened in
    // the record's upload (vertexCpu) - found once a picture (bandFaces: their first vertices' byte offsets), the ring
    // drawing that band healed at the ground's own height
    void dropBand(const FrameRecord& rec);
    // 3.0.25-beta.31: the faces over the band found once a record (bandFaces, ascending) - for the picture (dropBand)
    // and the water's mirror (flushCasters)
    void findBand(const FrameRecord& rec);
    std::string bandMirrorLogged;  // the map whose mirror's left out faces are in the log
    bool bandMade = false;
    std::vector<uint32_t> bandFaces;
    uint64_t bandOf = 0;  // 3.0.27-beta.74 (F179): the ground they were found in (groundMarkOf); 0: not known
    // the game's ground faces of a record as a number, found once a record (groundOf); 0: the camera moved
    uint64_t groundMarkOf(const FrameRecord& rec);
    const FrameRecord* groundOf = nullptr;
    uint64_t groundMark = 0, groundFrom = 0;  // the last record's, and what its faces were seen from
    struct GroundPiece {
        size_t at = 0, bytes = 0;
        uint64_t mark = 0;
    };
    std::vector<GroundPiece> groundPieces;
    std::vector<std::vector<uint32_t>> bandParts;
    std::string bandLogged;
    // 3.0.25-beta.30 (hugel's rim with the ring alone: the game's black edge stays): faces by the band not caught - a
    // few a part (x, z, y from - to; 1 an upright one), told once a minute while any are (bandMissTold)
    std::vector<std::vector<std::array<float, 7>>> bandMissParts;
    ULONGLONG bandMissTold = 0;
    uint8_t* vertexCpu = nullptr;  // prepareGeometry's upload of the record's vertices (written once, read by the card)
    size_t vertexCpuBytes = 0;
    void noteOwnWall(const FrameRecord& rec, const OwnNotePart::Wall& w);
    void noteOwnModels(const FrameRecord& rec, const DrawCmd& d);  // 3.0.4-beta.14: the game's own models near
    void drawOwnModels(const own_ground::View& view, const camera::Projection& p, const map::Axes& axes);
    // 3.0.27-beta.69 (mjolnir_07 215,370 N: no trees, no bridge, no water past the seam till the camera had turned to
    // one of the map's own models): the state our models are drawn in, the airships, the ships and the neighbours'
    // water by it - the game's once it has drawn a model of its on this map, before that one made of its ground's;
    // the two compared in the log, once a map
    bool modelStateKnown() const { return ownState.modelLikeKnown || ownState.likeKnown; }
    DrawSetup modelState() const;
    void tellModelState(const DrawSetup& game);
    // 3.0.20-beta.3 (stage 2a of «Модели нашим рендером»): the game's static model nodes as the driver captured them
    // (core/game_models), by their node, and the map they came on; their corners checked against our own models'
    // (placed from the map's files) once those are up; a line every 30 s when more came (win/gpu/game_models.cpp)
    std::unordered_map<uint32_t, gamemodels::Node> gameModels;
    uint32_t gameModelsMap = 0;
    size_t gameModelFaces = 0, gameModelsTold = 0;
    size_t gapsClosedNodes = 0, gapsClosedFaces = 0, gapsClosedTold = 0;  // 3.0.20-beta.56 (core/model_gaps)
    // 3.0.20-beta.7 (R-Y2JJKH: the models left out and none drawn, nothing in the log to tell): the pictures that drew
    // the game's still models in the last 30 s, their triangles, nodes and nodes unknown to the renderer
    uint64_t gameDrawnFrames = 0, gameDrawnTriangles = 0, gameDrawnNodes = 0, gameDrawnUnknown = 0;
    uint64_t gameDrawnByCard = 0;  // 3.0.20-beta.11: of those pictures, from the card
    uint64_t gameDrawnMoving = 0;  // 3.0.20-beta.14: of those nodes, the moving ones (by their matrices)
    size_t gameMovingPlaced = 0;   // the processor's way's this picture
    const gamemodels::Node* gameNodeOf(const gamemodels::Frame& frame, size_t i, const float*& toView) const;
    void noteGameModelsForFar();  // 3.0.20-beta.18: the frame's nodes we drew into the far models' learning
    // 3.0.20-beta.20 (the owner's «делай 1 и 2», 1 - textures' uploads 16-27 ms in the long frames): a whole texture
    // of the game's goes to the card at once, its looks (fire, light, leaves) and the AI pack's work on it after, a
    // picture's budget at a time (core/upload_later); the counts for the log
    uploadlater::Queue laterLooks;
    LooksWorker looksWorker;  // 3.0.20-beta.36: their work on a thread of its own
    uint32_t looksSerialNext = 0;
    uint64_t laterQueued = 0, laterDone = 0, laterAtOnce = 0;
    double laterMostMs = 0;
    void looksOf(Texture& t, const UploadCmd& u, const uint32_t* px, bool spriteCache);
    void workLater(double budgetMs);
    void workLaterTaken(double budgetMs);  // 3.0.20-beta.36: the looks' thread's
    // 3.0.20-beta.18 (R-8UPTJW «кудато стена пропала»: Prontera's south gate, a still node mirrored on z, not seen): a
    // few of the frame's nodes a picture placed by the processor by the card's rules - those in front of the eye that
    // show no face told in the 30 s line (where they stand, their faces, mirrored or moving)
    void checkGameModelsShown(const own_ground::Shading& fog);
    size_t shownCheckAt = 0;
    uint64_t shownChecked = 0, shownNone = 0;
    std::vector<std::string> shownExamples;
    gamemodels::Placed shownOut;
    std::vector<gamemodels::Corner> shownScratch;
    void addGameModel(const gamemodels::Node& n);
    // 3.0.20-beta.4; 3.0.20-beta.9: into `rec` (`layers` the own ground's layer of each draw, or none), the fog `fog`'s
    void drawGameModels(const own_ground::View& view, const camera::Projection& p, FrameRecord& rec,
                        std::vector<uint8_t>* layers, const own_ground::Shading& fog);
    // 3.0.20-beta.9 (the owner's «делай все сразу» - the view from above): the game's still models by us where no own
    // ground is drawn («Своя земля» off) - their own record (gameRec), at the world's first blended draw or the
    // interface, as the own ground's; the fog learnt from the game's own draws (noteGameFog) and the game's model
    // state from its first model draw of the picture (ownState.modelLike)
    bool drawGameModelsAlone();
    void noteGameFog(const FrameRecord& rec, const DrawCmd& d);
    FrameRecord gameRec;
    // 3.0.24-beta.74 (the owner 29.11: «сделай просто дерижабли и чтобы их было видно на каждой карте и они двигались
    // в небе»; win/gpu/airships.cpp): the 3D view's airships after the sky's haze, once a picture - their pictures on
    // the card for the run; each ship's pass begun over the eye (core/airships)
    bool airshipsDue() const;
    bool drawAirships();
    bool airshipsDone = false;
    std::vector<uint32_t> airshipIds;
    FrameRecord airRec;
    const void* airshipReachOf = nullptr;  // 3.0.28-beta.28: the model measured, how far it reaches from its middle
    float airshipReach = 0.0f;
    struct AirshipPass {
        int64_t number = INT64_MIN;
        airships::Flight flight;  // 3.0.24-beta.75: clear of the others (airships::clearFlight)
        double since = -1.0;      // met mid-way: faded in from then
        std::string map;
    };
    AirshipPass airshipPasses[airships::kShips];
    std::string airshipsTold;
    // 3.0.25-beta.46 (the owner 12.12 «делай 1,4,5,6» - the Christmas ideas' 1; win/gpu/sleigh.cpp): Santa's sleigh
    // across the 3D view's night sky in the holiday's days, after the airships - Lutie's model, its reindeer and Santa
    // (the NPCs' sprites, turned to the eye as the game's), the reins, a golden trail; a pass every sleigh::kEvery
    // seconds, begun ahead of the eye (core/sleigh)
    bool sleighWanted() const;  // the switch, the seasons, the holiday's days, the night (win/gpu/holiday.cpp)
    bool sleighDue() const;
    bool drawSleigh();
    bool sleighDone = false;
    std::vector<uint32_t> sleighIds, reindeerIds, santaIds;
    uint32_t sleighDot = 0, sleighWhite = 0;  // the trail's soft dot, the reins' white
    FrameRecord sleighRec;
    struct SleighPass {
        int64_t number = INT64_MIN;
        sleigh::Pass pass;
        float place[2] = {0.0f, 0.0f};  // the eye's (x, z of the file's places) at its start
        float ground = 0.0f;
        double since = -1.0;  // met mid-way: faded in from then
        std::string map;
    };
    SleighPass sleighPass;
    std::string sleighTold;
    // 3.0.24-beta.131 (the owner 1.12: «в море корабли плавать должны, а в озерах лодки»; win/gpu/vessels.cpp): the 3D
    // view's ships on the open sea round the map and boats on its lakes (core/vessels), once a picture before its
    // water - their pictures on the card for the run; each ship slot's voyage begun from the eye, each lake's boat
    bool vesselsDue() const;
    bool drawVessels();
    bool vesselsDone = false;
    std::vector<uint32_t> vesselIds[vessels::kShipKinds + vessels::kBoatKinds];
    FrameRecord vesselRec;
    struct ShipSlot {
        vessels::Voyage voyage;
        bool sailing = false;
        int64_t number = 0;
        double waitUntil = 0.0;
        float shown = 0.0f;  // 3.0.24-beta.132: its bow's heading, eased toward its way (a turn sailing on)
        bool shownSet = false;
    };
    static constexpr int kShipSlots = 2;
    ShipSlot shipSlots[kShipSlots];
    struct LakeBoat {
        vessels::Boat boat;
        int kind = 0;
        size_t lake = 0;
    };
    std::vector<LakeBoat> lakeBoats;
    std::string vesselMap;
    uint32_t vesselSerial = 0;
    double vesselClock = 0.0;
    bool vesselsTold = false;
    own_ground::Shading gameFog;
    bool gameAloneDrawn = false, gameLikeTaken = false;
    uint32_t gameFogVertices = 0;
    std::unordered_map<uint32_t, OwnState::ModelPending> gamePending;               // by the texture's id
    // 3.0.20-beta.8: the list's nodes placed in turns of kGameNodesAJob on the own ground's threads - each turn's
    // placed faces and its scratch
    static constexpr size_t kGameNodesAJob = 8;
    // 3.0.24-beta.75: the models past the far plane's jobs at most; 3.0.24-beta.77: 16 - parallelChunks takes its
    // helpers for 16 or more (with 12 the jobs ran on the renderer's thread alone); the far water's likewise
    static constexpr size_t kModelJobs = 16;
    std::vector<gamemodels::Placed> gameOuts;
    std::vector<std::vector<gamemodels::Corner>> gameScratch;
    // 3.0.20-beta.11 (the owner's «делай все сразу», step 2): the game's still models from the card - their faces in
    // the card's form (core/game_models_card) in a buffer the card reads (an upload heap's, mapped; t6 of the scene's
    // table), the frame's faces of a texture an instance each (their numbers in the record's vertices), model_vs; the
    // processor's way (drawGameModels) where the card's is missing or failed
    gamemodels::CardStore gameCards;
    gamemodels::CardFrame gameCardFrame;
    ID3D12Resource* gameFaces = nullptr;
    uint8_t* gameFacesMapped = nullptr;
    UINT gameFacesSrv = kNoSrv;
    uint32_t gameFacesRoom = 0, gameFacesUp = 0;
    bool gameFacesFailed = false;
    FrameRecord cardRec;
    std::vector<UINT> cardCounts;
    bool cardModelsDraw = false;  // draw() draws a texture's faces from the card (cardCount of them)
    UINT cardCount = 0;
    const own_ground::Shading* cardFog = nullptr;  // the fog they take (the own ground's or gameFog)
    std::vector<uint32_t> cardPacked;
    // 3.0.20-beta.14 (stage 4): the frame's moving nodes' matrices' first uint4 in t6 for these draws (holeG), 0 none;
    // a map's faces past kCardMostFaces leave no room for a face's place in the batches: the processor's way
    uint32_t cardMatrices = 0;
    bool cardModelsReady() const {
        return modelVs && !gameFacesFailed && gameCards.faces() < gamemodels::kCardMostFaces;
    }
    // 3.0.20-beta.33 (the owner's «6,7,8,9», 8 - the leaves on the card too): the leaves of the game's still models
    // from the card while their own look is on - leaf_vs, a tree's leafy run a draw (its faces' numbers as instances),
    // its sway and crown's look worked out from its node's box (leafShadingOf); the camera in the faces' buffer after
    // the moving nodes' matrices (a slot's own), the frame's matrices kept for them
    bool cardLeavesDraw = false;
    Constants cardLeafLook{};  // the draw's own: its sway, its crown's look
    uint32_t gameMatricesAt = 0, gameCameraAt = 0;  // the frame's, in the faces' buffer (uint4); 0 none
    FrameRecord leafCardRec;
    std::vector<gamemodels::FramePart> cardParts;  // 3.0.20-beta.37: the frame's faces gathered in parts
    std::vector<UINT> leafCardCounts;
    std::vector<Constants> leafCardLooks;
    std::vector<uint32_t> leafCardPacked;
    bool leavesFromCard() const { return effects.leavesCard && cardModelsReady() && leafVs && leavesOwnWay(); }
    // 3.0.20-beta.40: this picture's leaves are the card's - its camera up (drawGameModelsCard); else the processor's,
    // drawn the world's way (their casters and the far models' colours noted there)
    bool leavesOnCardNow() const { return leavesFromCard() && gameCameraAt != 0; }
    void drawGameLeavesCard(const own_ground::Shading& fog);
    // 3.0.20-beta.23 (the owner's «берем», item 1 - «Своя земля» on the card): the own ground's vertices on the card in
    // their file's places (core/own_ground_card Layout: the smooth mesh's, the plain one's, the colours, the strips'
    // blends) - a default heap's buffer, t6 of the scene's table -, put up a few MB a picture, a chunk's colours sent
    // as they are made; a picture's draws a layer's texture's on each side of the squeeze, their indices in the
    // record's vertices (ten a vertex of 40 bytes) for ground_vs. The processor's way (ownChunk) until all is up
    ID3D12Resource* groundCard = nullptr;
    D3D12_RESOURCE_STATES groundCardState = D3D12_RESOURCE_STATE_COPY_DEST;
    UINT groundCardSrv = kNoSrv;
    own_ground::card::Layout groundLayout;
    uint32_t groundCardSerial = 0;  // the ground (OwnGround::serial) it is made for, 0 none
    uint32_t groundCardUp = 0;      // its vertices put up so far
    int groundCardPieces = 0;       // in so many pieces, for the log
    bool groundCardFailed = false;
    // each chunk's colours on the card (the smooth mesh's, the plain one's, the outskirts')
    std::vector<uint8_t> groundCardFresh[3];
    own_ground::card::Lists groundLists;
    bool cardGroundDraw = false;  // draw() draws a layer's texture from the card (cardGroundCount indices)
    UINT cardGroundCount = 0;
    uint32_t cardGroundBits = 0;          // ground_vs's: the layer, past the squeeze, the axes turned
    float cardGroundMorph[2] = {0, 0};    // the picture's morphFrom, fineDepth
    uint32_t groundCardDraws = 0, groundCardFrames = 0;  // the minute's, for the log
    bool groundOnCard() const { return groundVs && !groundCardFailed && effects.ownGroundCard; }
    // 3.0.24-beta.62: g's own ground all up on the card (ensureGroundCard has put the last of it)
    bool groundCardReadyFor(const OwnGround& g) const {
        return groundOnCard() && groundCard && groundCardSerial == g.serial && groundLayout.all != 0 &&
               groundCardUp >= groundLayout.all;
    }
    bool ensureGroundCard(const OwnGround& g);  // made for g, a piece more put up; true: all of it is up
    bool beginGroundCard(const OwnGround& g);   // 3.0.27-beta.69: its buffer, once
    bool putGroundPiece(const OwnGround& g);    // and its vertices, a piece
    void sendGroundColours(const OwnGround& g, int which, size_t chunk);
    // 3.0.24-beta.77 (R-EE2R7D «почемуто фпс упал»; the owner: «делать» - the own world kept on the card): the models
    // past the far plane on the card too - their vertices put up once a map in own_ground_card's layout (the models as
    // its one mesh), their colours (own_models::Learning's, the trees' tints) sent again when those change; a picture
    // sends only its chunks' vertices' numbers (modelLists) and ground_vs puts them - bit 128 this buffer, 64 ours cut
    // nearer than where the game's own end (cardModelsOurs: the neighbours' first vertex; cardModelsFrom)
    ID3D12Resource* modelsCard = nullptr;
    D3D12_RESOURCE_STATES modelsCardState = D3D12_RESOURCE_STATE_COPY_DEST;
    UINT modelsCardSrv = kNoSrv;
    uint32_t modelsCardSerial = 0, modelsCardUp = 0, modelsColoursUp = 0;
    own_ground::card::Layout modelsLayout;
    bool modelsCardFailed = false, modelsColoursReady = false;
    size_t modelsColoursChanges = 0;
    uint64_t modelsColoursKey = 0;
    int modelsColoursSince = 0;
    std::vector<uint8_t> modelsLeaf;   // 1 a vertex of a leaves' texture (with the tints on)
    std::vector<uint32_t> modelsTint;  // its shade (own_models::packShade), worked out up to modelsTintUpTo
    uint64_t modelsTintKey = ~0ull;
    uint32_t modelsTintUpTo = 0;
    own_ground::card::Lists modelLists;
    std::vector<uint32_t> modelRooms;
    uint32_t cardModelsOurs = 0;
    float cardModelsFrom = 0.0f;
    uint32_t modelsCardDraws = 0, modelsCardPictures = 0;
    bool modelsOnCard() const { return groundOnCard() && !modelsCardFailed; }
    bool ensureModelsCard(const OwnGround& g, const map::Axes& axes);  // a piece more put up; true: drawn from it
    // 3.0.20-beta.12 (the owner's «да, делай» - stage 3): the game's still models we drew this picture into the
    // casters (sunVerts, sunCasters) - the water's reflections and the torches' shadows take them as the game's own
    void noteGameCasters();
    std::vector<gamemodels::CardRun> gameRuns;
    // 3.0.20-beta.13 (the owner: «не качаются деревья»): the leaves of the game's still models drawn as the game's own
    // trees while any look of the leaves is on - a draw a node's leafy texture, placed by the processor, through the
    // world's path (the wind's sway, the crowns' volume, the light through, the tints; the casters as the game's)
    bool leavesOwnWay() const {
        return effects.foliage || effects.treeVolume || effects.leafLight || effects.treeTints ||
               (effects.anime && effects.animeLeaves);
    }
    bool leavesOf(const Texture& t) const { return effects.anime && effects.animeLeaves ? t.crown : t.leafy; }
    bool leafyTexture(uint32_t id) const {
        const auto it = textures.find(id);
        return it != textures.end() && leavesOf(it->second);
    }
    void drawGameLeaves(const own_ground::Shading& fog);
    FrameRecord leafRec;
    gamemodels::Leaves gameLeaves;  // 3.0.20-beta.16: placed a node each on the own ground's threads
    bool ensureGameFaces(uint32_t faces);
    void drawGameModelsCard(const own_ground::Shading& fog);
    void tellUnknownModels(const gamemodels::Frame& frame, const std::vector<uint32_t>& moving);  // 3.0.25-beta.29
    uint64_t gameFrameKey() const;
    void tellGameModels();
    bool drawOwnGround();  // once a picture, the game's ground noted; false: lost
    // 3.0.19-beta.46: a chunk of the own ground in view made - its colours anew when asked, its batches' pieces
    // projected, coloured and cut (drawOwnGround's per chunk, on a thread of the few: it reads the picture's inputs
    // alone and writes that chunk's colours and its out alone)
    struct OwnMaking {
        const OwnGround* g = nullptr;
        own_ground::View view;
        camera::Projection p;
        map::Axes axes;
        float fineDepth = 0, morphFrom = 0, from = 0;
        bool blends = false;
        size_t textures = 0;
        // 3.0.20-beta.48: 1 a texture whose batches of the map's two meshes are left out - the makers' filler where
        // the land past the edges is drawn (none: all drawn)
        const std::vector<uint8_t>* leftOut = nullptr;
        own_ground::card::Putting putting;  // 3.0.20-beta.23: a vertex's way, as the card's (core/own_ground_card)
    };
    void ownChunk(const OwnMaking& m, const OwnState::ChunkJob& job, OwnState::ChunkOut& out);
    void ownColours(const OwnMaking& m, const OwnState::ChunkJob& job);  // 3.0.20-beta.23: a chunk's colours alone
    bool noteOwnWater(const FrameRecord& rec, const DrawCmd& d);  // 3.0.4-beta.20: true - a quad of the map's water
    void noteOwnWaterAhead(const FrameRecord& rec, size_t from);  // 3.0.4-beta.24: the record's first such on
    bool drawOwnWater();  // once a picture, before the game's first water or at the interface; false: lost
    bool drawOwnWaterMade(const OwnGround& g);  // 3.0.27-beta.74: its record, made now or before; false: lost
    // 1.12: the frame's opaque world (sun_map.cpp noteCaster) - since 2.2 for the mirror only
    struct SunCaster {
        uint32_t first = 0, count = 0;  // vertices into sunVerts (six floats each: x, y, z, u, v, colour's bits)
        uint32_t texture = 0;
        bool alphaTest = false;
        float ref = 0.5f;
        float lo[3] = {0, 0, 0}, hi[3] = {0, 0, 0};  // 3.0.16-beta.16: its box in the world
    };
    std::vector<float> sunVerts;
    std::vector<SunCaster> sunCasters;
    // 3.0.28-beta.25 (core/mirror_need): those alone the mirror or a light's shadows can show - by the water seen
    // lately and the last frame's lights; worked out at the frame's first of them
    mirrorneed::Need casterNeed;
    std::vector<mirrorneed::Light> casterLights, casterLightsNow;  // this frame's so far, the last one's
    mirrorneed::WaterSeen waterSeen;
    // 3.0.28-beta.26: the water's draws' pixels that pass the depth, asked of the card - kWaterAsks a list
    static constexpr UINT kWaterAsks = 8;
    ID3D12QueryHeap* waterAsk = nullptr;
    ID3D12Resource* waterAskBuffer = nullptr;
    const UINT64* waterAskData = nullptr;
    uint32_t waterShown = 0, waterHidden = 0;  // answers, for the log's line
    void readWaterAsks(Slot& s, UINT index);
    const mirrorneed::Need& castersWanted();
    uint64_t mirrorKept = 0, mirrorAll = 0, mirrorDraws = 0;  // for the log's water line
    // 3.0.20-beta.37 (the owner's «6,7,8,9», 9): the game's opaque draws noted for the casters, worked out together
    // on the frame's threads (flushCasters) - a chunk's own lists, put after each other in the draws' order
    struct CasterPart {
        std::vector<float> verts;
        std::vector<SunCaster> casters;
        uint32_t bandLeft = 0;  // 3.0.25-beta.31: triangles over our edge band left out (findBand)
    };
    std::vector<const DrawCmd*> casterDraws;
    const FrameRecord* casterRec = nullptr;
    std::vector<CasterPart> casterParts;
    void flushCasters();
    // 1.16: the world mirrored under the water (mirror.cpp) - the last frame's casters turned over the water's level,
    // drawn at half the scene's size before the frame's first water, read by water_ps (t5)
    std::vector<float> mirrorVerts;
    std::vector<SunCaster> mirrorCasters;
    std::vector<uint32_t> mirrorKeep;  // 3.0.28-beta.25
    ID3D12Resource* mirror = nullptr;
    ID3D12Resource* mirrorDepth = nullptr;
    D3D12_RESOURCE_STATES mirrorState = D3D12_RESOURCE_STATE_RENDER_TARGET;
    D3D12_RESOURCE_STATES mirrorDepthState = D3D12_RESOURCE_STATE_DEPTH_WRITE;
    UINT mirrorSrv = kNoSrv;
    int mirrorWidth = 0, mirrorHeight = 0;
    ID3DBlob* mirrorVs = nullptr;
    ID3DBlob* mirrorPs = nullptr;
    ID3D12PipelineState* mirrorPso = nullptr;
    bool mirrorDone = false, mirrorMade = false, mirrorLogged = false, mirrorFailed = false;
    bool mirrorCollecting() const {
        return effects.worldReflections && effects.water && remaster() && mirrorVs && mirrorPs && !mirrorFailed &&
               viewToWorldValid;
    }
    bool mirrorDue() const { return mirrorCollecting() && waterLevelKnown && !mirrorDone && !mirrorCasters.empty(); }
    ID3D12PipelineState* mirrorPipeline();
    bool applyMirror();  // once a frame, before its first water; false: lost
    void noteCaster(const FrameRecord& rec, const DrawCmd& d, const DrawSetup& s);
    // 3.0.16-beta.16 (the owner: «тени от факелов и ламп»): [effects] torch_shadows - the frame's casters (above) seen
    // from the few lights that matter most, six faces of depth each in one atlas (torch_shadows.cpp); the torches'
    // light pass reads it (t5) for the lights given a slot
    ID3DBlob* torchShadowVs = nullptr;
    ID3DBlob* torchShadowPs = nullptr;
    ID3D12PipelineState* shadowPso = nullptr;
    ID3D12Resource* shadowAtlas = nullptr;
    D3D12_RESOURCE_STATES shadowAtlasState = D3D12_RESOURCE_STATE_DEPTH_WRITE;
    UINT shadowAtlasSrv = kNoSrv;
    bool shadowFailed = false, shadowLogged = false;
    bool shadowCollecting() const {
        return effects.torchShadows && effects.torchShadowsStrength > 0 && (effects.torch || effects.lamps) &&
               remaster() && torchShadowVs && torchShadowPs && !shadowFailed && viewToWorldValid;
    }
    // the lights picked (indices into `lights`, a light's slot its place in the answer) - drawn into the atlas; none
    // when off or nothing to draw
    std::vector<int> drawTorchShadows(const std::vector<point_shadows::Candidate>& lights);
    // 3.0.16-beta.18: the frame's characters' sprites (players', monsters', NPCs') standing in the world - each turned
    // to face a light with a shadow, its picture's holes letting the light through (noteStanding, draw.cpp)
    std::vector<point_shadows::Standing> standingSprites;
    // 3.0.16-beta.20: the lights given a shadow last (in the world) - the characters' shadows leave theirs out
    std::vector<std::array<float, 3>> shadowedLights;
    void noteStanding(const FrameRecord& rec, const DrawCmd& d);
    // 1.17, living characters (draw.cpp): a sprite lit by the sun from its silhouette's sides (shaders.cpp
    // spriteLight, stage 0 bit 28)
    bool spriteLightWanted() const { return effects.spriteLight && effects.spriteLightStrength > 0; }
    void spriteConstants(Constants& c, int gameWidth) const;  // 2.6.3: the game texture's width
    bool remaster() const {
        return effects.tier == 2 || (effects.tier == 0 && adapterMb >= 6000);  // auto: a card of 6 GB and more
    }
    bool applyCritters();  // after the torches' pass; false: lost
    // 0.81: grass on the green ground (ao.cpp applyGrass), off by default: it is costly
    ID3DBlob* grassPs = nullptr;
    ID3D12PipelineState* grassPipelines[4] = {};
    bool grassDone = false;
    bool grassLogged = false;
    // 3.0.5-beta.12 (the grass 9-11 ms of a Radeon 610M's frame): the picture's pixels where a blade's root can stand,
    // once a frame (grass_mask_ps, R8 at the scene's size) - grass_ps skips the others without reading them
    ID3DBlob* grassMaskPs = nullptr;
    ID3D12PipelineState* grassMaskPipeline = nullptr;
    ID3D12Resource* grassMask = nullptr;
    D3D12_RESOURCE_STATES grassMaskState = D3D12_RESOURCE_STATE_RENDER_TARGET;
    UINT grassMaskSrv = kNoSrv;
    int grassMaskWidth = 0, grassMaskHeight = 0;
    bool grassMaskFailed = false;
    // 3.0.5-beta.20: the picture's 8 x 8 tiles - with a marked root (grass_tiles_ps into grassTiles), able to reach
    // one (grass_near_ps, under grassMask's own rows)
    ID3DBlob* grassTilesPs = nullptr;
    ID3DBlob* grassNearPs = nullptr;
    ID3D12PipelineState* grassTilesPipeline = nullptr;
    ID3D12PipelineState* grassNearPipeline = nullptr;
    ID3D12Resource* grassTiles = nullptr;
    D3D12_RESOURCE_STATES grassTilesState = D3D12_RESOURCE_STATE_RENDER_TARGET;
    UINT grassTilesSrv = kNoSrv;
    int grassTilesWidth = 0, grassTilesHeight = 0;
    // the mask (w x maskRows, the tiles' reach under it) and the tiles; false: none - no grass
    bool ensureGrassMask(int w, int maskRows, int tilesWide, int tilesHigh);
    bool grassDue() const {
        // 3.0.19-beta.10: not in the 3D view (a blade's length is in pixels, for the game's own distance)
        return effects.grass && effects.grassAmount > 0 && grassPs && grassHere() && groundDrawn && !grassDone &&
               viewToWorldValid && !camera::wideView();
    }
    bool applyGrass();  // once a frame, before the characters; false: lost
    // 3.0.19-beta.33 (the owner: «я так траву в 3д и не увидел»; core/grass3d): in the 3D view the grass as blades
    // in the world (grass3d_vs), where grass_ps would grow it, before the characters too
    ID3DBlob* grass3dVs = nullptr;
    ID3DBlob* grass3dPs = nullptr;
    ID3D12PipelineState* grass3dPipelines[4] = {};
    ID3D12PipelineState* grass3dMaskPipelines[4] = {};  // 3.0.20-beta.26: under DLSS, the blades into its mask
    // 3.0.20-beta.47 (the meadow): the roots' picture - a root a texel (the grid's side wide, a ring a band of side
    // rows; four floats), found once a frame by meadow_roots_ps; meadow_vs draws the tufts from it
    ID3DBlob* grass3dRootsPs = nullptr;
    ID3D12PipelineState* grass3dRootsPipeline = nullptr;
    ID3D12Resource* grass3dRoots = nullptr;
    D3D12_RESOURCE_STATES grass3dRootsState = D3D12_RESOURCE_STATE_RENDER_TARGET;
    UINT grass3dRootsSrv = kNoSrv;
    int grass3dRootsWidth = 0, grass3dRootsHeight = 0;
    bool grass3dRootsFailed = false;
    // 3.0.24-beta.108 (the owner 30.11: «на стебле травы мигает цвет»), 3.0.24-beta.110: the roots held from frame to
    // frame - the frame's own (meadow_roots_ps into grass3dRootsNow) and the last frame's held ones (grass3dRootsLast,
    // swapped with grass3dRoots each frame) into grass3dRoots by meadow_hold_ps; the eye they were found from, the map
    // and the grid (a history only while all four hold). Without the pass or its pictures: the frame's own as before
    ID3DBlob* grass3dHoldPs = nullptr;
    // 3.0.24-beta.124 (the owner: «мигает ... надо режче мышку водить»): the nearest blade each pixel shows
    // (meadow_near_ps, its depth, blend MIN) before the blades are laid - only it laid there (meadow_ps)
    ID3DBlob* grass3dNearestPs = nullptr;
    ID3D12PipelineState* grass3dNearestPipeline = nullptr;
    ID3D12Resource* grass3dNearest = nullptr;
    D3D12_RESOURCE_STATES grass3dNearestState = D3D12_RESOURCE_STATE_RENDER_TARGET;
    UINT grass3dNearestSrv = kNoSrv;
    int grass3dNearestWidth = 0, grass3dNearestHeight = 0;
    bool grass3dNearestFailed = false;
    // 3.0.24-beta.127: the nearest blades laid this frame - DLSS's motion takes their depth where they are nearer
    bool grass3dNearestLaid = false;
    bool ensureGrass3dNearest(int w, int h);
    // 3.0.24-beta.111 (way Б «пучки-картинки»): the cards' picture (core grass_card) with its mips, made once
    ID3D12Resource* grass3dCard = nullptr;
    D3D12_RESOURCE_STATES grass3dCardState = D3D12_RESOURCE_STATE_COPY_DEST;
    UINT grass3dCardSrv = kNoSrv;
    bool grass3dCardFailed = false;
    bool ensureGrassCard();  // false: none (no grass in the 3D view)
    // 3.0.24-beta.129 (the owner's «делай 1-5», 3): the sky the water reflects drawn once a frame into a small picture
    // (water_sky_ps, core water::kSkyMapW x kSkyMapH) after the water's copies in the 3D view under the open sky - its
    // draws read it (t1, stage0.y bit 30) in place of skyAlong's clouds, stars and ranges for each of their pixels
    ID3DBlob* waterSkyPs = nullptr;
    ID3D12PipelineState* waterSkyPipeline = nullptr;
    ID3D12Resource* waterSky = nullptr;
    D3D12_RESOURCE_STATES waterSkyState = D3D12_RESOURCE_STATE_RENDER_TARGET;
    UINT waterSkySrv = kNoSrv;
    bool waterSkyFailed = false;
    bool waterSkyReady = false;  // this frame's
    bool drawWaterSky();
    ID3D12PipelineState* grass3dHoldPipeline = nullptr;
    ID3D12Resource* grass3dRootsNow = nullptr;
    D3D12_RESOURCE_STATES grass3dRootsNowState = D3D12_RESOURCE_STATE_RENDER_TARGET;
    UINT grass3dRootsNowSrv = kNoSrv;
    ID3D12Resource* grass3dRootsLast = nullptr;
    D3D12_RESOURCE_STATES grass3dRootsLastState = D3D12_RESOURCE_STATE_RENDER_TARGET;
    UINT grass3dRootsLastSrv = kNoSrv;
    float grass3dLastEye[3] = {0.0f, 0.0f, 0.0f};
    std::string grass3dLastMap;  // "" none
    int grass3dLastSide = 0, grass3dLastRings = 0;
    float grass3dLastStep = 0.0f;
    bool ensureGrass3dRoots(int w, int h);
    bool grass3dDone = false;
    std::string grass3dLogged;
    bool grass3dDue() const {
        return effects.grass && effects.grassAmount > 0 && effects.grass3d && grass3dPs && grass3dVs &&
               grass3dRootsPs && !grass3dRootsFailed && grassHere() &&
               groundDrawn && !grass3dDone && viewToWorldValid && camera::wideView();
    }
    bool applyGrass3d();
    // 2.6.8: the steps' hold on the blades (core/trample.hpp), made once a frame into its texture (grass_ps's t1)
    trample::Grid trample;
    ID3D12Resource* trampleData = nullptr;
    D3D12_RESOURCE_STATES trampleState = D3D12_RESOURCE_STATE_COPY_DEST;
    UINT trampleSrv = 0;
    bool trampleFailed = false;
    bool uploadTrample();  // false: no step holds (or no memory for it)
    // 1.7: the living world's ground (ao.cpp applyGroundLife): sand drifting, snow glittering, damp walls glistening
    ID3DBlob* groundLifePs = nullptr;
    // 3.0.28-beta.1 (core/snow_light): the picture's light for the winter's snow - a quarter of the size, an eighth of
    // that, both in one; false: they could not be made (told once), no snow is drawn then
    ID3DBlob* snowLightDownPs = nullptr;
    ID3DBlob* snowLightWidePs = nullptr;
    ID3DBlob* snowLightPs = nullptr;
    ID3D12PipelineState* snowLightPipelines[3] = {};
    ID3D12Resource* snowLight[3] = {};
    D3D12_RESOURCE_STATES snowLightState[3] = {};
    UINT snowLightSrv[3] = {kNoSrv, kNoSrv, kNoSrv};
    int snowLightWidth = 0, snowLightHeight = 0;  // the picture's size they are for
    bool snowLightFailed = false;
    bool ensureSnowLight(int w, int h);
    // 3.0.29-beta.4 ([effects] anime): the world as if drawn - its picture in patches twice, then the light's steps and
    // the outlines onto it; after the ground, the houses and the grass, before the characters
    ID3DBlob* animeFlatPs = nullptr;
    ID3DBlob* animePs = nullptr;
    ID3D12PipelineState* animeFlatPipeline = nullptr;
    ID3D12PipelineState* animePipelines[4] = {};  // into the target of 1, 2, 4, 8 samples (the world under DLSS: 1)
    ID3D12Resource* animeTarget[2] = {};
    D3D12_RESOURCE_STATES animeState[2] = {};
    UINT animeSrv[2] = {kNoSrv, kNoSrv};
    int animeWidth = 0, animeHeight = 0;
    bool animeFailed = false, animeDone = false;
    bool animeDue() const { return effects.anime && animeFlatPs && animePs && groundDrawn && !animeDone; }
    bool ensureAnime(int w, int h);
    void releaseAnime();
    bool applyAnime();  // once a frame; false: lost
    bool makeSnowLight(int w, int h);  // false: a new list could not begin
    void releaseSnowLight();
    ID3D12PipelineState* groundLifePipelines[4] = {};
    bool groundLifeDone = false, groundLifeLogged = false;
    trodden::WaysClock waysClock;  // 3.0.25-beta.15: the roads, the roofs and the paths eased in from their cells
    bool groundLifeWanted() const {
        return groundLifePs && ((effects.sandDrift && mapPlace.sand) || (effects.wetWalls && mapPlace.cave) ||
                                seasonsShown() || rainWetShown() || troddenShown());
    }
    // 3.0.25-beta.3 (Reddit 9.12, the owner «бери все»): the paths trodden between the map's warps where the grass
    // grows ([effects] trodden_paths: their tint in ground_life_ps, its t1 - RG32F a .gat cell, the tread and the
    // ground's height; trodden_grass: the grass's cells on them dropped, dropHalls) - made on a thread (trodden_worker)
    TroddenWorker trodden;
    ID3D12Resource* troddenData = nullptr;
    D3D12_RESOURCE_STATES troddenState = D3D12_RESOURCE_STATE_COPY_DEST;
    UINT troddenSrv = kNoSrv;
    int troddenWidth = 0, troddenHeight = 0;
    bool troddenFailed = false;
    // 3.0.27-beta.51 (F87; core/snow_hold): how much of the snow the ground holds by its own slope - ground_life_ps's
    // t0, RGBA32F a cell of ours and the neighbours' (mapWorld's, worked out with the map while the year's look lies
    // on the ground: the snow, its grass's colour)
    ID3D12Resource* snowHoldData = nullptr;
    D3D12_RESOURCE_STATES snowHoldState = D3D12_RESOURCE_STATE_COPY_DEST;
    UINT snowHoldSrv = kNoSrv;
    int snowHoldWidth = 0, snowHoldHeight = 0;
    uint32_t snowHoldKey = 0;  // MapWorld's of what is on the card; 0 none
    std::string snowHoldOf;    // 3.0.28-beta.47: its map
    bool snowHoldFailed = false;
    bool snowHoldWanted() const { return snowHoldBy(mapOutdoors, mapYear); }
    bool snowHoldBy(bool open, const seasons::Look& year) const {
        return open && effects.seasons &&
               ((effects.seasonSnow && year.snow > 0.0f) ||
                (effects.seasonGrass && (year.dry > 0.0f || year.lush > 0.0f)));
    }
    bool uploadSnowHold();  // into the frame's list once worked out; false: not on the card
    // a grid of four floats a cell onto the card (its texture made anew for another size), in this frame's list
    bool uploadCells(ID3D12Resource*& data, D3D12_RESOURCE_STATES& state, UINT& srv, int& width, int& height,
                     const float* texels, int w, int h, const char* what);
    // 3.0.27-beta.78 (F183): the same in parts - its texture, then rows of the whole's `texels` as many at a time as
    // there is time for; and rows of any texture of one level written by `fill` straight into the upload memory, each
    // `pitch` bytes after the one before it. Left to be copied into; false: no memory for them
    bool makeCells(ID3D12Resource*& data, D3D12_RESOURCE_STATES& state, UINT& srv, int& width, int& height, int w,
                   int h, const char* what);
    bool putCells(ID3D12Resource* data, D3D12_RESOURCE_STATES& state, int width, const float* texels, int row,
                  int rows);
    bool putRows(ID3D12Resource* into, D3D12_RESOURCE_STATES& state, DXGI_FORMAT format, int width, int row, int rows,
                 const std::function<void(uint8_t* to, size_t pitch)>& fill);
    // 3.0.25-beta.4 (the owner 9.12 «делай все» - the seasons page's 2, 3): the cells under the winter's snow too -
    // its roads packed (season_roads), the paths between the warps trodden in it (season_paths); towns as well
    bool winterWays() const {  // 3.0.25-beta.6: and the roofs' (their height over the ground from the cells)
        return effects.seasons && effects.seasonSnow && mapYear.snow > 0.0f && mapOutdoors &&
               (effects.seasonRoads || effects.seasonPaths || effects.seasonRoofs || driftCells() || snowToneNow());
    }
    // 3.0.25-beta.35 (the owner 11.12 on the drifts page): the drifts' parts that need the map's cells (core
    // snowdrifts: by the walls, round the posts, the roads' kind); the posts' feet read with an outdoor map in winter
    bool driftCells() const {
        return effects.seasonSnowdrifts || effects.seasonDriftPosts || effects.seasonRoadSnow != 0;
    }
    bool driftPostsWanted() const { return driftPostsBy(mapOutdoors, mapYear); }
    bool driftPostsBy(bool open, const seasons::Look& year) const {
        return effects.seasons && effects.seasonSnow && effects.seasonDriftPosts && year.snow > 0.0f && open;
    }
    // 3.0.25-beta.4 (the seasons page's 8): the 3D grass's winter - dry straw, sparser and lower, from under the snow
    // (meadow_roots_ps sourceRect.x the snow lying; the map's cells tell its grass from its roads)
    float winterMeadow() const { return effects.seasons && effects.seasonGrass && mapOutdoors ? mapYear.snow : 0.0f; }
    // 3.0.25-beta.7 (the seasons page's 11: «3D-трава желтеет»): the bright autumn's grass yellowing - its dry, no snow
    float autumnMeadow() const {
        return effects.seasons && effects.seasonAutumn && mapOutdoors && mapYear.snow <= 0.0f ? mapYear.dry : 0.0f;
    }
    bool troddenWanted() const {
        return ((effects.troddenPaths || effects.troddenGrass) && mapGrass) || winterWays() || winterMeadow() > 0.0f;
    }
    bool troddenMade() const { return trodden.made() && !trodden.made()->texels.empty() && !troddenFailed; }
    bool troddenShown() const { return effects.troddenPaths && mapGrass && troddenMade(); }
    // ground_life_ps's twinY: 1 the paths' earth on the grass, 2 the winter's roads, 4 the winter's paths, 8 (3.0.25-
    // beta.6) the roofs white, 32 (3.0.29-beta.65) the snow's waves (on the ground alone: by its height); 0 none
    int groundWays() const {
        if (!troddenMade()) return 0;
        const bool winter = winterWays();
        return (troddenShown() ? 1 : 0) + (winter && effects.seasonRoads ? 2 : 0) +
               (winter && effects.seasonPaths ? 4 : 0) + (winter && effects.seasonRoofs ? 8 : 0) +
               (winter && driftCells() ? 16 : 0) +  // 3.0.25-beta.35: 16 the drifts
               (winter && snowToneNow() ? 32 : 0);
    }
    bool uploadTrodden();  // into the frame's list once made; false: not on the card
    // 3.0.25-beta.4: the crowns' season (tree_seasons; the winter's rime beyond Lutie's with the seasons on the map,
    // trees::shown) and the snow on the pines' tiers ([effects] season_tree_snow, by the snow lying)
    trees::Season treeSeasonShown() const {
        return effects.treeSeasons ? trees::shown(mapSeason, mapName, effects.seasons, effects.seasonBlossom,
                                                  effects.seasonAutumn)
                                   : trees::Season::Green;  // 3.0.25-beta.7: the blossom, the bright autumn
    }
    float treeSnowCaps() const {
        return effects.seasons && effects.seasonTreeSnow ? trees::snowCapsOf(mapYear.snow) : 0.0f;
    }
    // 1.20: the year on the whole map, the rain's wet on the walls and roofs (ground_life_ps)
    bool seasonsShown() const {  // 3.0.25-beta.5: and the thaw's wet ground
        return effects.seasons && ((effects.seasonSnow && mapYear.snow > 0.0f) ||
                                   (effects.seasonGrass && (mapYear.dry > 0.0f || mapYear.lush > 0.0f)) ||
                                   (effects.seasonDrifts && mapYear.wet > 0.0f));
    }
    bool rainWetShown() const { return effects.rainWet && effects.weather && mapWeather == weather::Kind::Rain; }
    bool groundLifeDue() const { return groundLifeWanted() && groundDrawn && !groundLifeDone && viewToWorldValid; }
    bool applyGroundLife();  // once a frame, before the characters; false: lost
    float waterLife() const;  // 1.7: water_ps's bits (draw.cpp)
    void noteWaterLevel(const FrameRecord& rec, const DrawCmd& d);
    float waterLevel = 0.0f;  // the last water seen, its height in the world (up is -y)
    std::string planeToldFor;  // 3.0.24-beta.107: the map the mirror's plane was told for
    // 3.0.25-beta.43: the map a water draw's corners far from its file's level (noteWaterLevel), a step on dry ground's
    // splash left out (applyCritters) were told for, and how many times
    std::string farWaterMap, drySplashMap;
    int farWaterTold = 0, drySplashTold = 0;
    void dropStaleWaterNote();  // draw.cpp: a level noted before the map's file was read, not its water
    std::string snowLineToldFor;  // 3.0.25-beta.11: the map the snow's water line was told for
    std::string driftsToldFor;    // 3.0.25-beta.35: the map the drifts were told for
    int driftsTold = 0;           // 3.0.25-beta.36: what was told (snowdrifts::toldOf)
    float waterTop = 0.0f;    // 2.7.3: the highest its waves have come on this map (the grass's line)
    bool waterLevelKnown = false, waterLevelNoted = false;
    // 0.80: footprints and dust (ao.cpp applySteps) - the characters' feet followed (actor_shadows.cpp)
    footsteps::Tracker footTracker;
    ID3DBlob* stepsPs = nullptr;
    ID3D12PipelineState* stepsPipelines[4] = {};
    ID3D12Resource* stepsData = nullptr;  // R32G32B32A32, two texels a step
    D3D12_RESOURCE_STATES stepsDataState = D3D12_RESOURCE_STATE_COPY_DEST;
    UINT stepsDataSrv = 0;
    bool stepsDone = false;
    bool stepsLogged = false;
    int stepKind() const {  // 1 snow, 2 sand, 3 dust, 0 none
        if (!effects.footprints || !stepsPs) return 0;
        return mapWeather == weather::Kind::Snow || winterSnowLies() ? 1
               : mapDesert                                        ? 2
               : mapOutdoors && effects.stepDust                  ? 3
                                                                  : 0;
    }
    // 3.0.25-beta.4 (the seasons page's 4): the winter's snow on the ground - the prints in it where it lies
    // (steps_ps sourceRect.x), not the map's own snow
    bool winterSnowLies() const {
        return effects.seasons && effects.seasonSnow && mapYear.snow > 0.0f && mapOutdoors &&
               mapWeatherChosen != weather::Kind::Snow;  // 3.0.25-beta.5: the season's own snowfall on it too
    }
    // 3.0.26-beta.19 ([effects] season_halo; core aicopy::tintOnSnow): the winter's snow on this map's ground as
    // ground_life_ps lays it (applyGroundLife's sourceRect.x)
    bool snowGroundShown() const {
        return seasonsShown() && effects.seasonSnow && groundLifeWanted() && yearShown().snow > 0.0f;
    }
    std::string haloToldMap;  // 3.0.26-beta.19: the gold halo told once a map
    // 3.0.29-beta.65 ([effects] season_snow_tone): the snow's tone as the shaders take it (snowColour) - as the anime
    // world's light has to get it while that light falls on the picture after
    uint32_t snowToneNow() const {
        return seasons::snowTone(effects.seasonSnowTone, effects.anime && animeFlatPs && animePs);
    }
    // 3.0.25-beta.5 (the owner 9.12 «делай все» - the seasons page, items 5, 12-19; weather.cpp): the winter's air,
    // water and day
    int monthShown() const;           // the month of the season shown (effects.season)
    weather::Now weatherNow() const;  // drawn this moment: the map's own or the schedule's snow (kind None: none)
    void takeWeather();               // the map's: the chosen, the season's with the snowfall's box (drawnKind)
    seasons::Look yearShown() const;  // the year with the scheduled snowfall's snow on it (item 5)
    bool coolWanted() const;          // item 19: the picture cooler while the snow lies
    float winterLight() const;        // 3.0.25-beta.15: Lutie's light (night_ps fogColor.y), 0 none
    night_look::Look nightLookNow() const;  // 3.0.27-beta.52: the light of the time (night_ps, the painted land)
    float winterSky() const;          // item 17: the winter in the 3D sky (0-1)
    float iceNow() const;             // item 12: the lakes' and rivers' ice (0-1) - the sea's none
    float winterSeaNow() const;       // item 14: the sea's winter (0-1)
    bool seaWater() const;            // the map's water a sea's - its outline a part under it (kept by map)
    mutable std::string seaOf;        // the map seaWater told of
    mutable bool seaKept = false;
    const SeaRidge& seaRidgeNow() const;  // 3.0.29-beta.34
    mutable SeaRidge seaRidge;
    mutable std::string seaRidgeOf;
    bool snowfallTold = false, blizzardTold = false;
    float stepLife() const {
        const float prints = stepKind() == 3 ? 0.9f : stepKind() == 1 ? 25.0f : stepKind() ? 14.0f : 0.0f;
        return std::max(std::max(prints, ripplesWanted() ? kRippleLife : 0.0f), crittersNeedFeet() ? 2.0f : 0.0f);
    }
    // 0.94: rings on the water where the steps go (water_ps) - the feet followed for them too, shadows on or off
    static constexpr float kRippleLife = 1.6f;
    bool ripplesWanted() const { return effects.ripples && effects.water && waterPs; }
    bool feetWanted() const { return stepKind() || ripplesWanted() || crittersNeedFeet(); }
    // the round shadows' middles drawn this frame, in the world; 3.0.25-beta.42: with their gaits
    std::vector<footsteps::Foot> frameFeet;
    void noteFoot(const FrameRecord& rec, const DrawCmd& d);
    // 3.0.25-beta.42 ([effects] footprints_by_gait): each one's print by how it goes (core/gait) - the frame's round
    // shadows with the gaits of the layers standing on them, from its record once a frame (noteGaits, holiday.cpp,
    // as the breath's mouths); noteFoot takes each shadow's
    bool gaitsWanted() const { return effects.footprints && effects.footprintsByGait && feetWanted(); }
    bool gaitsDue() const { return gaitsWanted() && groundDrawn && !gaitsNoted; }
    void noteGaits(const FrameRecord& rec, size_t from);
    std::vector<gait::ShadowGait> frameGaits;
    bool gaitsNoted = false;
    std::string gaitsLoggedMap;
    bool stepsDue() const { return stepKind() && groundDrawn && !stepsDone && viewToWorldValid; }
    bool applySteps();  // once a frame, the world finished; false: lost
    float flashNow() const;  // 0.80: the thunderstorm's lightning now (0-1), where it rains
    // 0.78: bloom (ao.cpp)
    ID3DBlob* bloomDownPs = nullptr;
    ID3DBlob* bloomApplyPs = nullptr;
    ID3D12PipelineState* bloomDownPipeline = nullptr;
    ID3D12PipelineState* bloomBlurPipeline = nullptr;
    ID3D12PipelineState* bloomApplyPipelines[4] = {};
    ID3D12Resource* bloomTarget[2] = {};
    D3D12_RESOURCE_STATES bloomState[2] = {D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_RENDER_TARGET};
    UINT bloomSrv[2] = {};
    int bloomWidth = 0, bloomHeight = 0;
    bool bloomFailed = false;
    bool bloomDone = false;
    bool bloomWanted() const {  // 0.83: the new map's fade goes with it
        return (effects.bloom ||
                mapFadeNow() < 1.0f) &&
               bloomDownPs && bloomApplyPs && dofBlurPs;
    }
    double mapFadeStart = -1.0;  // 0.83: the effects' seconds when the map changed; below 0 none
    float mapFadeNow() const {  // 1 when done; 3.0.6-beta.2: by the seconds that never go round
        return effects.mapFade ? effect_clock::mapFade(const_cast<Impl*>(this)->effectSeconds(), mapFadeStart)
                               : 1.0f;
    }
    bool bloomDue() const { return bloomWanted() && groundDrawn && !bloomDone; }
    bool applyBloom();  // once a frame, the world finished, before its colours; false: lost
    void releaseBloom();
    // 0.77: the sun's shadows of the houses, walls and trees - under the open sky, by day
    bool applyAo();  // once a frame (aoDone); false: lost
    bool gradeWanted() const { return effects.grade; }
    bool nightDue() const {  // 0.74: also for the time of day's tint; 0.79: and the region's look
        return (effects.nightNow > 0 || (effects.dayCycle && effects.dayNow >= 0) ||
                (effects.regionLooks && mapRegion) || flashNow() > 0.0f || coolWanted() || winterLight() > 0.0f) &&
               nightPs && groundDrawn && !nightDone;
    }
    bool mapRegion = false;  // 0.79: the map is of a region with a look of its own (core/region_look.hpp)
    bool applyNight();  // 0.63: once a frame, before the torches' light; false: lost
    bool waterfallsDue() const {
        return effects.water && effects.waterfalls && waterfallPs && groundDrawn && !waterfallsDone;
    }
    bool applyWaterfalls();  // 0.65: once a frame, after the torches; false: lost
    ID3D12PipelineState* waterfallPipeline(UINT samples);
    bool gradeDue() const { return gradeWanted() && groundDrawn && !gradeDone; }
    bool applyGrade();  // once a frame (gradeDone), the world drawn: before its glow and the interface; false: lost
    // 3.0.27-beta.43: the passes over the world's opaque draws that are due (the seams' strips, the corner shading, the
    // ground's life, the 3D view's sun shadows, its sky where nothing is drawn, the grass) - at the world's first
    // blended draw, before the characters and the own water; finishWorld's when none came. False: lost
    bool applyUnderBlended();
    // The world's shadows if they are due, then its colours: before the interface, a present or a read of the
    // picture (and under DLSS before the upscale). False: lost.
    bool finishWorld();
    bool copySceneColor();  // the world's picture so far into sceneColor, one sample per pixel
    bool ensureAo(int w, int h);
    void releaseAo();
    ID3D12PipelineState* aoApplyPipeline(UINT samples);
    // One full-screen pass into dst (dstW x dstH): the constants, t0 = srv0 (sampled linearly, clamped) and, with
    // scene, the picture and depth copies (t2-t4). The sources are in their shader state already.
    bool effectPass(ID3D12PipelineState* pso, ID3D12Resource* dst, D3D12_RESOURCE_STATES& dstState,
                    D3D12_CPU_DESCRIPTOR_HANDLE dstRtv, int dstW, int dstH, Constants& c, UINT srv0, bool scene,
                    UINT srv1 = kNoSrv,                 // t1: srv0 again unless given
                    const D3D12_RECT* clip = nullptr,   // 0.23: only these pixels
                    UINT vertices = 3,                  // 1.7: the vertex shader's own quads (critters_vs)
                    UINT sceneT5 = kNoSrv,              // 2.2.1: the scene table's t5 (the grass: the ground)
                    const StageSetup* sampler1 = nullptr);  // 3.0.24-beta.111: s1 its own (the grass's cards)
    // 2.2.2: an effect pass over the world's picture - the upscaler's world while it upscales (DLSS, TAA, ui_native),
    // else the target (twenty passes wrote both calls out, the same arguments twice)
    bool worldPass(ID3D12PipelineState* pso, int w, int h, Constants& c, UINT srv0, bool scene, UINT srv1 = kNoSrv,
                   const D3D12_RECT* clip = nullptr, UINT vertices = 3, UINT sceneT5 = kNoSrv,
                   const StageSetup* sampler1 = nullptr) {
        return upscale ? effectPass(pso, world, worldState, rtvHandle(kRtvWorld), w, h, c, srv0, scene, srv1, clip,
                                    vertices, sceneT5, sampler1)
                       : effectPass(pso, target, targetState, rtvHandle(kRtvTarget), w, h, c, srv0, scene, srv1, clip,
                                    vertices, sceneT5, sampler1);
    }
    float waterTime();            // seconds since the first water, an hour round (the shaders')
    double effectSeconds();       // 3.0.6-beta.2: the same never round - the ages taken here
    ID3D12PipelineState* glowAddPipeline(UINT samples, bool upscaledFormat);
    ID3D12PipelineState* glowLightPipeline(UINT samples, bool upscaledFormat);
    // One full-screen pass of the glow: src (sampled linearly, clamped) into dst; blendFactor with glow_up_ps.
    bool glowPass(ID3D12PipelineState* pso, ID3D12Resource* src, D3D12_RESOURCE_STATES& srcState, UINT srcSrv,
                  int srcW, int srcH, ID3D12Resource* dst, D3D12_RESOURCE_STATES& dstState,
                  D3D12_CPU_DESCRIPTOR_HANDLE dstRtv, int dstW, int dstH, float strength, bool first,
                  float blendFactor = 1.0f);
};

// 0.39.2: an effect timed for as long as it runs (Renderer::Impl::effectBegin, effectEnd).
struct EffectTime {
    Renderer::Impl& m;
    EffectTimer e;
    EffectTime(Renderer::Impl& impl, EffectTimer which) : m(impl), e(which) { m.effectBegin(e); }  // and a crumb
    ~EffectTime() { m.effectEnd(e); }
    EffectTime(const EffectTime&) = delete;
    EffectTime& operator=(const EffectTime&) = delete;
};

}  // namespace uagfx::gpu
