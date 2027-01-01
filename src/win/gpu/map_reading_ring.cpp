#include "win/gpu/map_reading.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numeric>
#include <set>

#include "core/full_colour.hpp"
#include "core/gap_pictures.hpp"
#include "core/ground_holes.hpp"
#include "core/layout.hpp"
#include "core/outdoors.hpp"
#include "core/reference_index.hpp"
#include "core/reference_pack.hpp"
#include "core/ring_black.hpp"
#include "core/ring_light.hpp"
#include "core/seam_rim.hpp"
#include "core/text.hpp"
#include "core/twin_fit.hpp"
#include "core/world_ocean.hpp"
#include "win/game_files.hpp"
#include "win/log.hpp"

// The maps round the map read (3.0.24-beta.61; core/near_ring): read, placed beside it, merged into one ground with it
namespace uagfx::gpu {

using text::lower;

namespace {

// 3.0.24-beta.63 (R-NV4XPK, R-JKZHES «мосты не сходятся»): the warps between maps of the reference pack the settings
// app keeps in uaro-graphics\reference (core/world_place) - read again when the pack is another; none: kept as they are
void loadWarps(const std::string& dir, std::vector<worldplace::Link>& warps, std::string& from) {
    std::vector<uint8_t> bytes;
    refpack::Manifest m;
    if (!win::gamefiles::readWhole(layout::join(dir, layout::kReferenceManifest), bytes) ||
        !refpack::parse(std::string(bytes.begin(), bytes.end()), m))
        return;
    const std::string file = refpack::fileName(m);
    if (file == from) return;
    std::string json;
    if (!win::gamefiles::readWhole(layout::join(dir, std::string(layout::kReference) + "\\" + file), bytes) ||
        !refindex::gunzip(std::string(bytes.begin(), bytes.end()), json))
        return;
    warps = worldplace::linksOf(json);
    from = file;
    LOG_INFO("near ring: %zu warps between maps from the reference pack %s", warps.size(), file.c_str());
}

// a map's place on the sheet
void tileOf(const worldmap::Sheet& sheet, const std::string& m, worldplace::Map& at) {
    for (const worldmap::Tile& t : sheet.world)
        if (t.map == m) at.l = float(t.l), at.t = float(t.t), at.sw = float(t.w), at.sh = float(t.h);
}

// 3.0.27-beta.59 (core/seam_lifts): one of the maps round ours as they take it
template <class Map>
seamlift::Body bodyOf(const Map& m, bool held, bool next) {
    seamlift::Body b;
    b.map = m.map, b.g = &m.g, b.dx = m.dx, b.dz = m.dz, b.lift = m.lift;
    if (m.world && m.w.waterKnown && m.w.waterType != 4) b.level = m.w.waterLevel;
    b.held = held, b.hung = nearring::hungGround(m.g), b.next = next;
    b.left = m.left.empty() ? nullptr : &m.left;
    return b;
}

// what their lifts became, for the log
std::string howLifted(const std::vector<seamlift::Body>& bodies, const std::vector<float>& lifts) {
    std::string how;
    for (size_t k = 0; k < bodies.size() && k < lifts.size(); ++k) {
        if (!(std::fabs(lifts[k] - bodies[k].lift) > 0.5f)) continue;
        char line[96];
        std::snprintf(line, sizeof line, "%s%s %+.1f -> %+.1f", how.empty() ? "" : ", ",
                      bodies[k].map.c_str(), double(bodies[k].lift), double(lifts[k]));
        how += line;
    }
    return how;
}

}  // namespace

// 3.0.24-beta.62: 64-bit alone; 3.0.29-beta.27: or asked for in the game's process
void MapWorld::OwnMaking::readRound() {
    if ((sizeof(void*) == 4 && !reading.inGame) || !(reading.nearRing || landAlone) || own->wallsOnly ||
        !outdoors(name))
        return;
    Placing placing;
    readSheet(placing);
    readMaps(placing);
    placing.ourSurface = nearring::shownWater(full, w.waterKnown, w.waterType, w.waterLevel);
    if (!nearMaps.empty() || landAlone)  // (.27-beta.98: the open sea round it without them too)
        for (const worldmap::Tile& t : placing.sheet.world)  // 3.0.24-beta.80 (idea 2)
            if (t.map == name)
                ourTile.known = true, ourTile.l = float(t.l), ourTile.t = float(t.t),
                ourTile.w = float(t.w), ourTile.h = float(t.h);
    if (!nearMaps.empty()) placeNear(placing);
    if (!nearMaps.empty() && set.farMaps) placeNext(placing);
    sinkBackdrops();
    leaveOutCopies();
    mergeRing(placing);
}

void MapWorld::OwnMaking::readSheet(Placing& placing) {
    std::vector<uint8_t> sb;
    if (!win::gamefiles::readWhole(layout::join(reading.dir, layout::kReferenceWorld), sb) ||
        !worldmap::parse(std::string(sb.begin(), sb.end()), placing.sheet))
        return;
    if (reading.nearRing) placing.round = realhz::neighbours(placing.sheet, name, 1);
    if (reading.nearRing && set.farMaps) placing.past = realhz::neighbours(placing.sheet, name, 2);
    std::set<std::string> taken = {name};
    for (const realhz::Neighbour& n : placing.round) taken.insert(n.map);
    placing.past.erase(std::remove_if(placing.past.begin(), placing.past.end(),
                                      [&taken](const realhz::Neighbour& n) {
                                          return taken.count(n.map) != 0;
                                      }),
                       placing.past.end());
}

void MapWorld::OwnMaking::readNear(const realhz::Neighbour& n, NearMap& nm) {
    std::vector<uint8_t> nb;
    std::string nwhy;
    if (!reading.readGame("data\\" + n.map + ".gnd", nb) || !gnd::parse(nb.data(), nb.size(), nm.g, nwhy))
        return;  // its files not here: the outskirts on that side
    nm.map = n.map;
    nm.dx = n.dx, nm.dz = n.dz;
    std::vector<uint32_t> cellsLight = gnd::modelLight(nm.g);  // 3.0.29-beta.68: as its file has it
    outskirts::nameFiller(nm.g);         // 3.0.27-beta.63
    groundcolours::mendWhiteEdge(nm.g);  // 3.0.27-beta.66
    groundholes::mend(nm.g);             // 3.0.27-beta.66
    nm.light = nearring::lightsOf(nm.g);
    nm.world = reading.readGame("data\\" + n.map + ".rsw", nb) && rsw::parse(nb.data(), nb.size(), nm.w, nwhy);
    nm.modelLight = own_models::lightOf(nm.w, std::move(cellsLight));
    // 3.0.24-beta.159 ([view3d] real_towns): a field by our town - where its walk map stands over its ground, for its
    // backdrop of us (nearring::backdropOf)
    std::vector<uint8_t> gat;
    nm.gat = reading.readGame("data\\" + n.map + ".gat", gat);
    if (nm.gat) nm.walk = nearring::walkOf(gat, nm.g.width, nm.g.height);
    if (nm.gat && set.realTowns && nm.world && realhz::landmark(name) && fieldMap(n.map))
        nm.decks = nearring::decksOf(gat, nm.g);
    // 3.0.24-beta.62: its black filler round it its real ground's (no black at the seam)
    outskirts::Options theirFiller;
    theirFiller.water = nm.world && nm.w.waterKnown;
    theirFiller.waterLevel = nm.w.waterLevel;
    nm.pits = outskirts::pitsOf(nm.g, theirFiller);  // 3.0.27-beta.48
    theirFiller.pits = &nm.pits;
    const std::vector<int32_t> outside = outskirts::outsideOf(nm.g, theirFiller);
    theirFiller.outside = &outside;  // 3.0.27-beta.49
    // 3.0.24-beta.73 (R-RSEB5W): at its real ground's height, over its filler's own too (the game never draws its
    // black) - izlude's band stood 45 over its sea
    // 3.0.27-beta.43: and its frame under its water (moc_fild17's canal round it)
    const std::vector<uint8_t> wetFrame = nearring::wetFrameOf(nm.g, theirFiller);
    nm.healed = nearring::healFiller(nm.g, theirFiller, nullptr, wetFrame.empty() ? nullptr : &wetFrame);
    nm.lift = nearring::liftOf(full, nm.g, w.waterKnown, w.waterLevel,
                               nm.world && nm.w.waterKnown, nm.w.waterLevel, nm.dx, nm.dz);
    // 3.0.24-beta.62: a sea's map (Izlude, Alberta) a sea floor under its open cells - its water laid over them below,
    // no holes in its sea
    nm.sea = nm.world && nm.w.waterKnown && nearring::seaMap(nm.g, nm.w.waterLevel);
    if (nm.sea) nm.g = nearring::seaFloor(nm.g, nm.w.waterLevel);
}

void MapWorld::OwnMaking::readNext(const realhz::Neighbour& n, FarMap& fm) {
    std::vector<uint8_t> fb;
    std::string fwhy;
    if (!reading.readGame("data\\" + n.map + ".gnd", fb) || !gnd::parse(fb.data(), fb.size(), fm.g, fwhy))
        return;
    fm.map = n.map;
    fm.dx = n.dx, fm.dz = n.dz;
    outskirts::nameFiller(fm.g);         // 3.0.27-beta.63
    groundcolours::mendWhiteEdge(fm.g);  // 3.0.27-beta.66
    fm.world = reading.readGame("data\\" + n.map + ".rsw", fb) && rsw::parse(fb.data(), fb.size(), fm.w, fwhy);
    outskirts::Options farFiller;
    farFiller.water = fm.world && fm.w.waterKnown;
    farFiller.waterLevel = fm.w.waterLevel;
    const std::vector<uint8_t> pits = outskirts::pitsOf(fm.g, farFiller);
    farFiller.pits = &pits;  // 3.0.27-beta.48
    const std::vector<int32_t> outside = outskirts::outsideOf(fm.g, farFiller);
    farFiller.outside = &outside;  // 3.0.27-beta.49
    const std::vector<uint8_t> wetFrame = nearring::wetFrameOf(fm.g, farFiller);
    nearring::healFiller(fm.g, farFiller, nullptr, wetFrame.empty() ? nullptr : &wetFrame);
    fm.left = nearring::leftFiller(fm.g, farFiller);
}

// 3.0.27-beta.70 (F167): each by itself, all of them at once by the helpers, the warps too
void MapWorld::OwnMaking::readMaps(Placing& placing) {
    std::vector<NearMap> nearRead(placing.round.size());
    placing.farRead.resize(placing.past.size());
    parallel::all(run, placing.round.empty() ? 0 : 1 + placing.round.size() + placing.past.size(), [&](size_t k) {
        if (k == 0) loadWarps(reading.dir, reading.kept.warps, reading.kept.warpsFrom);
        else if (k <= placing.round.size()) readNear(placing.round[k - 1], nearRead[k - 1]);
        else readNext(placing.past[k - 1 - placing.round.size()], placing.farRead[k - 1 - placing.round.size()]);
    });
    for (NearMap& nm : nearRead)
        if (!nm.map.empty()) healedTheirs += nm.healed, nearMaps.push_back(std::move(nm));
}

// 3.0.24-beta.63 (R-NV4XPK, R-JKZHES - Payon's south bridge: «мосты не сходятся. и таких много мест»): the sheet's
// tiles are a picture's (Payon 393 cells high for its 360: a 20-cell gap filled with made-up land, pay_fild01 11 cells
// aside) - placed by the warps between the maps, edges touching; else touching the ones beside them on the sheet; one
// over another left out
// 3.0.27-beta.8 ([view3d] seams_by_portals): the landing rule - a warp's landing on the warp, the maps' painted borders
// past their portals over each other (ours drawn there); the next maps by the warps from these (placeNext) - off: the
// edges touching, the next by the sheet
void MapWorld::OwnMaking::placeNear(Placing& placing) {
    placing.oursAt.map = name, placing.oursAt.w = full.width * 2, placing.oursAt.h = full.height * 2;
    tileOf(placing.sheet, name, placing.oursAt);
    for (const NearMap& nm : nearMaps) {
        worldplace::Map at;
        at.map = nm.map, at.w = nm.g.width * 2, at.h = nm.g.height * 2;
        at.dx = nm.dx, at.dz = nm.dz;
        tileOf(placing.sheet, nm.map, at);
        placing.places.push_back(at);
    }
    worldplace::place(placing.oursAt, placing.places, reading.kept.warps,
                      set.seamsByPortals ? worldplace::Rule::Landing : worldplace::Rule::Edges);
    std::string onCopyHow, byBridgeHow;
    if (set.seamsByPortals && set.realTowns) placeOntoCopies(placing, onCopyHow, byBridgeHow);
    std::vector<NearMap> kept;
    std::string how;
    for (size_t i = 0; i < nearMaps.size(); ++i) {
        const worldplace::Map& at = placing.places[i];
        char line[128];
        std::snprintf(line, sizeof line, "%s%s %s (%.0f, %.0f)", how.empty() ? "" : ", ",
                      at.map.c_str(),
                      !at.keep      ? "left out"
                      : at.via == 2 ? "by a warp"
                      : at.via == 1 ? "touching"
                                    : "by the sheet",
                      double(at.dx), double(at.dz));
        how += line;
        if (at.keep && (at.inX != 0.0f || at.inZ != 0.0f)) {
            std::snprintf(line, sizeof line, " in (%.0f, %.0f)", double(at.inX), double(at.inZ));
            how += line;
        }
        if (!at.keep) continue;
        nearMaps[i].dx = at.dx, nearMaps[i].dz = at.dz;
        kept.push_back(std::move(nearMaps[i]));
    }
    nearMaps = std::move(kept);
    LOG_INFO("near ring: %s - placed %s (%zu warps known): %s", name.c_str(),
             set.seamsByPortals ? "by the portals" : "edges touching", reading.kept.warps.size(), how.c_str());
    if (!onCopyHow.empty())
        LOG_INFO("near ring: %s - onto the fields' painted copies of the towns (their models' "
                 "twins; [view3d] real_towns): %s", name.c_str(), onCopyHow.c_str());
    if (!byBridgeHow.empty())
        LOG_INFO("near ring: %s - by the bridges over the fields' water (their spans' twins; "
                 "[view3d] real_towns), the seam not stitched: %s",
                 name.c_str(), byBridgeHow.c_str());
    if (set.seamsByPortals) liftNear(placing);
}

// 3.0.27-beta.19 (the owner 17.12 «посмотри склейку по мсп, там проблемы»: from gef_fild07 Geffen's west gate a cliff
// 48 over the field, its walls 10 cells short of the field's painted copy of them; [view3d] real_towns): a town by a
// field placed onto the field's copy of it - the twins of their models (core/twin_fit): the offset and the height of
// them all; the town's lift the copy's, not the dry medians' (Geffen's floor in its bowl, its rim at the field's grass)
void MapWorld::OwnMaking::placeOntoCopies(Placing& placing, std::string& onCopyHow, std::string& byBridgeHow) {
    const bool ourField = !realhz::landmark(name);
    const auto modelsOf = [](const rsw::World& wd) {
        std::vector<twinfit::Model> out;
        out.reserve(wd.models.size());
        for (const rsw::Model& mo : wd.models) {
            twinfit::Model m{nearring::fileKey(mo.file), mo.pos[0], mo.pos[1], mo.pos[2]};
            for (int k = 0; k < 3; ++k) m.turn[k] = mo.rot[k];  // 3.0.27-beta.42
            out.push_back(std::move(m));
        }
        return out;
    };
    // 3.0.27-beta.42: a field's models standing over its water (bridgeFit's)
    const auto overItsWater = [](const std::vector<twinfit::Model>& all, const rsw::World& wd, const gnd::Ground& g) {
        std::vector<twinfit::Model> out;
        if (!wd.waterKnown) return out;
        for (const twinfit::Model& m : all)
            if (twinfit::overWater(g, wd.waterLevel, m.x, m.z)) out.push_back(m);
        return out;
    };
    const std::vector<twinfit::Model> ourModels = modelsOf(w);
    for (size_t i = 0; i < nearMaps.size(); ++i) {
        NearMap& nm = nearMaps[i];
        worldplace::Map& at = placing.places[i];
        if (!at.keep || !nm.world || realhz::landmark(nm.map) != ourField) continue;
        const float s = ourField ? 1.0f : -1.0f;  // the town's middle from the field's
        const std::vector<twinfit::Model> theirs = modelsOf(nm.w);
        const twinfit::Fit f = twinfit::fit(ourField ? ourModels : theirs,
                                            ourField ? theirs : ourModels,
                                            s * at.dx * 5.0f, s * at.dz * 5.0f);
        if (!f.found) {
            // 3.0.27-beta.42 (R-B5FYPU, the owner on pay_fild01 20.12 «мост порезаный»: the field's bridge ending over
            // the river at its edge, Payon's bank 4-5 cells past it - the warps land on the two ends of the bridge, the
            // landing rule put Payon 32 GAT cells south of the field's copy of it): no painted copy - the town placed
            // by its bridge, the field's spans over its water and their twins in the town (core/twin_fit; the census:
            // pay_fild01 and Payon alone, both ways); the lift by the water as it was (the decks within 5 of each
            // other)
            const std::vector<twinfit::Model> fieldWet =
                ourField ? overItsWater(ourModels, w, full) : overItsWater(theirs, nm.w, nm.g);
            const twinfit::Fit b =
                twinfit::bridgeFit(fieldWet, ourField ? theirs : ourModels, s * at.dx * 5.0f, s * at.dz * 5.0f);
            if (!b.found) continue;
            at.dx += s * b.dx / 5.0f, at.dz += s * b.dz / 5.0f;
            nm.byBridge = true;
            char line[192];
            std::snprintf(line, sizeof line,
                          "%s%s moved %+.1f, %+.1f cells (%zu twins over the field's "
                          "water, %zu files; lift %.1f, the twins' %.1f)",
                          byBridgeHow.empty() ? "" : ", ", nm.map.c_str(),
                          double(s * b.dx / 5.0f), double(s * b.dz / 5.0f), b.twins,
                          b.files, double(nm.lift), double(s * b.dy));
            byBridgeHow += line;
            continue;
        }
        at.dx += s * f.dx / 5.0f, at.dz += s * f.dz / 5.0f;
        char line[192];
        std::snprintf(line, sizeof line,
                      "%s%s moved %+.1f, %+.1f cells, lift %.1f (the medians' %.1f; %zu "
                      "twins of %zu files)",
                      onCopyHow.empty() ? "" : ", ", nm.map.c_str(),
                      double(s * f.dx / 5.0f), double(s * f.dz / 5.0f), double(s * f.dy),
                      double(nm.lift), f.twins, f.files);
        onCopyHow += line;
        nm.lift = s * f.dy;
        nm.onCopy = true;
    }
}

// 3.0.27-beta.59 (F128; yuno_fild07's castle bridge leaning 45 degrees, a cliff round Rachel): their heights by their
// portals and their seams, all of them together (core/seam_lifts) - the medians of the dry ground (liftOf) know nothing
// of where two maps meet. A town on its painted copy or by its bridge as laid (.20: from moc_fild12 Morocc onto its
// copy 83.5 lower, moc_fild19 beside it left - a cliff 30 between them)
void MapWorld::OwnMaking::liftNear(Placing& placing) {
    std::vector<seamlift::Body> bodies;
    for (const NearMap& nm : nearMaps)
        bodies.push_back(bodyOf(nm, nm.onCopy || nm.byBridge, false));
    const std::vector<float> lifts = seamlift::lay(
        name, full, nearring::hungGround(full), placing.ourSurface, bodies, reading.kept.warps);
    for (size_t k = 0; k < nearMaps.size() && k < lifts.size(); ++k)
        nearMaps[k].lift = lifts[k];
    const std::string liftsHow = howLifted(bodies, lifts);
    if (!liftsHow.empty())
        LOG_INFO("near ring: %s - the maps round it at the heights their portals and their "
                 "seams ask for (core/seam_lifts; [view3d] seams_by_portals): %s",
                 name.c_str(), liftsHow.c_str());
}

// 3.0.24-beta.80 (the owner 29.11: «посмотри на нарисованную карту мира, как должен выглядеть мир», idea 6 «надо
// делать»): the next maps past these on the sheet - their real ground in the made-up land's place (by the sheet, lifted
// to ours; their filler healed), their water
void MapWorld::OwnMaking::placeNext(Placing& placing) {
    std::string farHow;
    for (FarMap& fm : placing.farRead)
        if (!fm.map.empty()) farMaps.push_back(std::move(fm));
    // 3.0.27-beta.8 ([view3d] seams_by_portals): by the warps from the ring's maps (the landing rule), the others by
    // the sheet as before
    std::vector<worldplace::Map> next;
    if (set.seamsByPortals && !farMaps.empty()) {
        for (const FarMap& fm : farMaps) {
            worldplace::Map at;
            at.map = fm.map, at.w = fm.g.width * 2, at.h = fm.g.height * 2;
            at.dx = fm.dx, at.dz = fm.dz;
            tileOf(placing.sheet, fm.map, at);
            next.push_back(at);
        }
        worldplace::placeNext(placing.oursAt, placing.places, next, reading.kept.warps);
    }
    for (size_t k = 0; k < farMaps.size(); ++k) {
        FarMap& fm = farMaps[k];
        const bool byWarp = k < next.size() && next[k].via == 2;
        if (byWarp) fm.dx = next[k].dx, fm.dz = next[k].dz;
        fm.lift = nearring::liftOf(full, fm.g, w.waterKnown, w.waterLevel,
                                   fm.world && fm.w.waterKnown, fm.w.waterLevel, fm.dx, fm.dz);
        farHow += (farHow.empty() ? "" : ", ") + fm.map + (byWarp ? " by a warp" : "");
    }
    if (!farMaps.empty())
        LOG_INFO("near ring: %s - the next %zu maps' real ground past it: %s", name.c_str(),
                 farMaps.size(), farHow.c_str());
}

// 3.0.24-beta.73 (R-RSEB5W «а можно чтото с этими стыками сделать между картами?»): a sea's neighbour's land by its
// edge that no one walks on (its .gat) - the makers' backdrop of the land past it (izlude's north: Prontera's cliff and
// meadow, 45 over its sea, a long strip between prt_fild06's sea and its own) - laid on its sea's bed where past that
// edge lies a map's water (ours or a neighbour's; a hole of the sheet none - its sea a guess)
// 3.0.27-beta.26 (alb2trea on .25: round tur_dun01 a square wall 43 over the open sea - its makers' frame, past it no
// map): a hole of the sheet as the outskirts lay it - their sea by a sea's map (holeSea over ours and the neighbours'),
// there the makers' frame alone laid down; the next maps' past the ring no hole - land as before (their real ground
// lies there; their water none: alberta's corner 100 over its sea by a next map's lake in the census)
void MapWorld::OwnMaking::sinkBackdrops() {
    if (nearMaps.empty()) return;
    size_t sunkBackdrop = 0;
    std::string sunkWhere;
    std::vector<nearring::Box> boxes{{{0, 0, full.width, full.height}, ourSea}};
    std::vector<const gnd::Ground*> boxGround{&full};
    std::vector<float> boxLevel{w.waterKnown ? w.waterLevel : std::nanf("")};
    const auto box = [&](const gnd::Ground& g, float dx, float dz, float lift, bool sea, float level) {
        int x0 = 0, y0 = 0;
        nearring::firstCellOf(full, {&g, dx, dz, lift}, x0, y0);
        boxes.push_back({{x0, y0, x0 + g.width, y0 + g.height}, sea});
        boxGround.push_back(&g), boxLevel.push_back(level);
    };
    for (const NearMap& o : nearMaps)
        box(o.g, o.dx, o.dz, o.lift, o.sea, o.world && o.w.waterKnown ? o.w.waterLevel : std::nanf(""));
    const std::vector<nearring::Box> holeBoxes = boxes;  // the outskirts' holeMaps
    for (const FarMap& fm : farMaps) box(fm.g, fm.dx, fm.dz, fm.lift, false, std::nanf(""));
    const auto under = [](const gnd::Cell& c, float level) {  // up is -y
        return c.h[0] > level || c.h[1] > level || c.h[2] > level || c.h[3] > level;
    };
    const auto mapWaterAt = [&](int x, int y) {  // our grid
        return nearring::waterPast(
            boxes, x, y, w.waterKnown ? &holeBoxes : nullptr, [&](size_t k, int lx, int ly) {
                const gnd::Ground& g = *boxGround[k];
                const gnd::Cell& c = g.cells[size_t(ly) * size_t(g.width) + size_t(lx)];
                return c.top >= 0 && std::isfinite(boxLevel[k]) && under(c, boxLevel[k]);
            });
    };
    for (size_t k = 0; k < nearMaps.size(); ++k) {
        NearMap& nm = nearMaps[k];
        if (!nm.sea || !nm.gat) continue;
        const int x0 = boxes[k + 1].r.x0, y0 = boxes[k + 1].r.y0;
        const ringslopes::Heights made = ringslopes::heightsOf(nm.g);
        std::vector<uint8_t> laid;
        const size_t sunk = nearring::sinkBackdrop(
            nm.g, nm.w.waterLevel, nm.walk,
            [&](int x, int y) { return mapWaterAt(x0 + x, y0 + y); }, &laid);
        if (!sunk) continue;
        sunkBackdrop += sunk;
        // 3.0.27-beta.59 (cmd_fild07 looking north-west: cmd_fild04's palms in the open sea): what stood on that land
        // goes with it
        std::vector<const rsm::Model*> stood;
        readNearFiles(nm.w.models);
        for (const rsw::Model& mo : nm.w.models) stood.push_back(nearFileOf(mo));
        const std::vector<uint8_t> goes =
            ringstands::onLaid(made, laid, nm.g.width, nm.g.height, nm.g.zoom, nm.w.waterLevel, nm.w.models, stood);
        for (size_t m = 0; m < goes.size(); ++m)
            if (goes[m]) nm.onLaid.push_back(m);
        sunkWhere += (sunkWhere.empty() ? "" : ", ") + nm.map + " " + std::to_string(sunk);
        if (!nm.onLaid.empty())
            sunkWhere += " with " + std::to_string(nm.onLaid.size()) + " models";
    }
    if (sunkBackdrop)
        LOG_INFO("near ring: %s - the sea's maps' land by their edges no one walks on laid on "
                 "their sea's bed where a map's water lies past it, their frame where the "
                 "sheet's sea does: %s", name.c_str(), sunkWhere.c_str());
}

// the field's painted copy of a town beside it: its models left out of ours (ownLeftOut)
void MapWorld::OwnMaking::leaveOutCopies() {
    if (nearMaps.empty() || !set.realTowns || !fieldMap(name)) return;
    std::vector<uint8_t> decks;
    if (reading.readGame("data\\" + name + ".gat", ourGat)) decks = nearring::decksOf(ourGat, full);
    const int gw = full.width * 2, gh = full.height * 2;
    std::vector<nearring::FieldModel> fieldModels(w.models.size());
    for (size_t i = 0; i < w.models.size(); ++i) {
        const rsw::Model& mo = w.models[i];
        nearring::FieldModel& fm = fieldModels[i];
        fm.file = mo.file, fm.x = mo.pos[0], fm.z = mo.pos[2];
        const int gx = int(std::floor(mo.pos[0] / 5.0f + float(full.width)));
        const int gy = int(std::floor(mo.pos[2] / 5.0f + float(full.height)));
        if (!decks.empty() && gx >= 0 && gy >= 0 && gx < gw && gy < gh)
            fm.deck = decks[size_t(gy) * size_t(gw) + size_t(gx)] != 0;
        if (!filesOk[fileOf[i]]) continue;
        const rsm::Model& f = files[fileOf[i]];
        const float ex = (f.hi[0] - f.lo[0]) * std::fabs(mo.scale[0]);
        const float ez = (f.hi[2] - f.lo[2]) * std::fabs(mo.scale[2]);
        const float turn = mo.rot[1] * 3.14159265f / 180.0f, c = std::cos(turn), sn = std::sin(turn);
        fm.axisX = ex >= ez ? c : sn, fm.axisZ = ex >= ez ? -sn : c;  // as the seam rule's
        fm.length = std::max(ex, ez), fm.width = std::min(ex, ez);
    }
    const float hx = float(full.width) * full.zoom * 0.5f;
    const float hz = float(full.height) * full.zoom * 0.5f;
    for (const NearMap& nm : nearMaps) {
        if (!nm.world || !realhz::landmark(nm.map)) continue;
        float mx = 0, mz = 0;
        nearring::offsetOf(full, {&nm.g, nm.dx, nm.dz, nm.lift}, mx, mz);
        std::map<std::string, std::vector<std::pair<float, float>>> townAt;
        for (const rsw::Model& mo : nm.w.models)
            townAt[nearring::fileKey(mo.file)].push_back({mx + mo.pos[0], mz + mo.pos[2]});
        const float thx = float(nm.g.width) * nm.g.zoom * 0.5f;
        const float thz = float(nm.g.height) * nm.g.zoom * 0.5f;
        size_t left = 0;
        for (const size_t i : nearring::backdropOf(name, nm.map, fieldModels, hx, hz, townAt,
                                                   mx - thx, mz - thz, mx + thx, mz + thz)) {
            if (nm.onCopy) {
                ownStoodOn[i] = 1;  // 3.0.27-beta.19: the town placed onto it
                // 3.0.27-beta.20: no model of the town of its file by it - the field's own
                const rsw::Model& mo = w.models[i];
                if (!nearring::twinAt(townAt, nearring::fileKey(mo.file), mo.pos[0], mo.pos[2], nearring::kOwnPiece))
                    ownPiece[i] = 1;
            }
            if (!ownLeftOut[i]) ownLeftOut[i] = 1, ++left;
        }
        if (left)
            LOG_INFO("near ring: %s - %zu of its models its painted copy of %s beside it (the "
                     "town drawn past the seam): left out of ours, the game's own hidden while "
                     "the ring is drawn ([view3d] real_towns)", name.c_str(), left,
                     nm.map.c_str());
    }
}

// one ground of them all (nearring::Merged), its seams eased, its waters over it
void MapWorld::OwnMaking::mergeRing(Placing& placing) {
    if (nearMaps.empty() && !landAlone) return;
    Merging merging;
    levelOurCopy(merging);
    levelTheirCopies();
    healOurs(merging);
    if (set.easeSeams) easeBorders(merging);
    mergeMaps(merging);
    if (set.easeSeams) easeBetween(merging);
    fillGaps(merging);
    stitchSeams(merging);
    if (set.easeSeams) spreadSlopes(merging);
    pourWaters(merging);
    lightenGorges();
    layPast();
    if (!merging.betweenMoved.empty()) {  // 3.0.27-beta.19: the models with the seams between them too
        if (stitchMoved.size() != merging.betweenMoved.size())
            stitchMoved.assign(merging.betweenMoved.size(), 0.0f);
        for (size_t c = 0; c < merging.betweenMoved.size(); ++c) stitchMoved[c] += merging.betweenMoved[c];
    }
    if (farMaps.empty()) return;
    liftNext(placing, merging);
    colourNext();
}

// 3.0.24-beta.160 (the owner's «да, делай оба пункта одной бетой»: «под спрятанной копией ... мощёная яма глубиной
// около 8 клеток с тёмными стенками ... поднять этот пол до уровня травы вокруг»): a field's painted copy of the town
// beside it - the makers' sunken floor under it (gef_fild07, gef_fild00, gef_fild04: a paved pit 30-60 under the field,
// dark walls) levelled with the field round it in the 3D view: the ring draws it (ours there its own textures -
// nearring::splitFloor - left out of our ground then), its props hidden
void MapWorld::OwnMaking::levelOurCopy(Merging& merging) {
    const bool copyOfTown = std::find(ownLeftOut.begin(), ownLeftOut.end(), char(1)) != ownLeftOut.end();
    if (ourGat.empty() || !copyOfTown) return;
    std::vector<std::pair<float, float>> copyAt, stoodAt, places;
    for (size_t i = 0; i < w.models.size(); ++i) {
        places.push_back({w.models[i].pos[0], w.models[i].pos[2]});
        if (ownLeftOut[i]) (ownStoodOn[i] ? stoodAt : copyAt).push_back(places.back());
    }
    const std::vector<uint8_t> walk = nearring::walkOf(ourGat, full.width, full.height);
    // 3.0.27-beta.19: a copy with the town placed onto it - its floor the town's own, as the makers laid it (Geffen's
    // in its bowl): not levelled; our props on it hidden with the copy (the town's own stand there)
    if (!stoodAt.empty()) {
        const std::vector<uint8_t> stood = nearring::copyFloorOf(full, walk, w.waterKnown, w.waterLevel, stoodAt);
        const std::vector<size_t> onStood = nearring::onFloor(full, stood, places);
        // 3.0.27-beta.20 (the check of .19 on TestHD: from gef_fild07 Geffen's west wall down to its battlements - the
        // town in its bowl on the copy's floor 40 under the field, the field's gate wall on the pit's rim hidden with
        // the copy): over a sunken copy the field's own pieces off its floor kept - its gate as the makers put it, the
        // town in its bowl behind it
        if (!stood.empty()) {
            std::vector<char> on(w.models.size(), 0);
            for (const size_t i : onStood) on[i] = 1;
            for (size_t i = 0; i < w.models.size(); ++i)
                if (ownPiece[i] && !on[i] && ownLeftOut[i])
                    ownLeftOut[i] = 0, ownPieces.push_back(places[i]);
            if (!ownPieces.empty())
                LOG_INFO("near ring: %s - %zu of its copy's pieces its own (no twin in the "
                         "town within %.0f) kept over the copy's sunken floor: its gate "
                         "walls on the pit's rim ([view3d] real_towns)",
                         name.c_str(), ownPieces.size(), double(nearring::kOwnPiece));
        }
        for (const size_t i : onStood)
            if (!ownLeftOut[i]) ownLeftOut[i] = 1, ++merging.floorProps;
    }
    if (!copyAt.empty())
        merging.copyFloor = nearring::copyFloorOf(full, walk, w.waterKnown, w.waterLevel, copyAt);
    if (!merging.copyFloor.empty()) {
        const std::vector<uint8_t> split = nearring::splitFloor(full, merging.copyFloor, merging.floorSurfaces);
        if (!split.empty()) {
            own->fillerTextures.resize(split.size(), 0);
            for (size_t t = 0; t < split.size(); ++t) own->fillerTextures[t] |= split[t];
        }
        for (const size_t i : nearring::onFloor(full, merging.copyFloor, places))
            if (!ownLeftOut[i]) ownLeftOut[i] = 1, ++merging.floorProps;
    }
}

// 3.0.24-beta.160: from the town, a field's copy of us - the same floor levelled in the field's ground before the seam
// is eased; its props there left out with the copy
void MapWorld::OwnMaking::levelTheirCopies() {
    if (!set.realTowns || !realhz::landmark(name)) return;
    size_t townFloors = 0;
    std::string townFloorsWhere;
    std::vector<size_t> levelled(nearMaps.size(), 0);  // its cells
    parallel::all(run, nearMaps.size(), [&](size_t which) {
        NearMap& nm = nearMaps[which];
        if (!nm.world || !nm.gat || !fieldMap(nm.map)) return;
        float mx = 0, mz = 0;
        nearring::offsetOf(full, {&nm.g, nm.dx, nm.dz, nm.lift}, mx, mz);
        std::map<std::string, std::vector<std::pair<float, float>>> usAt;
        for (const rsw::Model& mo : w.models)
            usAt[nearring::fileKey(mo.file)].push_back({mo.pos[0] - mx, mo.pos[2] - mz});
        const int gw = nm.g.width * 2, gh = nm.g.height * 2;
        std::vector<nearring::FieldModel> fieldModels(nm.w.models.size());
        std::vector<std::pair<float, float>> places;
        for (size_t k = 0; k < nm.w.models.size(); ++k) {
            const rsw::Model& mo = nm.w.models[k];
            nearring::FieldModel& fm = fieldModels[k];
            fm.file = mo.file, fm.x = mo.pos[0], fm.z = mo.pos[2];  // no sizes: more kept
            const int gx = int(std::floor(mo.pos[0] / 5.0f + float(nm.g.width)));
            const int gy = int(std::floor(mo.pos[2] / 5.0f + float(nm.g.height)));
            if (!nm.decks.empty() && gx >= 0 && gy >= 0 && gx < gw && gy < gh)
                fm.deck = nm.decks[size_t(gy) * size_t(gw) + size_t(gx)] != 0;
            places.push_back({mo.pos[0], mo.pos[2]});
        }
        const float hx = float(full.width) * full.zoom * 0.5f;
        const float hz = float(full.height) * full.zoom * 0.5f;
        const float fhx = float(nm.g.width) * nm.g.zoom * 0.5f;
        const float fhz = float(nm.g.height) * nm.g.zoom * 0.5f;
        std::vector<std::pair<float, float>> copyAt;
        for (const size_t k : nearring::backdropOf(nm.map, name, fieldModels, fhx, fhz,
                                                   usAt, -hx - mx, -hz - mz, hx - mx,
                                                   hz - mz))
            copyAt.push_back(places[k]);
        if (copyAt.empty()) return;
        const std::vector<uint8_t> floor =
            nearring::copyFloorOf(nm.g, nm.walk, nm.w.waterKnown, nm.w.waterLevel, copyAt);
        if (floor.empty()) return;
        nm.floorProps = nearring::onFloor(nm.g, floor, places);
        if (nm.onCopy) return;  // 3.0.27-beta.19: placed onto us - our floor, as laid
        levelled[which] = nearring::levelFloor(nm.g, floor);
    });
    for (size_t k = 0; k < nearMaps.size(); ++k) {
        if (!levelled[k]) continue;
        townFloors += levelled[k];
        townFloorsWhere += (townFloorsWhere.empty() ? "" : ", ") + nearMaps[k].map + " " +
                           std::to_string(levelled[k]) + " cells, " +
                           std::to_string(nearMaps[k].floorProps.size()) + " props";
    }
    if (townFloors)
        LOG_INFO("near ring: %s - the fields' painted copies of it: their sunken floors "
                 "levelled with the field round them ([view3d] real_towns): %s",
                 name.c_str(), townFloorsWhere.c_str());
}

// 3.0.24-beta.62: our filler healed and handed to the ring - a lid over the game's black (the near ring alone keeps the
// game's ground), the seam eased to it
void MapWorld::OwnMaking::healOurs(Merging& merging) {
    merging.ours = full;
    merging.ourFiller.water = w.waterKnown;
    merging.ourFiller.waterLevel = w.waterLevel;
    merging.ourFiller.pits = &own->pits;  // 3.0.27-beta.48
    merging.ourFiller.outside = &own->outside;  // 3.0.27-beta.49
    // 3.0.24-beta.86: the ring alone - the game's faces there left out in the 3D view (Renderer::dropBand): the lid at
    // the ground's own height, no ridge over the black.
    // 3.0.25-beta.30 (hugel's rim: «Своя земля» on, a white strip 4.5 over the sea along its east edge, a black band
    // under it - the lid at the filler's 2.8, our walls from the bed up to it): with our own ground likewise - its
    // faces over the band left out (healOurBand)
    healedOurs = nearring::healOurBand(full, merging.ours, merging.ourFiller, merging.oursHealed, own->fillerTextures);
    if (!merging.copyFloor.empty()) {  // 3.0.24-beta.160: the copy's floor levelled in the ring's
        nearring::unsplit(merging.ours, merging.floorSurfaces);
        const size_t made = nearring::levelFloor(merging.ours, merging.copyFloor);
        merging.oursHealed.resize(merging.copyFloor.size(), 0);
        for (size_t c = 0; c < merging.copyFloor.size(); ++c) merging.oursHealed[c] |= merging.copyFloor[c];
        LOG_INFO("near ring: %s - its painted copy of the town's sunken floor levelled with "
                 "the field round it in the 3D view: %zu cells (the ring's), %zu of its props "
                 "on it hidden with the copy ([view3d] real_towns)",
                 name.c_str(), made, merging.floorProps);
    }
    own->bandCells = merging.oursHealed;  // .25-beta.30: the band's water with our own ground too
}

// 3.0.24-beta.79 (the owner 29.11 on gef_fild07: «стыки между картами ... некрасиво», idea 1): the neighbours' borders
// by the seams - the makers' ledges, trenches and ridges no one walks on - eased to the ground across (ours as it is,
// two neighbours to their middle); their models there moved with their ground ([view3d] ease_seams)
void MapWorld::OwnMaking::easeBorders(Merging& merging) {
    reading.goOn();
    std::vector<nearring::Border> borders(nearMaps.size());
    parallel::all(run, nearMaps.size(), [&](size_t k) {
        NearMap& nm = nearMaps[k];
        nearring::Border& b = borders[k];
        b.g = &nm.g;
        b.lift = nm.lift;
        nearring::firstCellOf(full, {&nm.g, nm.dx, nm.dz, nm.lift}, b.x0, b.y0);
        b.walk = nm.walk;
        b.water = nm.world && nm.w.waterKnown;
        b.waterLevel = nm.w.waterLevel;
        b.waves = nm.w.waveHeight;  // 3.0.27-beta.48
        nm.makers = ringslopes::heightsOf(nm.g);  // 3.0.27-beta.54: before the first ease
        for (const rsw::Model& mo : nm.w.models) nm.madeY.push_back(mo.pos[1]);
    });
    const size_t eased = nearring::softenBorders(merging.ours, borders, run);
    size_t modelsMoved = 0;
    for (size_t k = 0; k < nearMaps.size(); ++k) {
        NearMap& nm = nearMaps[k];
        const std::vector<float>& mv = borders[k].moved;
        if (!nm.world || mv.empty()) continue;
        for (rsw::Model& mo : nm.w.models) {
            const float fx = mo.pos[0] / nm.g.zoom + float(nm.g.width) / 2.0f;
            const float fy = mo.pos[2] / nm.g.zoom + float(nm.g.height) / 2.0f;
            const int cx = int(std::floor(fx)), cy = int(std::floor(fy));
            if (cx < 0 || cy < 0 || cx >= nm.g.width || cy >= nm.g.height) continue;
            const float d = mv[size_t(cy) * size_t(nm.g.width) + size_t(cx)];
            if (d == 0.0f) continue;
            mo.pos[1] += d;  // down along +y, with its ground
            ++modelsMoved;
        }
    }
    if (eased)
        LOG_INFO("near ring: %s - the neighbours' borders by the seams eased: %zu cells, "
                 "%zu of their models moved with them",
                 name.c_str(), eased, modelsMoved);
}

void MapWorld::OwnMaking::mergeMaps(Merging& merging) {
    // 3.0.24-beta.76 (R-3YAQNJ «потрібно заповнити порожнини»): the gaps of nothing between the maps' ground filled
    // across (not in a map hung in the sky)
    for (const NearMap& nm : nearMaps) merging.keepOpen.push_back(nearring::hungGround(nm.g) ? 1 : 0);
    parallel::all(run, nearMaps.size() + 1, [&](size_t k) {
        if (k == nearMaps.size()) {
            merging.oursLeft = nearring::leftFiller(merging.ours, merging.ourFiller);
            return;
        }
        NearMap& nm = nearMaps[k];
        // 3.0.27-beta.48 (the census of 176 rings: on 26 the neighbours' filler past its lids black, on 7 nothing drawn
        // over ours under a neighbour's rectangle): the land's (a map hung in the sky as it is)
        if (merging.keepOpen[k]) return;
        outskirts::Options theirs;
        theirs.water = nm.world && nm.w.waterKnown;
        theirs.waterLevel = nm.w.waterLevel;
        theirs.pits = &nm.pits;
        nm.left = nearring::leftFiller(nm.g, theirs);
    });
    std::vector<nearring::Piece> pieces;
    for (size_t k = 0; k < nearMaps.size(); ++k) {
        NearMap& nm = nearMaps[k];
        pieces.push_back({&nm.g, nm.dx, nm.dz, nm.lift});
        pieces.back().light = &nm.light;
        pieces.back().left = nm.left.empty() ? nullptr : &nm.left;
        pieces.back().pits = nm.pits.empty() ? nullptr : &nm.pits;  // 3.0.27-beta.49
    }
    reading.goOn();
    merged = std::make_unique<nearring::Merged>(
        nearring::merge(merging.ours, pieces, &merging.oursHealed, &full,
                        merging.oursLeft.empty() ? nullptr : &merging.oursLeft, &own->pits, run));
    // each neighbour's water, lifted
    for (const NearMap& nm : nearMaps) {
        merging.levels.push_back(nm.world && nm.w.waterKnown && nm.w.waterType != 4
                                     ? nm.w.waterLevel + nm.lift : std::nanf(""));
        merging.pieceWaters.push_back({merging.levels.back(), nm.w.waveHeight});
    }
    // 3.0.27-beta.43: the cells the maps' waters lie on, before any easing
    merging.ourWaters = {w.waterKnown && w.waterType != 4 ? w.waterLevel : std::nanf(""), w.waveHeight};
    merging.wetBefore = ringwater::wetCells(*merged, merging.pieceWaters, merging.ourWaters);
    reading.goOn();
    merging.beds = nearring::bedCorners(*merged, merging.levels);  // .59: too
}

// 3.0.27-beta.19 (the owner 17.12 «похоже там какаято проблема с высотами и склейкой»: over gef_fild07 long straight
// cliffs where two neighbours meet, gef_fild06|08 by y 336): their seams eased to the middle of them before ours is
// stitched ([view3d] ease_seams) - their water kept, a map hung in the sky left as it is; their models moved with them
void MapWorld::OwnMaking::easeBetween(Merging& merging) {
    merging.betweenMoved.assign(merged->g.cells.size(), 0.0f);
    const size_t between = nearring::easeBetween(*merged, nearring::kBetween, merging.levels,
                                                 merging.keepOpen, &merging.betweenMoved);
    if (between)
        LOG_INFO("near ring: %s - the seams between the neighbours eased to the middle "
                 "of them: %zu corners ([view3d] ease_seams)", name.c_str(), between);
    else
        merging.betweenMoved.clear();
}

void MapWorld::OwnMaking::fillGaps(Merging& merging) {
    // 3.0.24-beta.87 (R-B5URTU's left): a gap between two waters gets their water too - the surface over a cell of the
    // merged grid: ours' or the neighbour's whose it is, where wet
    const nearring::Merged& mg = *merged;
    const auto mergedWater = [&](int x, int y) {
        const float none = std::nanf("");
        if (x < 0 || y < 0 || x >= mg.g.width || y >= mg.g.height) return none;
        const gnd::Cell& c = mg.g.cells[size_t(y) * size_t(mg.g.width) + size_t(x)];
        if (c.top < 0) return none;
        float level = none;
        if (x >= mg.ox && y >= mg.oy && x < mg.ox + mg.ourWidth && y < mg.oy + mg.ourHeight) {
            if (w.waterKnown && w.waterType != 4) level = w.waterLevel;
        } else {
            for (size_t k = 0; k < mg.rects.size() && k < nearMaps.size(); ++k) {
                const nearring::Merged::Rect& r = mg.rects[k];
                if (x < r.x0 || y < r.y0 || x >= r.x1 || y >= r.y1) continue;
                const NearMap& nm = nearMaps[k];
                if (nm.world && nm.w.waterKnown && nm.w.waterType != 4)
                    level = nm.w.waterLevel + nm.lift;
                break;
            }
        }
        if (!std::isfinite(level)) return none;
        for (const float v : c.h)
            if (v > level) return level;  // up is -y: a corner under it
        return none;
    };
    reading.goOn();
    const size_t gaps = nearring::fillGaps(*merged, nearring::kGapFill, merging.keepOpen, mergedWater);
    if (gaps)
        LOG_INFO("near ring: %s - %zu cells of nothing between the maps' ground filled across", name.c_str(), gaps);
    if (const size_t bare = nearring::openBare(*merged, merging.keepOpen))  // 3.0.27-beta.47
        LOG_INFO("near ring: %s - %zu cells of the neighbours' with no ground by their outer "
                 "edges and of the makers' filler past the lids: the land past them goes on "
                 "into those",
                 name.c_str(), bare);
}

// 3.0.27-beta.8 ([view3d] seams_by_portals): our seam meets the neighbours' walked land (their painted border under
// ours) - eased wider with ease_seams, their models with it
// 3.0.27-beta.42 (R-B5FYPU): a neighbour placed by its bridge as placed - stitched, its bank sank into our river from
// our edge (the bridge's end over the water again);
// 3.0.27-beta.44: but its bed under its water, met by ours
void MapWorld::OwnMaking::stitchSeams(Merging& merging) {
    std::vector<uint8_t> heldByBridge;
    for (const NearMap& nm : nearMaps) heldByBridge.push_back(nm.byBridge ? 1 : 0);
    if (set.seamsByPortals && set.easeSeams)
        nearring::stitch(*merged, nearring::kStitchLanding, &stitchMoved, &heldByBridge,
                         &merging.levels, &merging.beds);
    else  // 3.0.27-beta.54: its changes told with ease_seams - the models with their ground
        nearring::stitch(*merged, nearring::kStitch, set.easeSeams ? &stitchMoved : nullptr,
                         &heldByBridge, &merging.levels, &merging.beds);
}

// 3.0.27-beta.54 (TestHD 22.12, Geffen's west gate in winter: a bare green wall 55 high where the makers' plateau is
// flat - the eases' own, 39858 such cells over 180 rings; houses by the seams on ground turned under them): spread over
// the ground round them
void MapWorld::OwnMaking::spreadSlopes(Merging& merging) {
    const ULONGLONG slopesFrom = GetTickCount64();
    std::vector<ringslopes::Piece> slopes(nearMaps.size());
    std::vector<size_t> housesOf(nearMaps.size(), 0);
    for (size_t k = 0; k < nearMaps.size(); ++k)
        if (!nearMaps[k].byBridge && !merging.keepOpen[k] && nearMaps[k].world)
            readNearFiles(nearMaps[k].w.models);
    parallel::all(run, nearMaps.size(), [&](size_t k) {
        NearMap& nm = nearMaps[k];
        ringslopes::Piece& p = slopes[k];
        p.makers = &nm.makers, p.width = nm.g.width, p.height = nm.g.height;
        nearring::firstCellOf(full, {&nm.g, nm.dx, nm.dz, nm.lift}, p.x0, p.y0);
        p.x0 += merged->ox, p.y0 += merged->oy;
        p.level = merging.levels[k];
        p.held = nm.byBridge || merging.keepOpen[k];
        if (p.held || !nm.world) return;
        for (const rsw::Model& mo : nm.w.models) {
            const auto f = nearFiles.find(lower(mo.file));  // (none added meanwhile)
            float foot[4];
            if (f == nearFiles.end() || f->second->faces.empty() || !ringslopes::houseFoot(mo, *f->second, foot))
                continue;
            ringslopes::houseCells(nm.g, foot, nm.houses);
            ++housesOf[k];
        }
        p.houses = nm.houses.empty() ? nullptr : &nm.houses;
    });
    const size_t houses = std::accumulate(housesOf.begin(), housesOf.end(), size_t(0));
    const ringslopes::Told told = ringslopes::spread(*merged, slopes, &stitchMoved, run);
    LOG_INFO("near ring: %s - the walls the seams' ease made spread over the ground round "
             "them: %zu cells as steep, %zu under the neighbours' %zu houses turned by it "
             "- %zu corners moved, %llu ms ([view3d] ease_seams)",
             name.c_str(), told.steep, told.turned, houses, told.corners,
             static_cast<unsigned long long>(GetTickCount64() - slopesFrom));
}

// 3.0.27-beta.43 (TestHD 22.12 from pay_fild01 across the river by Payon's bridge: a black strip and a dry pebble bed;
// the census of the 74 rings: 7 thousand edges where a water hung over lower ground or two of them met in a step): the
// ring's waters as one, over the ground as it lies now - ours' level at our edge, the higher's between two
void MapWorld::OwnMaking::pourWaters(Merging& merging) {
    reading.goOn();
    ringWaters = ringwater::over(*merged, merging.wetBefore, merging.pieceWaters, merging.ourWaters);
    if (ringWaters.flooded || ringWaters.dried || ringWaters.fallen)
        LOG_INFO("near ring: %s - the neighbours' waters over the eased ground: let in over "
                 "%zu cells dry in their maps, none over %zu raised out of them, none on %zu "
                 "fallen with their ground down a chasm's side",
                 name.c_str(), ringWaters.flooded, ringWaters.dried, ringWaters.fallen);
    // 3.0.27-beta.25 (moc_fild12 on TestHD 17.12: a black slit along its south crest): a neighbour's filler under its
    // water - its sea's floor - stitched up out of it painted as the land beside it
    const size_t risen = nearring::paintRisenFiller(*merged, merging.levels, ringWaters.surface);
    if (risen)
        LOG_INFO("near ring: %s - %zu cells of the neighbours' black filler under their water "
                 "raised out of it by the seams: the land's picture beside them",
                 name.c_str(), risen);
    // 3.0.27-beta.49: our ground's picture on into the neighbours' chasms, fading out
    if (const size_t mouths = nearring::lightMouths(*merged, ringWaters.surface))
        LOG_INFO("near ring: %s - our ground goes on into the neighbours' chasms, fading out "
                 "in their black: %zu cells",
                 name.c_str(), mouths);
}

// 3.0.27-beta.61 (TestHD 24.12, gef_fild04 looking east: soot on a hillside between mjolnir_02 and mjolnir_06): their
// gorges' black as far as the ring has the gorges
void MapWorld::OwnMaking::lightenGorges() {
    const ULONGLONG blackFrom = GetTickCount64();
    std::vector<ringblack::Piece> gorges(nearMaps.size());
    std::vector<std::vector<uint8_t>> kinds(nearMaps.size());
    parallel::all(run, nearMaps.size(), [&](size_t k) {
        const NearMap& nm = nearMaps[k];
        ringblack::Piece& p = gorges[k];
        kinds[k] = ringblack::kindsOf(nm.g, nm.pits);
        p.makers = &nm.makers, p.kinds = &kinds[k];
        p.width = nm.g.width, p.height = nm.g.height, p.lift = nm.lift;
        nearring::firstCellOf(full, {&nm.g, nm.dx, nm.dz, nm.lift}, p.x0, p.y0);
        p.x0 += merged->ox, p.y0 += merged->oy;
    });
    const ringblack::Told told = ringblack::lighten(*merged, gorges, ringWaters.surface);
    if (told.lightened || told.raised || told.ends)
        LOG_INFO("near ring: %s - the makers' black of the neighbours' gorges the ring "
                 "has shallower: %zu cells lighter, %zu of their chasms raised beside "
                 "lit ground given its picture; %zu of the dim ends of their maps lit; "
                 "%llu ms",
                 name.c_str(), told.lightened, told.raised, told.ends,
                 static_cast<unsigned long long>(GetTickCount64() - blackFrom));
}

// 3.0.27-beta.64 (F157, hu_fild03 towards Hugel): what each map's makers would have laid past its edge - into the gaps
// filled between them here, for the soft rims over the next map and the land further on; the ring's cells have their
// pictures from here on
void MapWorld::OwnMaking::layPast() {
    reading.goOn();
    const ULONGLONG pastFrom = GetTickCount64();
    nearring::layPast(*merged, own->fillerCells, run);
    const ULONGLONG gapsFrom = GetTickCount64();
    const gappictures::Told told = gappictures::paint(*merged, seed);
    LOG_INFO("near ring: %s - each map's ground laid on past its edge as its makers lay it "
             "(%llu ms), into %zu cells between them (%zu pictures over others, %llu ms)",
             name.c_str(), static_cast<unsigned long long>(gapsFrom - pastFrom), told.cells,
             told.over, static_cast<unsigned long long>(GetTickCount64() - gapsFrom));
}

// 3.0.27-beta.32 (TestHD 18.12 on .31: from gef_fild13 a straight black line along gef_fild09's north edge east of
// Geffen - the next map gef_fild00's lake 20.6 over gef_fild09's beside it, each lifted to ours on its own): a next map
// whose water meets the ring's laid at that water's level, its ground with it
void MapWorld::OwnMaking::liftNext(Placing& placing, Merging& merging) {
    reading.goOn();
    // 3.0.27-beta.58 (louyang looking west: gon_fild01's water 52 over the sea past lou_fild01, a box standing in it):
    // one that meets none of the ring's by the sea past its maps (nearring::seaMeetLift)
    std::vector<nearring::Box> seaMaps;
    std::vector<float> seaLevels;
    seaMaps.push_back({{merged->ox, merged->oy, merged->ox + full.width, merged->oy + full.height}, ourSea});
    seaLevels.push_back(w.waterLevel);
    for (size_t k = 0; k < merged->rects.size() && k < nearMaps.size(); ++k) {
        if (merged->hung[k]) continue;  // over the land and the sea, not in their place
        seaMaps.push_back({merged->rects[k], nearMaps[k].sea});
        seaLevels.push_back(nearMaps[k].w.waterLevel + nearMaps[k].lift);
    }
    std::vector<nearring::Merged::Rect> nextRects;  // where the next maps lie
    for (const FarMap& fm : farMaps) {
        int fx = 0, fy = 0;
        nearring::firstCellOf(full, {&fm.g, fm.dx, fm.dz, 0.0f}, fx, fy);
        fx += merged->ox, fy += merged->oy;
        nextRects.push_back({fx, fy, fx + fm.g.width, fy + fm.g.height});
    }
    const auto seaAt = [&](int x, int y) {
        const float painted = paintedSea(x, y);  // 3.0.27-beta.59
        x += merged->ox, y += merged->oy;
        for (const nearring::Merged::Rect& r : nextRects)
            if (x >= r.x0 && x < r.x1 && y >= r.y0 && y < r.y1) return std::nanf("");
        return merged->covers(x, y) ? std::nanf("")
                                    : nearring::holeSeaLevel(seaMaps, seaLevels, x, y, painted, placing.ourSurface);
    };
    std::string metHow;
    std::vector<seamlift::Body> bodies;  // 3.0.27-beta.59: the ring's as laid, and them
    for (const NearMap& nm : nearMaps) bodies.push_back(bodyOf(nm, true, false));
    for (FarMap& fm : farMaps) {
        bodies.push_back(bodyOf(fm, false, true));
        if (!fm.world || !fm.w.waterKnown || fm.w.waterType == 4) continue;
        nearring::Piece np{&fm.g, fm.dx, fm.dz, fm.lift};
        np.water = true, np.waterLevel = fm.w.waterLevel;
        size_t meets = 0;
        int by = -2;
        float lift = nearring::waterMeetLift(*merged, merging.ours, np, merging.levels, placing.ourSurface,
                                             nearring::kWaterMeets, &meets, &by);
        if (!std::isfinite(lift)) by = -2, lift = nearring::seaMeetLift(full, np, seaAt, &meets);
        if (!std::isfinite(lift)) continue;
        const bool there = std::fabs(lift - fm.lift) <= 0.5f;
        bodies.back().held = true, bodies.back().lift = there ? fm.lift : lift;
        if (there) continue;
        char line[192];
        std::snprintf(line, sizeof line, "%s%s %+.1f -> %+.1f (by %s, %zu cells)",
                      metHow.empty() ? "" : ", ", fm.map.c_str(), double(fm.lift),
                      double(lift),
                      by >= 0 && size_t(by) < nearMaps.size() ? nearMaps[size_t(by)].map.c_str()
                      : by == -1                              ? "ours"
                                                              : "the sea",
                      meets);
        metHow += line;
        fm.lift = lift;
    }
    if (!metHow.empty())
        LOG_INFO("near ring: %s - the next maps' water laid at that it meets: %s", name.c_str(), metHow.c_str());
    // 3.0.27-beta.59 (F128): the others by their portals and seams, round the ring and those as they are, their rivers
    // and lakes that end by the sea one water with it
    if (set.seamsByPortals) {
        const std::vector<float> lifts = seamlift::lay(
            name, full, nearring::hungGround(full), placing.ourSurface, bodies, reading.kept.warps, seaAt);
        for (size_t k = 0; k < farMaps.size() && nearMaps.size() + k < lifts.size(); ++k)
            farMaps[k].lift = lifts[nearMaps.size() + k];
        const std::string liftsHow = howLifted(bodies, lifts);
        if (!liftsHow.empty())
            LOG_INFO("near ring: %s - the next maps at the heights their portals and their "
                     "seams ask for (core/seam_lifts): %s",
                     name.c_str(), liftsHow.c_str());
    }
}

// 3.0.24-beta.80 (idea 6): the next maps on our grid - eased by their edges against nothing, whole up to the ring's own
// land and ours
void MapWorld::OwnMaking::colourNext() {
    // 3.0.24-beta.92 (the desktop check 29.11: past the ring one flat lime to the horizon): their pictures' mean
    // colours - each read once (Kept::farLooks, for the maps after)
    // 3.0.27-beta.58 (TestHD 23.12: purple patches on the far hills round Ayothaya, Gonryun's edge): as the game keys
    // them, their see-through part no colour of theirs - and a cell of it alone no ground of their map: the land's
    farMeans.resize(farMaps.size());
    size_t meansRead = 0, meansUsed = 0, clear = 0;
    std::vector<std::vector<uint8_t>> usedOf(farMaps.size());  // their pictures seen
    std::vector<const std::string*> unread;
    std::set<std::string> asked;
    for (size_t k = 0; k < farMaps.size(); ++k) {
        const gnd::Ground& fg = farMaps[k].g;
        std::vector<uint8_t>& used = usedOf[k];
        used.assign(fg.textures.size(), 0);
        for (const gnd::Cell& c : fg.cells)
            if (c.top >= 0 && size_t(c.top) < fg.surfaces.size()) {
                const int tex = fg.surfaces[size_t(c.top)].texture;
                if (tex >= 0 && size_t(tex) < used.size()) used[size_t(tex)] = 1;
            }
        for (size_t tex = 0; tex < used.size(); ++tex) {
            if (!used[tex]) continue;
            const std::string key = lower(fg.textures[tex]);
            if (!reading.kept.farLooks.count(key) && asked.insert(key).second)
                unread.push_back(&fg.textures[tex]);
        }
    }
    meansRead = unread.size();
    std::vector<fartiles::Look> freshLooks(unread.size());
    parallel::all(run, unread.size(), [&](size_t k) {
        const OwnGround::Picture pic = reading.picture(*unread[k], true, false);
        if (!pic.levels.empty())
            freshLooks[k] = fartiles::lookOf(pic.levels[0], pic.width, pic.height);
    });
    for (size_t k = 0; k < unread.size(); ++k)
        reading.kept.farLooks.emplace(lower(*unread[k]), freshLooks[k]);
    for (size_t k = 0; k < farMaps.size(); ++k) {
        const gnd::Ground& fg = farMaps[k].g;
        const std::vector<uint8_t>& used = usedOf[k];
        farMeans[k].assign(fg.textures.size() * 3, -1.0f);
        std::vector<fartiles::Look> looks(fg.textures.size());
        for (size_t tex = 0; tex < used.size(); ++tex) {
            if (!used[tex]) continue;
            looks[tex] = reading.kept.farLooks[lower(fg.textures[tex])];
            for (int ch = 0; ch < 3; ++ch)
                farMeans[k][tex * 3 + size_t(ch)] = looks[tex].mean[size_t(ch)];
            ++meansUsed;
        }
        const std::vector<uint8_t> none = fartiles::clearCells(fg, looks);
        if (none.empty()) continue;
        std::vector<uint8_t>& left = farMaps[k].left;
        left.resize(none.size(), 0);
        for (size_t i = 0; i < none.size(); ++i)
            if (none[i]) left[i] = 1, ++clear;
    }
    LOG_INFO("near ring: %s - the next maps' own colours from %zu pictures (%zu read "
             "now), %zu of their cells see-through: the land's",
             name.c_str(), meansUsed, meansRead, clear);
    for (size_t k = 0; k < farMaps.size(); ++k) {
        const FarMap& fm = farMaps[k];
        nearring::Piece fp{&fm.g, fm.dx, fm.dz, fm.lift};
        fp.means = &farMeans[k];
        // 3.0.24-beta.83: their own water (lava none) - the outskirts' bed dark under it
        fp.water = fm.world && fm.w.waterKnown && fm.w.waterType != 4;
        fp.waterLevel = fm.w.waterLevel;
        fp.sea = fp.water && nearring::seaMap(fm.g, fm.w.waterLevel);  // 3.0.27-beta.58
        fp.left = fm.left.empty() ? nullptr : &fm.left;  // 3.0.27-beta.48
        farPieces.push_back(fp);
    }
}

const rsm::Model* MapWorld::OwnMaking::nearFileOf(const rsw::Model& mo) {
    std::unique_ptr<rsm::Model>& f = nearFiles[lower(mo.file)];
    if (!f) {
        f = std::make_unique<rsm::Model>();
        reading.readModel(mo.file, *f);
    }
    return f->faces.empty() ? nullptr : f.get();
}

// 3.0.27-beta.70 (F167): those of a map's models not read yet at once, by the helpers
void MapWorld::OwnMaking::readNearFiles(const std::vector<rsw::Model>& models) {
    std::vector<std::pair<const std::string*, rsm::Model*>> fresh;
    for (const rsw::Model& mo : models) {
        std::unique_ptr<rsm::Model>& f = nearFiles[lower(mo.file)];
        if (!f) f = std::make_unique<rsm::Model>(), fresh.push_back({&mo.file, f.get()});
    }
    parallel::all(run, fresh.size(),
                  [&](size_t k) { reading.readModel(*fresh[k].first, *fresh[k].second); });
}

// the world map painting's open sea at a ground cell of ours, 0 none or unwanted - 3.0.27-beta.54: its share there, its
// coast smooth (before: the painting's cells as they are - a stair of upright walls down to the sea's bed)
float MapWorld::OwnMaking::paintedSea(int x, int y) const {
    if (!ourTile.known || !w.waterKnown || !set.worldSea || !(ourTile.w > 0.0f) || !(ourTile.h > 0.0f))
        return 0.0f;
    return worldmap::openSea(ourTile.l + float(x) / float(full.width) * ourTile.w,
                             ourTile.t + ourTile.h -  // the sheet's y down: south
                                 float(y) / float(full.height) * ourTile.h);
}

}  // namespace uagfx::gpu
