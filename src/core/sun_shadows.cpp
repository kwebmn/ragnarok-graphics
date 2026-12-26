#include "core/sun_shadows.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>
#include <vector>

namespace uagfx::sun_shadows {
namespace {

float dot3(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

// the tops' lightmaps' brightness over the map, counted: how many texels at each of 256 levels
void levelsOf(const gnd::Ground& g, size_t counts[256], size_t& all) {
    std::fill(counts, counts + 256, size_t(0));
    all = 0;
    for (const gnd::Cell& c : g.cells) {
        if (c.top < 0 || size_t(c.top) >= g.surfaces.size()) continue;
        const size_t lm = g.surfaces[size_t(c.top)].lightmap;
        if (lm >= g.lightmaps.size()) continue;
        for (const uint8_t b : g.lightmaps[lm].brightness) ++counts[b];
        all += 64;
    }
}

int levelAt(const size_t counts[256], size_t all, float share) {
    const size_t want = size_t(std::lround(double(share) * double(all - 1)));
    size_t seen = 0;
    for (int level = 0; level < 256; ++level) {
        seen += counts[level];
        if (seen > want) return level;
    }
    return 255;
}

}  // namespace

void axesOf(const float toSun[3], float right[3], float up[3]) {
    // across the world's up (-y) and the way to the sun: (0, -1, 0) x toSun
    right[0] = -toSun[2], right[1] = 0.0f, right[2] = toSun[0];
    const float length = std::sqrt(right[0] * right[0] + right[2] * right[2]);
    if (length < 1e-5f) {  // the sun straight overhead
        right[0] = 1.0f, right[2] = 0.0f;
    } else {
        right[0] /= length, right[2] /= length;
    }
    up[0] = toSun[1] * right[2] - toSun[2] * right[1];
    up[1] = toSun[2] * right[0] - toSun[0] * right[2];
    up[2] = toSun[0] * right[1] - toSun[1] * right[0];
    const float tall = std::sqrt(dot3(up, up));
    if (tall > 1e-6f)
        for (int k = 0; k < 3; ++k) up[k] /= tall;
}

Box boxAt(const float focus[3], const float toSun[3], float half, float depth, int texels, int step) {
    Box b;
    const float length = std::sqrt(dot3(toSun, toSun));
    for (int k = 0; k < 3; ++k) b.toSun[k] = length > 1e-6f ? toSun[k] / length : (k == 1 ? -1.0f : 0.0f);
    axesOf(b.toSun, b.right, b.up);
    b.half = half;
    b.depth = depth;
    // of the steps alone, not of the focus: the same to the last bit wherever in a step it stands
    const float one = 2.0f * half / float(std::max(texels, 1)) * float(std::max(step, 1));
    const float right = std::round(dot3(focus, b.right) / one) * one, up = std::round(dot3(focus, b.up) / one) * one;
    const float deep = std::round(dot3(focus, b.toSun) / one) * one;
    for (int k = 0; k < 3; ++k) b.middle[k] = b.right[k] * right + b.up[k] * up + b.toSun[k] * deep;
    return b;
}

bool sameBox(const Box& a, const Box& b) {
    const auto same = [](const float (&x)[3], const float (&y)[3]) { return std::equal(x, x + 3, y); };
    return same(a.middle, b.middle) && same(a.toSun, b.toSun) && a.half == b.half && a.depth == b.depth;
}

void asideOf(const Box& b, const float focus[3], float out[2]) {
    float place[3];
    placeIn(b, focus, place);
    out[0] = place[0] - 0.5f, out[1] = place[1] - 0.5f;
}

float insideOf(const float place[3], const float aside[2]) {
    if (place[2] <= 0.0f || place[2] >= 1.0f) return 0.0f;
    float edge = 1.0f;
    for (int k = 0; k < 2; ++k) edge = std::min({edge, place[k] - aside[k], 1.0f - place[k] + aside[k]});
    const float x = std::clamp((edge - 0.5f * float(kBoxStep) / float(kTexels)) / kEase, 0.0f, 1.0f);
    return x * x * (3.0f - 2.0f * x);
}

void placeIn(const Box& b, const float w[3], float out[3]) {
    const float d[3] = {w[0] - b.middle[0], w[1] - b.middle[1], w[2] - b.middle[2]};
    out[0] = 0.5f + dot3(d, b.right) / (2.0f * b.half);
    out[1] = 0.5f - dot3(d, b.up) / (2.0f * b.half);
    out[2] = 0.5f - dot3(d, b.toSun) / (2.0f * b.depth);
}

void focusOf(const float eye[3], const float forward[3], float half, float out[3]) {
    const float flat = std::sqrt(forward[0] * forward[0] + forward[2] * forward[2]);
    out[0] = eye[0], out[1] = eye[1], out[2] = eye[2];
    if (flat < 1e-3f) return;
    out[0] += forward[0] / flat * half * 0.5f;
    out[2] += forward[2] / flat * half * 0.5f;
}

float shadeOf(const gnd::Ground& g) {
    size_t counts[256], all = 0;
    levelsOf(g, counts, all);
    if (!all) return kShadeUsual;
    const int lit = levelAt(counts, all, 0.7f), dark = levelAt(counts, all, 0.1f);
    if (lit <= 0 || float(dark) > 0.97f * float(lit)) return kShadeUsual;  // no shadow painted
    return std::clamp(float(dark) / float(lit), kShadeLeast, kShadeMost);
}

Sunless sunlessOf(const gnd::Ground& g) {
    Sunless s;
    size_t counts[256], all = 0;
    levelsOf(g, counts, all);
    s.tops.assign(g.lightmaps.size() + 1, 0);
    if (!all) return s;
    s.lit = uint32_t(levelAt(counts, all, 0.7f));
    for (const gnd::Cell& c : g.cells) {
        if (c.top < 0 || size_t(c.top) >= g.surfaces.size()) continue;
        const size_t lm = g.surfaces[size_t(c.top)].lightmap;
        if (lm < g.lightmaps.size()) s.tops[lm] = 1;
    }
    s.tops[g.lightmaps.size()] = 1;  // the mean cell after them all (terrain::meanLightCell): the land's
    return s;
}

void giveOwn(Sunless& s, const std::vector<uint32_t>& at, std::vector<std::array<uint8_t, 64>> light) {
    s.ownAt.clear();
    s.own = std::move(light);
    for (size_t k = 0; k < at.size() && k < s.own.size(); ++k) {
        if (s.ownAt.size() <= at[k]) s.ownAt.resize(size_t(at[k]) + 1, -1);
        s.ownAt[at[k]] = int32_t(k);
    }
}

namespace {

// the lightmap a texel of the atlas is of; past the list: none
size_t lightmapAt(const terrain::Atlas& a, int x, int y) {
    const int cols = a.width / 8;
    return x / 8 < cols ? size_t(y / 8) * size_t(cols) + size_t(x / 8) : ~size_t(0);
}
int32_t ownOf(const Sunless& s, size_t lightmap) { return lightmap < s.ownAt.size() ? s.ownAt[lightmap] : -1; }

// a texel of the atlas without the painted shadows
uint32_t sunlessTexel(const terrain::Atlas& a, const Sunless& s, int x, int y) {
    const uint32_t from = a.argb[size_t(y) * size_t(a.width) + size_t(x)];
    const size_t lightmap = lightmapAt(a, x, y);
    if (const int32_t own = ownOf(s, lightmap); own >= 0)
        return (from & 0x00FFFFFFu) | uint32_t(s.own[size_t(own)][size_t(y % 8 * 8 + x % 8)]) << 24;
    if (a.ramp >= 0 && lightmap >= size_t(a.ramp)) {
        // 3.0.27-beta.62: the land past the edges' levels of light - by a neighbour as they are, to ours' down them
        const uint32_t level = from >> 24, up = level < s.lit ? s.lit - level : 0u;
        return (from & 0x00FFFFFFu) | (level + (up * uint32_t(y % 8) + 3u) / 7u) << 24;
    }
    const bool top = lightmap < s.tops.size() && s.tops[lightmap];
    return top && (from >> 24) < s.lit ? (from & 0x00FFFFFFu) | (s.lit << 24) : from;
}

}  // namespace

void sunlessRows(const terrain::Atlas& atlas, const Sunless& s, int row, int rows, uint32_t* out, size_t pitch) {
    const int cols = atlas.width / 8;
    const uint32_t lit = s.lit << 24;
    for (int y = 0; y < rows; ++y) {
        const int ay = row + y;
        if (ay < 0 || ay >= atlas.height) continue;
        const uint32_t* from = atlas.argb.data() + size_t(ay) * size_t(atlas.width);
        uint32_t* to = out + size_t(y) * (pitch ? pitch : size_t(atlas.width));
        // 3.0.27-beta.78 (F183): a lightmap's eight texels at once by sunlessTexel's rules (each asked for by itself
        // the new map's first picture was 24 ms longer)
        size_t lightmap = size_t(ay / 8) * size_t(cols);
        for (int col = 0; col < cols; ++col, ++lightmap, from += 8, to += 8) {
            if (const int32_t own = ownOf(s, lightmap); own >= 0) {
                const uint8_t* light = s.own[size_t(own)].data() + size_t(ay % 8) * 8;
                for (int k = 0; k < 8; ++k) to[k] = (from[k] & 0x00FFFFFFu) | uint32_t(light[k]) << 24;
            } else if (atlas.ramp >= 0 && lightmap >= size_t(atlas.ramp)) {
                for (int k = 0; k < 8; ++k) to[k] = sunlessTexel(atlas, s, col * 8 + k, ay);
            } else if (lightmap < s.tops.size() && s.tops[lightmap]) {
                for (int k = 0; k < 8; ++k) to[k] = from[k] < lit ? (from[k] & 0x00FFFFFFu) | lit : from[k];
            } else {
                std::memcpy(to, from, 8 * sizeof(uint32_t));
            }
        }
        for (int x = cols * 8; x < atlas.width; ++x) *to++ = sunlessTexel(atlas, s, x, ay);
    }
}

terrain::Atlas sunlessAtlas(const gnd::Ground& g, const terrain::Atlas& atlas) {
    terrain::Atlas out = atlas;
    if (atlas.width > 0 && atlas.height > 0 && atlas.argb.size() >= size_t(atlas.width) * size_t(atlas.height))
        sunlessRows(atlas, sunlessOf(g), 0, atlas.height, out.argb.data());
    return out;
}

GroundRuns groundRuns(const terrain::Mesh& ground, const std::vector<uint8_t>& leftOut) {
    GroundRuns out;
    const auto filler = [&leftOut](int texture) {
        return texture >= 0 && size_t(texture) < leftOut.size() && leftOut[size_t(texture)] != 0;
    };
    for (const bool last : {false, true}) {  // the drawn cells, then the filler's
        for (const terrain::Batch& b : ground.batches) {
            if (b.layer != terrain::kGround || filler(b.texture) != last) continue;
            for (uint32_t i = 0; i < b.indexCount && size_t(b.firstIndex) + i < ground.indices.size(); ++i)
                out.indices.push_back(b.firstVertex + ground.indices[size_t(b.firstIndex) + i]);
        }
        if (!last) out.drawn = uint32_t(out.indices.size());
    }
    return out;
}

Casters castersOf(const terrain::Mesh& ground, const terrain::Mesh& models, const std::vector<uint8_t>& leftOut) {
    Casters out;
    out.vertices.resize((ground.vertices.size() + models.vertices.size()) * kCasterFloats);
    float* into = out.vertices.data();
    for (const terrain::Mesh* mesh : {&ground, &models})
        for (const terrain::Vertex& v : mesh->vertices) {
            into = std::copy(v.pos, v.pos + 3, into);
            into = std::copy(v.uv, v.uv + 2, into);
        }
    GroundRuns cells = groundRuns(ground, leftOut);
    out.indices = std::move(cells.indices);
    const auto run = [&out](int texture, size_t from, size_t to, bool filler) {
        if (to > from) out.runs.push_back(CasterRun{texture, uint32_t(from), uint32_t(to - from), filler});
    };
    run(-1, 0, cells.drawn, false);
    run(-1, cells.drawn, out.indices.size(), true);
    std::vector<const terrain::Batch*> batches;  // by their pictures, a picture's in the mesh's order
    for (const terrain::Batch& b : models.batches) batches.push_back(&b);
    std::stable_sort(batches.begin(), batches.end(),
                     [](const terrain::Batch* a, const terrain::Batch* b) { return a->texture < b->texture; });
    const uint32_t base = uint32_t(ground.vertices.size());
    for (size_t k = 0; k < batches.size();) {
        const int texture = batches[k]->texture;
        const size_t from = out.indices.size();
        for (; k < batches.size() && batches[k]->texture == texture; ++k) {
            const terrain::Batch& b = *batches[k];
            for (size_t i = b.firstIndex; i < std::min(size_t(b.firstIndex) + b.indexCount, models.indices.size()); ++i)
                out.indices.push_back(base + b.firstVertex + models.indices[i]);
        }
        run(texture, from, out.indices.size(), false);
    }
    return out;
}

namespace {

// the light painted at a place of the atlas, of the one left there without the painted shadows (1: none painted)
float paintedAt(const terrain::Atlas& a, const Sunless& s, const float at[2]) {
    const float x = std::clamp(at[0], 0.0f, 1.0f) * float(a.width) - 0.5f;
    const float y = std::clamp(at[1], 0.0f, 1.0f) * float(a.height) - 0.5f;
    const float x0 = std::floor(x), y0 = std::floor(y);
    float drawn = 0.0f, left = 0.0f;
    for (int k = 0; k < 4; ++k) {
        const int i = std::clamp(int(x0) + (k & 1), 0, a.width - 1);
        const int j = std::clamp(int(y0) + (k >> 1), 0, a.height - 1);
        const float share = ((k & 1) ? x - x0 : 1.0f - x + x0) * ((k >> 1) ? y - y0 : 1.0f - y + y0);
        drawn += share * float(a.argb[size_t(j) * size_t(a.width) + size_t(i)] >> 24);
        left += share * float(sunlessTexel(a, s, i, j) >> 24);
    }
    return left > 0.0f ? std::min(drawn / left, 1.0f) : 1.0f;
}

float eased(float from, float to, float x) {
    const float t = std::clamp((x - from) / (to - from), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

}  // namespace

Tops topsOf(const terrain::Mesh& smooth, int width, int height, float zoom, const float toSun[3],
            const terrain::Atlas& atlas, const Sunless& s, const std::vector<uint8_t>& taken, const terrain::Mesh* ring,
            size_t ringChunks) {
    constexpr int n = kTopSide;
    constexpr uint32_t kPlaces = uint32_t(n * n);
    if (width <= 0 || height <= 0 || !(zoom > 0.0f) || atlas.width <= 0 || atlas.height <= 0 ||
        atlas.argb.size() < size_t(atlas.width) * size_t(atlas.height))
        return {};
    struct Cell {
        int x, y;
        const terrain::Vertex* v;
    };
    // the cell two of its opposite corners lie at
    const auto cellOf = [&](const terrain::Vertex& a, const terrain::Vertex& b) {
        return Cell{int(std::floor((a.pos[0] + b.pos[0]) / (2.0f * zoom) + float(width) * 0.5f)),
                    int(std::floor((a.pos[2] + b.pos[2]) / (2.0f * zoom) + float(height) * 0.5f)), &a};
    };
    std::vector<Cell> theirs;  // the ring's with another light without ours' painted shadows
    int margin = 0;
    for (size_t c = 0; ring && c < std::min(ringChunks, ring->chunks.size()); ++c)
        for (uint32_t q = 0; q < ring->chunks[c].batchCount; ++q) {
            const terrain::Batch& b = ring->batches[size_t(ring->chunks[c].firstBatch) + q];
            for (uint32_t k = 0; b.layer == terrain::kGround && k + 4 <= b.vertexCount; k += 4) {
                const terrain::Vertex* v = &ring->vertices[size_t(b.firstVertex) + k];
                if (terrain::isWall(*v)) break;
                const int i = int((v[0].lm[0] + v[3].lm[0]) * 0.5f * float(atlas.width));
                const int j = int((v[0].lm[1] + v[3].lm[1]) * 0.5f * float(atlas.height));
                if (i < 0 || j < 0 || i >= atlas.width || j >= atlas.height) continue;
                if (ownOf(s, lightmapAt(atlas, i, j)) < 0) continue;
                const Cell cell = cellOf(v[0], v[3]);
                const int past = std::max({-cell.x, cell.x - width + 1, -cell.y, cell.y - height + 1, 0});
                if (past > kTopRing) continue;
                theirs.push_back(cell);
                margin = std::max(margin, past);
            }
        }
    Tops out;
    out.width = (width + 2 * margin) * n, out.height = (height + 2 * margin) * n;
    const size_t row = size_t(out.width), all = row * size_t(out.height);
    const auto placeOf = [&](int x, int y, int i, int j) {
        return size_t((y + margin) * n + j) * row + size_t((x + margin) * n + i);
    };
    out.texels.resize(all * 4);
    for (size_t i = 0; i < all; ++i) {
        out.texels[i * 4] = out.texels[i * 4 + 1] = kNoTop;
        out.texels[i * 4 + 2] = out.texels[i * 4 + 3] = 1.0f;
    }
    std::vector<float> normals(all * 3, 0.0f);
    std::vector<size_t> walled;  // the places that tell of a wall
    for (const terrain::Batch& b : smooth.batches) {
        if (b.layer != terrain::kGround) continue;
        uint32_t k = 0;
        for (; k + kPlaces <= b.vertexCount; k += kPlaces) {  // a cell's top after another, then the walls
            const terrain::Vertex* v = &smooth.vertices[size_t(b.firstVertex) + k];
            if (terrain::isWall(*v)) break;
            if (std::fabs(v[1].pos[0] - v[0].pos[0] - zoom / float(n - 1)) > 0.01f * zoom) return {};
            const Cell c = cellOf(v[0], v[kPlaces - 1]);
            if (c.x < 0 || c.y < 0 || c.x >= width || c.y >= height) continue;
            const size_t cell = size_t(c.y) * size_t(width) + size_t(c.x);
            if (cell < taken.size() && taken[cell]) continue;
            for (int j = 0; j < n; ++j)
                for (int i = 0; i < n; ++i) {
                    const terrain::Vertex& one = v[j * n + i];
                    const size_t at = placeOf(c.x, c.y, i, j);
                    out.texels[at * 4] = one.pos[1], out.texels[at * 4 + 1] = one.plain;
                    out.texels[at * 4 + 3] = paintedAt(atlas, s, one.lm);
                    std::copy(one.normal, one.normal + 3, &normals[at * 3]);
                }
        }
        for (; k + 4 <= b.vertexCount; k += 4) {  // a wall: on the first side of the cell after it, across x or z
            const terrain::Vertex* v = &smooth.vertices[size_t(b.firstVertex) + k];
            const bool across = std::fabs(v->normal[0]) > std::fabs(v->normal[2]);
            terrain::Vertex into[2] = {v[0], v[3]};  // moved a quarter of a cell into that one
            for (terrain::Vertex& t : into) t.pos[across ? 0 : 2] += 0.25f * zoom;
            const Cell c = cellOf(into[0], into[1]);
            if (c.x >= 0 && c.y >= 0 && c.x < width && c.y < height)
                walled.push_back(placeOf(c.x, c.y, across ? 0 : 1, across ? 1 : 0));
        }
    }
    for (const Cell& c : theirs) {  // on its two triangles, cut from its second corner to its third
        for (int j = 0; j < n; ++j)
            for (int i = 0; i < n; ++i) {
                const float u = float(i) / float(n - 1), w = float(j) / float(n - 1);
                const bool first = i + j < n;
                const float share[4] = {first ? 1.0f - u - w : 0.0f, first ? u : 1.0f - w, first ? w : 1.0f - u,
                                        first ? 0.0f : u + w - 1.0f};
                const size_t at = placeOf(c.x, c.y, i, j);
                float high = 0.0f, lm[2] = {0.0f, 0.0f};
                for (size_t k = 0; k < 4; ++k) {
                    high += share[k] * c.v[k].pos[1];
                    for (size_t q = 0; q < 2; ++q) lm[q] += share[k] * c.v[k].lm[q];
                    for (size_t q = 0; q < 3; ++q) normals[at * 3 + q] += share[k] * c.v[k].normal[q];
                }
                out.texels[at * 4] = out.texels[at * 4 + 1] = high;
                out.texels[at * 4 + 3] = paintedAt(atlas, s, lm);
            }
    }
    const float length = std::max(std::sqrt(dot3(toSun, toSun)), 1e-6f);
    for (int py = 0; py < out.height; ++py)
        for (int px = 0; px < out.width; ++px) {
            const size_t at = size_t(py) * row + size_t(px);
            const float h = out.texels[at * 4];
            if (h == kNoTop) continue;
            // on its cell's side: with the places of the cells beside it that lie there too
            const int i = px % n, j = py % n;
            float sum[3] = {0.0f, 0.0f, 0.0f};
            for (int dy = j == 0 ? -1 : 0; dy <= (j == n - 1 ? 1 : 0); ++dy)
                for (int dx = i == 0 ? -1 : 0; dx <= (i == n - 1 ? 1 : 0); ++dx) {
                    const int qx = px + dx, qy = py + dy;  // the same place is the next cell's first or last
                    if (qx < 0 || qy < 0 || qx >= out.width || qy >= out.height) continue;
                    const size_t q = size_t(qy) * row + size_t(qx);
                    if (std::fabs(out.texels[q * 4] - h) >= terrain::kJoin) continue;
                    for (size_t c = 0; c < 3; ++c) sum[c] += normals[q * 3 + c];
                }
            const float tall = std::max(std::sqrt(dot3(sum, sum)), 1e-6f);
            out.texels[at * 4 + 2] = eased(kTopTurned, kTopFacing, dot3(sum, toSun) / (tall * length));
        }
    for (const size_t at : walled)
        if (out.texels[at * 4 + 3] <= 1.0f) out.texels[at * 4 + 3] += kTopWalled;
    return out;
}

Top topAt(const Tops& t, float zoom, const float place[3], const float normal[3], float away) {
    Top out;
    constexpr int n = kTopSide;
    if (t.width < n || t.height < n || !(zoom > 0.0f)) return out;
    const int cells[2] = {t.width / n, t.height / n};
    const float within = kTopOff + away * kTopOffAway;
    for (int k = 0; k < 2; ++k) {  // a wall across x (0) or z (1)
        if (std::fabs(normal[k * 2]) < 0.8f) continue;
        const float c = place[k * 2] / zoom + float(cells[k]) * 0.5f, side = std::floor(c + 0.5f);
        const float along = place[2 - k * 2] / zoom + float(cells[1 - k]) * 0.5f, cell = std::floor(along);
        if (side < 1.0f || side >= float(cells[k]) || cell < 0.0f || cell >= float(cells[1 - k])) continue;
        if (std::fabs(c - side) * zoom > within) continue;
        const float in = (along - cell) * float(n - 1), first = std::min(std::floor(in), float(n - 2));
        const auto height = [&](int over, int by, int what) {  // of the cell before the side (0) or after it (1)
            const int across = int(side) * n - 1 + over, on = int(cell) * n + int(first) + by;
            const int x = k == 0 ? across : on, y = k == 0 ? on : across;
            return t.texels[(size_t(y) * size_t(t.width) + size_t(x)) * 4 + size_t(what)];
        };
        if (t.texels[(size_t(k == 0 ? int(cell) * n + 1 : int(side) * n) * size_t(t.width) +
                      size_t(k == 0 ? int(side) * n : int(cell) * n + 1)) * 4 + 3] < kTopWalled)
            continue;  // none of the makers' there
        float lo = kNoTop, hi = -kNoTop;
        for (int over = 0; over < 2; ++over)
            for (int what = 0; what < 2; ++what) {
                const float h = height(over, 0, what) + (height(over, 1, what) - height(over, 0, what)) * (in - first);
                lo = std::min(lo, h), hi = std::max(hi, h);
            }
        if (hi > kNoTop * 0.5f) continue;  // one of the two another's
        if (place[1] < lo - within || place[1] > hi + within) continue;
        out.there = 1.0f, out.real = 0.0f, out.painted = 1.0f;
        return out;
    }
    int from[2];
    float part[2];
    for (int k = 0; k < 2; ++k) {
        const float c = place[k * 2] / zoom + float(cells[k]) * 0.5f, cell = std::floor(c);
        if (c < 0.0f || cell >= float(cells[k])) return out;
        const float in = (c - cell) * float(n - 1), first = std::min(std::floor(in), float(n - 2));
        from[k] = int(cell) * n + int(first), part[k] = in - first;
    }
    const auto at = [&](int i, int j) {
        return &t.texels[(size_t(from[1] + j) * size_t(t.width) + size_t(from[0] + i)) * 4];
    };
    // the mesh's own triangle there (its quads cut from their second corner to their third)
    const bool first = part[0] + part[1] <= 1.0f;
    const float *a = at(1, 0), *b = at(0, 1), *o = first ? at(0, 0) : at(1, 1);
    const float u = first ? part[0] : 1.0f - part[1], v = first ? part[1] : 1.0f - part[0];
    const auto light = [](const float* p) { return p[3] < kTopWalled ? p[3] : p[3] - kTopWalled; };
    float told[4];
    for (int k = 0; k < 3; ++k) told[k] = o[k] + (a[k] - o[k]) * u + (b[k] - o[k]) * v;
    told[3] = light(o) + (light(a) - light(o)) * u + (light(b) - light(o)) * v;
    if (o[0] == kNoTop) return out;
    float steep[2];  // the slope drawn near and far (squares)
    for (int k = 0; k < 2; ++k) {
        const float by[2] = {(a[k] - o[k]) * float(n - 1) / zoom, (b[k] - o[k]) * float(n - 1) / zoom};
        steep[k] = by[0] * by[0] + by[1] * by[1];
    }
    // an upright facet by flat ground: a wall's foot
    const bool upright = away < kTopFootFar && std::fabs(normal[1]) < kTopUpright &&
                         std::max(steep[0], steep[1]) < kTopFlat;
    const float close = upright ? within * kTopFoot : within;
    const float off = std::max(std::min(told[0], told[1]) - place[1], place[1] - std::max(told[0], told[1])) /
                      std::sqrt(1.0f + steep[0]);
    out.there = 1.0f - eased(close, 2.0f * close, off);
    out.real = told[2], out.painted = told[3];
    return out;
}

float laidOver(const Top& top, float shadowed, float facing, float inside, float shade) {
    const auto between = [](float a, float b, float t) { return a + (b - a) * t; };
    const float other = between(1.0f, shade, shadowed * std::clamp(facing * 4.0f, 0.0f, 1.0f) * inside);
    const float ours = between(top.painted, between(1.0f, shade, shadowed), top.real * inside);
    return between(other, ours, top.there);
}

}  // namespace uagfx::sun_shadows
