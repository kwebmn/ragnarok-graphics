#include "core/breath.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>

#include "core/ai/kinds.hpp"
#include "core/effect_exe.hpp"

namespace uagfx::breath {
namespace {

uint32_t hash(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

float unit(uint32_t x) { return float(hash(x) >> 8) / float(1u << 24); }  // 0-1

}  // namespace

void charactersOf(const FrameRecord& rec, size_t from, const TextureOf& texture, unsigned wanted,
                  std::vector<actor_shadows::Blob>& blobs, std::vector<actor_shadows::Layer>& layers) {
    blobs.clear();
    layers.clear();
    static const std::vector<SpriteCell> kNoCells;
    std::unordered_map<uint32_t, std::vector<SpriteCell>> cells;  // what each cache's cells hold as the record goes on
    const std::vector<uint8_t>& v = rec.vertexBytes();
    bool started = false;
    for (const Command& cmd : rec.commands()) {
        if (cmd.type == Cmd::Draw && cmd.index == from) started = true;
        if (!started) continue;
        if (cmd.type == Cmd::Upload) {
            const UploadCmd& u = rec.uploads()[cmd.index];
            if (!u.slotCount) continue;
            auto it = cells.find(u.texture);
            if (it == cells.end()) {
                TextureCells t;
                it = cells.emplace(u.texture, texture(u.texture, t) && t.cells ? *t.cells : kNoCells).first;
            }
            spriteCellsWritten(it->second, rec.slots().data() + u.firstSlot, u.slotCount);
            continue;
        }
        if (cmd.type != Cmd::Draw) continue;
        const DrawCmd& d = rec.draws()[cmd.index];
        if (rec.states()[d.state].ui || d.vertexCount != 4 || !d.texture[0]) continue;
        const size_t stride = FrameRecord::stride(d.fvf);
        if (stride < 32 || d.vertexOffset + 4 * stride > v.size()) continue;
        const uint8_t* q = v.data() + d.vertexOffset;
        actor_shadows::Layer l{};
        float rhw = 0.0f, u0 = 0.0f, v0 = 0.0f, w[4] = {0, 0, 0, 0};
        uint32_t diffuse = 0;
        for (int i = 0; i < 4; ++i) {
            float xyzw[4], uv[2];
            std::memcpy(xyzw, q + size_t(i) * stride, sizeof xyzw);
            std::memcpy(uv, q + size_t(i) * stride + 24, sizeof uv);
            if (i == 0) std::memcpy(&diffuse, q + 16, sizeof diffuse);
            l.corner[i][0] = xyzw[0];
            l.corner[i][1] = xyzw[1];
            l.uv[i][0] = uv[0];
            l.uv[i][1] = uv[1];
            w[i] = xyzw[3];
            rhw += xyzw[3] * 0.25f;
            u0 += uv[0] * 0.25f;
            v0 += uv[1] * 0.25f;
        }
        if (rhw <= 0.0f || w[0] <= 0.0f || w[1] <= 0.0f || w[2] <= 0.0f || w[3] <= 0.0f) continue;
        {  // the depth of its top and of its bottom - the game tilts a sprite's depth with its height
            int order[4] = {0, 1, 2, 3};
            std::sort(order, order + 4, [&](int a, int b) { return l.corner[a][1] < l.corner[b][1]; });
            l.topZ = 0.5f * (1.0f / w[order[0]] + 1.0f / w[order[1]]);
            l.bottomZ = 0.5f * (1.0f / w[order[2]] + 1.0f / w[order[3]]);
        }
        l.alpha = float(diffuse >> 24) / 255.0f;
        l.texture = d.texture[0];
        l.owner = d.effect == uint8_t(effect_exe::Kind::None) ? d.effectSeed : 0;  // its character's seed
        if (d.effect == uint8_t(effect_exe::Kind::Shadow)) {  // the game's round one
            float x0 = l.corner[0][0], x1 = x0, y0 = l.corner[0][1], y1 = y0;
            for (int i = 1; i < 4; ++i) {
                x0 = std::min(x0, l.corner[i][0]);
                x1 = std::max(x1, l.corner[i][0]);
                y0 = std::min(y0, l.corner[i][1]);
                y1 = std::max(y1, l.corner[i][1]);
            }
            blobs.push_back(actor_shadows::Blob{(x0 + x1) * 0.5f, (y0 + y1) * 0.5f, (x1 - x0) * 0.5f, (y1 - y0) * 0.5f,
                                                1.0f / rhw, d.effectSeed});
            blobs.back().draw = cmd.index;  // 3.0.25-beta.42 (core/gait)
            continue;
        }
        if (!ai::flatQuad(q, stride, d.vertexCount, d.indexCount)) continue;
        TextureCells t;
        if (!texture(d.texture[0], t)) continue;
        const auto c = cells.find(d.texture[0]);
        const SpriteCell* cell =
            spriteCellAt(c != cells.end() ? c->second : t.cells ? *t.cells : kNoCells, t.width, t.height, u0, v0);
        const uint8_t source = cell ? cell->source : 0;
        if (source >= 32 || !((wanted >> source) & 1u)) continue;
        l.gait = cell ? cell->gait : 0;  // 3.0.25-beta.42: its frame's way of going (core/gait)
        layers.push_back(l);
    }
}

std::vector<Figure> figuresOf(const std::vector<actor_shadows::Blob>& blobs,
                              const std::vector<actor_shadows::Layer>& layers) {
    std::vector<Figure> out;
    std::vector<int> of(blobs.size(), -1);  // each blob's figure
    for (const actor_shadows::Layer& l : layers) {
        const int b = actor_shadows::standsOn(blobs, l);
        if (b < 0) continue;
        float x0 = l.corner[0][0], x1 = x0, top = l.corner[0][1];
        for (int i = 1; i < 4; ++i) {
            x0 = std::min(x0, l.corner[i][0]);
            x1 = std::max(x1, l.corner[i][0]);
            top = std::min(top, l.corner[i][1]);
        }
        const float drawn = std::min(l.topZ, l.bottomZ);
        float leftU = 0.0f, rightU = 0.0f;  // its frame mirrored: u falls from its left to its right
        for (int i = 0; i < 4; ++i) (l.corner[i][0] < (x0 + x1) * 0.5f ? leftU : rightU) += l.uv[i][0];
        const int facing = leftU > rightU + 1e-4f ? 1 : -1;
        int& f = of[size_t(b)];
        if (f < 0) {
            if (out.size() >= kMostFigures) continue;
            const actor_shadows::Blob& s = blobs[size_t(b)];
            Figure g;
            g.feetX = s.x;
            g.feetY = s.y;
            g.viewZ = s.viewZ;
            g.top = top;
            g.middle = (x0 + x1) * 0.5f;
            g.nearest = drawn;
            g.facing = facing;
            f = int(out.size());
            out.push_back(g);
            continue;
        }
        Figure& g = out[size_t(f)];
        g.nearest = std::min(g.nearest, drawn);
        if (top < g.top) {  // the highest layer's middle and way: the head's
            g.top = top;
            g.middle = (x0 + x1) * 0.5f;
            g.facing = facing;
        }
    }
    return out;
}

bool mouthInWorld(const Figure& f, const float* m, const camera::Projection& proj, Mouth& out) {
    if (!m || f.viewZ <= proj.nearZ || proj.f0 <= 0.0f || proj.f1 <= 0.0f) return false;
    // the view's axes in the world are m's rows: a direction into the view by the inverse
    const float a = m[0], b = m[1], c = m[2], d = m[3], e = m[4], g = m[5], h = m[6], i = m[7], k = m[8];
    const float det = a * (e * k - g * i) - b * (d * k - g * h) + c * (d * i - e * h);
    if (std::fabs(det) < 1e-8f) return false;
    const float inv[9] = {(e * k - g * i) / det, (c * i - b * k) / det, (b * g - c * e) / det,
                          (g * h - d * k) / det, (a * k - c * h) / det, (c * d - a * g) / det,
                          (d * i - e * h) / det, (b * h - a * i) / det, (a * e - b * d) / det};
    const float up[3] = {0.0f, -1.0f, 0.0f};  // the game's world: up along -y
    float uv[3];
    for (int r = 0; r < 3; ++r) uv[r] = up[0] * inv[r] + up[1] * inv[3 + r] + up[2] * inv[6 + r];
    const float fz = f.viewZ, fx = (f.feetX - proj.cx) * fz / proj.f0, fy = (f.feetY - proj.cy) * fz / proj.f1;
    // the height over the feet the top is seen at: (fy + t uy) / (fz + t uz) = (top - cy) / f1
    const float q = (f.top - proj.cy) / proj.f1;
    const float below = uv[1] - q * uv[2];
    if (std::fabs(below) < 1e-6f) return false;
    const float tall = (q * fz - fy) / below;
    if (!(tall > 0.5f)) return false;
    const float rise = std::min(kMouth * tall, kMouthMost);
    const float mz = fz + rise * uv[2];
    if (mz <= proj.nearZ) return false;
    const float side = (f.middle - f.feetX) * mz / proj.f0;  // the head's middle off the feet, along the view's x
    const float vx = fx + rise * uv[0] + side, vy = fy + rise * uv[1], vz = mz;
    out.x = vx * m[0] + vy * m[3] + vz * m[6] + m[9];
    out.y = vx * m[1] + vy * m[4] + vz * m[7] + m[10];
    out.z = vx * m[2] + vy * m[5] + vz * m[8] + m[11];
    out.height = rise / kMouth;
    out.pull = std::clamp(mz - f.nearest + 1.0f, 0.0f, 40.0f);
    // its face's way: the view's right along the ground, to the side it faces; the mouth a little that way
    out.sideX = out.sideZ = 0.0f;
    const float along = std::hypot(m[0], m[2]);
    if (f.facing != 0 && along > 1e-4f) {
        out.sideX = m[0] / along * float(f.facing);
        out.sideZ = m[2] / along * float(f.facing);
        out.x += out.sideX * kMouthSide * out.height;
        out.z += out.sideZ * kMouthSide * out.height;
    }
    return true;
}

void mouthOf(const Figure& f, float& x, float& y) {
    x = f.middle;
    y = f.feetY - kMouth * (f.feetY - f.top);
}

std::vector<Mouth> mouthsOf(const FrameRecord& rec, size_t from, const TextureOf& texture, const float* viewToWorld,
                            const camera::Projection& proj) {
    std::vector<actor_shadows::Blob> blobs;
    std::vector<actor_shadows::Layer> layers;
    charactersOf(rec, from, texture, bit(sprite_exe::Source::Player), blobs, layers);
    std::vector<Mouth> out;
    for (const Figure& f : figuresOf(blobs, layers)) {
        Mouth m;
        if (mouthInWorld(f, viewToWorld, proj, m)) out.push_back(m);
    }
    return out;
}

void Tracker::clear() {
    breathers_.clear();
    puffs_.clear();
}

void Tracker::update(const std::vector<Mouth>& mouths, float time, float windX, float windZ) {
    std::vector<bool> taken(breathers_.size(), false);
    for (const Mouth& m : mouths) {
        int best = -1;
        float nearest = kSame * kSame;
        for (size_t i = 0; i < breathers_.size(); ++i) {
            if (taken[i]) continue;
            const Breather& b = breathers_[i];
            const float dx = b.at.x - m.x, dy = b.at.y - m.y, dz = b.at.z - m.z;
            const float d = dx * dx + dy * dy + dz * dz;
            if (d < nearest) {
                nearest = d;
                best = int(i);
            }
        }
        if (best < 0) {  // a new one: its first breath somewhere in its first kEvery
            Breather b;
            b.seed = hash(++seeds_ * 2654435761u);
            b.next = time + unit(b.seed) * kEvery;
            breathers_.push_back(b);
            taken.push_back(false);
            best = int(breathers_.size() - 1);
        }
        Breather& b = breathers_[size_t(best)];
        taken[size_t(best)] = true;
        b.at = m;
        b.seen = time;
        if (time < b.next) continue;
        const uint32_t n = hash(b.seed ^ uint32_t(int64_t(b.next * 10.0f)));
        b.next = time + kEvery * (0.8f + 0.4f * unit(n));
        for (int k = 0; k < 2; ++k) {  // two puffs a breath
            Puff p;
            const float side = (unit(n + 7u * uint32_t(k)) - 0.5f) * 0.08f * m.height;
            p.x = m.x + side;
            p.y = m.y + 0.02f * m.height * float(k);
            p.z = m.z + side * 0.5f;
            p.born = time + 0.09f * float(k);
            const float own = (unit(n + 13u + uint32_t(k)) - 0.5f) * 0.6f;
            p.driftX = windX * 1.2f + own;
            p.driftZ = windZ * 1.2f + (unit(n + 29u + uint32_t(k)) - 0.5f) * 0.6f;
            p.size = m.height;
            p.seed = unit(n + 41u + uint32_t(k));
            p.pull = m.pull;
            p.sideX = m.sideX;
            p.sideZ = m.sideZ;
            puffs_.push_back(p);
        }
    }
    // the characters unseen a while gone; the puffs past their life gone, the oldest first past the bound
    breathers_.erase(std::remove_if(breathers_.begin(), breathers_.end(),
                                    [&](const Breather& b) { return time - b.seen > kForgotten; }),
                     breathers_.end());
    puffs_.erase(std::remove_if(puffs_.begin(), puffs_.end(), [&](const Puff& p) { return time - p.born > kLife; }),
                 puffs_.end());
    if (puffs_.size() > kMostPuffs) puffs_.erase(puffs_.begin(), puffs_.begin() + long(puffs_.size() - kMostPuffs));
}

bool puffAt(const Puff& p, float time, PuffNow& out) {
    const float age = time - p.born;
    if (age < 0.0f || age > kLife) return false;
    const float t = age / kLife;
    const float rise = 0.2f * p.size * (1.0f - (1.0f - t) * (1.0f - t));  // slowing as it goes
    const float push = kPush * p.size * (1.0f - std::exp(-age / 0.3f));    // out of the mouth, stopping
    out.x = p.x + p.driftX * age + p.sideX * push;
    out.y = p.y - rise;
    out.z = p.z + p.driftZ * age + p.sideZ * push;
    out.radius = p.size * (0.06f + 0.18f * std::sqrt(t));
    const float in = std::min(1.0f, t / 0.1f);
    out.thick = in * in * (3.0f - 2.0f * in) * std::pow(1.0f - t, 1.5f);
    return true;
}

}  // namespace uagfx::breath
