// 3.0.24-beta.131 (the owner 1.12: «в море корабли плавать должны, а в озерах лодки. что думаешь?», «делай»): the
// 3D view's ships on the open sea round a map and boats on its lakes (core/vessels) - the game's own models
// (MapWorld::vessels) turned, swayed and moved on the processor each picture and drawn as its models are, once a
// picture just before the map's water (draw.cpp, at the start of the game's sorted list): the water then lies over
// their hulls under it, and its copy of the world (the see-through, the reflections) has them in it
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <utility>

#include "core/game_camera.hpp"
#include "core/own_ground.hpp"
#include "core/rsw.hpp"
#include "core/vessels.hpp"
#include "core/view3d.hpp"
#include "win/gpu/impl.hpp"
#include "win/log.hpp"

namespace uagfx::gpu {
namespace {

float smoothUnit(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

uint32_t seedOf(const std::string& map) {  // FNV-1a: the map's own voyages and boats
    uint32_t h = 2166136261u;
    for (const char c : map) h = (h ^ uint8_t(c)) * 16777619u;
    return h;
}

constexpr float kBeyond = 300.0f;                     // a voyage's ends this far past the 3D view's sight
// 3.0.24-beta.132 (the owner: «и не пропадали близко к игроку»): a ship goes only past the sight and this; drawn faded
// out over it (the haze takes it there anyway); its bow turned kShipTurn a second at most; at anchor looked on again
// every kAnchorLook seconds
constexpr float kOutOfSight = 250.0f;
constexpr float kShipTurn = 0.12f;
constexpr double kAnchorLook = 8.0;
constexpr double kGapLeast = 25.0, kGapMost = 90.0;   // seconds between one slot's voyages
constexpr double kRetry = 15.0;                       // none found from here: looked for again then
constexpr float kBoatsSeen = 400.0f;                  // a boat drawn within the sight and this
constexpr float kPi = 3.14159265f;

// v turned about the unit axis k by `a` radians (Rodrigues)
void turnAbout(const float k[3], float a, float v[3]) {
    const float c = std::cos(a), s = std::sin(a);
    const float dot = k[0] * v[0] + k[1] * v[1] + k[2] * v[2];
    const float cross[3] = {k[1] * v[2] - k[2] * v[1], k[2] * v[0] - k[0] * v[2], k[0] * v[1] - k[1] * v[0]};
    for (int i = 0; i < 3; ++i) v[i] = v[i] * c + cross[i] * s + k[i] * dot * (1.0f - c);
}

struct Shown {
    const AirshipModel* model = nullptr;
    int kind = 0;  // 0-2 the ships, 3-5 the boats (vesselIds' index)
    const vessels::Kind* of = nullptr;
    float pos[2] = {0, 0};  // x, z of the file's places
    float level = 0.0f;     // the water's there
    float heading = 0.0f;
    float fade = 1.0f;
    vessels::Sway sway;
};

}  // namespace

bool Renderer::Impl::vesselsDue() const {
    return (effects.seaShips || effects.lakeBoats) && camera::wideView() && mapOutdoors && !vesselsDone &&
           viewToWorldValid && ownState.modelLikeKnown && mapWorld.vessels() != nullptr;
}

bool Renderer::Impl::drawVessels() {
    vesselsDone = true;
    const VesselModels* models = mapWorld.vessels();
    const OwnGround* g = mapWorld.ownGround();
    const rsw::World* world = mapWorld.world();
    own_ground::View view;
    if (!models || !g || !world || g->serial != ownState.serial || !own_ground::viewOf(viewToWorld, view)) return true;
    const AirshipModel* kinds[vessels::kShipKinds + vessels::kBoatKinds] = {&models->ships[0], &models->ships[1],
                                                                            &models->ships[2], &models->boats[0],
                                                                            &models->boats[1], &models->boats[2]};
    const double seconds = double(GetTickCount64()) / 1000.0;
    const uint32_t seed = seedOf(mapName);
    // another map (or the same read again): the slots empty, a boat on each lake
    if (vesselMap != mapName || vesselSerial != g->serial) {
        vesselMap = mapName;
        vesselSerial = g->serial;
        for (ShipSlot& s : shipSlots) s = ShipSlot{};
        lakeBoats.clear();
        for (size_t i = 0; i < g->lakes.size(); ++i) {
            LakeBoat b;
            b.lake = i;
            b.kind = int((seed ^ uint32_t(i + 1) * 2654435761u) % uint32_t(vessels::kBoatKinds));
            b.boat = vessels::boatOn(g->lakes[i], seed + uint32_t(i) * 7919u);
            lakeBoats.push_back(b);
        }
        vesselClock = seconds;
        vesselsTold = false;
    }
    const float dt = float(std::clamp(seconds - vesselClock, 0.0, 0.25));
    vesselClock = seconds;
    const map::Axes axes = mapWorld.axes().known() ? mapWorld.axes() : map::Axes{1, 1, 1};
    const float sign[3] = {float(axes.x), float(axes.y), float(axes.z)};
    const float eye[3] = {viewToWorld[9] * sign[0], viewToWorld[10] * sign[1], viewToWorld[11] * sign[2]};
    const float sight = camera::sightNow();
    std::vector<Shown> shown;
    // the ships: each slot's voyage begun from where the eye is then, out of sight to out of sight; between two voyages
    // a while of an empty sea. 3.0.24-beta.132 (the owner: «и не пропадали близко к игроку», «и учти чтобы корабли не
    // врезались»): none comes out of the air in sight any more (.131 met the map's first mid-voyage); one whose
    // voyage ends in sight (the eye went toward it) sails on from there by the least turn, or lies at anchor till it
    // can; each way clear of the other slot's
    if (effects.seaShips && !g->sea.open.empty()) {
        const float reach = sight + kBeyond;
        for (int k = 0; k < kShipSlots; ++k) {
            ShipSlot& s = shipSlots[k];
            std::vector<vessels::Voyage> others;
            for (int j = 0; j < kShipSlots; ++j)
                if (j != k && shipSlots[j].sailing) others.push_back(shipSlots[j].voyage);
            if (!s.sailing && seconds >= s.waitUntil) {
                vessels::Voyage v;
                ++s.number;
                if (vessels::voyageOf(g->sea, seed, k, s.number, eye[0], eye[2], reach, seconds, others, v)) {
                    s.voyage = v;
                    s.sailing = true;
                    s.shownSet = false;
                    const float dx = v.to[0] - v.from[0], dz = v.to[1] - v.from[1], len = std::hypot(dx, dz);
                    LOG_INFO("vessels: %s - ship %d (kind %d) sets out out of sight, passing %.0f off the eye, %.0f s",
                             mapName.c_str(), k, v.kind,
                             len > 0.0f ? std::fabs((eye[0] - v.from[0]) * dz - (eye[2] - v.from[1]) * dx) / len : 0.0f,
                             v.seconds());
                } else {
                    s.waitUntil = seconds + kRetry;
                }
            }
            if (!s.sailing) continue;
            if (seconds >= s.voyage.end()) {
                const float end[2] = {s.voyage.to[0], s.voyage.to[1]};
                if (std::hypot(end[0] - eye[0], end[1] - eye[2]) > sight + kOutOfSight) {  // gone into the haze
                    s.sailing = false;
                    const uint32_t h = (seed ^ uint32_t(s.number) * 2654435761u ^ uint32_t(k) * 40503u) % 1000u;
                    s.waitUntil = seconds + kGapLeast + (kGapMost - kGapLeast) * double(h) / 1000.0;
                    continue;
                }
                vessels::Voyage next;
                if (vessels::voyageOn(g->sea, s.voyage.kind, end[0], end[1], s.shown, eye[0], eye[2], reach, seconds,
                                      others, next)) {
                    LOG_INFO("vessels: %s - ship %d's voyage ends in sight (%.0f off the eye): it sails on",
                             mapName.c_str(), k, std::hypot(end[0] - eye[0], end[1] - eye[2]));
                    s.voyage = next;
                } else {
                    if (s.voyage.hold <= 0.0)
                        LOG_INFO("vessels: %s - ship %d's voyage ends in sight (%.0f off the eye), no way on: "
                                 "at anchor", mapName.c_str(), k, std::hypot(end[0] - eye[0], end[1] - eye[2]));
                    s.voyage.hold += kAnchorLook;  // at anchor a while, looked on again then
                }
            }
            vessels::Placed p;
            if (!vessels::shipAt(s.voyage, seconds, p)) {
                s.sailing = false;
                continue;
            }
            const float way = s.voyage.seconds() > 0.0 ? p.heading : s.shown;
            if (!s.shownSet) {
                s.shown = way, s.shownSet = true;
            } else {
                float err = way - s.shown;
                while (err > kPi) err -= 2.0f * kPi;
                while (err < -kPi) err += 2.0f * kPi;
                s.shown += std::clamp(err, -kShipTurn * dt, kShipTurn * dt);
            }
            // in sight whole, faded out past it
            const float away = std::hypot(p.pos[0] - eye[0], p.pos[1] - eye[2]);
            const float fade = 1.0f - smoothUnit((away - sight) / kOutOfSight);
            if (fade < 0.01f) continue;
            Shown v;
            v.kind = std::clamp(s.voyage.kind, 0, vessels::kShipKinds - 1);
            v.model = kinds[v.kind];
            v.of = &vessels::kShips[v.kind];
            v.pos[0] = p.pos[0], v.pos[1] = p.pos[1], v.heading = s.shown, v.fade = fade;
            v.level = g->sea.levelAt(p.pos[0], p.pos[1]);  // 3.0.27-beta.58
            if (!std::isfinite(v.level)) v.level = g->waterLevel;
            v.sway = vessels::swayOf(true, seconds, seed + uint32_t(k) * 101u);
            shown.push_back(v);
        }
    }
    // the boats: each a step on its lake (frozen while none is drawn), shown near enough
    if (effects.lakeBoats)
        for (LakeBoat& b : lakeBoats) {
            if (b.lake >= g->lakes.size()) continue;
            const vessels::Kind& kind = vessels::kBoats[b.kind];
            vessels::stepBoat(g->lakes[b.lake], kind.speed / g->zoom, dt, b.boat);
            Shown v;
            v.kind = vessels::kShipKinds + b.kind;
            v.model = kinds[v.kind];
            v.of = &kind;
            v.pos[0] = (b.boat.at[0] - float(g->width) / 2.0f) * g->zoom;
            v.pos[1] = (b.boat.at[1] - float(g->height) / 2.0f) * g->zoom;
            v.level = g->waterLevel;
            if (std::hypot(v.pos[0] - eye[0], v.pos[1] - eye[2]) > sight + kBoatsSeen) continue;
            v.heading = b.boat.heading;
            v.sway = vessels::swayOf(false, seconds, seed + uint32_t(b.lake) * 977u);
            shown.push_back(v);
        }
    if (!vesselsTold) {
        vesselsTold = true;
        LOG_INFO("vessels: %s - %s; %zu boat(s) on its lakes%s", mapName.c_str(),
                 g->sea.open.empty() ? "no open sea round it for ships"
                                     : "ships over its open sea round it, one or two at a time",
                 lakeBoats.size(), effects.lakeBoats ? "" : " (off)");
    }
    if (shown.empty()) return true;
    // their pictures on the card once a run (made again when the card let them go)
    for (const Shown& v : shown) {
        std::vector<uint32_t>& ids = vesselIds[v.kind];
        bool up = ids.size() == v.model->pictures.size();
        for (const uint32_t id : ids) up = up && (!id || textures.count(id));
        if (up) continue;
        ids.clear();
        airUploads.reset();
        for (const OwnGround::Picture& pic : v.model->pictures) {
            const uint32_t id = pic.levels.empty() ? 0 : ownTexture(pic.width, pic.height, int(pic.levels.size()));
            ids.push_back(id);
            for (size_t l = 0; id && l < pic.levels.size(); ++l) {
                const int w = std::max(pic.width >> l, 1), h = std::max(pic.height >> l, 1);
                if (pic.levels[l].size() != size_t(w) * size_t(h)) break;
                airUploads.upload(id, uint32_t(l), Rect{0, 0, w, h}, pic.levels[l].data(), {},
                                  l == 0 ? PixelFormat::A1R5G5B5 : PixelFormat::Unknown);
            }
        }
        for (const UploadCmd& u : airUploads.uploads()) upload(airUploads, u);
        airUploads.reset();
    }
    const camera::Projection p = camera::projectionFor(gameWidth, gameHeight);
    // the map's light (file places, up along -y; the way to it) and its colours; the night dims them
    float toLight[3] = {0.0f, -1.0f, 0.0f};
    if (world->lightKnown) {
        float way[3];
        rsw::lightWay(world->lightLongitude, world->lightLatitude, way);
        for (int k = 0; k < 3; ++k) toLight[k] = -way[k];
    }
    const float night = float(std::clamp(effects.nightNow, 0, 100)) / 100.0f;
    const float dim = 1.0f - 0.6f * night;
    const bool fogged = ownState.shading.fogged();
    const uint32_t plain = ownState.shading.specularAt(0.0f);
    const float start = p.nearZ + 0.5f, squeeze = own_ground::ownFrom(p);
    float cuts[2];
    const int cutCount = own_ground::pastCuts(start, squeeze, cuts);
    DrawSetup ms = ownState.modelLike;  // as the game's models: its fog with them
    ms.cull = d3d7::CULL_NONE;
    ms.zEnable = true;
    ms.zWrite = true;  // the water after them by their depth
    ms.blend = true;   // a ship faded in and out at a voyage's ends
    ms.srcBlend = d3d7::BLEND_SRCALPHA;
    ms.dstBlend = d3d7::BLEND_INVSRCALPHA;
    ms.alphaTest = true;  // the keyed texels (clear) write no depth
    ms.alphaFunc = d3d7::CMP_GREATER;
    ms.alphaRef = 0x08;
    ms.stage[0].colorOp = d3d7::TOP_MODULATE;
    ms.stage[0].colorArg1 = d3d7::TA_TEXTURE;
    ms.stage[0].colorArg2 = d3d7::TA_DIFFUSE;
    ms.stage[0].alphaOp = d3d7::TOP_MODULATE;
    ms.stage[0].alphaArg1 = d3d7::TA_TEXTURE;
    ms.stage[0].alphaArg2 = d3d7::TA_DIFFUSE;
    ms.stage[0].mipFilter = d3d7::TFP_LINEAR;
    ms.stage[1].colorOp = ms.stage[1].alphaOp = d3d7::TOP_DISABLE;
    vesselRec.reset();
    const uint32_t state = vesselRec.addState(ms);
    std::map<uint32_t, std::pair<std::vector<own_ground::Tl1>, std::vector<uint16_t>>> buckets;  // by texture
    const auto emit = [&](uint32_t texture) {
        auto& b = buckets[texture];
        if (!b.second.empty() && texture) {
            DrawCmd cmd;
            cmd.state = state;
            cmd.texture[0] = texture;
            cmd.primitive = d3d7::PT_TRIANGLELIST;
            cmd.fvf = d3d7::FVF_TL1;
            vesselRec.draw(cmd, b.first.data(), uint32_t(b.first.size()), b.second.data(), uint32_t(b.second.size()));
        }
        b.first.clear();
        b.second.clear();
    };
    std::vector<float> seen;     // a vessel's vertices in the view
    std::vector<uint32_t> tint;  // and their colours
    for (const Shown& v : shown) {
        const terrain::Mesh& mesh = v.model->mesh;
        const std::vector<uint32_t>& ids = vesselIds[v.kind];
        if (mesh.batches.empty() || ids.empty()) continue;
        const float yaw = vessels::yawFor(*v.of, std::cos(v.heading), std::sin(v.heading)) * kPi / 180.0f;
        const float c = std::cos(yaw), s = std::sin(yaw);
        // swayed in its own places (about its beam, then its length), turned, set on the water: its bottom `draft`
        // under the level (up along -y: below it greater), lowered as the far land under it is
        const float bow = v.of->bow * kPi / 180.0f;
        const float along[3] = {std::cos(bow), 0.0f, std::sin(bow)}, beam[3] = {-std::sin(bow), 0.0f, std::cos(bow)};
        const float pitch = v.sway.pitch * kPi / 180.0f, roll = v.sway.roll * kPi / 180.0f;
        const float base = v.level + v.of->draft * v.of->scale + v.sway.heave +
                           own_ground::bendDrop(farBend, v.pos[0], v.pos[1]);
        const uint32_t alpha = uint32_t(std::clamp(v.fade * 255.0f, 0.0f, 255.0f) + 0.5f) << 24;
        seen.resize(mesh.vertices.size() * 3);
        tint.resize(mesh.vertices.size());
        for (size_t i = 0; i < mesh.vertices.size(); ++i) {
            const terrain::Vertex& mv = mesh.vertices[i];
            float q[3] = {mv.pos[0], mv.pos[1], mv.pos[2]}, n[3] = {mv.normal[0], mv.normal[1], mv.normal[2]};
            turnAbout(beam, pitch, q), turnAbout(along, roll, q);
            turnAbout(beam, pitch, n), turnAbout(along, roll, n);
            const float f[3] = {c * q[0] + s * q[2] + v.pos[0], q[1] + base, -s * q[0] + c * q[2] + v.pos[1]};
            const float w[3] = {f[0] * sign[0], f[1] * sign[1], f[2] * sign[2]};
            own_ground::toView(view, w, &seen[i * 3]);
            const float tn[3] = {c * n[0] + s * n[2], n[1], -s * n[0] + c * n[2]};
            const float facing = std::fabs(tn[0] * toLight[0] + tn[1] * toLight[1] + tn[2] * toLight[2]);
            uint32_t rgb = 0;
            for (int ch = 0; ch < 3; ++ch) {
                const float lit = std::min(1.0f, (world->lightAmbient[ch] + world->lightDiffuse[ch] * facing) * dim);
                rgb |= uint32_t(std::clamp(lit * 255.0f, 0.0f, 255.0f) + 0.5f) << ((2 - ch) * 8);
            }
            tint[i] = alpha | rgb;
        }
        for (const terrain::Batch& bt : mesh.batches) {
            if (bt.texture < 0 || size_t(bt.texture) >= ids.size() || !ids[size_t(bt.texture)]) continue;
            const uint32_t texture = ids[size_t(bt.texture)];
            for (uint32_t i = bt.firstIndex; i + 3 <= bt.firstIndex + bt.indexCount; i += 3) {
                const uint32_t lv[3] = {bt.firstVertex + mesh.indices[i], bt.firstVertex + mesh.indices[i + 1],
                                        bt.firstVertex + mesh.indices[i + 2]};
                const float zd[3] = {seen[size_t(lv[0]) * 3 + 2], seen[size_t(lv[1]) * 3 + 2],
                                     seen[size_t(lv[2]) * 3 + 2]};
                if (std::max({zd[0], zd[1], zd[2]}) < start) continue;  // behind the eye
                own_ground::DepthPiece pieces[own_ground::kMostDepthPieces];
                const int made = own_ground::cutByDepths(zd, cuts, cutCount, pieces);
                for (int pc = 0; pc < made; ++pc) {
                    const own_ground::DepthPiece& piece = pieces[pc];
                    if (piece.band < 1 || piece.corners < 3) continue;
                    auto& b = buckets[texture];
                    if (b.first.size() + size_t(piece.corners) > 65535) emit(texture);
                    const size_t first = b.first.size();
                    bool ok = true;
                    for (int qn = 0; qn < piece.corners && ok; ++qn) {
                        float at[3] = {0, 0, 0}, u = 0.0f, tv = 0.0f, ch[4] = {0, 0, 0, 0};
                        for (int j = 0; j < 3; ++j) {
                            const terrain::Vertex& mv = mesh.vertices[lv[j]];
                            for (int e = 0; e < 3; ++e) at[e] += piece.share[qn][j] * seen[size_t(lv[j]) * 3 + e];
                            u += piece.share[qn][j] * mv.uv[0];
                            tv += piece.share[qn][j] * mv.uv[1];
                            for (int k = 0; k < 4; ++k)
                                ch[k] += piece.share[qn][j] * float((tint[lv[j]] >> (k * 8)) & 0xFF);
                        }
                        uint32_t colour = 0;
                        for (int k = 0; k < 4; ++k)
                            colour |= uint32_t(std::clamp(int(ch[k] + 0.5f), 0, 255)) << (k * 8);
                        own_ground::Tl2 placed;
                        if (!own_ground::placeView(p, at, placed)) {
                            ok = false;
                            break;
                        }
                        own_ground::Tl1 t{};
                        t.x = placed.x, t.y = placed.y, t.z = placed.z, t.rhw = placed.rhw;
                        t.diffuse = colour;
                        t.specular = fogged ? ownState.shading.specularAt(at[2]) : plain;
                        t.u = u, t.v = tv;
                        b.first.push_back(t);
                    }
                    if (!ok) {
                        b.first.resize(first);
                        continue;
                    }
                    for (int qn = 1; qn + 1 < piece.corners; ++qn) {  // a fan round the first corner
                        b.second.push_back(uint16_t(first));
                        b.second.push_back(uint16_t(first + size_t(qn)));
                        b.second.push_back(uint16_t(first + size_t(qn) + 1));
                    }
                }
            }
        }
    }
    for (auto& kv : buckets) emit(kv.first);
    if (vesselRec.draws().empty()) return true;
    flushDraws();  // the game's draws gathered so far are of its own vertices, uploaded before these
    prepareGeometry(vesselRec);
    if (vertexBase) {
        ownPass = true;
        for (const DrawCmd& d : vesselRec.draws()) draw(vesselRec, d);
        ownPass = false;
    }
    geometryList = 0;  // the game's record's vertices go up again with its next draw
    return !lost;
}

}  // namespace uagfx::gpu
