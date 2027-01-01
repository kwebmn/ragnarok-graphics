#include "core/shell_mesh.hpp"

#include <algorithm>
#include <cmath>

#include "core/outskirts.hpp"

namespace uagfx::shellmesh {

bool picturedBy(const gnd::Ground& g, int surface) {
    if (surface < 0 || size_t(surface) >= g.surfaces.size()) return false;
    const int t = g.surfaces[size_t(surface)].texture;
    return t >= 0 && size_t(t) < g.textures.size() && !outskirts::fillerTexture(g.textures[size_t(t)]);
}
float upOf(const gnd::Cell& c) { return -(c.h[0] + c.h[1] + c.h[2] + c.h[3]) / 4.0f; }

// ---- what a picture is like

namespace {

constexpr std::array<float, 256> sharesOf() {
    std::array<float, 256> shares{};
    for (size_t i = 0; i < shares.size(); ++i) shares[i] = float(i) / 255.0f;
    return shares;
}
constexpr std::array<float, 256> kShares = sharesOf();

}  // namespace

std::vector<float> smallOf(const Pixels& p, float u0, float v0, float u1, float v1) {
    std::vector<float> out(size_t(kSmall) * kSmall * 3, 0.5f);
    if (!p.argb || p.width <= 0 || p.height <= 0) return out;
    // two texels each way for one of its own: whose columns, whose rows
    std::array<size_t, kSmall * 2> columns, rows;
    const auto tell = [](float from, float to, int size, std::array<size_t, kSmall * 2>& at) {
        for (size_t i = 0; i < at.size(); ++i) {
            const float t = from + (to - from) * (float(i >> 1) + 0.25f + 0.5f * float(i & 1)) / float(kSmall);
            at[i] = size_t(std::clamp(int((t - std::floor(t)) * float(size)), 0, size - 1));
        }
    };
    tell(u0, u1, p.width, columns), tell(v0, v1, p.height, rows);
    float* to = out.data();
    for (size_t y = 0; y < rows.size(); y += 2) {
        const uint32_t *upper = p.argb + rows[y] * size_t(p.width), *lower = p.argb + rows[y + 1] * size_t(p.width);
        for (size_t x = 0; x < columns.size(); x += 2) {
            const uint32_t c[4] = {upper[columns[x]], upper[columns[x + 1]], lower[columns[x]], lower[columns[x + 1]]};
            for (int shift = 16; shift >= 0; shift -= 8)
                *to++ = (kShares[(c[0] >> shift) & 255u] + kShares[(c[1] >> shift) & 255u] +
                         kShares[(c[2] >> shift) & 255u] + kShares[(c[3] >> shift) & 255u]) / 4.0f;
        }
    }
    return out;
}
Like likeOf(const std::vector<float>& s, int x0, int y0, int x1, int y1) {
    Like like;
    double sum[3] = {}, square[3] = {}, across = 0, down = 0;
    int n = 0;
    const auto at = [&](int x, int y, int q) { return s[(size_t(y) * kSmall + size_t(x)) * 3 + size_t(q)]; };
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x, ++n)
            for (int q = 0; q < 3; ++q) {
                const float c = at(x, y, q);
                sum[q] += c, square[q] += c * c;
                if (x + 1 < x1) across += std::fabs(at(x + 1, y, q) - c);
                if (y + 1 < y1) down += std::fabs(at(x, y + 1, q) - c);
            }
    if (!n) return like;
    double spread = 0;
    for (int q = 0; q < 3; ++q) {
        like.mean[q] = float(sum[q] / n);
        spread += std::sqrt(std::max(0.0, square[q] / n - double(like.mean[q]) * like.mean[q]));
    }
    like.spread = float(spread / 3);
    like.linesDown = across > down;
    like.lines = float((std::max(across, down) + 1e-3) / (std::min(across, down) + 1e-3));
    return like;
}
float lumaOf(const float c[3]) { return 0.3f * c[0] + 0.59f * c[1] + 0.11f * c[2]; }
float drawnOn(const std::vector<float>& s, int y0, int y1) {
    constexpr int kBlock = 6, kAcross = kSmall / kBlock;
    double means[3] = {}, meanSquares[3] = {}, sum[3] = {}, square[3] = {};  // of its parts; of its texels
    int n = 0;
    double parts[kAcross][3] = {};
    for (int y = y0; y < y1; ++y) {
        const float* row = &s[size_t(y) * kSmall * 3];
        for (int x = 0; x < kSmall; ++x)
            for (int q = 0; q < 3; ++q) {
                const float c = row[x * 3 + q];
                sum[q] += c, square[q] += c * c;
                parts[x / kBlock][q] += c;
            }
        if ((y - y0 + 1) % kBlock) continue;
        for (auto& part : parts)
            for (int q = 0; q < 3; ++q) {
                const float mean = float(part[q] / (kBlock * kBlock));
                means[q] += mean, meanSquares[q] += mean * mean;
                part[q] = 0;
            }
        n += kAcross;
    }
    if (!n) return 1.0f;
    const double texels = double(kSmall) * (y1 - y0);
    double apart = 0, spread = 0;
    for (int q = 0; q < 3; ++q) {
        apart += std::sqrt(std::max(0.0, meanSquares[q] / n - (means[q] / n) * (means[q] / n)));
        const float mean = float(sum[q] / texels);
        spread += std::sqrt(std::max(0.0, square[q] / texels - double(mean) * mean));
    }
    return float(apart / 3) + float(spread / 3);
}

