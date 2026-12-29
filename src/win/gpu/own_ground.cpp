#include <windows.h>

#include <d3d12.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <functional>

#include "core/d3d7.hpp"
#include "core/game_camera.hpp"
#include "core/ground_states.hpp"
#include "core/near_ring.hpp"
#include "core/own_ground.hpp"
#include "core/own_ground_card.hpp"
#include "core/put_up.hpp"
#include "core/quad_batch.hpp"
#include "core/trees.hpp"
#include "core/view3d.hpp"
#include "core/water.hpp"
#include "win/gpu/impl.hpp"
#include "win/log.hpp"

namespace uagfx::gpu {
namespace {

constexpr int kAtlasStrip = 256;                    // the lightmaps' rows a piece
// smooth (and the strips between the textures) where a cell is 40 pixels or more on the screen (about 1000 at the
// game's 1080), the game's own cells past it - 3.0.4-beta.15: to 1500 before, much of the pass's 7.7 ms a frame on an
// i7-8700 (R-N6FC5V); 3.0.19-beta.20: core own_ground::fineDepthOf (the 3D view from 150, R-K2JPUU)
constexpr int kRelitAPicture = 8;  // 3.0.4-beta.28: chunks made again a picture when the hills' light moved
constexpr unsigned kWallsChecked = 32;  // 3.0.7-beta.3: the game's walls seen before the log tells how many are alike
constexpr unsigned kTopsChecked = 1000;  // 3.0.27-beta.47: likewise the corners of its tops
constexpr float kFactorsJump = 0.1f;     // 3.0.27-beta.47: the game's ground factors moved so far at once - no fade
// 3.0.20-beta.23: the own ground's vertices put up on the card a piece (4 MB of them, their blends; 3.0.27-beta.69: as
// many pieces a picture as core/put_up says, on the own ground's threads)
constexpr uint32_t kGroundPiece = 131072;
constexpr uint32_t kModelsColourPiece = 131072;
// 3.0.24-beta.77: all of the game's ground cells' colours noted while the corners seen are fewer than kNotesAllBelow or
// the last picture's notes gave more than kNotesNewMost new ones (a map's first pictures, land never seen); a quarter
constexpr uint32_t kNotesAllBelow = 64, kNotesNewMost = 256;  // 3.0.24-beta.77: the far models' colours a picture

// a ground's mesh by its number (ChunkJob::which): the smooth one, the plain one, (3.0.20-beta.30) the outskirts
const terrain::Mesh& meshOf(const OwnGround& g, int which) {
    return which == 2 ? g.outskirts : which ? g.distant : g.mesh;
}
constexpr float kMorphFrom = 0.75f;  // 3.0.4-beta.29: of fineDepth - the smooth ground eased onto the plain past it

}  // namespace

// 3.0.4-beta.10: a texture of the own ground's - made as Renderer::createTexture makes the game's, its id the driver's
uint32_t Renderer::Impl::ownTexture(int width, int height, int levels, ID3D12Resource* made) {
    Texture t;
    t.width = width;
    t.height = height;
    t.levels = std::max(1, levels);
    t.srv = allocSrv();
    if (t.srv == kNoSrv) {
        releaseCom(made);
        return 0;
    }
    t.resource = made ? made
                      : createTexture2D(device, width, height, t.levels, DXGI_FORMAT_B8G8R8A8_UNORM,
                                        D3D12_RESOURCE_FLAG_NONE, D3D12_RESOURCE_STATE_COPY_DEST, nullptr);
    if (!t.resource) {
        freeSrv.push_back(t.srv);
        return 0;
    }
    device->CreateShaderResourceView(t.resource, nullptr, cpuSrvHandle(t.srv));
    const uint32_t id = nextOwnTexture++;
    char name[48];
    std::snprintf(name, sizeof name, "own ground %u, %dx%d", unsigned(id - 0xF0000000u), width, height);
    nameResource(t.resource, name);
    textures.emplace(id, t);
    return id;
}

ID3D12Resource* Renderer::Impl::worldTexture(const OwnGround& g, const OwnGround::Picture& p) {
    OwnState::GoingUp& going = ownState.going;
    if (going.noHeap) return nullptr;
    const D3D12_RESOURCE_DESC d = texture2D(p.width, p.height, std::max(int(p.levels.size()), 1),
                                            DXGI_FORMAT_B8G8R8A8_UNORM, D3D12_RESOURCE_FLAG_NONE, 1);
    const D3D12_RESOURCE_ALLOCATION_INFO need = device->GetResourceAllocationInfo(0, 1, &d);
    if (!need.SizeInBytes || need.SizeInBytes >= heaprow::kAlone) return nullptr;  // (~0: no such texture)
    if (!going.row.fits(need.SizeInBytes, need.Alignment)) {
        uint64_t toCome = 0;  // of those not up yet, nearly - in blocks as the card lays them
        const auto add = [&toCome](const std::vector<OwnGround::Picture>& pictures, size_t from) {
            for (size_t k = from; k < pictures.size(); ++k) {
                uint64_t bytes = 0;
                for (const std::vector<uint32_t>& level : pictures[k].levels) bytes += level.size() * 4;
                toCome += (bytes + heaprow::kBlock - 1) / heaprow::kBlock * heaprow::kBlock;
            }
        };
        add(g.textures, ownState.texture);
        add(g.modelTextures, ownState.modelTexture);
        add(g.waterPictures, ownState.waterPicture);
        D3D12_HEAP_DESC heap{};
        heap.SizeInBytes = heaprow::heapFor(need.SizeInBytes, toCome);
        heap.Properties.Type = D3D12_HEAP_TYPE_DEFAULT;
        heap.Alignment = D3D12_DEFAULT_RESOURCE_PLACEMENT_ALIGNMENT;
        heap.Flags = D3D12_HEAP_FLAG_ALLOW_ONLY_NON_RT_DS_TEXTURES;
        ID3D12Heap* made = nullptr;
        const HRESULT hr = device->CreateHeap(&heap, __uuidof(ID3D12Heap), reinterpret_cast<void**>(&made));
        if (FAILED(hr) || !made) {
            LOG_INFO("own ground: %s - no piece of %.0f MB of the card's memory for its textures (0x%08lX): each with "
                     "memory of its own", g.map.c_str(), double(heap.SizeInBytes) / 1048576.0,
                     static_cast<unsigned long>(hr));
            going.noHeap = true;
            return nullptr;
        }
        ownHeaps.push_back(made);
        going.row.begin(heap.SizeInBytes);
    }
    ID3D12Resource* r = nullptr;
    const uint64_t at = going.row.put(need.SizeInBytes, need.Alignment);
    if (FAILED(device->CreatePlacedResource(ownHeaps.back(), at, &d, D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
                                            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&r))))
        return nullptr;
    return r;
}

// Its textures let go as the game's are (retireDying, once the GPU is past them)
void Renderer::Impl::dropOwnGround() {
    for (uint32_t id : ownState.ids)
        if (id && textures.count(id)) dying.push_back(id);
    for (uint32_t id : ownState.modelIds)  // 3.0.4-beta.14
        if (id && textures.count(id)) dying.push_back(id);
    ownState.modelIds.clear();
    ownState.modelTexture = ownState.modelLevel = 0;
    for (uint32_t id : ownState.waterIds)  // 3.0.4-beta.20
        if (id && textures.count(id)) dying.push_back(id);
    ownState.waterIds.clear();
    ownState.waterPicture = ownState.waterPictureLevel = 0;
    ownState.modelLikeKnown = false;
    ownState.modelsAhead = 0;
    ownState.modelFrames = 0;
    ownState.waterTexture = ownState.waterColour = 0;  // 3.0.4-beta.20: the game's water picture of another map
    ownState.lightOn = false;  // 3.0.4-beta.30: the corners' light made again for the next map
    std::vector<float>().swap(ownState.cornerLight);
    ownState.wavePhaseKnown = false;
    ownState.waterLikeKnown = ownState.waterWaitLogged = false;
    ownState.waterFrames = 0;
    ownState.waterMost = 0;
    if (ownState.atlas && textures.count(ownState.atlas)) dying.push_back(ownState.atlas);
    if (ownState.atlasSunless && textures.count(ownState.atlasSunless)) dying.push_back(ownState.atlasSunless);
    ownState.atlasSunless = 0;  // 3.0.20-beta.50
    ownState.atlasSunlessRow = 0;
    dyingHeaps.insert(dyingHeaps.end(), ownHeaps.begin(), ownHeaps.end());  // 3.0.27-beta.70: after its textures
    ownHeaps.clear();
    ownState.serial = 0;
    ownState.takenIn = 0;
    ownState.ids.clear();
    ownState.atlas = 0;
    ownState.texture = ownState.level = 0;
    ownState.atlasRow = 0;
    ownState.up = ownState.groundUp = false;
    ownState.refused = false;  // 3.0.18-beta.204
    ownState.frame = false;
    for (int m = 0; m < 3; ++m) {  // 3.0.4-beta.12
        std::vector<uint32_t>().swap(ownState.colours[m]);
        std::vector<uint8_t>().swap(ownState.fresh[m]);
    }
    std::vector<int32_t>().swap(ownState.chunkAt);
    ownState.frames = 0;
    ownState.slowest = 0.0;
    ownState.most = 0;
    ownState.cornersChanged = ownState.chunksMade = 0;
    ownState.made.valid = false;  // its record names the textures let go
    ownState.likeKnown = false;
    ownState.reused = 0;
    ownState.sinceMade = 0;
    ownState.minuteFrames = ownState.minuteReused = 0;  // 3.0.4-beta.27
    std::fill(ownState.anew, ownState.anew + 8, 0u);
    if (groundCard) discard(groundCard);  // 3.0.20-beta.23: the card may still read it - let go with its list
    groundCard = nullptr;
    groundCardSerial = groundCardUp = 0;
    if (modelsCard) discard(modelsCard);  // 3.0.24-beta.77: the models' likewise
    modelsCard = nullptr;
    modelsCardSerial = modelsCardUp = modelsColoursUp = 0;
    modelsColoursReady = false;
    modelsTintKey = ~0ull;
    modelsTintUpTo = 0;
    for (std::vector<uint8_t>& f : groundCardFresh) std::vector<uint8_t>().swap(f);
}

bool Renderer::Impl::nearOnlySet() const {  // the 64-bit renderer's alone (MapWorld reads it there alone)
    return sizeof(void*) == 8 && !effects.ownGround && mapOutdoors &&
           nearring::aloneInView(effects.nearMaps, effects.edgeLand, camera::wideView(), effects.nearMapsNormal,
                                 groundOnCard());
}

bool Renderer::Impl::ownWallsSet() const {
    return !effects.ownGround && effects.roomWalls3d && camera::wideView();
}

// 3.0.23-beta.6: «Своя земля» on - the whole of it; off - its walls alone, in the 3D view
bool Renderer::Impl::ownSet(const OwnGround& g) const {
    return g.wallsOnly ? ownWallsSet() : g.nearOnly ? nearOnlySet() : effects.ownGround;
}

// 3.0.27-beta.16 (RO Classic+ idea 21): the 3D view's, or the game's own with [view3d] near_maps_normal
bool Renderer::Impl::ringView() const { return nearring::ringInView(camera::wideView(), effects.nearMapsNormal); }

bool Renderer::Impl::nearRingDrawn() const {
    const OwnGround* g = mapWorld.ownGround();
    return g && g->nearRing && ownState.serial == g->serial && ownState.groundUp && !ownState.wallsOnly &&
           ringView() && mapOutdoors &&
           (!ownState.nearOnly || (ownSet(*g) && groundCardReadyFor(*g)));  // .62: card alone
}

// 3.0.24-beta.159 (R-SC9HX6 «два Геффена»): the map's models left out as a field's painted copy of the town beside it
// (OwnGround::leftOutOwn) told while the ring is drawn - the game's own of them hidden then - and none when it is not:
// the copy back where no town is drawn past the seam. 3.0.27-beta.70 (F173; TestHD 26.12: a second after Prontera's
// gate its field had no gate at all): and till the town's own models are up - the ring's ground is drawn before them
void Renderer::Impl::tellLeftOut() {
    if (!leftOutSink) return;
    const OwnGround* g = mapWorld.ownGround();
    const uint32_t now = g && !g->leftOutOwn.empty() && ownState.up && nearRingDrawn() ? g->serial : 0;
    if (now == leftOutTold) return;
    leftOutTold = now;
    if (now) leftOutSink(leftOutContext, g->map, g->leftOutOwn.data(), g->leftOutOwn.size() / 9);
    else leftOutSink(leftOutContext, std::string(), nullptr, 0);
}

// 3.0.24-beta.156 (R-GHNBP2, malangdo: «какая то проблема с дальностью прорисовки»): before, such a map ended at the
// sight's 1250 - its own water cut off there, the sea past its edge drawn at every depth, the sky seen in a band
// between them; the world's bend off (its horizon short of the sight). Its own ground's (not the ring alone's), all up
// on the card - drawn from there the far chunks cost little (3.0.19-beta.21, R-4JGBJS: on the CPU, up to 16 ms)
bool Renderer::Impl::loneReachDrawn() const {
    const OwnGround* g = mapWorld.ownGround();
    return g && !g->nearRing && effects.nearMaps && ownState.serial == g->serial && ownState.groundUp &&
           !ownState.wallsOnly && !ownState.nearOnly && camera::wideView() && mapOutdoors &&
           !g->outskirts.chunks.empty() && !view3d::hungMap(mapName) && groundCardReadyFor(*g);
}

float Renderer::Impl::ownMostDepth() const {
    const float base = own_ground::mostDepthOf(camera::wideView(), camera::sightNow());
    const OwnGround* g = mapWorld.ownGround();
    if (nearRingDrawn()) return std::max(base, g->nearReach + float(std::max(g->width, g->height)) * g->zoom * 0.5f);
    if (loneReachDrawn()) return std::max(base, own_ground::loneReach(g->width, g->height, g->zoom));
    return base;
}

own_ground::Bend Renderer::Impl::farBendNow() const {
    const OwnGround* g = mapWorld.ownGround();
    if (!effects.worldBend || !camera::wideView() || !mapOutdoors || !viewToWorldValid || !g ||
        g->serial != ownState.serial || g->wallsOnly || view3d::hungMap(mapName) || g->outskirts.chunks.empty())
        return {};  // a map hung in the sky keeps its edge over the sky (no land round it to bend)
    const map::Axes axes = mapWorld.axes().known() ? mapWorld.axes() : map::Axes{1, 1, 1};
    const float sign[3] = {float(axes.x), float(axes.y), float(axes.z)};
    const float eye[3] = {viewToWorld[9] * sign[0], viewToWorld[10] * sign[1], viewToWorld[11] * sign[2]};
    float groundWorld = 0.0f;
    const float ground = mapWorld.groundAt(viewToWorld[9], viewToWorld[11], groundWorld) ? groundWorld * sign[1]
                                                                                         : eye[1] + 100.0f;
    return own_ground::bendFor(eye, ground, camera::sightNow(), kBendHorizon * ownMostDepth());
}

void Renderer::Impl::seaLevelsTo(float out[3]) const {
    out[0] = waterLevel, out[1] = out[2] = 0.0f;
    if (!viewToWorldValid || !ownState.seaPast) return;
    const map::Axes axes = mapWorld.axes().known() ? mapWorld.axes() : map::Axes{1, 1, 1};
    const float sign[3] = {float(axes.x), float(axes.y), float(axes.z)};
    float toWorld[12], at[3];
    for (int k = 0; k < 12; ++k) toWorld[k] = viewToWorld[k] * sign[k % 3];  // the file's places
    const camera::Projection proj = camera::projectionFor(gameWidth, gameHeight);
    own_ground::seaAcross(ownState.seaRim, toWorld, -proj.cx / proj.f0, (float(gameWidth) - proj.cx) / proj.f0,
                          waterLevel * sign[1], at);
    out[0] = at[1] * sign[1], out[1] = (at[0] - at[1]) * sign[1], out[2] = (at[2] - at[1]) * sign[1];
}

// 3.0.27-beta.69 (F168): what is wanted of the read of a map by its year - as finishWorld and setMap ask for the shown
// one's
MapWorld::Season Renderer::Impl::seasonAsks(const std::string& map) const {
    living::Place place;
    const seasons::Look year = yearOf(map, place);
    const bool open = outdoors(map);
    MapWorld::Season out;
    out.eaves = garlandsIn(map) || iciclesIn(map, year);
    out.driftPosts = driftPostsBy(open, year);
    out.snowHold = snowHoldBy(open, year);
    return out;
}

void Renderer::Impl::expectNextMap() {
    const ULONGLONG now = GetTickCount64();
    if (sizeof(void*) == 4 || now - nextMapAt < 250) return;
    nextMapAt = now;
    // the ring is drawn by the card alone
    const bool wanted = effects.nextMapAhead && effects.nearMaps && groundOnCard() && ringView() && !nextMap.empty();
    if (wanted)
        nextMapIdle = 0;
    else if (!nextMapIdle)
        nextMapIdle = now;
    if (!wanted && (!nextMapTold || now - nextMapIdle < 10000)) return;  // kept a while: a step aside, a map loading
    if (mapWorld.reading() || (ownState.serial && !ownState.up)) {  // the shown one's first
        nextMapCalm = 0;
        return;
    }
    if (!nextMapCalm) nextMapCalm = now;
    if (now - nextMapCalm < 2000) return;
    nextmap::WhyNot not_ = nextmap::WhyNot::None;
    if (wanted) {
        SYSTEM_INFO si{};
        GetSystemInfo(&si);
        MEMORYSTATUSEX memory{};
        memory.dwLength = sizeof memory;
        SYSTEM_POWER_STATUS power{};
        nextmap::Machine m;
        m.threads = unsigned(si.dwNumberOfProcessors);
        m.freeMb = GlobalMemoryStatusEx(&memory) ? memory.ullAvailPhys >> 20 : 0;
        m.battery = GetSystemPowerStatus(&power) && power.ACLineStatus == 0;
        not_ = nextmap::whyNot(m, nextMapTold);
        if (not_ != nextMapNot && not_ != nextmap::WhyNot::None)
            LOG_INFO("next map: %s not read ahead - %s (%u threads, %llu MB free)", nextMap.c_str(),
                     nextmap::word(not_), m.threads, static_cast<unsigned long long>(m.freeMb));
        nextMapNot = not_;
    }
    nextMapTold = wanted && not_ == nextmap::WhyNot::None;
    mapWorld.expect(nextMapTold ? nextMap : std::string(), nextMapTold ? seasonAsks(nextMap) : MapWorld::Season{});
}

// At the picture's first ground draw of the game's: the map's own ground read (MapWorld), its textures made and their
// pictures put up - a few a frame, the full colours with their mipmaps (the AI textures know them by their 16-bit
// texels, as the game's), the lightmaps in strips. True: drawn this picture in place of the game's.
bool Renderer::Impl::prepareOwnGround() {
    MapWorld::Settings wanted;  // 3.0.27-beta.77 (F185): all at once, the map read again where they ask for it
    wanted.ownGround = effects.ownGround;
    wanted.roomWalls = effects.roomWalls3d;
    wanted.walls = ownWallsWanted();
    wanted.outskirtsRelief = !effects.skyPanorama;
    wanted.nearRing = effects.nearMaps;
    wanted.landPast = effects.edgeLand && groundOnCard();  // 3.0.27-beta.96 (F223)
    wanted.easeSeams = effects.easeSeams;
    wanted.realTowns = effects.realTowns;
    wanted.seamsByPortals = effects.seamsByPortals;
    wanted.farMaps = effects.farMaps;
    wanted.worldSea = effects.worldSea;
    wanted.farTextures = effects.farTextures;
    wanted.sunShadows = sizeof(void*) != 4 && effects.sunShadows3d && camera::wideView();  // 3.0.27-beta.69
    mapWorld.setSettings(wanted);
    mapWorld.poll();
    const OwnGround* g = mapWorld.ownGround();
    OwnState& o = ownState;
    if (g && !ownSet(*g)) g = nullptr;
    o.wallsOnly = g && g->wallsOnly;
    o.nearOnly = g && g->nearOnly;  // 3.0.24-beta.62
    if (!g) {
        if (o.serial) dropOwnGround();
        return false;
    }
    if (o.serial != g->serial) {
        LARGE_INTEGER from;
        QueryPerformanceCounter(&from);
        takeOwnGround(*g);
        o.going.taking = msSince(from);
        o.takenIn = mapPictures;
        // 3.0.28-beta.47: its pieces from the next picture on, with the map in it (putup::apart)
        if (mapPictures > 1) {
            takePutTime();
            return false;
        }
    }
    if (o.refused) return false;  // 3.0.18-beta.204
    takePutTime();
    return o.up || putUpWorld(*g);
}

void Renderer::Impl::takeOwnGround(const OwnGround& g) {
    const LoadNote noted(mapLoad, loadparts::Note::Taken);
    dropOwnGround();
    OwnState& o = ownState;
    o.serial = g.serial;
    o.wallsOnly = g.wallsOnly;
    o.nearOnly = g.nearOnly;
    o.shading.reset(g.width, g.height, g.zoom);
    // 3.0.27-beta.47: its corners in the light the game gives them, by the map's file - till the game draws them
    o.shading.setFile(g.cornersGame, g.cornersLand);
    o.topsTold = false;
    o.notesSeenAt = 0;  // 3.0.24-beta.77: all of its cells noted till its corners are seen
    for (OwnState::NotesOf& of : o.notesOf) of.done.forget();  // 3.0.27-beta.74: the new corners know none of them
    o.wallCheck.reset(g.width, g.height, g.zoom);  // 3.0.7-beta.3
    o.wallApartDraw.clear();
    o.wallsTold = false;
    o.colours[0].assign(g.mesh.vertices.size(), 0);  // 3.0.4-beta.12: the colours made as the chunks show
    o.colours[1].assign(g.distant.vertices.size(), 0);
    o.colours[2].assign(g.outskirts.vertices.size(), 0);  // 3.0.20-beta.30
    o.fresh[0].assign(g.mesh.chunks.size(), 0);
    o.fresh[1].assign(g.distant.chunks.size(), 0);
    o.fresh[2].assign(g.outskirts.chunks.size(), 0);
    o.chunksWide = (g.width + terrain::kChunk - 1) / terrain::kChunk;
    o.chunkAt.assign(size_t(o.chunksWide) * size_t((g.height + terrain::kChunk - 1) / terrain::kChunk), -1);
    for (size_t k = 0; k < g.mesh.chunks.size(); ++k) {
        const terrain::Chunk& c = g.mesh.chunks[k];
        o.chunkAt[size_t(c.cellY / terrain::kChunk) * size_t(o.chunksWide) + size_t(c.cellX / terrain::kChunk)] =
            int32_t(k);
    }
    // 3.0.27-beta.69: each made on the card as its turn comes to go up (some 450 of them at once held a picture)
    o.ids.assign(g.textures.size(), 0);
    o.modelIds.assign(g.modelTextures.size(), 0);
    o.waterIds.assign(g.waterPictures.size(), 0);
    o.going = OwnState::GoingUp{};
    o.going.from = GetTickCount64();
    o.learning.reset(g.models, g.modelMiddles, g.toLight, g.lightAmbient, g.lightDiffuse);
    o.modelsTurn = own_models::NotingTurn{};  // 3.0.4-beta.34: the map's own, from its first
}

