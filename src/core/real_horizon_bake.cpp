#include "core/real_horizon_bake.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <unordered_map>

#include "core/gnd.hpp"
#include "core/ground_colours.hpp"
#include "core/horizon.hpp"
#include "core/horizon_terrain.hpp"
#include "core/jpeg_image.hpp"
#include "core/near_ring.hpp"
#include "core/outskirts.hpp"
#include "core/own_models.hpp"
#include "core/pack_source.hpp"
#include "core/real_horizon_edges.hpp"
#include "core/real_horizon_mesh.hpp"
#include "core/real_horizon_texture.hpp"
#include "core/rsm.hpp"
#include "core/rsw.hpp"
#include "core/terrain.hpp"
#include "core/world_ocean.hpp"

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

// What the bake keeps while it runs: the files read on its own thread (one at a time), the textures (small, with their
// levels: core/real_horizon_texture) and the models read once a name - filled between the groups, only looked in by
// the group's builders
struct Kept {
    const ReadFile& read;
    explicit Kept(const ReadFile& r) : read(r) {}
    std::unordered_map<std::string, int> textureIndex;  // -1: not read
    std::vector<FarTexture> textures;
    std::unordered_map<std::string, std::unique_ptr<rsm::Model>> models;  // null: not read
    double readMs = 0;

    bool file(const std::string& entry, std::vector<uint8_t>& out) {
        const Clock::time_point t0 = Clock::now();
        const bool ok = read && read(entry, out);
        readMs += msSince(t0);
        return ok;
    }
    bool texture(const std::string& name, int& index, float rgb[3]) const {
        const auto it = textureIndex.find(name);
        if (it == textureIndex.end() || it->second < 0) return false;
        index = it->second;
        std::copy(textures[size_t(index)].mean, textures[size_t(index)].mean + 3, rgb);
        return true;
    }
    const rsm::Model* model(const std::string& file) const {
        const auto it = models.find(file);
        return it == models.end() ? nullptr : it->second.get();
    }
};

// A picture decoded and kept small (the magenta key, a TGA's alpha). 3.0.27-beta.52: a .jpg too - the game's water is
// one, and the far sea stood in the default colour on every map
bool textureOf(const std::vector<uint8_t>& bytes, FarTexture& out) {
    std::vector<uint32_t> argb;
    int w = 0, h = 0;
    bool alpha = false;
    if (pack::decodeBmp(bytes.data(), bytes.size(), argb, w, h)) return farTextureOf(argb, w, h, false, out);
    if (bytes.size() > 2 && bytes[0] == 0xFF && bytes[1] == 0xD8)
        return jpeg::decode(bytes.data(), bytes.size(), argb, w, h) && farTextureOf(argb, w, h, false, out);
    return pack::decodeTga(bytes.data(), bytes.size(), argb, w, h, alpha) && farTextureOf(argb, w, h, alpha, out);
}

// The models not kept yet read here, one at a time; parsed through `run`; then kept
void fillModels(Kept& kept, const std::vector<std::string>& names, const ParallelFor& run) {
    std::vector<std::string> wanted;
    for (const std::string& n : names)
        if (!n.empty() && !kept.models.count(n) && std::find(wanted.begin(), wanted.end(), n) == wanted.end())
            wanted.push_back(n);
    std::vector<std::vector<uint8_t>> bytes(wanted.size());
    std::vector<char> got(wanted.size(), 0);
    for (size_t i = 0; i < wanted.size(); ++i) got[i] = kept.file("data\\model\\" + wanted[i], bytes[i]) ? 1 : 0;
    std::vector<std::unique_ptr<rsm::Model>> made(wanted.size());
    runAll(run, wanted.size(), [&](size_t i) {
        if (got[i]) {
            auto m = std::make_unique<rsm::Model>();
            std::string error;
            if (rsm::parse(bytes[i].data(), bytes[i].size(), *m, error)) made[i] = std::move(m);
        }
        bytes[i] = {};
    });
    for (size_t i = 0; i < wanted.size(); ++i) kept.models.emplace(wanted[i], std::move(made[i]));
}