// ---- the light

float lightOn(const gnd::Ground& g, uint32_t lightmap, float rgb[3]) {
    rgb[0] = rgb[1] = rgb[2] = 0.0f;
    if (lightmap >= g.lightmaps.size()) return 1.0f;
    const gnd::Lightmap& l = g.lightmaps[lightmap];
    float bright = 0.0f;
    for (int y = 1; y < 7; ++y)
        for (int x = 1; x < 7; ++x) {
            const size_t i = size_t(y) * 8 + size_t(x);
            bright += float(l.brightness[i]);
            for (int q = 0; q < 3; ++q) rgb[q] += float(l.rgb[i * 3 + size_t(q)]);
        }
    for (int q = 0; q < 3; ++q) rgb[q] /= 36.0f * 255.0f;
    return bright / (36.0f * 255.0f);
}

namespace {

// each cell the mean of its room's round it, twice over
void spread(const Cells& p, std::vector<float>& own) {
    constexpr int kSpread = 3;
    std::vector<float> to(own.size(), 0.0f);
    for (int round = 0; round < 2; ++round) {
        for (int y = 0; y < p.height; ++y)
            for (int x = 0; x < p.width; ++x) {
                const int room = p.at(x, y);
                if (!room) continue;
                float sum[3] = {0, 0, 0};
                int n = 0;
                for (int dy = -kSpread; dy <= kSpread; ++dy)
                    for (int dx = -kSpread; dx <= kSpread; ++dx) {
                        if (p.at(x + dx, y + dy) != room) continue;
                        const float* l = &own[(size_t(y + dy) * size_t(p.width) + size_t(x + dx)) * 3];
                        for (int q = 0; q < 3; ++q) sum[q] += l[q];
                        ++n;
                    }
                for (int q = 0; q < 3; ++q)
                    to[(size_t(y) * size_t(p.width) + size_t(x)) * 3 + size_t(q)] = sum[q] / float(std::max(n, 1));
            }
        own.swap(to);
    }
}

}  // namespace

void findLight(const gnd::Ground& g, Cells& p, bool apart) {
    const size_t cells = size_t(p.width) * size_t(p.height);
    std::vector<float> own(cells * 3, 0.0f), added(apart ? cells * 3 : 0, 0.0f);
    for (size_t i = 0; i < cells; ++i) {
        if (!p.of[i]) continue;
        const int t = g.cells[i].top;
        float glow[3] = {0, 0, 0};
        const float bright = t >= 0 && size_t(t) < g.surfaces.size() ? lightOn(g, g.surfaces[size_t(t)].lightmap, glow)
                                                                     : 0.5f;
        const float grey = lumaOf(glow);
        for (size_t q = 0; q < 3; ++q) {
            own[i * 3 + q] = bright + (apart ? 0.0f : kGlow * (grey + 0.35f * (glow[q] - grey)));
            if (apart) added[i * 3 + q] = glow[q];
        }
    }
    spread(p, own);
    p.light = std::move(own);
    if (apart) spread(p, added), p.glow = std::move(added);
}