// 3.0.27-beta.70 (F173): this picture's time for the pieces that go up onto the card, by how the one before it went -
// asked once a picture, at the same place of each
void Renderer::Impl::takePutTime() {
    LARGE_INTEGER now, frequency;
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&frequency);
    const double perMs = 1000.0 / double(std::max<LONGLONG>(frequency.QuadPart, 1));
    const LONGLONG work = cpuTicks - fenceTicks - putTicks;
    double last = 0.0, worked = 0.0;
    if (putMarkAt && work >= putMarkWork) {  // (the counters begin anew every 30 s)
        last = double(now.QuadPart - putMarkAt) * perMs;
        worked = double(work - putMarkWork) * perMs;
    }
    putMarkAt = now.QuadPart;
    putMarkWork = work;
    putMost = putup::mostMs(mapPictures, last, worked);
}

// 3.0.27-beta.70 (F173): while a map loads the renderer mostly waits for the game's next message - the new world goes
// up meanwhile. 3.0.27-beta.71 (F176): taken from its reader here too, the moment it is read
bool Renderer::Impl::idleWork() const {
    const OwnGround* g = mapWorld.ownGround();
    putup::Pause p;
    p.loading = !mapPictures && !mapName.empty() && !lost;
    p.wanted = g ? ownSet(*g) : ownAnySet();
    p.coming = g || mapWorld.reading();
    p.taken = g && g->serial == ownState.serial;
    p.up = ownState.refused || (ownState.up && !horizonLoads && !(g && sunWaits(*g)));
    return putup::uses(p);
}

int Renderer::Impl::idle() {
    // nothing could go up now: still read, the list full of the game's own, the looks' thread behind
    constexpr int kLater = 5;
    if (!idleWork()) return kLater;
    mapWorld.poll();
    const OwnGround* g = mapWorld.ownGround();
    if (!g || !ownSet(*g)) return kLater;
    const bool begun = open;  // the game's textures or half a picture in the list: into the room it has left
    std::string strip;
    if (g->serial == ownState.serial && ownState.up) {
        // its world up, then its horizon's strip: there with the map's first picture, not eased in after it
        const int before = horizonShow.rowsUp;
        horizonLoads = askHorizon(strip);
        if (horizonLoads && takeHorizon()) {  // (its thread has made it, or read it)
            if (!begin()) return kLater;
            horizonUploadRows();
            if (!begun) submit();
        }
        if (horizonLoads) showHorizon(strip);
        horizonLoads = horizonLoads && !horizonShown && !horizonFailed;
        if (horizonShow.rowsUp != before) return 0;
        // 3.0.27-beta.78 (F183): none of it to go up now - what the real shadows need of the map
        if (!sunWaits(*g) || !begin()) return kLater;
        const double was = sunGoing.of == g->serial ? sunGoing.bytes : 0.0;
        putMost = putup::kIdleMs;
        putUpSun(*g, true, begun ? 1 : 0);
        if (!begun) submit();
        return sunGoing.bytes != was ? 0 : kLater;
    }
    if (!begin()) return kLater;
    if (g->serial != ownState.serial) takeOwnGround(*g);
    workLater(putup::kIdleMs / 2.0);  // the looks' thread its work, what it made taken
    const uint64_t bytes = ownState.going.bytes;
    putMost = putup::kIdleMs;
    putUpWorld(*g, true, begun ? 1 : 0);
    if (!begun) submit();
    if (ownState.groundUp && !horizonLoads) horizonLoads = askHorizon(strip);  // (by the ring drawn: its cut)
    return ownState.up || ownState.going.bytes != bytes ? 0 : kLater;
}

// 3.0.27-beta.69 (F169): the new map's own world onto the card, as much of it a picture as core/put_up says: its
// ground's pictures and lightmaps, its ground's vertices where the card draws it (until now they went up while the
// processor drew it) - shown from then on -, its models' pictures, its water's. True: shown this picture
bool Renderer::Impl::putUpWorld(const OwnGround& g, bool pause, int inList) {
    OwnState& o = ownState;
    CpuTime putting(putTicks);
    enum class What { Ground, Lights, Vertices, Models, Water, Nothing };
    // the next level of `pictures` there is anything of, its bytes in the upload buffer; false: all up
    const auto due = [](const std::vector<OwnGround::Picture>& pictures, size_t& index, size_t& level,
                        uint64_t& bytes) {
        for (; index < pictures.size(); ++index, level = 0) {
            const OwnGround::Picture& p = pictures[index];
            const uint64_t w = uint64_t(std::max(p.width >> level, 1)), h = uint64_t(std::max(p.height >> level, 1));
            if (level >= p.levels.size() || p.levels[level].size() != w * h) continue;
            const uint64_t pitch = D3D12_TEXTURE_DATA_PITCH_ALIGNMENT;  // as device.cpp's stage() lays its rows
            bytes = (w * 4 + pitch - 1) / pitch * pitch * h + D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT;
            return true;
        }
        return false;
    };
    // that level put up, its texture made with the first one; false: no memory on the card for it - passed over
    const auto putLevel = [&](const std::vector<OwnGround::Picture>& pictures, std::vector<uint32_t>& ids,
                              size_t& index, size_t& level) {
        const OwnGround::Picture& p = pictures[index];
        if (level == 0) {
            LARGE_INTEGER from;
            QueryPerformanceCounter(&from);
            ids[index] = ownTexture(p.width, p.height, int(p.levels.size()), worldTexture(g, p));
            o.going.making += msSince(from);
        }
        if (!ids[index]) {
            ++index;
            return false;
        }
        const Rect whole{0, 0, std::max(p.width >> level, 1), std::max(p.height >> level, 1)};
        uploadOurs(ids[index], uint32_t(level), whole, p.levels[level].data(),
                   level == 0 ? PixelFormat::A1R5G5B5 : PixelFormat::Unknown);
        ++level;
        return true;
    };
    const auto refuse = [&](const char* what) {
        o.refused = true;  // 3.0.18-beta.204 (R-7XY449: the ground white): not there, it would be drawn white
        LOG_INFO("own ground: %s - %s not made on the card (its memory?) - the game's own ground on this map, not a "
                 "white one", g.map.c_str(), what);
        return false;
    };
    const uint64_t lights = g.atlas.argb.empty() ? 0 : uint64_t(std::max(g.atlas.height, 0));
    putup::Now now;
    now.first = mapPictures == 1;
    now.most = putMost;
    now.inList = inList;
    const uint64_t before = o.going.bytes;
    LARGE_INTEGER began;
    QueryPerformanceCounter(&began);
    while (!o.up) {
        uint64_t bytes = 0;
        What what = What::Nothing;
        now.ms = msSince(began);
        // 3.0.28-beta.47: the card's buffer of its ground made in a picture of its own (putup::apart)
        const bool buffer = o.texture >= g.textures.size() && uint64_t(o.atlasRow) >= lights && groundOnCard() &&
                            groundCardSerial != g.serial;
        if (buffer) {
            if (putup::apart(now)) break;
            beginGroundCard(g);
            o.going.buffer = msSince(began) - now.ms;
            now.ms = msSince(began);
            if (!now.first && now.ms >= now.most / 2.0) break;
        }
        if (due(g.textures, o.texture, o.level, bytes)) {
            what = What::Ground;
        } else if (uint64_t(o.atlasRow) < lights) {
            what = What::Lights;
            bytes = uint64_t(kAtlasStrip) * uint64_t(g.atlas.width) * 4;
        } else if (groundOnCard() && beginGroundCard(g) && groundCardUp < groundLayout.all) {
            what = What::Vertices;
            bytes = uint64_t(kGroundPiece) * own_ground::card::kVertexWords * 4 + uint64_t(kGroundPiece) * 4;
        } else if (due(g.modelTextures, o.modelTexture, o.modelLevel, bytes)) {
            what = What::Models;
        } else if (due(g.waterPictures, o.waterPicture, o.waterPictureLevel, bytes)) {
            what = What::Water;
        }
        if (!o.groundUp && what > What::Vertices) {
            o.groundUp = true;  // 3.0.4-beta.27: before the models' and the water's pictures
            unsigned made = 0, own = 0;
            for (uint32_t id : o.ids) made += id != 0;
            for (const OwnGround::Picture& pic : g.textures) own += pic.of < 0 ? 1 : 0;  // .27-beta.46: not the land's
            LOG_INFO("own ground: %s's pictures up - %u of %u textures, lightmaps %dx%d; %s", g.map.c_str(), made,
                     own, g.atlas.width, g.atlas.height,
                     g.wallsOnly ? "its room walls drawn in the 3D view, the ground the game's"
                                 : "the game's ground left out from now");
        }
        if (what == What::Nothing) {
            o.up = true;
            break;
        }
        now.room = slots[slot].size - std::min(slots[slot].used, slots[slot].size);
        const size_t level = what == What::Ground   ? o.level  // a picture's looks are its whole's
                             : what == What::Models ? o.modelLevel
                             : what == What::Water  ? o.waterPictureLevel
                                                    : 1;
        now.behind = level == 0 && !laterLooks.takesOurs(size_t(bytes));
        const putup::Go go = putup::next(now, bytes);
        if (go == putup::Go::Stop) break;
        if (go == putup::Go::AnotherList) {
            submit();
            if (!begin()) return false;
            ++o.going.lists;
            now.inList = 0;
            continue;
        }
        switch (what) {
            case What::Ground:
                if (!putLevel(g.textures, o.ids, o.texture, o.level)) return refuse("a picture of its ground");
                break;
            case What::Lights: {
                if (!o.atlas) o.atlas = ownTexture(g.atlas.width, g.atlas.height, 1);
                if (!o.atlas) return refuse("its lightmaps");
                const int rows = std::min(kAtlasStrip, g.atlas.height - o.atlasRow);
                uploadOurs(o.atlas, 0, Rect{0, o.atlasRow, g.atlas.width, o.atlasRow + rows},
                           g.atlas.argb.data() + size_t(o.atlasRow) * size_t(g.atlas.width));
                o.atlasRow += rows;
                break;
            }
            case What::Vertices:
                if (!putGroundPiece(g)) return false;
                break;
            case What::Models: putLevel(g.modelTextures, o.modelIds, o.modelTexture, o.modelLevel); break;
            case What::Water: putLevel(g.waterPictures, o.waterIds, o.waterPicture, o.waterPictureLevel); break;
            case What::Nothing: break;
        }
        ++now.inList;
        o.going.bytes += bytes;
        now.ms = msSince(began);
    }
    putMost = std::max(putMost - now.ms, 0.0);  // what is left of it the sun's light's (sunShadowsReady)
    o.going.ms += now.ms;
    if (pause) {
        ++o.going.pauses;
        o.going.pausesMs += now.ms;
        o.going.pausesBytes += o.going.bytes - before;
    } else {
        ++o.going.pictures;
        o.going.most = std::max(o.going.most, now.ms);
    }
    if (o.up) {
        LOG_INFO("own ground: %s's models' and water's pictures up", g.map.c_str());
        LOG_INFO("own ground: %s's world on the card %llu ms after it was read - %.0f MB in %d picture(s) (%d lists "
                 "more), %.1f ms of the renderer's, %.1f of them making its textures (%zu heaps), %.1f at most a "
                 "picture; %.0f MB of it while the map loaded, in %d pause(s), %.1f ms; taken from its reader in "
                 "%.1f ms, the ground's buffer made in %.1f",
                 g.map.c_str(), static_cast<unsigned long long>(GetTickCount64() - o.going.from),
                 double(o.going.bytes) / 1048576.0, o.going.pictures, o.going.lists, o.going.ms, o.going.making,
                 ownHeaps.size(), o.going.most, double(o.going.pausesBytes) / 1048576.0, o.going.pauses,
                 o.going.pausesMs, o.going.taking, o.going.buffer);
        mapWorld.ownPicturesUp();  // the renderer has them all: their memory back
    }
    return o.groundUp;
}

// A ground draw of the game's in place of which the own ground is drawn: its state, and the colours and fog it gives
// its corners (its walls' left to the cells: their corners lie under other colours)
void Renderer::Impl::noteOwnGround(const FrameRecord& rec, const DrawCmd& d) {
    OwnState& o = ownState;
    if (!o.likeTaken) {
        o.like = rec.states()[d.state];
        o.likeKnown = o.likeTaken = true;
    }
    // 3.0.20-beta.38 (the owner's «6,7,8,9», 9 - the frame's work on more threads): noted now, worked out with the
    // frame's others at once on its threads (flushOwnNotes: when the own ground is drawn, at the frame's end)
    if (o.notesRec && o.notesRec != &rec) flushOwnNotes(nullptr);
    o.notesRec = &rec;
    o.notes.push_back(&d);
}

namespace {

// A ground cell's face (its `count` vertices from `v`): its corners in the file's places and the colours it gives them
// (the cell's first corner - its least x and z - its own, the others fill only), its vertices' fog; a wall (upright)
// apart, for the renderer's thread (its check logs). On any of the frame's threads (3.0.20-beta.38)
// 3.0.24-beta.77: `colours` - its corners' colours noted this picture (else its fog alone, its walls while checked);
// another cell's note of a corner taken already left out (Shading::taken: it changes nothing). 3.0.24-beta.78
// (R-8CFYCW): a cell of the makers' filler (g's fillerCells) - the game draws it black - teaches the land nothing
void ownCellOf(const own_ground::Tl2* v, uint32_t count, const DrawCmd& d, const camera::Projection& p, const float* m,
               const map::Axes& axes, bool walls, bool colours, const own_ground::Shading& shading,
               const OwnGround* g, Renderer::Impl::OwnNotePart& out) {
    if (!walls && !colours) {
        for (uint32_t i = 0; i < count; ++i) {
            if (v[i].rhw <= 0.0f) return;
            out.fog.add(1.0f / v[i].rhw, v[i].specular);
        }
        return;
    }
    float lo[2] = {1e30f, 1e30f}, hi[2] = {-1e30f, -1e30f};
    float at[8][2];
    const uint32_t n = std::min(count, 8u);
    for (uint32_t i = 0; i < count; ++i) {
        if (v[i].rhw <= 0.0f) return;
        const float vz = 1.0f / v[i].rhw, vx = (v[i].x - p.cx) * vz / p.f0, vy = (v[i].y - p.cy) * vz / p.f1;
        const float x = (vx * m[0] + vy * m[3] + vz * m[6] + m[9]) * float(axes.x);
        const float z = (vx * m[2] + vy * m[5] + vz * m[8] + m[11]) * float(axes.z);
        if (i < n) at[i][0] = x, at[i][1] = z;
        lo[0] = std::min(lo[0], x), hi[0] = std::max(hi[0], x);
        lo[1] = std::min(lo[1], z), hi[1] = std::max(hi[1], z);
        out.fog.add(vz, v[i].specular);
    }
    if (hi[0] - lo[0] < 1.0f || hi[1] - lo[1] < 1.0f) {  // a wall: upright
        if (!walls) return;
        Renderer::Impl::OwnNotePart::Wall w;
        w.d = &d;
        std::copy(lo, lo + 2, w.lo);
        std::copy(hi, hi + 2, w.hi);
        w.count = count;
        w.cornersCount = int(std::min(count, 4u));
        for (int i = 0; i < w.cornersCount; ++i) w.corners[i] = v[i].diffuse;
        out.walls.push_back(w);
        return;
    }
    if (!colours) return;
    const bool fillers = g && own_ground::fillerAt(g->fillerCells, g->width, g->height, g->zoom,
                                                   (lo[0] + hi[0]) * 0.5f, (lo[1] + hi[1]) * 0.5f);
    for (uint32_t i = 0; i < n; ++i) {
        const bool first = at[i][0] - lo[0] < 0.5f && at[i][1] - lo[1] < 0.5f;
        if (!first && shading.taken(at[i][0], at[i][1])) continue;
        // 3.0.27-beta.23 (cmd_fild08: a soft black line along its east band): a corner the filler's cell is the first
        // corner of - the game's colour there the filler's own (its black) in the land's cell beside it too
        // 3.0.27-beta.45 (prt_maze01: the rooms' soft dark edges gone): kept apart (Shading::noteFiller) - ours where
        // no land is drawn past the edges; a filler's cell's corner a land's cell owns is that one's to teach
        using own_ground::Colours;
        const Colours whose = g ? own_ground::coloursOf(g->fillerCells, g->width, g->height, g->zoom, fillers,
                                                        at[i][0], at[i][1])
                                : Colours::Land;
        if (whose == Colours::None) continue;
        out.corners.push_back(Renderer::Impl::OwnNotePart::Corner{at[i][0], at[i][1], v[i].diffuse, first,
                                                                  whose == Colours::Filler});
    }
}

}  // namespace

// 3.0.27-beta.74 (F179: 1.3 ms of the renderer's thread a picture in the game's ground faces, the character standing
// still): this record's as a number (core/bytes_mark, on the frame's threads) with the place they are seen from - the
// last record's number again: the same faces at the same places, and what was found in them holds. 0: the camera moved
// since the last record (not looked at then: nothing of the last one's fits)
uint64_t Renderer::Impl::groundMarkOf(const FrameRecord& rec) {
    if (groundOf == &rec) return groundMark;
    groundOf = &rec;
    const OwnGround* g = mapWorld.ownGround();
    const camera::Projection p = camera::projectionFor(gameWidth, gameHeight);
    const map::Axes axes = mapWorld.axes().known() ? mapWorld.axes() : map::Axes{1, 1, 1};
    const float seen[] = {p.f0, p.f1, p.cx, p.cy, float(axes.x), float(axes.y), float(axes.z)};
    const uint64_t from = bytesMark(seen, sizeof seen, bytesMark(viewToWorld, sizeof viewToWorld, g ? g->serial : 0));
    const bool stands = from == groundFrom;
    groundFrom = from;
    groundMark = 0;
    if (!stands) return 0;
    const std::vector<uint8_t>& vb = rec.vertexBytes();
    constexpr size_t kPiece = 65536;
    uint64_t mark = from;
    groundPieces.clear();
    for (const DrawCmd& d : rec.draws()) {
        if (d.fvf != d3d7::FVF_TL2) continue;
        const DrawSetup& s = rec.states()[d.state];
        const size_t bytes = size_t(d.vertexCount) * sizeof(own_ground::Tl2);
        if (s.ui || !s.zWrite || d.vertexOffset + bytes > vb.size()) continue;
        const uint32_t shape[3] = {uint32_t(d.vertexOffset), d.vertexCount, d.indexCount};
        mark = bytesMark(shape, sizeof shape, mark);
        for (size_t at = 0; at < bytes; at += kPiece)
            groundPieces.push_back(GroundPiece{d.vertexOffset + at, std::min(kPiece, bytes - at), 0});
    }
    parallelChunks(groundPieces.size(), [&](size_t k) {
        GroundPiece& piece = groundPieces[k];
        piece.mark = bytesMark(vb.data() + piece.at, piece.bytes);
    });
    for (const GroundPiece& piece : groundPieces) mark = bytesMark(&piece.mark, sizeof piece.mark, mark);
    groundMark = mark ? mark : 1;
    return groundMark;
}

