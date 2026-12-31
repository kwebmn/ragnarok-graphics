#include "core/town_windows.hpp"

#include <libdeflate.h>

#include <algorithm>
#include <cstring>
#include <utility>

#include "core/ai/texture_cache.hpp"
#include "core/full_colour.hpp"

namespace uagfx::townwin {
namespace {

// deflated: a count, then of each texture (sorted by its hash) hash u64, width, height u16, panes u8 and of each pane
// left, top, right, bottom u16, tone u8, brightest u8 and a bit a texel, row after row
const uint8_t kPacked[] = {
#include "core/town_windows.inc"
};
constexpr size_t kRaw = 299695;

struct Pane {
    int left = 0, top = 0, right = 0, bottom = 0;
    uint8_t tone = 0, brightest = 0;
    size_t bits = 0;  // from here in Table::raw
};
struct Entry {
    uint64_t hash = 0;
    int width = 0, height = 0;
    std::vector<Pane> panes;
};
struct Table {
    std::vector<uint8_t> raw;
    std::vector<Entry> entries;
    std::vector<std::pair<int, int>> sizes;  // each once
};

template <typename T>
T take(const std::vector<uint8_t>& raw, size_t& at) {
    T v{};
    if (at + sizeof v <= raw.size()) std::memcpy(&v, raw.data() + at, sizeof v);
    at += sizeof v;
    return v;
}

Table read() {
    Table t;
    t.raw.resize(kRaw);
    libdeflate_decompressor* d = libdeflate_alloc_decompressor();
    size_t got = 0;
    const bool good = d && libdeflate_deflate_decompress(d, kPacked, sizeof kPacked, t.raw.data(), t.raw.size(),
                                                         &got) == LIBDEFLATE_SUCCESS && got == kRaw;
    if (d) libdeflate_free_decompressor(d);
    if (!good) return Table{};
    size_t at = 0;
    const uint32_t n = take<uint32_t>(t.raw, at);
    for (uint32_t i = 0; i < n && at < t.raw.size(); ++i) {
        Entry e;
        e.hash = take<uint64_t>(t.raw, at);
        e.width = take<uint16_t>(t.raw, at);
        e.height = take<uint16_t>(t.raw, at);
        const int panes = take<uint8_t>(t.raw, at);
        for (int p = 0; p < panes; ++p) {
            Pane w;
            w.left = take<uint16_t>(t.raw, at);
            w.top = take<uint16_t>(t.raw, at);
            w.right = take<uint16_t>(t.raw, at);
            w.bottom = take<uint16_t>(t.raw, at);
            w.tone = take<uint8_t>(t.raw, at);
            w.brightest = take<uint8_t>(t.raw, at);
            w.bits = at;
            if (w.right <= w.left || w.bottom <= w.top || w.right > e.width || w.bottom > e.height) return Table{};
            at += (size_t(w.right - w.left) * size_t(w.bottom - w.top) + 7) / 8;
            e.panes.push_back(w);
        }
        const std::pair<int, int> size(e.width, e.height);
        if (std::find(t.sizes.begin(), t.sizes.end(), size) == t.sizes.end()) t.sizes.push_back(size);
        t.entries.push_back(std::move(e));
    }
    return at == t.raw.size() ? t : Table{};
}

const Table& table() {
    static const Table t = read();
    return t;
}

// one way of a box blur, `r` texels each side, outside the picture nothing
void blur(std::vector<float>& a, int count, int step, int lines, int lineStep, int r) {
    std::vector<float> in(static_cast<size_t>(count));
    for (int l = 0; l < lines; ++l) {
        float* row = a.data() + size_t(l) * size_t(lineStep);
        for (int i = 0; i < count; ++i) in[size_t(i)] = row[size_t(i) * size_t(step)];
        float sum = 0.0f;
        for (int i = 0; i < std::min(r, count); ++i) sum += in[size_t(i)];
        for (int i = 0; i < count; ++i) {
            if (i + r < count) sum += in[size_t(i + r)];
            if (i - r - 1 >= 0) sum -= in[size_t(i - r - 1)];
            row[size_t(i) * size_t(step)] = sum / float(2 * r + 1);
        }
    }
}

uint32_t byteOf(float v) { return uint32_t(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); }

}  // namespace

int count() { return int(table().entries.size()); }

int burning(int index) {
    return index >= 0 && index < count() ? int(table().entries[size_t(index)].panes.size()) : 0;
}

bool sized(int width, int height) {
    const auto& s = table().sizes;
    return std::find(s.begin(), s.end(), std::make_pair(width, height)) != s.end();
}

int find(uint64_t hash, int width, int height) {
    const std::vector<Entry>& e = table().entries;
    const auto it = std::lower_bound(e.begin(), e.end(), hash, [](const Entry& a, uint64_t h) { return a.hash < h; });
    return it != e.end() && it->hash == hash && it->width == width && it->height == height ? int(it - e.begin())
                                                                                           : kUnknown;
}

int ofUpload(const UploadCmd& u, const uint32_t* pixels, int width, int height) {
    if (!pixels || !sized(width, height)) return kUnknown;
    std::vector<uint32_t> game;
    return find(ai::textureKey(full_colour::aiTexels(u, pixels, game), width, height).hash, width, height);
}

bool picture(int index, Picture& out) {
    if (!burning(index)) return false;
    const Table& t = table();
    const Entry& e = t.entries[size_t(index)];
    const int w = e.width, h = e.height;
    std::vector<uint32_t> first(size_t(w) * size_t(h), 0x80000000u);
    // its light on the wall: worked out at a quarter of the size
    const int qw = (w + 3) / 4, qh = (h + 3) / 4;
    std::vector<float> near_(size_t(qw) * size_t(qh), 0.0f);
    for (const Pane& p : e.panes) {
        const int pw = p.right - p.left;
        for (int y = std::max(p.top - 3, 0); y < std::min(p.bottom + 3, h); ++y)  // past its edge too: filtered
            for (int x = std::max(p.left - 3, 0); x < std::min(p.right + 3, w); ++x) {
                uint32_t& c = first[size_t(y) * size_t(w) + size_t(x)];
                c = (c & 0x00FFFF00u) | uint32_t(p.brightest) << 24 | (p.tone ? 0xFFu : 0u);
            }
        for (int y = p.top; y < p.bottom; ++y)
            for (int x = p.left; x < p.right; ++x) {
                const size_t bit = size_t(y - p.top) * size_t(pw) + size_t(x - p.left);
                if (!(t.raw[p.bits + bit / 8] >> (7 - bit % 8) & 1)) continue;
                first[size_t(y) * size_t(w) + size_t(x)] |= 0x00FF0000u;
                near_[size_t(y / 4) * size_t(qw) + size_t(x / 4)] += 1.0f / 16.0f;
            }
    }
    std::vector<float> far_ = near_;
    for (int k = 0; k < 2; ++k) {
        blur(near_, qw, 1, qh, qw, 1);
        blur(near_, qh, qw, qw, 1, 1);
        blur(far_, qw, 1, qh, qw, 3);
        blur(far_, qh, qw, qw, 1, 3);
    }
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const float fx = std::clamp((float(x) - 1.5f) / 4.0f, 0.0f, float(qw - 1));
            const float fy = std::clamp((float(y) - 1.5f) / 4.0f, 0.0f, float(qh - 1));
            const int x0 = int(fx), y0 = int(fy), x1 = std::min(x0 + 1, qw - 1), y1 = std::min(y0 + 1, qh - 1);
            const float ax = fx - float(x0), ay = fy - float(y0);
            const auto at = [&](int cx, int cy) {
                const size_t i = size_t(cy) * size_t(qw) + size_t(cx);
                return near_[i] * 0.45f + far_[i] * 0.55f;
            };
            const float v = (at(x0, y0) * (1 - ax) + at(x1, y0) * ax) * (1 - ay) +
                            (at(x0, y1) * (1 - ax) + at(x1, y1) * ax) * ay;
            first[size_t(y) * size_t(w) + size_t(x)] |= byteOf(v) << 8;
        }
    out.width = w;
    out.height = h;
    out.levels.clear();
    out.levels.push_back(std::move(first));
    for (int lw = w, lh = h; lw > 1 || lh > 1;) {
        const std::vector<uint32_t>& a = out.levels.back();
        const int nw = std::max(lw / 2, 1), nh = std::max(lh / 2, 1);
        std::vector<uint32_t> b(size_t(nw) * size_t(nh));
        for (int y = 0; y < nh; ++y)
            for (int x = 0; x < nw; ++x) {
                const int x1 = std::min(x * 2 + 1, lw - 1), y1 = std::min(y * 2 + 1, lh - 1);
                const uint32_t four[4] = {a[size_t(y * 2 * lw + x * 2)], a[size_t(y * 2 * lw + x1)],
                                          a[size_t(y1 * lw + x * 2)], a[size_t(y1 * lw + x1)]};
                uint32_t c = 0;
                for (int s = 0; s < 32; s += 8) {
                    uint32_t sum = 2;
                    for (const uint32_t v : four) sum += v >> s & 0xFFu;
                    c |= (sum / 4) << s;
                }
                b[size_t(y) * size_t(nw) + size_t(x)] = c;
            }
        out.levels.push_back(std::move(b));
        lw = nw;
        lh = nh;
    }
    return true;
}

float lit(int night, int strength, bool winter, float snow) {
    const float early = winter ? 0.2f * std::clamp(snow / 0.5f, 0.0f, 1.0f) : 0.0f;
    // 3.0.29-beta.42: by the night's share of its own strength - at the usual 60 they burnt at three quarters, the pale
    // blue pane through the light, and the anime pass and the night (litGlass) took that for a wall
    const float full = float(std::clamp(strength, 1, 100));
    const float share = std::clamp(float(night) / full, 0.0f, 1.0f);
    return std::clamp((share - 0.4f + early) / 0.4f, 0.0f, 1.0f) * std::min(full / 30.0f, 1.0f);
}

}  // namespace uagfx::townwin