int addWhite(gnd::Ground& g) {
    gnd::Lightmap white{};
    std::fill(white.brightness, white.brightness + 64, uint8_t(255));
    g.lightmaps.push_back(white);
    return int(g.lightmaps.size()) - 1;
}

// ---- its faces

namespace {

// whose colour each corner of the grid takes: its own where the floor there is lit as its room's is, else the nearest
// such one's - a step's or a hole's own is dark
std::vector<uint32_t> litCorners(const Cells& p, const std::vector<uint32_t>& colours) {
    const int w = p.width + 1, h = p.height + 1;
    const size_t corners = size_t(w) * size_t(h);
    if (colours.size() != corners) return std::vector<uint32_t>(corners, 0xFFFFFFFFu);
    std::vector<uint32_t> from(colours);
    const size_t rooms = size_t(p.of.empty() ? 0 : *std::max_element(p.of.begin(), p.of.end())) + 1;
    const auto lumaAt = [&](size_t i) {
        const uint32_t is = colours[i];
        const float c[3] = {float((is >> 16) & 255u), float((is >> 8) & 255u), float(is & 255u)};
        return lumaOf(c);
    };
    const auto roomBy = [&](int x, int y) {
        for (const int dy : {0, -1})
            for (const int dx : {0, -1})
                if (const int room = p.at(x + dx, y + dy)) return room;
        return 0;
    };
    std::vector<std::vector<float>> lumas(rooms);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            if (const int room = roomBy(x, y)) lumas[size_t(room)].push_back(lumaAt(size_t(y) * size_t(w) + size_t(x)));
    std::vector<float> usual(rooms, 0.0f);
    for (size_t n = 1; n < lumas.size(); ++n)
        if (std::vector<float>& v = lumas[n]; !v.empty()) {
            std::nth_element(v.begin(), v.begin() + ptrdiff_t(v.size() * 3 / 4), v.end());
            usual[n] = v[v.size() * 3 / 4];
        }
    std::vector<int> ring;
    std::vector<int> room(corners, 0);
    std::vector<uint8_t> known(corners, 0);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const size_t i = size_t(y) * size_t(w) + size_t(x);
            room[i] = roomBy(x, y);
            if (room[i] && lumaAt(i) >= usual[size_t(room[i])] * 0.85f) known[i] = 1, ring.push_back(int(i));
        }
    for (size_t at = 0; at < ring.size(); ++at) {
        const int i = ring[at], x = i % w, y = i / w;
        for (const Side& s : kSides) {
            const int nx = x + s.dx, ny = y + s.dy;
            if (nx < 0 || ny < 0 || nx >= w || ny >= h) continue;
            const size_t j = size_t(ny) * size_t(w) + size_t(nx);
            if (known[j] || room[j] != room[size_t(i)]) continue;
            known[j] = 1, from[j] = from[size_t(i)];
            ring.push_back(int(j));
        }
    }
    return from;
}

uint32_t packedOf(const float rgb[3]) {
    uint32_t c = 0xFF000000u;
    for (int q = 0; q < 3; ++q) c |= uint32_t(std::clamp(int(rgb[q] * 255.0f + 0.5f), 0, 255)) << (16 - 8 * q);
    return c;
}

float litOf(const terrain::Sun& sun, const float n[3]) {
    float rgb[3];
    terrain::lightOf(sun, n, rgb);
    return rgb[1];
}