// 3.0.20-beta.38: the frame's ground draws noted so far - their cells worked out in parts on the frame's threads, then
// in their order into the shading (the corners' colours, the fog) and the walls' check, as one by one before.
// outer: the part whose span it is in (its time taken out of it)
void Renderer::Impl::flushOwnNotes(LONGLONG* outer) {
    OwnState& o = ownState;
    if (o.notes.empty() || !o.notesRec) {
        o.notes.clear();
        return;
    }
    LONGLONG none = 0;
    CpuTimeWithin t(cpuPartTicks[kCpuOwnGroundNotes], outer ? *outer : none);
    const FrameRecord& rec = *o.notesRec;
    const camera::Projection p = camera::projectionFor(gameWidth, gameHeight);
    const map::Axes axes = mapWorld.axes().known() ? mapWorld.axes() : map::Axes{1, 1, 1};
    const OwnGround* g = o.wallsTold ? nullptr : mapWorld.ownGround();
    const bool walls = g && g->serial == o.serial;
    const std::vector<uint8_t>& vb = rec.vertexBytes();
    const size_t n = o.notes.size(), chunks = std::min<size_t>(n, 64);
    if (o.noteParts.size() < chunks) o.noteParts.resize(chunks);
    // 3.0.27-beta.74: the same faces noted four times over, each quarter of them once: their fog alone, as it was (the
    // picture's first notes and those after the own ground was drawn apart)
    OwnState::NotesOf& of = o.notesOf[std::min(o.notesFlushes++, 1u)];
    if (of.done.after(4, groundMarkOf(rec), n)) {
        for (const own_ground::FogSums& sums : of.fog) o.shading.fogOf(sums);
        o.notes.clear();
        ++o.notesKept;
        return;
    }
    if (!o.notesTurnMoved) {  // 3.0.24-beta.77: the picture's first notes - the next quarter's turn, or all of them
        o.notesTurnMoved = true;
        ++o.notesTurn;
        const uint32_t seen = o.shading.seen();
        o.notesAllNow = seen < kNotesAllBelow || seen - std::min(seen, o.notesSeenAt) > kNotesNewMost;
        o.notesSeenAt = seen;
    }
    const uint32_t turn = o.notesTurn & 3u;
    const bool all = o.notesAllNow;
    const own_ground::Shading& shading = o.shading;
    const OwnGround* ground = mapWorld.ownGround();  // 3.0.24-beta.78: its filler's cells
    if (ground && ground->serial != o.serial) ground = nullptr;
    parallelChunks(chunks, [&](size_t k) {
        OwnNotePart& part = o.noteParts[k];
        part.corners.clear();
        part.walls.clear();
        part.fog = own_ground::FogSums{};
        for (size_t i = n * k / chunks; i < n * (k + 1) / chunks; ++i) {
            const DrawCmd& d = *o.notes[i];
            if (d.vertexOffset + size_t(d.vertexCount) * sizeof(own_ground::Tl2) > vb.size()) continue;
            const own_ground::Tl2* cells = reinterpret_cast<const own_ground::Tl2*>(vb.data() + d.vertexOffset);
            // 3.0.19-beta.50 (core/quad_batch): the driver's gathered cells - a cell each 4 vertices
            if (quadbatch::isBatch(d.vertexCount, d.indexCount)) {
                for (uint32_t q = 0; q + 4 <= d.vertexCount; q += 4)
                    ownCellOf(cells + q, 4, d, p, viewToWorld, axes, walls, all || ((i + q / 4) & 3u) == turn,
                              shading, ground, part);
            } else {
                ownCellOf(cells, d.vertexCount, d, p, viewToWorld, axes, walls, all || (i & 3u) == turn, shading,
                          ground, part);
            }
        }
    });
    of.fog.clear();
    for (size_t k = 0; k < chunks; ++k) {
        const OwnNotePart& part = o.noteParts[k];
        o.shading.fogOf(part.fog);
        of.fog.push_back(part.fog);
        for (const OwnNotePart::Wall& w : part.walls) noteOwnWall(rec, w);
        for (const OwnNotePart::Corner& c : part.corners)
            c.filler ? o.shading.noteFiller(c.x, c.z, c.diffuse, c.first)
                     : o.shading.note(c.x, c.z, c.diffuse, c.first);
    }
    o.notes.clear();
}

// 3.0.24-beta.86 (R-B5URTU's left: payon's own border a mossy ridge over its river - the game's filler drawn at -30
// over the water, the ring's lid over it): in the 3D view with the ring alone the game's ground faces over our edge
// band (OwnGround::bandCells - the cells the ring draws healed at the ground's own height) flattened in the record's
// upload, found once a picture on the frame's threads (each face's corners into the map's places, as ownCellOf).
// 3.0.25-beta.31 (hugel's rim on .30: a dark line left in the water along the edge - the water's mirror took the
// game's faces the picture leaves out, the filler's black 4.2 over the sea turned over it): found (findBand) with
// «Своя земля» too, the water's mirror leaving them out as well (flushCasters)
void Renderer::Impl::findBand(const FrameRecord& rec) {
    if (bandMade) return;
    bandMade = true;
    const uint64_t lastOf = bandOf;
    bandOf = 0;
    const OwnGround* g = mapWorld.ownGround();
    if (!g || g->bandCells.empty() || !viewToWorldValid || !nearRingDrawn()) {  // .27-beta.16: its view's
        bandFaces.clear();
        return;
    }
    CpuTime t(cpuPartTicks[kCpuOwnGroundNotes]);
    bandOf = groundMarkOf(rec);  // 3.0.27-beta.74: the last ones found in the same faces hold
    if (bandOf && bandOf == lastOf) return;
    bandFaces.clear();
    const camera::Projection p = camera::projectionFor(gameWidth, gameHeight);
    const map::Axes axes = mapWorld.axes().known() ? mapWorld.axes() : map::Axes{1, 1, 1};
    const std::vector<DrawCmd>& draws = rec.draws();
    const std::vector<uint8_t>& vb = rec.vertexBytes();
    const size_t n = draws.size(), chunks = std::min<size_t>(n, 64);
    if (bandParts.size() < chunks) bandParts.resize(chunks);
    if (bandMissParts.size() < chunks) bandMissParts.resize(chunks);
    const float* m = viewToWorld;
    // 3.0.24-beta.101 (hugel: a dark line along its sea's edge stays - the game's walls up to the filler's 0 not
    // caught?): what the pass saw, for its log line - draws passed over by their shape, upright faces caught
    std::atomic<uint32_t> otherShapes{0}, uprightSeen{0}, uprightCaught{0}, nearMissed{0};
    parallelChunks(chunks, [&](size_t k) {
        std::vector<uint32_t>& out = bandParts[k];
        out.clear();
        std::vector<std::array<float, 7>>& missed = bandMissParts[k];
        missed.clear();
        for (size_t i = n * k / chunks; i < n * (k + 1) / chunks; ++i) {
            const DrawCmd& d = draws[i];
            if (d.fvf != d3d7::FVF_TL2) continue;
            const DrawSetup& s = rec.states()[d.state];
            if (s.ui || !s.zWrite) continue;
            if (d.vertexCount != 4 && !quadbatch::isBatch(d.vertexCount, d.indexCount)) {
                ++otherShapes;
                continue;
            }
            if (d.vertexOffset + size_t(d.vertexCount) * sizeof(own_ground::Tl2) > vb.size()) continue;
            const own_ground::Tl2* v = reinterpret_cast<const own_ground::Tl2*>(vb.data() + d.vertexOffset);
            for (uint32_t q = 0; q + 4 <= d.vertexCount; q += 4) {
                float lo[2] = {1e30f, 1e30f}, hi[2] = {-1e30f, -1e30f}, ylo = 1e30f, yhi = -1e30f;
                bool seen = true;
                for (uint32_t c = 0; c < 4 && seen; ++c) {
                    const own_ground::Tl2& at = v[q + c];
                    if (!(at.rhw > 0.0f)) {
                        seen = false;
                        break;
                    }
                    const float vz = 1.0f / at.rhw, vx = (at.x - p.cx) * vz / p.f0, vy = (at.y - p.cy) * vz / p.f1;
                    const float x = (vx * m[0] + vy * m[3] + vz * m[6] + m[9]) * float(axes.x);
                    const float z = (vx * m[2] + vy * m[5] + vz * m[8] + m[11]) * float(axes.z);
                    lo[0] = std::min(lo[0], x), hi[0] = std::max(hi[0], x);
                    lo[1] = std::min(lo[1], z), hi[1] = std::max(hi[1], z);
                    const float y = (vx * m[1] + vy * m[4] + vz * m[7] + m[10]) * float(axes.y);
                    ylo = std::min(ylo, y), yhi = std::max(yhi, y);
                }
                if (!seen) continue;
                const auto miss = [&](bool up) {
                    if (missed.size() < 2)
                        missed.push_back({lo[0], hi[0], lo[1], hi[1], ylo, yhi, up ? 1.0f : 0.0f});
                };
                const bool upright = hi[0] - lo[0] < 1.0f || hi[1] - lo[1] < 1.0f;
                uprightSeen += upright ? 1u : 0u;
                if (own_ground::bandFace(g->bandCells, g->width, g->height, g->zoom, lo, hi)) {
                    out.push_back(uint32_t(d.vertexOffset + size_t(q) * sizeof(own_ground::Tl2)));
                    uprightCaught += upright ? 1u : 0u;
                } else if (!upright) {  // a face a cell wide or more both ways near the band: a wall seen askew?
                    const float west = lo[0] - g->zoom, east = hi[0] + g->zoom;
                    if (own_ground::fillerAt(g->bandCells, g->width, g->height, g->zoom, west, lo[1]) ||
                        own_ground::fillerAt(g->bandCells, g->width, g->height, g->zoom, east, hi[1])) {
                        ++nearMissed;
                        miss(false);
                    }
                } else {  // 3.0.25-beta.30: an upright one by the band (a cell off it) not caught
                    const float cx = (lo[0] + hi[0]) * 0.5f, cz = (lo[1] + hi[1]) * 0.5f, z = g->zoom;
                    if (own_ground::fillerAt(g->bandCells, g->width, g->height, z, cx - z, cz) ||
                        own_ground::fillerAt(g->bandCells, g->width, g->height, z, cx + z, cz) ||
                        own_ground::fillerAt(g->bandCells, g->width, g->height, z, cx, cz - z) ||
                        own_ground::fillerAt(g->bandCells, g->width, g->height, z, cx, cz + z))
                        miss(true);
                }
            }
        }
    });
    for (size_t k = 0; k < chunks; ++k) bandFaces.insert(bandFaces.end(), bandParts[k].begin(), bandParts[k].end());
    std::sort(bandFaces.begin(), bandFaces.end());  // .25-beta.31: as the mirror's look (cornersLeftOut) wants
    if (!bandFaces.empty() && bandLogged != mapName) {
        bandLogged = mapName;
        LOG_INFO("near ring: %s - %zu of the game's ground faces over our edge band left out of this picture "
                 "(the makers' filler and black edge: the ring draws it healed at the ground's own height); "
                 "upright faces %u seen, %u of them caught; %u faces by the band not caught; %u draws of the "
                 "game's of another shape passed over",
                 mapName.c_str(), bandFaces.size(), unsigned(uprightSeen), unsigned(uprightCaught),
                 unsigned(nearMissed), unsigned(otherShapes));
    }
    // 3.0.25-beta.30 (hugel's rim with the ring alone): the faces by the band not caught, told once a minute
    std::string samples;
    size_t missedNow = 0;
    for (size_t k = 0; k < chunks; ++k)
        for (const std::array<float, 7>& f : bandMissParts[k]) {
            ++missedNow;
            if (missedNow > 4) continue;
            char one[160];
            std::snprintf(one, sizeof one, "%s%s x %.1f..%.1f z %.1f..%.1f y %.1f..%.1f",
                          samples.empty() ? "" : "; ", f[6] > 0.5f ? "upright" : "flat", f[0], f[1], f[2], f[3],
                          f[4], f[5]);
            samples += one;
        }
    const ULONGLONG nowMs = GetTickCount64();
    if (missedNow && (bandMissTold == 0 || nowMs - bandMissTold >= 60000)) {
        bandMissTold = nowMs;
        LOG_INFO("near ring: %s - by our edge band now: %zu faces of the game's caught, %u upright seen (%u "
                 "caught), %u flat ones beside it not caught; not caught, e.g.: %s (the band: %d x %d cells of "
                 "%.0f, the middle at 0)",
                 mapName.c_str(), bandFaces.size(), unsigned(uprightSeen), unsigned(uprightCaught),
                 unsigned(nearMissed), samples.c_str(), g->width, g->height, double(g->zoom));
    }
}

void Renderer::Impl::dropBand(const FrameRecord& rec) {
    if (!vertexCpu) return;
    // .25-beta.31: over our own ground the game's is not drawn - its faces found for the mirror alone (flushCasters);
    // .25-beta.32: at the record's start (execute) by the last picture's
    if (ownState.decided ? ownState.frame && !ownState.wallsOnly && !ownState.nearOnly : ownShownLast) return;
    findBand(rec);
    for (const uint32_t at : bandFaces) {  // its four corners one point: nothing drawn
        if (size_t(at) + 4 * sizeof(own_ground::Tl2) > vertexCpuBytes) continue;
        own_ground::Tl2* v = reinterpret_cast<own_ground::Tl2*>(vertexCpu + at);
        for (int c = 1; c < 4; ++c) v[c].x = v[0].x, v[c].y = v[0].y;
    }
}

// 3.0.20-beta.80 (the owner: «засветление стен» - «иногда случается, иногда нет»): the factors the game draws its
// ground with (camera::groundFactors) moved - the night coming, a dungeon's own: the walls made again in them, a few
// chunks a picture as in a moved light; 3.0.27-beta.47: and all else worked out from the maps' files - the corners the
// game has not drawn (Shading::setFactors), the neighbours' ground, the land; all at once where they jumped
void Renderer::Impl::ownFactors() {
    OwnState& o = ownState;
    float now[3];
    camera::groundFactors(now);
    float most = 0.0f;
    for (int k = 0; k < 3; ++k) most = std::max(most, std::fabs(now[k] - o.factors[k]));
    o.factorsMoved = most > 0.004f;
    if (!o.factorsMoved) return;
    std::copy(now, now + 3, o.factors);
    o.shading.setFactors(now);
    for (std::vector<uint8_t>& f : o.fresh)
        for (uint8_t& c : f) c = c && most < kFactorsJump ? uint8_t(2) : uint8_t(0);
}

// 3.0.27-beta.47: the light worked out from the maps' files (core/ground_colours) proven on the players' maps - the
// corners the game has drawn against ours, in the log once kTopsChecked of the map's are seen
void Renderer::Impl::tellOwnTops() {
    OwnState& o = ownState;
    const OwnGround* g = o.topsTold ? nullptr : mapWorld.ownGround();
    if (!g || g->serial != o.serial || o.shading.fileSeen() < kTopsChecked) return;
    o.topsTold = true;
    const std::string& apart = o.shading.fileApart();
    LOG_INFO("own ground: %s's tops - %u corners of the game's seen, %u lit as the file's (a channel %d apart at "
             "most)%s%s",
             g->map.c_str(), o.shading.fileSeen(), o.shading.fileAlike(), own_ground::Shading::kAlike,
             apart.empty() ? "" : "; first apart: ", apart.c_str());
}

// 3.0.7-beta.3 (R-YXZM7Y «посмотри насчет освещения стен»): a wall of the game's ground - its colour against the light
// the own ground gives it (terrain::wallLight); in the log once kWallsChecked walls of the map's are seen
void Renderer::Impl::noteOwnWall(const FrameRecord& rec, const OwnNotePart::Wall& w) {
    OwnState& o = ownState;
    const OwnGround* g = o.wallsTold ? nullptr : mapWorld.ownGround();
    if (!g || g->serial != o.serial) return;
    // 3.0.18-beta.5 (the owner: «засветление стен»): all its corners, and the first apart's stages
    const bool apartBefore = !o.wallCheck.firstApart().empty();
    // 3.0.20-beta.80: ours in the factors the game drew its walls with (camera::groundFactors)
    float factors[3];
    camera::groundFactors(factors);
    o.wallCheck.note(w.lo, w.hi, w.corners[0], g->wallLight, w.corners, w.cornersCount, factors);
    if (!apartBefore && !o.wallCheck.firstApart().empty()) {
        const DrawSetup& s = rec.states()[w.d->state];
        char text[160];
        std::snprintf(text, sizeof text, "; its draw: stage 0 op %u (%u, %u), stage 1 op %u (%u, %u), "
                      "%u vertices, blend %d %d/%d", s.stage[0].colorOp, s.stage[0].colorArg1,
                      s.stage[0].colorArg2, s.stage[1].colorOp, s.stage[1].colorArg1, s.stage[1].colorArg2,
                      w.count, int(s.blend), int(s.srcBlend), int(s.dstBlend));
        o.wallApartDraw = text;
    }
    if (o.wallCheck.seen() >= kWallsChecked) {
        o.wallsTold = true;
        const std::string& apart = o.wallCheck.firstApart();
        LOG_INFO("own ground: %s's walls - %u of the game's seen, %u lit as ours (a channel 2 apart at "
                 "most)%s%s%s",
                 g->map.c_str(), o.wallCheck.seen(), o.wallCheck.alike(),
                 apart.empty() ? "" : "; first apart: ", apart.c_str(), o.wallApartDraw.c_str());
    }
}

// The own ground once a picture, at the world's first blended draw (or the interface) after the game's ground: the
// chunks in view (core/own_ground.hpp boxInView) - smooth near, the game's cells far off - projected as the game
// projects, in its colours and fog, a draw a texture (the chunks' together: a draw each was up to 938) with the
// state of the game's ground. 3.0.4-beta.12: with the ground seams (effects.ground_seams) the soft way from one
// texture to the next over it -
// the cells' own bands, then the neighbours' strips (core/terrain.hpp), blended by the noise as the game's ground's
// seams are (seamPass: shade() bit 31), a little towards the camera. A record of their own, as the seams' strips: the
// game's geometry goes up again with its next draw.
namespace {

// 3.0.19-beta.46: Windows' own pool runs `body` for 0 .. count-1, this thread taking its share too; a few helpers -
// a quarter of the processor's threads, three at most - the renderer's other work and the game's own thread left room
struct ChunkRun {
    PTP_WORK work = nullptr;
    const std::function<void(size_t)>* body = nullptr;
    size_t count = 0;
    volatile LONG next = 0;
    int helpers = -1;
};

void runChunks(ChunkRun& r) {
    for (;;) {
        const LONG n = InterlockedIncrement(&r.next) - 1;
        if (n < 0 || size_t(n) >= r.count) return;
        (*r.body)(size_t(n));
    }
}

VOID CALLBACK chunkWork(PTP_CALLBACK_INSTANCE, PVOID context, PTP_WORK) { runChunks(*static_cast<ChunkRun*>(context)); }

}  // namespace

void parallelChunks(size_t count, const std::function<void(size_t)>& body) {
    static ChunkRun r;  // the renderer's thread alone asks
    if (r.helpers < 0) {
        SYSTEM_INFO si{};
        GetSystemInfo(&si);
        r.helpers = std::clamp(int(si.dwNumberOfProcessors) / 4, 0, 3);
        r.work = r.helpers > 0 ? CreateThreadpoolWork(&chunkWork, &r, nullptr) : nullptr;
        LOG_INFO("own ground: its chunks made on %d thread(s) a picture (%lu of the processor's)",
                 r.work ? r.helpers + 1 : 1, static_cast<unsigned long>(si.dwNumberOfProcessors));
    }
    r.body = &body;
    r.count = count;
    r.next = 0;
    const bool helped = r.work && count >= 16;  // a few chunks: this thread alone
    if (helped)
        for (int h = 0; h < r.helpers; ++h) SubmitThreadpoolWork(r.work);
    runChunks(r);
    if (helped) WaitForThreadpoolWorkCallbacks(r.work, FALSE);
}

// a chunk's colours, the game's round its corners (3.0.20-beta.23: apart - the card's way sends them as they are)
void Renderer::Impl::ownColours(const OwnMaking& m, const OwnState::ChunkJob& job) {
    OwnState& o = ownState;
    const OwnGround* g = m.g;
    const terrain::Mesh& mesh = meshOf(*g, job.which);
    const terrain::Chunk& ch = mesh.chunks[job.k];
    std::vector<uint32_t>& colours = o.colours[job.which];  // this chunk's vertices alone written
    const own_ground::Relief relief(o.lightSun, o.lightAmbient, o.lightStrength);
    for (uint32_t b = ch.firstBatch; b < ch.firstBatch + ch.batchCount; ++b) {
        const terrain::Batch& bt = mesh.batches[b];
        for (uint32_t v = bt.firstVertex; v < bt.firstVertex + bt.vertexCount; ++v) {
            const terrain::Vertex& tv = mesh.vertices[v];
            // 3.0.27-beta.47 (TestHD 22.12: bands of another light on the neighbours' slopes and along our edge): the
            // neighbours' ground and the land past the edges - the game's own light on them worked out as the map was
            // read (core/ring_colour, core/outskirts; before: the edge's colour times their slope's against the flat's,
            // the light laid twice), in the factors of the moment; a soft picture's alpha its own. In the smooth hills'
            // light as ours beside them, by the normals in their vertices
            if (job.which == 2 && !g->pitWalls) {
                const uint32_t game = own_ground::byFactors(tv.color, o.factors);
                const bool hill = o.lightOn && !terrain::isWall(tv);
                colours[v] = hill ? own_ground::lighted(game, relief.at(tv.normal)) : game;
                continue;
            }
            if (job.which == 2) {  // 3.0.22-beta.22: a pit's wall - its floor's corner's times its own light
                const uint32_t floor = o.shading.landColour(tv.blend & 0xFFFFFFu);
                uint32_t c = floor & 0xFF000000u;
                for (int part = 0; part < 3; ++part) {
                    const float slope = float((tv.color >> (part * 8)) & 0xFFu) / 127.5f;
                    const float channel = float((floor >> (part * 8)) & 0xFF) * slope;
                    c |= uint32_t(std::clamp(int(channel + 0.5f), 0, 255)) << (part * 8);
                }
                colours[v] = c;
                continue;
            }
            // 3.0.7-beta.3 (R-YXZM7Y): a wall in the game's light on it (terrain::wallLight), not the ground's
            // beside it; 3.0.20-beta.80 (the owner: «засветление стен»): and in the factors the game draws its ground
            // with this moment (camera::groundFactors - the night, a dungeon's darkness), as its tops are in the
            // game's own corners' colours
            const bool wall = terrain::isWall(tv);
            uint32_t c =
                wall ? own_ground::byFactors(tv.color, o.factors) : o.shading.diffuseAt(tv.pos[0], tv.pos[2]);
            if (o.lightOn && !wall) {  // 3.0.4-beta.26: the smooth hills' light; 3.0.4-beta.30 the corners' between
                const float light =
                    own_ground::lightAt(o.cornerLight, g->width, g->height, g->zoom, tv.pos[0], tv.pos[2]);
                c = own_ground::lighted(c, light);
            }
            // a neighbour's strip: its alpha how much the place is the neighbour's
            colours[v] = bt.layer == terrain::kNeighbour ? (c & 0xFFFFFFu) | (tv.color & 0xFF000000u) : c;
        }
    }
}

