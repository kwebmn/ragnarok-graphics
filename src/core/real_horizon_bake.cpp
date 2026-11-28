#include "core/real_horizon_bake.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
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

// What the builders share: the reads one at a time, the textures' averages and the models read once a name
struct Shared {
    explicit Shared(const ReadFile& r) : read(r) {}
    const ReadFile& read;
    std::mutex readLock, avgLock, modelLock;
    std::unordered_map<std::string, Average> averages;
    std::unordered_map<std::string, std::shared_ptr<const rsm::Model>> models;  // null: not read
    double readMs = 0;
};

bool readFile(Shared& sh, const std::string& entry, std::vector<uint8_t>& out) {
    std::lock_guard<std::mutex> l(sh.readLock);
    const Clock::time_point t0 = Clock::now();
    const bool ok = sh.read && sh.read(entry, out);
    sh.readMs += msSince(t0);
    return ok;
}

// A texture's mean colour, linear (its shown colour squared), the magenta see-through and clear texels left out
bool averageOf(Shared& sh, const std::string& name, float rgb[3]) {
    {
        std::lock_guard<std::mutex> l(sh.avgLock);
        const auto it = sh.averages.find(name);
        if (it != sh.averages.end()) {
            if (it->second.ok) std::copy(it->second.rgb.begin(), it->second.rgb.end(), rgb);
            return it->second.ok;
        }
    }
    Average a;
    std::vector<uint8_t> bytes;
    std::vector<uint32_t> argb;
    int w = 0, h = 0;
    bool alpha = false;
    if (readFile(sh, "data\\texture\\" + name, bytes) &&
        (pack::decodeBmp(bytes.data(), bytes.size(), argb, w, h) ||
         pack::decodeTga(bytes.data(), bytes.size(), argb, w, h, alpha))) {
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
        if (n > 0) {
            a.ok = true;
            for (int k = 0; k < 3; ++k) a.rgb[size_t(k)] = float(sum[k] / double(n));
        }
    }
    if (a.ok) std::copy(a.rgb.begin(), a.rgb.end(), rgb);  // else the caller's own stays
    std::lock_guard<std::mutex> l(sh.avgLock);
    sh.averages.emplace(name, a);
    return a.ok;
}

std::shared_ptr<const rsm::Model> modelOf(Shared& sh, const std::string& file) {
    {
        std::lock_guard<std::mutex> l(sh.modelLock);
        const auto it = sh.models.find(file);
        if (it != sh.models.end()) return it->second;
    }
    std::shared_ptr<rsm::Model> m;
    std::vector<uint8_t> bytes;
    std::string error;
    if (readFile(sh, "data\\model\\" + file, bytes)) {
        m = std::make_shared<rsm::Model>();
        if (!rsm::parse(bytes.data(), bytes.size(), *m, error)) m.reset();
    }
    std::lock_guard<std::mutex> l(sh.modelLock);
    return sh.models.emplace(file, m).first->second;
}

// This map: its ground's median (the neighbours levelled to it), the eye over it, the land under the gaps
struct Ours {
    FarMesh ground;
    float water = 0.0f, landY = 0.0f, eyeY = 0.0f;
    bool waterKnown = false;
    float albedo[3] = {0.3f, 0.3f, 0.3f};
};

bool oursOf(Shared& sh, const std::string& map, Ours& o) {
    std::vector<uint8_t> bytes;
    std::string error;
    gnd::Ground g;
    if (!readFile(sh, "data\\" + map + ".gnd", bytes) || !gnd::parse(bytes.data(), bytes.size(), g, error))
        return false;
    rsw::World w;
    if (readFile(sh, "data\\" + map + ".rsw", bytes) && rsw::parse(bytes.data(), bytes.size(), w, error))
        o.water = w.waterLevel, o.waterKnown = w.waterKnown;
    const AverageOf avg = [&sh](const std::string& name, float rgb[3]) { return averageOf(sh, name, rgb); };
    o.ground = groundOf(g, avg);
    if (o.ground.v.empty()) return false;
    const float base = medianHeight(o.ground);
    o.eyeY = base - kEyeOver;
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
    if (most >= 0) averageOf(sh, g.textures[size_t(most)], o.albedo);
    return true;
}

