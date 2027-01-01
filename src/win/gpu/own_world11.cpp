// 3.0.29-beta.27 (the owner 30.12: «переноси» - in the 3D view on Direct3D 11 the sea ended in a dark strip at the
// map's edge, no land and no neighbour maps past it): the world past the map's edges as Direct3D 12 draws it with
// «Своя земля» off (own_ground.cpp, its nearOnly) - the near ring's ground and models, the land and the sea past them,
// our own ground and models past the game's sight. Direct3D 11 draws in the game's own process: the maps round are read
// where its memory has the room (own_ground::ringRoom). The pictures, the ground's and the models' vertices are kept on
// the card (core/own_ground_card), a picture sends their numbers; ground_vs puts them. The water by the processor
// (own_sea.cpp, shared). Not here: «Своя земля» whole, the ships and airships, the sun's real shadows.
// 3.0.29-beta.63: under a roof the walls, the ceilings and the roofs of a map's rooms and caves (core/shells; its
// wallsOnly) the same way - until now its walls alone, flat, in one colour (3.0.23-beta.8)
#include <d3d11.h>

#include <algorithm>
#include <cmath>
#include <cstring>

#include "core/foliage.hpp"
#include "core/game_camera.hpp"
#include "core/ground_states.hpp"
#include "core/near_ring.hpp"
#include "core/town_windows.hpp"
#include "core/view3d.hpp"
#include "core/water.hpp"
#include "win/com_drop.hpp"
#include "win/gpu/renderer11.hpp"
#include "win/gpu/threads.hpp"
#include "win/log.hpp"
#include "win/qpc.hpp"