void Renderer::Impl::ownChunk(const OwnMaking& m, const OwnState::ChunkJob& job, OwnState::ChunkOut& out) {
    OwnState& o = ownState;
    const OwnGround* g = m.g;
    const camera::Projection& p = m.p;
    const terrain::Mesh& mesh = meshOf(*g, job.which);
    const terrain::Chunk& ch = mesh.chunks[job.k];
    const std::vector<uint32_t>& colours = o.colours[job.which];
    out.used = 0;
    if (job.recolour) ownColours(m, job);
    thread_local std::vector<uint8_t> behind;
    for (uint32_t b = ch.firstBatch; b < ch.firstBatch + ch.batchCount; ++b) {
        const terrain::Batch& bt = mesh.batches[b];
        if ((bt.layer == terrain::kOwnBand || bt.layer == terrain::kNeighbour) && !m.blends) continue;
        if (m.leftOut && job.which != 2 && bt.texture >= 0 && size_t(bt.texture) < m.leftOut->size() &&
            (*m.leftOut)[size_t(bt.texture)])
            continue;  // 3.0.20-beta.48: the makers' filler - the land's own there
        if (out.used == out.pieces.size()) out.pieces.emplace_back();
        OwnState::Piece& pd = out.pieces[out.used++];
        pd.layer = bt.layer;
        pd.tex = bt.texture >= 0 && size_t(bt.texture) < m.textures ? size_t(bt.texture) : m.textures;
        pd.vertexCount = bt.vertexCount;
        pd.indexCount = bt.indexCount;
        pd.verts.assign(bt.vertexCount, own_ground::Tl2{});
        pd.idx.clear();
        const size_t base = 0;  // its own, from 0: pending's place added as it goes in
        behind.assign(bt.vertexCount, 0);
        // the strips a little towards the camera: on the ground's own points, the bands near them (as the seams')
        const float lift = bt.layer < terrain::kLayers ? own_ground::card::kLift[bt.layer] : 0.0f;
        for (uint32_t i = 0; i < bt.vertexCount; ++i) {  // 3.0.20-beta.23: in core, as ground_vs puts them
            own_ground::Tl2& t = pd.verts[base + i];
            if (!own_ground::card::putVertex(m.putting, mesh.vertices[bt.firstVertex + i], job.which == 0, bt.layer,
                                             t)) {
                behind[i] = 1;
                continue;
            }
            t.diffuse = colours[bt.firstVertex + i];
        }
        for (uint32_t i = bt.firstIndex; i + 3 <= bt.firstIndex + bt.indexCount; i += 3) {
            const uint32_t a = mesh.indices[i], b2 = mesh.indices[i + 1], c = mesh.indices[i + 2];
            if (behind[a] || behind[b2] || behind[c]) continue;  // across the near plane: left out
            const uint32_t tri[3] = {a, b2, c};
            const float zd[3] = {1.0f / pd.verts[base + a].rhw, 1.0f / pd.verts[base + b2].rhw,
                                 1.0f / pd.verts[base + c].rhw};
            const bool nearer = zd[0] < m.from || zd[1] < m.from || zd[2] < m.from;
            if (!nearer || (zd[0] < m.from && zd[1] < m.from && zd[2] < m.from)) {
                for (uint32_t k = 0; k < 3; ++k) pd.idx.push_back(uint16_t(base + tri[k]));
                continue;
            }
            // 3.0.4-beta.23 (R-W7A5XC): across the squeeze - its near side and its far side, each one depth
            // (own_ground::nearDepth), the two points of the cut shared
            float sides[2][4][3];
            const int corners[2] = {own_ground::nearDepth(zd, m.from, sides[0]),
                                    own_ground::pastDepth(zd, m.from, sides[1])};
            float cutAt[2][3];
            uint16_t cutIndex[2] = {0, 0};
            int cuts = 0;
            const auto vertexOf = [&](const float* w) {
                for (int k = 0; k < 3; ++k)
                    if (w[k] == 1.0f) return uint16_t(base + tri[k]);
                for (int k = 0; k < cuts; ++k)
                    if (w[0] == cutAt[k][0] && w[1] == cutAt[k][1] && w[2] == cutAt[k][2]) return cutIndex[k];
                float at[3] = {0, 0, 0}, chn[2][4] = {{0, 0, 0, 0}, {0, 0, 0, 0}}, uv[4] = {0, 0, 0, 0};
                for (int k = 0; k < 3; ++k) {
                    const own_ground::Tl2& sv = pd.verts[base + tri[k]];
                    at[0] += w[k] * (sv.x - p.cx) * zd[k] / p.f0;
                    at[1] += w[k] * (sv.y - p.cy) * zd[k] / p.f1;
                    at[2] += w[k] * zd[k];
                    for (int n = 0; n < 4; ++n) {
                        chn[0][n] += w[k] * float((sv.diffuse >> (n * 8)) & 0xFF);
                        chn[1][n] += w[k] * float((sv.specular >> (n * 8)) & 0xFF);
                    }
                    uv[0] += w[k] * sv.u0, uv[1] += w[k] * sv.v0, uv[2] += w[k] * sv.u1, uv[3] += w[k] * sv.v1;
                }
                own_ground::Tl2 t{};
                own_ground::placeView(p, at, t);
                if (lift > 0.0f) t.z = own_ground::depthOf(p, std::max(at[2] - lift, p.nearZ + 0.005f));
                for (int n = 0; n < 4; ++n) {
                    t.diffuse |= uint32_t(std::clamp(int(chn[0][n] + 0.5f), 0, 255)) << (n * 8);
                    t.specular |= uint32_t(std::clamp(int(chn[1][n] + 0.5f), 0, 255)) << (n * 8);
                }
                t.u0 = uv[0], t.v0 = uv[1], t.u1 = uv[2], t.v1 = uv[3];
                pd.verts.push_back(t);
                if (cuts < 2) {
                    std::copy(w, w + 3, cutAt[cuts]);
                    cutIndex[cuts++] = uint16_t(pd.verts.size() - 1);
                }
                return uint16_t(pd.verts.size() - 1);
            };
            for (int side = 0; side < 2; ++side) {
                uint16_t piece[4];
                for (int q = 0; q < corners[side]; ++q) piece[q] = vertexOf(sides[side][q]);
                for (int q = 1; q + 1 < corners[side]; ++q) {  // a fan round its first corner
                    pd.idx.push_back(piece[0]);
                    pd.idx.push_back(piece[q]);
                    pd.idx.push_back(piece[q + 1]);
                }
            }
        }
    }
}

// 3.0.24-beta.65 (the full check 29.11 on the laptop: gef_fild07 341,181, the 3D view's free camera high over the
// map's east edge looking out - black, no sky, no neighbours; the same at the character's height): a 3D picture with
// none of the game's ground drawn - what of ours went this picture, told 4 times a map at most, 10 s apart
void Renderer::Impl::tellWorldAlone() {
    if (!camera::wideView() || groundDrawn || mapName.empty()) return;
    if (worldAloneMap != mapName) worldAloneMap = mapName, worldAloneTold = 0;
    const DWORD now = GetTickCount();
    if (worldAloneTold >= 4 || (worldAloneTold > 0 && now - worldAloneAt < 10000)) return;
    ++worldAloneTold;
    worldAloneAt = now;
    LOG_INFO("3D view: %s - a picture with none of the game's ground: %u draws (%u of the interface); the own ground "
             "wanted %d, decided %d, this picture's %d, drawn %d, the ring alone %d; the view %d, the sky %d, "
             "upscaled %d",
             mapName.c_str(), frameDraws, frameUiDraws, int(ownAnyWanted()), int(ownState.decided),
             int(ownState.frame), int(ownState.drawn), int(ownState.nearOnly), int(viewToWorldValid), int(sky3dDone),
             int(upscale));
}

