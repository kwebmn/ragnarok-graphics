#include "core/real_horizon_bake.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <map>
#include <memory>
#include <unordered_map>

#include "core/gnd.hpp"
#include "core/own_models.hpp"
#include "core/pack_source.hpp"
#include "core/real_horizon_mesh.hpp"
#include "core/rsm.hpp"
#include "core/rsw.hpp"

namespace uagfx::realhz {
namespace {

using Clock = std::chrono::steady_clock;

double msSince(Clock::time_point t0) {
    return std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
}

struct Average {
    bool ok = false;
    std::array<float, 3> rgb{};
};

// What the bake keeps while it runs: the files read on its own thread (one at a time), the textures' averages and the
// models read once a name - filled between the groups, only looked in by the group's builders
struct Kept {
    const ReadFile& read;
    explicit Kept(const ReadFile& r) : read(r) {}
    std::unordered_map<std::string, Average> averages;
    std::unordered_map<std::string, std::unique_ptr<rsm::Model>> models;  // null: not read
    double readMs = 0;

    bool file(const std::string& entry, std::vector<uint8_t>& out) {
        const Clock::time_point t0 = Clock::now();
        const bool ok = read && read(entry, out);
        readMs += msSince(t0);
        return ok;
    }
    bool average(const std::string& name, float rgb[3]) const {
        const auto it = averages.find(name);
        if (it == averages.end() || !it->second.ok) return false;
        std::copy(it->second.rgb.begin(), it->second.rgb.end(), rgb);
        return true;
    }
    const rsm::Model* model(const std::string& file) const {
        const auto it = models.find(file);
        return it == models.end() ? nullptr : it->second.get();
    }
};

// A texture's mean colour, linear (its shown colour squared), the magenta see-through and clear texels left out
Average averageOf(const std::vector<uint8_t>& bytes) {
    Average a;
    std::vector<uint32_t> argb;
    int w = 0, h = 0;
    bool alpha = false;
    if (!pack::decodeBmp(bytes.data(), bytes.size(), argb, w, h) &&
        !pack::decodeTga(bytes.data(), bytes.size(), argb, w, h, alpha))
        return a;
    double sum[3] = {0, 0, 0};
    size_t n = 0;
    for (uint32_t p : argb) {
        if ((p & 0xFFFFFFu) == 0xFF00FFu || (alpha && (p >> 24) < 128)) continue;
        for (int k = 0; k < 3; ++k) {
            const double c = double((p >> (16 - 8 * k)) & 255u) / 255.0;
            sum[k] += c * c;
        }
        ++n;
    }
    if (n == 0) return a;
    a.ok = true;
    for (int k = 0; k < 3; ++k) a.rgb[size_t(k)] = float(sum[k] / double(n));
    return a;
}

// The names not kept yet read here, one at a time; decoded (`decode`) through `run`; then kept
template <typename T, typename Decode>
void fill(Kept& kept, std::unordered_map<std::string, T>& into, const std::vector<std::string>& names,
          const std::string& folder, const ParallelFor& run, Decode decode) {
    std::vector<std::string> wanted;
    for (const std::string& n : names)
        if (!n.empty() && !into.count(n) && std::find(wanted.begin(), wanted.end(), n) == wanted.end())
            wanted.push_back(n);
    std::vector<std::vector<uint8_t>> bytes(wanted.size());
    std::vector<char> got(wanted.size(), 0);
    for (size_t i = 0; i < wanted.size(); ++i) got[i] = kept.file(folder + wanted[i], bytes[i]) ? 1 : 0;
    std::vector<T> made(wanted.size());
    runAll(run, wanted.size(), [&](size_t i) {
        if (got[i]) made[i] = decode(bytes[i]);
        bytes[i] = {};
    });
    for (size_t i = 0; i < wanted.size(); ++i) into.emplace(wanted[i], std::move(made[i]));
}

// This map: its ground's median (the neighbours levelled to it), the eye over it, the land under the gaps
struct Ours {
    FarMesh ground;
    float water = 0.0f, landY = 0.0f, eyeY = 0.0f;
    bool waterKnown = false;
    float albedo[3] = {0.3f, 0.3f, 0.3f};
};

bool oursOf(Kept& kept, const std::string& map, Ours& o) {
    std::vector<uint8_t> bytes;
    std::string error;
    gnd::Ground g;
    if (!kept.file("data\\" + map + ".gnd", bytes) || !gnd::parse(bytes.data(), bytes.size(), g, error))
        return false;
    rsw::World w;
    if (kept.file("data\\" + map + ".rsw", bytes) && rsw::parse(bytes.data(), bytes.size(), w, error))
        o.water = w.waterLevel, o.waterKnown = w.waterKnown;
    o.ground = groundOf(g, nullptr);  // all its cells: the median, the low tenth
    if (o.ground.v.empty()) return false;
    o.eyeY = medianHeight(o.ground) - kEyeOver;
    // the land under: at its water when some of it lies under it, else its low tenth (the mock-up's)
    std::vector<float> ys;
    ys.reserve(o.ground.v.size());
    size_t under = 0;
    for (const FarVertex& v : o.ground.v) {
        ys.push_back(v.pos[1]);
        under += o.waterKnown && v.pos[1] > o.water ? 1 : 0;
    }
    std::nth_element(ys.begin(), ys.begin() + std::ptrdiff_t(ys.size() * 9 / 10), ys.end());
    o.landY = under * 50 > ys.size() ? o.water + 2.0f : ys[ys.size() * 9 / 10] + 4.0f;
    // its colour: its most common top texture's
    std::map<int, size_t> uses;
    for (const gnd::Cell& c : g.cells)
        if (c.top >= 0 && size_t(c.top) < g.surfaces.size()) ++uses[g.surfaces[size_t(c.top)].texture];
    int most = -1;
    size_t best = 0;
    for (const auto& [t, n] : uses)
        if (n > best && t >= 0 && size_t(t) < g.textures.size()) best = n, most = t;
    if (most >= 0) {
        fill(kept, kept.averages, {g.textures[size_t(most)]}, "data\\texture\\", nullptr, averageOf);
        kept.average(g.textures[size_t(most)], o.albedo);
    }
    return true;
}

// A neighbour's files once read and parsed
struct Loaded {
    std::vector<uint8_t> gndBytes, rswBytes;
    gnd::Ground g;
    rsw::World w;
    bool ground = false, world = false;
};

// Its far triangles, placed and levelled (the models and the textures kept already); empty: no ground
FarMesh neighbourOf(const Kept& kept, const Neighbour& n, const Loaded& l, const Ours& ours, float k) {
    FarMesh out;
    if (!l.ground) return out;
    const AverageOf avg = [&kept](const std::string& name, float rgb[3]) { return kept.average(name, rgb); };
    FarMesh ground = groundOf(l.g, avg), models, water;
    if (ground.v.empty()) return out;
    const bool town = landmark(n.map);
    if (l.world) {
        std::vector<rsw::Model> keep;
        std::vector<const rsm::Model*> files;
        size_t small = 0;
        for (const rsw::Model& mo : l.w.models) {
            const rsm::Model* m = kept.model(mo.file);
            if (!m) continue;
            const float height = (m->hi[1] - m->lo[1]) * std::fabs(mo.scale[1]);
            const float width = std::max(m->hi[0] - m->lo[0], m->hi[2] - m->lo[2]) * std::fabs(mo.scale[0]);
            if (!keepModel(height, width, town, small)) continue;
            keep.push_back(mo);
            files.push_back(m);
        }
        std::vector<std::string> textures;
        models = fromMesh(own_models::place(keep, files, l.g.width, l.g.height, l.g.zoom, textures), textures, avg);
        if (l.w.waterKnown) water = waterOf(l.g, l.w.waterLevel);
    }
    const bool sea = l.world && l.w.waterKnown && ours.waterKnown && seaMap(ground, l.w.waterLevel);
    const float lift = liftOf(ground, ours.ground, sea, ours.water, l.w.waterLevel);
    for (FarMesh* m : {&ground, &models, &water}) place(*m, n.dx * kUnitsPerCell, n.dz * kUnitsPerCell, lift);
    if (town) {  // the landmarks raised by distance, over their own ground's median
        const float med = medianHeight(ground);
        raise(ground, med, 0.0f, 0.0f, k);
        raise(models, med, 0.0f, 0.0f, k);
    }
    out = std::move(ground);
    append(out, models);
    append(out, water);
    return out;
}

}  // namespace

bool bake(const worldmap::Sheet& sheet, const BakeAsk& ask, const ReadFile& read, const std::function<bool()>& stop,
          const ParallelFor& run, Strip& out, BakeStats& stats) {
    const Clock::time_point t0 = Clock::now();
    stats = BakeStats{};
    const std::vector<Neighbour> ns = neighbours(sheet, ask.map);
    stats.neighbours = int(ns.size());
    if (ns.empty()) return false;
    Kept kept(read);
    Ours ours;
    if (!oursOf(kept, ask.map, ours)) {
        stats.readMs = kept.readMs, stats.wallMs = msSince(t0);
        return false;
    }
    begin(out, ask.w, ask.h);
    {
        const Clock::time_point d0 = Clock::now();
        draw(out, landRing(ours.landY, ours.albedo, kLandNear, kLandFar), ours.eyeY, ask.haze, run);
        stats.drawMs += msSince(d0);
    }
    for (size_t g0 = 0; g0 < ns.size() && !stats.stopped; g0 += kGroup) {
        if (stop && stop()) {
            stats.stopped = true;
            break;
        }
        const size_t count = std::min(kGroup, ns.size() - g0);
        const Clock::time_point b0 = Clock::now();
        const double readBefore = kept.readMs;
        std::vector<Loaded> loaded(count);
        for (size_t i = 0; i < count; ++i) {
            const std::string& map = ns[g0 + i].map;
            loaded[i].ground = kept.file("data\\" + map + ".gnd", loaded[i].gndBytes);
            loaded[i].world = kept.file("data\\" + map + ".rsw", loaded[i].rswBytes);
        }
        runAll(run, count, [&](size_t i) {
            Loaded& l = loaded[i];
            std::string error;
            l.ground = l.ground && gnd::parse(l.gndBytes.data(), l.gndBytes.size(), l.g, error);
            l.world = l.world && rsw::parse(l.rswBytes.data(), l.rswBytes.size(), l.w, error);
            l.gndBytes = {}, l.rswBytes = {};
        });
        std::vector<std::string> modelFiles, textures;
        for (const Loaded& l : loaded) {
            if (l.ground) textures.insert(textures.end(), l.g.textures.begin(), l.g.textures.end());
            if (l.world)
                for (const rsw::Model& mo : l.w.models) modelFiles.push_back(mo.file);
        }
        fill(kept, kept.models, modelFiles, "data\\model\\", run, [](const std::vector<uint8_t>& b) {
            auto m = std::make_unique<rsm::Model>();
            std::string error;
            if (!rsm::parse(b.data(), b.size(), *m, error)) m.reset();
            return m;
        });
        for (const std::string& f : modelFiles)
            if (const rsm::Model* m = kept.model(f))
                textures.insert(textures.end(), m->textures.begin(), m->textures.end());
        fill(kept, kept.averages, textures, "data\\texture\\", run, averageOf);
        std::vector<FarMesh> built(count);
        runAll(run, count, [&](size_t i) { built[i] = neighbourOf(kept, ns[g0 + i], loaded[i], ours, ask.k); });
        loaded.clear();
        stats.buildMs += std::max(0.0, msSince(b0) - (kept.readMs - readBefore));
        for (size_t i = 0; i < count; ++i) {
            if (stop && stop()) {
                stats.stopped = true;
                break;
            }
            if (built[i].i.empty()) continue;
            const Clock::time_point d0 = Clock::now();
            draw(out, built[i], ours.eyeY, ask.haze, run);
            stats.drawMs += msSince(d0);
            built[i] = FarMesh{};  // freed
            ++stats.read;
        }
    }
    stats.readMs = kept.readMs;
    stats.wallMs = msSince(t0);
    return !stats.stopped && stats.read > 0;
}

}  // namespace uagfx::realhz
