#pragma once
#include <array>
#include <cmath>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "core/gnd.hpp"
#include "core/shell_mesh.hpp"
#include "core/terrain.hpp"

// A small place for the tests of the walls and ceilings we give rooms and caves (core/shells, core/room_shell,
// core/cave_shell): floors at a height, the makers' walls at their edges, pictures painted by rule
namespace shellsite {

using namespace uagfx;
using Rgb = std::array<float, 3>;
using Paint = std::function<Rgb(float u, float v)>;  // a picture's colour at a place of it, 0 to 1

inline float grain(int x, int y) {  // -1 to 1
    const uint32_t h = (uint32_t(x) * 73856093u ^ uint32_t(y) * 19349663u) * 2654435761u;
    return float((h >> 16) & 1023u) / 511.5f - 1.0f;
}

struct Site {
    static constexpr int kSide = 64;
    gnd::Ground g;
    std::vector<uint8_t> walk;
    std::vector<std::vector<uint32_t>> painted;

    Site(int w, int h) {
        g.width = w, g.height = h;
        g.zoom = 10.0f;
        g.cells.resize(size_t(w) * size_t(h));
        gnd::Lightmap lit{};
        std::fill(lit.brightness, lit.brightness + 64, uint8_t(200));
        g.lightmaps.push_back(lit);
        walk.assign(g.cells.size(), 0);
    }
    gnd::Cell& cell(int x, int y) { return g.cells[size_t(y) * size_t(g.width) + size_t(x)]; }
    int picture(const char* name, const Paint& paint) {
        std::vector<uint32_t> p(size_t(kSide) * kSide);
        for (int y = 0; y < kSide; ++y)
            for (int x = 0; x < kSide; ++x) {
                const Rgb c = paint((float(x) + 0.5f) / kSide, (float(y) + 0.5f) / kSide);
                uint32_t argb = 0xFF000000u;
                for (int q = 0; q < 3; ++q)
                    argb |= uint32_t(std::min(std::max(c[size_t(q)], 0.0f), 1.0f) * 255.0f + 0.5f) << (16 - 8 * q);
                p[size_t(y) * kSide + size_t(x)] = argb;
            }
        painted.push_back(std::move(p));
        g.textures.push_back(name);
        return int(g.textures.size()) - 1;
    }
    int surface(int texture, std::array<float, 4> u, std::array<float, 4> v) {
        gnd::Surface s;
        std::copy(u.begin(), u.end(), s.u), std::copy(v.begin(), v.end(), s.v);
        s.texture = int16_t(texture);
        g.surfaces.push_back(s);
        return int(g.surfaces.size()) - 1;
    }
    // a floor [x0, x1) by [y0, y1) at `up`, each picture of it over 4 by 4 cells
    void floor(int x0, int y0, int x1, int y1, float up, int texture, bool walked = true) {
        for (int y = y0; y < y1; ++y)
            for (int x = x0; x < x1; ++x) {
                gnd::Cell& c = cell(x, y);
                for (float& h : c.h) h = -up;
                const float u = float(x & 3) / 4.0f, v = float(y & 3) / 4.0f;
                c.top = surface(texture, {u, u + 0.25f, u, u + 0.25f}, {v, v, v + 0.25f, v + 0.25f});
                walk[size_t(y) * size_t(g.width) + size_t(x)] = walked ? 1 : 0;
            }
    }
    // the makers' wall on a cell's side k (shellmesh::kSides): the cell beyond stands `tall` over it, black on its top;
    // the side wears the wall's picture, `piece` of its four across, its upper edge at v 0, its foot at v 1
    void wall(int x, int y, int k, float tall, int texture, int piece = 0) {
        const shellmesh::Side& s = shellmesh::kSides[k];
        const float up = shellmesh::upOf(cell(x, y)) + tall;
        gnd::Cell& beyond = cell(x + s.dx, y + s.dy);
        for (float& h : beyond.h) h = -up;
        const float u0 = float(piece) / 4.0f, u1 = u0 + 0.25f;
        // the cell's own surface: its corners 0 and 1 on the cell's edge, the low one
        const bool own = k == 0 || k == 2;
        const int at = surface(texture, {u0, u1, u0, u1},
                               own ? std::array<float, 4>{1, 1, 0, 0} : std::array<float, 4>{0, 0, 1, 1});
        (k == 0 ? cell(x, y).right : k == 1 ? beyond.right : k == 2 ? cell(x, y).front : beyond.front) = at;
    }
    shellmesh::PictureOf pictures() const {
        return [this](int texture, shellmesh::Pixels& out) {
            if (texture < 0 || size_t(texture) >= painted.size()) return false;
            out.width = out.height = kSide, out.argb = painted[size_t(texture)].data();
            return true;
        };
    }
    // its walk map's file (core/near_ring walkOf's): two by two cells of a ground cell's, at the ground's height
    std::vector<uint8_t> gat(float over = 0.0f) const {
        std::vector<uint8_t> out{'G', 'R', 'A', 'T', 1, 2};
        const auto put = [&](const void* p, size_t n) {
            const uint8_t* b = static_cast<const uint8_t*>(p);
            out.insert(out.end(), b, b + n);
        };
        const int32_t w = g.width * 2, h = g.height * 2;
        put(&w, 4), put(&h, 4);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                const size_t i = size_t(y / 2) * size_t(g.width) + size_t(x / 2);
                for (int k = 0; k < 4; ++k) {
                    const float at = g.cells[i].h[k] - over;
                    put(&at, 4);
                }
                const int32_t type = walk[i] ? 0 : 1;
                put(&type, 4);
            }
        return out;
    }
};