bool Renderer::Impl::drawOwnGround() {
    OwnState& o = ownState;
    o.drawn = true;
    const OwnGround* g = mapWorld.ownGround();
    if (!g || g->serial != o.serial || !o.likeKnown) return true;
    crumb("own ground");
    own_ground::View view;
    if (!own_ground::viewOf(viewToWorld, view)) return true;
    LARGE_INTEGER start;
    QueryPerformanceCounter(&start);
    const camera::Projection p = camera::projectionFor(gameWidth, gameHeight);
    const map::Axes axes = mapWorld.axes().known() ? mapWorld.axes() : map::Axes{1, 1, 1};
    farBend = farBendNow();  // 3.0.24-beta.78: this picture's bend of the far land
    ownFactors();            // before the notes: the file's colours in them told from the game's own
    flushOwnNotes(&cpuPartTicks[kCpuOwnGround]);  // 3.0.20-beta.38: the game's ground noted so far, worked out
    o.shading.fit();
    // 3.0.20-beta.30 (the owner's «6,7,8,9», 6): in the 3D view on a map under the sky the land past its edges too
    // (core/outskirts.hpp) - its chunks after the map's, the third mesh
    // 3.0.22-beta.22 (R-GK3ZCT): indoors the walls raised over the pits there (core/pit_walls)
    // 3.0.27-beta.16 (RO Classic+ idea 21): in the game's own view the ring's while it is drawn
    const bool outskirts =
        nearring::outskirtsInView(camera::wideView(), mapOutdoors, g->pitWalls, nearRingDrawn()) &&
        !g->outskirts.chunks.empty();
    // 3.0.27-beta.45 (prt_maze01, TestHD 22.12: the rooms' edges cut hard): the game's own dark at the filler's corners
    // while no land lies past them
    o.shading.setLandShown(outskirts && !g->pitWalls);
    tellOwnTops();
    // the corners the game gave another colour: the chunks round them made again
    bool meanMoved = false;
    o.shading.takeChanged(o.changed, meanMoved, o.changedDark);
    o.cornersChanged += o.changed.size();  // 3.0.4-beta.15: for the log
    // 3.0.18-beta.189 (R-VHMGXR «словил глюк с берсрком»: the ground and the walls washed pink-white, the models not):
    // the game's corners' mean when it jumps - the light the game gives its ground taken from it - at most 20 a map
    if (const uint32_t mean = o.shading.meanColour(); o.meanTold == 0) {
        o.meanTold = mean;
    } else if (own_ground::channelsApart(mean, o.meanTold) > 24 && o.meanJumpsTold < 20) {
        ++o.meanJumpsTold;
        LOG_INFO("own ground: %s - the game's corners' mean #%08X, #%08X before (%zu corners given another colour now)",
                 g->map.c_str(), mean, o.meanTold, o.changed.size());
        o.meanTold = mean;
    }
    if (meanMoved) {
        for (std::vector<uint8_t>& f : o.fresh) std::fill(f.begin(), f.end(), uint8_t(0));
    } else {
        // a corner of the floor a pit's wall takes its colour from - the walls' chunks made again, a few a picture (as
        // in a moved light)
        bool edgeChanged = false;
        for (uint32_t c : o.changed) edgeChanged = edgeChanged || (c < g->edgeCorners.size() && g->edgeCorners[c]);
        if (edgeChanged)
            for (uint8_t& f : o.fresh[2]) f = f ? uint8_t(2) : uint8_t(0);
        for (const std::vector<uint32_t>* corners : {&o.changed, &o.changedDark})
            for (uint32_t c : *corners) {
                const int i = int(c % uint32_t(g->width + 1)), j = int(c / uint32_t(g->width + 1));
                for (int cy = j - 1; cy <= j; ++cy)
                    for (int cx = i - 1; cx <= i; ++cx) {
                        if (cx < 0 || cy < 0 || cx >= g->width || cy >= g->height) continue;
                        const int32_t k = o.chunkAt[size_t(cy / terrain::kChunk) * size_t(o.chunksWide) +
                                                    size_t(cx / terrain::kChunk)];
                        for (int m = 0; m < 2; ++m)
                            if (k >= 0 && size_t(k) < o.fresh[m].size()) o.fresh[m][size_t(k)] = 0;
                    }
            }
    }
    // 3.0.4-beta.26 (the user chose «Свет своего мира»): the smooth hills' light worked out on the own ground itself
    // (own_ground::reliefLight, as hillLight) from its corners' normals - near and past the game's far plane alike -,
    // baked into its vertices' colours; made again when the sun, the light all round or the strength moved
    const bool relief = hillsWanted() && !g->cornerNormals.empty();
    float sun[3] = {0.0f, -1.0f, 0.0f};
    if (relief) {
        sunInWorld(sun);
        sun[0] *= float(axes.x), sun[1] *= float(axes.y), sun[2] *= float(axes.z);  // the world's way in file places
    }
    const float night = float(std::clamp(effects.nightNow, 0, 100)) / 100.0f;
    const float ambient = mapOutdoors ? 0.55f + 0.3f * night : 0.75f;  // as hillsConstants
    const float strength = float(std::clamp(effects.smoothHillsStrength, 0, 200)) / 100.0f;
    const bool lightMoved = relief != o.lightOn ||
                            (relief && (std::fabs(sun[0] - o.lightSun[0]) > 0.005f ||
                                        std::fabs(sun[1] - o.lightSun[1]) > 0.005f ||
                                        std::fabs(sun[2] - o.lightSun[2]) > 0.005f ||
                                        std::fabs(ambient - o.lightAmbient) > 0.005f || strength != o.lightStrength));
    if (lightMoved) {
        o.lightOn = relief;
        std::copy(sun, sun + 3, o.lightSun);
        o.lightAmbient = ambient, o.lightStrength = strength;
        // 3.0.4-beta.30: the light a corner, once - each point takes it between its cell's corners
        if (relief)
            o.cornerLight = own_ground::cornerLights(g->cornerNormals, sun, ambient, strength);
        else
            std::vector<float>().swap(o.cornerLight);
        // 3.0.4-beta.28: made again a few chunks a picture (2: fresh but in the light before) - the sun of the day's
        // clock moves a little every minute or two, and all of the view at once was a hitch of 10 ms
        for (std::vector<uint8_t>& f : o.fresh)
            for (uint8_t& c : f) c = c ? uint8_t(2) : uint8_t(0);
    }
    const bool blends = effects.groundSeams && mapOutdoors;  // outdoors, as the game's ground's seams (seamsWanted)
    // 3.0.4-beta.15: the record of the last picture again when nothing it was made of changed
    // 3.0.20-beta.23 (the owner's «берем», item 1): the own ground from the card once all of it is up there - a piece
    // more put up each picture until then, the processor's way meanwhile
    const bool gameModelsHere = !g->wallsOnly && !g->nearOnly;  // 3.0.24-beta.62: else drawGameModelsAlone's
    const bool onCard = ensureGroundCard(*g);
    // 3.0.24-beta.62: the near ring alone only from the card (ground_vs cuts the map's own ground at the sight) - while
    // it goes up, or on the processor's way, none of it: the game's world to the sight and the haze there, as before
    if (g->nearOnly && !onCard) return true;
    OwnState::Made now;
    std::memcpy(now.view, viewToWorld, sizeof now.view);
    now.width = gameWidth, now.height = gameHeight, now.serial = o.serial, now.blends = blends;
    // 3.0.4-beta.20: the colours learnt anew, not the triangles matched - those grew every picture (R-35N5QN: 0 %)
    // 3.0.4-beta.27: the models once their pictures are up (o.up)
    now.models = effects.ownFarModels && o.up, now.seamsView = seamsView, now.matched = o.learning.changes();
    now.fog[0] = o.shading.specularAt(100.0f), now.fog[1] = o.shading.specularAt(1000.0f);
    now.like = o.like;
    // 3.0.20-beta.4: the game's still models drawn by us, the frame's; 3.0.20-beta.11: none in the record while the
    // card draws them (drawGameModelsCard after it) - the record kept over their changes
    now.gameModels = cardModelsReady() ? 0 : gameFrameKey();
    now.onCard = onCard;
    // 3.0.20-beta.50 (the trial of real shadows): its light without the painted shadows while ours are drawn
    const bool sunless = sunShadowsReady(*g);
    now.sunless = sunless;
    sunlessDrawn = sunless;
    now.hidePart = effects.hidePart;  // 3.0.25-beta.30: hugel's rim - the ring hidden kept till the camera moved
    now.outskirts = outskirts;        // 3.0.27-beta.17: the ring's switches likewise
    now.modelsByGame = o.modelLikeKnown;  // 3.0.27-beta.69
    now.wide = camera::wideView();    // 3.0.27-beta.58: the steps' walls are the 3D view's
    now.valid = true;
    // 3.0.4-beta.32 (R-Q3W727): the models' colours learnt anew at most every kModelsColoursEvery pictures
    const bool same = o.made.valid && !meanMoved && !lightMoved && !o.factorsMoved && !o.lightPending &&
                      o.changed.empty() &&
                      o.changedDark.empty() &&
                      std::memcmp(o.made.view, now.view, sizeof now.view) == 0 && o.made.width == now.width &&
                      o.made.height == now.height && o.made.serial == now.serial && o.made.blends == now.blends &&
                      o.made.models == now.models && o.made.seamsView == now.seamsView &&
                      !own_ground::modelsColoursDue(o.made.matched, now.matched, o.sinceMade) &&
                      o.made.fog[0] == now.fog[0] && o.made.fog[1] == now.fog[1] && o.made.like == now.like &&
                      o.made.gameModels == now.gameModels && o.made.onCard == now.onCard &&
                      o.made.sunless == now.sunless && o.made.hidePart == now.hidePart &&
                      o.made.outskirts == now.outskirts && o.made.modelsByGame == now.modelsByGame &&
                      o.made.wide == now.wide;
    size_t chunks = o.madeChunks, vertices = o.madeVertices, triangles = o.madeTriangles;
    if (same) ++o.reused, ++o.minuteReused, o.sinceMade = std::min(o.sinceMade + 1, 1 << 20);
    if (!same && o.made.valid) {  // 3.0.4-beta.27: the first reason found
        const int why = std::memcmp(o.made.view, now.view, sizeof now.view) != 0 ? 0
                        : !o.changed.empty() || !o.changedDark.empty()        ? 1
                        : meanMoved                                           ? 2
                        : lightMoved || o.factorsMoved                        ? 3
                        : o.made.fog[0] != now.fog[0] || o.made.fog[1] != now.fog[1] ? 4
                        : !(o.made.like == now.like)                          ? 5
                        : o.made.matched != now.matched                       ? 6
                                                                              : 7;
        ++o.anew[why];
    }
    ++o.minuteFrames;
    if (!same) {
        o.made = now;
        o.sinceMade = 0;
        chunks = vertices = triangles = 0;
        o.rec.reset();
        o.drawLayer.clear();
        o.drawCard.clear();  // 3.0.20-beta.23
        o.drawBits.clear();
        // 3.0.27-beta.46: the states in core (own_ground::stateOf) - by the layer, a picture with see-through texels
        // (keyed away when read, OwnGround::Picture::keyed), how it is taken past its edges: a chunk's own picture of
        // the next maps (Picture::clamp) clamped, its edge texels on the chunk's edges (3.0.24-beta.155); the land's
        // (Picture::of) again and again - the game's own clamp drew one texel of it out over all the land
        uint32_t states[terrain::kLayers][2][3];
        for (auto& layer : states)
            for (auto& keyed : layer) std::fill(std::begin(keyed), std::end(keyed), ~0u);
        const auto stateIn = [&](uint8_t layer, bool keyed, own_ground::Edges edges) {
            uint32_t& kept = states[std::min<int>(layer, terrain::kLayers - 1)][keyed ? 1 : 0][size_t(edges)];
            if (kept == ~0u) kept = o.rec.addState(own_ground::stateOf(o.like, layer, keyed, edges, seamsView));
            return kept;
        };
        // 3.0.20-beta.20: a layer's texture's draw - its state, its pictures (the record's room made by place below)
        // 3.0.20-beta.71 (core/room_blocks): a house's blocks dressed in their rooms' wall pictures show them in
        // the 3D view alone - from above their faces take the makers' black they had
        const bool dressedShown = camera::wideView();
        const auto drawOf = [&](uint8_t layer, size_t t) {
            DrawCmd cmd;
            const auto pictureAt = [g](size_t k) { return k < g->textures.size() ? &g->textures[k] : nullptr; };
            const OwnGround::Picture* pic = pictureAt(t);
            const bool land = pic && pic->of >= 0;  // 3.0.27-beta.46: the land's - the ground's picture it is one of
            const bool clamped = pic && pic->clamp;  // 3.0.24-beta.155
            if (land) t = size_t(pic->of), pic = pictureAt(t);
            const bool keyed = pic && pic->keyed;
            cmd.state = stateIn(layer, keyed,
                                land      ? own_ground::Edges::Repeat
                                : clamped ? own_ground::Edges::Clamp
                                          : own_ground::Edges::Game);
            const size_t shown = !dressedShown && t < g->fromAbove.size() && g->fromAbove[t] >= 0
                                     ? size_t(g->fromAbove[t])
                                     : t;
            cmd.texture[0] = shown < o.ids.size() ? o.ids[shown] : 0;
            cmd.keyed[0] = keyed;
            cmd.texture[1] = sunless ? o.atlasSunless : o.atlas;  // 3.0.20-beta.50: no painted shadows under ours
            cmd.primitive = d3d7::PT_TRIANGLELIST;
            cmd.fvf = d3d7::FVF_TL2;
            return cmd;
        };
        const float sign[3] = {float(axes.x), float(axes.y), float(axes.z)};
        const float fineDepth = own_ground::fineDepthOf(g->zoom, p.f1, camera::wideView());
        int relit = 0;  // 3.0.4-beta.28: chunks made again in the moved light this picture
        o.lightPending = false;
        const float from = own_ground::ownFrom(p);  // 3.0.4-beta.23: the triangles across it cut there
        const float morphFrom = fineDepth * kMorphFrom;  // 3.0.4-beta.29: the smooth ground eased from here on
        const float mostDepth = ownMostDepth();  // .21, .24; 3.0.24-beta.61: the near ring
        // 3.0.19-beta.46 (the owner's «делай все»: 2.7 ms of the renderer's thread a frame on the fields in the 3D view
        // - some 100000 vertices projected, coloured and cut a chunk at a time): the chunks in view chosen in turn
        // (their light's turns as before), made on a few threads at once (ownChunk: each its own chunks), then put
        // into the draws in the chunks' order - the same draws as before
        std::vector<OwnState::ChunkJob>& jobs = o.jobs;
        jobs.clear();
        // 3.0.20-beta.48 (the audit's question 3): where the land is drawn the makers' filler round the ground is
        // left out - the land lies there (a black ring between the ground and it until now)
        // 3.0.20-beta.71: and from above the sides made for a house's dressed blocks - the makers left none there
        const std::vector<uint8_t>* leftOut = outskirts && !g->pitWalls && !g->fillerTextures.empty()
                                                  ? &g->fillerTextures
                                              : !dressedShown && !g->madeTextures.empty() ? &g->madeTextures
                                                                                           : nullptr;
        o.fillerLeftOut = leftOut && leftOut == &g->fillerTextures;  // 3.0.27-beta.24: the sun's casters likewise
        const size_t mapChunks = g->mesh.chunks.size();
        // 3.0.23-beta.6: for the room walls alone - the third mesh's chunks only (the ground the game's)
        for (size_t n = g->wallsOnly ? mapChunks : 0; n < mapChunks + (outskirts ? g->outskirts.chunks.size() : 0);
             ++n) {
            const bool past = n >= mapChunks;
            const size_t k = past ? n - mapChunks : n;
            // 3.0.24-beta.96: [view3d] hide_part - the near ring's ground (1) or the land past it (2) left out
            if (past && (effects.hidePart == 1 ? k < g->ringChunks
                                               : effects.hidePart == 2 && k >= g->ringChunks && k < g->stepsFrom))
                continue;
            // 3.0.27-beta.58 (F121): the walls of our ground's steps the makers left open - the 3D view's alone, the
            // game's own view (the ring in it: near_maps_normal) stays the game's
            if (past && k >= g->stepsFrom && !camera::wideView()) continue;
            const terrain::Chunk& box = past ? g->outskirts.chunks[k] : g->mesh.chunks[k];
            float flo[3] = {box.lo[0], box.lo[1], box.lo[2]}, fhi[3] = {box.hi[0], box.hi[1], box.hi[2]};
            own_ground::bendBox(farBend, flo, fhi);  // 3.0.24-beta.78: grown down by the bend
            float lo[3], hi[3];
            for (int a = 0; a < 3; ++a) {
                lo[a] = std::min(flo[a] * sign[a], fhi[a] * sign[a]);
                hi[a] = std::max(flo[a] * sign[a], fhi[a] * sign[a]);
            }
            float nearest = 0.0f, farthest = 0.0f;
            if (!own_ground::boxInView(view, p, gameWidth, gameHeight, lo, hi, mostDepth, nearest, &farthest))
                continue;
            // 3.0.24-beta.62: the near ring alone - ours the plain ground's, drawn by the card past the sight alone
            // (a chunk all this side of it the game's own)
            if (g->nearOnly && !past && farthest < camera::sightNow()) continue;
            const int which = past                                                          ? 2
                              : (g->nearOnly || nearest > fineDepth) && k < g->distant.chunks.size() ? 1
                                                                                                     : 0;
            ++chunks;
            uint8_t& fresh = o.fresh[which][k];
            if (fresh == 2) {  // 3.0.4-beta.28: in the light before it moved - a few a picture
                if (relit < kRelitAPicture)
                    ++relit, fresh = 0;
                else
                    o.lightPending = true;
            }
            const bool recolour = !fresh;  // its colours, the game's round its corners (ownChunk)
            if (recolour) {
                ++o.chunksMade;
                fresh = 1;
                if (k < groundCardFresh[which].size()) groundCardFresh[which][k] = 0;  // 3.0.20-beta.23: sent anew
            }
            jobs.push_back(OwnState::ChunkJob{k, which, recolour, nearest, farthest});
        }
        if (o.outs.size() < jobs.size()) o.outs.resize(jobs.size());
        OwnMaking making;
        making.g = g;
        making.view = view;
        making.p = p;
        making.axes = axes;
        making.fineDepth = fineDepth;
        making.morphFrom = morphFrom;
        making.from = from;
        making.blends = blends;
        making.textures = o.ids.size();
        making.leftOut = leftOut;
        making.putting.view = view;
        making.putting.p = p;
        making.putting.axes = axes;
        making.putting.morphFrom = morphFrom;
        making.putting.fineDepth = fineDepth;
        making.putting.fogA = o.shading.fogA();  // 255 and 0 when not fogged: specularAt(0) everywhere, as before
        making.putting.fogB = o.shading.fogB();
        making.putting.fogRgb = o.shading.specularRgb();
        making.putting.bend = farBend;  // 3.0.24-beta.78
        uint32_t recoloured = 0;  // 3.0.20-beta.18: for the minute's line
        for (const OwnState::ChunkJob& job : jobs) recoloured += job.recolour ? 1u : 0u;
        if (recoloured > o.minuteMostRecoloured) o.minuteMostRecoloured = recoloured;
        o.recolouredNow = recoloured;
        if (onCard) {
            // 3.0.20-beta.23 (the owner's «берем», item 1 - «Своя земля» on the card): the chunks' colours made on the
            // threads and sent, then their indices by layer, texture and side of the squeeze into the record's draws
            // (ten a vertex) - ground_vs puts their vertices
            {
                CpuTimeWithin t(cpuPartTicks[kCpuOwnChunks], cpuPartTicks[kCpuOwnGround]);
                parallelChunks(jobs.size(), [&](size_t n) {
                    if (jobs[n].recolour) ownColours(making, jobs[n]);
                });
            }
            CpuTimeWithin putting(cpuPartTicks[kCpuOwnDraws], cpuPartTicks[kCpuOwnGround]);
            flushDraws();  // the draws gathered so far before the colours' copies
            for (const OwnState::ChunkJob& job : jobs)
                if (job.recolour || job.k >= groundCardFresh[job.which].size() || !groundCardFresh[job.which][job.k])
                    sendGroundColours(*g, job.which, job.k);
            groundLists.begin(o.ids.size(), blends, leftOut);
            for (const OwnState::ChunkJob& job : jobs) {
                const terrain::Mesh& mesh = meshOf(*g, job.which);
                groundLists.add(mesh, job.which, job.k, own_ground::card::hasNear(job.nearest, from),
                                own_ground::card::hasPast(job.farthest, from));
                vertices += mesh.chunks[job.k].vertexCount;
            }
            const std::vector<own_ground::card::Draw>& planned = groundLists.plan();
            o.cardRooms.clear();
            for (const own_ground::card::Draw& dr : planned) {
                uint32_t n = (dr.count + 9) / 10;
                if (n == 4) n = 5;  // never a quad's four: draw() takes those for sprites and effects
                const uint32_t room = o.rec.drawRoom(drawOf(dr.layer, dr.texture), n, 0);
                o.cardRooms.push_back(room);
                o.drawLayer.push_back(dr.layer);
                o.drawCard.resize(size_t(room) + 1, 0u);
                o.drawBits.resize(size_t(room) + 1, 0u);
                o.drawCard[room] = dr.count;
                o.drawBits[room] = own_ground::card::drawBits(dr.layer, dr.past, axes);
                triangles += dr.count / 3;
            }
            uint8_t* into = o.rec.vertexData();
            const std::vector<DrawCmd>& recDraws = o.rec.draws();
            groundLists.fill(
                groundLayout,
                [&](size_t k) { return reinterpret_cast<uint32_t*>(into + recDraws[o.cardRooms[k]].vertexOffset); },
                parallelChunks);
            o.cardMorph[0] = morphFrom, o.cardMorph[1] = fineDepth;
            putting.stop();
        } else {
            {  // 3.0.20-beta.18: the parts' own times
                CpuTimeWithin t(cpuPartTicks[kCpuOwnChunks], cpuPartTicks[kCpuOwnGround]);
                parallelChunks(jobs.size(), [&](size_t n) { ownChunk(making, jobs[n], o.outs[n]); });
            }
            CpuTimeWithin putting(cpuPartTicks[kCpuOwnDraws], cpuPartTicks[kCpuOwnGround]);
            // 3.0.20-beta.20 (the owner's «делай 1 и 2», 2): the pieces placed in turn - a layer's texture's draw
            // takes them in the chunks' order, a new one when the next would pass 65535 vertices (its vertices, and
            // two more for each triangle cut where the depth is squeezed, as before)
            o.batches.clear();
            o.places.clear();
            for (std::vector<uint32_t>& c : o.currentBatch) c.assign(o.ids.size() + 1, ~0u);
            for (size_t n = 0; n < jobs.size(); ++n) {
                const OwnState::ChunkOut& out = o.outs[n];
                for (size_t q = 0; q < out.used; ++q) {
                    const OwnState::Piece& pc = out.pieces[q];
                    if (pc.layer >= terrain::kLayers || pc.tex >= o.currentBatch[pc.layer].size() || pc.idx.empty())
                        continue;
                    uint32_t& b = o.currentBatch[pc.layer][pc.tex];
                    if (b == ~0u || o.batches[b].vertices + pc.vertexCount + pc.indexCount / 3 * 2 > 65535) {
                        b = uint32_t(o.batches.size());
                        o.batches.push_back(OwnState::Batch{pc.layer, uint32_t(pc.tex), 0, 0, 0});
                    }
                    OwnState::Batch& bt = o.batches[b];
                    o.places.push_back(OwnState::PiecePlace{uint32_t(n), uint32_t(q), b, bt.vertices, bt.indices});
                    bt.vertices += uint32_t(pc.verts.size());
                    bt.indices += uint32_t(pc.idx.size());
                }
            }
            // the draws' rooms in the record: the ground, then the own bands, then the neighbours' strips, the land's
            // soft pictures, each layer's textures in their order, a texture's draws in theirs
            o.batchOrder.resize(o.batches.size());
            for (uint32_t k = 0; k < o.batchOrder.size(); ++k) o.batchOrder[k] = k;
            std::stable_sort(o.batchOrder.begin(), o.batchOrder.end(), [&o](uint32_t x, uint32_t y) {
                const OwnState::Batch &a = o.batches[x], &b = o.batches[y];
                return a.layer != b.layer ? a.layer < b.layer : a.tex < b.tex;
            });
            for (const uint32_t k : o.batchOrder) {
                OwnState::Batch& bt = o.batches[k];
                bt.draw = o.rec.drawRoom(drawOf(bt.layer, bt.tex), bt.vertices, bt.indices);
                o.drawLayer.push_back(bt.layer);
                vertices += bt.vertices;
                triangles += bt.indices / 3;
            }
            // then each piece copied into its place on the own ground's threads (every room made: none moves now)
            uint8_t* intoVertices = o.rec.vertexData();
            uint16_t* intoIndices = o.rec.indexData();
            const std::vector<DrawCmd>& recDraws = o.rec.draws();
            parallelChunks(o.places.size(), [&](size_t k) {
                const OwnState::PiecePlace& at = o.places[k];
                const OwnState::Piece& pc = o.outs[at.job].pieces[at.piece];
                const DrawCmd& d = recDraws[o.batches[at.batch].draw];
                std::memcpy(intoVertices + d.vertexOffset + size_t(at.vertex) * sizeof(own_ground::Tl2),
                            pc.verts.data(), pc.verts.size() * sizeof(own_ground::Tl2));
                uint16_t* to = intoIndices + d.firstIndex + at.index;
                for (size_t i = 0; i < pc.idx.size(); ++i) to[i] = uint16_t(at.vertex + pc.idx[i]);
            });
            putting.stop();
        }
        {
            CpuTimeWithin t(cpuPartTicks[kCpuFarModels], cpuPartTicks[kCpuOwnGround]);
            if (!g->wallsOnly) drawOwnModels(view, p, axes);  // 3.0.4-beta.14: the models past the far plane
        }
        // 3.0.20-beta.4: the ones the driver left out (the processor's way, while the card's is missing);
        // 3.0.24-beta.62: with the walls or the near ring alone drawGameModelsAlone's (they were drawn twice)
        if (gameModelsHere && !cardModelsReady()) {  // 3.0.20-beta.16: their own part of the drawing's time
            CpuTimeWithin t(cpuPartTicks[kCpuGameModels], cpuPartTicks[kCpuOwnGround]);
            drawGameModels(view, p, o.rec, &o.drawLayer, o.shading);
        }
        o.madeChunks = chunks, o.madeVertices = vertices, o.madeTriangles = triangles;
    }
    const double built = msSince(start);
    if (!same && built > o.minuteSlowest) {  // 3.0.20-beta.18
        o.minuteSlowest = built;
        o.minuteSlowestRecoloured = o.recolouredNow;
    }
    if (!o.rec.draws().empty()) {
        CpuTimeWithin uploading(cpuPartTicks[kCpuOwnUpload], cpuPartTicks[kCpuOwnGround]);  // 3.0.20-beta.18
        flushDraws();  // the game's draws gathered so far are of its own vertices, uploaded before these
        prepareGeometry(o.rec);
        if (vertexBase) {
            ownPass = true;
            // 3.0.20-beta.23: the draws from the card read its vertices (t6), with this picture's fog and easing
            const bool fromCard = std::any_of(o.drawCard.begin(), o.drawCard.end(), [](uint32_t n) { return n != 0; });
            bool modelsFromCard = false;  // 3.0.24-beta.77: the models' buffer read too
            for (size_t k = 0; k < o.drawCard.size() && k < o.drawBits.size() && !modelsFromCard; ++k)
                modelsFromCard = o.drawCard[k] != 0 && (o.drawBits[k] & 128u) != 0;
            if (fromCard && groundCard)
                transition(groundCard, groundCardState, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
            if (modelsFromCard && modelsCard)
                transition(modelsCard, modelsCardState, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
            if (fromCard && (groundCard || modelsCard)) {
                cardFog = &o.shading;
                cardGroundMorph[0] = o.cardMorph[0], cardGroundMorph[1] = o.cardMorph[1];
            }
            for (size_t k = 0; k < o.rec.draws().size(); ++k) {
                seamPass = o.drawLayer[k] == terrain::kOwnBand || o.drawLayer[k] == terrain::kNeighbour;
                seamOwnBand = o.drawLayer[k] == terrain::kOwnBand;
                softLand = terrain::soft(o.drawLayer[k]);  // 3.0.27-beta.46
                const bool card = k < o.drawCard.size() && o.drawCard[k] != 0;
                const bool ofModels = card && k < o.drawBits.size() && (o.drawBits[k] & 128u) != 0;  // .24-b77
                if (card && !(ofModels ? modelsCard : groundCard)) continue;  // its buffer let go: nothing to read
                cardGroundDraw = card;
                modelsCardDraws += ofModels ? 1 : 0;
                cardGroundCount = cardGroundDraw ? o.drawCard[k] : 0;
                cardGroundBits = cardGroundDraw ? o.drawBits[k] : 0;
                groundCardDraws += cardGroundDraw ? 1 : 0;
                draw(o.rec, o.rec.draws()[k]);  // kModelsLayer: the models (as the game's own models are drawn)
            }
            if (fromCard) flushDraws();  // the last one from the card gathered with its constants
            groundCardFrames += fromCard ? 1 : 0;
            cardGroundDraw = false;
            cardGroundCount = cardGroundBits = 0;
            if (fromCard) cardFog = nullptr;
            seamPass = seamOwnBand = softLand = false;
            ownPass = false;
            // 3.0.20-beta.4: the game's still models drawn here when it leaves them
            if (gameModelsHere) gameModelsNow.drawn(o.modelLikeKnown);
            if (gameModelsHere && !gameModelsNow.frame().empty() && !cardModelsReady()) {  // .20-b7: for the log
                noteGameCasters();  // 3.0.20-beta.12: the reflections and the torches' shadows take them
                ++gameDrawnFrames;
                gameDrawnTriangles += o.gameTriangles;
                gameDrawnNodes += o.gameNodes;
                gameDrawnUnknown += o.gameUnknown;
                gameDrawnMoving += gameMovingPlaced;  // 3.0.20-beta.14
            }
        }
        geometryList = 0;  // the game's record's vertices go up again with its next draw
    }
    {  // 3.0.20-beta.11: from the card, every picture (3.0.20-beta.16: its own time)
        CpuTimeWithin t(cpuPartTicks[kCpuGameModels], cpuPartTicks[kCpuOwnGround]);
        if (gameModelsHere && cardModelsReady()) drawGameModelsCard(o.shading);
        noteGameModelsForFar();  // 3.0.20-beta.18: the far models learn their colours from ours
    }
    {  // 3.0.20-beta.13: their leaves as the game's trees (3.0.20-beta.16: their own time)
        CpuTimeWithin t(cpuPartTicks[kCpuGameLeaves], cpuPartTicks[kCpuOwnGround]);
        if (gameModelsHere) drawGameLeaves(o.shading);
    }
    if (gameModelsHere) probeModels(o.shading);  // 3.0.20-beta.61: the models' dump looks at the picture
    ++o.frames;
    o.slowest = std::max(o.slowest, built);
    o.most = std::max(o.most, vertices);
    if (o.frames == 1 || o.frames == 600)  // the first picture, then ten seconds' or so worst
        LOG_INFO("own ground: %s - %zu chunks of %zu in view, %zu draws, %zu vertices, %zu triangles, %.2f ms on the "
                 "CPU (frame %u: at most %zu vertices, %.2f ms; a frame %.1f corners given another colour, %.2f "
                 "chunks' colours made again; %.0f %% of the pictures drawn again as they were); strips between the "
                 "textures %s; %s",
                 g->map.c_str(), chunks, g->mesh.chunks.size(), o.rec.draws().size(), vertices, triangles, built,
                 o.frames, o.most, o.slowest, double(o.cornersChanged) / double(o.frames),
                 double(o.chunksMade) / double(o.frames), 100.0 * double(o.reused) / double(o.frames),
                 blends ? "on" : "off",
                 onCard                ? "its vertices put by the card (ground_vs)"
                 : !groundOnCard()     ? "its vertices put by the processor (the card's way off)"
                 : groundCardSerial == g->serial && groundCard ? "its vertices put by the processor while going up"
                                                               : "its vertices put by the processor");
    // 3.0.17-beta.19 (R-7XY449: Prontera's ground white, its stones twice their colour - 242 for 120 - the rest of the
    // picture as it is): what the ground's colour is made of, the first picture and ten seconds on
    if (o.frames == 1 || o.frames == 600) {
        float lo = 1.0f, hi = 1.0f;
        if (!o.cornerLight.empty()) {
            const auto mm = std::minmax_element(o.cornerLight.begin(), o.cornerLight.end());
            lo = *mm.first, hi = *mm.second;
        }
        const StageSetup& s0 = o.like.stage[0];
        const StageSetup& s1 = o.like.stage[1];
        // 3.0.27-beta.46: and how the game takes its picture and its lightmap past their edges (D3DTADDRESS: 1 again
        // and again, 3 clamped, 4 a border) - the land past the map's edges has its own way
        LOG_INFO("own ground: %s's colours - the game's corners' mean #%08X, its specular #%06X, stage 0 op %u (%u, "
                 "%u), stage 1 op %u (%u, %u), past their edges %u and %u, the hills' light %s %.2f-%.2f",
                 g->map.c_str(), o.shading.meanColour(), o.shading.specularAt(0.0f) & 0xFFFFFFu, s0.colorOp,
                 s0.colorArg1, s0.colorArg2, s1.colorOp, s1.colorArg1, s1.colorArg2, s0.addressU, s1.addressU,
                 o.lightOn ? "on" : "off", lo, hi);
    }
    // 3.0.4-beta.27: a minute's worth - how much was drawn again as it was, and why it was made anew
    if (o.minuteFrames >= 3600) {
        // 3.0.18-beta.189: and the corners' mean, the fog's alpha 100 and 1000 units away and the state's ops now
        LOG_INFO("own ground: %s - the last %u pictures: %.0f %% drawn again as they were; made anew for the camera "
                 "%u, the ground's colours %u, their mean %u, the hills' light %u, the fog %u, the state %u, the "
                 "models' colours %u, the rest %u; now the corners' mean #%08X, the fog %u-%u, stage ops %u/%u; the "
                 "slowest made in %.2f ms (%u chunks given their colours anew in it, %u at most in a picture); from "
                 "the card in %u of the pictures, %.1f draws a picture (%.1f of them the far models'); the real "
                 "shadows' map drawn anew in %u, the own water's triangles made anew in %u, the game's ground noted "
                 "as before in %u",
                 g->map.c_str(), o.minuteFrames, 100.0 * double(o.minuteReused) / double(o.minuteFrames), o.anew[0],
                 o.anew[1], o.anew[2], o.anew[3], o.anew[4], o.anew[5], o.anew[6], o.anew[7], o.shading.meanColour(),
                 o.shading.specularAt(100.0f) >> 24, o.shading.specularAt(1000.0f) >> 24, o.like.stage[0].colorOp,
                 o.like.stage[1].colorOp, o.minuteSlowest, o.minuteSlowestRecoloured, o.minuteMostRecoloured,
                 groundCardFrames, groundCardFrames ? double(groundCardDraws) / double(groundCardFrames) : 0.0,
                 groundCardFrames ? double(modelsCardDraws) / double(groundCardFrames) : 0.0, sunMapDrawn,
                 o.waterAnew, o.notesKept);
        groundCardFrames = groundCardDraws = modelsCardDraws = sunMapDrawn = o.waterAnew = o.notesKept = 0;
        o.minuteFrames = o.minuteReused = 0;
        o.minuteSlowest = 0;
        o.minuteSlowestRecoloured = o.minuteMostRecoloured = 0;
        std::fill(o.anew, o.anew + 8, 0u);
    }
    // 3.0.4-beta.14: whether the own models stand where the game's do - of the game's model triangles near, how many
    // lay where one of ours does (all but the moving ones: placed as the game places them)
    if (o.frames == 600 && effects.ownFarModels)
        LOG_INFO("own models: %s - of the game's model triangles near %zu noted, %zu (%.0f %%) where ours lie; %zu "
                 "triangles of ours past the far plane in the last picture; noted in turn: all of them %u times, "
                 "up to %u a picture",
                 g->map.c_str(), o.learning.seen(), o.learning.matched(),
                 o.learning.seen() ? 100.0 * double(o.learning.matched()) / double(o.learning.seen()) : 0.0,
                 o.modelsDrawn, o.modelsTurn.rounds, o.modelsTurn.most);
    return !lost;
}

// 3.0.4-beta.14: a draw of the game's own models near (one texture coordinate, writing depth, not blended, no
// effect's): its triangles back into the world - the own models' colours learnt from them, and how many lie where ours
// do (the log); its state the far models' (the stages, the alpha test, as the game draws its models)
void Renderer::Impl::noteOwnModels(const FrameRecord& rec, const DrawCmd& d) {
    OwnState& o = ownState;
    // the learning's own ground still the one MapWorld has (it may have read another since: the old one let go)
    const OwnGround* g = mapWorld.ownGround();
    if (!g || g->serial != o.serial) return;
    if (!o.modelLikeKnown) {
        o.modelLike = rec.states()[d.state];
        o.modelLikeKnown = true;
    }
    // a picture's: the learning goes on over the pictures, in turn (3.0.4-beta.33)
    own_models::NotingTurn& turn = o.modelsTurn;
    if (turn.noted >= turn.limit) return;
    const std::vector<uint8_t>& vb = rec.vertexBytes();
    if (d.vertexOffset + size_t(d.vertexCount) * sizeof(own_ground::Tl1) > vb.size()) return;
    const own_ground::Tl1* v = reinterpret_cast<const own_ground::Tl1*>(vb.data() + d.vertexOffset);
    const camera::Projection p = camera::projectionFor(gameWidth, gameHeight);
    const float* m = viewToWorld;
    const map::Axes axes = mapWorld.axes().known() ? mapWorld.axes() : map::Axes{1, 1, 1};
    const auto file = [&](const own_ground::Tl1& t, float out[3]) {
        if (t.rhw <= 0.0f) return false;
        const float vz = 1.0f / t.rhw, vx = (t.x - p.cx) * vz / p.f0, vy = (t.y - p.cy) * vz / p.f1;
        out[0] = (vx * m[0] + vy * m[3] + vz * m[6] + m[9]) * float(axes.x);
        out[1] = (vx * m[1] + vy * m[4] + vz * m[7] + m[10]) * float(axes.y);
        out[2] = (vx * m[2] + vy * m[5] + vz * m[8] + m[11]) * float(axes.z);
        return true;
    };
    const std::vector<uint16_t>& ix = rec.indices();
    const uint32_t n = d.indexCount ? d.indexCount : d.vertexCount;
    const auto vertexAt = [&](uint32_t k, uint32_t& out) {
        if (!d.indexCount) {
            out = k;
            return k < d.vertexCount;
        }
        if (d.firstIndex + k >= ix.size()) return false;
        out = ix[d.firstIndex + k];
        return out < d.vertexCount;
    };
    const bool strip = d.primitive == d3d7::PT_TRIANGLESTRIP;
    const uint32_t triangles = strip ? (n >= 3 ? n - 2 : 0) : n / 3;
    if (turn.passed + triangles <= turn.from) {  // 3.0.4-beta.33: before this picture's turn
        turn.passed += triangles;
        return;
    }
    for (uint32_t t = 0; t < triangles && turn.noted < turn.limit; ++t) {
        if (turn.passed++ < turn.from) continue;
        uint32_t k[3];
        const uint32_t base = strip ? t : t * 3;
        if (!vertexAt(base, k[0]) || !vertexAt(base + 1, k[1]) || !vertexAt(base + 2, k[2])) break;
        float corners[3][3];
        uint32_t colours[3];
        bool ok = true;
        for (int c = 0; c < 3 && ok; ++c) {
            ok = file(v[k[c]], corners[c]);
            colours[c] = v[k[c]].diffuse;
        }
        if (!ok) continue;
        o.learning.note(corners, colours);
        ++turn.noted;
    }
}

DrawSetup Renderer::Impl::modelState() const {
    return ownState.modelLikeKnown ? ownState.modelLike : own_ground::modelStateOf(ownState.like);
}

// 3.0.27-beta.69: the game's first model of the map, against the state ours had before it (its culling its own: ours
// are drawn from both sides)
void Renderer::Impl::tellModelState(const DrawSetup& game) {
    DrawSetup g = game;
    const DrawSetup made = own_ground::modelStateOf(ownState.like);
    g.cull = made.cull;
    const StageSetup &a = g.stage[0], &m = made.stage[0];
    LOG_INFO("own models: %s - the game's first model of the map after %u picture(s) of ours; its state %s (alpha %d "
             "%u %u / %d %u %u, key %d / %d, depth %d %d %u / %d %d %u, blend %d, fog %d #%06X / %d #%06X, its "
             "picture %u %u %u, %u %u %u, edges %u %u, filters %u %u %u / %u %u %u, %u %u %u, %u %u, %u %u %u, the "
             "second's %u)",
             mapName.c_str(), ownState.modelsAhead, g == made ? "the one ours had" : "ANOTHER than ours had",
             int(g.alphaTest), unsigned(g.alphaFunc), unsigned(g.alphaRef), int(made.alphaTest),
             unsigned(made.alphaFunc), unsigned(made.alphaRef), int(g.colorKey), int(made.colorKey), int(g.zEnable),
             int(g.zWrite), unsigned(g.zFunc), int(made.zEnable), int(made.zWrite), unsigned(made.zFunc), int(g.blend),
             int(g.fog), g.fogColor & 0xFFFFFFu, int(made.fog), made.fogColor & 0xFFFFFFu, unsigned(a.colorOp),
             unsigned(a.colorArg1), unsigned(a.colorArg2), unsigned(a.alphaOp), unsigned(a.alphaArg1),
             unsigned(a.alphaArg2), unsigned(a.addressU), unsigned(a.addressV), unsigned(a.magFilter),
             unsigned(a.minFilter), unsigned(a.mipFilter), unsigned(m.colorOp), unsigned(m.colorArg1),
             unsigned(m.colorArg2), unsigned(m.alphaOp), unsigned(m.alphaArg1), unsigned(m.alphaArg2),
             unsigned(m.addressU), unsigned(m.addressV), unsigned(m.magFilter), unsigned(m.minFilter),
             unsigned(m.mipFilter), unsigned(g.stage[1].colorOp));
}

// 3.0.4-beta.14: the parts of the map's models past the game's far plane (own_ground::pastDepth) - the chunks reaching
// past it, each triangle cut at it, in the colours learnt (own_models::Learning), a draw a texture with the game's
// model state (both sides; its alpha test lower: the leaves stay at the smaller mipmaps)
void Renderer::Impl::drawOwnModels(const own_ground::View& view, const camera::Projection& p, const map::Axes& axes) {
    OwnState& o = ownState;
    o.modelsDrawn = 0;
    const OwnGround* g = mapWorld.ownGround();
    // the map's own past the far plane by its switch (the near ring alone: always); 3.0.24-beta.62: the neighbours'
    // whenever the ring is drawn - they are its own
    // (3.0.27-beta.96: none without neighbours - the super-light mode's)
    const bool ringWanted = nearRingDrawn(), oursWanted = effects.ownFarModels || (o.nearOnly && effects.nearMaps);
    if (!g || (!oursWanted && !ringWanted) || !modelStateKnown() || g->models.chunks.empty() || !o.up) return;
    if (!o.modelLikeKnown) ++o.modelsAhead;
    o.learning.fit();
    // 3.0.4-beta.22: where the own ground's depth is squeezed; 3.0.24-beta.62: with the near ring drawn from the 3D
    // view's sight on - the game draws its world to it alone (trees went missing between it and the far plane);
    // 3.0.24-beta.156: a map with no ring's far reach as well
    const float from = farReachDrawn() ? std::min(own_ground::ownFrom(p), camera::sightNow()) : own_ground::ownFrom(p);
    DrawSetup ms = modelState();
    ms.cull = d3d7::CULL_NONE;
    ms.stage[0].mipFilter = d3d7::TFP_LINEAR;
    if (ms.alphaTest && ms.alphaRef > 0x60) ms.alphaRef = 0x60;
    const uint32_t state = o.rec.addState(ms);
    o.modelPending.resize(o.modelIds.size() + 1);
    for (OwnState::ModelPending& pd : o.modelPending) pd.verts.clear(), pd.idx.clear();
    const bool fogged = o.shading.fogged();
    const uint32_t plain = o.shading.specularAt(0.0f);
    const auto emit = [&](size_t t) {
        OwnState::ModelPending& pd = o.modelPending[t];
        if (!pd.idx.empty()) {
            DrawCmd cmd;
            cmd.state = state;
            cmd.texture[0] = t < o.modelIds.size() ? o.modelIds[t] : 0;
            cmd.primitive = d3d7::PT_TRIANGLELIST;
            cmd.fvf = d3d7::FVF_TL1;
            o.rec.draw(cmd, pd.verts.data(), uint32_t(pd.verts.size()), pd.idx.data(), uint32_t(pd.idx.size()));
            o.drawLayer.push_back(OwnState::kModelsLayer);
        }
        pd.verts.clear();
        pd.idx.clear();
    };
    const float sign[3] = {float(axes.x), float(axes.y), float(axes.z)};
    const terrain::Mesh& mesh = g->models;
    const float mostDepth = ownMostDepth();  // .21, .24; 3.0.24-beta.61: the near ring
    const float squeeze = own_ground::ownFrom(p);  // 3.0.24-beta.62: no piece across it (own_ground::pastCuts)
    // 3.0.24-beta.75 (R-EE2R7D «почемуто фпс упал»: Prontera with its near ring, the models past the far plane 4.5 ms a
    // frame on the processor, up to 16.9 - the dearest of 444 of its 477 long frames): the chunks in view found first,
    // their pieces made on the own ground's threads (parallelChunks), a job its own by texture, then put into the draws
    // by texture in the chunks' order - the draws one thread made
    std::vector<OwnState::ModelSeen>& inView = o.modelsInView;
    inView.clear();
    for (size_t chunk = 0; chunk < mesh.chunks.size() && effects.hidePart != 6; ++chunk) {  // .96: hide_part
        const terrain::Chunk& box = mesh.chunks[chunk];
        // 3.0.24-beta.62: the neighbours' (the near ring's, after ours) from just past the near plane - the game draws
        // none of them; ours from the far plane (or the sight)
        const bool theirs = chunk >= g->nearModelsFrom;
        if (theirs ? !ringWanted : !oursWanted) continue;
        const float start = theirs ? p.nearZ + 0.5f : from;
        float flo[3] = {box.lo[0], box.lo[1], box.lo[2]}, fhi[3] = {box.hi[0], box.hi[1], box.hi[2]};
        own_ground::bendBox(farBend, flo, fhi);  // 3.0.24-beta.78: grown down by the bend
        float lo[3], hi[3];
        for (int a = 0; a < 3; ++a) {
            lo[a] = std::min(flo[a] * sign[a], fhi[a] * sign[a]);
            hi[a] = std::max(flo[a] * sign[a], fhi[a] * sign[a]);
        }
        float nearest = 0.0f, farthest = 0.0f;
        if (!own_ground::boxInView(view, p, gameWidth, gameHeight, lo, hi, mostDepth, nearest, &farthest) ||
            farthest < start)
            continue;  // none of it past where it begins: the game's own
        inView.push_back({uint32_t(chunk), start, nearest, farthest});
    }
    // 3.0.24-beta.77 (the owner: «делать» - the own world kept on the card): from the card once its buffer is up -
    // a picture sends only its chunks' vertices' numbers by texture and side of the squeeze, ground_vs puts them
    if (modelsOnCard() && ensureModelsCard(*g, axes)) {
        modelLists.begin(o.modelIds.size(), false, nullptr);
        for (const OwnState::ModelSeen& s : inView)
            modelLists.add(mesh, 0, s.chunk, own_ground::card::hasNear(s.nearest, squeeze),
                           own_ground::card::hasPast(s.farthest, squeeze));
        const std::vector<own_ground::card::Draw>& planned = modelLists.plan();
        const uint32_t turned = (axes.x < 0 ? 8u : 0u) | (axes.y < 0 ? 16u : 0u) | (axes.z < 0 ? 32u : 0u);
        modelRooms.clear();
        for (const own_ground::card::Draw& dr : planned) {
            DrawCmd cmd;
            cmd.state = state;
            cmd.texture[0] = dr.texture < o.modelIds.size() ? o.modelIds[dr.texture] : 0;
            cmd.primitive = d3d7::PT_TRIANGLELIST;
            // its room carries the vertices' numbers, eight a vertex - a model's as the processor's were (draw() takes
            // the ground's two sets of coordinates for its relief)
            cmd.fvf = d3d7::FVF_TL1;
            uint32_t n = (dr.count + 7) / 8;
            if (n == 4) n = 5;  // never a quad's four: draw() takes those for sprites and effects
            const uint32_t room = o.rec.drawRoom(cmd, n, 0);
            modelRooms.push_back(room);
            o.drawLayer.push_back(OwnState::kModelsLayer);
            o.drawCard.resize(size_t(room) + 1, 0u);
            o.drawBits.resize(size_t(room) + 1, 0u);
            o.drawCard[room] = dr.count;
            o.drawBits[room] = (dr.past ? 4u : 0u) | turned | 64u | 128u;
            o.modelsDrawn += dr.count / 3;
        }
        uint8_t* into = o.rec.vertexData();
        const std::vector<DrawCmd>& recDraws = o.rec.draws();
        modelLists.fill(
            modelsLayout,
            [&](size_t k) { return reinterpret_cast<uint32_t*>(into + recDraws[modelRooms[k]].vertexOffset); },
            parallelChunks);
        cardModelsOurs = g->nearModelsFrom < mesh.chunks.size() ? mesh.chunks[g->nearModelsFrom].firstVertex
                                                                 : uint32_t(mesh.vertices.size());
        cardModelsFrom = from;
        return;
    }
    const size_t textureCount = o.modelIds.size() + 1;
    const auto doChunk = [&](OwnState::ModelJob& part, const OwnState::ModelSeen& in) {
        const terrain::Chunk& box = mesh.chunks[in.chunk];
        const float start = in.start;
        float cuts[2];
        const int cutCount = own_ground::pastCuts(start, squeeze, cuts);
        std::vector<float>& seen = part.seen;      // a batch's vertices in the view, each worked out once
        std::vector<int32_t>& putAt = part.putAt;  // a batch's vertex in its texture's draw, -1 not yet
        const auto finish = [&](size_t tex) {     // a texture's piece of 65535 corners kept whole, the next begun
            OwnState::ModelPending& full = part.pending[tex];
            if (full.idx.empty()) return;
            if (part.fullCount == part.full.size()) part.full.emplace_back();
            OwnState::ModelFull& f = part.full[part.fullCount++];
            f.texture = tex;
            std::swap(f.piece.verts, full.verts);
            std::swap(f.piece.idx, full.idx);
            full.verts.clear();
            full.idx.clear();
        };
        for (uint32_t b = box.firstBatch; b < box.firstBatch + box.batchCount; ++b) {
            const terrain::Batch& bt = mesh.batches[b];
            const size_t tex = bt.texture >= 0 && size_t(bt.texture) < o.modelIds.size() ? size_t(bt.texture)
                                                                                          : o.modelIds.size();
            OwnState::ModelPending& pd = part.pending[tex];
            if (pd.verts.size() + bt.vertexCount + 64 > 65535) finish(tex);
            // 3.0.4-beta.18: leaves - each tree's own shade (tree_tints) baked into its vertices by where they lie: a
            // draw of these holds many trees, the game's own leaves get theirs a draw at a time (leafShading)
            const auto picture = tex < o.modelIds.size() ? textures.find(o.modelIds[tex]) : textures.end();
            const bool tinted = effects.treeTints && picture != textures.end() && picture->second.leafy;
            const trees::Season season = treeSeasonShown();
            const auto shaded = [&](uint32_t colour, const float* file) {  // .24-b77: as the card's (packShade)
                if (!tinted) return colour;
                const trees::Shade sh = trees::shadeAt(file[0] * sign[0], file[2] * sign[2], season);
                return own_models::shaded(colour, own_models::packShade(sh.tint));
            };
            seen.resize(size_t(bt.vertexCount) * 3);
            putAt.assign(bt.vertexCount, -1);
            for (uint32_t v = 0; v < bt.vertexCount; ++v) {
                const float* f = mesh.vertices[bt.firstVertex + v].pos;
                const float drop = own_ground::bendDrop(farBend, f[0], f[2]);  // 3.0.24-beta.78
                const float w[3] = {f[0] * sign[0], (f[1] + drop) * sign[1], f[2] * sign[2]};
                own_ground::toView(view, w, &seen[size_t(v) * 3]);
            }
            // a corner of ours: its place on the screen, its colour, its fog, its texture's coordinates
            const auto corner = [&](const float at[3], uint32_t colour, float u, float v, own_ground::Tl1& t) {
                own_ground::Tl2 placed;
                if (!own_ground::placeView(p, at, placed)) return false;
                t.x = placed.x, t.y = placed.y, t.z = placed.z, t.rhw = placed.rhw;
                t.diffuse = colour;
                t.specular = fogged ? o.shading.specularAt(at[2]) : plain;
                t.u = u, t.v = v;
                return true;
            };
            for (uint32_t i = bt.firstIndex; i + 3 <= bt.firstIndex + bt.indexCount; i += 3) {
                const uint32_t lv[3] = {mesh.indices[i], mesh.indices[i + 1], mesh.indices[i + 2]};
                const float zd[3] = {seen[size_t(lv[0]) * 3 + 2], seen[size_t(lv[1]) * 3 + 2],
                                     seen[size_t(lv[2]) * 3 + 2]};
                const float least = std::min(zd[0], std::min(zd[1], zd[2]));
                const float most = std::max(zd[0], std::max(zd[1], zd[2]));
                if (most < start) continue;  // the game's own
                // all of it past its start, one side of the squeeze: its corners as they are
                if (least >= start && (least >= squeeze || most < squeeze)) {
                    if (pd.verts.size() + 3 > 65535) {
                        finish(tex);
                        putAt.assign(bt.vertexCount, -1);
                    }
                    for (int k = 0; k < 3; ++k) {
                        if (putAt[lv[k]] < 0) {
                            const terrain::Vertex& mv = mesh.vertices[bt.firstVertex + lv[k]];
                            own_ground::Tl1 t{};
                            corner(&seen[size_t(lv[k]) * 3],
                                   shaded(o.learning.colourOf(bt.firstVertex + lv[k]), mv.pos), mv.uv[0], mv.uv[1], t);
                            putAt[lv[k]] = int32_t(pd.verts.size());
                            pd.verts.push_back(t);
                        }
                        pd.idx.push_back(uint16_t(putAt[lv[k]]));
                    }
                    ++part.drawn;
                    continue;
                }
                // across where it begins or the squeeze: its pieces past its start (own_ground::cutByDepths), their
                // corners made anew
                own_ground::DepthPiece pieces[own_ground::kMostDepthPieces];
                const int made = own_ground::cutByDepths(zd, cuts, cutCount, pieces);
                for (int pc = 0; pc < made; ++pc) {
                    const own_ground::DepthPiece& piece = pieces[pc];
                    const int corners = piece.corners;
                    if (piece.band < 1 || corners < 3) continue;
                    if (pd.verts.size() + size_t(corners) > 65535) {
                        finish(tex);
                        putAt.assign(bt.vertexCount, -1);
                    }
                    const size_t base = pd.verts.size();
                    bool ok = true;
                    for (int q = 0; q < corners && ok; ++q) {
                        float at[3] = {0, 0, 0}, u = 0.0f, v = 0.0f, ch[4] = {0, 0, 0, 0};
                        for (int k = 0; k < 3; ++k) {
                            const terrain::Vertex& mv = mesh.vertices[bt.firstVertex + lv[k]];
                            const uint32_t c = shaded(o.learning.colourOf(bt.firstVertex + lv[k]), mv.pos);
                            const float* s = &seen[size_t(lv[k]) * 3];
                            for (int a = 0; a < 3; ++a) at[a] += piece.share[q][k] * s[a];
                            u += piece.share[q][k] * mv.uv[0];
                            v += piece.share[q][k] * mv.uv[1];
                            for (int n = 0; n < 4; ++n) ch[n] += piece.share[q][k] * float((c >> (n * 8)) & 0xFF);
                        }
                        uint32_t colour = 0;
                        for (int n = 0; n < 4; ++n)
                            colour |= uint32_t(std::clamp(int(ch[n] + 0.5f), 0, 255)) << (n * 8);
                        own_ground::Tl1 t{};
                        ok = corner(at, colour, u, v, t);
                        pd.verts.push_back(t);
                    }
                    if (!ok) {
                        pd.verts.resize(base);
                        continue;
                    }
                    for (int q = 1; q + 1 < corners; ++q) {  // a fan round the first corner
                        pd.idx.push_back(uint16_t(base));
                        pd.idx.push_back(uint16_t(base + size_t(q)));
                        pd.idx.push_back(uint16_t(base + size_t(q) + 1));
                        ++part.drawn;
                    }
                }
            }
        }
    };
    const size_t jobs = std::min(inView.size(), kModelJobs);
    if (o.modelJobs.size() < jobs) o.modelJobs.resize(jobs);
    parallelChunks(jobs, [&](size_t job) {
        OwnState::ModelJob& out = o.modelJobs[job];
        out.drawn = out.fullCount = 0;
        if (out.pending.size() != textureCount) out.pending.resize(textureCount);
        for (OwnState::ModelPending& pd : out.pending) pd.verts.clear(), pd.idx.clear();
        const size_t first = inView.size() * job / jobs, last = inView.size() * (job + 1) / jobs;
        for (size_t s = first; s < last; ++s) doChunk(out, inView[s]);
    });
    // into the draws by texture, the jobs' pieces in their order (a draw 65535 corners at most)
    for (size_t t = 0; t < textureCount; ++t) {
        OwnState::ModelPending& into = o.modelPending[t];
        const auto add = [&](const OwnState::ModelPending& piece) {
            if (piece.idx.empty()) return;
            if (into.verts.size() + piece.verts.size() > 65535) emit(t);
            const size_t base = into.verts.size();
            into.verts.insert(into.verts.end(), piece.verts.begin(), piece.verts.end());
            for (const uint16_t i : piece.idx) into.idx.push_back(uint16_t(base + i));
        };
        for (size_t job = 0; job < jobs; ++job) {
            const OwnState::ModelJob& out = o.modelJobs[job];
            for (size_t f = 0; f < out.fullCount; ++f)
                if (out.full[f].texture == t) add(out.full[f].piece);
            add(out.pending[t]);
        }
        emit(t);
    }
    for (size_t job = 0; job < jobs; ++job) o.modelsDrawn += o.modelJobs[job].drawn;
}

// 3.0.4-beta.20: a quad of the game's own water (on a map of lava, of lava: core/water.hpp) - its picture, the
// picture's state and its colour noted for the own water past the far plane; true when it is one
bool Renderer::Impl::noteOwnWater(const FrameRecord& rec, const DrawCmd& d) {
    OwnState& o = ownState;
    const OwnGround* g = mapWorld.ownGround();
    if (!g || g->serial != o.serial || g->water.chunks.empty()) return false;
    const std::vector<uint8_t>& vb = rec.vertexBytes();
    const size_t stride = FrameRecord::stride(d.fvf);
    if (d.vertexOffset + 4 * stride > vb.size()) return false;
    const uint8_t* at = vb.data() + d.vertexOffset;
    const bool strip = d.primitive == d3d7::PT_TRIANGLESTRIP;
    // 3.0.24-beta.78: or the driver's gathering of them (its first)
    if (!(g->waterType == 4 ? water::isLavaCells(at, stride, d.vertexCount, d.indexCount, strip)
                            : water::isWaterCells(at, stride, d.vertexCount, d.indexCount, strip)))
        return false;
    o.waterTexture = d.texture[0];
    o.waterGame = true;
    std::memcpy(&o.waterColour, at + 16, sizeof o.waterColour);  // its first corner's diffuse (lava: the map's light)
    o.waterLike = rec.states()[d.state];
    o.waterLikeKnown = true;
    // 3.0.4-beta.23 (R-W7A5XC): its waves' phase from its corners' heights (core/water.hpp wavePhaseOf) - the far
    // water lifted alike meets it without a line
    if (g->waveHeight != 0.0f && viewToWorldValid) {
        const camera::Projection p = camera::projectionFor(gameWidth, gameHeight);
        const float* m = viewToWorld;
        const map::Axes axes = mapWorld.axes().known() ? mapWorld.axes() : map::Axes{1, 1, 1};
        int gx[4], gy[4];
        float h[4];
        bool seen = true;
        for (int k = 0; k < 4 && seen; ++k) {
            float v[4];
            std::memcpy(v, at + size_t(k) * stride, sizeof v);
            seen = v[3] > 0.0f;
            const float vz = 1.0f / v[3], vx = (v[0] - p.cx) * vz / p.f0, vy = (v[1] - p.cy) * vz / p.f1;
            const float x = (vx * m[0] + vy * m[3] + vz * m[6] + m[9]) * float(axes.x);
            h[k] = (vx * m[1] + vy * m[4] + vz * m[7] + m[10]) * float(axes.y);
            const float z = (vx * m[2] + vy * m[5] + vz * m[8] + m[11]) * float(axes.z);
            gx[k] = int(std::lround(x / g->zoom + float(g->width) / 2.0f));
            gy[k] = int(std::lround(z / g->zoom + float(g->height) / 2.0f));
        }
        if (seen) {
            o.wavePhase = water::wavePhaseOf(gx, gy, h, 4, g->wavePitch, g->waterLevel, g->waveHeight);
            o.wavePhaseKnown = true;
            o.wavePhaseAt = GetTickCount64();
        }
    }
    return true;
}

// 3.0.4-beta.24: the record's first quad of the game's own water (or lava) from draw `from` on, noted as above - the
// far water drawn at the start of the game's sorted list, before the quad itself comes
void Renderer::Impl::noteOwnWaterAhead(const FrameRecord& rec, size_t from) {
    const std::vector<DrawCmd>& draws = rec.draws();
    for (size_t k = from; k < draws.size() && k < from + 20000; ++k) {
        const DrawCmd& d = draws[k];
        const DrawSetup& s = rec.states()[d.state];
        if (s.ui) return;  // the world's draws end
        // 3.0.25-beta.34 (hugel's sea past its edge bare after «Своя земля» was switched with the camera on the open
        // sea): a run of its cells too - the driver has gathered the game's water into runs since 3.0.24-beta.78, and a
        // cell alone was looked for: the game's water never noted, the far water in its models' state alone - none
        // drawn till a model of the game's was seen after the own ground was made again
        if (d.fvf == d3d7::FVF_TL1 && water::cellsShaped(d.vertexCount, d.indexCount) && s.blend &&
            s.srcBlend == d3d7::BLEND_SRCALPHA && s.dstBlend == d3d7::BLEND_INVSRCALPHA && noteOwnWater(rec, d))
            return;
    }
}

// 3.0.4-beta.20 (the user chose «Своя земля везде»): the map's water past the game's far plane - the game lays its
// water a quad a cell with its ground (0x4e59d0), none past its far plane, and the own ground showed the bed bare
// there (460 of the client's 921 maps have water, 3 lava). The parts of the quads past it (own_ground::pastDepth, as
// the far models'), in the game's own water picture, state and colour, drawn as the game's water is drawn (the modern
// water's shaders by ownWater; its copy of the world taken here - after the characters, as before)
bool Renderer::Impl::drawOwnWater() {
    OwnState& o = ownState;
    o.waterDrawn = true;
    o.seaPast = false;  // 3.0.27-beta.51
    const OwnGround* g = mapWorld.ownGround();
    if (!g || g->serial != o.serial || g->water.chunks.empty()) return true;
    if (g->nearOnly && !nearRingDrawn()) return true;  // 3.0.24-beta.62: the ring alone not shown - none of it
    // its picture: the game's own water's this picture (the far water then the same as the near), else the map's own
    // copy of the one the game would show now (a picture every waterAnim ticks of 16 ms, FUN_004e3b80), else the last
    // of the game's; its state the game's water's, else its models' made the water's (texture by diffuse, blended)
    uint32_t texture = o.waterGame ? o.waterTexture : 0;
    if (!texture && !o.waterIds.empty() && o.up) {
        const uint64_t tick = GetTickCount64() / 16 / uint64_t(std::max(g->waterAnim, 1));
        texture = o.waterIds[size_t(tick % o.waterIds.size())];
    }
    if (!texture) texture = o.waterTexture;
    if (!o.waterLikeKnown && modelStateKnown()) {
        DrawSetup& w = o.waterLike;
        w = modelState();
        w.blend = true;
        w.srcBlend = d3d7::BLEND_SRCALPHA;
        w.dstBlend = d3d7::BLEND_INVSRCALPHA;
        w.zWrite = w.alphaTest = w.colorKey = false;
        w.stage[0].colorOp = w.stage[0].alphaOp = d3d7::TOP_MODULATE;
        w.stage[0].colorArg1 = w.stage[0].alphaArg1 = d3d7::TA_TEXTURE;
        w.stage[0].colorArg2 = w.stage[0].alphaArg2 = d3d7::TA_DIFFUSE;
        w.stage[1] = StageSetup{};
        o.waterLikeKnown = true;
    }
    if (!texture || !o.waterLikeKnown || !textures.count(texture)) {
        if (!o.waterWaitLogged)
            LOG_INFO("own ground: %s's far %s waits for its picture (%zu of the map's own)", g->map.c_str(),
                     g->waterType == 4 ? "lava" : "water", o.waterIds.size());
        o.waterWaitLogged = true;
        return true;
    }
    own_ground::View view;
    if (!own_ground::viewOf(viewToWorld, view)) return true;
    crumb("own water");
    const camera::Projection p = camera::projectionFor(gameWidth, gameHeight);
    // 3.0.4-beta.22: where the own ground's depth is squeezed; 3.0.24-beta.62: with the near ring drawn from the 3D
    // view's sight on - the game draws its world to it alone (trees went missing between it and the far plane);
    // 3.0.24-beta.156: a map with no ring's far reach as well
    const float from = farReachDrawn() ? std::min(own_ground::ownFrom(p), camera::sightNow()) : own_ground::ownFrom(p);
    const map::Axes axes = mapWorld.axes().known() ? mapWorld.axes() : map::Axes{1, 1, 1};
    const float sign[3] = {float(axes.x), float(axes.y), float(axes.z)};
    const bool fogged = o.shading.fogged();
    const uint32_t plain = o.shading.specularAt(0.0f);
    // lava's colour the map's light as the game's lava quads have it (not seen yet: white, opaque)
    const uint32_t colour = g->waterType != 4 ? water::kDiffuse : o.waterColour ? o.waterColour : 0xFFFFFFFFu;
    DrawSetup st = o.waterLike;
    st.cull = d3d7::CULL_NONE;  // the axes may turn the quads over
    // 3.0.24-beta.62: the neighbours' water joined into rectangles - its picture repeated past 1 (the game's own lies
    // within 0-1: alike either way)
    st.stage[0].addressU = st.stage[0].addressV = d3d7::TADDRESS_WRAP;
    // 3.0.4-beta.23: the waves' phase now - the game's of this picture, else on from the last seen at its pace
    int phase = o.wavePhaseKnown ? o.wavePhase : 0;
    if (o.wavePhaseKnown && !o.waterGame)
        phase = water::phaseAfter(o.wavePhase, g->waveSpeed, int((GetTickCount64() - o.wavePhaseAt) / 16));
    const terrain::Mesh& mesh = g->water;
    // 3.0.24-beta.129 (the owner's «делай 1-5», 1; [view3d] one_sea): in the 3D view our water whole from the camera
    // on, joined into rectangles and flat (terrain::waterFlat), the neighbours' and the sea round the map flat with it
    // - one sea: the game's waves no longer dip under a flat one (R-K425VA «полосы в воде»: a dashed dark slit along
    // the map's edge), and the game's quads of it left out (draw(): a draw a cell)
    // 3.0.27-beta.45 (alberta's docks): in the game's own view with the neighbours drawn too, where the sea goes on
    // past our edge - a frame flat beside the game's waves left the same dashed slit along it; else its water the
    // game's
    const bool seaPast = nearring::seaPastInView(camera::wideView(), mapOutdoors, nearRingDrawn()) &&
                         g->seaFrame.size() >= 9 && effects.hidePart != 5;
    const bool oneSea = (camera::wideView() || seaPast) && effects.oneSea && !g->waterFlat.chunks.empty() &&
                        g->waterType != 4;
    o.oneSea = oneSea;
    o.seaPast = seaPast && g->waterType != 4;
    if (o.seaPast && o.seaRimOf != g->serial)  // 3.0.27-beta.52: for the night over it (night_ps)
        o.seaRimOf = g->serial, o.seaRim = own_ground::seaRimOf(g->seaFrame);
    // 3.0.24-beta.134: one sea leaves the game's own water quads out, and with them noteWaterLevel - the mirror's plane
    // stayed the corner of whichever quad came first on the map, before its file was read (R-DBYJYP's gef_fild07: 21
    // for its water at 20 - the world in it a unit low); our flat water's own level instead
    if (oneSea) {
        waterLevel = g->waterLevel * sign[1];
        // 3.0.25-beta.11: and the grass's and the snow's line (waterTop) - flat, its level; until now the last map's
        // stayed when a map was come to in the 3D view (noteWaterLevel alone set it)
        waterTop = waterLevelKnown ? std::min(waterTop, waterLevel) : waterLevel;
        waterLevelKnown = true;
    }
    const terrain::Mesh& ours = oneSea ? g->waterFlat : mesh;
    const size_t oursCount = oneSea ? ours.chunks.size() : std::min(g->nearWaterFrom, mesh.chunks.size());
    const float mostDepth = ownMostDepth();  // .21, .24; 3.0.24-beta.61: the near ring
    const float squeeze = own_ground::ownFrom(p);  // 3.0.24-beta.62: no piece across it (own_ground::pastCuts)
    // 3.0.27-beta.74 (F179: 0.84 ms a picture of the renderer's thread in Prontera with the maps round it while the
    // character stood still): the triangles made anew only when something they are made of changed - the camera and the
    // picture's size, the far land's bend, the fog (told as the own ground's record tells it), the waves at the corners
    // (one sea has none), the switches; else the last ones again, in the picture of the water's row due now
    const bool sameMade = o.waterMade.begin()
                              .with(o.serial).with(viewToWorld).with(gameWidth).with(gameHeight)
                              .with(p.f0).with(p.f1).with(p.cx).with(p.cy).with(p.nearZ).with(p.farZ)
                              .with(from).with(mostDepth).with(squeeze).with(sign)
                              .with(farBend.eye).with(farBend.from).with(farBend.k).with(farBend.horizon)
                              .with(fogged).with(plain).with(o.shading.specularAt(100.0f))
                              .with(o.shading.specularAt(1000.0f)).with(colour)
                              .with(oneSea).with(oneSea ? 0 : phase).with(seaPast).with(effects.hidePart)
                              .same();
    if (sameMade && o.waterWhole && o.waterRec.states().size() == 1 && o.waterRec.states()[0] == st) {
        o.waterRec.retexture(texture);
        return drawOwnWaterMade(*g);
    }
    ++o.waterAnew;
    o.waterWhole = false;  // no memory in the middle of it: made again
    o.waterRec.reset();
    const uint32_t state = o.waterRec.addState(st);
    o.waterVerts.clear();
    o.waterIdx.clear();
    size_t triangles = 0;
    const auto emit = [&] {
        if (!o.waterIdx.empty()) {
            DrawCmd cmd;
            cmd.state = state;
            cmd.texture[0] = texture;
            cmd.primitive = d3d7::PT_TRIANGLELIST;
            cmd.fvf = d3d7::FVF_TL1;
            o.waterRec.draw(cmd, o.waterVerts.data(), uint32_t(o.waterVerts.size()), o.waterIdx.data(),
                            uint32_t(o.waterIdx.size()));
        }
        o.waterVerts.clear();
        o.waterIdx.clear();
    };
    // 3.0.24-beta.77 (R-EE2R7D: the own water 1.08 ms a picture): the chunks in view found first, their triangles made
    // on the own ground's threads (a job a run of them, in their order), then put into the draws in that order
    std::vector<OwnState::WaterSeen>& inView = o.waterInView;
    inView.clear();
    const size_t oursThenTheirs = oursCount + (mesh.chunks.size() - std::min(g->nearWaterFrom, mesh.chunks.size()));
    for (size_t n = 0; n < oursThenTheirs; ++n) {
        // 3.0.24-beta.129: ours first (joined in one sea), then the neighbours' of the water's own mesh
        const bool theirs = n >= oursCount;
        const terrain::Mesh& chunksOf = theirs ? mesh : ours;
        const size_t chunk = theirs ? g->nearWaterFrom + (n - oursCount) : n;
        const terrain::Chunk& box = chunksOf.chunks[chunk];
        // 3.0.24-beta.62: the neighbours' water (the near ring's, after ours) from just past the near plane - the
        // game lays none of it; ours from the far plane (or the sight). Theirs flat (rectangles of many cells:
        // nearring::waterOf), cut where the fog begins and ends too, as the sea's frame
        OwnState::WaterSeen s;
        s.mesh = &chunksOf;
        s.chunk = uint32_t(chunk);
        s.theirs = theirs;
        if (effects.hidePart == (s.theirs ? 3 : 4)) continue;  // 3.0.24-beta.96: [view3d] hide_part
        s.start = s.theirs || oneSea ? p.nearZ + 0.5f : from;  // 3.0.24-beta.129: one sea's ours from the camera too
        s.cutCount = own_ground::pastCuts(s.start, squeeze, s.cuts);
        if ((s.theirs || oneSea) && fogged && std::fabs(o.shading.fogB()) > 1e-6f)
            for (const float alpha : {255.0f, 0.0f}) {
                const float fogAt = (alpha - o.shading.fogA()) / o.shading.fogB();
                if (std::isfinite(fogAt) && fogAt > s.start + 1.0f && fogAt < 1.0e6f && s.cutCount < 4)
                    s.cuts[s.cutCount++] = fogAt;
            }
        for (int a = 1; a < s.cutCount; ++a)  // in order (the fog's after the first: past its start)
            for (int b = a; b > 0 && s.cuts[b] < s.cuts[b - 1]; --b) std::swap(s.cuts[b], s.cuts[b - 1]);
        float flo[3] = {box.lo[0], box.lo[1], box.lo[2]}, fhi[3] = {box.hi[0], box.hi[1], box.hi[2]};
        own_ground::bendBox(farBend, flo, fhi);  // 3.0.24-beta.78: grown down by the bend
        float lo[3], hi[3];
        for (int a = 0; a < 3; ++a) {
            lo[a] = std::min(flo[a] * sign[a], fhi[a] * sign[a]);
            hi[a] = std::max(flo[a] * sign[a], fhi[a] * sign[a]);
        }
        float nearest = 0.0f, farthest = 0.0f;
        if (!own_ground::boxInView(view, p, gameWidth, gameHeight, lo, hi, mostDepth, nearest, &farthest) ||
            farthest < s.start)
            continue;  // none of it past where it begins: the game's own
        inView.push_back(s);
    }
    // a job's piece with room for so many corners more
    const auto pieceFor = [](OwnState::WaterJob& job, size_t corners) -> OwnState::ModelPending& {
        if (job.used == 0 || job.pieces[job.used - 1].verts.size() + corners > 65535) {
            if (job.used == job.pieces.size()) job.pieces.emplace_back();
            job.pieces[job.used].verts.clear();
            job.pieces[job.used].idx.clear();
            ++job.used;
        }
        return job.pieces[job.used - 1];
    };
    const auto doChunk = [&](OwnState::WaterJob& job, const OwnState::WaterSeen& s) {
        const terrain::Mesh& mesh = *s.mesh;  // 3.0.24-beta.129: ours joined (one sea) or the water's own
        const terrain::Chunk& box = mesh.chunks[s.chunk];
        const terrain::Batch& bt = mesh.batches[box.firstBatch];
        for (uint32_t i = bt.firstIndex; i + 3 <= bt.firstIndex + bt.indexCount; i += 3) {
            const terrain::Vertex* tv[3];
            float c[3][3];
            for (int k = 0; k < 3; ++k) {
                tv[k] = &mesh.vertices[bt.firstVertex + mesh.indices[i + size_t(k)]];
                const int gx = int(std::lround(tv[k]->pos[0] / g->zoom + float(g->width) / 2.0f));
                const int gy = int(std::lround(tv[k]->pos[2] / g->zoom + float(g->height) / 2.0f));
                // its waves over its own level (3.0.24-beta.62: a neighbour's flat at its own, ours at the map's);
                // 3.0.24-beta.99 (a dashed slit along payon's river seam where the game's wave dipped by a flat
                // neighbour): a neighbour's corner on our outline waved as the game waves its own water there;
                // 3.0.24-beta.100: and inside it (the water over our healed lids, by the game's own)
                int ex = 0, ey = 0;
                const bool seam = s.theirs && own_ground::gridCorner(tv[k]->pos, g->zoom, g->width, g->height, ex, ey);
                // 3.0.24-beta.129: one sea flat all over - its waves on its face (water_ps), none by its corners
                const float y = oneSea || (s.theirs && !seam)
                                    ? tv[k]->pos[1]
                                    : water::waveAt(seam ? ex : gx, seam ? ey : gy, g->wavePitch, phase, tv[k]->pos[1],
                                                    g->waveHeight);
                const float drop = own_ground::bendDrop(farBend, tv[k]->pos[0], tv[k]->pos[2]);  // .24-b78
                const float w[3] = {tv[k]->pos[0] * sign[0], (y + drop) * sign[1], tv[k]->pos[2] * sign[2]};
                own_ground::toView(view, w, c[k]);
            }
            const float zd[3] = {c[0][2], c[1][2], c[2][2]};
            if (zd[0] < s.start && zd[1] < s.start && zd[2] < s.start) continue;  // the game's own
            // its pieces past its start, none across the squeeze (3.0.24-beta.62)
            own_ground::DepthPiece pieces[own_ground::kMostDepthPieces];
            const int made = own_ground::cutByDepths(zd, s.cuts, s.cutCount, pieces);
            for (int pc = 0; pc < made; ++pc) {
                const own_ground::DepthPiece& piece = pieces[pc];
                const int corners = piece.corners;
                if (piece.band < 1 || corners < 3) continue;
                OwnState::ModelPending& into = pieceFor(job, size_t(corners));
                const size_t base = into.verts.size();
                bool ok = true;
                for (int q = 0; q < corners && ok; ++q) {
                    float at[3] = {0, 0, 0}, u = 0.0f, v = 0.0f;
                    for (int k = 0; k < 3; ++k) {
                        for (int a = 0; a < 3; ++a) at[a] += piece.share[q][k] * c[k][a];
                        u += piece.share[q][k] * tv[k]->uv[0];
                        v += piece.share[q][k] * tv[k]->uv[1];
                    }
                    own_ground::Tl2 placed;
                    ok = own_ground::placeView(p, at, placed);
                    own_ground::Tl1 t{};
                    t.x = placed.x, t.y = placed.y, t.z = placed.z, t.rhw = placed.rhw;
                    t.diffuse = colour;
                    t.specular = fogged ? o.shading.specularAt(at[2]) : plain;
                    t.u = u, t.v = v;
                    into.verts.push_back(t);
                }
                if (!ok) {
                    into.verts.resize(base);
                    continue;
                }
                for (int q = 1; q + 1 < corners; ++q) {  // a fan round the first corner
                    into.idx.push_back(uint16_t(base));
                    into.idx.push_back(uint16_t(base + size_t(q)));
                    into.idx.push_back(uint16_t(base + size_t(q) + 1));
                    ++job.triangles;
                }
            }
        }
    };
    // 3.0.20-beta.31 (the owner's «6,7,8,9», 6 and 7): in the 3D view the sea past the map's wet edges
    // (outskirts::seaFrame, four quads round the map) at every depth - the game has none there: each triangle cut at
    // the near plane, then where the depth is squeezed (one depth each piece, as the own ground's); its picture every
    // four cells, as the game's water's
    // 3.0.27-beta.45: and in the game's own view with the neighbours drawn (seaPast)
    const std::vector<float>& frame = g->seaFrame;
    const float tile = 1.0f / (4.0f * g->zoom);
    // 3.0.27-beta.43: on from our water's picture (a tile every four of our cells from the map's corner), not from
    // the map's middle - half a tile off where half the map is no multiple of four
    const float phaseU = float(g->width) * 0.125f, phaseV = float(g->height) * 0.125f;
    // the depths its triangles are cut at, ascending: where the depth is squeezed, where the fog begins and ends
    float seaCuts[own_ground::kMostDepthCuts] = {squeeze, 0.0f, 0.0f, 0.0f};  // .62: not `from` (the sight)
    int seaCutCount = 1;
    // 3.0.27-beta.58 (own_ground::seaBlocksOf): its squares in view alone, on the same threads
    std::vector<uint32_t>& seaInView = o.seaInView;
    seaInView.clear();
    if (seaPast) {
        if (fogged && std::fabs(o.shading.fogB()) > 1e-6f)
            for (const float alpha : {255.0f, 0.0f}) {
                const float at = (alpha - o.shading.fogA()) / o.shading.fogB();
                if (std::isfinite(at) && at > p.nearZ + 1.0f && at < 1.0e6f) seaCuts[seaCutCount++] = at;
            }
        for (int a = 1; a < seaCutCount; ++a)  // three at most: put in order by hand
            for (int b = a; b > 0 && seaCuts[b] < seaCuts[b - 1]; --b) std::swap(seaCuts[b], seaCuts[b - 1]);
        for (size_t k = 0; k < g->seaBlocks.size(); ++k) {
            const own_ground::SeaBlock& block = g->seaBlocks[k];
            float flo[3] = {block.lo[0], block.lo[1], block.lo[2]}, fhi[3] = {block.hi[0], block.hi[1], block.hi[2]};
            own_ground::bendBox(farBend, flo, fhi);
            float lo[3], hi[3], nearest = 0.0f;
            for (int a = 0; a < 3; ++a) {
                lo[a] = std::min(flo[a] * sign[a], fhi[a] * sign[a]);
                hi[a] = std::max(flo[a] * sign[a], fhi[a] * sign[a]);
            }
            if (own_ground::boxInView(view, p, gameWidth, gameHeight, lo, hi, 1e30f, nearest))
                seaInView.push_back(uint32_t(k));
        }
    }
    const own_ground::Screen screen = own_ground::screenOf(p, gameWidth, gameHeight);
    const auto doSea = [&](OwnState::WaterJob& job, const own_ground::SeaBlock& block) {
        for (size_t t = size_t(block.first) * 9; t < (size_t(block.first) + block.count) * 9; t += 9) {
            float c[3][3], f[3][3];
            for (int k = 0; k < 3; ++k) {
                for (int a = 0; a < 3; ++a) f[k][a] = frame[t + size_t(k) * 3 + size_t(a)];
                own_ground::bendPlace(farBend, f[k]);  // 3.0.24-beta.78 (the frame in tiles: outskirts::kSeaTile)
                const float w[3] = {f[k][0] * sign[0], f[k][1] * sign[1], f[k][2] * sign[2]};
                own_ground::toView(view, w, c[k]);
            }
            if (own_ground::offScreen(screen, c)) continue;
            const float zd[3] = {c[0][2], c[1][2], c[2][2]};
            float front[4][3];
            const int n = own_ground::pastDepth(zd, p.nearZ + 0.5f, front);  // the part in front of the near plane
            for (int fan = 1; fan + 1 < n; ++fan) {
                const float* shares[3] = {front[0], front[fan], front[fan + 1]};
                float pc[3][3], pf[3][3];
                for (int k = 0; k < 3; ++k)
                    for (int a = 0; a < 3; ++a) {
                        pc[k][a] = shares[k][0] * c[0][a] + shares[k][1] * c[1][a] + shares[k][2] * c[2][a];
                        pf[k][a] = shares[k][0] * f[0][a] + shares[k][1] * f[1][a] + shares[k][2] * f[2][a];
                    }
                const float pz[3] = {pc[0][2], pc[1][2], pc[2][2]};
                // 3.0.20-beta.42 (the audit): cut where the depth is squeezed and where the fog's line begins and
                // ends too - across so large a triangle the fog went straight between its corners' clamped ends
                own_ground::DepthPiece pieces[own_ground::kMostDepthPieces];
                const int made = own_ground::cutByDepths(pz, seaCuts, seaCutCount, pieces);
                for (int piece = 0; piece < made; ++piece) {
                    const own_ground::DepthPiece& part = pieces[piece];
                    const int m = part.corners;
                    if (m < 3) continue;
                    OwnState::ModelPending& into = pieceFor(job, size_t(m));
                    const size_t base = into.verts.size();
                    bool ok = true;
                    for (int q = 0; q < m && ok; ++q) {
                        float at[3] = {0, 0, 0}, place[3] = {0, 0, 0};
                        for (int k = 0; k < 3; ++k)
                            for (int a = 0; a < 3; ++a) {
                                at[a] += part.share[q][k] * pc[k][a];
                                place[a] += part.share[q][k] * pf[k][a];
                            }
                        own_ground::Tl2 placed;
                        ok = own_ground::placeView(p, at, placed);
                        own_ground::Tl1 v{};
                        v.x = placed.x, v.y = placed.y, v.z = placed.z, v.rhw = placed.rhw;
                        v.diffuse = colour;
                        v.specular = fogged ? o.shading.specularAt(at[2]) : plain;
                        v.u = place[0] * tile + phaseU, v.v = place[2] * tile + phaseV;
                        into.verts.push_back(v);
                    }
                    if (!ok) {
                        into.verts.resize(base);
                        continue;
                    }
                    for (int q = 1; q + 1 < m; ++q) {
                        into.idx.push_back(uint16_t(base));
                        into.idx.push_back(uint16_t(base + size_t(q)));
                        into.idx.push_back(uint16_t(base + size_t(q) + 1));
                        ++job.triangles;
                    }
                }
            }
        }
    };
    const size_t water = inView.size(), all = water + seaInView.size();  // the sea's after the maps' own
    const size_t jobs = std::min(all, kModelJobs);
    if (o.waterJobs.size() < jobs) o.waterJobs.resize(jobs);
    parallelChunks(jobs, [&](size_t job) {
        OwnState::WaterJob& out = o.waterJobs[job];
        out.used = out.triangles = 0;
        for (size_t s = all * job / jobs, last = all * (job + 1) / jobs; s < last; ++s)
            if (s < water)
                doChunk(out, inView[s]);
            else
                doSea(out, g->seaBlocks[seaInView[s - water]]);
    });
    for (size_t job = 0; job < jobs; ++job) {  // into the draws in the chunks' order (a draw 65535 corners at most)
        const OwnState::WaterJob& out = o.waterJobs[job];
        for (size_t k = 0; k < out.used; ++k) {
            const OwnState::ModelPending& piece = out.pieces[k];
            if (piece.idx.empty()) continue;
            if (o.waterVerts.size() + piece.verts.size() > 65535) emit();
            const size_t base = o.waterVerts.size();
            o.waterVerts.insert(o.waterVerts.end(), piece.verts.begin(), piece.verts.end());
            for (const uint16_t i : piece.idx) o.waterIdx.push_back(uint16_t(base + i));
        }
        triangles += out.triangles;
    }
    emit();
    o.waterWhole = true;
    o.waterTriangles = triangles;
    o.waterMost = std::max(o.waterMost, triangles);
    return drawOwnWaterMade(*g);
}

// 3.0.27-beta.74: the record of drawOwnWater, made this picture or before it; false: lost
bool Renderer::Impl::drawOwnWaterMade(const OwnGround& g) {
    OwnState& o = ownState;
    if (++o.waterFrames == 600)  // 3.0.25-beta.34: and whose picture and state
        LOG_INFO("own ground: %s's far %s - %zu triangles past the far plane in the last picture, %zu at most; %s",
                 g.map.c_str(), g.waterType == 4 ? "lava" : "water", o.waterTriangles, o.waterMost,
                 o.waterGame ? "the game's water's picture and state (its cells seen)"
                             : "its own picture (none of the game's water seen)");
    if (o.waterRec.draws().empty()) return true;
    flushDraws();  // the game's draws gathered so far are of its own vertices, uploaded before these
    prepareGeometry(o.waterRec);
    if (vertexBase) {
        ownPass = true;
        ownWater = g.waterType == 4 ? 2 : 1;
        for (const DrawCmd& cmd : o.waterRec.draws()) draw(o.waterRec, cmd);
        ownWater = 0;
        ownPass = false;
    }
    geometryList = 0;  // the game's record's vertices go up again with its next draw
    return !lost;
}

// 3.0.20-beta.23 (the owner's «берем», item 1 - «Своя земля» on the card): the map's own ground made on the card - a
// default heap's buffer of its Layout, its vertices and their blends put up kGroundPiece a picture through this list
// (the upload ring's room), its colours sent a chunk at a time as they are made (sendGroundColours); true once all of
// it is up. A buffer the card cannot make: the processor's way from then on
// 3.0.27-beta.69: in parts - putUpWorld puts its pieces up before the ground is shown, as many a picture as there is
// time for; here a piece a picture when the card's way is turned on over a ground already shown
bool Renderer::Impl::ensureGroundCard(const OwnGround& g) {
    if (!groundOnCard() || !open || !beginGroundCard(g)) return false;
    return groundCardUp >= groundLayout.all || (putGroundPiece(g) && groundCardUp >= groundLayout.all);
}

// The card's buffer for g's ground, made once; false: none
bool Renderer::Impl::beginGroundCard(const OwnGround& g) {
    namespace card = own_ground::card;
    if (groundCardSerial != g.serial) {
        if (groundCard) discard(groundCard);  // the card may still read the last map's: let go with its list
        groundCard = nullptr;
        groundCardSerial = g.serial;
        groundCardUp = 0;
        groundCardPieces = 0;
        groundLayout = card::layoutOf(card::Meshes{&g.mesh, &g.distant, &g.outskirts});
        groundCardFresh[0].assign(g.mesh.chunks.size(), 0);
        groundCardFresh[1].assign(g.distant.chunks.size(), 0);
        groundCardFresh[2].assign(g.outskirts.chunks.size(), 0);  // 3.0.20-beta.30
        if (!groundLayout.all) return false;
        D3D12_HEAP_PROPERTIES heap{};
        heap.Type = D3D12_HEAP_TYPE_DEFAULT;
        D3D12_RESOURCE_DESC desc{};
        desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        desc.Width = UINT64(groundLayout.size()) * 16;
        desc.Height = 1;
        desc.DepthOrArraySize = 1;
        desc.MipLevels = 1;
        desc.Format = DXGI_FORMAT_UNKNOWN;
        desc.SampleDesc.Count = 1;
        desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        const HRESULT hr =
            device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_COPY_DEST,
                                            nullptr, __uuidof(ID3D12Resource), reinterpret_cast<void**>(&groundCard));
        if (groundCardSrv == kNoSrv) groundCardSrv = allocSrv();
        if (FAILED(hr) || !groundCard || groundCardSrv == kNoSrv) {
            LOG_ERROR("own ground: no buffer on the card for %s's %u vertices (0x%08lX) - placed by the processor from "
                      "now on",
                      g.map.c_str(), groundLayout.all, static_cast<unsigned long>(hr));
            if (groundCard) groundCard->Release();
            groundCard = nullptr;
            groundCardFailed = true;
            return false;
        }
        nameResource(groundCard, "own ground on the card");
        groundCardState = D3D12_RESOURCE_STATE_COPY_DEST;
        D3D12_SHADER_RESOURCE_VIEW_DESC v{};
        v.Format = DXGI_FORMAT_R32G32B32A32_UINT;
        v.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
        v.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        v.Buffer.NumElements = groundLayout.size();
        device->CreateShaderResourceView(groundCard, &v, cpuSrvHandle(groundCardSrv));
    }
    return groundCard != nullptr;
}

// The next piece of its vertices and their blends; false: no room for it
bool Renderer::Impl::putGroundPiece(const OwnGround& g) {
    namespace card = own_ground::card;
    const uint32_t first = groundCardUp, count = std::min(groundLayout.all - groundCardUp, kGroundPiece);
    const UINT64 vertexBytes = UINT64(count) * card::kVertexWords * 4;
    const Upload u = allocUpload(vertexBytes + UINT64(count) * 4, 16);
    if (!u.cpu) return false;
    uint32_t* words = reinterpret_cast<uint32_t*>(u.cpu);
    const card::Meshes meshes{&g.mesh, &g.distant, &g.outskirts};
    constexpr size_t kParts = 16;  // parallelChunks' helpers take 16 or more
    parallelChunks(kParts, [&](size_t part) {
        const uint32_t from = uint32_t(uint64_t(count) * part / kParts);
        const uint32_t to = uint32_t(uint64_t(count) * (part + 1) / kParts);
        card::vertexWords(meshes, first + from, to - from, words + size_t(from) * card::kVertexWords);
        card::blendWords(meshes, first + from, to - from, words + size_t(count) * card::kVertexWords + from);
    });
    flushDraws();  // the draws gathered so far before the copies' barriers
    transition(groundCard, groundCardState, D3D12_RESOURCE_STATE_COPY_DEST);
    list->CopyBufferRegion(groundCard, UINT64(groundCardUp) * card::kVertexWords * 4, slots[slot].upload, u.offset,
                           vertexBytes);
    list->CopyBufferRegion(groundCard, UINT64(groundLayout.blendsAt()) * 16 + UINT64(groundCardUp) * 4,
                           slots[slot].upload, u.offset + vertexBytes, UINT64(count) * 4);
    groundCardUp += count;
    ++groundCardPieces;
    if (groundCardUp < groundLayout.all) return true;
    LOG_INFO("own ground: %s on the card - %u vertices (%u of the smooth ground), %.1f MB, put up in %d piece(s); "
             "ground_vs puts them",
             g.map.c_str(), groundLayout.all, groundLayout.fine, double(groundLayout.size()) * 16.0 / 1048576.0,
             groundCardPieces);
    return true;
}

// 3.0.20-beta.23: a chunk's colours (OwnState::colours, made by ownColours) into the card's buffer
void Renderer::Impl::sendGroundColours(const OwnGround& g, int which, size_t chunk) {
    const terrain::Mesh& mesh = meshOf(g, which);
    if (!groundCard || chunk >= mesh.chunks.size() || chunk >= groundCardFresh[which].size()) return;
    const terrain::Chunk& ch = mesh.chunks[chunk];
    const std::vector<uint32_t>& colours = ownState.colours[which];
    if (!ch.vertexCount || size_t(ch.firstVertex) + ch.vertexCount > colours.size()) return;
    const UINT64 bytes = UINT64(ch.vertexCount) * 4;
    const Upload u = allocUpload(bytes, 16);
    if (!u.cpu) return;
    std::memcpy(u.cpu, colours.data() + ch.firstVertex, size_t(bytes));
    const uint32_t first = groundLayout.baseOf(which) + ch.firstVertex;
    transition(groundCard, groundCardState, D3D12_RESOURCE_STATE_COPY_DEST);
    list->CopyBufferRegion(groundCard, UINT64(groundLayout.coloursAt()) * 16 + UINT64(first) * 4, slots[slot].upload,
                           u.offset, bytes);
    groundCardFresh[which][chunk] = 1;
}

// 3.0.24-beta.77 (the owner: «делать» - the own world kept on the card): the map's models past the far plane made on
// the card - a default heap's buffer of own_ground_card's layout (the models its one mesh), their vertices put up
// kGroundPiece a picture, then their colours (own_models::Learning's, the leaves' tints as drawOwnModels tints them);
// the colours sent again when the learnt ones change (at most every kModelsColoursEvery pictures) or the tints'
// settings do. True once the vertices and the colours have gone up: drawn from it (the colours sent again meanwhile)
bool Renderer::Impl::ensureModelsCard(const OwnGround& g, const map::Axes& axes) {
    namespace card = own_ground::card;
    OwnState& o = ownState;
    if (!modelsOnCard() || !open || g.models.vertices.empty()) return false;
    const card::Meshes meshes{&g.models, nullptr, nullptr};
    if (modelsCardSerial != g.serial) {
        if (modelsCard) discard(modelsCard);  // the card may still read the last map's: let go with its list
        modelsCard = nullptr;
        modelsCardSerial = g.serial;
        modelsCardUp = modelsColoursUp = 0;
        modelsColoursReady = false;
        modelsTintKey = ~0ull;  // the leaves' shades the new map's
        modelsTintUpTo = 0;
        modelsCardPictures = 0;
        modelsLayout = card::layoutOf(meshes);
        if (!modelsLayout.all) return false;
        D3D12_HEAP_PROPERTIES heap{};
        heap.Type = D3D12_HEAP_TYPE_DEFAULT;
        D3D12_RESOURCE_DESC desc{};
        desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        desc.Width = UINT64(modelsLayout.size()) * 16;
        desc.Height = 1;
        desc.DepthOrArraySize = 1;
        desc.MipLevels = 1;
        desc.Format = DXGI_FORMAT_UNKNOWN;
        desc.SampleDesc.Count = 1;
        desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        const HRESULT hr =
            device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_COPY_DEST,
                                            nullptr, __uuidof(ID3D12Resource), reinterpret_cast<void**>(&modelsCard));
        if (modelsCardSrv == kNoSrv) modelsCardSrv = allocSrv();
        if (FAILED(hr) || !modelsCard || modelsCardSrv == kNoSrv) {
            LOG_ERROR("own models: no buffer on the card for %s's %u vertices (0x%08lX) - placed by the processor "
                      "from now on",
                      g.map.c_str(), modelsLayout.all, static_cast<unsigned long>(hr));
            if (modelsCard) modelsCard->Release();
            modelsCard = nullptr;
            modelsCardFailed = true;
            return false;
        }
        nameResource(modelsCard, "own models on the card");
        modelsCardState = D3D12_RESOURCE_STATE_COPY_DEST;
        D3D12_SHADER_RESOURCE_VIEW_DESC v{};
        v.Format = DXGI_FORMAT_R32G32B32A32_UINT;
        v.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
        v.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        v.Buffer.NumElements = modelsLayout.size();
        device->CreateShaderResourceView(modelsCard, &v, cpuSrvHandle(modelsCardSrv));
    }
    if (!modelsCard) return false;
    if (modelsCardUp < modelsLayout.all) {  // its vertices first
        const uint32_t count = std::min(modelsLayout.all - modelsCardUp, kGroundPiece);
        const UINT64 bytes = UINT64(count) * card::kVertexWords * 4;
        const Upload u = allocUpload(bytes, 16);
        if (!u.cpu) return false;
        card::vertexWords(meshes, modelsCardUp, count, reinterpret_cast<uint32_t*>(u.cpu));
        flushDraws();  // the draws gathered so far before the copies' barriers
        transition(modelsCard, modelsCardState, D3D12_RESOURCE_STATE_COPY_DEST);
        list->CopyBufferRegion(modelsCard, UINT64(modelsCardUp) * card::kVertexWords * 4, slots[slot].upload,
                               u.offset, bytes);
        modelsCardUp += count;
        ++modelsCardPictures;
        return false;
    }
    // then the colours, a piece a picture made on the own ground's threads right into the upload - a round of them
    // anew when the learnt ones change (at most every kModelsColoursEvery pictures) or the tints' settings do; the
    // leaves' shades (drawOwnModels' tints) worked out in the first round of their settings, kept for the next ones
    const bool tints = effects.treeTints;
    const trees::Season season = treeSeasonShown();
    const uint64_t key = (tints ? 1u : 0u) | uint64_t(uint8_t(season)) << 2 | uint64_t(axes.x < 0) << 10 |
                         uint64_t(axes.z < 0) << 11;
    ++modelsColoursSince;
    const bool again = modelsColoursUp >= modelsLayout.all &&
                       (key != modelsColoursKey ||
                        own_ground::modelsColoursDue(modelsColoursChanges, o.learning.changes(), modelsColoursSince));
    if (modelsColoursUp == 0 || again) {
        if (key != modelsTintKey) {  // the leaves' vertices (their textures' look), their shades to be worked out
            const terrain::Mesh& mesh = g.models;
            modelsLeaf.assign(mesh.vertices.size(), 0);
            modelsTint.assign(mesh.vertices.size(), 0u);
            for (const terrain::Batch& bt : mesh.batches) {
                const auto picture = bt.texture >= 0 && size_t(bt.texture) < o.modelIds.size()
                                         ? textures.find(o.modelIds[size_t(bt.texture)])
                                         : textures.end();
                if (!tints || picture == textures.end() || !picture->second.leafy) continue;
                const size_t last = std::min(size_t(bt.firstVertex) + bt.vertexCount, modelsLeaf.size());
                std::fill(modelsLeaf.begin() + std::min(size_t(bt.firstVertex), last), modelsLeaf.begin() + last,
                          uint8_t(1));
            }
            modelsTintKey = key;
            modelsTintUpTo = 0;
        }
        modelsColoursUp = 0;
        modelsColoursKey = key;
        modelsColoursChanges = o.learning.changes();
        modelsColoursSince = 0;
    }
    if (modelsColoursUp < modelsLayout.all) {
        const uint32_t first = modelsColoursUp, count = std::min(modelsLayout.all - first, kModelsColourPiece);
        const UINT64 bytes = UINT64(count) * 4;
        const Upload u = allocUpload(bytes, 16);
        if (!u.cpu) return modelsColoursReady;
        uint32_t* into = reinterpret_cast<uint32_t*>(u.cpu);
        const terrain::Mesh& mesh = g.models;
        const float sign[3] = {float(axes.x), float(axes.y), float(axes.z)};
        const bool shadesDue = first + count > modelsTintUpTo;  // this round the first of these settings
        constexpr size_t kParts = 32;  // parallelChunks' helpers take 16 or more
        parallelChunks(kParts, [&](size_t part) {
            const uint32_t from = first + uint32_t(uint64_t(count) * part / kParts);
            const uint32_t to = first + uint32_t(uint64_t(count) * (part + 1) / kParts);
            for (uint32_t v = from; v < to; ++v) {
                uint32_t colour = o.learning.colourOf(v);
                if (v < modelsLeaf.size() && modelsLeaf[v]) {
                    if (shadesDue && v >= modelsTintUpTo)
                        modelsTint[v] =
                            own_models::packShade(trees::shadeAt(mesh.vertices[v].pos[0] * sign[0],
                                                                 mesh.vertices[v].pos[2] * sign[2], season).tint);
                    colour = own_models::shaded(colour, modelsTint[v]);
                }
                into[v - first] = colour;
            }
        });
        if (shadesDue) modelsTintUpTo = first + count;
        flushDraws();
        transition(modelsCard, modelsCardState, D3D12_RESOURCE_STATE_COPY_DEST);
        list->CopyBufferRegion(modelsCard, UINT64(modelsLayout.coloursAt()) * 16 + UINT64(first) * 4,
                               slots[slot].upload, u.offset, bytes);
        modelsColoursUp += count;
        if (modelsColoursUp >= modelsLayout.all && !modelsColoursReady) {
            modelsColoursReady = true;
            LOG_INFO("own models: %s on the card - %u vertices, %.1f MB, put up in %d picture(s); ground_vs puts them",
                     g.map.c_str(), modelsLayout.all, double(modelsLayout.size()) * 16.0 / 1048576.0,
                     modelsCardPictures + 1);
        }
    }
    return modelsColoursReady;
}

}  // namespace uagfx::gpu
