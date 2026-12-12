// 3.0.25-beta.46 (the owner 12.12 «делай 1,4,5,6» - the Christmas ideas' 1: «сани Санты над городом ... в праздничные
// ночи сани с оленями пролетают по небу под звон бубенцов»): the 3D view's Santa sleigh (core/sleigh) - Lutie's model
// (MapWorld::sleigh) turned and moved on the processor each picture as the airships are, lit by the map's light and
// dimmed by the night less than the land; Lutie's reindeer two by two ahead of it and Santa in it, the NPCs' own
// sprites turned to the eye as the game turns them (their 3/4 views) and drawn as the game draws sprites, upright on
// the screen at their feet's depth (Santa's legs behind the sleigh's sides); the reins from its front to them; a
// golden trail behind it, added over the sky. After the airships, behind the world drawn so far by its depth; its
// bells are the game process's (win/sound_engine, by the same clock)
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>

#include "core/own_ground.hpp"
#include "core/rsw.hpp"
#include "core/sleigh.hpp"
#include "core/view3d.hpp"
#include "win/gpu/impl.hpp"
#include "win/log.hpp"

namespace uagfx::gpu {
namespace {

constexpr float kFadeIn = 4.0f;       // seconds a pass met mid-way comes into the sky (a map begun, the night come)
constexpr float kNightDim = 0.45f;    // the night dims it this much at its darkest (the land 0.6): seen in the sky
// 3.0.25-beta.47 (the mock-up of .46's numbers, Prontera at night: 18 a second, 2.2 s, 1.3 across - a few faint
// dots, no trail): as many again, longer, bigger and each its own size
constexpr double kTrailRate = 40.0;   // the trail's sparks a second
constexpr double kTrailSeconds = 2.6; // each one's life
constexpr float kSparkSize = 3.0f;    // world units across at its middle size (0.5 - 1.5 of it), before sleigh::kScale
constexpr float kSparkFall = 3.0f;    // world units a spark sinks a second squared
constexpr float kReinWidth = 0.3f;    // world units, before sleigh::kScale
constexpr float kChest = 6.5f;        // a reindeer's harness over its feet, world units before sleigh::kScale

float smoothUnit(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
uint32_t hash32(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    return x ^ (x >> 16);
}
float unitOf(uint32_t h) { return float(h >> 8) / 16777216.0f; }

// a point of the model's own places (unturned, unscaled; up along -y) on the sleigh: scaled, turned as rsw turns
// (x' = c x + s z, z' = -s x + c z), moved
void onSleigh(const sleigh::Sleigh& at, const float m[3], float out[3]) {
    const float r = at.yaw * 3.14159265f / 180.0f, c = std::cos(r), s = std::sin(r);
    const float x = m[0] * sleigh::kScale, y = m[1] * sleigh::kScale, z = m[2] * sleigh::kScale;
    out[0] = c * x + s * z + at.pos[0];
    out[1] = y + at.pos[1];
    out[2] = -s * x + c * z + at.pos[2];
}

struct Bucket {
    uint32_t state = 0, texture = 0;
    std::vector<own_ground::Tl1> v;
    std::vector<uint16_t> i;
};

}  // namespace

bool Renderer::Impl::sleighDue() const {
    return !sleighDone && camera::wideView() && mapOutdoors && groundDrawn && viewToWorldValid &&
           ownState.modelLikeKnown && mapWorld.sleigh() != nullptr && sleighWanted();
}

bool Renderer::Impl::drawSleigh() {
    sleighDone = true;
    const SleighModel* model = mapWorld.sleigh();
    const rsw::World* world = mapWorld.world();
    own_ground::View view;
    if (!model || !world || model->sleigh.mesh.batches.empty() || !own_ground::viewOf(viewToWorld, view)) return true;
    const double seconds = double(GetTickCount64()) / 1000.0;
    double along = 0.0;
    // 3.0.25-beta.48: its clock shifted by Ctrl+Shift+S (the game process's, the bells' alike)
    const int64_t number = sleigh::passAt(seconds + double(effects.sleighShift) / 1000.0, along);
    if (number < 0) return true;  // an empty sky between two passes
    const map::Axes axes = mapWorld.axes().known() ? mapWorld.axes() : map::Axes{1, 1, 1};
    const float sign[3] = {float(axes.x), float(axes.y), float(axes.z)};
    const float eye[3] = {viewToWorld[9] * sign[0], viewToWorld[10] * sign[1], viewToWorld[11] * sign[2]};
    // a pass begun: ahead of the eye as it looks now; met mid-way faded in
    if (sleighPass.number != number || sleighPass.map != mapName) {
        float groundWorld = 0.0f;
        const float ground = mapWorld.groundAt(viewToWorld[9], viewToWorld[11], groundWorld) ? groundWorld * sign[1]
                                                                                             : eye[1] + 30.0f;
        const float forward[2] = {viewToWorld[6] * sign[0], viewToWorld[8] * sign[2]};
        sleighPass.number = number;
        sleighPass.map = mapName;
        sleighPass.pass = sleigh::passOf(number, forward[0], forward[1]);
        sleighPass.place[0] = eye[0];
        sleighPass.place[1] = eye[2];
        sleighPass.ground = ground;
        sleighPass.since = along > double(sleigh::kFadeShare) * 0.5 ? seconds : -1.0;
        const sleigh::Pass& p = sleighPass.pass;
        LOG_INFO("sleigh: %s - Santa's sleigh crosses the sky from the %s, %.0f ahead, %.0f up, %.0f s (pass %lld%s)",
                 mapName.c_str(), sleigh::leftToRight(number) ? "left" : "right",
                 std::hypot(p.middle[0], p.middle[1]), p.height, sleigh::passSeconds() * (1.0 - along),
                 static_cast<long long>(number), sleighPass.since >= 0.0 ? ", met mid-way" : "");
    }
    sleigh::Sleigh at = sleigh::placeOn(sleighPass.pass, sleighPass.place[0], sleighPass.place[1], sleighPass.ground,
                                        along, seconds);
    at.pos[1] += own_ground::bendDrop(farBend, at.pos[0], at.pos[2]);  // lowered as the far land under it, as the ships
    float fade = at.fade;
    if (sleighPass.since >= 0.0) fade *= smoothUnit(float((seconds - sleighPass.since) / kFadeIn));
    if (fade < 0.01f) return true;
    // the pictures on the card once a run (made again when the card let them go)
    // (the model's as the airship's - the AI pack may know them; the sprites' the driver's own: as read)
    const auto upPictures = [&](const std::vector<OwnGround::Picture>& pictures, std::vector<uint32_t>& ids, bool own) {
        bool up = ids.size() == pictures.size();
        for (const uint32_t id : ids) up = up && (!id || textures.count(id));
        if (up) return 0u;
        ids.clear();
        airUploads.reset();
        unsigned made = 0;
        for (const OwnGround::Picture& pic : pictures) {
            const uint32_t id = pic.levels.empty() ? 0 : ownTexture(pic.width, pic.height, int(pic.levels.size()));
            ids.push_back(id);
            made += id ? 1 : 0;
            for (size_t l = 0; id && l < pic.levels.size(); ++l) {
                const int w = std::max(pic.width >> l, 1), h = std::max(pic.height >> l, 1);
                if (pic.levels[l].size() != size_t(w) * size_t(h)) break;
                if (own) airUploads.uploadOwn(id, uint32_t(l), Rect{0, 0, w, h}, pic.levels[l].data());
                else
                    airUploads.upload(id, uint32_t(l), Rect{0, 0, w, h}, pic.levels[l].data(), {},
                                      l == 0 ? PixelFormat::A1R5G5B5 : PixelFormat::Unknown);
            }
        }
        for (const UploadCmd& u : airUploads.uploads()) upload(airUploads, u);
        airUploads.reset();
        return made + 1;
    };
    const unsigned madeModel = upPictures(model->sleigh.pictures, sleighIds, false);
    const unsigned madeDeer = upPictures(model->reindeer.pictures, reindeerIds, true);
    const unsigned madeSanta = upPictures(model->santa.pictures, santaIds, true);
    if (!sleighDot || !textures.count(sleighDot) || !sleighWhite || !textures.count(sleighWhite)) {
        // the trail's spark: a soft round dot, white (tinted by its vertices); the reins' plain white
        constexpr int kDot = 32;
        std::vector<uint32_t> dot(size_t(kDot) * kDot);
        for (int y = 0; y < kDot; ++y)
            for (int x = 0; x < kDot; ++x) {
                const float dx = (float(x) + 0.5f) / kDot * 2.0f - 1.0f, dy = (float(y) + 0.5f) / kDot * 2.0f - 1.0f;
                const float r2 = dx * dx + dy * dy;
                const float a = std::clamp(std::exp(-r2 * 7.0f) * 1.05f - 0.05f * r2, 0.0f, 1.0f);
                dot[size_t(y) * kDot + x] = uint32_t(a * 255.0f + 0.5f) << 24 | 0xFFFFFFu;
            }
        const std::vector<uint32_t> white(16, 0xFFFFFFFFu);
        sleighDot = ownTexture(kDot, kDot, 1);
        sleighWhite = ownTexture(4, 4, 1);
        airUploads.reset();
        if (sleighDot) airUploads.uploadOwn(sleighDot, 0, Rect{0, 0, kDot, kDot}, dot.data());
        if (sleighWhite) airUploads.uploadOwn(sleighWhite, 0, Rect{0, 0, 4, 4}, white.data());
        for (const UploadCmd& u : airUploads.uploads()) upload(airUploads, u);
        airUploads.reset();
    }
    if (madeModel || madeDeer || madeSanta)
        LOG_INFO("sleigh: its pictures up - the sleigh %u of %u, the reindeer %u, Santa %u",
                 madeModel ? madeModel - 1 : 0, unsigned(model->sleigh.pictures.size()), madeDeer ? madeDeer - 1 : 0,
                 madeSanta ? madeSanta - 1 : 0);
    const camera::Projection p = camera::projectionFor(gameWidth, gameHeight);
    const float focal = std::fabs(p.f1);
    // the map's light (file places, up along -y; the way to it) and its colours; the night dims them
    float toLight[3] = {0.0f, -1.0f, 0.0f};
    if (world->lightKnown) {
        float way[3];
        rsw::lightWay(world->lightLongitude, world->lightLatitude, way);
        for (int k = 0; k < 3; ++k) toLight[k] = -way[k];
    }
    const float night = float(std::clamp(effects.nightNow, 0, 100)) / 100.0f;
    const float dim = 1.0f - kNightDim * night;
    const uint32_t alpha = uint32_t(std::clamp(fade * 255.0f, 0.0f, 255.0f) + 0.5f) << 24;
    const float start = p.nearZ + 0.5f, squeeze = own_ground::ownFrom(p);
    float cuts[2];
    const int cutCount = own_ground::pastCuts(start, squeeze, cuts);
    // a point of the file's places in the view (and on the screen)
    const auto seenAt = [&](const float f[3], float out[3]) {
        const float w[3] = {f[0] * sign[0], f[1] * sign[1], f[2] * sign[2]};
        own_ground::toView(view, w, out);
    };
    const auto onScreen = [&](const float v[3], own_ground::Tl2& placed) {
        return v[2] > start && own_ground::placeView(p, v, placed);
    };
    // the states: the model and the sprites as the game's models (blended for the fade, the keyed texels clear and
    // writing no depth), the reins alike, the sparks added
    DrawSetup ms = ownState.modelLike;
    ms.cull = d3d7::CULL_NONE;
    ms.zEnable = true;
    ms.zWrite = true;
    ms.blend = true;
    ms.srcBlend = d3d7::BLEND_SRCALPHA;
    ms.dstBlend = d3d7::BLEND_INVSRCALPHA;
    ms.alphaTest = true;
    ms.alphaFunc = d3d7::CMP_GREATER;
    ms.alphaRef = 0x08;
    ms.fog = false;
    ms.stage[0].colorOp = d3d7::TOP_MODULATE;
    ms.stage[0].colorArg1 = d3d7::TA_TEXTURE;
    ms.stage[0].colorArg2 = d3d7::TA_DIFFUSE;
    ms.stage[0].alphaOp = d3d7::TOP_MODULATE;
    ms.stage[0].alphaArg1 = d3d7::TA_TEXTURE;
    ms.stage[0].alphaArg2 = d3d7::TA_DIFFUSE;
    ms.stage[0].mipFilter = d3d7::TFP_LINEAR;
    ms.stage[1].colorOp = ms.stage[1].alphaOp = d3d7::TOP_DISABLE;
    DrawSetup glow = ms;
    glow.zWrite = false;
    glow.alphaTest = false;
    glow.dstBlend = d3d7::BLEND_ONE;
    sleighRec.reset();
    const uint32_t solid = sleighRec.addState(ms), added = sleighRec.addState(glow);
    std::vector<Bucket> buckets;
    const auto bucketOf = [&](uint32_t state, uint32_t texture) -> Bucket& {
        for (Bucket& b : buckets)
            if (b.state == state && b.texture == texture && b.v.size() + 8 < 65535) return b;
        buckets.push_back(Bucket{state, texture, {}, {}});
        return buckets.back();
    };
    const auto quad = [&](uint32_t state, uint32_t texture, const own_ground::Tl1 (&c)[4]) {
        Bucket& b = bucketOf(state, texture);
        const uint16_t first = uint16_t(b.v.size());
        b.v.insert(b.v.end(), c, c + 4);
        for (const int k : {0, 1, 2, 0, 2, 3}) b.i.push_back(uint16_t(first + k));
    };
    const auto corner = [](const own_ground::Tl2& at, float x, float y, uint32_t colour, float u, float v) {
        own_ground::Tl1 t{};
        t.x = x, t.y = y, t.z = at.z, t.rhw = at.rhw;
        t.diffuse = colour;
        t.specular = 0xFF000000u;
        t.u = u, t.v = v;
        return t;
    };
    // 1. the sleigh: its vertices turned, moved and lit (the model's pictures)
    const terrain::Mesh& mesh = model->sleigh.mesh;
    {
        const float r = at.yaw * 3.14159265f / 180.0f, c = std::cos(r), s = std::sin(r);
        std::vector<float> seen(mesh.vertices.size() * 3);
        std::vector<uint32_t> tint(mesh.vertices.size());
        for (size_t v = 0; v < mesh.vertices.size(); ++v) {
            const terrain::Vertex& mv = mesh.vertices[v];
            const float f[3] = {c * mv.pos[0] + s * mv.pos[2] + at.pos[0], mv.pos[1] + at.pos[1],
                                -s * mv.pos[0] + c * mv.pos[2] + at.pos[2]};
            seenAt(f, &seen[v * 3]);
            const float n[3] = {c * mv.normal[0] + s * mv.normal[2], mv.normal[1],
                                -s * mv.normal[0] + c * mv.normal[2]};
            const float facing = std::fabs(n[0] * toLight[0] + n[1] * toLight[1] + n[2] * toLight[2]);
            uint32_t rgb = 0;
            for (int ch = 0; ch < 3; ++ch) {
                const float lit = std::min(1.0f, (world->lightAmbient[ch] + world->lightDiffuse[ch] * facing) * dim);
                rgb |= uint32_t(std::clamp(lit * 255.0f, 0.0f, 255.0f) + 0.5f) << ((2 - ch) * 8);
            }
            tint[v] = alpha | rgb;
        }
        for (const terrain::Batch& bt : mesh.batches) {
            if (bt.texture < 0 || size_t(bt.texture) >= sleighIds.size() || !sleighIds[size_t(bt.texture)]) continue;
            const uint32_t texture = sleighIds[size_t(bt.texture)];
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
                    Bucket& b = bucketOf(solid, texture);
                    const size_t base = b.v.size();
                    bool ok = true;
                    for (int q = 0; q < piece.corners && ok; ++q) {
                        float pt[3] = {0, 0, 0}, u = 0.0f, tv = 0.0f, ch[4] = {0, 0, 0, 0};
                        for (int j = 0; j < 3; ++j) {
                            const terrain::Vertex& mv = mesh.vertices[lv[j]];
                            for (int e = 0; e < 3; ++e) pt[e] += piece.share[q][j] * seen[size_t(lv[j]) * 3 + e];
                            u += piece.share[q][j] * mv.uv[0];
                            tv += piece.share[q][j] * mv.uv[1];
                            for (int k = 0; k < 4; ++k)
                                ch[k] += piece.share[q][j] * float((tint[lv[j]] >> (k * 8)) & 0xFF);
                        }
                        uint32_t colour = 0;
                        for (int k = 0; k < 4; ++k)
                            colour |= uint32_t(std::clamp(int(ch[k] + 0.5f), 0, 255)) << (k * 8);
                        own_ground::Tl2 placed;
                        if (!own_ground::placeView(p, pt, placed)) {
                            ok = false;
                            break;
                        }
                        b.v.push_back(corner(placed, placed.x, placed.y, colour, u, tv));
                    }
                    if (!ok) {
                        b.v.resize(base);
                        continue;
                    }
                    for (int q = 1; q + 1 < piece.corners; ++q) {  // a fan round the first corner
                        b.i.push_back(uint16_t(base));
                        b.i.push_back(uint16_t(base + size_t(q)));
                        b.i.push_back(uint16_t(base + size_t(q) + 1));
                    }
                }
            }
        }
    }
    // the way it flies in the view's axes (x to the screen's right, z away): which of the sprites' views shows
    float heading[3];
    {
        const float a[3] = {at.pos[0], at.pos[1], at.pos[2]};
        const float b[3] = {at.pos[0] + sleighPass.pass.way[0], at.pos[1], at.pos[2] + sleighPass.pass.way[1]};
        float va[3], vb[3];
        seenAt(a, va);
        seenAt(b, vb);
        for (int k = 0; k < 3; ++k) heading[k] = vb[k] - va[k];
    }
    const int action = sleigh::facing(p.f0 < 0.0f ? -heading[0] : heading[0], heading[2]);
    // 2. who rides: each one's frame drawn as the game draws a sprite - its layers upright on the screen round its
    // feet, at their depth
    const uint8_t grey = uint8_t(std::clamp(dim * 255.0f, 0.0f, 255.0f) + 0.5f);
    float harness[4][3];  // the reindeer's, for the reins (the file's places)
    int deer = 0;
    for (const sleigh::Rider& rider : sleigh::riders()) {
        const bool isDeer = rider.who == sleigh::Who::Reindeer;
        const SleighModel::Sprite& sp = isDeer ? model->reindeer : model->santa;
        const std::vector<uint32_t>& ids = isDeer ? reindeerIds : santaIds;
        float feet[3] = {rider.at[0], rider.at[1], rider.at[2]};
        if (isDeer) {  // bounding: up and down in arcs, each its own beat
            const float beat = float(std::fmod(seconds * sleigh::kGallop + double(rider.phase), 1.0));
            feet[1] -= sleigh::kGallopUp * std::fabs(std::sin(3.14159265f * beat));
        }
        float f[3], v[3];
        onSleigh(at, feet, f);
        if (isDeer && deer < 4) {
            const float chest[3] = {feet[0] + 2.0f, feet[1] - kChest, feet[2]};
            onSleigh(at, chest, harness[deer++]);
        }
        if (sp.act.actions.empty() || ids.empty()) continue;
        seenAt(f, v);
        own_ground::Tl2 placed;
        if (!onScreen(v, placed)) continue;
        const std::vector<spritefile::Frame>& frames = sp.act.actions[size_t(action) % sp.act.actions.size()];
        if (frames.empty()) continue;
        const size_t a = size_t(action) % sp.act.actions.size();
        const double step = (a < sp.act.intervals.size() && sp.act.intervals[a] > 0.0f ? sp.act.intervals[a] : 4.0f) *
                            0.025;  // the game's 25 ms a step
        const spritefile::Frame& frame = frames[size_t(std::fmod(seconds / step, double(frames.size())))];
        const float k = sleigh::kSpritePixel * sleigh::kScale * focal / v[2];  // the screen's pixels a sprite's pixel
        for (const spritefile::Layer& ly : frame.layers) {
            if (ly.type != 0 || ly.index < 0 || size_t(ly.index) >= ids.size() || !ids[size_t(ly.index)]) continue;
            const OwnGround::Picture& pic = sp.pictures[size_t(ly.index)];
            const float hw = 0.5f * float(pic.width) * ly.scaleX * k, hh = 0.5f * float(pic.height) * ly.scaleY * k;
            const float cx = placed.x + float(ly.x) * k, cy = placed.y + float(ly.y) * k;
            const uint32_t t = ly.tint;
            const uint32_t colour =
                (uint32_t(float(t >> 24) * fade + 0.5f) << 24) | (uint32_t(((t >> 16) & 0xFF) * grey / 255) << 16) |
                (uint32_t(((t >> 8) & 0xFF) * grey / 255) << 8) | uint32_t((t & 0xFF) * grey / 255);
            const float u0 = ly.mirror ? 1.0f : 0.0f, u1 = ly.mirror ? 0.0f : 1.0f;
            const own_ground::Tl1 c[4] = {corner(placed, cx - hw, cy - hh, colour, u0, 0.0f),
                                          corner(placed, cx + hw, cy - hh, colour, u1, 0.0f),
                                          corner(placed, cx + hw, cy + hh, colour, u1, 1.0f),
                                          corner(placed, cx - hw, cy + hh, colour, u0, 1.0f)};
            quad(solid, ids[size_t(ly.index)], c);
        }
    }
    // 3. the reins: from the sleigh's front to the near pair, from it to the far pair, a thin dark leather line each
    if (sleighWhite && deer == 4) {
        const uint32_t leather = alpha | uint32_t(0x5A * dim) << 16 | uint32_t(0x2C * dim) << 8 | uint32_t(0x1C * dim);
        const auto rein = [&](const float a[3], const float b[3]) {
            float va[3], vb[3];
            seenAt(a, va);
            seenAt(b, vb);
            own_ground::Tl2 pa, pb;
            if (!onScreen(va, pa) || !onScreen(vb, pb)) return;
            float dx = pb.x - pa.x, dy = pb.y - pa.y;
            const float len = std::hypot(dx, dy);
            if (len < 0.5f) return;
            dx /= len, dy /= len;
            const float half = std::max(0.6f, 0.5f * kReinWidth * sleigh::kScale * focal * 2.0f / (va[2] + vb[2]));
            const own_ground::Tl1 c[4] = {corner(pa, pa.x - dy * half, pa.y + dx * half, leather, 0.5f, 0.5f),
                                          corner(pb, pb.x - dy * half, pb.y + dx * half, leather, 0.5f, 0.5f),
                                          corner(pb, pb.x + dy * half, pb.y - dx * half, leather, 0.5f, 0.5f),
                                          corner(pa, pa.x + dy * half, pa.y - dx * half, leather, 0.5f, 0.5f)};
            quad(solid, sleighWhite, c);
        };
        for (int side = 0; side < 2; ++side) {
            const float front[3] = {sleigh::kNose + 1.0f, -7.0f, side ? 3.0f : -3.0f};
            float f[3];
            onSleigh(at, front, f);
            rein(f, harness[side]);               // the near pair (riders 0, 1)
            rein(harness[side], harness[2 + side]);  // on to the far pair (2, 3)
        }
    }
    // 4. the trail: sparks let go from behind the sleigh kTrailRate a second, each sinking and dimming as it ages
    if (sleighDot && effects.holidaySleighTrail) {  // its own box
        const double pass = sleigh::passSeconds();
        const double now = along * pass;  // seconds into the pass
        const int64_t last = int64_t(std::floor(now * kTrailRate));
        for (int64_t j = last; j >= 0 && double(j) / kTrailRate > now - kTrailSeconds; --j) {
            const double born = double(j) / kTrailRate, age = now - born;
            sleigh::Sleigh then = sleigh::placeOn(sleighPass.pass, sleighPass.place[0], sleighPass.place[1],
                                                  sleighPass.ground, born / pass, seconds - age);
            then.pos[1] += own_ground::bendDrop(farBend, then.pos[0], then.pos[2]);
            const uint32_t h = hash32(uint32_t(j) * 2654435761u ^ uint32_t(number));
            const float back[3] = {15.0f + 3.0f * unitOf(h), -4.0f - 4.0f * unitOf(hash32(h + 1)),
                                   (unitOf(hash32(h + 2)) - 0.5f) * 8.0f};
            float f[3], v[3];
            onSleigh(then, back, f);
            f[1] += kSparkFall * float(age * age) * sleigh::kScale;  // sinking (up along -y)
            seenAt(f, v);
            own_ground::Tl2 placed;
            if (!onScreen(v, placed)) continue;
            const float life = float(1.0 - age / kTrailSeconds);
            const float turn = float(std::fmod(seconds * 9.0 + double(j) * 1.7, 6.2831853));
            const float twinkle = 0.65f + 0.35f * std::sin(turn);
            const float bright = std::clamp(life * twinkle * fade, 0.0f, 1.0f);
            const float own = 0.5f + unitOf(hash32(h + 3));  // its own size
            const float half =
                std::max(1.2f, 0.5f * kSparkSize * own * sleigh::kScale * focal / v[2] * (0.6f + 0.4f * life));
            const uint32_t colour = uint32_t(bright * 255.0f + 0.5f) << 24 | 0xFFE6A0u;  // gold
            const own_ground::Tl1 c[4] = {corner(placed, placed.x - half, placed.y - half, colour, 0.0f, 0.0f),
                                          corner(placed, placed.x + half, placed.y - half, colour, 1.0f, 0.0f),
                                          corner(placed, placed.x + half, placed.y + half, colour, 1.0f, 1.0f),
                                          corner(placed, placed.x - half, placed.y + half, colour, 0.0f, 1.0f)};
            quad(added, sleighDot, c);
        }
    }
    for (Bucket& b : buckets) {
        if (b.i.empty() || !b.texture) continue;
        DrawCmd cmd;
        cmd.state = b.state;
        cmd.texture[0] = b.texture;
        cmd.primitive = d3d7::PT_TRIANGLELIST;
        cmd.fvf = d3d7::FVF_TL1;
        sleighRec.draw(cmd, b.v.data(), uint32_t(b.v.size()), b.i.data(), uint32_t(b.i.size()));
    }
    if (sleighTold != mapName) {
        sleighTold = mapName;
        LOG_INFO("sleigh: %s - in its sky (%zu draws: the sleigh, %s, the reins, the trail)", mapName.c_str(),
                 sleighRec.draws().size(), model->reindeer.pictures.empty() ? "no reindeer" : "its reindeer and Santa");
    }
    if (sleighRec.draws().empty()) return true;
    flushDraws();  // the draws gathered so far are of their own vertices, uploaded before these
    prepareGeometry(sleighRec);
    if (!vertexBase) return true;
    ownPass = true;
    for (const DrawCmd& d : sleighRec.draws()) draw(sleighRec, d);
    ownPass = false;
    geometryList = 0;  // the game's record's vertices go up again with its next draw
    return true;
}

}  // namespace uagfx::gpu