// The textures not kept yet: read here, decoded and made small through `run`, then put in the table
void fillTextures(Kept& kept, const std::vector<std::string>& names, const ParallelFor& run) {
    std::vector<std::string> wanted;
    for (const std::string& n : names)
        if (!n.empty() && !kept.textureIndex.count(n) && std::find(wanted.begin(), wanted.end(), n) == wanted.end())
            wanted.push_back(n);
    std::vector<std::vector<uint8_t>> bytes(wanted.size());
    std::vector<char> got(wanted.size(), 0);
    for (size_t i = 0; i < wanted.size(); ++i) got[i] = kept.file("data\\texture\\" + wanted[i], bytes[i]) ? 1 : 0;
    std::vector<FarTexture> made(wanted.size());
    runAll(run, wanted.size(), [&](size_t i) {
        got[i] = got[i] && textureOf(bytes[i], made[i]) ? 1 : 0;
        bytes[i] = {};
    });
    for (size_t i = 0; i < wanted.size(); ++i) {
        if (!got[i]) {
            kept.textureIndex.emplace(wanted[i], -1);
            continue;
        }
        kept.textureIndex.emplace(wanted[i], int(kept.textures.size()));
        kept.textures.push_back(std::move(made[i]));
    }
}

// 3.0.27-beta.51: the water of a kind (rsw::World::waterType) - its first picture as the game reads it (FUN_004e3b80),
// or the kind modulo 6's where there is none; the names to fill first (fillTextures), then its far colour (waterBody)
std::string waterPicture(int kind) {
    char file[40];
    std::snprintf(file, sizeof file, "\xBF\xF6\xC5\xCD\\water%d00.jpg", kind);
    return file;
}

void addWaterPictures(int kind, std::vector<std::string>& names) {
    names.push_back(waterPicture(kind));
    if (kind != kind % 6) names.push_back(waterPicture(kind % 6));
}

bool waterColour(const Kept& kept, int kind, float out[3]) {
    for (const int k : {kind, kind % 6}) {
        int index = -1;
        float mean[3];
        if (!kept.texture(waterPicture(k), index, mean)) continue;
        waterBody(mean, out);
        return true;
    }
    return false;
}

// This map: the level one stands at on it (the neighbours levelled to it), the eye over that, the sea's level and the
// land's under the gaps
struct Ours {
    float level = 0.0f, eyeY = 0.0f, seaY = 0.0f, landY = 0.0f;
    float halfX = 0.0f, halfZ = 0.0f;  // its own place (world units from its middle): the game draws it
    bool sea = false;  // 3.0.24-beta.70: a sea's map (nearring::seaMap)
    bool shores = false;  // 3.0.27-beta.48: wetShores
    int water = -1;       // 3.0.27-beta.51: its water's kind; -1: none of its ground under it
    int kind = -1;        // 3.0.27-beta.58: the kind in its file, seen on it or not; -1: no water in it
    float lit[3] = {1.0f, 1.0f, 1.0f};  // 3.0.27-beta.51: its light on level ground as the game has it, linear
    float albedo[3] = {0.3f, 0.3f, 0.3f};
};

outskirts::Options shoreOptions(const rsw::World& w) {
    outskirts::Options o;
    o.water = w.waterKnown, o.waterLevel = w.waterLevel;
    return o;
}

// 3.0.27-beta.48: whether the sea comes up to a map's edge as the land past it in 3D takes it (core/outskirts) - its
// makers' dry filler round it no ground: an island in their frame (tur_dun01, two cells of it 43 over the sea)
bool wetShores(const gnd::Ground& g, const rsw::World& w) {
    const outskirts::Options o = shoreOptions(w);
    gnd::Ground bare = g;
    for (int j = 0; j < g.height; ++j)
        for (int i = 0; i < g.width; ++i)
            if (outskirts::fillerCell(g, o, i, j)) bare.cells[size_t(j) * size_t(g.width) + size_t(i)].top = -1;
    return nearring::seaMap(bare, o);
}

