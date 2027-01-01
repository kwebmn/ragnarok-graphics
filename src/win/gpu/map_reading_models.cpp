#include "win/gpu/map_reading.hpp"

#include <algorithm>
#include <cmath>
#include <set>

#include "core/outdoors.hpp"
#include "core/real_horizon_mesh.hpp"
#include "core/ring_spans.hpp"
#include "core/text.hpp"
#include "win/log.hpp"

// The neighbours' models after ours (3.0.24-beta.61): which of theirs stand there, how high, one mesh with ours
namespace uagfx::gpu {

using text::lower;

namespace {

constexpr float kSeamCopy = 200.0f;

using Places = std::map<std::string, std::vector<std::pair<float, float>>>;  // by the file

}  // namespace

// what their maps share
struct MapWorld::OwnMaking::TheirModels {
    std::map<std::string, int> textureAt;
    // 3.0.24-beta.71 (R-R5PM44 «тут стык двойная стена ... и таких мест много»): a field keeps by its edge a copy of
    // the town's wall it borders (the game's backdrop seen from the field) - with the town drawn too there stood two
    // walls; a neighbour's model of a file of ours within kSeamCopy of our place left out (the far horizon's R-GD27VW
    // leaves them all out there)
    std::set<std::string> ourFiles;
    // 3.0.24-beta.85 (R-B5URTU «мост поломаный»): our places of each file - a neighbour's copy going on from one of
    // them end to end kept (nearring::seamGoesOn)
    Places ourAt;
    std::map<std::string, std::vector<float>> ourY;  // 3.0.24-beta.103: each place's height
    Places ourPlaces;  // 3.0.27-beta.43: ours alone (the spans going on join ourAt)
    // 3.0.27-beta.19: our models left out for a town by us (its painted copy, the props on its floor) by their files -
    // its own over ours kept where they stood (nearring::twinAt)
    Places ourHidden;
    float ourHalfX = 0.0f, ourHalfZ = 0.0f;
    bool fieldOfOurs = false;
    // counted for the log
    size_t seamGoingOn = 0;
    size_t spansOverOurs = 0;  // 3.0.27-beta.41: of them wholly over our map, by its rule
    size_t theirOwn = 0;       // 3.0.27-beta.43: of a file of ours, yet no copy (nearring::copyOfOurs)
    size_t seamCopies = 0, backdropLeft = 0;
    size_t overOurs = 0;                  // 3.0.27-beta.8: over ours or another's cells (seams_by_portals)
    size_t byOwnPieces = 0;               // 3.0.27-beta.20: of them a town's by the field's own pieces kept
    size_t stitchedModels = 0;            // 3.0.27-beta.8: moved with the stitched ground
    size_t leaning = 0;                   // .56: of them
    size_t grownOut = 0, grownBack = 0;   // .68: with the tree they grow on
    size_t spansDown = 0, pastPosts = 0;  // .68: cut by the seam
    struct Theirs {
        const NearMap* nm;
        std::vector<rsw::Model> keep;
        std::vector<const rsm::Model*> files;
        std::vector<std::string> names;
        terrain::Mesh placed;
    };
    std::vector<Theirs> theirsKept;
};

// one map's
struct MapWorld::OwnMaking::OneMaps {
    explicit OneMaps(const NearMap& its) : nm(its) {}
    const NearMap& nm;
    float mx = 0, mz = 0;  // its middle from ours
    bool theirField = false, townByOurField = false, fieldByOurTown = false;
    std::vector<size_t> copies;  // its models by the seam of files of ours
    std::vector<char> leftOut;
    // 3.0.24-beta.103 (the owner's frame: payon's south bridge in two halves, the neighbour's lower): a copy kept at
    // the height of ours it goes on from (its lift and ease undone)
    std::map<size_t, float> keptY;
    std::vector<size_t> handed;  // 3.0.27-beta.41: wholly over ours - by the rule for those (overCells)
    std::vector<char> handedOver;
    std::vector<std::pair<float, float>> painted;  // 3.0.27-beta.43: its painted copy's places
    bool madeKnown = false;
    ringstands::Place place;
    std::vector<rsw::Model> made;  // as their file has them, before any ease
    std::vector<char> byPlace;     // .68: left out by its place alone
    std::vector<int32_t> grown;    // .68: those back with the tree they grow on: what that is
    // those of them there are files of: their numbers, their files, which are kept
    std::vector<size_t> which;
    std::vector<const rsm::Model*> with;
    std::vector<uint8_t> keeps;
    std::vector<int32_t> on;  // .68: `grown` by their places in `which`
    std::vector<ringstands::Change> theirChange;
};

void MapWorld::OwnMaking::placeTheirModels() {
    own->nearModelsFrom = own->models.chunks.size();  // 3.0.24-beta.62: theirs after ours
    if (!merged) return;
    TheirModels all;
    noteOurs(all);
    for (const NearMap& nm : nearMaps) {
        if (!nm.world) continue;
        readNearFiles(nm.w.models);
        OneMaps of(nm);
        copiesBySeam(all, of);
        spansGoingOn(all, of);
        paintedCopies(all, of);
        theirOwnBack(all, of);
        standAsMade(of);
        overCells(all, of);
        grownWithTrees(all, of);
        chooseShown(all, of);
        standOnRing(all, of);
        keepModels(all, of);
    }
    joinModels(all);
    tellModels(all);
}

void MapWorld::OwnMaking::noteOurs(TheirModels& all) {
    for (size_t t = 0; t < modelTextureNames.size(); ++t)
        all.textureAt.emplace(lower(modelTextureNames[t]), int(t));
    for (size_t i = 0; i < w.models.size(); ++i)
        if (!ownLeftOut[i]) all.ourFiles.insert(lower(w.models[i].file));  // .159: the shown ones
    for (size_t i = 0; i < w.models.size(); ++i) {
        const rsw::Model& mo = w.models[i];
        if (ownLeftOut[i]) continue;  // 3.0.24-beta.159
        all.ourAt[lower(mo.file)].push_back({mo.pos[0], mo.pos[2]});
        all.ourY[lower(mo.file)].push_back(mo.pos[1]);
    }
    all.ourPlaces = all.ourAt;
    all.ourHalfX = float(full.width) * full.zoom * 0.5f;
    all.ourHalfZ = float(full.height) * full.zoom * 0.5f;
    all.fieldOfOurs = fieldMap(name);
    for (size_t i = 0; i < w.models.size() && i < ownLeftOut.size(); ++i)
        if (ownLeftOut[i])
            all.ourHidden[nearring::fileKey(w.models[i].file)].push_back(
                {w.models[i].pos[0], w.models[i].pos[2]});
}

// 3.0.24-beta.72: a town's structures by the seam of files of ours its copies (seamCopy - a field's trees stay);
// 3.0.24-beta.85: but those going on from ours end to end kept, one after another (a bridge's spans: the second goes on
// from the first)
// 3.0.24-beta.159 ([view3d] real_towns): a town beside a field of ours - our copy of it left out above, the town's own
// stay but where ours by it are still shown (a bridge)
void MapWorld::OwnMaking::copiesBySeam(TheirModels& all, OneMaps& of) {
    const NearMap& nm = of.nm;
    nearring::offsetOf(full, {&nm.g, nm.dx, nm.dz, nm.lift}, of.mx, of.mz);
    of.theirField = fieldMap(nm.map);
    of.townByOurField = set.realTowns && all.fieldOfOurs && realhz::landmark(nm.map);
    std::set<std::string> nearOurs;
    if (of.townByOurField) {
        const float thx = float(nm.g.width) * nm.g.zoom * 0.5f;
        const float thz = float(nm.g.height) * nm.g.zoom * 0.5f;
        for (size_t i = 0; i < w.models.size(); ++i) {
            const rsw::Model& mo = w.models[i];
            if (!ownLeftOut[i] && nearring::fromBox(mo.pos[0], mo.pos[2], of.mx - thx, of.mz - thz,
                                                    of.mx + thx, of.mz + thz) <=
                                      nearring::kBackdropReach)
                nearOurs.insert(lower(mo.file));
        }
    }
    const std::set<std::string>& copiedFiles = of.townByOurField ? nearOurs : all.ourFiles;
    for (size_t k = 0; k < nm.w.models.size(); ++k) {
        const rsw::Model& mo = nm.w.models[k];
        const bool bySeam = std::fabs(of.mx + mo.pos[0]) < all.ourHalfX + kSeamCopy &&
                            std::fabs(of.mz + mo.pos[2]) < all.ourHalfZ + kSeamCopy;
        if (bySeam && copiedFiles.count(lower(mo.file)) && nearring::seamCopy(name, nm.map, mo.file))
            of.copies.push_back(k);
    }
    of.leftOut.assign(nm.w.models.size(), 0);
    for (const size_t k : of.copies) of.leftOut[k] = 1;
}

// a bridge's spans going on from ours, one after another
void MapWorld::OwnMaking::spansGoingOn(TheirModels& all, OneMaps& of) {
    const NearMap& nm = of.nm;
    of.handedOver.assign(nm.w.models.size(), 0);
    for (bool more = !of.copies.empty(); more;) {
        more = false;
        for (const size_t k : of.copies) {
            if (!of.leftOut[k] || of.handedOver[k]) continue;
            const rsw::Model& mo = nm.w.models[k];
            const rsm::Model* f = nearFileOf(mo);
            if (!f) continue;
            const float ex = (f->hi[0] - f->lo[0]) * std::fabs(mo.scale[0]);
            const float ez = (f->hi[2] - f->lo[2]) * std::fabs(mo.scale[2]);
            const float r = mo.rot[1] * 3.14159265f / 180.0f, c = std::cos(r), s = std::sin(r);
            // its long way turned as rsw::placeInMap turns (x' = c x + s z, z' = -s x + c z)
            const float ax = ex >= ez ? c : s, az = ex >= ez ? -s : c;
            std::vector<std::pair<float, float>>& places = all.ourAt[lower(mo.file)];
            if (!nearring::seamGoesOn(of.mx + mo.pos[0], of.mz + mo.pos[2], ax, az,
                                      std::max(ex, ez), std::min(ex, ez), places))
                continue;
            std::vector<float>& heights = all.ourY[lower(mo.file)];
            const float y = nearring::seamCopyHeight(of.mx + mo.pos[0], of.mz + mo.pos[2], places,
                                                     heights, mo.pos[1] + nm.lift);
            places.push_back({of.mx + mo.pos[0], of.mz + mo.pos[2]});
            heights.push_back(y);
            more = true;
            // 3.0.27-beta.41 (R-XAEE5X «какаято лажа с мостом»: from pay_fild01 Payon's real bridge, laid by the
            // landing rule 32 cells south of the field's own, kept as its next two spans at its height - the deck flush
            // with the grass past the gate): one wholly over our own ground no span of ours - the next still goes on
            // from it - but by the rule for the neighbour's models over our map below
            if (set.seamsByPortals && merged &&
                nearring::spanInsideOurs(of.mx + mo.pos[0], of.mz + mo.pos[2], std::max(ex, ez),
                                         all.ourHalfX, all.ourHalfZ) &&
                nearring::ownerAt(shape, full, of.mx + mo.pos[0], of.mz + mo.pos[2]) == -1) {
                of.handedOver[k] = 1;
                of.handed.push_back(k);
                ++all.spansOverOurs;
                continue;
            }
            of.keptY[k] = y - nm.lift;  // its own map's place (the ring lifts it by nm.lift)
            of.leftOut[k] = 0;
            ++all.seamGoingOn;
        }
    }
}

// 3.0.24-beta.159 (R-SC9HX6; [view3d] real_towns): from the town, the field beside it - its painted copy of us past
// kSeamCopy too (gef_fild07's row 230 off Geffen's edge), by nearring::backdropOf in the field's own world
void MapWorld::OwnMaking::paintedCopies(TheirModels& all, OneMaps& of) {
    of.fieldByOurTown = set.realTowns && realhz::landmark(name) && of.theirField;
    if (!of.fieldByOurTown) return;
    const NearMap& nm = of.nm;
    std::map<std::string, std::vector<std::pair<float, float>>> usAt;
    for (const rsw::Model& mo : w.models)
        usAt[nearring::fileKey(mo.file)].push_back({mo.pos[0] - of.mx, mo.pos[2] - of.mz});
    const int gw = nm.g.width * 2, gh = nm.g.height * 2;
    std::vector<nearring::FieldModel> fieldModels(nm.w.models.size());
    for (size_t k = 0; k < nm.w.models.size(); ++k) {
        const rsw::Model& mo = nm.w.models[k];
        nearring::FieldModel& fm = fieldModels[k];
        fm.file = mo.file, fm.x = mo.pos[0], fm.z = mo.pos[2];
        const int gx = int(std::floor(mo.pos[0] / 5.0f + float(nm.g.width)));
        const int gy = int(std::floor(mo.pos[2] / 5.0f + float(nm.g.height)));
        if (!nm.decks.empty() && gx >= 0 && gy >= 0 && gx < gw && gy < gh)
            fm.deck = nm.decks[size_t(gy) * size_t(gw) + size_t(gx)] != 0;
        if (!usAt.count(nearring::fileKey(mo.file))) continue;  // no copy: no sizes
        const rsm::Model* f = nearFileOf(mo);
        if (!f) continue;
        const float ex = (f->hi[0] - f->lo[0]) * std::fabs(mo.scale[0]);
        const float ez = (f->hi[2] - f->lo[2]) * std::fabs(mo.scale[2]);
        const float r = mo.rot[1] * 3.14159265f / 180.0f, c = std::cos(r);
        const float sn = std::sin(r);
        fm.axisX = ex >= ez ? c : sn, fm.axisZ = ex >= ez ? -sn : c;
        fm.length = std::max(ex, ez), fm.width = std::min(ex, ez);
    }
    const float fhx = float(nm.g.width) * nm.g.zoom * 0.5f;
    const float fhz = float(nm.g.height) * nm.g.zoom * 0.5f;
    for (const size_t k :
         nearring::backdropOf(nm.map, name, fieldModels, fhx, fhz, usAt, -all.ourHalfX - of.mx,
                              -all.ourHalfZ - of.mz, all.ourHalfX - of.mx, all.ourHalfZ - of.mz)) {
        of.painted.push_back({of.mx + nm.w.models[k].pos[0], of.mz + nm.w.models[k].pos[2]});
        if (!of.leftOut[k] && !of.keptY.count(k)) of.leftOut[k] = 1, ++all.backdropLeft;
    }
}

// 3.0.27-beta.43 (TestHD 22.12: from Payon pay_fild01's own gate gone from the bridge's south end, pay_gld's houses and
// fences by the seam too - Payon has some of their files 400-1650 off): with the painted copies known by themselves
// (real_towns), and between two towns, one of a file of ours alone is the neighbour's own but where ours stands
void MapWorld::OwnMaking::theirOwnBack(TheirModels& all, OneMaps& of) {
    const NearMap& nm = of.nm;
    if (of.fieldByOurTown || of.townByOurField || (!all.fieldOfOurs && !of.theirField))
        for (const size_t k : of.copies) {
            if (!of.leftOut[k] || of.handedOver[k]) continue;
            const rsw::Model& mo = nm.w.models[k];
            const auto at = all.ourPlaces.find(lower(mo.file));
            if (at != all.ourPlaces.end() && nearring::copyOfOurs(of.mx + mo.pos[0], of.mz + mo.pos[2],
                                                                  at->second, of.painted))
                continue;
            of.leftOut[k] = 0;
            ++all.theirOwn;
        }
    for (const size_t k : nm.floorProps)  // 3.0.24-beta.160: on its copy's floor levelled
        if (k < of.leftOut.size() && !of.leftOut[k] && !of.keptY.count(k)) of.leftOut[k] = 1;
    for (const size_t k : nm.onLaid)  // 3.0.27-beta.59: on its land laid on the sea's bed
        if (k < of.leftOut.size() && !of.leftOut[k] && !of.keptY.count(k)) of.leftOut[k] = 1;
}

// where they stand as their makers have them, over the ring's ground (core/ring_stands)
void MapWorld::OwnMaking::standAsMade(OneMaps& of) {
    const NearMap& nm = of.nm;
    of.madeKnown = merged && !nm.madeY.empty() && nm.madeY.size() == nm.w.models.size();
    if (!of.madeKnown) return;
    of.place.makers = &nm.makers, of.place.width = nm.g.width, of.place.height = nm.g.height;
    of.place.zoom = nm.g.zoom, of.place.lift = nm.lift, of.place.index = int(&nm - nearMaps.data());
    nearring::firstCellOf(full, {&nm.g, nm.dx, nm.dz, nm.lift}, of.place.x0, of.place.y0);
    of.place.x0 += shape.ox, of.place.y0 += shape.oy;
    if (nm.w.waterKnown && nm.w.waterType != 4) of.place.water = nm.w.waterLevel;
    of.place.surface = &ringWaters.surface;
    of.place.overOurs = set.seamsByPortals && of.townByOurField && !nm.onCopy;
    of.made = nm.w.models;
    for (size_t k = 0; k < of.made.size(); ++k) of.made[k].pos[1] = nm.madeY[k];
}

// 3.0.27-beta.8 ([view3d] seams_by_portals): its painted border past its portal lies under ours now - its models there
// (and over another's cells) left out as its ground there is; a town by our field with real_towns keeps its own over
// ours (our painted copy of it hidden: the town itself stands there). 3.0.27-beta.19 (the census: of 2248 such 1108
// more than 10 off our ground, 377 in the air - Payon's over pay_fild08, glast_01's pillars 120-170 over gef_fild06's
// edge): those where our copy of them stood (nearring::twinAt: its walls' places 30-70 off our ground) or on our ground
// alone
// 3.0.27-beta.59 (offline, the 180 rings: Prontera without its gate from prt_fild08, once laid as high as its road
// asks): a town by its portal, not onto our copy of it, keeps those over our cells by the ground there
// (core/ring_stands), and they go with ours
void MapWorld::OwnMaking::overCells(TheirModels& all, OneMaps& of) {
    of.byPlace.assign(of.leftOut.size(), 0);
    if (!set.seamsByPortals || !merged) return;
    const NearMap& nm = of.nm;
    for (const size_t k : of.handed) of.leftOut[k] = 0;  // 3.0.27-beta.41: by this rule too
    const int piece = int(&nm - nearMaps.data());
    std::vector<uint8_t> stays;
    if (of.place.overOurs) {
        std::vector<const rsm::Model*> madeFiles(of.made.size(), nullptr);
        for (size_t k = 0; k < of.made.size(); ++k) {
            const float x = of.mx + of.made[k].pos[0], z = of.mz + of.made[k].pos[2];
            const bool asked = !of.leftOut[k] && !of.keptY.count(k);
            if (asked && nearring::ownerAt(shape, full, x, z) == -1)
                madeFiles[k] = nearFileOf(of.made[k]);
        }
        stays = ringstands::overOurs(shape, of.place, of.made, madeFiles);
    }
    for (size_t k = 0; k < nm.w.models.size(); ++k) {
        if (of.leftOut[k] || of.keptY.count(k)) continue;
        const rsw::Model& mo = nm.w.models[k];
        const float x = of.mx + mo.pos[0], z = of.mz + mo.pos[2];
        const int o = nearring::ownerAt(shape, full, x, z);
        if (o == piece || o == -2) continue;
        // 3.0.27-beta.20: a town's by our own piece kept over its copy (Geffen's trees past its west wall in
        // gef_fild07's gate towers) left out
        const bool byOwn = o == -1 && of.townByOurField && nearring::nearAny(ownPieces, x, z, nearring::kOwnPiece);
        if (o == -1 && of.townByOurField && !byOwn &&
            (nearring::twinAt(all.ourHidden, nearring::fileKey(mo.file), x, z) ||
             (of.place.overOurs ? stays[k] != 0 : nearring::sitsOnOurs(shape, full, x, mo.pos[1] + nm.lift, z))))
            continue;
        of.leftOut[k] = 1;
        ++all.overOurs;
        all.byOwnPieces += byOwn;
        of.byPlace[k] = !byOwn;
    }
}

// 3.0.27-beta.68 (moc_fild02 301,265, where players stand: vines hanging in the sky): leaves and vines go with the tree
// they grow on (core/ring_stands) - out with a trunk left out, back over our cells with one that stays
void MapWorld::OwnMaking::grownWithTrees(TheirModels& all, OneMaps& of) {
    of.grown.assign(of.leftOut.size(), -1);
    if (!of.madeKnown || !std::count(of.leftOut.begin(), of.leftOut.end(), char(1))) return;
    std::vector<const rsm::Model*> madeFiles;
    for (const rsw::Model& mo : of.made) madeFiles.push_back(nearFileOf(mo));
    const ringstands::Grown got = ringstands::grownOn(
        of.place, of.made, madeFiles, std::vector<uint8_t>(of.leftOut.begin(), of.leftOut.end()));
    for (size_t k = 0; k < of.made.size(); ++k) {
        const char out = got.out[k] ? 1 : 0;
        if (out == of.leftOut[k] || of.keptY.count(k) || (of.leftOut[k] && !of.byPlace[k])) continue;
        of.leftOut[k] = out;
        all.grownOut += size_t(out);
        if (!out) of.grown[k] = got.on[k];
    }
}

// of those left the ones their map is known by from afar
void MapWorld::OwnMaking::chooseShown(TheirModels& all, OneMaps& of) {
    const NearMap& nm = of.nm;
    std::vector<realhz::Stood> stood;
    for (size_t k = 0; k < nm.w.models.size(); ++k) {
        const rsw::Model& mo = nm.w.models[k];
        if (of.leftOut[k]) {
            ++all.seamCopies;
            continue;
        }
        const rsm::Model* f = nearFileOf(mo);
        if (!f) continue;
        const float height = (f->hi[1] - f->lo[1]) * std::fabs(mo.scale[1]);
        const float width = std::max(f->hi[0] - f->lo[0], f->hi[2] - f->lo[2]) * std::fabs(mo.scale[0]);
        const float over = realhz::groundAt(nm.g, mo.pos[0], mo.pos[2]) - mo.pos[1];  // .50
        stood.push_back({mo.pos[0], mo.pos[1], mo.pos[2], height, width, over});
        of.which.push_back(k), of.with.push_back(f);
    }
    of.keeps = realhz::keptModels(stood, realhz::keepsAll(nm.map));  // .51
    of.on.assign(of.keeps.size(), -1);
}

// 3.0.27-beta.55 (Geffen's town wall sunk to its battlements from the fields round it): with the ground they stand on,
// by the ring as it lies now (core/ring_stands); .56: walls, fences, walks and slabs leaning as it does
void MapWorld::OwnMaking::standOnRing(TheirModels& all, OneMaps& of) {
    if (!of.madeKnown) return;
    const NearMap& nm = of.nm;
    std::vector<rsw::Model> shown;
    std::vector<const rsm::Model*> shownFiles;
    std::vector<float> given(of.keeps.size(), std::nanf(""));  // spans going on from ours
    for (size_t n = 0; n < of.keeps.size(); ++n) {
        shown.push_back(of.made[of.which[n]]);
        shownFiles.push_back(of.keeps[n] ? of.with[n] : nullptr);
        const auto ky = of.keptY.find(of.which[n]);
        if (ky != of.keptY.end()) given[n] = ky->second - shown.back().pos[1];
        if (of.grown[of.which[n]] < 0) continue;
        const size_t by = size_t(of.grown[of.which[n]]);
        const auto it = std::lower_bound(of.which.begin(), of.which.end(), by);
        const bool there = it != of.which.end() && *it == by;
        of.on[n] = there ? int32_t(it - of.which.begin()) : int32_t(n);
    }
    of.theirChange = ringstands::changesOf(shape, of.place, shown, shownFiles, given, of.on);
    // 3.0.27-beta.68 (mjolnir_04 384,174 E: a footbridge ending in the sky before the player): its bridges cut by the
    // seam come down to our ground or to our bridge, rails go on no further than to their first post (core/ring_spans)
    std::vector<rsw::Model> every = shown;
    std::vector<const rsm::Model*> everyFile = shownFiles;
    for (size_t k = 0; k < of.made.size(); ++k)
        if (of.leftOut[k] && of.byPlace[k])
            every.push_back(of.made[k]), everyFile.push_back(nearFileOf(of.made[k]));
    std::vector<uint8_t> cut(every.size(), 1);
    std::fill_n(cut.begin(), shown.size(), uint8_t(0));
    std::vector<ringstands::Change> now = of.theirChange;
    now.resize(every.size());
    const ringspans::Ends ends =
        ringspans::endsOf(shape, of.place, every, everyFile, cut, now,
                          {&w.models, &perInstance, -of.mx, -nm.lift, -of.mz});
    size_t past = 0;
    for (size_t n = 0; n < shown.size(); ++n)
        if (of.keeps[n] && ends.out[n]) shownFiles[n] = nullptr, of.keeps[n] = 0, ++past;
    if (past || !ends.lands.empty())
        of.theirChange = ringstands::changesOf(shape, of.place, shown, shownFiles, given, of.on, ends.lands);
    all.spansDown += ends.lands.size() / 2, all.pastPosts += past;
}

void MapWorld::OwnMaking::keepModels(TheirModels& all, OneMaps& of) {
    const NearMap& nm = of.nm;
    std::vector<rsw::Model> keep;
    std::vector<const rsm::Model*> keepFiles;
    for (size_t n = 0; n < of.keeps.size(); ++n) {
        if (!of.keeps[n]) continue;
        const size_t k = of.which[n];
        const rsw::Model& mo = nm.w.models[k];
        if (of.on[n] >= 0 && !std::isfinite(of.theirChange[n].down))
            continue;  // .68: it would stand in our ground, or what it grows on is not there
        all.grownBack += of.on[n] >= 0;
        keep.push_back(mo);
        if (const auto ky = of.keptY.find(k); ky != of.keptY.end()) keep.back().pos[1] = ky->second;
        else if (n < of.theirChange.size() && std::isfinite(of.theirChange[n].down)) {
            const ringstands::Change& way = of.theirChange[n];
            const bool leans = std::hypot(way.lean[0], way.lean[1]) > 0.01f;
            if (std::fabs(way.down) > 0.05f || leans) ++all.stitchedModels;
            all.leaning += leans;
            keep.back().pos[1] = nm.madeY[k] + way.down;
            std::copy(way.lean, way.lean + 2, keep.back().lean);
        } else if (!stitchMoved.empty() && merged) {  // 3.0.27-beta.8: the stitched ground's
            const long at = nearring::cellOf(shape, full, of.mx + mo.pos[0], of.mz + mo.pos[2]);
            if (at >= 0 && size_t(at) < stitchMoved.size()) {
                keep.back().pos[1] += stitchMoved[size_t(at)];
                if (stitchMoved[size_t(at)] != 0.0f) ++all.stitchedModels;
            }
        }
        keepFiles.push_back(of.with[n]);
    }
    nearModels += keep.size();
    all.theirsKept.push_back({&nm, std::move(keep), std::move(keepFiles), {}, {}});
}

// in their order after ours. 3.0.29-beta.46: each map's by all the helpers, one map after another (the one with the
// most of them held up the rest: 377 ms by Einbroch)
void MapWorld::OwnMaking::joinModels(TheirModels& all) {
    size_t vertices = own->models.vertices.size(), indices = own->models.indices.size();
    for (TheirModels::Theirs& one : all.theirsKept) {
        const gnd::Ground& g = one.nm->g;
        one.placed = own_models::place(one.keep, one.files, g.width, g.height, g.zoom, one.names, nullptr, run,
                                       one.nm->modelLight);
        vertices += one.placed.vertices.size(), indices += one.placed.indices.size();
    }
    own->models.vertices.reserve(vertices), own->models.indices.reserve(indices);
    std::vector<std::string> fresh;  // their pictures not among those there
    for (TheirModels::Theirs& one : all.theirsKept) {
        std::vector<int> remap;
        for (const std::string& t : one.names) {
            const auto at = all.textureAt.emplace(lower(t), int(own->modelTextures.size() + fresh.size()));
            if (at.second) fresh.push_back(t);
            remap.push_back(at.first->second);
        }
        float ox = 0, oz = 0;
        nearring::offsetOf(full, {&one.nm->g, one.nm->dx, one.nm->dz, one.nm->lift}, ox, oz);
        nearring::appendMesh(own->models, one.placed, remap, ox, one.nm->lift, oz, run);
        one.placed = {};
    }
    reading.pictures(fresh, own->modelTextures, smallPicture);
}

void MapWorld::OwnMaking::tellModels(const TheirModels& all) const {
    if (all.seamCopies || all.seamGoingOn || all.spansOverOurs || all.theirOwn)
        LOG_INFO("near ring: %s - %zu of the neighbours' models left out by the seam (copies of "
                 "ours: a field's backdrop of the town's wall; %zu of them its painted copy of "
                 "us past it, [view3d] real_towns; %zu over our map or another's, [view3d] "
                 "seams_by_portals - %zu of them a town's by our own pieces over its copy), %zu "
                 "kept going on from ours (a bridge's spans; %zu more wholly over our map, by its "
                 "rule for that), %zu of a file of ours their own (ours of it not there)",
                 name.c_str(), all.seamCopies, all.backdropLeft, all.overOurs, all.byOwnPieces, all.seamGoingOn,
                 all.spansOverOurs, all.theirOwn);
    if (all.grownOut || all.grownBack)
        LOG_INFO("near ring: %s - %zu of the neighbours' leaves and vines left out with the trees "
                 "they grow on, %zu back with theirs",
                 name.c_str(), all.grownOut, all.grownBack);
    if (all.spansDown || all.pastPosts)
        LOG_INFO("near ring: %s - %zu ends of the neighbours' bridges cut by the seam come down to "
                 "our ground or bridge, %zu pieces of rails past their first post left out",
                 name.c_str(), all.spansDown, all.pastPosts);
    if (all.stitchedModels)
        LOG_INFO("near ring: %s - %zu of the neighbours' models moved with their ground eased by "
                 "our seam ([view3d] seams_by_portals, ease_seams), %zu of them leaning with it",
                 name.c_str(), all.stitchedModels, all.leaning);
}

}  // namespace uagfx::gpu
