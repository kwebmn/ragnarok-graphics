#include "core/real_horizon_mesh.hpp"

#include <algorithm>
#include <cmath>

#include "core/real_horizon.hpp"

namespace uagfx::realhz {
namespace {

constexpr float kWater[3] = {0.10f, 0.22f, 0.30f};  // linear: the far water's own colour (the sky lights it)
constexpr float kVoid = 0.0012f;  // linear (0.035 shown, the mock-up's): a texture this dark is the edges' void

void quad(FarMesh& m, const float p[4][3], const float albedo[3], float shadow) {
    // the quad's normal: its two triangles' (from (x + 1, y) to (x, y + 1), as core/terrain cuts a cell), averaged
    const auto cross = [](const float a[3], const float b[3], const float c[3], float n[3]) {
        const float u[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]}, v[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
        n[0] = u[1] * v[2] - u[2] * v[1], n[1] = u[2] * v[0] - u[0] * v[2], n[2] = u[0] * v[1] - u[1] * v[0];
    };
    float n1[3], n2[3];
    cross(p[0], p[1], p[2], n1);
    cross(p[1], p[3], p[2], n2);
    float n[3] = {n1[0] + n2[0], n1[1] + n2[1], n1[2] + n2[2]};
    if (n[1] > 0) n[0] = -n[0], n[1] = -n[1], n[2] = -n[2];  // up is -y
    const float l = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    if (l > 1e-9f)
        for (float& c : n) c /= l;
    else
        n[0] = 0, n[1] = -1, n[2] = 0;
    const uint32_t base = uint32_t(m.v.size());
    for (int k = 0; k < 4; ++k) {
        FarVertex fv{};
        std::copy(p[k], p[k] + 3, fv.pos);
        std::copy(albedo, albedo + 3, fv.albedo);
        std::copy(n, n + 3, fv.normal);
        fv.shadow = shadow;
        m.v.push_back(fv);
    }
    for (uint32_t k : {0u, 1u, 2u, 1u, 3u, 2u}) m.i.push_back(base + k);
}

float meanBrightness(const gnd::Ground& g, uint16_t lightmap) {
    if (lightmap >= g.lightmaps.size()) return 1.0f;
    float s = 0;
    for (uint8_t b : g.lightmaps[lightmap].brightness) s += float(b);
    return s / (64.0f * 255.0f);
}

}  // namespace

FarMesh groundOf(const gnd::Ground& g, const AverageOf& avg) {
    FarMesh m;
    std::vector<float> colours(g.textures.size() * 3, 0.5f);
    for (size_t t = 0; t < g.textures.size(); ++t) {
        float rgb[3];
        if (avg && avg(g.textures[t], rgb)) std::copy(rgb, rgb + 3, &colours[t * 3]);
    }
    const float hw = float(g.width) * 0.5f, hh = float(g.height) * 0.5f;
    for (int j = 0; j < g.height; ++j)
        for (int i = 0; i < g.width; ++i) {
            const gnd::Cell& c = g.cells[size_t(j) * size_t(g.width) + size_t(i)];
            if (c.top < 0 || size_t(c.top) >= g.surfaces.size()) continue;
            const gnd::Surface& s = g.surfaces[size_t(c.top)];
            float albedo[3] = {0.5f, 0.5f, 0.5f};
            if (s.texture >= 0 && size_t(s.texture) < g.textures.size())
                std::copy(&colours[size_t(s.texture) * 3], &colours[size_t(s.texture) * 3] + 3, albedo);
            if (albedo[0] + albedo[1] + albedo[2] < 3.0f * kVoid) continue;  // the edges' black «outside»
            const float tint[3] = {float((s.color >> 16) & 255) / 255.0f, float((s.color >> 8) & 255) / 255.0f,
                                   float(s.color & 255) / 255.0f};
            for (int k = 0; k < 3; ++k) albedo[k] *= tint[k] * tint[k];  // its colour, linear
            const float x0 = (float(i) - hw) * g.zoom, x1 = x0 + g.zoom;
            const float z0 = (float(j) - hh) * g.zoom, z1 = z0 + g.zoom;
            const float p[4][3] = {{x0, c.h[0], z0}, {x1, c.h[1], z0}, {x0, c.h[2], z1}, {x1, c.h[3], z1}};
            quad(m, p, albedo, meanBrightness(g, s.lightmap));
        }
    return m;
}

bool keepModel(float height, float width, bool town, size_t& smallSeen) {
    if (town || height > 70.0f || width > 100.0f) return true;
    return (smallSeen++ % 8) == 0;
}

FarMesh fromMesh(const terrain::Mesh& mesh, const std::vector<std::string>& textures, const AverageOf& avg) {
    FarMesh m;
    for (const terrain::Batch& b : mesh.batches) {
        float albedo[3] = {0.5f, 0.5f, 0.5f};
        if (b.texture >= 0 && size_t(b.texture) < textures.size() && avg) avg(textures[size_t(b.texture)], albedo);
        const uint32_t base = uint32_t(m.v.size());
        for (uint32_t k = 0; k < b.vertexCount; ++k) {
            const terrain::Vertex& s = mesh.vertices[b.firstVertex + k];
            FarVertex fv{};
            std::copy(s.pos, s.pos + 3, fv.pos);
            std::copy(albedo, albedo + 3, fv.albedo);
            std::copy(s.normal, s.normal + 3, fv.normal);
            fv.shadow = 1.0f;
            m.v.push_back(fv);
        }
        for (uint32_t k = 0; k < b.indexCount; ++k) m.i.push_back(base + mesh.indices[b.firstIndex + k]);
    }
    return m;
}

FarMesh waterOf(const gnd::Ground& g, float level) {
    FarMesh m;
    const float hw = float(g.width) * 0.5f, hh = float(g.height) * 0.5f;
    for (int j = 0; j < g.height; ++j) {
        int from = -1;
        for (int i = 0; i <= g.width; ++i) {
            bool wet = false;
            if (i < g.width) {
                const gnd::Cell& c = g.cells[size_t(j) * size_t(g.width) + size_t(i)];
                wet = c.top >= 0 && (c.h[0] + c.h[1] + c.h[2] + c.h[3]) * 0.25f > level;  // under it: up is -y
            }
            if (wet && from < 0) from = i;
            if (!wet && from >= 0) {
                const float x0 = (float(from) - hw) * g.zoom, x1 = (float(i) - hw) * g.zoom;
                const float z0 = (float(j) - hh) * g.zoom, z1 = z0 + g.zoom;
                const float p[4][3] = {{x0, level, z0}, {x1, level, z0}, {x0, level, z1}, {x1, level, z1}};
                quad(m, p, kWater, 1.0f);
                from = -1;
            }
        }
    }
    return m;
}

float medianHeight(const FarMesh& ground) {
    if (ground.v.empty()) return 0.0f;
    std::vector<float> ys;
    ys.reserve(ground.v.size());
    for (const FarVertex& v : ground.v) ys.push_back(v.pos[1]);
    std::nth_element(ys.begin(), ys.begin() + std::ptrdiff_t(ys.size() / 2), ys.end());
    return ys[ys.size() / 2];
}

bool seaMap(const FarMesh& ground, float water) {
    size_t under = 0;
    for (const FarVertex& v : ground.v) under += v.pos[1] > water ? 1 : 0;
    return under * 3 > ground.v.size();
}

float liftOf(const FarMesh& ground, const FarMesh& ours, bool sea, float ourWater, float theirWater) {
    return sea ? ourWater - theirWater : medianHeight(ours) - medianHeight(ground);
}

void place(FarMesh& m, float dx, float dz, float lift) {
    for (FarVertex& v : m.v) v.pos[0] += dx, v.pos[1] += lift, v.pos[2] += dz;
}

void raise(FarMesh& m, float med, float eyeX, float eyeZ, float k) {
    if (!(k > 1.0f)) return;
    for (FarVertex& v : m.v) {
        if (v.pos[1] >= med) continue;  // at the median or under it: as it is (up is -y)
        const float dx = v.pos[0] - eyeX, dz = v.pos[2] - eyeZ;
        v.pos[1] = med + (v.pos[1] - med) * raiseOf(std::sqrt(dx * dx + dz * dz) / kUnitsPerCell, k);
    }
}

FarMesh landRing(float y, const float albedo[3], float r0, float r1) {
    FarMesh m;
    constexpr int kSegments = 96;  // 3.75 degrees a quad
    std::vector<float> radii;
    for (float r = r0; r < r1; r *= 1.25f) radii.push_back(r * kUnitsPerCell);
    radii.push_back(r1 * kUnitsPerCell);
    for (size_t k = 0; k + 1 < radii.size(); ++k)
        for (int j = 0; j < kSegments; ++j) {
            const float a0 = 6.2831853f * float(j) / kSegments, a1 = 6.2831853f * float(j + 1) / kSegments;
            const float p[4][3] = {{radii[k] * std::cos(a0), y, radii[k] * std::sin(a0)},
                                   {radii[k] * std::cos(a1), y, radii[k] * std::sin(a1)},
                                   {radii[k + 1] * std::cos(a0), y, radii[k + 1] * std::sin(a0)},
                                   {radii[k + 1] * std::cos(a1), y, radii[k + 1] * std::sin(a1)}};
            quad(m, p, albedo, 1.0f);
        }
    return m;
}

void append(FarMesh& to, const FarMesh& from) {
    const uint32_t base = uint32_t(to.v.size());
    to.v.insert(to.v.end(), from.v.begin(), from.v.end());
    for (uint32_t k : from.i) to.i.push_back(base + k);
}

}  // namespace uagfx::realhz
