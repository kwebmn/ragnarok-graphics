#include "core/vessels.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace uagfx::vessels {

// the models as the maps place them (the file's places at no turn; the RSW moorings: alberta's galleon 7 under its
// water, amatsu's and cmd_fild07's 14-15; Izlude's ship 7 at 1, cmd_fild07's at 1.64-2.06; Moscovia's 6-12 at
// 0.54-1; the rowboats 0-0.5, the canoes and the catamarans 1-3)
const Kind kShips[kShipKinds] = {
    // 알베르타\범선.rsm: 419 long, its bowsprit along +x
    {"\xBE\xCB\xBA\xA3\xB8\xA3\xC5\xB8\\\xB9\xFC\xBC\xB1.rsm", 0.0f, 12.0f, 1.0f, 14.0f, 419.0f},
    // 외부소품\이지루드-배.rsm: 150 long at 1, its bowsprit to -z, the wheel at +z
    {"\xBF\xDC\xBA\xCE\xBC\xD2\xC7\xB0\\\xC0\xCC\xC1\xF6\xB7\xE7\xB5\xE5-\xB9\xE8.rsm", -90.0f, 7.0f, 1.6f, 16.0f,
     240.0f},
    // 러시아\배.rsm: 171 long, the dragon's head to -z, its oars out
    {"\xB7\xAF\xBD\xC3\xBE\xC6\\\xB9\xE8.rsm", -90.0f, 11.0f, 1.0f, 12.0f, 171.0f},
};
const Kind kBoats[kBoatKinds] = {
    // 아요타야\나룻배.rsm: 72 long, pointed to +x, its stern square
    {"\xBE\xC6\xBF\xE4\xC5\xB8\xBE\xDF\\\xB3\xAA\xB7\xED\xB9\xE8.rsm", 0.0f, 2.0f, 1.0f, 5.0f, 72.0f},
    // 등대섬\카누.rsm: two hulls along z, alike at both ends, a pole across - 144 x 103 at 1 (the islands 0.36-0.78)
    {"\xB5\xEE\xB4\xEB\xBC\xB6\\\xC4\xAB\xB4\xA9.rsm", -90.0f, 1.5f, 0.6f, 6.0f, 86.0f},
    // 해변마을\해변가_돛단배1.rsm: two hulls along x, the mast's stay down to -x
    {"\xC7\xD8\xBA\xAF\xB8\xB6\xC0\xBB\\\xC7\xD8\xBA\xAF\xB0\xA1_\xB5\xC0\xB4\xDC\xB9\xE8"
     "1.rsm",
     180.0f, 2.0f, 1.0f, 7.0f, 82.0f},
};