// The colour a map's land goes on in past it (linear; `out` as it is where none is known)
void landColour(Kept& kept, const gnd::Ground& g, bool wet, float waterLevel, float out[3]) {
    // the most common ground at its edge (3.0.24-beta.59: a town's grass outside its walls, not its
    // cobbles) that is not the void, in its cells' mean tint; else its most common ground's. 3.0.27-beta.48: the
    // makers' dark paint left out of the tint (outskirts::kDarkMost: Moscovia's edge, Odin's temples' - a black land
    // along the horizon): the edge's other cells, a tenth of them or more, else the whole map's. 3.0.27-beta.51
    // (Nameless Island: an olive line on its horizon, its sea's bed's): of its ground over its water, where it has any;
    // (ra_fild02: a pale grey band over its orange sand): the picture under that paint none of the land's either
    constexpr int kEdge = 12;
    const auto dry = [&](const gnd::Cell& c) {
        return !wet || (c.h[0] + c.h[1] + c.h[2] + c.h[3]) * 0.25f <= waterLevel;  // up is -y
    };
    const bool someDry =
        std::any_of(g.cells.begin(), g.cells.end(), [&dry](const gnd::Cell& c) { return c.top >= 0 && dry(c); });
    std::map<int, size_t> atEdge, all, painted;
    size_t edgeCells = 0, edgeLight = 0;
    struct Tint {
        double sum[3] = {0.0, 0.0, 0.0};  // 3.0.27-beta.51: each colour's (one of all three before)
        size_t n = 0;
    };
    std::map<int, Tint> edgeTint, allTint;
    for (int j = 0; j < g.height; ++j)
        for (int i = 0; i < g.width; ++i) {
            const gnd::Cell& c = g.cells[size_t(j) * size_t(g.width) + size_t(i)];
            if (c.top < 0 || size_t(c.top) >= g.surfaces.size() || (someDry && !dry(c))) continue;
            const gnd::Surface& s = g.surfaces[size_t(c.top)];
            if (s.texture < 0 || size_t(s.texture) >= g.textures.size()) continue;
            const bool edge = i < kEdge || j < kEdge || i >= g.width - kEdge || j >= g.height - kEdge;
            edgeCells += edge ? 1 : 0;
            const uint32_t r = (s.color >> 16) & 255, gr = (s.color >> 8) & 255, b = s.color & 255;
            if (std::max({r, gr, b}) <= outskirts::kDarkMost) {
                ++painted[s.texture];
                continue;
            }
            ++all[s.texture];
            if (edge) ++atEdge[s.texture], ++edgeLight;
            for (Tint* t : {&allTint[s.texture], edge ? &edgeTint[s.texture] : nullptr})
                if (t) t->sum[0] += r * r, t->sum[1] += gr * gr, t->sum[2] += b * b, ++t->n;
        }
    if (edgeLight * 10 < edgeCells) atEdge.clear();
    if (all.empty()) all = painted;  // all of it under the paint: its pictures as they are
    for (const std::map<int, size_t>* counts : {&atEdge, &all}) {
        std::vector<std::pair<size_t, int>> order;
        for (const auto& [texture, n] : *counts) order.emplace_back(n, texture);
        std::sort(order.rbegin(), order.rend());
        if (order.size() > 4) order.resize(4);
        std::vector<std::string> names;
        for (const auto& o : order) names.push_back(g.textures[size_t(o.second)]);
        fillTextures(kept, names, nullptr);
        for (const auto& [cells, texture] : order) {
            int index = -1;
            float rgb[3] = {};
            if (!kept.texture(g.textures[size_t(texture)], index, rgb) || rgb[0] + rgb[1] + rgb[2] < 0.0036f) continue;
            const Tint& tint = counts == &atEdge ? edgeTint[texture] : allTint[texture];
            for (int k = 0; k < 3; ++k)
                out[k] = rgb[k] * (tint.n > 0 ? float(tint.sum[k] / (255.0 * 255.0 * double(tint.n))) : 1.0f);
            return;
        }
    }
}

