#include "core/ground_heights.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>

namespace uagfx::ground_heights {

bool parse(const uint8_t* data, size_t size, Ground& out, std::string& error) {
    out = Ground{};
    const auto i32 = [&](size_t at) {
        int32_t v = 0;
        std::memcpy(&v, data + at, 4);
        return v;
    };
    if (!data || size < 26 || std::memcmp(data, "GRGN", 4) != 0) {
        error = "not a .gnd";
        return false;
    }
    const int32_t width = i32(6), height = i32(10), textures = i32(18), length = i32(22);
    float zoom = 0.0f;
    std::memcpy(&zoom, data + 14, 4);
    if (width <= 0 || height <= 0 || width > 4096 || height > 4096 || !(zoom > 0.0f && zoom < 1000.0f) ||
        textures < 0 || textures > 4096 || length < 0 || length > 256) {
        error = "its header makes no sense";
        return false;
    }
    uint64_t at = 26 + uint64_t(textures) * uint64_t(length);
    if (at + 16 > size) {
        error = "cut short in its textures";
        return false;
    }
    const int32_t lightmaps = i32(size_t(at)), lw = i32(size_t(at) + 4), lh = i32(size_t(at) + 8);
    if (lightmaps < 0 || lw < 0 || lh < 0 || lw > 64 || lh > 64) {
        error = "its lightmaps make no sense";
        return false;
    }
    at += 16 + uint64_t(lightmaps) * uint64_t(lw) * uint64_t(lh) * 4;
    if (at + 4 > size) {
        error = "cut short in its lightmaps";
        return false;
    }
    const int32_t surfaces = i32(size_t(at));
    at += 4 + uint64_t(surfaces < 0 ? 0 : surfaces) * 40;
    const uint64_t cells = uint64_t(width) * uint64_t(height);
    if (surfaces < 0 || at + cells * 28 > size) {
        error = "cut short in its cells";
        return false;
    }
    out.width = width;
    out.height = height;
    out.zoom = zoom;
    out.corners.resize(size_t(cells) * 4);
    for (size_t c = 0; c < size_t(cells); ++c) std::memcpy(&out.corners[c * 4], data + at + c * 28, 16);
    // 2.7.57: each cell's top's texture (its surface's, 40 bytes a surface after their count) - the laid patches
    const uint64_t firstSurface = at - uint64_t(surfaces) * 40;
    std::vector<int> texture(size_t(cells), -1);
    for (size_t c = 0; c < size_t(cells); ++c) {
        const int32_t top = i32(size_t(at + c * 28 + 16));
        if (top < 0 || top >= surfaces) continue;
        int16_t t = 0;
        std::memcpy(&t, data + firstSurface + uint64_t(top) * 40 + 32, 2);
        texture[c] = t;
    }
    out.laid = laidPatches(width, height, texture);
    // 3.0.18-beta.252: the halls' floors - each texture's name once, then each cell's top
    std::vector<uint8_t> hall(size_t(textures), 0);
    for (int32_t k = 0; k < textures; ++k) {
        const char* n = reinterpret_cast<const char*>(data + 26 + uint64_t(k) * uint64_t(length));
        hall[size_t(k)] = interiorTexture(std::string(n, std::find(n, n + length, '\0'))) ? 1 : 0;
    }
    out.inside.assign(size_t(cells), 0);
    for (size_t c = 0; c < size_t(cells); ++c)
        if (texture[c] >= 0 && texture[c] < textures) out.inside[c] = hall[size_t(texture[c])];
    return true;
}

std::vector<uint8_t> laidPatches(int width, int height, const std::vector<int>& texture) {
    const size_t cells = size_t(std::max(width, 0)) * size_t(std::max(height, 0));
    std::vector<uint8_t> laid(cells, 0);
    if (texture.size() < cells) return laid;
    // the patches: one texture, side by side (4 neighbours); a rectangle filled whole is laid
    std::vector<int> patch(cells, -1);
    std::vector<uint8_t> whole;
    std::unordered_map<int, std::pair<size_t, size_t>> share;  // texture -> (its cells laid so, its cells)
    std::vector<size_t> stack, members;
    for (size_t start = 0; start < cells; ++start) {
        if (texture[start] < 0 || patch[start] >= 0) continue;
        const int t = texture[start], id = int(whole.size());
        int x0 = width, z0 = height, x1 = -1, z1 = -1;
        members.clear();
        stack.assign(1, start);
        patch[start] = id;
        while (!stack.empty()) {
            const size_t c = stack.back();
            stack.pop_back();
            members.push_back(c);
            const int x = int(c % size_t(width)), z = int(c / size_t(width));
            x0 = std::min(x0, x), x1 = std::max(x1, x), z0 = std::min(z0, z), z1 = std::max(z1, z);
            const int around[4][2] = {{x + 1, z}, {x - 1, z}, {x, z + 1}, {x, z - 1}};
            for (const auto& n : around) {
                if (n[0] < 0 || n[1] < 0 || n[0] >= width || n[1] >= height) continue;
                const size_t m = size_t(n[1]) * size_t(width) + size_t(n[0]);
                if (texture[m] != t || patch[m] >= 0) continue;
                patch[m] = id;
                stack.push_back(m);
            }
        }
        const bool filled = size_t(x1 - x0 + 1) * size_t(z1 - z0 + 1) == members.size();
        whole.push_back(filled ? 1 : 0);
        auto& s = share[t];
        if (filled) s.first += members.size();
        s.second += members.size();
    }
    for (size_t c = 0; c < cells; ++c) {
        if (patch[c] < 0) continue;
        const auto& s = share[texture[c]];
        laid[c] = whole[size_t(patch[c])] || s.first * 2 >= s.second ? 1 : 0;
    }
    return laid;
}

bool laidAt(const Ground& g, float x, float z) {
    if (g.laid.size() < size_t(g.width) * size_t(g.height)) return false;
    const float fx = std::floor(x / g.zoom + float(g.width) * 0.5f);
    const float fz = std::floor(z / g.zoom + float(g.height) * 0.5f);
    if (!(fx >= 0.0f && fz >= 0.0f && fx < float(g.width) && fz < float(g.height))) return false;
    return g.laid[size_t(fz) * size_t(g.width) + size_t(fx)] != 0;
}

bool interiorTexture(const std::string& name) {
    // the folders' names before the file's: cp949's second bytes (0x41-0x5A, 0x61-0x7A, 0x81-0xFE) are never '\\'
    // or '/', and a name valid to its end that ends in these four bytes ends in «내부» itself
    static const char kInside[] = "\xB3\xBB\xBA\xCE";
    const size_t file = name.find_last_of("\\/");
    if (file == std::string::npos) return false;
    size_t start = 0;
    while (start < file) {
        const size_t end = name.find_first_of("\\/", start);
        const size_t stop = end == std::string::npos || end > file ? file : end;
        if (stop - start >= 4 && name.compare(stop - 4, 4, kInside, 4) == 0) return true;
        start = stop + 1;
    }
    return false;
}

bool insideAt(const Ground& g, float x, float z) {
    if (g.inside.size() < size_t(g.width) * size_t(g.height)) return false;
    const float fx = std::floor(x / g.zoom + float(g.width) * 0.5f);
    const float fz = std::floor(z / g.zoom + float(g.height) * 0.5f);
    if (!(fx >= 0.0f && fz >= 0.0f && fx < float(g.width) && fz < float(g.height))) return false;
    return g.inside[size_t(fz) * size_t(g.width) + size_t(fx)] != 0;
}

bool bareAt(const Ground& g, float x, float z) {
    if (g.bare.size() < size_t(g.width) * size_t(g.height)) return false;
    const float fx = std::floor(x / g.zoom + float(g.width) * 0.5f);
    const float fz = std::floor(z / g.zoom + float(g.height) * 0.5f);
    if (!(fx >= 0.0f && fz >= 0.0f && fx < float(g.width) && fz < float(g.height))) return false;
    return g.bare[size_t(fz) * size_t(g.width) + size_t(fx)] != 0;
}

bool heightAt(const Ground& g, float x, float z, float& y) {
    if (g.corners.size() < size_t(g.width) * size_t(g.height) * 4) return false;
    const float fx = x / g.zoom + float(g.width) * 0.5f, fz = z / g.zoom + float(g.height) * 0.5f;
    const float cx = std::floor(fx), cz = std::floor(fz);
    if (!(cx >= 0.0f && cz >= 0.0f && cx < float(g.width) && cz < float(g.height))) return false;
    const float* h = &g.corners[(size_t(cz) * size_t(g.width) + size_t(cx)) * 4];
    const float u = fx - cx, v = fz - cz;
    y = (h[0] + (h[1] - h[0]) * u) * (1.0f - v) + (h[2] + (h[3] - h[2]) * u) * v;
    return true;
}

namespace {

bool groundKnown(const Ground& g) {
    return g.width > 0 && g.height > 0 && g.corners.size() >= size_t(g.width) * size_t(g.height) * 4;
}

// each corner's height of the outline `in` cells in from the map's edge (in < half the map's smaller side): the cells
// along it inside, their outer corners - the last row's and column's far ones (3.0.25-beta.10: at in 0 the outline
// rimUnderWater always read)
template <class Each>
void outlineCorners(const Ground& g, int in, Each&& each) {
    const int lastX = g.width - 1 - in, lastY = g.height - 1 - in;
    const auto corner = [&](int x, int y) {  // the outline's corner (x, y), in..width - in by in..height - in
        const int cx = std::min(x, lastX), cy = std::min(y, lastY);
        const int k = (x > cx ? 1 : 0) + (y > cy ? 2 : 0);
        each(g.corners[(size_t(cy) * size_t(g.width) + size_t(cx)) * 4 + size_t(k)]);
    };
    for (int x = in; x <= g.width - in; ++x) corner(x, in), corner(x, g.height - in);
    for (int y = in + 1; y < g.height - in; ++y) corner(in, y), corner(g.width - in, y);
}

float outlineUnderWater(const Ground& g, float level, int in) {
    size_t under = 0, all = 0;
    outlineCorners(g, in, [&](float h) {
        under += h > level ? 1 : 0;
        ++all;
    });
    return all ? float(under) / float(all) : 0.0f;
}

}  // namespace

float rimUnderWater(const Ground& g, float level) {
    return groundKnown(g) ? outlineUnderWater(g, level, 0) : 0.0f;
}

float seaRimUnderWater(const Ground& g, float level) {
    if (!groundKnown(g)) return 0.0f;
    int in = 0;
    for (; in < kMostFrame && 2 * (in + 1) < std::min(g.width, g.height); ++in) {
        float low = 0.0f, high = 0.0f;  // the outline's heights' extremes
        bool first = true;
        outlineCorners(g, in, [&](float h) {
            low = first ? h : std::min(low, h), high = first ? h : std::max(high, h);
            first = false;
        });
        if (!(high - low < 0.01f && high <= level)) break;  // not a frame's: flat ground over the water
    }
    return outlineUnderWater(g, level, in);
}

int seaRidge(const Ground& g, float level) {
    if (!groundKnown(g) || std::min(g.width, g.height) <= 4 * kMostFrame) return 0;
    const auto middle = [&](int x, int y) {  // of a cell: its middle's height
        float h = 0.0f;
        heightAt(g, (float(x) + 0.5f - float(g.width) * 0.5f) * g.zoom,
                 (float(y) + 0.5f - float(g.height) * 0.5f) * g.zoom, h);
        return h;
    };
    int sea = 0, ridges = 0, widths[kMostFrame + 1] = {};
    const auto look = [&](int x, int y, int dx, int dy) {
        const float bed = middle(x + dx * kMostFrame, y + dy * kMostFrame);  // up along -y: more is deeper
        if (!(bed > level + 12.0f)) return;
        ++sea;
        const float edge = middle(x, y);
        if (!(edge < bed - 8.0f) || edge < level - 2.0f) return;
        int wide = 1;
        while (wide < kMostFrame && middle(x + dx * wide, y + dy * wide) < bed - 4.0f) ++wide;
        ++ridges;
        ++widths[wide];
    };
    for (int x = kMostFrame; x < g.width - kMostFrame; ++x) look(x, 0, 0, 1), look(x, g.height - 1, 0, -1);
    for (int y = kMostFrame; y < g.height - kMostFrame; ++y) look(0, y, 1, 0), look(g.width - 1, y, -1, 0);
    if (!ridges || ridges * 2 < sea) return 0;
    int most = 1;
    for (int k = 2; k <= kMostFrame; ++k)
        if (widths[k] > widths[most]) most = k;
    return most;
}

map::Point outOfWall(const Ground& g, const map::Point& place) {
    float top = 0.0f;
    if (!heightAt(g, place.x, place.z, top) || !(top < place.y - kSetIn)) return place;  // up along -y
    const float fx = place.x / g.zoom + float(g.width) * 0.5f, fz = place.z / g.zoom + float(g.height) * 0.5f;
    const float cx = std::floor(fx), cz = std::floor(fz);
    const float u = (fx - cx) * g.zoom, v = (fz - cz) * g.zoom;  // within its cell, in units
    struct Side {
        float dx, dz, distance;
    };
    const Side sides[4] = {{-1, 0, u}, {1, 0, g.zoom - u}, {0, -1, v}, {0, 1, g.zoom - v}};
    const Side* best = nullptr;
    for (const Side& s : sides) {
        float next = 0.0f;  // the neighbour's top, a little into it
        const float nx = place.x + s.dx * (s.distance + 0.5f), nz = place.z + s.dz * (s.distance + 0.5f);
        if (s.distance > kMostSetIn || !heightAt(g, nx, nz, next) || next < place.y - kSetIn) continue;
        if (!best || s.distance < best->distance) best = &s;
    }
    if (!best) return place;
    const float step = best->distance + 0.5f;
    return map::Point{place.x + best->dx * step, place.y, place.z + best->dz * step};
}

bool clear(const Ground& g, const map::Point& from, const map::Point& to, float skipFrom, float skipTo, float slack) {
    const float dx = to.x - from.x, dz = to.z - from.z, d = std::hypot(dx, dz);
    if (g.corners.empty() || !(d > 0.0f)) return true;
    const float step = g.zoom * 0.25f;  // a quarter cell: a wall a cell thick is met three times or four
    for (float s = std::max(step, skipFrom); s < d - skipTo; s += step) {
        const float t = s / d, line = from.y + (to.y - from.y) * t;
        float y = 0.0f;
        if (heightAt(g, from.x + dx * t, from.z + dz * t, y) && y < line - slack) return false;  // up along -y
    }
    return true;
}

}  // namespace uagfx::ground_heights