// ---- pictures

inline Rgb grey(float l) { return {l, l, l}; }
// a wall of plain stone: a light cornice over it, a dark plinth under it, `mark` a sign on it left of its middle
inline Paint stoneWall(bool mark = false) {
    return [mark](float u, float v) {
        if (v < 0.125f) return grey(0.85f);
        if (v > 0.875f) return grey(0.25f);
        const float across = u * 4.0f - std::floor(u * 4.0f);  // within its piece
        if (mark && across > 0.25f && across < 0.45f && v > 0.4f && v < 0.6f) return grey(0.42f);
        return grey(0.5f + 0.012f * grain(int(u * 64), int(v * 64)));
    };
}
// planks along u: a brown, a dark joint each eighth of it
inline Rgb planks(float u, float v) {
    const float joint = v * 16.0f - std::floor(v * 16.0f) < 0.25f ? 0.6f : 1.0f;
    const float l = joint * (1.0f + 0.02f * grain(int(u * 8), int(v * 64)));
    return {0.52f * l, 0.36f * l, 0.20f * l};
}
inline Rgb flagstones(float u, float v) { return grey(0.45f + 0.06f * grain(int(u * 64), int(v * 64))); }

// ---- a mesh's faces

struct Triangle {
    std::array<std::array<float, 3>, 3> at;
    std::array<float, 3> normal;  // its corners' together
    int texture = -1;
};
inline std::vector<Triangle> trianglesOf(const terrain::Mesh& m) {
    std::vector<Triangle> out;
    for (const terrain::Batch& b : m.batches)
        for (uint32_t i = 0; i + 2 < b.indexCount; i += 3) {
            Triangle t;
            t.normal = {0, 0, 0}, t.texture = b.texture;
            for (size_t k = 0; k < 3; ++k) {
                const terrain::Vertex& v = m.vertices[b.firstVertex + m.indices[b.firstIndex + i + k]];
                for (size_t q = 0; q < 3; ++q) t.at[k][q] = v.pos[q], t.normal[q] += v.normal[q];
            }
            out.push_back(t);
        }
    return out;
}
// twice its area along its corners' normals: above 0, it runs as the faces of a shell do (own_ground::behindOf)
inline float along(const Triangle& t) {
    std::array<float, 3> p{}, q{};
    for (size_t k = 0; k < 3; ++k) p[k] = t.at[1][k] - t.at[0][k], q[k] = t.at[2][k] - t.at[0][k];
    const float n = std::sqrt(t.normal[0] * t.normal[0] + t.normal[1] * t.normal[1] + t.normal[2] * t.normal[2]);
    return ((p[1] * q[2] - p[2] * q[1]) * t.normal[0] + (p[2] * q[0] - p[0] * q[2]) * t.normal[1] +
            (p[0] * q[1] - p[1] * q[0]) * t.normal[2]) / std::max(n, 1e-6f);
}

}  // namespace shellsite