bool oursOf(Kept& kept, const std::string& map, Ours& o) {
    std::vector<uint8_t> bytes;
    std::string error;
    gnd::Ground g;
    if (!kept.file("data\\" + map + ".gnd", bytes) || !gnd::parse(bytes.data(), bytes.size(), g, error))
        return false;
    rsw::World w;
    const bool wet = kept.file("data\\" + map + ".rsw", bytes) &&
                     rsw::parse(bytes.data(), bytes.size(), w, error) && w.waterKnown;
    if (w.lightKnown) {
        const float level[3] = {0.0f, 1.0f, 0.0f};  // into the ground
        terrain::lightOf(terrain::sunOf(w.lightLongitude, w.lightLatitude, w.lightDiffuse, w.lightAmbient), level,
                         o.lit);
        for (float& c : o.lit) c *= c;
    }
    // 3.0.24-beta.70; 3.0.27-beta.53 (F109): not by its makers' black frame alone
    o.sea = wet && nearring::seaMap(g, shoreOptions(w));
    o.shores = wet && wetShores(g, w);
    const FarMesh ground = groundOf(g, nullptr);  // all its cells: the level, the low tenth
    if (ground.v.empty()) return false;
    o.halfX = float(g.width) * g.zoom * 0.5f, o.halfZ = float(g.height) * g.zoom * 0.5f;
    // 3.0.27-beta.47: over the water - on a sea's map the median is its bed, and the eye 30 over that stood under the
    // sea (alb2trea, izlude ...): drawn as a band up over the horizon
    o.level = wet ? standingLevel(ground, w.waterLevel) : medianHeight(ground);
    o.eyeY = o.level - kEyeOver;
    // the sea: at its water when some of it lies under it, else by its low tenth (the mock-up's) - a map with none has
    // its level hidden anywhere under its ground (346 under mjolnir_04's); the land under the gaps a little under it
    std::vector<float> ys;
    ys.reserve(ground.v.size());
    size_t under = 0;
    for (const FarVertex& v : ground.v) {
        ys.push_back(v.pos[1]);
        under += wet && v.pos[1] > w.waterLevel ? 1 : 0;
    }
    std::nth_element(ys.begin(), ys.begin() + std::ptrdiff_t(ys.size() * 9 / 10), ys.end());
    o.seaY = under * 50 > ys.size() ? w.waterLevel : ys[ys.size() * 9 / 10] + kSeaOver;
    if (under * 50 > ys.size()) o.water = w.waterType;
    if (wet) o.kind = w.waterType;
    o.landY = o.seaY + kSeaOver;
    landColour(kept, g, wet, w.waterLevel, o.albedo);
    return true;
}

// A neighbour's files once read and parsed
struct Loaded {
    std::vector<uint8_t> gndBytes, rswBytes;
    gnd::Ground g;
    rsw::World w;
    bool ground = false, world = false;
    bool sea = false;  // 3.0.24-beta.70: a sea's map (nearring::seaMap) - the gaps beside it sea
    bool shores = false;  // 3.0.27-beta.48: wetShores
};

// `count` neighbours' files from `from` on: read here, one at a time, parsed through `run`; those in `left` left out
std::vector<Loaded> load(Kept& kept, const std::vector<Neighbour>& ns, size_t from, size_t count,
                         const ParallelFor& run, const std::set<std::string>& left = {}) {
    std::vector<Loaded> loaded(count);
    for (size_t i = 0; i < count; ++i) {
        const std::string& map = ns[from + i].map;
        if (left.count(map)) continue;
        loaded[i].ground = kept.file("data\\" + map + ".gnd", loaded[i].gndBytes);
        loaded[i].world = kept.file("data\\" + map + ".rsw", loaded[i].rswBytes);
    }
    runAll(run, count, [&](size_t i) {
        Loaded& l = loaded[i];
        std::string error;
        l.ground = l.ground && gnd::parse(l.gndBytes.data(), l.gndBytes.size(), l.g, error);
        outskirts::nameFiller(l.g);          // 3.0.27-beta.63
        groundcolours::mendWhiteEdge(l.g);  // 3.0.27-beta.66
        l.world = l.world && rsw::parse(l.rswBytes.data(), l.rswBytes.size(), l.w, error);
        l.sea = l.ground && l.world && nearring::seaMap(l.g, shoreOptions(l.w));  // .24-b70
        l.shores = l.ground && l.world && l.w.waterKnown && wetShores(l.g, l.w);
        l.gndBytes = {}, l.rswBytes = {};
    });
    return loaded;
}

// 3.0.27-beta.47: the levels the strip draws the neighbours at and how far down their edges come (core/
// real_horizon_edges), one each as the neighbours; none of a map not read, or drawn in 3D by the near ring
struct Levels {
    std::vector<float> lifts;
    std::vector<FarField> fields;
    std::vector<Edges> edges;
};