// A neighbour's far triangles, placed and levelled; empty: its ground not read
FarMesh neighbourOf(Shared& sh, const Neighbour& n, const Ours& ours, float k) {
    FarMesh out;
    std::vector<uint8_t> bytes;
    std::string error;
    gnd::Ground g;
    if (!readFile(sh, "data\\" + n.map + ".gnd", bytes) || !gnd::parse(bytes.data(), bytes.size(), g, error))
        return out;
    rsw::World w;
    const bool hasWorld =
        readFile(sh, "data\\" + n.map + ".rsw", bytes) && rsw::parse(bytes.data(), bytes.size(), w, error);
    bytes = {};
    const AverageOf avg = [&sh](const std::string& name, float rgb[3]) { return averageOf(sh, name, rgb); };
    FarMesh ground = groundOf(g, avg), models, water;
    if (ground.v.empty()) return out;
    const bool town = landmark(n.map);
    if (hasWorld) {
        std::vector<rsw::Model> keep;
        std::vector<const rsm::Model*> files;
        std::vector<std::shared_ptr<const rsm::Model>> hold;
        size_t small = 0;
        for (const rsw::Model& mo : w.models) {
            std::shared_ptr<const rsm::Model> m = modelOf(sh, mo.file);
            if (!m) continue;
            const float height = (m->hi[1] - m->lo[1]) * std::fabs(mo.scale[1]);
            const float width = std::max(m->hi[0] - m->lo[0], m->hi[2] - m->lo[2]) * std::fabs(mo.scale[0]);
            if (!keepModel(height, width, town, small)) continue;
            keep.push_back(mo);
            files.push_back(m.get());
            hold.push_back(std::move(m));
        }
        std::vector<std::string> textures;
        models = fromMesh(own_models::place(keep, files, g.width, g.height, g.zoom, textures), textures, avg);
        if (w.waterKnown) water = waterOf(g, w.waterLevel);
    }
    const bool sea = hasWorld && w.waterKnown && ours.waterKnown && seaMap(ground, w.waterLevel);
    const float lift = liftOf(ground, ours.ground, sea, ours.water, w.waterLevel);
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
          Strip& out, BakeStats& stats) {
    const Clock::time_point t0 = Clock::now();
    stats = BakeStats{};
    const std::vector<Neighbour> ns = neighbours(sheet, ask.map);
    stats.neighbours = int(ns.size());
    if (ns.empty()) return false;
    Shared sh(read);
    Ours ours;
    if (!oursOf(sh, ask.map, ours)) {
        stats.readMs = sh.readMs, stats.wallMs = msSince(t0);
        return false;
    }
    begin(out, ask.w, ask.h);
    const int threads = std::clamp(ask.threads, 1, 16);
    double drawMs = 0;
    {
        const Clock::time_point d0 = Clock::now();
        draw(out, landRing(ours.landY, ours.albedo, kLandNear, kLandFar), ours.eyeY, ask.haze, threads);
        drawMs += msSince(d0);
    }
    // the builders run ahead of the drawing by `threads` neighbours at most (each map's triangles held till drawn)
    const size_t count = ns.size(), ahead = size_t(threads);
    std::vector<FarMesh> built(count);
    std::vector<char> ready(count, 0);
    std::mutex lock;
    std::condition_variable changed;
    size_t next = 0, drawn = 0;
    bool stopping = false;
    double buildMs = 0;
    const auto work = [&] {
        for (;;) {
            size_t i = 0;
            {
                std::unique_lock<std::mutex> l(lock);
                changed.wait(l, [&] { return stopping || next >= count || next < drawn + ahead; });
                if (stopping || next >= count) return;
                i = next++;
            }
            FarMesh m;
            const Clock::time_point b0 = Clock::now();
            if (!(stop && stop())) m = neighbourOf(sh, ns[i], ours, ask.k);
            const double took = msSince(b0);
            {
                std::lock_guard<std::mutex> l(lock);
                built[i] = std::move(m);
                ready[i] = 1;
                buildMs += took;
            }
            changed.notify_all();
        }
    };
    std::vector<std::thread> pool;
    for (int t = 0; t < std::min<int>(threads, int(count)); ++t) pool.emplace_back(work);
    for (size_t i = 0; i < count; ++i) {
        {
            std::unique_lock<std::mutex> l(lock);
            changed.wait(l, [&] { return ready[i] != 0; });
        }
        if (stop && stop()) {
            stats.stopped = true;
            break;
        }
        if (!built[i].i.empty()) {
            const Clock::time_point d0 = Clock::now();
            draw(out, built[i], ours.eyeY, ask.haze, threads);
            drawMs += msSince(d0);
            ++stats.read;
        }
        {
            std::lock_guard<std::mutex> l(lock);
            built[i] = FarMesh{};  // freed
            ++drawn;
        }
        changed.notify_all();
    }
    {
        std::lock_guard<std::mutex> l(lock);
        stopping = true;
    }
    changed.notify_all();
    for (std::thread& t : pool) t.join();
    std::lock_guard<std::mutex> l(sh.readLock);
    stats.readMs = sh.readMs;
    stats.buildMs = std::max(0.0, buildMs - sh.readMs);
    stats.drawMs = drawMs;
    stats.wallMs = msSince(t0);
    return !stats.stopped && stats.read > 0;
}

}  // namespace uagfx::realhz