// how much of (b - a) x (c - a) goes along n
float along(const float a[3], const float b[3], const float c[3], const float n[3]) {
    const float p[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, q[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
    return (p[1] * q[2] - p[2] * q[1]) * n[0] + (p[2] * q[0] - p[0] * q[2]) * n[1] + (p[0] * q[1] - p[1] * q[0]) * n[2];
}

}  // namespace

Maker::Maker(const gnd::Ground& g, const Cells& cells, const Lights& lights)
    : cells_(cells), sun_(litCorners(cells, lights.corners)), halfW_(0.5f * float(g.width)),
      halfH_(0.5f * float(g.height)),
      zoom_(g.zoom), chunksWide_((g.width + terrain::kChunk - 1) / terrain::kChunk) {
    terrain::lightmapUv(lights.atlas, lights.white, 0.5f, 0.5f, white_);
    const float ground[3] = {0.0f, 1.0f, 0.0f};
    const float flat = std::max(litOf(lights.sun, ground), 1e-3f);
    for (const Side& s : kSides) {
        const float n[3] = {float(-s.dx), 0.0f, float(-s.dy)};
        slope_[s.way] = std::clamp(litOf(lights.sun, n) / flat, 0.62f, 1.0f);
    }
}

void Maker::lightAt(int x, int y, int room, float out[3], bool byWalls) const {
    int n = 0;
    out[0] = out[1] = out[2] = 0.0f;
    for (int dy = -1; dy <= 0; ++dy)
        for (int dx = -1; dx <= 0; ++dx)
            if (cells_.at(x + dx, y + dy) == room) {
                const float* l = &cells_.light[(size_t(y + dy) * size_t(cells_.width) + size_t(x + dx)) * 3];
                for (int q = 0; q < 3; ++q) out[q] += l[q];
                ++n;
            }
    constexpr float kBy[5] = {0.7f, 0.72f, 0.8f, 0.9f, 1.0f};
    const float less = (byWalls ? kBy[n] : 1.0f) / float(std::max(n, 1));
    for (int q = 0; q < 3; ++q) out[q] *= less;
}

Maker::Part& Maker::partOf(int room, int x, int y, int texture) {
    const std::array<int, 3> asked{room, chunkOf(x, y), texture};
    if (!last_ || asked != lastOf_) last_ = &chunks_[{asked[0], asked[1]}][texture], lastOf_ = asked;
    return *last_;
}

void Maker::face(int texture, int x, int y, Way way, const float pos[4][3], const float uv[4][2], const float rgb[4][3],
                 const int corner[4][2], const float* drawnTo) {
    Part& part = partOf(cells_.at(x, y), x, y, texture);
    const uint32_t first = uint32_t(part.vertices.size());
    const float n[3] = {way == East ? 1.0f : way == West ? -1.0f : 0.0f, way == Down ? 1.0f : 0.0f,
                        way == North ? 1.0f : way == South ? -1.0f : 0.0f};
    for (int e = 0; e < 4; ++e) {
        terrain::Vertex v{};
        std::copy(pos[e], pos[e] + 3, v.pos);
        std::copy(n, n + 3, v.normal);
        v.uv[0] = uv[e][0], v.uv[1] = uv[e][1];
        v.lm[0] = white_[0], v.lm[1] = white_[1];
        const uint32_t sun = sun_[size_t(corner[e][1]) * size_t(cells_.width + 1) + size_t(corner[e][0])];
        const float lit[3] = {rgb[e][0] * float((sun >> 16) & 255u) / 255.0f,
                              rgb[e][1] * float((sun >> 8) & 255u) / 255.0f,
                              rgb[e][2] * float(sun & 255u) / 255.0f};
        v.color = packedOf(lit);
        v.plain = drawnTo ? drawnTo[e] : v.pos[1];
        part.vertices.push_back(v);
    }
    const bool right = along(pos[0], pos[1], pos[2], n) + along(pos[1], pos[3], pos[2], n) >= 0.0f;
    const uint32_t one = first + (right ? 1 : 2), two = first + (right ? 2 : 1);
    part.indices.insert(part.indices.end(), {first, one, two, one, first + 3, two});
}

void Maker::sunAt(float x, float y, float out[3]) const {
    const int w = cells_.width, h = cells_.height;
    const int x0 = std::clamp(int(std::floor(x)), 0, w - 1), y0 = std::clamp(int(std::floor(y)), 0, h - 1);
    const float fx = std::clamp(x - float(x0), 0.0f, 1.0f), fy = std::clamp(y - float(y0), 0.0f, 1.0f);
    for (int q = 0; q < 3; ++q) {
        const auto at = [&](int dx, int dy) {
            return float((sun_[size_t(y0 + dy) * size_t(w + 1) + size_t(x0 + dx)] >> (16 - 8 * q)) & 255u) / 255.0f;
        };
        out[q] = (at(0, 0) * (1 - fx) + at(1, 0) * fx) * (1 - fy) + (at(0, 1) * (1 - fx) + at(1, 1) * fx) * fy;
    }
}

void Maker::lightOver(float x, float y, float light[3], float glow[3]) const {
    const float fx = x - 0.5f, fy = y - 0.5f;
    const int x0 = int(std::floor(fx)), y0 = int(std::floor(fy));
    float all = 0.0f;
    for (int q = 0; q < 3; ++q) light[q] = glow[q] = 0.0f;
    for (int k = 0; k < 4; ++k) {
        const int cx = x0 + (k & 1), cy = y0 + (k >> 1);
        const float w = ((k & 1) ? fx - float(x0) : 1.0f - fx + float(x0)) *
                        ((k >> 1) ? fy - float(y0) : 1.0f - fy + float(y0));
        if (!cells_.at(cx, cy)) continue;
        const size_t i = (size_t(cy) * size_t(cells_.width) + size_t(cx)) * 3;
        for (size_t q = 0; q < 3; ++q) {
            light[q] += cells_.light[i + q] * (w + 1e-4f);
            if (!cells_.glow.empty()) glow[q] += cells_.glow[i + q] * (w + 1e-4f);
        }
        all += w + 1e-4f;
    }
    for (int q = 0; q < 3; ++q) {
        light[q] = all > 0.0f ? light[q] / all : 0.6f;
        glow[q] = all > 0.0f ? glow[q] / all : 0.0f;
    }
}

uint32_t Maker::vertex(int texture, int x, int y, const float pos[3], const float normal[3], const float uv[2],
                       const float rgb[3]) {
    Part& part = partOf(0, x, y, texture);
    terrain::Vertex v{};
    std::copy(pos, pos + 3, v.pos), std::copy(normal, normal + 3, v.normal), std::copy(uv, uv + 2, v.uv);
    v.lm[0] = white_[0], v.lm[1] = white_[1];
    v.color = packedOf(rgb);
    v.plain = v.pos[1];
    part.vertices.push_back(v);
    return uint32_t(part.vertices.size()) - 1;
}
void Maker::triangle(int texture, int x, int y, uint32_t a, uint32_t b, uint32_t c) {
    Part& part = partOf(0, x, y, texture);
    const terrain::Vertex &at = part.vertices[a], &bt = part.vertices[b], &ct = part.vertices[c];
    float n[3];
    for (int q = 0; q < 3; ++q) n[q] = at.normal[q] + bt.normal[q] + ct.normal[q];
    if (along(at.pos, bt.pos, ct.pos, n) < 0.0f) std::swap(b, c);
    part.indices.insert(part.indices.end(), {a, b, c});
}

terrain::Mesh Maker::mesh(std::vector<uint16_t>* rooms) const {
    terrain::Mesh m;
    if (rooms) rooms->clear();
    for (const auto& [where, parts] : chunks_) {
        if (rooms) rooms->push_back(uint16_t(where.first));
        terrain::Chunk ch;
        ch.cellX = where.second % chunksWide_ * terrain::kChunk;
        ch.cellY = where.second / chunksWide_ * terrain::kChunk;
        ch.firstVertex = uint32_t(m.vertices.size()), ch.firstBatch = uint32_t(m.batches.size());
        for (int q = 0; q < 3; ++q) ch.lo[q] = 1e30f, ch.hi[q] = -1e30f;
        for (const auto& [texture, part] : parts) {
            terrain::Batch b;
            b.texture = texture, b.layer = terrain::kShell;
            b.firstVertex = uint32_t(m.vertices.size()), b.vertexCount = uint32_t(part.vertices.size());
            b.firstIndex = uint32_t(m.indices.size()), b.indexCount = uint32_t(part.indices.size());
            for (const terrain::Vertex& v : part.vertices)
                for (int q = 0; q < 3; ++q)
                    ch.lo[q] = std::min(ch.lo[q], v.pos[q]), ch.hi[q] = std::max(ch.hi[q], v.pos[q]);
            m.vertices.insert(m.vertices.end(), part.vertices.begin(), part.vertices.end());
            m.indices.insert(m.indices.end(), part.indices.begin(), part.indices.end());
            m.batches.push_back(b);
        }
        ch.vertexCount = uint32_t(m.vertices.size()) - ch.firstVertex;
        ch.batchCount = uint32_t(m.batches.size()) - ch.firstBatch;
        m.chunks.push_back(ch);
    }
    return m;
}

}  // namespace uagfx::shellmesh
