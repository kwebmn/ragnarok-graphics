// 3.0.24-beta.74 (the owner 29.11: «сделай просто дерижабли и чтобы их было видно на каждой карте и они двигались в
// небе»; the mock-ups at uaro.kiev.ua/docs/sky-flyers/): the 3D view's airships (core/airships) - the game's own model
// (MapWorld::airship) turned and moved on the processor each picture and drawn after the sky's haze (applySky3d): the
// haze is whole just past the 3D view's sight (1200 at first), and a ship 2000 off would be the horizon's colour
// alone - their own haze instead, by distance toward the horizon's colour, faded in and out at a pass's ends; behind
// the world drawn so far by its depth (placeView's: the game's near, squeezed past its far plane), the interface over
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>

#include "core/airships.hpp"
#include "core/own_ground.hpp"
#include "core/rsw.hpp"
#include "core/view3d.hpp"
#include "win/gpu/impl.hpp"
#include "win/log.hpp"

namespace uagfx::gpu {
namespace {

float smoothUnit(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

uint32_t seedOf(const std::string& map) {  // FNV-1a: the map's own passes
    uint32_t h = 2166136261u;
    for (const char c : map) h = (h ^ uint8_t(c)) * 16777619u;
    return h;
}

constexpr float kFadeIn = 4.0f;            // seconds a ship comes into the sky met mid-pass (a map begun, the switch)
constexpr float kHazeFrom = 700.0f;        // its own haze from this far off,
constexpr float kHazeWhole = 4200.0f;      // eased to the most at this far
constexpr float kHazeMost = 0.55f;         // of the horizon's colour at the most
constexpr float kFarthest = 3900.0f;       // past it none (the squeezed depth ends at own_ground::kMostDepth)

}  // namespace

bool Renderer::Impl::airshipsDue() const {
    return effects.airships && camera::wideView() && mapOutdoors && groundDrawn && !airshipsDone &&
           viewToWorldValid && modelStateKnown() && mapWorld.airship() != nullptr;
}

bool Renderer::Impl::drawAirships() {
    airshipsDone = true;
    const AirshipModel* model = mapWorld.airship();
    const rsw::World* world = mapWorld.world();
    own_ground::View view;
    if (!model || !world || model->mesh.batches.empty() || !own_ground::viewOf(viewToWorld, view)) return true;
    // its pictures on the card once a run (made again when the card let them go)
    bool up = airshipIds.size() == model->pictures.size();
    for (const uint32_t id : airshipIds) up = up && (!id || textures.count(id));
    if (!up) {
        airshipIds.clear();
        unsigned made = 0;
        for (const OwnGround::Picture& pic : model->pictures) {
            const uint32_t id = pic.levels.empty() ? 0 : ownTexture(pic.width, pic.height, int(pic.levels.size()));
            airshipIds.push_back(id);
            made += id ? 1 : 0;
            uploadLevels(id, pic);
        }
        LOG_INFO("airships: the model's pictures up - %u of %u", made, unsigned(model->pictures.size()));
    }
    const camera::Projection p = camera::projectionFor(gameWidth, gameHeight);
    const map::Axes axes = mapWorld.axes().known() ? mapWorld.axes() : map::Axes{1, 1, 1};
    const float sign[3] = {float(axes.x), float(axes.y), float(axes.z)};
    // the eye in the file's places and the ground under it (none read: the eye's own height less a body's)
    const float eye[3] = {viewToWorld[9] * sign[0], viewToWorld[10] * sign[1], viewToWorld[11] * sign[2]};
    float groundWorld = 0.0f;
    const float ground = mapWorld.groundAt(viewToWorld[9], viewToWorld[11], groundWorld) ? groundWorld * sign[1]
                                                                                         : eye[1] + 30.0f;
    // the map's light (file places, up along -y; the way to it) and its colours; the night dims them
    float toLight[3] = {0.0f, -1.0f, 0.0f};
    if (world->lightKnown) {
        float way[3];
        rsw::lightWay(world->lightLongitude, world->lightLatitude, way);
        for (int k = 0; k < 3; ++k) toLight[k] = -way[k];
    }
    const float night = float(std::clamp(effects.nightNow, 0, 100)) / 100.0f;
    const view3d::Sky sky = view3d::skyOf(night, false, overcastNow(), weather::gloomy(mapName));
    const float dim = 1.0f - 0.6f * night;
    const double seconds = double(GetTickCount64()) / 1000.0;
    const uint32_t seed = seedOf(mapName);
    const float start = p.nearZ + 0.5f, squeeze = own_ground::ownFrom(p);
    float cuts[2];
    const int cutCount = own_ground::pastCuts(start, squeeze, cuts);
    const terrain::Mesh& mesh = model->mesh;
    std::vector<std::vector<own_ground::Tl1>> verts(airshipIds.size());
    std::vector<std::vector<uint16_t>> idx(airshipIds.size());
    DrawSetup ms = modelState();
    ms.cull = d3d7::CULL_NONE;
    ms.zEnable = true;
    ms.zWrite = true;  // its own parts hide each other (the gondola behind the envelope); nothing 3D after it
    ms.blend = true;   // faded in and out at a pass's ends
    ms.srcBlend = d3d7::BLEND_SRCALPHA;
    ms.dstBlend = d3d7::BLEND_INVSRCALPHA;
    ms.alphaTest = true;  // the keyed texels (clear) write no depth
    ms.alphaFunc = d3d7::CMP_GREATER;
    ms.alphaRef = 0x08;
    ms.fog = false;        // its own haze below
    ms.stage[0].colorOp = d3d7::TOP_MODULATE;
    ms.stage[0].colorArg1 = d3d7::TA_TEXTURE;
    ms.stage[0].colorArg2 = d3d7::TA_DIFFUSE;
    ms.stage[0].alphaOp = d3d7::TOP_MODULATE;
    ms.stage[0].alphaArg1 = d3d7::TA_TEXTURE;
    ms.stage[0].alphaArg2 = d3d7::TA_DIFFUSE;
    ms.stage[0].mipFilter = d3d7::TFP_LINEAR;
    ms.stage[1].colorOp = ms.stage[1].alphaOp = d3d7::TOP_DISABLE;
    airRec.reset();
    const uint32_t state = airRec.addState(ms);
    const auto emit = [&](size_t t) {
        if (!idx[t].empty() && airshipIds[t]) {
            DrawCmd cmd;
            cmd.state = state;
            cmd.texture[0] = airshipIds[t];
            cmd.primitive = d3d7::PT_TRIANGLELIST;
            cmd.fvf = d3d7::FVF_TL1;
            airRec.draw(cmd, verts[t].data(), uint32_t(verts[t].size()), idx[t].data(), uint32_t(idx[t].size()));
        }
        verts[t].clear();
        idx[t].clear();
    };
    std::vector<float> seen;      // a ship's vertices in the view
    std::vector<uint32_t> tint;   // and their colours
    unsigned shown = 0;
    // 3.0.28-beta.28: how far the model reaches from its middle, whichever way it is turned
    if (airshipReachOf != model) {
        airshipReachOf = model;
        airshipReach = 0.0f;
        for (const terrain::Vertex& mv : mesh.vertices)
            airshipReach = std::max(airshipReach, std::sqrt(mv.pos[0] * mv.pos[0] + mv.pos[1] * mv.pos[1] +
                                                            mv.pos[2] * mv.pos[2]));
    }
    for (int k = 0; k < airships::kShips; ++k) {
        double along = 0.0;
        const int64_t number = airships::passAt(seconds, k, along);
        AirshipPass& a = airshipPasses[k];
        if (a.number != number || a.map != mapName) {
            // a pass begun over the eye; met mid-way (the map begun, the first picture, a pass missed) faded in
            const bool met = a.map != mapName || a.number == INT64_MIN || a.number + 1 != number;
            // 3.0.24-beta.75 (the owner: «чтобы дерижабли друг об друга не врезались»): its way kept clear of the
            // ships already in the sky while both fly (airships::clearFlight)
            std::vector<airships::Flight> others;
            for (int j = 0; j < airships::kShips; ++j)
                if (j != k && airshipPasses[j].map == mapName && airshipPasses[j].number != INT64_MIN)
                    others.push_back(airshipPasses[j].flight);
            a.number = number;
            a.map = mapName;
            a.flight = airships::clearFlight(seed, k, number, eye[0], eye[2], ground,
                                             seconds - along * airships::passSeconds(), others);
            a.since = met ? seconds : -1.0;
        }
        airships::Ship ship;
        if (!airships::shipAt(a.flight, seconds, ship)) continue;
        if (a.since >= 0.0) ship.fade *= smoothUnit(float((seconds - a.since) / kFadeIn));
        if (ship.fade < 0.01f) continue;
        const float r = ship.yaw * 3.14159265f / 180.0f, c = std::cos(r), s = std::sin(r);
        const float dx = ship.pos[0] - eye[0], dy = ship.pos[1] - eye[1], dz = ship.pos[2] - eye[2];
        const float away = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (away > kFarthest) continue;
        // 3.0.24-beta.83 (the desktop check 29.11: a ship over alberta's sea a white ghost - its fade's see-through and
        // the horizon's colour together): its own haze only with the far land's ([view3d] haze, off since .78)
        const float haze = effects.view3dHaze ? kHazeMost * smoothUnit((away - kHazeFrom) / (kHazeWhole - kHazeFrom))
                                              : 0.0f;
        const uint32_t alpha = uint32_t(std::clamp(ship.fade * 255.0f, 0.0f, 255.0f) + 0.5f) << 24;
        // 3.0.24-beta.78: lowered as the far land under it is (the bend at its middle: the ship kept whole)
        const float sink = own_ground::bendDrop(farBend, ship.pos[0], ship.pos[2]);
        // 3.0.28-beta.28: none of it in the picture - not placed (each ship was, those behind the back too)
        const float centre[3] = {ship.pos[0] * sign[0], (ship.pos[1] + sink) * sign[1], ship.pos[2] * sign[2]};
        float lo[3], hi[3], nearest = 0.0f, farthest = 0.0f;
        for (int e = 0; e < 3; ++e) lo[e] = centre[e] - airshipReach, hi[e] = centre[e] + airshipReach;
        if (!own_ground::boxInView(view, p, gameWidth, gameHeight, lo, hi, 1e30f, nearest, &farthest)) continue;
        // its vertices turned as rsw::placeInMap turns (x' = c x + s z, z' = -s x + c z), moved, into the view; lit
        seen.resize(mesh.vertices.size() * 3);
        tint.resize(mesh.vertices.size());
        for (size_t v = 0; v < mesh.vertices.size(); ++v) {
            const terrain::Vertex& mv = mesh.vertices[v];
            const float f[3] = {c * mv.pos[0] + s * mv.pos[2] + ship.pos[0], mv.pos[1] + ship.pos[1] + sink,
                                -s * mv.pos[0] + c * mv.pos[2] + ship.pos[2]};
            const float w[3] = {f[0] * sign[0], f[1] * sign[1], f[2] * sign[2]};
            own_ground::toView(view, w, &seen[v * 3]);
            const float n[3] = {c * mv.normal[0] + s * mv.normal[2], mv.normal[1], -s * mv.normal[0] + c * mv.normal[2]};
            const float facing = std::fabs(n[0] * toLight[0] + n[1] * toLight[1] + n[2] * toLight[2]);
            uint32_t rgb = 0;
            for (int ch = 0; ch < 3; ++ch) {
                const float lit = std::min(1.0f, (world->lightAmbient[ch] + world->lightDiffuse[ch] * facing) * dim);
                const float out = lit + (sky.horizon[ch] - lit) * haze;
                rgb |= uint32_t(std::clamp(out * 255.0f, 0.0f, 255.0f) + 0.5f) << ((2 - ch) * 8);
            }
            tint[v] = alpha | rgb;
        }
        const auto corner = [&](const float at[3], uint32_t colour, float u, float v, own_ground::Tl1& t) {
            own_ground::Tl2 placed;
            if (!own_ground::placeView(p, at, placed)) return false;
            t.x = placed.x, t.y = placed.y, t.z = placed.z, t.rhw = placed.rhw;
            t.diffuse = colour;
            t.specular = 0xFF000000u;
            t.u = u, t.v = v;
            return true;
        };
        // 3.0.28-beta.28: the whole of it one side of the squeeze, before the eye (nearly always): each vertex placed
        // once, its triangles as the model has them - nothing to cut
        const bool whole = nearest > start && (farthest <= squeeze || nearest >= squeeze || cutCount < 2);
        for (const terrain::Batch& bt : mesh.batches) {
            if (bt.texture < 0 || size_t(bt.texture) >= airshipIds.size()) continue;
            const size_t tex = size_t(bt.texture);
            if (whole && bt.indexCount >= 3) {
                uint32_t used = 0;
                for (uint32_t i = 0; i < bt.indexCount; ++i)
                    used = std::max(used, uint32_t(mesh.indices[bt.firstIndex + i]) + 1);
                if (used <= 65535) {
                    if (verts[tex].size() + used > 65535) emit(tex);
                    const size_t base = verts[tex].size();
                    verts[tex].resize(base + used);
                    bool ok = true;
                    for (uint32_t v = 0; v < used && ok; ++v) {
                        const size_t of = size_t(bt.firstVertex) + v;
                        const terrain::Vertex& mv = mesh.vertices[of];
                        ok = corner(&seen[of * 3], tint[of], mv.uv[0], mv.uv[1], verts[tex][base + v]);
                    }
                    if (ok) {
                        for (uint32_t i = 0; i + 3 <= bt.indexCount; i += 3)
                            for (uint32_t n = 0; n < 3; ++n)
                                idx[tex].push_back(uint16_t(base + mesh.indices[bt.firstIndex + i + n]));
                        continue;
                    }
                    verts[tex].resize(base);
                }
            }
            for (uint32_t i = bt.firstIndex; i + 3 <= bt.firstIndex + bt.indexCount; i += 3) {
                const uint32_t lv[3] = {bt.firstVertex + mesh.indices[i], bt.firstVertex + mesh.indices[i + 1],
                                        bt.firstVertex + mesh.indices[i + 2]};
                const float zd[3] = {seen[size_t(lv[0]) * 3 + 2], seen[size_t(lv[1]) * 3 + 2],
                                     seen[size_t(lv[2]) * 3 + 2]};
                if (std::max({zd[0], zd[1], zd[2]}) < start) continue;  // behind the eye
                // its pieces past the near plane, each one side of the squeeze (own_ground::cutByDepths)
                own_ground::DepthPiece pieces[own_ground::kMostDepthPieces];
                const int made = own_ground::cutByDepths(zd, cuts, cutCount, pieces);
                for (int pc = 0; pc < made; ++pc) {
                    const own_ground::DepthPiece& piece = pieces[pc];
                    if (piece.band < 1 || piece.corners < 3) continue;
                    if (verts[tex].size() + size_t(piece.corners) > 65535) emit(tex);
                    const size_t base = verts[tex].size();
                    bool ok = true;
                    for (int q = 0; q < piece.corners && ok; ++q) {
                        float at[3] = {0, 0, 0}, u = 0.0f, v = 0.0f, ch[4] = {0, 0, 0, 0};
                        for (int j = 0; j < 3; ++j) {
                            const terrain::Vertex& mv = mesh.vertices[lv[j]];
                            for (int e = 0; e < 3; ++e) at[e] += piece.share[q][j] * seen[size_t(lv[j]) * 3 + e];
                            u += piece.share[q][j] * mv.uv[0];
                            v += piece.share[q][j] * mv.uv[1];
                            for (int n = 0; n < 4; ++n)
                                ch[n] += piece.share[q][j] * float((tint[lv[j]] >> (n * 8)) & 0xFF);
                        }
                        uint32_t colour = 0;
                        for (int n = 0; n < 4; ++n) colour |= uint32_t(std::clamp(int(ch[n] + 0.5f), 0, 255)) << (n * 8);
                        own_ground::Tl1 t{};
                        ok = corner(at, colour, u, v, t);
                        verts[tex].push_back(t);
                    }
                    if (!ok) {
                        verts[tex].resize(base);
                        continue;
                    }
                    for (int q = 1; q + 1 < piece.corners; ++q) {  // a fan round the first corner
                        idx[tex].push_back(uint16_t(base));
                        idx[tex].push_back(uint16_t(base + size_t(q)));
                        idx[tex].push_back(uint16_t(base + size_t(q) + 1));
                    }
                }
            }
        }
        ++shown;
    }
    for (size_t t = 0; t < idx.size(); ++t) emit(t);
    if (airshipsTold != mapName) {
        airshipsTold = mapName;
        LOG_INFO("airships: %s - %d of them crossing its sky in the 3D view (%u in it now)", mapName.c_str(),
                 airships::kShips, shown);
    }
    if (airRec.draws().empty()) return true;
    flushDraws();  // the draws gathered so far are of their own vertices, uploaded before these
    prepareGeometry(airRec);
    if (!vertexBase) return true;
    ownPass = true;
    for (const DrawCmd& d : airRec.draws()) draw(airRec, d);
    ownPass = false;
    geometryList = 0;  // the game's record's vertices go up again with its next draw
    return true;
}

}  // namespace uagfx::gpu