// False: stopped
bool levelsOf(Kept& kept, const std::vector<Neighbour>& ns, const std::set<std::string>& inRing, const Ours& ours,
              const std::function<bool()>& stop, const ParallelFor& run, Levels& out) {
    out.lifts.assign(ns.size(), 0.0f);
    out.fields.assign(ns.size(), FarField{});
    out.edges.assign(ns.size(), Edges{});
    const TextureOf tex = [&kept](const std::string& name, int& index, float rgb[3]) {
        return kept.texture(name, index, rgb);
    };
    for (size_t g0 = 0; g0 < ns.size(); g0 += kGroup) {
        if (stop && stop()) return false;
        const std::vector<Loaded> loaded = load(kept, ns, g0, std::min(kGroup, ns.size() - g0), run, inRing);
        std::vector<std::string> textures;
        for (const Loaded& l : loaded)
            if (l.ground) textures.insert(textures.end(), l.g.textures.begin(), l.g.textures.end());
        fillTextures(kept, textures, run);
        runAll(run, loaded.size(), [&](size_t i) {
            const Loaded& l = loaded[i];
            const FarMesh ground = l.ground ? groundOf(l.g, tex) : FarMesh{};
            if (ground.v.empty()) return;
            const bool wet = l.world && l.w.waterKnown;
            const float lift =
                liftOf(ground, ours.level, wet && seaMap(ground, l.w.waterLevel), ours.seaY, l.w.waterLevel);
            const Neighbour& n = ns[g0 + i];
            out.lifts[g0 + i] = lift;
            out.fields[g0 + i] = fieldOf(ground, l.g.width, l.g.height, l.g.zoom, n.dx * kUnitsPerCell,
                                         n.dz * kUnitsPerCell, lift, wet ? l.w.waterLevel : kNoWater);
        });
    }
    runAll(run, ns.size(), [&](size_t i) { out.edges[i] = edgesOf(out.fields, i, ours.landY); });
    return true;
}