namespace {

constexpr float kPi = 3.14159265f;

uint64_t mix(uint64_t x) {  // splitmix64's finaliser
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

float unit(uint64_t h, int k) {  // the k-th of four 16-bit parts of a hash, 0-1
    return float((h >> (16 * k)) & 0xFFFFu) / 65536.0f;
}

float smooth(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

float wrapAngle(float a) {  // into -pi..pi
    while (a > kPi) a -= 2.0f * kPi;
    while (a < -kPi) a += 2.0f * kPi;
    return a;
}

int floorDiv(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }

// whether (px, py) lies in the triangle a b c (either winding; its edges in), and the shares of its corners there
bool inTriangle(float px, float py, const float a[2], const float b[2], const float c[2], float share[3]) {
    const auto side = [](const float* p, const float* q, float x, float y) {
        return (q[0] - p[0]) * (y - p[1]) - (q[1] - p[1]) * (x - p[0]);
    };
    const float d1 = side(a, b, px, py), d2 = side(b, c, px, py), d3 = side(c, a, px, py);
    const bool neg = d1 < 0.0f || d2 < 0.0f || d3 < 0.0f, pos = d1 > 0.0f || d2 > 0.0f || d3 > 0.0f;
    const float all = d1 + d2 + d3;
    if ((neg && pos) || all == 0.0f) return false;
    share[0] = d2 / all, share[1] = d3 / all, share[2] = d1 / all;
    return true;
}

}  // namespace

float yawFor(const Kind& k, float wayX, float wayZ) {
    // rsw's turn about y: x' = c x + s z, z' = -s x + c z - a way (x + i z) times e^-ir: the bow's angle less the way's
    return k.bow - std::atan2(wayZ, wayX) * 180.0f / kPi;
}

bool SeaGrid::openAt(float x, float z) const {
    if (open.empty() || zoom <= 0.0f) return false;
    const float cx = x / zoom + float(mapW) / 2.0f, cy = z / zoom + float(mapH) / 2.0f;
    const float fx = std::floor((cx - float(x0)) / float(kSeaStep));
    const float fy = std::floor((cy - float(y0)) / float(kSeaStep));
    if (!(fx >= 0.0f && fy >= 0.0f && fx < float(width) && fy < float(height))) return false;
    return open[size_t(fy) * size_t(width) + size_t(fx)] != 0;
}

float SeaGrid::levelAt(float x, float z) const {
    const float none = std::numeric_limits<float>::quiet_NaN();
    if (level.size() != size_t(width) * size_t(height) || level.empty() || zoom <= 0.0f) return none;
    const float fx = (x / zoom + float(mapW) / 2.0f - float(x0)) / float(kSeaStep) - 0.5f;  // in squares' middles
    const float fy = (z / zoom + float(mapH) / 2.0f - float(y0)) / float(kSeaStep) - 0.5f;
    const float bx = std::floor(fx), by = std::floor(fy);
    float sum = 0.0f, all = 0.0f;
    for (int k = 0; k < 4; ++k) {
        const float sx = bx + float(k & 1), sy = by + float(k >> 1);
        if (!(sx >= 0.0f && sy >= 0.0f && sx < float(width) && sy < float(height))) continue;
        const float at = level[size_t(sy) * size_t(width) + size_t(sx)];
        const float share = (1.0f - std::fabs(fx - sx)) * (1.0f - std::fabs(fy - sy));
        if (std::isfinite(at) && share > 0.0f) sum += at * share, all += share;
    }
    return all > 0.0f ? sum / all : none;
}

bool SeaGrid::clearAt(float x, float z) const {
    const float d = float(kSeaStep) * zoom;
    for (int j = -1; j <= 1; ++j)
        for (int i = -1; i <= 1; ++i)
            if (!openAt(x + float(i) * d, z + float(j) * d)) return false;
    return true;
}

float SeaGrid::roomAt(float x, float z) const {
    if (!openAt(x, z) || room.size() != open.size()) return 0.0f;
    const float cx = x / zoom + float(mapW) / 2.0f, cy = z / zoom + float(mapH) / 2.0f;
    const size_t q = size_t(std::floor((cy - float(y0)) / float(kSeaStep))) * size_t(width) +
                     size_t(std::floor((cx - float(x0)) / float(kSeaStep)));
    const float squares = float(room[q]) / 3.0f - 0.5f;  // to the nearest square's near edge, not its middle
    return std::max(squares, 0.0f) * float(kSeaStep) * zoom;
}

size_t SeaGrid::openCount() const { return size_t(std::count(open.begin(), open.end(), uint8_t(1))); }

SeaGrid seaOf(const terrain::Mesh& land, const std::vector<float>& frame, int mapW, int mapH, float zoom,
              const terrain::Mesh* models) {
    SeaGrid s;
    s.mapW = mapW, s.mapH = mapH, s.zoom = zoom;
    if (frame.size() < 9 || zoom <= 0.0f || mapW <= 0 || mapH <= 0) return s;
    const float half[2] = {float(mapW) / 2.0f, float(mapH) / 2.0f};
    float lo[2] = {std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
    float hi[2] = {std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest()};
    for (size_t i = 0; i + 2 < frame.size(); i += 3) {
        const float c[2] = {frame[i] / zoom + half[0], frame[i + 2] / zoom + half[1]};
        for (int k = 0; k < 2; ++k) lo[k] = std::min(lo[k], c[k]), hi[k] = std::max(hi[k], c[k]);
    }
    s.x0 = floorDiv(int(std::floor(lo[0])), kSeaStep) * kSeaStep;
    s.y0 = floorDiv(int(std::floor(lo[1])), kSeaStep) * kSeaStep;
    s.width = int(std::ceil((hi[0] - float(s.x0)) / float(kSeaStep)));
    s.height = int(std::ceil((hi[1] - float(s.y0)) / float(kSeaStep)));
    if (s.width <= 0 || s.height <= 0 || s.width > 2048 || s.height > 2048) {
        s.width = s.height = 0;
        return s;
    }
    const size_t n = size_t(s.width) * size_t(s.height);
    std::vector<uint8_t> known(n, 0);
    s.level.assign(n, std::numeric_limits<float>::quiet_NaN());
    std::vector<float> highest(n, std::numeric_limits<float>::max());  // the land's highest (up along -y: least)
    const auto squareOf = [&](float cell, int origin, int count) {
        return std::clamp(int(std::floor((cell - float(origin)) / float(kSeaStep))), 0, count - 1);
    };
    // the frame: a square whose middle lies in one of its triangles
    for (size_t t = 0; t + 9 <= frame.size(); t += 9) {
        float c[3][2];
        float tlo[2] = {std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
        float thi[2] = {std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest()};
        for (int k = 0; k < 3; ++k) {
            c[k][0] = frame[t + size_t(k) * 3] / zoom + half[0];
            c[k][1] = frame[t + size_t(k) * 3 + 2] / zoom + half[1];
            for (int a = 0; a < 2; ++a) tlo[a] = std::min(tlo[a], c[k][a]), thi[a] = std::max(thi[a], c[k][a]);
        }
        for (int sy = squareOf(tlo[1], s.y0, s.height); sy <= squareOf(thi[1], s.y0, s.height); ++sy)
            for (int sx = squareOf(tlo[0], s.x0, s.width); sx <= squareOf(thi[0], s.x0, s.width); ++sx) {
                const float mx = float(s.x0 + sx * kSeaStep) + float(kSeaStep) / 2.0f;
                const float my = float(s.y0 + sy * kSeaStep) + float(kSeaStep) / 2.0f;
                float share[3];
                if (inTriangle(mx, my, c[0], c[1], c[2], share))
                    s.level[size_t(sy) * size_t(s.width) + size_t(sx)] =
                        share[0] * frame[t + 1] + share[1] * frame[t + 4] + share[2] * frame[t + 7];
            }
    }
    // the land: every square a triangle's box touches takes its highest corner
    for (const terrain::Batch& b : land.batches)
        for (uint32_t i = b.firstIndex; i + 3 <= b.firstIndex + b.indexCount; i += 3) {
            float tlo[2] = {std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
            float thi[2] = {std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest()};
            float top = std::numeric_limits<float>::max();
            bool ok = true;
            for (int k = 0; k < 3 && ok; ++k) {
                const size_t v = size_t(b.firstVertex) + size_t(land.indices[i + uint32_t(k)]);
                if (v >= land.vertices.size()) {
                    ok = false;
                    break;
                }
                const float* p = land.vertices[v].pos;
                const float c[2] = {p[0] / zoom + half[0], p[2] / zoom + half[1]};
                for (int a = 0; a < 2; ++a) tlo[a] = std::min(tlo[a], c[a]), thi[a] = std::max(thi[a], c[a]);
                top = std::min(top, p[1]);
            }
            if (!ok || thi[0] < float(s.x0) || thi[1] < float(s.y0) ||
                tlo[0] >= float(s.x0 + s.width * kSeaStep) || tlo[1] >= float(s.y0 + s.height * kSeaStep))
                continue;
            for (int sy = squareOf(tlo[1], s.y0, s.height); sy <= squareOf(thi[1], s.y0, s.height); ++sy)
                for (int sx = squareOf(tlo[0], s.x0, s.width); sx <= squareOf(thi[0], s.x0, s.width); ++sx) {
                    const size_t q = size_t(sy) * size_t(s.width) + size_t(sx);
                    known[q] = 1;
                    highest[q] = std::min(highest[q], top);
                }
        }
    // 3.0.24-beta.132: the models standing in it (their boxes, as the land's)
    std::vector<uint8_t> blocked(n, 0);
    if (models)
        for (const terrain::Batch& b : models->batches)
            for (uint32_t i = b.firstIndex; i + 3 <= b.firstIndex + b.indexCount; i += 3) {
                float tlo[2] = {std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
                float thi[2] = {std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest()};
                float lowest = std::numeric_limits<float>::lowest();
                bool ok = true;
                for (int k = 0; k < 3 && ok; ++k) {
                    const size_t v = size_t(b.firstVertex) + size_t(models->indices[i + uint32_t(k)]);
                    if (v >= models->vertices.size()) {
                        ok = false;
                        break;
                    }
                    const float* p = models->vertices[v].pos;
                    const float c[2] = {p[0] / zoom + half[0], p[2] / zoom + half[1]};
                    for (int a = 0; a < 2; ++a) tlo[a] = std::min(tlo[a], c[a]), thi[a] = std::max(thi[a], c[a]);
                    lowest = std::max(lowest, p[1]);  // up along -y: the greatest the lowest
                }
                if (!ok || thi[0] < float(s.x0) || thi[1] < float(s.y0) ||
                    tlo[0] >= float(s.x0 + s.width * kSeaStep) || tlo[1] >= float(s.y0 + s.height * kSeaStep))
                    continue;
                for (int sy = squareOf(tlo[1], s.y0, s.height); sy <= squareOf(thi[1], s.y0, s.height); ++sy)
                    for (int sx = squareOf(tlo[0], s.x0, s.width); sx <= squareOf(thi[0], s.x0, s.width); ++sx) {
                        const size_t q = size_t(sy) * size_t(s.width) + size_t(sx);
                        if (!(lowest < s.level[q] - kMastHeight)) blocked[q] = 1;
                    }
            }
    s.open.assign(n, 0);
    for (int sy = 0; sy < s.height; ++sy)
        for (int sx = 0; sx < s.width; ++sx) {
            const int cx = s.x0 + sx * kSeaStep, cy = s.y0 + sy * kSeaStep;
            const bool onMap = cx < mapW && cx + kSeaStep > 0 && cy < mapH && cy + kSeaStep > 0;
            const size_t q = size_t(sy) * size_t(s.width) + size_t(sx);
            s.open[q] = !onMap && !blocked[q] && known[q] && highest[q] > s.level[q] + kSeaDepth ? 1 : 0;
        }
    // 3.0.24-beta.132: how far each open square lies from one not (past the grid: not)
    constexpr int kFar = 60000;
    std::vector<int> d(n, 0);
    for (size_t q = 0; q < n; ++q) d[q] = s.open[q] ? kFar : 0;
    const auto at = [&](int x, int y) {
        return x < 0 || y < 0 || x >= s.width || y >= s.height ? 0 : d[size_t(y) * size_t(s.width) + size_t(x)];
    };
    for (int y = 0; y < s.height; ++y)
        for (int x = 0; x < s.width; ++x) {
            int& v = d[size_t(y) * size_t(s.width) + size_t(x)];
            if (v) v = std::min({v, at(x - 1, y) + 3, at(x, y - 1) + 3, at(x - 1, y - 1) + 4, at(x + 1, y - 1) + 4});
        }
    for (int y = s.height - 1; y >= 0; --y)
        for (int x = s.width - 1; x >= 0; --x) {
            int& v = d[size_t(y) * size_t(s.width) + size_t(x)];
            if (v) v = std::min({v, at(x + 1, y) + 3, at(x, y + 1) + 3, at(x + 1, y + 1) + 4, at(x - 1, y + 1) + 4});
        }
    s.room.resize(n);
    for (size_t q = 0; q < n; ++q) s.room[q] = uint16_t(std::min(d[q], 65535));
    return s;
}

double Voyage::seconds() const {
    const double len = std::hypot(double(to[0]) - double(from[0]), double(to[1]) - double(from[1]));
    const float speed = kShips[std::clamp(kind, 0, kShipKinds - 1)].speed;
    return speed > 0.0f ? len / double(speed) : 0.0;
}

double Voyage::end() const { return begun + seconds() + hold; }

bool shipAt(const Voyage& v, double seconds, Placed& out) {
    const double length = v.seconds();
    if (seconds < v.begun || seconds > v.end() || (length <= 0.0 && v.hold <= 0.0)) return false;
    const double along = length > 0.0 ? std::min((seconds - v.begun) / length, 1.0) : 1.0;
    for (int k = 0; k < 2; ++k) out.pos[k] = v.from[k] + float(along) * (v.to[k] - v.from[k]);
    out.heading = length > 0.0 ? std::atan2(v.to[1] - v.from[1], v.to[0] - v.from[0]) : 0.0f;
    // out of the haze at its start, into it at its end (none at anchor: it is in sight)
    out.fade = smooth(float(along) / kShipFade) * (v.hold > 0.0 ? 1.0f : smooth(float(1.0 - along) / kShipFade));
    if (length <= 0.0) out.fade = 1.0f;
    return true;
}

bool clear(const Voyage& a, const Voyage& b) {
    const double from = std::max(a.begun, b.begun), to = std::min(a.end(), b.end());
    for (double t = from; t <= to + 1e-9; t += 1.0) {
        Placed pa, pb;
        const double at = std::min(t, to);
        if (!shipAt(a, at, pa) || !shipAt(b, at, pb)) continue;
        if (std::hypot(pa.pos[0] - pb.pos[0], pa.pos[1] - pb.pos[1]) < kGapAcross) return false;
    }
    return true;
}

bool voyageOf(const SeaGrid& sea, uint32_t seed, int slot, int64_t number, float eyeX, float eyeZ, float reach,
              double begun, const std::vector<Voyage>& others, Voyage& out) {
    if (sea.open.empty() || !(reach > 0.0f)) return false;
    const uint64_t base = mix(mix(uint64_t(seed) << 32 ^ uint64_t(uint32_t(slot)) * 0x51ED27u) ^ uint64_t(number));
    for (int variant = 0; variant < kVariants; ++variant) {
        const uint64_t h = mix(base ^ uint64_t(uint32_t(variant + 1)) * 0xD1B54A32D192ED03ull);
        const float a = unit(h, 0) * 2.0f * kPi;
        const float way[2] = {std::cos(a), std::sin(a)}, left[2] = {-way[1], way[0]};
        const float off = (kNearest + unit(h, 1) * (kFarthest - kNearest)) * (unit(h, 3) < 0.5f ? -1.0f : 1.0f);
        const float mid[2] = {eyeX + left[0] * off, eyeZ + left[1] * off};
        if (std::fabs(off) > reach - 2.0f * kSample || sea.roomAt(mid[0], mid[1]) < kOffLand) continue;
        float ends[2] = {0.0f, 0.0f};
        bool ok = true;
        for (int e = 0; e < 2 && ok; ++e) {  // back, then on: to out of sight, every look wide of land
            const float dir = e == 0 ? -1.0f : 1.0f;
            float t = 0.0f;
            for (;;) {
                t += kSample;
                const float x = mid[0] + way[0] * t * dir, z = mid[1] + way[1] * t * dir;
                if (std::hypot(x - eyeX, z - eyeZ) > reach) break;
                if (sea.roomAt(x, z) < kOffLand || t > 40000.0f) {
                    ok = false;
                    break;
                }
            }
            ends[e] = t * dir;
        }
        if (!ok) continue;
        Voyage v;
        const float pick = unit(h, 2);
        v.kind = pick < 0.5f ? 0 : pick < 0.8f ? 1 : 2;  // the galleon the most often
        for (int k = 0; k < 2; ++k) v.from[k] = mid[k] + way[k] * ends[0], v.to[k] = mid[k] + way[k] * ends[1];
        v.begun = begun;
        bool meets = false;
        for (const Voyage& o : others) meets = meets || !clear(v, o);
        if (meets) continue;
        out = v;
        return true;
    }
    return false;
}

bool voyageOn(const SeaGrid& sea, int kind, float x, float z, float heading, float eyeX, float eyeZ, float reach,
              double begun, const std::vector<Voyage>& others, Voyage& out) {
    if (sea.open.empty() || !(reach > 0.0f)) return false;
    for (int turn = 0; turn <= 2 * kTurnsMost; ++turn) {  // straight on, then 15 degrees either way, 30, ...
        const int k = (turn + 1) / 2;
        const float a = heading + (turn % 2 == 1 ? 1.0f : -1.0f) * float(k) * kTurnStep;
        const float way[2] = {std::cos(a), std::sin(a)};
        float t = 0.0f;
        bool ok = true;
        for (;;) {
            t += kSample;
            const float px = x + way[0] * t, pz = z + way[1] * t;
            if (std::hypot(px - eyeX, pz - eyeZ) > reach) break;
            if (sea.roomAt(px, pz) < kOffLand || t > 40000.0f) {
                ok = false;
                break;
            }
        }
        if (!ok) continue;
        Voyage v;
        v.kind = std::clamp(kind, 0, kShipKinds - 1);
        v.from[0] = x, v.from[1] = z, v.to[0] = x + way[0] * t, v.to[1] = z + way[1] * t;
        v.begun = begun;
        bool meets = false;
        for (const Voyage& o : others) meets = meets || !clear(v, o);
        if (meets) continue;
        out = v;
        return true;
    }
    return false;
}

bool Lake::inRoom(float cx, float cy) const {
    if (!(cx >= float(x0) && cy >= float(y0))) return false;
    const int x = int(std::floor(cx)) - x0, y = int(std::floor(cy)) - y0;
    if (x < 0 || y < 0 || x >= width || y >= height) return false;
    return room[size_t(y) * size_t(width) + size_t(x)] != 0;
}

std::vector<Lake> lakesOf(const gnd::Ground& g, float level, float waveHeight, const SeaGrid& sea,
                          const std::vector<uint8_t>& keepOff) {
    std::vector<Lake> lakes;
    const int W = g.width, H = g.height;
    if (W <= 0 || H <= 0 || g.cells.size() < size_t(W) * size_t(H)) return lakes;
    const size_t n = size_t(W) * size_t(H);
    const float highest = level - waveHeight;  // as terrain::waterFlat: a corner under the waves' top
    std::vector<uint8_t> wet(n, 0);
    for (size_t i = 0; i < n; ++i) {
        const gnd::Cell& c = g.cells[i];
        wet[i] = c.top >= 0 && (c.h[0] > highest || c.h[1] > highest || c.h[2] > highest || c.h[3] > highest);
    }
    const bool kept = keepOff.size() == n;
    // each free cell's distance to the nearest one not (dry, kept off; the map's outside too): chamfer 3-4, in thirds
    constexpr int kFar = std::numeric_limits<int>::max() / 4;
    std::vector<int> dist(n, 0);
    for (size_t i = 0; i < n; ++i) dist[i] = wet[i] && !(kept && keepOff[i]) ? kFar : 0;
    const auto at = [&](int x, int y) {
        return x < 0 || y < 0 || x >= W || y >= H ? 0 : dist[size_t(y) * size_t(W) + size_t(x)];
    };
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            int& d = dist[size_t(y) * size_t(W) + size_t(x)];
            if (!d) continue;
            d = std::min({d, at(x - 1, y) + 3, at(x, y - 1) + 3, at(x - 1, y - 1) + 4, at(x + 1, y - 1) + 4});
        }
    for (int y = H - 1; y >= 0; --y)
        for (int x = W - 1; x >= 0; --x) {
            int& d = dist[size_t(y) * size_t(W) + size_t(x)];
            if (!d) continue;
            d = std::min({d, at(x + 1, y) + 3, at(x, y + 1) + 3, at(x + 1, y + 1) + 4, at(x - 1, y + 1) + 4});
        }
    const int least = int(std::ceil(kRoom * 3.0f));
    // a cell by an edge with the open sea just past it (the file's places of a point kSeaStep and a half cells out)
    const float out = 1.5f * float(kSeaStep), halfW = float(W) / 2.0f, halfH = float(H) / 2.0f, zoom = g.zoom;
    const auto seaPast = [&](int x, int y) {
        if (sea.open.empty()) return false;
        const float cx = (float(x) + 0.5f - halfW) * zoom, cy = (float(y) + 0.5f - halfH) * zoom;
        return (x < kSeaBand && sea.openAt((-out - halfW) * zoom, cy)) ||
               (x >= W - kSeaBand && sea.openAt((float(W) + out - halfW) * zoom, cy)) ||
               (y < kSeaBand && sea.openAt(cx, (-out - halfH) * zoom)) ||
               (y >= H - kSeaBand && sea.openAt(cx, (float(H) + out - halfH) * zoom));
    };
    std::vector<int> body(n, -1);
    std::vector<size_t> stack, members;
    int bodies = 0;
    for (size_t s = 0; s < n; ++s) {
        if (!wet[s] || body[s] >= 0) continue;
        members.clear();
        body[s] = bodies;
        stack.assign(1, s);
        int bx0 = W, by0 = H, bx1 = -1, by1 = -1;
        bool edge = false;
        while (!stack.empty()) {
            const size_t i = stack.back();
            stack.pop_back();
            members.push_back(i);
            const int x = int(i % size_t(W)), y = int(i / size_t(W));
            bx0 = std::min(bx0, x), bx1 = std::max(bx1, x), by0 = std::min(by0, y), by1 = std::max(by1, y);
            if (!edge && (x < kSeaBand || y < kSeaBand || x >= W - kSeaBand || y >= H - kSeaBand))
                edge = seaPast(x, y);
            const int nx[4] = {x - 1, x + 1, x, x}, ny[4] = {y, y, y - 1, y + 1};
            for (int k = 0; k < 4; ++k) {
                if (nx[k] < 0 || ny[k] < 0 || nx[k] >= W || ny[k] >= H) continue;
                const size_t j = size_t(ny[k]) * size_t(W) + size_t(nx[k]);
                if (wet[j] && body[j] < 0) body[j] = bodies, stack.push_back(j);
            }
        }
        ++bodies;
        if (edge) continue;  // the sea's, round the map
        Lake l;
        l.x0 = bx0, l.y0 = by0, l.width = bx1 - bx0 + 1, l.height = by1 - by0 + 1, l.mapW = W;
        l.cells = int(members.size());
        l.room.assign(size_t(l.width) * size_t(l.height), 0);
        int deepest = -1;
        std::sort(members.begin(), members.end());  // the roomiest the first in the grid's order
        for (const size_t i : members) {
            if (dist[i] < least) continue;
            const int x = int(i % size_t(W)), y = int(i / size_t(W));
            l.room[size_t(y - l.y0) * size_t(l.width) + size_t(x - l.x0)] = 1;
            l.roomCells.push_back(uint32_t(i));
            if (dist[i] > deepest) deepest = dist[i], l.deepest[0] = float(x) + 0.5f, l.deepest[1] = float(y) + 0.5f;
        }
        if (int(l.roomCells.size()) < kLeastRoom) continue;
        lakes.push_back(std::move(l));
    }
    std::stable_sort(lakes.begin(), lakes.end(), [](const Lake& a, const Lake& b) { return a.cells > b.cells; });
    if (lakes.size() > size_t(kLakesMost)) lakes.resize(size_t(kLakesMost));
    return lakes;
}

namespace {

bool roomCell(const Lake& l, int x, int y) {
    x -= l.x0, y -= l.y0;
    return x >= 0 && y >= 0 && x < l.width && y < l.height && l.room[size_t(y) * size_t(l.width) + size_t(x)] != 0;
}

// every cell the straight way from a to b crosses is room (through a corner exactly: both beside it too)
bool wayInRoom(const Lake& l, const float a[2], const float b[2]) {
    int x = int(std::floor(a[0])), y = int(std::floor(a[1]));
    const int ex = int(std::floor(b[0])), ey = int(std::floor(b[1]));
    if (!roomCell(l, x, y)) return false;
    const float dx = b[0] - a[0], dy = b[1] - a[1];
    const int sx = dx > 0.0f ? 1 : -1, sy = dy > 0.0f ? 1 : -1;
    const float inf = std::numeric_limits<float>::infinity();
    float tx = dx != 0.0f ? (sx > 0 ? float(x + 1) - a[0] : a[0] - float(x)) / std::fabs(dx) : inf;
    float ty = dy != 0.0f ? (sy > 0 ? float(y + 1) - a[1] : a[1] - float(y)) / std::fabs(dy) : inf;
    const float stepX = dx != 0.0f ? 1.0f / std::fabs(dx) : inf, stepY = dy != 0.0f ? 1.0f / std::fabs(dy) : inf;
    for (int guard = 0; (x != ex || y != ey) && guard < 4096; ++guard) {
        if (tx < ty) {
            tx += stepX, x += sx;
        } else if (ty < tx) {
            ty += stepY, y += sy;
        } else {
            if (!roomCell(l, x + sx, y) || !roomCell(l, x, y + sy)) return false;
            tx += stepX, ty += stepY, x += sx, y += sy;
        }
        if (!roomCell(l, x, y)) return false;
    }
    return x == ex && y == ey;
}

}  // namespace

Boat boatOn(const Lake& lake, uint32_t seed) {
    Boat b;
    b.seed = seed;
    if (lake.roomCells.empty() || lake.mapW <= 0) return b;
    const uint64_t h = mix(uint64_t(seed) * 0x9E3779B1u + 17u);
    const uint32_t cell = lake.roomCells[size_t(h % lake.roomCells.size())];
    b.at[0] = float(cell % uint32_t(lake.mapW)) + 0.5f, b.at[1] = float(cell / uint32_t(lake.mapW)) + 0.5f;
    b.from[0] = b.target[0] = b.at[0], b.from[1] = b.target[1] = b.at[1];
    b.heading = unit(h, 2) * 2.0f * kPi - kPi;
    b.rest = unit(h, 3) * kRestLeast;  // a moment before it sets off
    return b;
}

void stepBoat(const Lake& lake, float speedCells, float dt, Boat& b) {
    if (lake.roomCells.empty() || lake.mapW <= 0 || !(dt > 0.0f)) return;
    if (!b.going) {
        if (b.rest > 0.0f) {
            b.rest -= dt;
            return;
        }
        // a new leg: of kTries spots of room by the seed and the leg, the first kLegLeast-kLegMost off seen straight
        constexpr int kTries = 16;
        for (int k = 0; k < kTries && !b.going; ++k) {
            const uint64_t h = mix(mix(uint64_t(b.seed) << 32 ^ uint64_t(b.leg)) ^ uint64_t(uint32_t(k)) * 0x51ED27u);
            const uint32_t cell = lake.roomCells[size_t(h % lake.roomCells.size())];
            const float t[2] = {float(cell % uint32_t(lake.mapW)) + 0.2f + 0.6f * unit(h, 2),
                                float(cell / uint32_t(lake.mapW)) + 0.2f + 0.6f * unit(h, 3)};
            const float d = std::hypot(t[0] - b.at[0], t[1] - b.at[1]);
            if (d < kLegLeast || d > kLegMost || !wayInRoom(lake, b.at, t)) continue;
            b.from[0] = b.at[0], b.from[1] = b.at[1], b.target[0] = t[0], b.target[1] = t[1];
            b.going = true;
        }
        ++b.leg;
        if (!b.going) {
            b.rest = 2.0f;  // none seen this time: look again shortly
            return;
        }
    }
    const float total = std::hypot(b.target[0] - b.from[0], b.target[1] - b.from[1]);
    const float done = std::hypot(b.at[0] - b.from[0], b.at[1] - b.from[1]);
    const float left = std::max(total - done, 0.0f);
    // the bow toward the way, kTurn a second at most; under way only once it is within kSetOff of it
    constexpr float kSetOff = 0.5f;
    const float way = std::atan2(b.target[1] - b.from[1], b.target[0] - b.from[0]);
    const float err = wrapAngle(way - b.heading);
    b.heading = wrapAngle(b.heading + std::clamp(err, -kTurn * dt, kTurn * dt));
    if (std::fabs(err) > kSetOff && done < 1e-4f) return;
    // eased up over its first two cells and down over its last two
    const float ease = std::clamp(std::min(done + 0.3f, left) / 2.0f, 0.15f, 1.0f) * std::max(std::cos(err), 0.3f);
    const float step = std::min(speedCells * ease * dt, left);
    if (total > 1e-5f) {
        const float share = std::min((done + step) / total, 1.0f);
        b.at[0] = b.from[0] + (b.target[0] - b.from[0]) * share;
        b.at[1] = b.from[1] + (b.target[1] - b.from[1]) * share;
    }
    if (left - step <= 1e-3f) {  // there: at rest a while (now and then a long one - fishing)
        b.at[0] = b.target[0], b.at[1] = b.target[1];
        b.going = false;
        const uint64_t h = mix(uint64_t(b.seed) * 0x2545F491u ^ uint64_t(b.leg) * 0x9E3779B97F4A7C15ull);
        b.rest = unit(h, 1) < 0.15f ? kLongRest : kRestLeast + unit(h, 0) * (kRestMost - kRestLeast);
    }
}

Sway swayOf(bool ship, double seconds, uint32_t seed) {
    const uint64_t h = mix(uint64_t(seed) + 0x5EA5u);
    const double p[3] = {double(unit(h, 0)) * 6.283185307, double(unit(h, 1)) * 6.283185307,
                         double(unit(h, 2)) * 6.283185307};
    const auto wave = [seconds](double period, double phase) {
        return float(std::sin(std::fmod(seconds / period, 1.0) * 6.283185307 + phase));
    };
    Sway s;
    if (ship) {
        s.heave = 1.2f * wave(7.3, p[0]);
        s.pitch = 0.7f * wave(9.1, p[1]);
        s.roll = 1.6f * wave(6.4, p[2]) + 0.3f * wave(2.9, p[0]);
    } else {
        s.heave = 0.8f * wave(3.7, p[0]);
        s.pitch = 1.6f * wave(4.3, p[1]);
        s.roll = 2.2f * wave(3.4, p[2]) + 0.3f * wave(2.3, p[1]);
    }
    return s;
}

}  // namespace uagfx::vessels
