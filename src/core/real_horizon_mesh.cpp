#include "core/real_horizon_mesh.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <unordered_map>

namespace uagfx::realhz {
namespace {

// 3.0.27-beta.51: linear, the far water's own colour (waterBody) by the game's sea's picture (water000.jpg)
constexpr float kWater[3] = {0.0014f, 0.0303f, 0.0561f};
constexpr float kDeep = 0.16f;  // half the picture as shown, under the day's light (horizon::lightAt, toDisplay)
constexpr float kVoid = 0.0012f;  // linear (0.035 shown, the mock-up's): a texture this dark is the edges' void

void normalize(float n[3], const float fallback[3]) {
    const float l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    if (l > 1e-9f) {
        for (int k = 0; k < 3; ++k) n[k] /= l;
    } else {
        for (int k = 0; k < 3; ++k) n[k] = fallback[k];
    }
}

// (b - a) x (c - a)
void cross(const float a[3], const float b[3], const float c[3], float n[3]) {
    const float u[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, v[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
    n[0] = u[1] * v[2] - u[2] * v[1], n[1] = u[2] * v[0] - u[0] * v[2], n[2] = u[0] * v[1] - u[1] * v[0];
}

constexpr float kUp[3] = {0.0f, -1.0f, 0.0f};

// a quad a b / c d as its two triangles (as core/terrain cuts a cell), one texture, one set of flags
void pushQuad(FarMesh& m, const FarVertex q[4], int tex, uint8_t flags) {
    const uint32_t base = uint32_t(m.v.size());
    m.v.insert(m.v.end(), q, q + 4);
    for (uint32_t k : {0u, 1u, 2u, 1u, 3u, 2u}) m.i.push_back(base + k);
    m.tex.insert(m.tex.end(), 2, int32_t(tex));
    m.flags.insert(m.flags.end(), 2, flags);
}

// a flat quad (the water, the land under) in one colour, up, lit, both sides alike; `kind` its flags besides
void flatQuad(FarMesh& m, const float p[4][3], const float albedo[3], uint8_t kind = 0) {
    FarVertex q[4];
    for (int k = 0; k < 4; ++k) {
        q[k] = FarVertex{};
        std::copy(p[k], p[k] + 3, q[k].pos);
        std::copy(albedo, albedo + 3, q[k].albedo);
        std::copy(kUp, kUp + 3, q[k].normal);
        q[k].shadow = 1.0f;
    }
    pushQuad(m, q, -1, uint8_t(kTwoSided | kind));
}

// the lightmap's brightness at a cell's corner (0 x0 z0, 1 x1 z0, 2 x0 z1, 3 x1 z1): the cell covers its texels 1..6
// (core/terrain lightmapUv), a corner falls between two of them each way
float cornerShadow(const gnd::Ground& g, uint32_t lightmap, int corner) {
    if (lightmap >= g.lightmaps.size()) return 1.0f;
    const int x0 = (corner & 1) ? 6 : 0, y0 = (corner & 2) ? 6 : 0;
    float s = 0;
    for (int dy = 0; dy < 2; ++dy)
        for (int dx = 0; dx < 2; ++dx) s += float(g.lightmaps[lightmap].brightness[(y0 + dy) * 8 + x0 + dx]);
    return s / (4.0f * 255.0f);
}

struct Look {
    int index = -1;
    float mean[3] = {0.5f, 0.5f, 0.5f};
    bool known = false;
};

Look lookOf(const TextureOf& tex, const std::string& name) {
    Look l;
    float rgb[3];
    int index = -1;
    if (tex && tex(name, index, rgb)) {
        l.index = index;
        std::copy(rgb, rgb + 3, l.mean);
        l.known = true;
    }
    return l;
}

// a textured triangle's colour is its picture's times the tint; an untextured one's its mean times it
void albedoOf(const Look& l, const float tint[3], float out[3]) {
    for (int k = 0; k < 3; ++k) out[k] = (l.index >= 0 ? 1.0f : l.mean[k]) * tint[k];
}

// the edges' «outside»: a picture as dark as the void, or (3.0.24-beta.82, morocc's west: cmd_fild05's edges in their
// ordinary pictures blackened by their surfaces' colour #000000) a surface's own colour that dark
bool voidOf(const Look& l, const gnd::Surface& s) {
    if (l.known && l.mean[0] + l.mean[1] + l.mean[2] < 3.0f * kVoid) return true;
    float sum = 0.0f;
    for (const int shift : {16, 8, 0}) {
        const float c = float((s.color >> shift) & 255u) / 255.0f;
        sum += c * c;  // linear, as the tint
    }
    return sum < 3.0f * kVoid;
}

}  // namespace

FarMesh groundOf(const gnd::Ground& g, const TextureOf& tex) {
    FarMesh m;
    std::vector<Look> looks(g.textures.size());
    for (size_t t = 0; t < g.textures.size(); ++t) looks[t] = lookOf(tex, g.textures[t]);
    const int w = g.width, h = g.height;
    if (w <= 0 || h <= 0 || g.cells.size() < size_t(w) * size_t(h)) return m;
    const float hw = float(w) * 0.5f, hh = float(h) * 0.5f;
    const auto cell = [&](int i, int j) -> const gnd::Cell& { return g.cells[size_t(j) * size_t(w) + size_t(i)]; };
    const auto surfaceOf = [&](int s) -> const gnd::Surface* {
        return s >= 0 && size_t(s) < g.surfaces.size() ? &g.surfaces[size_t(s)] : nullptr;
    };
    const auto corner = [&](int i, int j, int k, float p[3]) {
        p[0] = (float(i + (k & 1)) - hw) * g.zoom;
        p[1] = cell(i, j).h[k];
        p[2] = (float(j + (k >> 1)) - hh) * g.zoom;
    };
    const auto tintOf = [](const gnd::Surface& s, float out[3]) {
        const float c[3] = {float((s.color >> 16) & 255) / 255.0f, float((s.color >> 8) & 255) / 255.0f,
                            float(s.color & 255) / 255.0f};
        for (int k = 0; k < 3; ++k) out[k] = c[k] * c[k];  // its colour, linear
    };
    // the cells drawn (a top, not the void) and their own normals - both triangles' mean
    std::vector<char> drawn(size_t(w) * size_t(h), 0);
    std::vector<float> normals(size_t(w) * size_t(h) * 3, 0.0f);
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) {
            const gnd::Surface* s = surfaceOf(cell(i, j).top);
            if (!s) continue;
            Look l;
            if (s->texture >= 0 && size_t(s->texture) < looks.size()) l = looks[size_t(s->texture)];
            if (voidOf(l, *s)) continue;  // the edges' «outside»
            float p[4][3], n1[3], n2[3];
            for (int k = 0; k < 4; ++k) corner(i, j, k, p[k]);
            cross(p[0], p[1], p[2], n1);
            cross(p[1], p[3], p[2], n2);
            float n[3] = {n1[0] + n2[0], n1[1] + n2[1], n1[2] + n2[2]};
            if (n[1] > 0) n[0] = -n[0], n[1] = -n[1], n[2] = -n[2];  // up is -y
            normalize(n, kUp);
            std::copy(n, n + 3, &normals[(size_t(j) * size_t(w) + size_t(i)) * 3]);
            drawn[size_t(j) * size_t(w) + size_t(i)] = 1;
        }
    // a corner's normal: the cells meeting at its grid point, those whose corner there lies within kCrease of its own
    const auto cornerNormal = [&](int i, int j, int k, float out[3]) {
        const int gx = i + (k & 1), gy = j + (k >> 1);
        const float mine = cell(i, j).h[k];
        out[0] = out[1] = out[2] = 0.0f;
        for (int dy = -1; dy <= 0; ++dy)
            for (int dx = -1; dx <= 0; ++dx) {
                const int ci = gx + dx, cj = gy + dy;
                if (ci < 0 || cj < 0 || ci >= w || cj >= h || !drawn[size_t(cj) * size_t(w) + size_t(ci)]) continue;
                const int ck = (dx == -1 ? 1 : 0) | (dy == -1 ? 2 : 0);  // that cell's corner at this grid point
                if (std::fabs(cell(ci, cj).h[ck] - mine) > kCrease) continue;
                const float* n = &normals[(size_t(cj) * size_t(w) + size_t(ci)) * 3];
                for (int a = 0; a < 3; ++a) out[a] += n[a];
            }
        normalize(out, &normals[(size_t(j) * size_t(w) + size_t(i)) * 3]);
    };
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) {
            if (!drawn[size_t(j) * size_t(w) + size_t(i)]) continue;
            const gnd::Surface& s = *surfaceOf(cell(i, j).top);
            Look l;
            if (s.texture >= 0 && size_t(s.texture) < looks.size()) l = looks[size_t(s.texture)];
            float tint[3], albedo[3];
            tintOf(s, tint);
            albedoOf(l, tint, albedo);
            FarVertex q[4];
            for (int k = 0; k < 4; ++k) {
                q[k] = FarVertex{};
                corner(i, j, k, q[k].pos);
                std::copy(albedo, albedo + 3, q[k].albedo);
                cornerNormal(i, j, k, q[k].normal);
                q[k].shadow = cornerShadow(g, s.lightmap, k);
                q[k].uv[0] = s.u[k], q[k].uv[1] = s.v[k];
            }
            pushQuad(m, q, l.index, 0);
        }
    // the walls: a cell's right side to the next cell's left, its far side to the next row's (core/terrain's corners)
    const auto wall = [&](int surface, const float p[4][3]) {
        const gnd::Surface* s = surfaceOf(surface);
        if (!s || (std::fabs(p[0][1] - p[2][1]) < 0.01f && std::fabs(p[1][1] - p[3][1]) < 0.01f)) return;
        Look l;
        if (s->texture >= 0 && size_t(s->texture) < looks.size()) l = looks[size_t(s->texture)];
        if (voidOf(l, *s)) return;  // the map's black border
        float tint[3], albedo[3], n[3];
        tintOf(*s, tint);
        albedoOf(l, tint, albedo);
        cross(p[0], p[1], p[2], n);
        normalize(n, kUp);
        FarVertex q[4];
        for (int k = 0; k < 4; ++k) {
            q[k] = FarVertex{};
            std::copy(p[k], p[k] + 3, q[k].pos);
            std::copy(albedo, albedo + 3, q[k].albedo);
            std::copy(n, n + 3, q[k].normal);
            q[k].shadow = cornerShadow(g, s->lightmap, k);
            q[k].uv[0] = s->u[k], q[k].uv[1] = s->v[k];
        }
        pushQuad(m, q, l.index, kTwoSided);
    };
    // 3.0.27-beta.47: a side with none between two cells drawn - in the first one's own picture (the makers left out
    // what the game's camera never sees; from the next maps one sees the sky through it)
    const auto sideOf = [&](int given, int i, int j, int i2, int j2) {
        const bool both = drawn[size_t(j) * size_t(w) + size_t(i)] && drawn[size_t(j2) * size_t(w) + size_t(i2)];
        return given < 0 && both ? cell(i, j).top : given;
    };
    for (int j = 0; j < h; ++j)
        for (int i = 0; i < w; ++i) {
            const gnd::Cell& c = cell(i, j);
            const float x0 = (float(i) - hw) * g.zoom, x1 = x0 + g.zoom;
            const float z0 = (float(j) - hh) * g.zoom, z1 = z0 + g.zoom;
            if (i + 1 < w) {
                const gnd::Cell& r = cell(i + 1, j);
                const float p[4][3] = {{x1, c.h[3], z1}, {x1, c.h[1], z0}, {x1, r.h[2], z1}, {x1, r.h[0], z0}};
                wall(sideOf(c.right, i, j, i + 1, j), p);
            }
            if (j + 1 < h) {
                const gnd::Cell& f = cell(i, j + 1);
                const float p[4][3] = {{x0, c.h[2], z1}, {x1, c.h[3], z1}, {x0, f.h[0], z1}, {x1, f.h[1], z1}};
                wall(sideOf(c.front, i, j, i, j + 1), p);
            }
        }
    return m;
}

bool keepModel(float height, float width, float over, bool town, size_t& smallSeen) {
    if (town || height > 70.0f || width > 100.0f || over > kModelRaised) return true;
    return (smallSeen++ % 8) == 0;
}

std::vector<uint8_t> keptModels(const std::vector<Stood>& models, bool town) {
    std::vector<uint8_t> kept(models.size(), 0);
    size_t smallSeen = 0;
    std::vector<const Stood*> raised;  // by their place from the west on
    float reach = 0.0f;
    for (size_t k = 0; k < models.size(); ++k) {
        const Stood& m = models[k];
        kept[k] = keepModel(m.height, m.width, m.over, town, smallSeen) ? 1 : 0;
        if (kept[k] && m.over > kModelRaised) raised.push_back(&m), reach = std::max(reach, 0.5f * m.width);
    }
    std::sort(raised.begin(), raised.end(), [](const Stood* a, const Stood* b) { return a->x < b->x; });
    for (size_t k = 0; k < models.size() && !raised.empty(); ++k) {
        if (kept[k]) continue;
        const Stood& m = models[k];
        const float top = m.y - m.height;  // up is -y
        auto it = std::lower_bound(raised.begin(), raised.end(), m.x - reach,
                                   [](const Stood* a, float x) { return a->x < x; });
        for (; it != raised.end() && (*it)->x <= m.x + reach && !kept[k]; ++it) {
            const Stood& over = **it;
            const float dx = over.x - m.x, dz = over.z - m.z;
            kept[k] = over.y < m.y && top <= over.y + kModelRaised &&
                      dx * dx + dz * dz <= 0.25f * over.width * over.width;
        }
    }
    return kept;
}

namespace {

// an instance's corner shared by its faces of one texture with one UV (their normals' mean)
struct CornerKey {
    int32_t texture, x, y, z, u, v;
    bool operator==(const CornerKey& o) const {
        return texture == o.texture && x == o.x && y == o.y && z == o.z && u == o.u && v == o.v;
    }
};
struct CornerHash {
    size_t operator()(const CornerKey& k) const {
        uint64_t h = 1469598103934665603ull;
        for (int32_t v : {k.texture, k.x, k.y, k.z, k.u, k.v}) h = (h ^ uint32_t(v)) * 1099511628211ull;
        return size_t(h);
    }
};

}  // namespace

FarMesh modelsOf(const std::vector<rsw::Model>& instances, const std::vector<const rsm::Model*>& files,
                 const TextureOf& tex) {
    FarMesh m;
    std::unordered_map<std::string, Look> looks;
    const float white[3] = {1.0f, 1.0f, 1.0f};
    for (size_t n = 0; n < instances.size() && n < files.size(); ++n) {
        const rsm::Model* file = files[n];
        if (!file) continue;
        const rsw::Model& at = instances[n];
        const bool mirrored = at.scale[0] * at.scale[1] * at.scale[2] < 0.0f;  // its faces turn the other way
        std::unordered_map<CornerKey, uint32_t, CornerHash> shared;
        std::vector<float> sums;  // the instance's vertices' normals, summed
        const uint32_t base = uint32_t(m.v.size());
        const size_t firstTriangle = m.i.size();
        for (const rsm::Face& f : file->faces) {
            if (f.texture < 0 || size_t(f.texture) >= file->textures.size()) continue;
            const std::string& name = file->textures[size_t(f.texture)];
            auto look = looks.find(name);
            if (look == looks.end()) look = looks.emplace(name, lookOf(tex, name)).first;
            const Look& seen = look->second;
            if (seen.known && seen.mean[0] + seen.mean[1] + seen.mean[2] < 3.0f * kVoid) continue;  // black.bmp
            const int order[3] = {0, mirrored ? 2 : 1, mirrored ? 1 : 2};
            float p[3][3];
            for (int k = 0; k < 3; ++k) {
                std::copy(f.pos[order[k]], f.pos[order[k]] + 3, p[k]);
                rsw::placeInMap(at, p[k]);
            }
            float fn[3];
            cross(p[0], p[1], p[2], fn);
            const float l = std::sqrt(fn[0] * fn[0] + fn[1] * fn[1] + fn[2] * fn[2]);
            if (l < 1e-9f) continue;  // no area
            for (float& c : fn) c /= l;
            for (int k = 0; k < 3; ++k) {
                const float* uv = f.uv[order[k]];
                const CornerKey key{f.texture,
                                    int32_t(std::lround(p[k][0] * 64.0f)),
                                    int32_t(std::lround(p[k][1] * 64.0f)),
                                    int32_t(std::lround(p[k][2] * 64.0f)),
                                    int32_t(std::lround(uv[0] * 4096.0f)),
                                    int32_t(std::lround(uv[1] * 4096.0f))};
                auto corner = shared.find(key);
                if (corner == shared.end()) {
                    FarVertex v{};
                    std::copy(p[k], p[k] + 3, v.pos);
                    albedoOf(look->second, white, v.albedo);
                    v.shadow = 1.0f;
                    v.uv[0] = uv[0], v.uv[1] = uv[1];
                    corner = shared.emplace(key, uint32_t(m.v.size())).first;
                    m.v.push_back(v);
                    sums.insert(sums.end(), 3, 0.0f);
                }
                float* s = &sums[size_t(corner->second - base) * 3];
                for (int a = 0; a < 3; ++a) s[a] += fn[a];
                m.i.push_back(corner->second);
            }
            m.tex.push_back(look->second.index);
            m.flags.push_back(f.twoSided ? kTwoSided : 0);
        }
        for (uint32_t k = base; k < uint32_t(m.v.size()); ++k) {
            float* s = &sums[size_t(k - base) * 3];
            normalize(s, kUp);
            std::copy(s, s + 3, m.v[k].normal);
        }
        if (m.i.size() > firstTriangle)
            m.parts.push_back({base, uint32_t(m.v.size()) - base, at.pos[1], at.pos[0], at.pos[2]});
    }
    return m;
}

bool openSea(const gnd::Ground& g, float level) {
    size_t wet = 0;
    for (const gnd::Cell& c : g.cells)
        wet += c.top < 0 || (c.h[0] + c.h[1] + c.h[2] + c.h[3]) * 0.25f > level ? 1 : 0;  // up is -y
    return wet * 3 > g.cells.size();
}

float groundAt(const gnd::Ground& g, float x, float z) {
    const float gx = x / g.zoom + float(g.width) * 0.5f, gz = z / g.zoom + float(g.height) * 0.5f;
    const int i = int(std::floor(gx)), j = int(std::floor(gz));
    if (g.zoom <= 0 || i < 0 || j < 0 || i >= g.width || j >= g.height) return std::nanf("");
    const gnd::Cell& c = g.cells[size_t(j) * size_t(g.width) + size_t(i)];
    const float fu = gx - float(i), fv = gz - float(j);
    const float top = c.h[0] + (c.h[1] - c.h[0]) * fu, bottom = c.h[2] + (c.h[3] - c.h[2]) * fu;
    return top + (bottom - top) * fv;
}

void waterBody(const float mean[3], float out[3]) {
    for (int k = 0; k < 3; ++k) out[k] = mean[k] * kDeep;
}

FarMesh waterOf(const gnd::Ground& g, float level, bool sea, const std::vector<float>* drops, const float* colour) {
    FarMesh m;
    if (!colour) colour = kWater;
    const float hw = float(g.width) * 0.5f, hh = float(g.height) * 0.5f;
    if (drops && drops->size() != size_t(g.width + 1) * size_t(g.height + 1)) drops = nullptr;
    const auto comesDown = [&](int i, int j) {
        for (int k = 0; k < 4 && drops; ++k)
            if ((*drops)[size_t(j + (k >> 1)) * size_t(g.width + 1) + size_t(i + (k & 1))] > kDryDrop) return true;
        return false;
    };
    for (int j = 0; j < g.height; ++j) {
        int from = -1;
        for (int i = 0; i <= g.width; ++i) {
            bool wet = false;
            if (i < g.width) {
                const gnd::Cell& c = g.cells[size_t(j) * size_t(g.width) + size_t(i)];
                wet = c.top >= 0 ? (c.h[0] + c.h[1] + c.h[2] + c.h[3]) * 0.25f > level : sea;  // under it: up is -y
                wet = wet && !comesDown(i, j);
            }
            if (wet && from < 0) from = i;
            if (!wet && from >= 0) {
                const float x0 = (float(from) - hw) * g.zoom, x1 = (float(i) - hw) * g.zoom;
                const float z0 = (float(j) - hh) * g.zoom, z1 = z0 + g.zoom;
                const float p[4][3] = {{x0, level, z0}, {x1, level, z0}, {x0, level, z1}, {x1, level, z1}};
                flatQuad(m, p, colour, kSea);
                from = -1;
            }
        }
    }
    return m;
}

namespace {

float medianOf(std::vector<float>& ys) {
    if (ys.empty()) return 0.0f;
    std::nth_element(ys.begin(), ys.begin() + std::ptrdiff_t(ys.size() / 2), ys.end());
    return ys[ys.size() / 2];
}

}  // namespace

float medianHeight(const FarMesh& ground) {
    std::vector<float> ys;
    ys.reserve(ground.v.size());
    for (const FarVertex& v : ground.v) ys.push_back(v.pos[1]);
    return medianOf(ys);
}

float standingLevel(const FarMesh& ground, float water) {
    const float median = medianHeight(ground);
    if (median <= water) return median;  // up is -y
    std::vector<float> over;
    for (const FarVertex& v : ground.v)
        if (v.pos[1] <= water) over.push_back(v.pos[1]);
    return over.empty() ? water : medianOf(over);
}

bool seaMap(const FarMesh& ground, float water) {
    size_t under = 0;
    for (const FarVertex& v : ground.v) under += v.pos[1] > water ? 1 : 0;
    return under * 3 > ground.v.size();
}

float liftOf(const FarMesh& ground, float ourLevel, bool sea, float ourSea, float theirWater) {
    return sea ? ourSea - theirWater : ourLevel - medianHeight(ground);
}

void place(FarMesh& m, float dx, float dz, float lift) {
    for (FarVertex& v : m.v) v.pos[0] += dx, v.pos[1] += lift, v.pos[2] += dz;
    for (FarPart& p : m.parts) p.x += dx, p.base += lift, p.z += dz;
}

void raiseModels(FarMesh& m, float k) {
    if (!(k > 1.0f)) return;
    for (const FarPart& p : m.parts) {
        const float f = raiseOf(std::sqrt(p.x * p.x + p.z * p.z) / kUnitsPerCell, k);
        if (!(f > 1.0f)) continue;
        for (uint32_t q = p.first; q < p.first + p.count && q < m.v.size(); ++q) {
            float& y = m.v[q].pos[1];
            if (y < p.base) y = p.base + (y - p.base) * f;  // over its foot (up is -y); under the ground as it is
        }
    }
}

void dropInside(FarMesh& m, float halfX, float halfZ) {
    const size_t count = m.i.size() / 3;
    size_t kept = 0;
    for (size_t t = 0; t < count; ++t) {
        const FarVertex &a = m.v[m.i[t * 3]], &b = m.v[m.i[t * 3 + 1]], &c = m.v[m.i[t * 3 + 2]];
        const float x = (a.pos[0] + b.pos[0] + c.pos[0]) / 3.0f, z = (a.pos[2] + b.pos[2] + c.pos[2]) / 3.0f;
        if (std::fabs(x) < halfX && std::fabs(z) < halfZ) continue;
        for (int k = 0; k < 3; ++k) m.i[kept * 3 + size_t(k)] = m.i[t * 3 + size_t(k)];
        if (t < m.tex.size()) m.tex[kept] = m.tex[t];
        if (t < m.flags.size()) m.flags[kept] = m.flags[t];
        ++kept;
    }
    m.i.resize(kept * 3);
    m.tex.resize(std::min(m.tex.size(), kept));
    m.flags.resize(std::min(m.flags.size(), kept));
}

namespace {

// rings of flat quads round the eye from r0 to r1 cells, `around` of them in each, each `step` times as far as the one
// before; only those with their middle where `over` says (none: all); `kind` their flags (flatQuad)
void rings(FarMesh& m, float y, const float albedo[3], float r0, float r1, int around, float step,
           const std::function<bool(float x, float z)>& over, uint8_t kind = 0) {
    std::vector<float> radii;
    for (float r = r0; r < r1; r *= step) radii.push_back(r * kUnitsPerCell);
    radii.push_back(r1 * kUnitsPerCell);
    std::vector<float> c(size_t(around) + 1), s(size_t(around) + 1);
    for (int j = 0; j <= around; ++j) {
        const float a = 6.2831853f * float(j) / float(around);
        c[size_t(j)] = std::cos(a), s[size_t(j)] = std::sin(a);
    }
    for (size_t k = 0; k + 1 < radii.size(); ++k)
        for (size_t j = 0; j + 1 < c.size(); ++j) {
            const float mid = 6.2831853f * (float(j) + 0.5f) / float(around), rm = 0.5f * (radii[k] + radii[k + 1]);
            if (over && !over(rm * std::cos(mid), rm * std::sin(mid))) continue;
            const float p[4][3] = {{radii[k] * c[j], y, radii[k] * s[j]},
                                   {radii[k] * c[j + 1], y, radii[k] * s[j + 1]},
                                   {radii[k + 1] * c[j], y, radii[k + 1] * s[j]},
                                   {radii[k + 1] * c[j + 1], y, radii[k + 1] * s[j + 1]}};
            flatQuad(m, p, albedo, kind);
        }
}

}  // namespace

FarMesh landRing(float y, const float albedo[3], float r0, float r1,
                 const std::function<float(float x, float z)>& seaAt, float seaY, const float* seaColour,
                 const std::function<void(float x, float z, float rgb[3])>& colourAt) {
    FarMesh m;
    rings(m, y, albedo, r0, r1, 96, 1.25f, nullptr);  // 3.75 degrees a quad
    if (colourAt)
        for (FarVertex& v : m.v) colourAt(v.pos[0], v.pos[2], v.albedo);
    if (seaAt)
        rings(m, seaY, seaColour ? seaColour : kWater, r0, r1, kShoreQuads, kShoreStep,
              [&seaAt](float x, float z) { return seaAt(x, z) > 0.5f; }, kSea);
    return m;
}

void landBetween(const std::vector<MapLand>& maps, float x, float z, float rgb[3]) {
    constexpr float kSoft = 600.0f;  // a map's own colour this far round it
    double sum[3] = {0.0, 0.0, 0.0}, whole = 0.0;
    for (const MapLand& m : maps) {
        const float dx = std::max({m.x0 - x, x - m.x1, 0.0f}), dz = std::max({m.z0 - z, z - m.z1, 0.0f});
        const double off = 1.0 + double(dx * dx + dz * dz) / double(kSoft * kSoft);
        const double w = 1.0 / (off * off * off * off);
        for (int k = 0; k < 3; ++k) sum[k] += w * double(m.albedo[k]);
        whole += w;
    }
    if (whole <= 0.0) return;
    for (int k = 0; k < 3; ++k) rgb[k] = float(sum[k] / whole);
}

void append(FarMesh& to, const FarMesh& from) {
    const uint32_t base = uint32_t(to.v.size());
    const size_t before = to.i.size() / 3;
    to.tex.resize(before, -1);  // a mesh made by hand: no textures, one-sided
    to.flags.resize(before, 0);
    to.v.insert(to.v.end(), from.v.begin(), from.v.end());
    for (uint32_t k : from.i) to.i.push_back(base + k);
    const size_t added = from.i.size() / 3;
    for (size_t t = 0; t < added; ++t) {
        to.tex.push_back(t < from.tex.size() ? from.tex[t] : -1);
        to.flags.push_back(t < from.flags.size() ? from.flags[t] : 0);
    }
    for (FarPart p : from.parts) {
        p.first += base;
        to.parts.push_back(p);
    }
}

}  // namespace uagfx::realhz
