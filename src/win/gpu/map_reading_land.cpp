#include "win/gpu/map_reading.hpp"

#include <algorithm>
#include <cmath>

#include "core/cave_vault.hpp"
#include "core/pit_walls.hpp"
#include "core/seam_rim.hpp"
#include "core/snow_hold.hpp"
#include "core/text.hpp"
#include "win/log.hpp"

// The land past the map's edges (core/outskirts), the ring's ground in it, and the waters of them all
namespace uagfx::gpu {

using text::lower;

// 3.0.27-beta.70 (F167): the land past the edges in two steps - by the shape of the ring, whole now but for its lights
// and its pictures, the next maps' ground and the land's plan on a thread of their own; those told it after them, while
// that is at it (outskirts::planOf)
void MapWorld::OwnMaking::tellLand() {
    if (merged) shape = nearring::shapeOf(*merged);
    ring.relief = set.outskirtsRelief;  // 3.0.22-beta.16: the panorama's land past it instead
    ring.water = w.waterKnown;
    ring.waterLevel = w.waterLevel;
    ring.pits = &own->pits;  // 3.0.27-beta.48
    ring.seed = seed;
    for (size_t t = 0; t < full.textures.size() && t < own->textures.size(); ++t) {
        const bool may = mayCover(own->textures[t]);
        ring.plain.push_back(may ? 1 : 0);
        plain += may ? 1 : 0;
    }
    // 3.0.24-beta.61: where a neighbour lies its real ground, not the land made up
    if (merged) {
        ring.covered = [this](int x, int y) { return shape.covers(x + shape.ox, y + shape.oy); };
        // 3.0.24-beta.93 (morocc south: a neighbour a table with cliffs over the land past it): the ring's own ground
        // there - the land by its edge eased to it; 3.0.24-beta.95: under its water that water's surface (no dry trench
        // by a river's mouth)
        ring.ringHeight = [this](int x, int y) {
            return nearring::ringHeightAt(shape, x + shape.ox, y + shape.oy, ringWaters.surface);
        };
        ring.ringBed = [this](int x, int y) {
            return nearring::ringBedAt(shape, x + shape.ox, y + shape.oy, ringWaters.surface);
        };
        // 3.0.27-beta.59 (F134): and its very height at a corner of its edge, no wall between
        ring.ringEdge = [this](int x, int y) {
            return nearring::ringEdgeAt(shape, x + shape.ox, y + shape.oy, ringWaters.surface);
        };
        ring.lids = &own->bandCells;  // 3.0.27-beta.53 (F109)
    }
    // 3.0.27-beta.58 (F119): the waters over the ring's cells - the sea past them goes from the level of each sea to
    // the next one's, a bank up out of a lower river; each neighbour keeps its own water (3.0.24-beta.73, prontera's
    // sea frame over prt_fild07's meadows: a land's alone, a sea's at our level; a sea's at another lay under the
    // frame)
    if (merged)
        ring.ringWater = [this](int x, int y, int k, bool& sea) {
            int of = -2;
            const float at = ringwater::surfaceAt(shape, ringWaters.surface, x + shape.ox, y + shape.oy, k, of);
            sea = of >= 0 && size_t(of) < nearMaps.size() && nearMaps[size_t(of)].sea;
            return at;
        };
    ring.seaStats = &seaStats;
    ring.runs = &farRuns;
    // 3.0.24-beta.80 (idea 6): the next maps' real ground where they lie - the sea's frame left out over it where it is
    // wholly theirs or under their water (3.0.27-beta.58), kept over their edges eased to it
    if (!farPieces.empty())
        ring.farGround = [this](int x, int y, outskirts::FarPoint& p) {
            p = farGround->at(x, y);
            return p.share > 0.0f;
        };
    tellHoles();
    tellPaintedSea();
}

// 3.0.24-beta.69 (Q3; the owner 29.11 01:20: «если дыра листа рядом с морской картой, рисовать там море, а не землю»;
// the full check: south of Alberta a flat green slab over the sea): a hole by a sea's map (ours or a neighbour) sea -
// the land sunk to the bed, our frame
void MapWorld::OwnMaking::tellHoles() {
    if (!merged) return;
    holeMaps.push_back({{shape.ox, shape.oy, shape.ox + full.width, shape.oy + full.height}, ourSea});
    // 3.0.27-beta.58 (F120; Gonryun from ama_fild01): none of a neighbour hung in the sky - no land's map there but the
    // land and the sea round it, on under it
    for (size_t k = 0; k < shape.rects.size() && k < nearMaps.size(); ++k)
        if (!shape.hung[k]) holeMaps.push_back({shape.rects[k], nearMaps[k].sea});
    nearring::hideCorners(holeMaps, [&](int x, int y) {  // 3.0.27-beta.58 (F122)
        return std::isfinite(nearring::ringBedAt(shape, x, y, ringWaters.surface));
    });
    size_t seas = 0;
    for (const nearring::Box& b : holeMaps) seas += b.sea ? 1 : 0;
    if (seas && w.waterKnown) {
        ring.seaHoles = true;
        ring.holeSea = [this](int x, int y) {
            return nearring::holeSea(holeMaps, x + shape.ox, y + shape.oy);
        };
        LOG_INFO("near ring: %s - the sheet's holes by %zu sea's map(s) of %zu are sea",
                 name.c_str(), seas, holeMaps.size());
    }
}

// 3.0.24-beta.80 (the owner 29.11: «посмотри на нарисованную карту мира», idea 2): past a coast the world map
// painting's open sea (worldmap::openSea) - the land sunk to the sea's bed, our sea's frame over it; a map with water
// of its own ([view3d] world_sea)
void MapWorld::OwnMaking::tellPaintedSea() {
    if (!ourTile.known || !w.waterKnown || !set.worldSea || !(ourTile.w > 0.0f) || !(ourTile.h > 0.0f)) return;
    const int gw = full.width, gh = full.height;
    size_t oceanSeen = 0;
    for (int y = -outskirts::kRing; y <= gh + outskirts::kRing; y += 16)
        for (int x = -outskirts::kRing; x <= gw + outskirts::kRing; x += 16)
            oceanSeen += paintedSea(x, y) > 0.0f ? 1 : 0;
    if (!oceanSeen) return;
    const std::function<float(int, int)> holes = ring.holeSea;
    // 3.0.27-beta.48 (nif_fild02's south pit a hollow 24 deep under a sheet of sea: the sheet's Niflheim lies in that
    // sea): past the lands' maps (nearring::pastMaps)
    std::vector<nearring::Box> lands = holeMaps;
    const int ox = merged ? shape.ox : 0, oy = merged ? shape.oy : 0;
    if (!merged) lands.push_back({{0, 0, gw, gh}, ourSea});
    ring.seaHoles = true;
    ring.holeSea = [this, holes, lands, ox, oy](int x, int y) {
        float past = paintedSea(x, y);
        if (past > 0.0f) past *= nearring::pastMaps(lands, x + ox, y + oy);
        return past < 1.0f && holes ? nearring::seaOfBoth(past, holes(x, y)) : past;
    };
    LOG_INFO("near ring: %s - the world map's open sea round it (%zu of its samples)", name.c_str(), oceanSeen);
}

// 3.0.27-beta.19 (the owner 17.12 «посмотри склейку по мсп»: from gef_fild07 a green plateau over the ring on the
// horizon, its face sheer): by the ring's land at its height, eased into their own ([view3d] ease_seams)
float MapWorld::OwnMaking::ringHeight(int x, int y) const {
    const int X = x + shape.ox, Y = y + shape.oy;  // a corner of the merged grid
    float sum = 0.0f;
    int k = 0;
    for (int dy = -1; dy <= 0; ++dy)
        for (int dx = -1; dx <= 0; ++dx) {
            const int cx = X + dx, cy = Y + dy;
            if (cx < 0 || cy < 0 || cx >= shape.g.width || cy >= shape.g.height) continue;
            const gnd::Cell& c = shape.g.cells[size_t(cy) * size_t(shape.g.width) + size_t(cx)];
            if (c.top < 0 || shape.hangs(cx, cy)) continue;  // .58: over the land
            sum += c.h[(dx == -1 ? 1 : 0) | (dy == -1 ? 2 : 0)], ++k;
        }
    return k ? sum / float(k) : std::nanf("");
}

// the next maps' ground eased to the ring's, then where the land stands
void MapWorld::OwnMaking::planLand() {
    const int ow = full.width, oh = full.height;
    if (!farPieces.empty())
        farGround = std::make_unique<nearring::FarGround>(nearring::farGroundOf(
            full, farPieces, outskirts::kRing + 2 * outskirts::kChunkCells,
            [this, ow, oh](int x, int y) {
                const bool ourOwn = x >= 0 && y >= 0 && x < ow && y < oh;
                return ourOwn || shape.covers(x + shape.ox, y + shape.oy);
            },
            set.easeSeams ? std::function<float(int, int)>([this](int x, int y) { return ringHeight(x, y); }) : nullptr,
            // 3.0.27-beta.59 (F137): their waters into the ring's by its edge, no others
            [this](int x, int y) {
                return nearring::ringWaterAt(shape, x + shape.ox, y + shape.oy, ringWaters.surface);
            },
            run));
    landPlan = outskirts::planOf(full, ring);
}

// the land past the edges while it is made: what it is told lives till then
struct MapWorld::OwnMaking::LandPast {
    // 3.0.27-beta.62 (F152; ve_fild03's grey rock round the brown fields past it, in straight lines): past a neighbour
    // the land in that one's pictures
    landpictures::Field beside;
    std::map<std::string, OwnGround::Picture> farPictures;  // by the name in lower case
    std::vector<fartiles::Source> farSources;
    size_t farTiles = 0, farTileBytes = 0;
    ULONGLONG farReadMs = 0;
    std::atomic<uint32_t> farBakeMs{0};  // (3.0.27-beta.70: by several threads, theirs together)
    terrain::Mesh ringMesh, overSeams;
    std::unique_ptr<ringcolour::Rim> ringRim;  // 3.0.27-beta.47: the land begins in the ring's light by its edge
    outskirts::BedStats bed;                   // 3.0.25-beta.33 (hugel's rim): for the log
};

void MapWorld::OwnMaking::buildLand() {
    LandPast past;
    ring.farTexture = farWhite;        // 3.0.24-beta.92: the next maps in their own colours
    ring.landTextures = landTextures;  // 3.0.27-beta.46
    if (merged) landPictures(past);
    if (!farPieces.empty() && set.farTextures) readFarPictures(past);
    if (!past.farSources.empty()) bakeFarTiles(past);
    ring.light = &corners;  // 3.0.27-beta.47: the land begins in the ground's own light
    ring.landLight = landLight.any() ? &landLight : nullptr;  // 3.0.27-beta.62: and goes on in it
    ring.run = run;
    landBranch.join();
    if (merged) buildRing(past);
    buildOutskirts(past);
    if (merged) joinRing(past);
    raisePits();
    own->cornersGame = std::move(corners.game);
    own->cornersLand = std::move(corners.land);
    tellOutskirts(past.bed);
}

void MapWorld::OwnMaking::landPictures(LandPast& past) {
    const ULONGLONG landFrom = GetTickCount64();
    std::vector<uint8_t> may = ring.plain;
    size_t theirs = 0;
    for (size_t t = may.size(); t < size_t(landTextures); ++t) {
        may.push_back(mayCover(own->textures[t]) ? 1 : 0);
        theirs += may.back();
    }
    past.beside = landpictures::fieldOf(*merged, ringWaters.surface, may, ourLevel, seed);
    if (past.beside.any()) ring.landPictures = &past.beside;
    LOG_INFO("near ring: %s - the land past the maps: the light and the colour of the ground "
             "beside it %s, past the neighbours %s (%zu of theirs plain enough); %llu ms",
             name.c_str(), landLight.any() ? "told" : "not known",
             past.beside.any() ? "in their pictures" : "in ours", theirs,
             static_cast<unsigned long long>(landMs + GetTickCount64() - landFrom));
    // 3.0.27-beta.53 (F107): the land begins in the pictures of the ground as it is drawn
    ring.shown = nearring::shownOf(*merged, own->fillerCells);
    ring.laid = nearring::laidOf(*merged);  // 3.0.27-beta.64
}

// 3.0.24-beta.155 (R-PE6GJP, cmd_fild02: «в дали есть без текстур горы»; the owner's «делать»; [view3d] far_textures):
// over the next maps each chunk its own picture of their pictures (core/far_tiles), baked as the outskirts ask for it -
// their pictures read once each, small (fartiles::kTheirTexels a side at most), those their cells within the outskirts'
// reach wear
void MapWorld::OwnMaking::readFarPictures(LandPast& past) {
    const ULONGLONG readFrom = GetTickCount64();
    const int reach = outskirts::kRing + 2 * outskirts::kChunkCells;
    // 3.0.29-beta.46: what each of them wears first, then the pictures by all the helpers, each once, and a map each
    // its nearest cells (75 ms one after another by Einbroch)
    std::vector<const std::string*> wanted;  // a picture's name, in their order
    std::vector<OwnGround::Picture*> into;
    std::vector<std::vector<uint8_t>> wears;  // by the source: 1 by a texture of its own
    for (const FarMap& fm : farMaps) {
        const gnd::Ground& fg = fm.g;
        if (fg.width <= 0 || fg.height <= 0 || fg.cells.size() < size_t(fg.width) * size_t(fg.height))
            continue;
        fartiles::Source src;
        src.g = &fg;
        src.left = fm.left.empty() ? nullptr : &fm.left;  // 3.0.27-beta.58
        const nearring::Piece fp{&fg, fm.dx, fm.dz, fm.lift};
        nearring::firstCellOf(full, fp, src.x0, src.y0);
        std::vector<uint8_t> used(fg.textures.size(), 0);
        for (int ly = 0; ly < fg.height; ++ly)
            for (int lx = 0; lx < fg.width; ++lx) {
                const int X = src.x0 + lx, Y = src.y0 + ly;
                if (X < -reach || Y < -reach || X >= full.width + reach || Y >= full.height + reach)
                    continue;
                const gnd::Cell& c = fg.cells[size_t(ly) * size_t(fg.width) + size_t(lx)];
                if (c.top < 0 || size_t(c.top) >= fg.surfaces.size()) continue;
                const int tex = fg.surfaces[size_t(c.top)].texture;
                if (tex >= 0 && size_t(tex) < used.size()) used[size_t(tex)] = 1;
            }
        src.textures.resize(fg.textures.size());
        for (size_t t = 0; t < used.size(); ++t) {
            if (!used[t]) continue;
            const auto at = past.farPictures.emplace(lower(fg.textures[t]), OwnGround::Picture{});
            if (at.second) wanted.push_back(&fg.textures[t]), into.push_back(&at.first->second);
        }
        past.farSources.push_back(std::move(src));
        wears.push_back(std::move(used));
    }
    parallel::all(run, wanted.size(), [&](size_t k) {
        // 3.0.27-beta.58: its see-through part no colour (before: purple hills)
        OwnGround::Picture p = reading.picture(*wanted[k], true);
        const int most = fartiles::kTheirTexels;
        while ((p.width > most || p.height > most) && p.levels.size() > 1) {
            p.levels.erase(p.levels.begin());
            p.width = std::max(p.width >> 1, 1), p.height = std::max(p.height >> 1, 1);
        }
        *into[k] = std::move(p);
    });
    parallel::all(run, past.farSources.size(), [&](size_t k) {
        fartiles::Source& src = past.farSources[k];
        bool any = false;
        for (size_t t = 0; t < wears[k].size(); ++t) {
            if (!wears[k][t]) continue;
            const OwnGround::Picture& p = past.farPictures.at(lower(src.g->textures[t]));
            if (p.levels.empty()) continue;
            src.textures[t] = fartiles::Texture{p.width, p.height, &p.levels};
            any = true;
        }
        if (any) fartiles::prepare(src);  // past their edges their nearest cells
        else src.g = nullptr;
    });
    past.farSources.erase(std::remove_if(past.farSources.begin(), past.farSources.end(),
                                         [](const fartiles::Source& of) { return !of.g; }),
                          past.farSources.end());
    past.farReadMs = GetTickCount64() - readFrom;
}

// each chunk its picture as the outskirts ask for it
void MapWorld::OwnMaking::bakeFarTiles(LandPast& past) {
    const int farFirst = int(own->textures.size());
    ring.farTile = [this, &past, farFirst](int ox, int oy, float dmin) {
        reading.goOn();  // (asked for by outskirts::build all the way through it)
        const ULONGLONG bakeFrom = GetTickCount64();
        outskirts::FarTile tile;
        const int side = fartiles::texelsOfCell(dmin) * outskirts::kChunkCells;
        // where none of theirs lies, the far ground's own colour there (its pictures' means)
        const nearring::FarGround& fgr = *farGround;
        std::vector<uint32_t> px = fartiles::bake(
            past.farSources, ox, oy, outskirts::kChunkCells, side, [&fgr](float x, float y) {
                const outskirts::FarPoint p = fgr.at(int(std::lround(x)), int(std::lround(y)));
                const float* a = p.albedo[0] >= 0.0f ? p.albedo : outskirts::kEarth;
                uint32_t c = 0xFF000000u;
                for (int ch = 0; ch < 3; ++ch)
                    c |= uint32_t(std::clamp(int(a[ch] * 255.0f + 0.5f), 0, 255)) << (16 - 8 * ch);
                return c;
            });
        if (px.empty()) return tile;
        const auto pic = std::make_shared<OwnGround::Picture>();
        pic->width = pic->height = side;
        pic->levels = fartiles::levelsOf(std::move(px), side);
        pic->clamp = true;
        tile.texture = farFirst;
        tile.side = side;
        tile.its = pic;
        past.farBakeMs += uint32_t(GetTickCount64() - bakeFrom);
        return tile;
    };
    ring.farTileKept = [this, &past](const outskirts::FarTile& tile) {
        auto& pic = *static_cast<OwnGround::Picture*>(tile.its.get());
        for (const std::vector<uint32_t>& l : pic.levels) past.farTileBytes += l.size() * 4;
        own->textures.push_back(std::move(pic));
        ++past.farTiles;
        return int(own->textures.size()) - 1;
    };
}

// the ring's ground: every step of it closed, in one light and one colour with ours, moved to our place
void MapWorld::OwnMaking::buildRing(LandPast& past) {
    reading.goOn();
    // 3.0.24-beta.89 (R-B5URTU's left: a dark fin in payon's river): the ring's nothing at the outskirts' height - its
    // walls to it end at the land past the ring, not at the editor's 0
    gnd::Ground ringGround = nearring::ringOnly(*merged);
    nearring::nothingAtLand(ringGround, *merged,
                            outskirts::heightsOf(*landPlan, -merged->ox, -merged->oy,
                                                 merged->g.width - merged->ox,
                                                 merged->g.height - merged->oy, run));
    // 3.0.24-beta.96 (the desktop check 30.11: light strips along alb2trea's edges - a sea floor at 63 by a bed at
    // 107.7, no wall between; census: alberta 1827 such steps, morocc 6525, up to 265 high): every step with no wall
    // gets one - no gap one sees the sky through
    // 3.0.27-beta.42 (R-B5FYPU): by a neighbour placed by its bridge (not stitched) a cliff 15-75 high along the seam -
    // of its picture (Payon's wall), not our river bed's grass
    std::vector<uint8_t> byBridgeCells;
    if (std::any_of(nearMaps.begin(), nearMaps.end(), [](const NearMap& nm) { return nm.byBridge; })) {
        byBridgeCells.assign(merged->owner.size(), 0);
        for (size_t i = 0; i < merged->owner.size(); ++i) {
            const int o = merged->owner[i];
            byBridgeCells[i] = o >= 0 && size_t(o) < nearMaps.size() && nearMaps[size_t(o)].byBridge;
        }
    }
    // 3.0.27-beta.58 (Gonryun from ama_fild01, Yuno's guild ground from Yuno): none down a neighbour's edge in the sky
    const std::vector<uint8_t> hanging = nearring::hangingCells(*merged);
    const size_t closed =
        nearring::closeSteps(ringGround, nearring::kStepLeast,
                             byBridgeCells.empty() ? nullptr : &byBridgeCells,
                             hanging.empty() ? nullptr : &hanging);
    if (closed)
        LOG_INFO("near ring: %s - %zu steps between cells closed by walls (gaps one saw the "
                 "sky through)",
                 name.c_str(), closed);
    // 3.0.24-beta.91 (alberta: alb2trea's sea light cyan by alberta's dark one): a sea's map's bed darker the deeper
    // under its water, as the outskirts' (a river's as the game has it)
    const nearring::Merged& sm = *merged;
    const auto seaAt = [&](int x, int y) {
        const float none = std::nanf("");
        if (x < 0 || y < 0 || x >= sm.g.width || y >= sm.g.height) return none;
        const size_t at = size_t(y) * size_t(sm.g.width) + size_t(x);
        const int k = at < sm.owner.size() ? int(sm.owner[at]) : -2;
        if (k < 0 || size_t(k) >= nearMaps.size() || !nearMaps[size_t(k)].sea) return none;
        if (ringWaters.surface.size() < at * 4 + 4) return none;
        float mean = 0.0f;  // 3.0.27-beta.43: its surface there (NaN: no water)
        for (size_t c = 0; c < 4; ++c) mean += ringWaters.surface[at * 4 + c] * 0.25f;
        return mean;
    };
    reading.goOn();
    // 3.0.27-beta.47: the neighbours' ground in the game's own light, one map with ours (core/ring_colour)
    tintsBranch.join();
    const ringcolour::Ring colours(sm, ringGround, &corners, sun, seaAt, std::move(ringTints));
    // 3.0.27-beta.53 (F108): the pictures by the seams going on over them, dying out
    // (3.0.29-beta.46: beside the ground's own mesh)
    seamrim::Options seams;
    seams.ourTaken = &own->fillerCells, seams.surface = &ringWaters.surface;
    seams.colour = [&colours](int x, int y, int corner) {
        return colours.of(x, y, terrain::Face::Top, corner);
    };
    Branch seamsBranch{run != nullptr};
    seamsBranch.begin([&] { past.overSeams = seamrim::over(sm, ringGround, own->atlas, seams); });
    past.ringMesh = terrain::build(ringGround, 1, own->atlas, nullptr, nullptr, &sun,
                                   [&colours](int x, int y, terrain::Face face, int corner) {
                                       return colours.of(x, y, face, corner);
                                   },
                                   nullptr, run);
    seamsBranch.join();
    reading.goOn();
    if (!past.overSeams.batches.empty())
        LOG_INFO("near ring: %s - %zu cells by the seams begin in the map's across them",
                 name.c_str(), past.overSeams.vertices.size() / 4);
    // and in the smooth hills' light, ours by the seams the same
    const std::vector<float> normals = ringcolour::hillNormals(sm, own->cornerNormals);
    for (terrain::Mesh* mesh : {&past.ringMesh, &past.overSeams}) {
        ringcolour::giveNormals(*mesh, sm, normals, run);
        nearring::moveToOurs(*mesh, sm, full);
    }
    past.ringRim = std::make_unique<ringcolour::Rim>(sm, ringGround, colours, &normals, &own->fillerCells);
    ring.ringColour = [&past](int x, int y, float height, outskirts::RingCorner& out) {
        return past.ringRim->at(x, y, height, out);
    };
}

void MapWorld::OwnMaking::buildOutskirts(LandPast& past) {
    ring.normals = &own->cornerNormals;  // 3.0.27-beta.47: its smooth hills' light from ours on
    ring.bedStats = &past.bed, ring.end = &own->end;
    reading.goOn();
    own->outskirts = outskirts::build(full, own->atlas, sun, ring, &own->seaFrame, landPlan);
    landPlan.reset();
    ring.bedStats = nullptr, ring.seaStats = nullptr, ring.end = nullptr, ring.runs = nullptr;
    if (seaStats.held || seaStats.mouths || seaStats.low || seaStats.hollows)  // 3.0.27-beta.58
        LOG_INFO("near ring: %s - the sea past the edges from %.1f to %.1f (ours %.1f): held at "
                 "%zu corners by the seas it meets, at %zu by other waters, at %zu by shores a "
                 "little lower; %zu corners of the edges further under it, a bank by them (%zu "
                 "cells of it on to its foot); none in hollows it never reaches (%zu of the "
                 "land's corners, every 4th)",
                 name.c_str(), double(seaStats.highest), double(seaStats.lowest),
                 double(w.waterLevel), seaStats.held, seaStats.mouths, seaStats.shores,
                 seaStats.low, seaStats.rim, seaStats.hollows);
    ring.farTile = nullptr, ring.farTileKept = nullptr;  // its pictures this block's alone
    ring.light = nullptr, ring.ringColour = nullptr, ring.normals = nullptr;
    ring.landLight = nullptr, ring.landPictures = nullptr;
    if (farGround && set.farTextures)
        LOG_INFO("far textures: %s - %zu chunks over the next maps in their own pictures (%zu KB), "
                 "baked in %llu ms from %zu of theirs read in %llu ms (%zu maps)",
                 name.c_str(), past.farTiles, past.farTileBytes / 1024,
                 static_cast<unsigned long long>(past.farBakeMs.load()), past.farPictures.size(),
                 static_cast<unsigned long long>(past.farReadMs), past.farSources.size());
}

// the ring's ground, then the land
void MapWorld::OwnMaking::joinRing(LandPast& past) {
    const size_t nearCells = (past.ringMesh.vertices.size() + past.overSeams.vertices.size()) / 4;
    // 3.0.24-beta.96 ([view3d] hide_part)
    own->ringChunks = past.ringMesh.chunks.size() + past.overSeams.chunks.size();
    // the land after them (3.0.29-beta.46: the three at once - no copy of a copy)
    terrain::Mesh land = std::move(own->outskirts);
    terrain::Mesh& all = own->outskirts = terrain::Mesh();
    // with some to spare: the ground's steps come after them (groundsteps)
    all.vertices.reserve(past.ringMesh.vertices.size() + past.overSeams.vertices.size() + land.vertices.size() + 32768);
    all.indices.reserve(past.ringMesh.indices.size() + past.overSeams.indices.size() + land.indices.size() + 49152);
    for (terrain::Mesh* mesh : {&past.ringMesh, &past.overSeams, &land}) {
        nearring::appendMesh(all, *mesh, {}, 0.0f, 0.0f, 0.0f, run);
        *mesh = terrain::Mesh();
    }
    own->nearRing = true;
    // 3.0.27-beta.99: with none of them as far all the same (the bend, own_ground::aloneReach)
    if (nearMaps.empty())
        own->nearReach = own_ground::aloneReach(full.width, full.height, full.zoom);
    for (const NearMap& nm : nearMaps) {
        float ox = 0, oz = 0;
        nearring::offsetOf(full, {&nm.g, nm.dx, nm.dz, nm.lift}, ox, oz);
        own->nearReach = std::max({own->nearReach,
                                   std::fabs(ox) + float(nm.g.width) * nm.g.zoom * 0.5f,
                                   std::fabs(oz) + float(nm.g.height) * nm.g.zoom * 0.5f});
    }
    std::string names;
    for (const NearMap& nm : nearMaps) names += (names.empty() ? "" : ", ") + nm.map;
    LOG_INFO("near ring: %s - %zu neighbours (%s), ~%zu cells of theirs, %zu models, reach "
             "%.0f, lightmaps %dx%d, %zu textures, the makers' filler healed: %zu of ours, "
             "%zu of theirs; %s; %llu ms",
             name.c_str(), nearMaps.size(), names.c_str(), nearCells, nearModels,
             double(own->nearReach), own->atlas.width, own->atlas.height,
             own->textures.size() - full.textures.size(), healedOurs, healedTheirs,
             own->nearOnly ? "alone («Своя земля» off: the game's ground kept)" : "with «Своя земля»",
             static_cast<unsigned long long>(GetTickCount64() - nearFrom));
}

// 3.0.22-beta.22 (the owner's R-GK3ZCT «тут тоже походу стен нету»): in a house or a hall the makers' pits standing for
// walls (the Pyramids' mazes) given upright walls for the 3D view, in the third mesh (no land past a house's edges is
// drawn) - their height the ceiling's, set once the models tell it (Reading::raiseWalls)
// 3.0.22-beta.47 (the owner: «да, для всех»): every map under a roof (pitwalls::wallsFor)
void MapWorld::OwnMaking::raisePits() {
    if (!set.roomWalls || !pitwalls::wallsFor(name)) return;
    terrain::Mesh raised = pitwalls::build(full, own->atlas, sun, cave_vault::kCeilingFlat, own->fromAbove);
    if (raised.chunks.empty()) return;
    own->outskirts = std::move(raised);
    own->seaFrame.clear();
    own->pitWalls = true;
    own->edgeCorners.assign(size_t(full.width + 1) * size_t(full.height + 1), 0);
    for (const terrain::Vertex& v : own->outskirts.vertices) {
        const uint32_t corner = v.blend & 0xFFFFFFu;
        if (corner < own->edgeCorners.size()) own->edgeCorners[corner] = 1;
    }
    // 3.0.27-beta.47: no land past a room's edges - the void round it a hole of its own: its corners' dark the floor's
    // and the walls' over them, as in the game
    for (uint8_t& kind : own->fillerCells)
        if (kind == outskirts::kNoGround) kind = outskirts::kHole;
    corners = groundcolours::cornersOf(full, sun, own->fillerCells, ourLevel);
}

void MapWorld::OwnMaking::tellOutskirts(const outskirts::BedStats& bed) const {
    if (own->pitWalls)
        LOG_INFO("own ground: %s - its pits standing for walls (a maze from above) given upright "
                 "walls for the 3D view: %u faces in %u chunks ([view3d] room_walls)",
                 name.c_str(), unsigned(own->outskirts.indices.size() / 6),
                 unsigned(own->outskirts.chunks.size()));
    else
        LOG_INFO("own ground: %s's outskirts - %u chunks, %u vertices, %u triangles past its "
                 "edges, %d cells off (the 3D view's horizon)%s%s; under the water %zu of their "
                 "vertices, %zu of them lit as the map's own bed by its edge (their mean %.2f; "
                 "beta.83's dark by the depth for the rest); covered in the %zu plain pictures of "
                 "the ground's %zu",
                 name.c_str(), unsigned(own->outskirts.chunks.size()),
                 unsigned(own->outskirts.vertices.size()),
                 unsigned(own->outskirts.indices.size() / 3), ring.ring,
                 own->seaFrame.empty() ? "" : "; the sea past its wet edges",
                 ring.relief ? "" : "; no hills of its own (the horizon panorama's)", bed.under,
                 bed.raised, bed.raised ? bed.light / double(bed.raised) : 0.0, plain,
                 ring.plain.size());
}

// 3.0.4-beta.20: its water (460 of the client's 921 maps have some; lava on 3)
void MapWorld::OwnMaking::layWaters() {
    if (w.waterKnown) {
        own->water = terrain::water(full, w.waterLevel, w.waveHeight);
        own->waterType = w.waterType;
        own->waterLevel = w.waterLevel;
        own->waterAnim = std::max(w.waterAnim, 1);
        own->waveHeight = w.waveHeight;  // 3.0.4-beta.23: the game holds pitch and speed whole
        own->wavePitch = int(w.wavePitch);
        own->waveSpeed = int(w.waveSpeed);
    }
    // 3.0.24-beta.62: the neighbours' water after ours (drawn at any depth), each at its own level lifted; lava left
    // out. 3.0.24-beta.73: every one - our sea's frame no longer lies over them (outskirts::seaFrame leaves the near
    // ring's rectangles out)
    own->nearWaterFrom = own->water.chunks.size();
    // 3.0.24-beta.94 (gef_fild07 358 + 5500 cells, geffen 13507: their water drawn twice where they lie over ours or
    // another's): each on its own cells of the merged grid alone; 3.0.27-beta.43: all of them and the gaps' one mesh
    // (ringwater), sloped where two waters meet
    if (own->nearRing && merged) {
        const terrain::Mesh theirs = ringwater::meshOf(*merged, full, ringWaters.surface);
        nearring::appendMesh(own->water, theirs, {});
        waters.nearQuads = theirs.vertices.size() / 4;
        const size_t cells = std::min(merged->owner.size(), ringWaters.surface.size() / 4);
        for (size_t i = 0; i < cells && waters.kind < 0; ++i) {
            const int k = merged->owner[i];
            if (k >= 0 && size_t(k) < nearMaps.size() && std::isfinite(ringWaters.surface[i * 4]))
                waters.kind = nearMaps[size_t(k)].w.waterType;
        }
    }
}

// 3.0.24-beta.80 (idea 6): the next maps' too
void MapWorld::OwnMaking::layFarWaters() {
    if (!own->nearRing) return;
    // 3.0.27-beta.58 (F33): each on to the shore the land drawn there gives it (core/far_shore)
    std::vector<farshore::Sheet> farSheets;
    std::vector<const FarMap*> farOf;
    const nearring::FarGround* land = farGround.get();
    for (const FarMap& fm : farMaps) {
        if (!fm.world || !fm.w.waterKnown || fm.w.waterType == 4) continue;
        farshore::Sheet sheet;
        sheet.width = fm.g.width, sheet.height = fm.g.height;
        sheet.level = fm.w.waterLevel + fm.lift;
        nearring::firstCellOf(full, {&fm.g, fm.dx, fm.dz, fm.lift}, sheet.x0, sheet.y0);
        // 3.0.24-beta.94: not over the ring's or ours (the merged grid's cells taken)
        std::function<bool(int, int)> free;
        if (merged && merged->owner.size() == merged->g.cells.size()) {
            const nearring::Merged& mg = *merged;
            const int fx = sheet.x0, fy = sheet.y0;
            free = [&mg, fx, fy, land](int x, int y) {
                if (land && land->leftDry(fx + x, fy + y)) return false;  // 3.0.27-beta.59
                const int X = fx + x + mg.ox, Y = fy + y + mg.oy;
                if (X < 0 || Y < 0 || X >= mg.g.width || Y >= mg.g.height) return true;
                const size_t at = size_t(Y) * size_t(mg.g.width) + size_t(X);
                // a gap filled across has its own (ringwater::over)
                return mg.owner[at] == int16_t(-2) && !(at < mg.filled.size() && mg.filled[at]);
            };
        }
        sheet.wet = nearring::wetOf(fm.g, fm.w.waterLevel, fm.w.waveHeight, free);
        if (std::count(sheet.wet.begin(), sheet.wet.end(), uint8_t(1)) == 0) continue;
        farSheets.push_back(std::move(sheet)), farOf.push_back(&fm);
    }
    reading.goOn();
    // 3.0.27-beta.58 (Gonryun, Yuno: plates of water in the sky): none where no land is drawn
    waters.farCut = farshore::cut(farSheets, full, own->outskirts, own->ringChunks);
    // 3.0.27-beta.59 (F137): with their ground by the ring's edge, down to where they end
    waters.farRun = farshore::runOut(farSheets, farRuns);
    waters.farGrown = farshore::grow(farSheets, full, own->outskirts, own->ringChunks, own->seaFrame,
                                     outskirts::kRing,
                                     [land](int x, int y) { return land && land->underRing(x, y); });
    for (size_t k = 0; k < farSheets.size(); ++k) {
        const FarMap& fm = *farOf[k];
        const terrain::Mesh theirs =
            nearring::waterOf(full, {&fm.g, fm.dx, fm.dz, fm.lift}, fm.w.waterLevel,
                              std::move(farSheets[k].wet), farSheets[k].top);
        if (theirs.vertices.empty()) continue;  // 3.0.27-beta.58: cut whole - its kind no one's
        nearring::appendMesh(own->water, theirs, {});
        waters.farQuads += theirs.vertices.size() / 4;
        if (waters.kind < 0) waters.kind = fm.w.waterType;
    }
}

// 3.0.24-beta.100 (a dark line along hugel's sea edges: its edge filler healed down to the sea's bed, dry in the file -
// neither the game's water nor ours over it; census hugel 237 cells): water over our healed lids under our water's
// level, drawn as the neighbours' (from the near plane)
void MapWorld::OwnMaking::layLidWaters() {
    if (own->nearRing && merged && w.waterKnown && own->bandCells.size() == full.cells.size()) {
        gnd::Ground healedOurs;  // (its cells alone are asked for)
        healedOurs.width = full.width, healedOurs.height = full.height, healedOurs.zoom = full.zoom;
        healedOurs.cells = full.cells;
        for (int y = 0; y < full.height; ++y)
            for (int x = 0; x < full.width; ++x) {
                const size_t at = size_t(y + merged->oy) * size_t(merged->g.width) + size_t(x + merged->ox);
                if (at < merged->g.cells.size())
                    healedOurs.cells[size_t(y) * size_t(full.width) + size_t(x)] = merged->g.cells[at];
            }
        const terrain::Mesh lids = nearring::bandWaterOf(full, healedOurs, own->bandCells, w.waterLevel, w.waveHeight);
        if (!lids.vertices.empty()) {
            nearring::appendMesh(own->water, lids, {});
            LOG_INFO("near ring: %s - water over %zu of our edge's cells healed under its level",
                     name.c_str(), lids.vertices.size() / 4);
        }
    }
    // 3.0.24-beta.129 ([view3d] one_sea): our water joined into rectangles for the 3D view (lava left the game's)
    if (w.waterKnown && w.waterType != 4)
        own->waterFlat = terrain::waterFlat(full, w.waterLevel, w.waveHeight);
}

}  // namespace uagfx::gpu