namespace uagfx::gpu {
namespace {

constexpr uint8_t kModelsLayer = 255;
constexpr uint64_t kKeptMs = 60000;       // the 3D view left: the world past the edges let go so long after
constexpr uint32_t kPiece = 32768;        // vertices put up at once
constexpr int kAtlasRows = 64;
constexpr double kPutMs = 3.0;            // a picture's time for what goes up
constexpr float kBendHorizon = 0.9f;      // as Direct3D 12's (impl.hpp)
constexpr float kFactorsJump = 0.1f;

using com::drop;

double msBetween(const LARGE_INTEGER& a, const LARGE_INTEGER& b) { return qpc::msOf(b.QuadPart - a.QuadPart); }

map::Axes axesOf(const MapWorld& w) { return w.axes().known() ? w.axes() : map::Axes{1, 1, 1}; }

}  // namespace

// By the settings, the card and the view: outdoors as Direct3D 12's nearOnlySet, under a roof as its ownWallsSet - the
// card putting the vertices ([effects] own_ground_card, Direct3D 11's level 11)
bool Renderer11::ownWorldAsked() const {
    if (!groundVs_ || !effects_.ownGroundCard || ownFailedMap_ == map_) return false;
    if (!outdoors_) return effects_.roomWalls3d && camera::wideView();
    return nearring::aloneInView(effects_.nearMaps, effects_.edgeLand, camera::wideView(), effects_.nearMapsNormal,
                                 true);
}

const OwnGround* Renderer11::ownShown() const {
    const OwnGround* g = mapWorld_.ownGround();
    return g && (g->nearOnly || g->wallsOnly) && own_.serial == g->serial && own_.groundUp && ownWorldAsked() ? g
                                                                                                             : nullptr;
}

// Before mapWorld_.poll() in present(): what is wanted of the maps read, what has been read taken and put up, a few
// megabytes a picture
void Renderer11::ownWorldFrame() {
    const uint64_t now = GetTickCount64();
    if (ownWorldAsked()) ownWantedAt_ = now;
    // left for a moment (a window, a look from above): kept, not read again when the view comes back
    const bool wanted = groundVs_ && effects_.ownGroundCard && ownWantedAt_ && now - ownWantedAt_ < kKeptMs &&
                        ownFailedMap_ != map_;
    MapWorld::Settings s = mapWorld_.settings();
    s.roomWalls = effects_.roomWalls3d;
    s.walls = wanted;
    s.outskirtsRelief = !effects_.skyPanorama;
    s.nearRing = wanted && effects_.nearMaps;
    s.landPast = wanted && effects_.edgeLand;
    s.easeSeams = effects_.easeSeams;
    s.realTowns = effects_.realTowns;
    s.seamsByPortals = effects_.seamsByPortals;
    s.farMaps = effects_.farMaps;
    s.worldSea = effects_.worldSea;
    s.farTextures = effects_.farTextures;
    s.inGame = wanted;
    mapWorld_.setSettings(s);
    mapWorld_.poll();
    const OwnGround* g = mapWorld_.ownGround();
    if (!g || !(g->nearOnly || g->wallsOnly)) {
        if (own_.serial) dropOwnWorld();
    } else {
        if (own_.serial != g->serial) {
            dropOwnWorld();
            OwnWorld11& o = own_;
            o.serial = g->serial;
            o.from = now;
            o.shading.reset(g->width, g->height, g->zoom);
            o.shading.setFile(g->cornersGame, g->cornersLand);  // the light the game gives its corners, by the file
            for (int k = 0; k < 3; ++k) {
                const terrain::Mesh& m = ownsea::meshOf(*g, k);
                o.colours[k].assign(m.vertices.size(), 0);
                o.fresh[k].assign(m.chunks.size(), 0);
            }
            o.ids.assign(g->textures.size(), 0);
            o.modelIds.assign(g->modelTextures.size(), 0);
            o.waterIds.assign(g->waterPictures.size(), 0);
            o.learning.reset(g->models, g->modelMiddles);
        }
        if (!own_.up) putUpOwnWorld(*g);
    }
    tellLeftOut();
}

void Renderer11::dropOwnWorld() {
    OwnWorld11& o = own_;
    flushBatch();
    for (const std::vector<uint32_t>* ids : {&o.ids, &o.modelIds, &o.waterIds})
        for (const uint32_t id : *ids)
            if (id) releaseTexture(id);
    if (o.atlas) releaseTexture(o.atlas);
    for (CardMesh11* m : {&o.ground, &o.models}) {
        drop(m->srv);
        drop(m->buffer);
    }
    const DrawSetup like = o.like;  // till the next one's ground is drawn: all the same but its fog
    const bool known = o.likeKnown;
    o = OwnWorld11{};
    o.like = like;
    o.likeKnown = known;
}

// A level of a picture of ours, its texture made with the first one; false: the card has no memory for it
bool Renderer11::putOwnLevel(const OwnGround::Picture& p, uint32_t& id, size_t level, bool looks) {
    if (level == 0) {
        id = 0;
        while (textures_.count(ownNextId_)) ++ownNextId_;
        if (ownNextId_ < 0xF0000000u) ownNextId_ = 0xF0000000u;
        if (!createTextureAs(ownNextId_, p.width, p.height, int(p.levels.size()))) return false;
        id = ownNextId_++;
    }
    const auto it = textures_.find(id);
    if (it == textures_.end()) return false;
    const int w = std::max(p.width >> level, 1), h = std::max(p.height >> level, 1);
    const uint32_t* px = p.levels[level].data();
    const D3D11_BOX box{0, 0, 0, UINT(w), UINT(h), 1};
    ctx_->UpdateSubresource(it->second.texture, UINT(level), &box, px, UINT(w) * 4, 0);
    if (level == 0) {
        Texture& t = it->second;
        ++t.sent0;
        t.sentWhole0 = true;
        uint32_t all = 0xFFFFFFFFu;
        for (size_t i = 0; i < size_t(w) * size_t(h); ++i) all &= px[i];
        t.transparent = (all >> 24) != 0xFF;
        if (looks) {  // the models' leaves: their tints, their look in the anime world
            t.leafy = foliage::leafyTexture(px, w, h, false);
            t.crown = foliage::animeLeaves(px, w, h, t.leafy, false);
            UploadCmd u;  // 3.0.29-beta.36: a next map's house too
            u.rect = Rect{0, 0, w, h};
            u.fullFrom = uint8_t(PixelFormat::A1R5G5B5);
            t.windows = townwin::ofUpload(u, px, w, h);
        }
    }
    return true;
}

bool Renderer11::makeCardMesh(CardMesh11& m, const own_ground::card::Meshes& meshes, const char* what) {
    m.layout = own_ground::card::layoutOf(meshes);
    m.up = 0;
    if (!m.layout.all) return true;  // nothing of it
    D3D11_BUFFER_DESC d{};
    d.ByteWidth = m.layout.size() * 16;
    d.Usage = D3D11_USAGE_DEFAULT;
    d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    HRESULT hr = m.layout.size() > (128u << 20) / 16 ? E_OUTOFMEMORY : device_->CreateBuffer(&d, nullptr, &m.buffer);
    if (SUCCEEDED(hr)) {
        D3D11_SHADER_RESOURCE_VIEW_DESC v{};
        v.Format = DXGI_FORMAT_R32G32B32A32_UINT;
        v.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
        v.Buffer.NumElements = m.layout.size();
        hr = device_->CreateShaderResourceView(m.buffer, &v, &m.srv);
    }
    if (SUCCEEDED(hr)) return true;
    LOG_ERROR("own ground: no buffer on the card for %s's %s, %u vertices (0x%08lX, Direct3D 11)", map_.c_str(), what,
              m.layout.all, static_cast<unsigned long>(hr));
    drop(m.srv);
    drop(m.buffer);
    return false;
}

// The next `most` vertices of a mesh and their blends; true: all of them are up
bool Renderer11::putCardMesh(CardMesh11& m, const own_ground::card::Meshes& meshes, uint32_t most) {
    namespace card = own_ground::card;
    if (!m.buffer || m.up >= m.layout.all) return true;
    const uint32_t first = m.up, count = std::min(m.layout.all - first, most);
    std::vector<uint32_t> words(size_t(count) * card::kVertexWords);
    card::vertexWords(meshes, first, count, words.data());
    D3D11_BOX box{first * card::kVertexWords * 4, 0, 0, (first + count) * card::kVertexWords * 4, 1, 1};
    ctx_->UpdateSubresource(m.buffer, 0, &box, words.data(), 0, 0);
    card::blendWords(meshes, first, count, words.data());
    const uint32_t at = m.layout.blendsAt() * 16 + first * 4;
    box.left = at;
    box.right = at + count * 4;
    ctx_->UpdateSubresource(m.buffer, 0, &box, words.data(), 0, 0);
    m.up += count;
    return m.up >= m.layout.all;
}

void Renderer11::sendColours(CardMesh11& m, uint32_t first, uint32_t count, const uint32_t* colours) {
    if (!m.buffer || !count || first + count > m.layout.all) return;
    const uint32_t at = m.layout.coloursAt() * 16 + first * 4;
    const D3D11_BOX box{at, 0, 0, at + count * 4, 1, 1};
    ctx_->UpdateSubresource(m.buffer, 0, &box, colours, 0, 0);
}

// The map's world onto the card, so much of it a picture: the ground's pictures and lightmaps, its vertices (shown from
// then on), the models' pictures and vertices, the water's pictures; then the reader's copies are let go
void Renderer11::putUpOwnWorld(const OwnGround& g) {
    namespace card = own_ground::card;
    OwnWorld11& o = own_;
    LARGE_INTEGER began, now;
    QueryPerformanceCounter(&began);
    const auto refuse = [&](const char* what) {
        LOG_INFO("own ground: %s - %s not made on the card (its memory?): %s on this map (Direct3D 11)", g.map.c_str(),
                 what, g.wallsOnly ? "no walls and ceilings round its rooms" : "nothing past the map's edges");
        dropOwnWorld();
        ownFailedMap_ = map_;  // not asked for again on it
    };
    // the next level of `pictures` put up; 0 none left, 1 done, -1 the card refused its texture
    const auto next = [&](const std::vector<OwnGround::Picture>& pictures, std::vector<uint32_t>& ids, bool looks) {
        for (; o.picture < pictures.size(); ++o.picture, o.level = 0) {
            const OwnGround::Picture& p = pictures[o.picture];
            const size_t texels = size_t(std::max(p.width >> o.level, 1)) * size_t(std::max(p.height >> o.level, 1));
            if (o.level >= p.levels.size() || p.levels[o.level].size() != texels) continue;
            if (!putOwnLevel(p, ids[o.picture], o.level, looks)) {
                ++o.picture;
                o.level = 0;
                return -1;
            }
            ++o.level;
            o.bytes += texels * 4;
            return 1;
        }
        o.picture = o.level = 0;
        return 0;
    };
    const card::Meshes ground{&g.mesh, &g.distant, &g.outskirts}, models{&g.models, nullptr, nullptr};
    ++o.pictures;
    double spent = 0.0;
    while (!o.up && (spent < kPutMs || o.part == 0)) {
        switch (o.part) {
            case 0:
                if (!makeCardMesh(o.ground, ground, "ground") || !makeCardMesh(o.models, models, "models"))
                    return refuse("a buffer of its vertices");
                ++o.part;
                break;
            case 1: {
                const int put = next(g.textures, o.ids, false);
                if (put < 0) return refuse("a picture of its ground");
                if (!put) ++o.part;
                break;
            }
            case 2: {
                const int height = g.atlas.argb.empty() ? 0 : g.atlas.height;
                if (o.atlasRow >= height) {
                    ++o.part;
                    break;
                }
                if (!o.atlas) {
                    while (textures_.count(ownNextId_)) ++ownNextId_;
                    if (!createTextureAs(ownNextId_, g.atlas.width, g.atlas.height, 1)) return refuse("its lightmaps");
                    o.atlas = ownNextId_++;
                }
                const int rows = std::min(kAtlasRows, height - o.atlasRow);
                const D3D11_BOX box{0, UINT(o.atlasRow), 0, UINT(g.atlas.width), UINT(o.atlasRow + rows), 1};
                ctx_->UpdateSubresource(textures_.find(o.atlas)->second.texture, 0, &box,
                                        g.atlas.argb.data() + size_t(o.atlasRow) * size_t(g.atlas.width),
                                        UINT(g.atlas.width) * 4, 0);
                o.atlasRow += rows;
                o.bytes += uint64_t(rows) * uint64_t(g.atlas.width) * 4;
                break;
            }
            case 3:
                if (putCardMesh(o.ground, ground, kPiece)) {
                    o.bytes += uint64_t(o.ground.layout.size()) * 16;
                    o.groundUp = true;  // before the models' and the water's: the land first
                    ++o.part;
                }
                break;
            case 4:
                if (!next(g.modelTextures, o.modelIds, true)) ++o.part;  // one refused: drawn white, as the game's
                break;
            case 5:
                if (putCardMesh(o.models, models, kPiece)) {
                    o.bytes += uint64_t(o.models.layout.size()) * 16;
                    ++o.part;
                }
                break;
            case 6:
                if (!next(g.waterPictures, o.waterIds, false)) ++o.part;
                break;
            default: o.up = true; break;
        }
        QueryPerformanceCounter(&now);
        spent = msBetween(began, now);
    }
    o.ms += spent;
    o.most = std::max(o.most, spent);
    if (!o.up) return;
    LOG_INFO("own ground: %s's %s on the card %u ms after it was read - %.0f MB in %d picture(s), %.1f ms of the "
             "processor's, %.1f at most a picture; %u ground and %u models' vertices%s (Direct3D 11)", g.map.c_str(),
             g.wallsOnly ? "walls and ceilings round its rooms" : "world past its edges",
             unsigned(GetTickCount64() - o.from), double(o.bytes) / 1048576.0, o.pictures, o.ms, o.most,
             o.ground.layout.all, o.models.layout.all,
             g.wallsOnly                                    ? ""
             : g.nearModelsFrom < g.models.chunks.size() ? ", its neighbours with it"
                                                          : ", the land alone");
    mapWorld_.ownPicturesUp();  // the reader's copies let go: the game's memory back
}

// The models' colours (own_models::place's, by the game's factors: own_models::Learning), the leaves' in the crowns'
// tints; a piece a picture, all of them before the models are first drawn - and again when the game's factors moved
// (3.0.29-beta.68: Comodo's far houses were a third brighter than the near ones), once those before are up
void Renderer11::putModelColours(const OwnGround& g) {
    OwnWorld11& o = own_;
    const map::Axes axes = axesOf(mapWorld_);
    const trees::Season season = crownsShown();
    const uint64_t key = (effects_.treeTints ? 1u : 0u) | uint64_t(uint8_t(season)) << 2 |
                         uint64_t(axes.x < 0) << 10 | uint64_t(axes.z < 0) << 11;
    const bool whole = o.modelColours >= o.models.layout.all;
    if (key != o.modelTints || (whole && o.modelChanges != o.learning.changes())) {
        o.modelTints = key;
        o.modelChanges = o.learning.changes();
        o.modelColours = 0;
    }
    if (o.modelColours >= o.models.layout.all) return;
    const uint32_t first = o.modelColours, count = std::min(o.models.layout.all - first, kPiece);
    std::vector<uint8_t> leaf(count, 0);
    if (effects_.treeTints)
        for (const terrain::Batch& bt : g.models.batches) {
            const uint32_t from = std::max(bt.firstVertex, first);
            const uint32_t to = std::min(bt.firstVertex + bt.vertexCount, first + count);
            if (from >= to || bt.texture < 0 || size_t(bt.texture) >= o.modelIds.size()) continue;
            const auto t = textures_.find(o.modelIds[size_t(bt.texture)]);
            if (t != textures_.end() && t->second.leafy)
                std::fill(leaf.begin() + (from - first), leaf.begin() + (to - first), uint8_t(1));
        }
    std::vector<uint32_t> colours(count);
    for (uint32_t v = 0; v < count; ++v) {
        colours[v] = o.learning.colourOf(first + v);
        if (!leaf[v]) continue;
        const float* pos = g.models.vertices[first + v].pos;
        colours[v] = own_models::shaded(
            colours[v],
            own_models::packShade(trees::shadeAt(pos[0] * float(axes.x), pos[2] * float(axes.z), season).tint));
    }
    sendColours(o.models, first, count, colours.data());
    o.modelColours += count;
    o.modelsReady = o.modelsReady || o.modelColours >= o.models.layout.all;
}

float Renderer11::ownMostDepth() const {
    const float base = own_ground::mostDepthOf(camera::wideView(), camera::sightNow());
    const OwnGround* g = ownShown();
    if (!g || g->wallsOnly) return base;
    return std::max(base, g->nearReach + float(std::max(g->width, g->height)) * g->zoom * 0.5f);
}

own_ground::Bend Renderer11::farBendNow() const {
    const OwnGround* g = ownShown();
    if (!g || g->wallsOnly || !effects_.worldBend || !camera::wideView() || !cameraValid_ || view3d::hungMap(map_) ||
        g->outskirts.chunks.empty())
        return {};
    const map::Axes axes = axesOf(mapWorld_);
    const float eye[3] = {viewToWorld_[9] * float(axes.x), viewToWorld_[10] * float(axes.y),
                          viewToWorld_[11] * float(axes.z)};
    float world = 0.0f;
    const float ground = mapWorld_.groundAt(viewToWorld_[9], viewToWorld_[11], world) ? world * float(axes.y)
                                                                                      : eye[1] + 100.0f;
    return own_ground::bendFor(eye, ground, camera::sightNow(), kBendHorizon * ownMostDepth());
}

void Renderer11::seaLevelsTo(float out[3]) const {
    out[0] = waterLevel_, out[1] = out[2] = 0.0f;
    if (!cameraValid_ || !own_.seaPast) return;
    const map::Axes axes = axesOf(mapWorld_);
    const float sign[3] = {float(axes.x), float(axes.y), float(axes.z)};
    float toWorld[12], at[3];
    for (int k = 0; k < 12; ++k) toWorld[k] = viewToWorld_[k] * sign[k % 3];  // the file's places
    const camera::Projection p = camera::projectionFor(gameWidth_, gameHeight_);
    own_ground::seaAcross(own_.seaRim, toWorld, -p.cx / p.f0, (float(gameWidth_) - p.cx) / p.f0,
                          waterLevel_ * sign[1], at);
    out[0] = at[1] * sign[1], out[1] = (at[0] - at[1]) * sign[1], out[2] = (at[2] - at[1]) * sign[1];
}

// A field's painted copy of the town beside it hidden while the town itself is drawn past the seam
void Renderer11::tellLeftOut() {
    if (!leftOutSink_) return;
    const OwnGround* g = own_.up ? ownShown() : nullptr;
    const uint32_t now = g && !g->leftOutOwn.empty() ? g->serial : 0;
    if (now == leftOutTold_) return;
    leftOutTold_ = now;
    if (now) leftOutSink_(leftOutContext_, g->map, g->leftOutOwn.data(), g->leftOutOwn.size() / 9);
    else leftOutSink_(leftOutContext_, std::string(), nullptr, 0);
}

// The record's vertices with the game's faces over our edge band (the makers' filler and black edge) each at one point:
// the ring draws the ground there healed
const std::vector<uint8_t>& Renderer11::withoutBand(const FrameRecord& rec) {
    const std::vector<uint8_t>& all = rec.vertexBytes();
    const OwnGround* g = ownShown();
    if (!g || g->bandCells.empty() || !cameraValid_) return all;
    ownsea::bandFaces(*g, rec, camera::projectionFor(gameWidth_, gameHeight_), viewToWorld_, axesOf(mapWorld_),
                      own_.bandFaces);
    if (own_.bandFaces.empty()) return all;
    bandVertices_ = all;
    for (const uint32_t at : own_.bandFaces) {
        if (size_t(at) + 4 * sizeof(own_ground::Tl2) > bandVertices_.size()) continue;
        for (size_t c = 1; c < 4; ++c)  // x and y
            std::memcpy(bandVertices_.data() + at + c * sizeof(own_ground::Tl2), bandVertices_.data() + at, 8);
    }
    return bandVertices_;
}

// The ground's and the models' draws of this picture, once with the world's opaque ones
void Renderer11::drawOwnWorld11() {
    namespace card = own_ground::card;
    OwnWorld11& o = own_;
    o.drawn = o.ringDrawn = o.roofed = false;
    const OwnGround* g = ownShown();
    own_ground::View view;
    if (!g || !cameraValid_ || !o.likeKnown || !own_ground::viewOf(viewToWorld_, view)) return;
    const bool wide = camera::wideView();
    const camera::Projection p = camera::projectionFor(gameWidth_, gameHeight_);
    const map::Axes axes = axesOf(mapWorld_);
    const float sign[3] = {float(axes.x), float(axes.y), float(axes.z)};
    o.bend = farBendNow();
    const float from = own_ground::ownFrom(p), sight = camera::sightNow(), mostDepth = ownMostDepth();
    const float fineDepth = own_ground::fineDepthOf(g->zoom, p.f1, wide);
    o.morph[0] = fineDepth * 0.75f;
    o.morph[1] = fineDepth;
    // the light: the factors the game draws its ground with, the smooth hills'
    float now[3], moved = 0.0f;
    camera::groundFactors(now);
    for (int k = 0; k < 3; ++k) moved = std::max(moved, std::fabs(now[k] - o.factors[k]));
    uint8_t stale = 1;  // 1 fresh as it is, 2 made again a few a picture, 0 at once
    if (moved > 0.004f) {
        std::copy(now, now + 3, o.factors);
        o.shading.setFactors(now);
        o.learning.setFactors(now);
        stale = moved < kFactorsJump ? 2 : 0;
    }
    o.shading.setLandShown(!g->shell);
    // of a room's walls and ceilings its own alone while the other rooms are left out ([view3d] one_room)
    const int standsIn = g->shell && effects_.oneRoom3d
                             ? rooms::roomSeen(g->shellRooms, viewToWorld_, cameraTargetZ_, axes.x, axes.z)
                             : 0;
    o.roofed = g->shell && g->shellParts.roofed(standsIn, effects_.ceiling3d, effects_.caveVault);
    ownsea::Light light;
    light.on = hillsWanted() && !g->cornerNormals.empty();
    if (light.on) {
        sunInWorld(light.sun);
        for (int k = 0; k < 3; ++k) light.sun[k] *= sign[k];
        light.ambient = 0.55f + 0.3f * float(std::clamp(effects_.nightNow, 0, 100)) / 100.0f;
        light.strength = float(std::clamp(effects_.smoothHillsStrength, 0, 200)) / 100.0f;
    }
    bool turned = light.on != o.light.on || light.strength != o.light.strength ||
                  std::fabs(light.ambient - o.light.ambient) > 0.005f;
    for (int k = 0; k < 3; ++k) turned = turned || std::fabs(light.sun[k] - o.light.sun[k]) > 0.005f;
    if (turned) {
        if (light.on)
            o.cornerLight = own_ground::cornerLights(g->cornerNormals, light.sun, light.ambient, light.strength);
        else
            std::vector<float>().swap(o.cornerLight);
        o.light = light;
        stale = stale == 0 ? 0 : 2;
    }
    if (stale != 1)
        for (std::vector<uint8_t>& f : o.fresh)
            for (uint8_t& c : f) c = c ? stale : uint8_t(0);
    light = o.light;
    light.shading = &o.shading;
    std::copy(o.factors, o.factors + 3, light.factors);
    light.corners = &o.cornerLight;

    // the chunks in view
    struct Seen {
        size_t chunk;
        int which;
        float nearest, farthest;
        bool colours;
    };
    std::vector<Seen> seen;
    const auto inView = [&](const terrain::Chunk& box, float& nearest, float& farthest) {
        float flo[3] = {box.lo[0], box.lo[1], box.lo[2]}, fhi[3] = {box.hi[0], box.hi[1], box.hi[2]};
        own_ground::bendBox(o.bend, flo, fhi);
        float lo[3], hi[3];
        for (int a = 0; a < 3; ++a) {
            lo[a] = std::min(flo[a] * sign[a], fhi[a] * sign[a]);
            hi[a] = std::max(flo[a] * sign[a], fhi[a] * sign[a]);
        }
        return own_ground::boxInView(view, p, gameWidth_, gameHeight_, lo, hi, mostDepth, nearest, &farthest);
    };
    int relit = 0;
    const size_t ours = g->mesh.chunks.size();
    for (size_t n = g->wallsOnly ? ours : 0; n < ours + g->outskirts.chunks.size(); ++n) {
        const bool past = n >= ours;
        const size_t k = past ? n - ours : n;
        if (past && g->shell && !g->shellParts.shown(k, standsIn, effects_.ceiling3d, effects_.caveVault)) continue;
        if (past && (effects_.hidePart == 1 ? k < g->ringChunks
                                            : effects_.hidePart == 2 && k >= g->ringChunks && k < g->stepsFrom))
            continue;
        if (past && k >= g->stepsFrom && !wide) continue;
        float nearest = 0.0f, farthest = 0.0f;
        if (!inView(past ? g->outskirts.chunks[k] : g->mesh.chunks[k], nearest, farthest)) continue;
        if (!past && farthest < sight) continue;  // the game's own
        const int which = past ? 2 : k < g->distant.chunks.size() ? 1 : 0;
        uint8_t& fresh = o.fresh[which][k];
        if (fresh == 2 && relit < 8) ++relit, fresh = 0;
        seen.push_back({k, which, nearest, farthest, fresh == 0});
        if (!fresh) fresh = 1;
    }
    parallelChunks(seen.size(), [&](size_t n) {
        if (seen[n].colours) ownsea::colours(*g, seen[n].which, seen[n].chunk, light, o.colours[seen[n].which]);
    });
    const std::vector<uint8_t>* leftOut =
        !g->shell && !g->fillerTextures.empty() ? &g->fillerTextures : nullptr;
    o.groundLists.begin(o.ids.size(), seamsWanted(), leftOut);
    for (const Seen& s : seen) {
        const terrain::Mesh& mesh = ownsea::meshOf(*g, s.which);
        const terrain::Chunk& c = mesh.chunks[s.chunk];
        if (s.colours) {
            ++o.sentChunks;
            sendColours(o.ground, o.ground.layout.baseOf(s.which) + c.firstVertex, c.vertexCount,
                        o.colours[s.which].data() + c.firstVertex);
        }
        o.groundLists.add(mesh, s.which, s.chunk, card::hasNear(s.nearest, from), card::hasPast(s.farthest, from));
    }

    // the models: ours from the sight on, the neighbours' whole
    if (o.up) putModelColours(*g);
    const bool withModels = o.up && o.models.buffer && o.modelsReady && effects_.hidePart != 6;
    const float modelsFrom = std::min(from, sight);
    o.modelLists.begin(o.modelIds.size(), false, nullptr);
    if (withModels)
        for (size_t k = 0; k < g->models.chunks.size(); ++k) {
            const bool theirs = k >= g->nearModelsFrom;
            if (!theirs && !effects_.ownFarModels && !effects_.nearMaps) continue;
            float nearest = 0.0f, farthest = 0.0f;
            if (!inView(g->models.chunks[k], nearest, farthest) ||
                farthest < (theirs ? p.nearZ + 0.5f : modelsFrom))
                continue;
            o.modelLists.add(g->models, 0, k, card::hasNear(nearest, from), card::hasPast(farthest, from));
        }
    o.modelsFrom = modelsFrom;
    o.modelsOurs = g->nearModelsFrom < g->models.chunks.size() ? g->models.chunks[g->nearModelsFrom].firstVertex
                                                              : uint32_t(g->models.vertices.size());

    // their draws: the states, the vertices' numbers
    o.rec.reset();
    o.draws.clear();
    o.layers.clear();
    static const uint8_t kNone[3 * 40] = {};  // the record's draw: three vertices of nothing (ground_vs reads its own)
    const uint8_t behind = own_ground::behindOf(view, axes);  // the walls and ceilings are not seen from without
    uint32_t room = 0;
    const auto put = [&](const DrawCmd& cmd, uint8_t layer, const card::Draw& dr, uint32_t bits, bool models) {
        o.rec.draw(cmd, kNone, 3, nullptr, 0);
        o.draws.push_back(GroundDraw11{room, dr.count, bits, models});
        o.layers.push_back(layer);
        room += dr.count;
    };
    for (const card::Draw& dr : o.groundLists.plan()) {
        size_t t = dr.texture;
        const OwnGround::Picture* pic = t < g->textures.size() ? &g->textures[t] : nullptr;
        const bool land = pic && pic->of >= 0, clamped = pic && pic->clamp;
        if (land) t = size_t(pic->of), pic = t < g->textures.size() ? &g->textures[t] : nullptr;
        DrawCmd cmd;
        cmd.keyed[0] = pic && pic->keyed;
        cmd.state = o.rec.addState(own_ground::stateOf(o.like, dr.layer, cmd.keyed[0],
                                                       land      ? own_ground::Edges::Repeat
                                                       : clamped ? own_ground::Edges::Clamp
                                                                 : own_ground::Edges::Game,
                                                       0, behind));
        cmd.texture[0] = t < o.ids.size() ? o.ids[t] : 0;
        cmd.texture[1] = o.atlas;
        cmd.primitive = d3d7::PT_TRIANGLELIST;
        cmd.fvf = d3d7::FVF_TL2;
        put(cmd, dr.layer, dr, card::drawBits(dr.layer, dr.past, axes) | 64u, false);
    }
    const size_t groundDraws = o.draws.size();
    DrawSetup ms = modelLikeKnown_ ? modelLike_ : own_ground::modelStateOf(o.like);
    ms.cull = d3d7::CULL_NONE;
    ms.stage[0].mipFilter = d3d7::TFP_LINEAR;
    if (ms.alphaTest && ms.alphaRef > 0x60) ms.alphaRef = 0x60;
    const uint32_t turnedBits = (axes.x < 0 ? 8u : 0u) | (axes.y < 0 ? 16u : 0u) | (axes.z < 0 ? 32u : 0u);
    for (const card::Draw& dr : o.modelLists.plan()) {
        DrawCmd cmd;
        cmd.state = o.rec.addState(ms);
        cmd.texture[0] = dr.texture < o.modelIds.size() ? o.modelIds[dr.texture] : 0;
        cmd.primitive = d3d7::PT_TRIANGLELIST;
        cmd.fvf = d3d7::FVF_TL1;
        put(cmd, kModelsLayer, dr, (dr.past ? 4u : 0u) | turnedBits | 64u | 128u, true);
    }
    if (o.draws.empty()) return;
    o.indices.resize(room);
    o.groundLists.fill(o.ground.layout, [&](size_t k) { return o.indices.data() + o.draws[k].first; }, parallelChunks);
    if (o.draws.size() > groundDraws)
        o.modelLists.fill(
            o.models.layout, [&](size_t k) { return o.indices.data() + o.draws[groundDraws + k].first; },
            parallelChunks);
    flushBatch();  // the game's draws gathered so far
    if (!fillBuffer(ownIndices_, ownIndexBytes_, D3D11_BIND_INDEX_BUFFER, o.indices.data(),
                    o.indices.size() * sizeof(uint32_t), nullptr))
        return;
    modelFog_.fit();
    ownPass_ = true;
    for (size_t n = 0; n < o.draws.size(); ++n) {
        groundDraw_ = o.draws[n];
        seamPass_ = o.layers[n] == terrain::kOwnBand || o.layers[n] == terrain::kNeighbour;
        ownSoft_ = o.layers[n] != kModelsLayer && terrain::soft(o.layers[n]);
        draw(o.rec, o.rec.draws()[n]);
    }
    flushBatch();
    groundDraw_ = GroundDraw11{};
    seamPass_ = ownSoft_ = ownPass_ = false;
    o.drawn = true;
    o.ringDrawn = !g->wallsOnly;
    o.triangles += room / 3;
    if (++o.frames == 600)
        LOG_INFO("own ground: %s - 600 pictures of the %s: %.0f triangles, %.1f chunks' colours a picture (Direct3D "
                 "11)", g->map.c_str(), g->wallsOnly ? "walls and ceilings round its rooms" : "world past its edges",
                 double(o.triangles) / 600.0, double(o.sentChunks) / 600.0);
}

// ground_vs's constants: the map's own ground and models cut where the game draws nearer than that itself
void Renderer11::groundConstants11(Constants& c) const {
    const OwnWorld11& o = own_;
    const bool models = groundDraw_.models;
    const own_ground::card::Layout& layout = models ? o.models.layout : o.ground.layout;
    GroundOnCard g;
    g.viewToWorld = viewToWorld_;
    g.p = camera::projectionFor(gameWidth_, gameHeight_);
    g.fog[0] = modelFog_.fogA(), g.fog[1] = modelFog_.fogB(), g.fogRgb = modelFog_.specularRgb();
    g.vertices = layout.all;
    g.eased = models ? 0u : layout.fine;
    g.morph[0] = o.morph[0], g.morph[1] = o.morph[1];
    g.bits = groundDraw_.bits;
    g.bend = o.bend;
    g.own = models ? o.modelsOurs : layout.baseOf(2);
    g.ownFrom = models ? o.modelsFrom : camera::sightNow();
    tellGround(g, c);
}

// A quad of the game's own water (on a map of lava, of lava): its picture, state, colour and its waves' phase for ours
bool Renderer11::noteOwnWater11(const OwnGround& g, const FrameRecord& rec, const DrawCmd& d) {
    OwnWorld11& o = own_;
    const std::vector<uint8_t>& vb = rec.vertexBytes();
    const size_t stride = FrameRecord::stride(d.fvf);
    if (d.vertexOffset + 4 * stride > vb.size()) return false;
    const uint8_t* at = vb.data() + d.vertexOffset;
    const bool strip = d.primitive == d3d7::PT_TRIANGLESTRIP;
    if (!(g.waterType == 4 ? water::isLavaCells(at, stride, d.vertexCount, d.indexCount, strip)
                           : water::isWaterCells(at, stride, d.vertexCount, d.indexCount, strip)))
        return false;
    o.waterTexture = d.texture[0];
    o.waterGame = o.waterLikeKnown = true;
    std::memcpy(&o.waterColour, at + 16, sizeof o.waterColour);
    o.waterLike = rec.states()[d.state];
    if (g.waveHeight == 0.0f) return true;
    const camera::Projection p = camera::projectionFor(gameWidth_, gameHeight_);
    const map::Axes axes = axesOf(mapWorld_);
    const float* m = viewToWorld_;
    int gx[4], gy[4];
    float h[4];
    for (size_t k = 0; k < 4; ++k) {
        float v[4];
        std::memcpy(v, at + k * stride, sizeof v);
        if (v[3] <= 0.0f) return true;
        const float vz = 1.0f / v[3], vx = (v[0] - p.cx) * vz / p.f0, vy = (v[1] - p.cy) * vz / p.f1;
        const float x = (vx * m[0] + vy * m[3] + vz * m[6] + m[9]) * float(axes.x);
        h[k] = (vx * m[1] + vy * m[4] + vz * m[7] + m[10]) * float(axes.y);
        const float z = (vx * m[2] + vy * m[5] + vz * m[8] + m[11]) * float(axes.z);
        gx[k] = int(std::lround(x / g.zoom + float(g.width) / 2.0f));
        gy[k] = int(std::lround(z / g.zoom + float(g.height) / 2.0f));
    }
    o.phase = water::wavePhaseOf(gx, gy, h, 4, g.wavePitch, g.waterLevel, g.waveHeight);
    o.phaseKnown = true;
    o.phaseAt = GetTickCount64();
    return true;
}

// The far water, the neighbours' and the sea past the edges - before the game's own sorted list (its water first of
// all), over the world's passes; the list from `from` on read ahead for the game's water of this picture
void Renderer11::drawOwnWater11(const FrameRecord& rec, size_t from) {
    OwnWorld11& o = own_;
    o.waterDrawn = true;
    o.oneSea = o.seaPast = o.waterGame = false;
    const OwnGround* g = ownShown();
    own_ground::View view;
    if (!g || !o.drawn || g->water.chunks.empty() || !own_ground::viewOf(viewToWorld_, view)) return;
    const std::vector<DrawCmd>& draws = rec.draws();
    for (size_t k = from; k < draws.size() && k < from + 20000; ++k) {
        const DrawCmd& d = draws[k];
        const DrawSetup& s = rec.states()[d.state];
        if (s.ui) break;
        if (d.fvf == d3d7::FVF_TL1 && water::cellsShaped(d.vertexCount, d.indexCount) && s.blend &&
            s.srcBlend == d3d7::BLEND_SRCALPHA && s.dstBlend == d3d7::BLEND_INVSRCALPHA && noteOwnWater11(*g, rec, d))
            break;
    }
    uint32_t texture = o.waterGame ? o.waterTexture : 0;
    if (!texture && !o.waterIds.empty() && o.up)
        texture = o.waterIds[size_t(GetTickCount64() / 16 / uint64_t(std::max(g->waterAnim, 1)) % o.waterIds.size())];
    if (!texture) texture = o.waterTexture;
    if (!texture || !textures_.count(texture)) return;
    if (!o.waterLikeKnown) {
        DrawSetup& w = o.waterLike;
        w = modelLikeKnown_ ? modelLike_ : own_ground::modelStateOf(o.like);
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
    const bool lava = g->waterType == 4;
    const map::Axes axes = axesOf(mapWorld_);
    ownsea::Look look;
    look.view = view;
    look.p = camera::projectionFor(gameWidth_, gameHeight_);
    look.width = gameWidth_, look.height = gameHeight_;
    look.sign[0] = float(axes.x), look.sign[1] = float(axes.y), look.sign[2] = float(axes.z);
    look.squeeze = own_ground::ownFrom(look.p);
    look.from = std::min(look.squeeze, camera::sightNow());
    look.mostDepth = ownMostDepth();
    look.bend = o.bend;
    look.shading = &modelFog_;
    look.colour = !lava ? water::kDiffuse : o.waterColour ? o.waterColour : 0xFFFFFFFFu;
    look.hidePart = effects_.hidePart;
    look.seaPast = nearring::seaPastInView(camera::wideView(), outdoors_, true) && g->seaFrame.size() >= 9 &&
                   effects_.hidePart != 5;
    look.oneSea = (camera::wideView() || look.seaPast) && effects_.oneSea && !g->waterFlat.chunks.empty() && !lava;
    look.phase = o.phaseKnown ? o.phase : 0;
    if (o.phaseKnown && !o.waterGame)
        look.phase = water::phaseAfter(o.phase, g->waveSpeed, int((GetTickCount64() - o.phaseAt) / 16));
    if (look.seaPast && !lava && o.seaRimOf != g->serial)
        o.seaRimOf = g->serial, o.seaRim = own_ground::seaRimOf(g->seaFrame);
    DrawSetup st = o.waterLike;
    st.cull = d3d7::CULL_NONE;
    st.stage[0].addressU = st.stage[0].addressV = d3d7::TADDRESS_WRAP;
    ownsea::make(*g, look, texture, st, o.making, o.waterRec);
    if (o.waterRec.draws().empty()) return;
    flushBatch();  // the game's draws gathered so far are of its own vertices
    const std::vector<uint8_t>& v = o.waterRec.vertexBytes();
    const std::vector<uint16_t>& i = o.waterRec.indices();
    if (!fillBuffer(ownVertices_, ownVertexBytes_, D3D11_BIND_VERTEX_BUFFER, v.data(), v.size(),
                    bgraVertices_ ? nullptr : &o.waterRec) ||
        !fillBuffer(ownWaterIndices_, ownWaterIndexBytes_, D3D11_BIND_INDEX_BUFFER, i.data(),
                    i.size() * sizeof(uint16_t), nullptr))
        return;
    o.seaPast = look.seaPast && !lava;
    o.oneSea = look.oneSea;
    if (o.oneSea) {  // the game's own quads left out from here on: the level is ours
        waterLevel_ = g->waterLevel * look.sign[1];
        waterTop_ = waterLevelKnown_ ? std::min(waterTop_, waterLevel_) : waterLevel_;
        waterLevelKnown_ = true;
    }
    std::swap(vertices_, ownVertices_);
    std::swap(indices_, ownWaterIndices_);
    ownPass_ = true;
    ownWater_ = lava ? 2 : 1;
    for (const DrawCmd& cmd : o.waterRec.draws()) draw(o.waterRec, cmd);
    flushBatch();
    ownWater_ = 0;
    ownPass_ = false;
    std::swap(indices_, ownWaterIndices_);
    std::swap(vertices_, ownVertices_);
}

}  // namespace uagfx::gpu