// Its far triangles, placed and levelled (the models and the textures kept already); empty: no ground. Its models at
// this map's edge (within kNearMargin of it - a field's copy of the town's wall it borders) left out: drawn from this
// map's middle they stood behind the town's own, seen past them from where the player walks (R-GD27VW). `at`: its place
// among the levels; its edges come down by them, the water as the file has it
FarMesh neighbourOf(const Kept& kept, const Neighbour& n, Loaded& l, const Ours& ours, float k, float nearCut,
                    const Levels& levels, size_t at) {
    FarMesh out;
    if (!l.ground || levels.fields[at].high.empty()) return out;
    const TextureOf tex = [&kept](const std::string& name, int& index, float rgb[3]) {
        return kept.texture(name, index, rgb);
    };
    FarMesh models, water;
    if (l.world && l.w.waterKnown) {
        float own[3];  // 3.0.27-beta.51: its own water's
        water = waterOf(l.g, l.w.waterLevel, openSea(l.g, l.w.waterLevel), &levels.edges[at].drops,
                        waterColour(kept, l.w.waterType, own) ? own : nullptr);
    }
    lower(l.g, levels.edges[at].drops);
    lower(l.w.models, levels.fields[at], levels.edges[at].drops);
    FarMesh ground = groundOf(l.g, tex);
    reachOut(ground, levels.fields[at], levels.edges[at]);
    const bool town = landmark(n.map);
    const float dx = n.dx * kUnitsPerCell, dz = n.dz * kUnitsPerCell;
    if (l.world) {
        std::vector<Stood> stood;
        std::vector<size_t> which;
        std::vector<const rsm::Model*> with;
        for (size_t i = 0; i < l.w.models.size(); ++i) {
            const rsw::Model& mo = l.w.models[i];
            const rsm::Model* m = kept.model(mo.file);
            if (!m) continue;
            const float margin = std::max(kNearMargin, nearCut);  // 3.0.24-beta.61: the near ring's in 3D
            if (std::fabs(dx + mo.pos[0]) < ours.halfX + margin && std::fabs(dz + mo.pos[2]) < ours.halfZ + margin)
                continue;
            const float height = (m->hi[1] - m->lo[1]) * std::fabs(mo.scale[1]);
            const float width = std::max(m->hi[0] - m->lo[0], m->hi[2] - m->lo[2]) * std::fabs(mo.scale[0]);
            const float over = groundAt(l.g, mo.pos[0], mo.pos[2]) - mo.pos[1];  // up is -y
            stood.push_back({mo.pos[0], mo.pos[1], mo.pos[2], height, width, over});
            which.push_back(i), with.push_back(m);
        }
        const std::vector<uint8_t> keeps = keptModels(stood, keepsAll(n.map));
        std::vector<rsw::Model> keep;
        std::vector<const rsm::Model*> files;
        for (size_t k = 0; k < keeps.size(); ++k)
            if (keeps[k]) keep.push_back(l.w.models[which[k]]), files.push_back(with[k]);
        models = modelsOf(keep, files, tex);
        if (town) footModels(models, l.g, l.w.waterKnown ? l.w.waterLevel : kNoWater);  // for the raise
    }
    for (FarMesh* m : {&ground, &models, &water}) place(*m, dx, dz, levels.lifts[at]);
    if (town) raiseModels(models, k);  // the landmarks' buildings taller by distance (3.0.24-beta.60: not the ground)
    for (FarMesh* m : {&ground, &water})  // over this map's own place (3.0.24-beta.61: and the near ring's)
        dropInside(*m, ours.halfX + nearCut, ours.halfZ + nearCut);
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
    std::copy(ours.lit, ours.lit + 3, out.lit);  // 3.0.27-beta.51
    if (ask.nearCut > 0.0f) out.hazeFrom = std::max(ours.halfX, ours.halfZ) + ask.nearCut;  // 3.0.27-beta.52
    // 3.0.24-beta.70 (R-WHF87X, the owner from Prontera: «в дали за излудом плохо ... чтобы там не залито цветом»; Q3's
    // rule, the owner 29.11 01:20: «если дыра листа рядом с морской картой, рисовать там море»): the maps on the sheet
    // round this one (the ground's cells, a tenth of a world unit; ours first) and whether each is a sea's - the land
    // under the gaps drawn last (the strip keeps depth: the gaps alone), the sea in the holes by a sea's map
    std::vector<nearring::Box> maps, lands;  // lands: 3.0.27-beta.48 - the painted sea kept off those with dry shores
    std::vector<MapLand> grounds;  // 3.0.27-beta.52: their lands' colours, for the land between them
    grounds.push_back({-ours.halfX, -ours.halfZ, ours.halfX, ours.halfZ,
                       {ours.albedo[0], ours.albedo[1], ours.albedo[2]}});
    constexpr float kCell = 10.0f;  // world units a cell of the maps' ground
    const auto boxOf = [&](float x0, float z0, float x1, float z1, bool sea, bool shores) {
        maps.push_back({{int(std::floor(x0 / kCell)), int(std::floor(z0 / kCell)), int(std::ceil(x1 / kCell)),
                         int(std::ceil(z1 / kCell))},
                        sea});
        lands.push_back({maps.back().r, shores});
    };
    boxOf(-ours.halfX, -ours.halfZ, ours.halfX, ours.halfZ, ours.sea, ours.shores);
    // 3.0.24-beta.82 (the desktop check 29.11, morocc looking south: moc_fild12's part past the cut's box hung over the
    // bent 3D world as thin dark lines): with the near ring drawn in 3D its fields left out of the strip whole - still
    // read, their places on the sheet for the gaps' sea
    std::set<std::string> inRing;
    if (ask.nearCut > 0.0f)
        for (const Neighbour& n : neighbours(sheet, ask.map, 1)) inRing.insert(n.map);
    // 3.0.27-beta.51: the open sea's kind of water - ours, else the nearest sea's map's, else the game's sea's
    int seaKind = ours.water;
    float seaOff = std::numeric_limits<float>::infinity();
    const Clock::time_point l0 = Clock::now();
    const double levelsRead = kept.readMs;
    Levels levels;
    stats.stopped = !levelsOf(kept, ns, inRing, ours, stop, run, levels);
    stats.buildMs += std::max(0.0, msSince(l0) - (kept.readMs - levelsRead));
    for (size_t g0 = 0; g0 < ns.size() && !stats.stopped; g0 += kGroup) {
        if (stop && stop()) {
            stats.stopped = true;
            break;
        }
        const size_t count = std::min(kGroup, ns.size() - g0);
        const Clock::time_point b0 = Clock::now();
        const double readBefore = kept.readMs;
        std::vector<Loaded> loaded = load(kept, ns, g0, count, run);
        std::vector<std::string> modelFiles, textures;
        for (const Loaded& l : loaded) {
            if (l.ground) textures.insert(textures.end(), l.g.textures.begin(), l.g.textures.end());
            if (l.world)
                for (const rsw::Model& mo : l.w.models) modelFiles.push_back(mo.file);
            if (l.world && l.w.waterKnown) addWaterPictures(l.w.waterType, textures);  // 3.0.27-beta.51
        }
        fillModels(kept, modelFiles, run);
        for (const std::string& f : modelFiles)
            if (const rsm::Model* m = kept.model(f))
                textures.insert(textures.end(), m->textures.begin(), m->textures.end());
        fillTextures(kept, textures, run);
        for (size_t i = 0; i < count; ++i)  // 3.0.24-beta.70: its place on the sheet, for the gaps' sea
            if (loaded[i].ground) {
                const float x = ns[g0 + i].dx * kUnitsPerCell, z = ns[g0 + i].dz * kUnitsPerCell;
                const float hx = float(loaded[i].g.width) * loaded[i].g.zoom * 0.5f;
                const float hz = float(loaded[i].g.height) * loaded[i].g.zoom * 0.5f;
                boxOf(x - hx, z - hz, x + hx, z + hz, loaded[i].sea, loaded[i].shores);
                MapLand land{x - hx, z - hz, x + hx, z + hz, {-1.0f, 0.0f, 0.0f}};
                const bool wet = loaded[i].world && loaded[i].w.waterKnown;
                landColour(kept, loaded[i].g, wet, loaded[i].w.waterLevel, land.albedo);
                if (land.albedo[0] >= 0.0f) grounds.push_back(land);
                const float off = std::hypot(x, z);  // 3.0.27-beta.51
                if (ours.water < 0 && loaded[i].sea && off < seaOff) seaOff = off, seaKind = loaded[i].w.waterType;
            }
        std::vector<FarMesh> built(count);
        runAll(run, count,
               [&](size_t i) {
                   if (!inRing.count(ns[g0 + i].map))
                       built[i] =
                           neighbourOf(kept, ns[g0 + i], loaded[i], ours, ask.k, ask.nearCut, levels, g0 + i);
               });
        loaded.clear();
        stats.buildMs += std::max(0.0, msSince(b0) - (kept.readMs - readBefore));
        for (size_t i = 0; i < count; ++i) {
            if (stop && stop()) {
                stats.stopped = true;
                break;
            }
            if (built[i].i.empty()) continue;
            const Clock::time_point d0 = Clock::now();
            draw(out, built[i], ours.eyeY, ask.haze, run, &kept.textures);
            stats.drawMs += msSince(d0);
            built[i] = FarMesh{};  // freed
            ++stats.read;
        }
    }
    if (!stats.stopped) {
        const Clock::time_point d0 = Clock::now();
        bool anySea = ask.worldSea;
        for (const nearring::Box& b : maps) anySea = anySea || b.sea;
        // 3.0.27-beta.48 (over the open sea at alb2trea and Izlude an olive strip of land along the horizon): and where
        // the world map's painting has its open sea, past the lands' maps - as the land past the ring in 3D
        const worldmap::Tile* tile = worldmap::tileOf(sheet, ask.map);
        const float tileX = float(tile->l) + 0.5f * float(tile->w), tileY = float(tile->t) + 0.5f * float(tile->h);
        constexpr float kPx = kStepPx / (kCellsPerStep * kUnitsPerCell);  // the sheet's pixels a world unit
        // 3.0.27-beta.58 (yuno_fild01 looking north east to south east, 23.12: a brown band between the end of the
        // drawn sea, 145 lower out there than our lake, and the painted one): with the near ring in 3D what lies
        // nearer than where the land drawn so ends is what there is at that end, whichever way one looks - our map's
        // own land and the land round the next ones are not to be seen there -, down to the lowest row and with it
        // under the strip (one mean colour of the whole round there: no sea's, no land's)
        const bool in3d = ask.nearCut > 0.0f;
        constexpr float kPast = float(outskirts::kRing) * kCell;  // the land past the edges
        // the widening whole kCoastRise under that end, none at it (moc_fild12's south west, glast_01's north east: the
        // sea cut off from the land by an upright edge from the one up to the other): a coast going away.
        // 3.0.27-beta.59: and on in the rows under that (ve_fild06's south west, ve_fild05's south east)
        const std::vector<float> seen = seaSeen(ask.end, ours.halfX, ours.halfZ, kPast);
        const float over = ours.seaY - ours.eyeY;  // the eye's height over the sea
        const auto toEnd = [&](float& x, float& z) {
            if (in3d) toDrawnEnd(ours.halfX + kPast, ours.halfZ + kPast, x, z);
        };
        const std::function<void(float, float, float[3])> colourAt = [&](float x, float z, float rgb[3]) {
            toEnd(x, z);
            landBetween(grounds, x, z, rgb);
        };
        const std::function<float(float, float)> seaAt = [&](float x, float z) {
            const float in = std::max(std::fabs(x) / (ours.halfX + kPast), std::fabs(z) / (ours.halfZ + kPast));
            if (in3d && !seen.empty() && in < 1.0f) {
                const float off = std::max(std::hypot(x, z), 1.0f), ends = off / std::max(in, 1e-6f);
                const float down = std::min(over / off, -horizon::kRiseEnd);  // where it is seen
                const float at = seen[std::min(size_t(horizon::uOf(x, z) * float(seen.size())), seen.size() - 1)];
                // in bends, the longer the nearer, as an even coast's are seen
                const float near = kCoastBends * std::log(std::max(down * ends / over, 1.0f));
                const float bend = horizon::fbm(8.0f * x / off + near, 8.0f * z / off - near, 3, 59);
                const float on = std::max(down - over / ends, 0.0f) / kCoastRise;
                return at <= on * (1.0f + kCoastBend * bend) ? 1.0f : 0.0f;
            }
            toEnd(x, z);
            const int cx = int(std::floor(x / kCell)), cz = int(std::floor(z / kCell));
            float open = ask.worldSea ? worldmap::openSea(tileX + x * kPx, tileY - z * kPx) : 0.0f;  // its y down
            if (open > 0.0f) open *= nearring::pastMaps(lands, cx, cz);
            return open < 1.0f ? std::max(open, nearring::holeSea(maps, cx, cz)) : open;
        };
        // 3.0.27-beta.58 (yuno_fild09: a line along the horizon, the drawn sea grey, the painted one on from it
        // blue): the sea past this map's edges in 3D is drawn with its own water's pictures, seen on the map or not
        if (std::count(seen.begin(), seen.end(), 0.0f)) {
            anySea = true;
            if (ours.kind >= 0) seaKind = ours.kind;
        }
        float open[3];  // 3.0.27-beta.51
        std::vector<std::string> waters;
        addWaterPictures(std::max(seaKind, 0), waters);
        if (anySea) fillTextures(kept, waters, nullptr);
        const bool known = anySea && waterColour(kept, std::max(seaKind, 0), open);
        draw(out,
             landRing(ours.landY, ours.albedo, kLandNear, kLandFar, anySea ? seaAt : nullptr, ours.seaY,
                      known ? open : nullptr, colourAt),
             ours.eyeY, ask.haze, run);
        if (in3d)
            draw(out,
                 lowestRow(ours.eyeY, out.h, ours.albedo, anySea ? seaAt : nullptr, known ? open : nullptr, colourAt),
                 ours.eyeY, ask.haze, run);
        finish(out);  // the silhouettes' coverage
        in3d ? softLastRows(out) : evenLowRows(out);  // what the sky pass goes on with under the strip
        stats.drawMs += msSince(d0);
    }
    stats.readMs = kept.readMs;
    stats.wallMs = msSince(t0);
    return !stats.stopped && stats.read > 0;
}

}  // namespace uagfx::realhz
