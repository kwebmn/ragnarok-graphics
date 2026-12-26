#include "core/ground_cells.hpp"

#include <cstring>

#include <algorithm>
#include <cmath>

#include "core/round.hpp"

// 3.0.5-beta.9: floorInt for int(std::floor(...)) - the same answers without the 32-bit build's x87 library call, six a
// ground triangle each frame (R-VMPQKX)
namespace uagfx::ground_cells {

namespace {

// 3.0.24-beta.120: a vertex at one of cell (ix, iz)'s corners (the world's x, z within 2 % of the side) names its
// height there
void noteCorner(Grid& g, int ix, int iz, float x, float z, float y) {
    const float fx = (x - g.originX) / g.side - float(ix), fz = (z - g.originZ) / g.side - float(iz);
    const float rx = std::round(fx), rz = std::round(fz);
    if (std::fabs(fx - rx) > 0.02f || std::fabs(fz - rz) > 0.02f || rx < 0.0f || rx > 1.0f || rz < 0.0f ||
        rz > 1.0f)
        return;
    g.corners[(size_t(iz) * size_t(g.width) + size_t(ix)) * 4 + size_t(rz) * 2 + size_t(rx)] = y;
}

// IEEE half floats (the card's f16tof32)
uint16_t toHalf(float f) {
    uint32_t x = 0;
    std::memcpy(&x, &f, 4);
    const uint32_t sign = (x >> 16) & 0x8000u, mant = x & 0x7FFFFFu;
    const int exp = int((x >> 23) & 0xFFu) - 127 + 15;
    if (exp >= 31) return uint16_t(sign | 0x7BFFu);  // the most there is
    if (exp <= 0) {
        if (exp < -10) return uint16_t(sign);
        const uint32_t m = mant | 0x800000u, shift = uint32_t(14 - exp);
        uint32_t h = m >> shift;
        if ((m >> (shift - 1)) & 1u) ++h;
        return uint16_t(sign | h);
    }
    uint32_t h = (uint32_t(exp) << 10) | (mant >> 13);
    if (mant & 0x1000u) ++h;  // rounded to the nearest
    return uint16_t(sign | h);
}

float fromHalf(uint16_t h) {
    const uint32_t sign = uint32_t(h & 0x8000u) << 16, exp = (h >> 10) & 0x1Fu, mant = h & 0x3FFu;
    if (exp == 0) {
        const float v = std::ldexp(float(mant), -24);
        return sign ? -v : v;
    }
    const uint32_t x = sign | ((exp - 15 + 127) << 23) | (mant << 13);
    float f = 0.0f;
    std::memcpy(&f, &x, 4);
    return f;
}

float bitsOf(uint32_t x) {
    float f = 0.0f;
    std::memcpy(&f, &x, 4);
    return f;
}

}  // namespace

bool cornersKnown(const Grid& g, int x, int z) {
    if (x < 0 || z < 0 || x >= g.width || z >= g.height || g.corners.size() < size_t(g.width) * size_t(g.height) * 4)
        return false;
    const float* c = &g.corners[(size_t(z) * size_t(g.width) + size_t(x)) * 4];
    return c[0] < kNoCorner && c[1] < kNoCorner && c[2] < kNoCorner && c[3] < kNoCorner;
}

bool known(const Grid& g) {
    return g.side > 0.0f && g.width > 0 && g.height > 0 &&
           g.span.size() >= size_t(g.width) * size_t(g.height) * 2;
}

Stands standsOn(const Grid& g, int x, int z) {
    if (!known(g) || x < 0 || z < 0 || x >= g.width || z >= g.height) return Stands::NotNoted;
    const float* s = &g.span[(size_t(z) * size_t(g.width) + size_t(x)) * 2];
    if (s[0] <= s[1]) return Stands::Ground;
    return s[0] > kBareFrom ? Stands::Bare : Stands::NotNoted;
}

std::vector<float> packed(const Grid& g) {
    const size_t cells = size_t(g.width) * size_t(g.height);
    std::vector<float> out(cells * 4, 0.0f);
    if (g.span.size() < cells * 2) return out;
    for (int z = 0; z < g.height; ++z)
        for (int x = 0; x < g.width; ++x) {
            const size_t i = size_t(z) * size_t(g.width) + size_t(x);
            out[i * 4] = g.span[i * 2];
            out[i * 4 + 1] = g.span[i * 2 + 1];
            if (!cornersKnown(g, x, z) || g.span[i * 2] > g.span[i * 2 + 1]) {
                out[i * 4 + 2] = out[i * 4 + 3] = bitsOf(0xFFFFFFFFu);
                continue;
            }
            const float* c = &g.corners[i * 4];
            const float low = g.span[i * 2];
            const auto pair = [&](float a, float b) {
                return bitsOf(uint32_t(toHalf(std::max(0.0f, a - low))) |
                              (uint32_t(toHalf(std::max(0.0f, b - low))) << 16));
            };
            out[i * 4 + 2] = pair(c[0], c[1]);
            out[i * 4 + 3] = pair(c[2], c[3]);
        }
    return out;
}

void unpackCorners(float lowest, float b, float a, float out[4]) {
    uint32_t xb = 0, xa = 0;
    std::memcpy(&xb, &b, 4);
    std::memcpy(&xa, &a, 4);
    out[0] = lowest + fromHalf(uint16_t(xb & 0xFFFFu));
    out[1] = lowest + fromHalf(uint16_t(xb >> 16));
    out[2] = lowest + fromHalf(uint16_t(xa & 0xFFFFu));
    out[3] = lowest + fromHalf(uint16_t(xa >> 16));
}

Grid build(const std::vector<seams::Triangle>& ground) {
    Grid g;
    const float side = seams::cellSide(ground);
    if (side < 0.5f || ground.empty()) return g;
    // the cells' corners lie on the grid of the first vertex (as seams::build's)
    const float ox = ground[0].v[0].pos[0] - std::floor(ground[0].v[0].pos[0] / side) * side;
    const float oz = ground[0].v[0].pos[2] - std::floor(ground[0].v[0].pos[2] / side) * side;
    double mx = 0.0, mz = 0.0;
    for (const seams::Triangle& t : ground) {
        mx += (t.v[0].pos[0] + t.v[1].pos[0] + t.v[2].pos[0]) / 3.0;
        mz += (t.v[0].pos[2] + t.v[1].pos[2] + t.v[2].pos[2]) / 3.0;
    }
    mx /= double(ground.size());
    mz /= double(ground.size());
    int x0 = 1 << 30, z0 = 1 << 30, x1 = -(1 << 30), z1 = -(1 << 30);
    for (const seams::Triangle& t : ground) {
        const float cx = (t.v[0].pos[0] + t.v[1].pos[0] + t.v[2].pos[0]) / 3.0f;
        const float cz = (t.v[0].pos[2] + t.v[1].pos[2] + t.v[2].pos[2]) / 3.0f;
        x0 = std::min(x0, floorInt((cx - ox) / side));
        x1 = std::max(x1, floorInt((cx - ox) / side));
        z0 = std::min(z0, floorInt((cz - oz) / side));
        z1 = std::max(z1, floorInt((cz - oz) / side));
    }
    // at most kMostSide a side, about the middle
    const int midX = floorInt((float(mx) - ox) / side), midZ = floorInt((float(mz) - oz) / side);
    x0 = std::max(x0, midX - kMostSide / 2);
    z0 = std::max(z0, midZ - kMostSide / 2);
    x1 = std::min(x1, x0 + kMostSide - 1);
    z1 = std::min(z1, z0 + kMostSide - 1);
    if (x1 < x0 || z1 < z0) return g;
    g.side = side;
    g.originX = ox + float(x0) * side;
    g.originZ = oz + float(z0) * side;
    g.width = x1 - x0 + 1;
    g.height = z1 - z0 + 1;
    g.span.assign(size_t(g.width) * size_t(g.height) * 2, 0.0f);
    for (size_t i = 0; i < g.span.size(); i += 2) {
        g.span[i] = kNotNoted;
        g.span[i + 1] = -kNotNoted;
    }
    g.corners.assign(size_t(g.width) * size_t(g.height) * 4, kNoCorner);
    for (const seams::Triangle& t : ground) {
        // the ground's own faces only: the cliffs' walls stand up between two heights
        const float ax = t.v[1].pos[0] - t.v[0].pos[0], ay = t.v[1].pos[1] - t.v[0].pos[1],
                    az = t.v[1].pos[2] - t.v[0].pos[2], bx = t.v[2].pos[0] - t.v[0].pos[0],
                    by = t.v[2].pos[1] - t.v[0].pos[1], bz = t.v[2].pos[2] - t.v[0].pos[2];
        const float nx = ay * bz - az * by, ny = az * bx - ax * bz, nz = ax * by - ay * bx;
        if (std::fabs(ny) < 0.6f * std::sqrt(nx * nx + ny * ny + nz * nz)) continue;
        const float cx = (t.v[0].pos[0] + t.v[1].pos[0] + t.v[2].pos[0]) / 3.0f;
        const float cz = (t.v[0].pos[2] + t.v[1].pos[2] + t.v[2].pos[2]) / 3.0f;
        const int ix = floorInt((cx - g.originX) / side), iz = floorInt((cz - g.originZ) / side);
        if (ix < 0 || iz < 0 || ix >= g.width || iz >= g.height) continue;
        float* s = &g.span[(size_t(iz) * size_t(g.width) + size_t(ix)) * 2];
        for (const seams::Vertex& v : t.v) {
            s[0] = std::min(s[0], v.pos[1]);
            s[1] = std::max(s[1], v.pos[1]);
            noteCorner(g, ix, iz, v.pos[0], v.pos[2], v.pos[1]);
        }
    }
    return g;
}

Grid ofMeshes(const std::vector<const terrain::Mesh*>& meshes, int width, int height, float zoom, int signX, int signY,
              int signZ) {
    Grid g;
    if (meshes.empty() || width <= 0 || height <= 0 || zoom < 0.5f) return g;
    // at most kMostSide a side, about the map's middle
    const int w = std::min(width, kMostSide), h = std::min(height, kMostSide);
    const int x0 = (width - w) / 2, z0 = (height - h) / 2;  // the first of the file's cells kept
    g.side = zoom;
    g.width = w;
    g.height = h;
    g.originX = -0.5f * float(w) * zoom;  // the map's middle at 0 either way round
    g.originZ = -0.5f * float(h) * zoom;
    g.span.assign(size_t(w) * size_t(h) * 2, 0.0f);
    for (size_t i = 0; i < g.span.size(); i += 2) {
        g.span[i] = kNotNoted;
        g.span[i + 1] = -kNotNoted;
    }
    g.corners.assign(size_t(w) * size_t(h) * 4, kNoCorner);
    const float up = signY < 0 ? -1.0f : 1.0f;
    const float sx = signX < 0 ? -1.0f : 1.0f, sz = signZ < 0 ? -1.0f : 1.0f;
    for (const terrain::Mesh* mesh : meshes) {
        if (!mesh) continue;
        for (const terrain::Batch& b : mesh->batches) {
            if (b.layer != terrain::kGround) continue;
            for (uint32_t i = b.firstIndex; i + 3 <= b.firstIndex + b.indexCount; i += 3) {
                const terrain::Vertex* v[3];
                bool ok = true;
                for (int k = 0; k < 3 && ok; ++k) {
                    const size_t at = size_t(b.firstVertex) + mesh->indices[i + size_t(k)];
                    ok = at < mesh->vertices.size();
                    if (ok) v[k] = &mesh->vertices[at];
                }
                // a wall's (terrain::isWall: also one with no face at all, two corners at one place)
                if (!ok || terrain::isWall(*v[0]) || terrain::isWall(*v[1]) || terrain::isWall(*v[2])) continue;
                // the ground's own faces only: the cliffs' walls stand up between two heights (as build's)
                const float ax = v[1]->pos[0] - v[0]->pos[0], ay = v[1]->pos[1] - v[0]->pos[1],
                            az = v[1]->pos[2] - v[0]->pos[2], bx = v[2]->pos[0] - v[0]->pos[0],
                            by = v[2]->pos[1] - v[0]->pos[1], bz = v[2]->pos[2] - v[0]->pos[2];
                const float nx = ay * bz - az * by, ny = az * bx - ax * bz, nz = ax * by - ay * bx;
                const float nn = nx * nx + ny * ny + nz * nz;
                if (nn < 1e-12f || std::fabs(ny) < 0.6f * std::sqrt(nn)) continue;
                const float cx = (v[0]->pos[0] + v[1]->pos[0] + v[2]->pos[0]) / 3.0f;
                const float cz = (v[0]->pos[2] + v[1]->pos[2] + v[2]->pos[2]) / 3.0f;
                int ix = floorInt(cx / zoom + 0.5f * float(width)) - x0;
                int iz = floorInt(cz / zoom + 0.5f * float(height)) - z0;
                if (ix < 0 || iz < 0 || ix >= w || iz >= h) continue;
                if (signX < 0) ix = w - 1 - ix;
                if (signZ < 0) iz = h - 1 - iz;
                float* s = &g.span[(size_t(iz) * size_t(w) + size_t(ix)) * 2];
                for (const terrain::Vertex* p : v) {
                    for (const float y : {p->pos[1] * up, p->plain * up}) {
                        s[0] = std::min(s[0], y);
                        s[1] = std::max(s[1], y);
                    }
                    noteCorner(g, ix, iz, p->pos[0] * sx, p->pos[2] * sz, p->pos[1] * up);  // 3.0.24-beta.120
                }
            }
        }
    }
    return g;
}

namespace {

// the shaders' bladeGreen (grass3d_vs, grass_ps): how green a colour is by the grass's measure, 0-1
float greenOf(uint32_t argb) {
    const float r = float((argb >> 16) & 0xFF) / 255.0f, gr = float((argb >> 8) & 0xFF) / 255.0f,
                b = float(argb & 0xFF) / 255.0f;
    const float a = std::min((gr / std::max(r, 1e-4f) - 0.96f) / 0.05f, (gr / std::max(b, 1e-4f) - 1.08f) / 0.08f);
    return std::clamp(std::min(a, (gr - 0.08f) / 0.04f), 0.0f, 1.0f);
}

// 3.0.22-beta.19: pale stone - light and grey (paving's stones; a forest floor's soil is dark, a meadow warm)
float stoneOf(uint32_t argb) {
    const float r = float((argb >> 16) & 0xFF) / 255.0f, gr = float((argb >> 8) & 0xFF) / 255.0f,
                b = float(argb & 0xFF) / 255.0f;
    const float luma = 0.30f * r + 0.59f * gr + 0.11f * b, top = std::max({r, gr, b}), low = std::min({r, gr, b});
    const float saturation = top > 1e-4f ? (top - low) / top : 0.0f;
    return luma >= 0.55f && saturation <= 0.22f ? 1.0f : 0.0f;
}

}  // namespace

float greenOfCell(const gnd::Ground& g, size_t cell, const std::vector<Picture>& pictures) {
    return lookOfCell(g, cell, pictures).green;
}

bool grassyLook(const CellLook& l) {
    return l.green < 0.0f || (l.green >= kGrassy && (l.stone < kPaving || l.green >= kLawn));
}

CellLook lookOfCell(const gnd::Ground& g, size_t cell, const std::vector<Picture>& pictures) {
    CellLook out;
    if (cell >= g.cells.size()) return out;
    const gnd::Cell& c = g.cells[cell];
    if (c.top < 0 || size_t(c.top) >= g.surfaces.size()) return out;
    const gnd::Surface& s = g.surfaces[size_t(c.top)];
    if (s.texture < 0 || size_t(s.texture) >= pictures.size()) return out;
    const Picture& p = pictures[size_t(s.texture)];
    if (!p.argb || p.width <= 0 || p.height <= 0) return out;
    constexpr int kAcross = 8;  // its picture's part looked at so many times each way
    const float u0 = std::min({s.u[0], s.u[1], s.u[2], s.u[3]}), u1 = std::max({s.u[0], s.u[1], s.u[2], s.u[3]});
    const float v0 = std::min({s.v[0], s.v[1], s.v[2], s.v[3]}), v1 = std::max({s.v[0], s.v[1], s.v[2], s.v[3]});
    float sum = 0.0f, stone = 0.0f;
    for (int j = 0; j < kAcross; ++j)
        for (int k = 0; k < kAcross; ++k) {
            const float u = u0 + (u1 - u0) * (float(k) + 0.5f) / float(kAcross);
            const float v = v0 + (v1 - v0) * (float(j) + 0.5f) / float(kAcross);
            const int x = std::clamp(floorInt(u * float(p.width)), 0, p.width - 1);
            const int y = std::clamp(floorInt(v * float(p.height)), 0, p.height - 1);
            const uint32_t argb = p.argb[size_t(y) * size_t(p.width) + size_t(x)];
            sum += greenOf(argb);
            stone += stoneOf(argb);
        }
    out.green = sum / float(kAcross * kAcross);
    out.stone = stone / float(kAcross * kAcross);
    return out;
}

std::vector<uint8_t> grassyCells(const gnd::Ground& g, const std::vector<Picture>& pictures) {
    const int w = std::max(g.width, 0), h = std::max(g.height, 0);
    std::vector<uint8_t> out(size_t(w) * size_t(h), 1);
    if (g.cells.size() < out.size()) return out;
    for (size_t i = 0; i < out.size(); ++i) {
        out[i] = grassyLook(lookOfCell(g, i, pictures)) ? 1 : 0;  // 3.0.22-beta.19: paving apart
    }
    return out;
}

std::vector<uint8_t> grassyCells(const gnd::Ground& g, const PictureOf& pictureOf) {
    const int w = std::max(g.width, 0), h = std::max(g.height, 0);
    std::vector<uint8_t> out(size_t(w) * size_t(h), 1);
    if (g.cells.size() < out.size() || !pictureOf) return out;
    std::vector<std::vector<uint32_t>> cellsOf(g.textures.size());  // the cells whose tops wear each texture
    for (size_t i = 0; i < out.size(); ++i) {
        const gnd::Cell& c = g.cells[i];
        if (c.top < 0 || size_t(c.top) >= g.surfaces.size()) continue;
        const int texture = g.surfaces[size_t(c.top)].texture;
        if (texture >= 0 && size_t(texture) < cellsOf.size()) cellsOf[size_t(texture)].push_back(uint32_t(i));
    }
    std::vector<Picture> one(g.textures.size());  // the one known at the time
    for (size_t t = 0; t < cellsOf.size(); ++t) {
        Picture p;
        if (cellsOf[t].empty() || !pictureOf(t, p)) continue;
        one[t] = p;
        for (const uint32_t i : cellsOf[t]) {
            out[i] = grassyLook(lookOfCell(g, i, one)) ? 1 : 0;  // 3.0.22-beta.19: paving apart
        }
        one[t] = Picture{};
    }
    return out;
}

size_t dropWhere(Grid& g, const std::function<bool(float x, float z)>& off) {
    if (!known(g)) return 0;
    size_t dropped = 0;
    for (int z = 0; z < g.height; ++z)
        for (int x = 0; x < g.width; ++x) {
            float* s = &g.span[(size_t(z) * size_t(g.width) + size_t(x)) * 2];
            if (s[0] > s[1]) continue;  // no ground there already
            if (!off(g.originX + (float(x) + 0.5f) * g.side, g.originZ + (float(z) + 0.5f) * g.side)) continue;
            s[0] = kBare;  // 3.0.27-beta.79: told apart from a cell not noted (standsOn)
            s[1] = -kBare;
            ++dropped;
        }
    return dropped;
}

}  // namespace uagfx::ground_cells
