#include "win/gpu/map_reading.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "core/cave_vault.hpp"
#include "core/ground_cells.hpp"
#include "core/ground_holes.hpp"
#include "core/ground_steps.hpp"
#include "core/outdoors.hpp"
#include "core/ring_light.hpp"
#include "core/room_blocks.hpp"
#include "core/snow_hold.hpp"
#include "core/text.hpp"
#include "core/vessels.hpp"
#include "core/view3d.hpp"
#include "win/log.hpp"

// The map's own ground (3.0.4-beta.10; core/own_ground): its pictures, its models, its light, its cells
namespace uagfx::gpu {

using text::lower;

MapWorld::OwnMaking::OwnMaking(Reading& of, gnd::Ground&& its)
    : reading(of), name(of.name), w(of.w), set(of.wished.settings), run(of.run), own(of.own), full(std::move(its)),
      landBranch(of.run != nullptr), lightBranch(of.run != nullptr), middlesBranch(of.run != nullptr),
      tintsBranch(of.run != nullptr), castersBranch(of.run != nullptr), cellsBranch(of.run != nullptr),
      topsBranch(of.run != nullptr), vesselsBranch(of.run != nullptr) {
    landAlone = own->nearOnly && set.landPast && !view3d::hungMap(name);
    for (const char c : name) seed = (seed ^ uint8_t(c)) * 16777619u;
}

void MapWorld::OwnMaking::make() {
    dressRooms();
    mendGround();
    splitFiller();
    nearFrom = GetTickCount64();
    readOurModels();
    readRound();
    readTextures();
    tellLand();
    reading.goOn();
    // 3.0.27-beta.70 (F167): the next maps' ground and the land's plan on a thread of their own, the lights on another
    // while the pictures are read and the models placed
    landBranch.begin([this] { planLand(); });
    lightBranch.begin([this] { easeLights(); });
    shadeGround();
    addPictures();
    placeModels();
    placeTheirModels();
    // 3.0.29-beta.46: every model is placed - their middles meanwhile (in Reading::give where there is no helper)
    reading.middlesOf = own->models.vertices.size();
    if (run) middlesBranch.begin([this] { reading.middles = own_models::Middles(own->models); });
    lightBranch.join();
    reading.goOn();
    lightCorners();
    if (merged) tintsBranch.begin([this] { tintRing(); });  // 3.0.29-beta.46: the ring's own colours meanwhile
    buildGround();
    // 3.0.29-beta.46: what the sun's shadows are cast from meanwhile (sunCastersOf)
    sunHere = !own->wallsOnly && !own->nearOnly && set.sunShadows && outdoors(name);
    if (run && sunHere) castersBranch.begin([this] { casters = sunCastersOf(*own); });
    buildLand();
    reading.goOn();
    // 3.0.27-beta.70 (F167): on another while its waters are made and what follows; the sun's shadows told of our tops
    // (sunTopsOf) beside them, 3.0.29-beta.46: the ships' waters too
    if (run && sunHere) topsBranch.begin([this] { own->sunTops = sunTopsOf(*own); });
    cellsBranch.begin([this] { countCells(); });
    if (w.waterKnown && w.waterType != 4) vesselsBranch.begin([this] { sailWaters(); });
    layWaters();
    layFarWaters();
    layLidWaters();
    std::vector<FarMap>().swap(farMaps);  // their grounds no longer wanted
    holdSnow();
    vesselsBranch.join(), cellsBranch.join(), topsBranch.join();  // (they read the outskirts' mesh)
    closeSteps();
    waterPictures();
    tellGround();
    castersBranch.join(), middlesBranch.join();
    const own_ground::Room room = fitMemory();
    if (own && sunHere) castSun(room);
    leaveTheRest();
}

// 3.0.20-beta.71 (the owner's check list, 18 «есть стены чёрные», his pick (a) of the interiors' options): in a house
// the makers' black blocks beside the rooms given the room's own wall picture - for the 3D view (core/room_blocks);
// before the filler's own textures and the pictures
void MapWorld::OwnMaking::dressRooms() {
    if (!set.roomWalls || !cave_vault::ceilingFor(name, outdoors(name))) return;
    const rooms::Map houseRooms = rooms::build(full);
    roomblocks::Done dressed = roomblocks::dress(full, houseRooms);
    if (dressed.tops || dressed.sides || dressed.made) {
        own->fromAbove = std::move(dressed.fromAbove);
        own->madeTextures.assign(own->fromAbove.size(), 0);
        for (size_t t = 0; t < own->fromAbove.size(); ++t)
            own->madeTextures[t] = own->fromAbove[t] == roomblocks::kNotDrawn ? 1 : 0;
        LOG_INFO("own ground: %s - the black blocks beside %zu of its %d room(s) given the "
                 "room's wall picture for the 3D view: %zu tops, %zu black sides, %zu sides made "
                 "where the makers left none ([view3d] room_walls); from above as they were",
                 name.c_str(), dressed.rooms, houseRooms.count, dressed.tops, dressed.sides,
                 dressed.made);
    }
}

void MapWorld::OwnMaking::mendGround() {
    if (!outdoors(name)) return;
    groundcolours::mendWhiteEdge(full, &gameCells);
    // 3.0.27-beta.66 (F160): no sky through the ground at the foot of a tower
    if (const size_t closed = groundholes::mend(full, &gameCells))
        LOG_INFO("own ground: %s - %zu cells its makers laid no ground on, small holes under its "
                 "towers and houses, closed", name.c_str(), closed);
}

// 3.0.20-beta.48 (the audit's question 3): the makers' filler round the ground (BACKSIDE.BMP, BLACK.BMP; dry) the 3D
// view's land takes - its cells' tops given textures of their own, for the renderer to leave out where the land is
// drawn. Before the pictures are read (theirs too)
void MapWorld::OwnMaking::splitFiller() {
    outskirts::Options filler;
    filler.water = w.waterKnown;
    filler.waterLevel = w.waterLevel;
    // 3.0.27-beta.48 (nif_fild02's chasm: a light patch of land in it): the makers' own pits stay as the file has them
    // - outdoors, where the land would take them
    if (outdoors(name)) own->pits = outskirts::pitsOf(full, filler);
    filler.pits = &own->pits;
    // 3.0.27-beta.49 (ve_fild03's north from above: a black patch cut off straight by the land): its makers' black
    // paint round it taken off in the ring's lids
    if (outdoors(name)) own->outside = outskirts::outsideOf(full, filler);
    filler.outside = &own->outside;
    ourSea = nearring::seaMap(full, filler);  // 3.0.27-beta.53 (F109): not by their frame alone
    if (!own->outside.empty())
        LOG_INFO("own ground: %s - %zu cells round it its makers painted black: in the 3D view in "
                 "their own pictures and light", name.c_str(),
                 size_t(std::count_if(own->outside.begin(), own->outside.end(),
                                      [](int32_t s) { return s >= 0; })));
    own->fillerTextures = outskirts::splitFiller(full, filler);
    // 3.0.24-beta.85 (R-B5URTU): the edge's cells blackened by their colour too; 3.0.27-beta.23 (cmd_fild08): and the
    // makers' black line along the filler (outskirts::fillerCellsOf)
    const std::vector<uint8_t> wetFrame = nearring::wetFrameOf(full, filler);
    own->fillerCells = outskirts::fillerCellsOf(full, filler, &wetFrame);
    size_t cells = 0;
    for (const uint8_t f : own->fillerCells) cells += f == 1 ? 1 : 0;  // not kNoGround
    if (cells)
        LOG_INFO("own ground: %s - %zu cells of the makers' filler round its ground (a black "
                 "ring): the 3D view's land takes them", name.c_str(), cells);
    // 3.0.27-beta.63 (F156): the makers' black along our own ends, where the land goes on
    if (outdoors(name)) {
        const size_t ends = ringlight::mendEnds(full, own->fillerCells);
        if (ends)
            LOG_INFO("own ground: %s - the makers' dark line along its ends off %zu cells", name.c_str(), ends);
    }
    if (!own->pits.empty())  // 3.0.27-beta.50: their ways out their frame shut
        LOG_INFO("own ground: %s - %zu cells of a pit of its makers' own left black as in the "
                 "game, %zu of them their frame across its way out, in the 3D view at its floor's "
                 "height", name.c_str(),
                 size_t(std::count_if(own->pits.begin(), own->pits.end(),
                                      [](uint8_t p) { return p != 0; })),
                 size_t(std::count(own->pits.begin(), own->pits.end(), outskirts::kPitShut)));
}

void MapWorld::OwnMaking::readOurModels() {
    std::unordered_map<std::string, size_t> numberOf;
    for (const rsw::Model& m : w.models) {
        const auto [its, first] = numberOf.try_emplace(lower(m.file), modelNames.size());
        if (first) modelNames.push_back(its->first), modelAsked.push_back(m.file);
        fileOf.push_back(its->second);
    }
    files.resize(modelNames.size()), filesOk.resize(modelNames.size());
    parallel::all(run, files.size(),
                  [&](size_t k) { filesOk[k] = reading.readModel(modelAsked[k], files[k]); });
    for (size_t k : fileOf) perInstance.push_back(filesOk[k] ? &files[k] : nullptr);
    ownLeftOut.assign(w.models.size(), 0);
    ownStoodOn.assign(w.models.size(), 0);
    ownPiece.assign(w.models.size(), 0);
}

void MapWorld::OwnMaking::readTextures() {
    own->map = name;
    own->width = full.width;
    own->height = full.height;
    own->zoom = full.zoom;
    own->sunless = sun_shadows::sunlessOf(full);  // 3.0.20-beta.50: for the trial of real shadows
    reading.pictures(full.textures, own->textures);
    for (const OwnGround::Picture& p : own->textures) found += p.levels.empty() ? 0 : 1;
    // 3.0.18-beta.204 (R-7XY449, a tester's «зайшов і відразу побіліло»: the ground white - the game's corners' colour
    // on a white picture, as a texture not there is drawn): one not read is read again (the game's archives may be busy
    // while it loads the map); one still not there that a surface shows - the game's own ground on this map, not a
    // white one
    for (int again = 0; again < 3 && found < full.textures.size(); ++again) {
        Sleep(250);
        for (size_t i = 0; i < full.textures.size(); ++i)
            if (own->textures[i].levels.empty()) {
                own->textures[i] = reading.picture(full.textures[i], true);
                found += own->textures[i].levels.empty() ? 0 : 1;
            }
    }
    if (found < full.textures.size()) {
        std::vector<bool> used(full.textures.size(), false);
        for (const gnd::Surface& sf : full.surfaces)
            if (sf.texture >= 0 && size_t(sf.texture) < used.size()) used[size_t(sf.texture)] = true;
        std::string missing;
        for (size_t i = 0; i < full.textures.size(); ++i)
            if (own->textures[i].levels.empty()) {
                missing += (missing.empty() ? "" : ", ") + full.textures[i];
                if (!used[i]) missing += " (unused)";
                whiteRisk = whiteRisk || used[i];
            }
        LOG_INFO("own ground: %s - %u of %u textures not read after 3 tries: %s%s", name.c_str(),
                 unsigned(full.textures.size()) - found, unsigned(full.textures.size()),
                 missing.c_str(),
                 whiteRisk ? " - the game's own ground on this map, not a white one" : "");
    }
}

// 3.0.27-beta.46 (F49): the neighbours' painted light to ours along the seams
void MapWorld::OwnMaking::easeLights() {
    if (merged) {
        // 3.0.27-beta.62 (F150; um_fild03 looking north east: past the neighbours a square in another light): the land
        // past them in the light and the colour of the ground beside it, each place of it by that nearest to it - told
        // before the light is eased, their edges to it
        const ULONGLONG landFrom = GetTickCount64();
        reading.goOn();
        landLight =
            landlight::fieldOf(*merged, ringWaters.surface, own->fillerCells,
                               w.waterKnown ? w.waterLevel : std::nanf(""), outskirts::kRing);
        landMs = GetTickCount64() - landFrom;
        ringlight::Land beside;
        beside.field = &landLight, beside.surface = &ringWaters.surface;
        if (w.waterKnown) beside.level = w.waterLevel;
        ringlight::Eased e = ringlight::ease(*merged, int(own->sunless.lit), ringlight::kReach, beside);
        if (e.cells)
            LOG_INFO("near ring: %s - the neighbours' painted light eased along the seams: %zu "
                     "cells, %zu of them healed or filled, %zu lightmaps (%zu another without our "
                     "shadows), the dark rim off %zu of ours",
                     name.c_str(), e.cells, e.lent, e.lightmaps, e.at.size(), e.ours);
        sun_shadows::giveOwn(own->sunless, e.at, std::move(e.sunless));
    }
    reading.goOn();
    own->atlas = terrain::lightmapAtlas(merged ? merged->g : full);  // ours first: the same places
}

void MapWorld::OwnMaking::shadeGround() {
    own->shade = sun_shadows::shadeOf(full);
    // 3.0.4-beta.26: the smooth hills' light; 3.0.27-beta.62 (F151): the makers' border, the land past the edges over
    // it, none of it
    own->cornerNormals = own_ground::cornerNormals(full, outdoors(name) ? &own->fillerCells : nullptr);
}

// the pictures after our ground's own: the neighbours', the land's names for them all
void MapWorld::OwnMaking::addPictures() {
    if (merged)  // 3.0.24-beta.61: the neighbours' textures after ours, small
        reading.pictures({merged->g.textures.begin() + std::ptrdiff_t(full.textures.size()),
                          merged->g.textures.end()},
                         own->textures, smallPicture);
    // 3.0.27-beta.46 (TestHD 22.12, Hugel's north, cmd_fild08: the land past the edges one flat colour from its first
    // day): the land's own names for the ground's pictures - the same ones, drawn again and again
    // (outskirts::Options::landTextures, OwnGround::Picture::of); the next maps' after them
    // 3.0.27-beta.62 (F152): the neighbours' as well - the land past them in those
    landTextures = int(own->textures.size());
    for (size_t t = 0; t < size_t(landTextures); ++t) {
        OwnGround::Picture named;
        named.of = int(t);
        own->textures.push_back(std::move(named));
    }
    // 3.0.24-beta.92: a plain white picture - the land over the next maps in their own colours
    // (outskirts::Options::farTexture)
    if (!farPieces.empty()) {
        OwnGround::Picture white;
        white.width = white.height = 4;
        for (const size_t texels : {16u, 4u, 1u}) white.levels.emplace_back(texels, 0xFFFFFFFFu);
        farWhite = int(own->textures.size());
        own->textures.push_back(std::move(white));
    }
}

void MapWorld::OwnMaking::placeModels() {
    for (size_t i = 0; i < w.models.size(); ++i) {
        if (!ownLeftOut[i]) continue;
        perInstance[i] = nullptr;
        const rsw::Model& mo = w.models[i];
        own->leftOutOwn.insert(own->leftOutOwn.end(), mo.pos, mo.pos + 3);
        own->leftOutOwn.insert(own->leftOutOwn.end(), mo.rot, mo.rot + 3);
        own->leftOutOwn.insert(own->leftOutOwn.end(), mo.scale, mo.scale + 3);
    }
    own->models = own_models::place(w.models, perInstance, full.width, full.height, full.zoom,
                                    modelTextureNames, &modelSides, run);
    reading.pictures(modelTextureNames, own->modelTextures);
    own->modelFiles = unsigned(modelNames.size());
    for (bool there : filesOk) own->modelFilesRead += there ? 1 : 0;
    if (w.lightKnown) {  // the way to the light as uaRO.exe turns the file's (3.0.7-beta.4)
        float way[3];
        rsw::lightWay(w.lightLongitude, w.lightLatitude, way);
        for (int k = 0; k < 3; ++k) own->toLight[k] = -way[k];
        std::copy(w.lightAmbient, w.lightAmbient + 3, own->lightAmbient);
        std::copy(w.lightDiffuse, w.lightDiffuse + 3, own->lightDiffuse);
    }
    LOG_INFO("own ground: %s's models - %u placed from %u of %u files, %u triangles, %u textures",
             name.c_str(), unsigned(w.models.size()), own->modelFilesRead, own->modelFiles,
             unsigned(own->models.indices.size() / 3), unsigned(own->modelTextures.size()));
    // 3.0.6-beta.3 (R-RSK2JR «дирка на сходах в комодо»): the ground after its models - where one rests on it, its
    // smooth patch no higher than the game's plain cells
    resting = terrain::restingOn(full, own->models);
}

void MapWorld::OwnMaking::lightCorners() {
    if (w.lightKnown) sun = terrain::sunOf(w.lightLongitude, w.lightLatitude, w.lightDiffuse, w.lightAmbient);
    ourLevel = w.waterKnown ? w.waterLevel : std::nanf("");
    corners = groundcolours::cornersOf(full, sun, own->fillerCells, ourLevel);
    groundcolours::gameCells(corners, full, sun, gameCells);  // 3.0.27-beta.66
    LOG_INFO("own ground: %s's walls lit as the game lights them - its light's way %.3f %.3f %.3f "
             "(longitude %d, latitude %d%s), diffuse %.2f %.2f %.2f, all round %.2f %.2f %.2f",
             name.c_str(), sun.way[0], sun.way[1], sun.way[2], w.lightLongitude, w.lightLatitude,
             w.lightKnown ? "" : ", none in the file: the game's", sun.diffuse[0], sun.diffuse[1],
             sun.diffuse[2], sun.ambient[0], sun.ambient[1], sun.ambient[2]);
}

void MapWorld::OwnMaking::tintRing() {
    ringTints = ringcolour::tintsOf(*merged, &own->fillerCells, &corners, landLight.any() ? &landLight : nullptr);
}

void MapWorld::OwnMaking::buildGround() {
    // 3.0.4-beta.12: the strips between the cells, none round a patch laid by hand
    const std::vector<uint8_t>* laid = reading.ground.laid.size() == full.cells.size() ? &reading.ground.laid : nullptr;
    // 3.0.27-beta.54 (prt_fild08's south cliff on TestHD 22.12: a light slit along it): straight by what others draw
    // there - the land past the edges over the filler, the ring's lids
    std::vector<uint8_t> others = own->fillerCells;
    others.resize(full.cells.size(), 0);
    for (size_t i = 0; i < own->bandCells.size() && i < others.size(); ++i)
        others[i] |= own->bandCells[i];
    reading.goOn();
    // (3.0.24-beta.62: for the near ring alone the plain one - ours drawn past the sight only)
    own->mesh = terrain::build(full, own->nearOnly ? 1 : sizeof(void*) == 8 ? 3 : 2, own->atlas, laid,
                               &resting, &sun, {}, &others, run);
    reading.goOn();
    // (3.0.24-beta.62: for the near ring alone that one is all - no second plain one)
    if (!own->nearOnly)
        own->distant = terrain::build(full, 1, own->atlas, nullptr, nullptr, &sun, {}, nullptr, run);
}

void MapWorld::OwnMaking::countCells() {
    // 3.0.20-beta.41: the grass's cells of the whole map (60 ms here, not on the renderer's thread);
    // 3.0.20-beta.42: the land's own within the map's rectangle too (the open cells it fills)
    // (3.0.24-beta.62: none for the near ring alone - the grass keeps the game's ground's)
    const auto cellsOfAll = [&] {
        own->cells = ground_cells::ofMeshes({&own->mesh, &own->distant, &own->outskirts},
                                            full.width, full.height, full.zoom, 1, 1, 1);
    };
    // 3.0.20-beta.46 (R-HGTAKK): the cells whose own texture is not green - no grass's ground
    const auto greenCells = [&] {
        std::vector<ground_cells::Picture> seen(own->textures.size());
        for (size_t i = 0; i < own->textures.size(); ++i) {
            const OwnGround::Picture& p = own->textures[i];
            if (!p.levels.empty()) seen[i] = {p.width, p.height, p.levels[0].data()};
        }
        const std::vector<uint8_t> grassy = ground_cells::grassyCells(full, seen);
        size_t bare = 0;
        if (grassy.size() == size_t(reading.ground.width) * size_t(reading.ground.height)) {
            reading.ground.bare.resize(grassy.size());
            for (size_t i = 0; i < grassy.size(); ++i) {
                reading.ground.bare[i] = grassy[i] ? uint8_t(0) : uint8_t(1);
                bare += grassy[i] ? 0 : 1;
            }
        }
        LOG_INFO("grass: %s - %zu of its %zu cells' own textures are not green (under %.2f by the "
                 "grass's measure: paving, sand, rock) - no grass on them",
                 name.c_str(), bare, grassy.size(), double(ground_cells::kGrassy));
    };
    parallel::all(run, 2, [&](size_t k) {
        if (k) greenCells();
        else if (!own->nearOnly) cellsOfAll();
    });
    for (uint8_t r : resting) own->restingCells += r;
    own->wallLight.assign(full.cells.size() * 2, 0u);
    for (int y = 0; y < full.height; ++y)
        for (int x = 0; x < full.width; ++x)
            for (int side = 0; side < 2; ++side)
                own->wallLight[(size_t(y) * size_t(full.width) + size_t(x)) * 2 + size_t(side)] =
                    terrain::wallLight(full, x, y, side == 0, sun);
}

// 3.0.24-beta.131 (the owner 1.12: «в море корабли плавать должны, а в озерах лодки»; core/vessels): the open sea round
// the map its ships sail - its sea's frame over land sunk under the water -, and the lakes its boats keep to: off their
// shores, the cells players walk (its .gat) and every cell under a model of the map's reaching within kOver of the
// water (piers, bridges, rocks)
void MapWorld::OwnMaking::sailWaters() {
    reading.goOn();
    // 3.0.24-beta.132 (the owner: «и учти чтобы корабли не врезались»): the models standing in it kept off too (the
    // near ring's piers, rocks, moored ships)
    own->sea = vessels::seaOf(own->outskirts, own->seaFrame, full.width, full.height, full.zoom, &own->models);
    std::vector<uint8_t> keepOff(full.cells.size(), 0);
    std::vector<uint8_t> gatBytes;
    if (reading.readGame("data\\" + name + ".gat", gatBytes)) {
        std::vector<uint8_t> walk = nearring::walkOf(gatBytes, full.width, full.height);
        if (walk.size() == keepOff.size()) keepOff = std::move(walk);
    }
    constexpr float kOver = 120.0f;  // the catamaran's mast 78 and some
    const float halfW = float(full.width) / 2.0f, halfH = float(full.height) / 2.0f;
    const terrain::Mesh& mm = own->models;
    for (const terrain::Batch& b : mm.batches)
        for (uint32_t i = b.firstIndex; i + 3 <= b.firstIndex + b.indexCount; i += 3) {
            float lo[2] = {1e30f, 1e30f}, hi[2] = {-1e30f, -1e30f}, lowest = -1e30f;
            for (uint32_t k = 0; k < 3; ++k) {
                const size_t v = size_t(b.firstVertex) + size_t(mm.indices[i + k]);
                if (v >= mm.vertices.size()) continue;
                const float* p = mm.vertices[v].pos;
                const float c[2] = {p[0] / full.zoom + halfW, p[2] / full.zoom + halfH};
                for (int a = 0; a < 2; ++a)
                    lo[a] = std::min(lo[a], c[a]), hi[a] = std::max(hi[a], c[a]);
                lowest = std::max(lowest, p[1]);  // up along -y: the greatest the lowest
            }
            if (lowest < w.waterLevel - kOver) continue;  // high over it: a bridge's deck
            const int x0 = std::max(int(std::floor(lo[0])), 0);
            const int y0 = std::max(int(std::floor(lo[1])), 0);
            const int x1 = std::min(int(std::floor(hi[0])), full.width - 1);
            const int y1 = std::min(int(std::floor(hi[1])), full.height - 1);
            for (int y = y0; y <= y1; ++y)
                for (int x = x0; x <= x1; ++x)
                    keepOff[size_t(y) * size_t(full.width) + size_t(x)] = 1;
        }
    own->lakes = vessels::lakesOf(full, w.waterLevel, w.waveHeight, own->sea, keepOff);
    size_t room = 0;
    for (const vessels::Lake& l : own->lakes) room += l.roomCells.size();
    LOG_INFO("vessels: %s - the open sea round it %zu squares of %d cells for ships; %zu "
             "lake(s) for boats, %zu cells of room", name.c_str(), own->sea.openCount(),
             vessels::kSeaStep, own->lakes.size(), room);
}

void MapWorld::OwnMaking::holdSnow() {
    if (!reading.wantHold()) return;  // 3.0.27-beta.51
    const float halfW = float(full.width) * 0.5f, halfH = float(full.height) * 0.5f;
    reading.hold = merged ? snowhold::of(merged->g, merged->pit, halfW + float(merged->ox), halfH + float(merged->oy))
                          : snowhold::of(full, own->pits, halfW, halfH);
    snowhold::addLand(reading.hold, own->outskirts, full.width, full.height);  // 3.0.27-beta.53
    reading.toldHold(merged ? "its neighbours' with it" : "its own");
    // 3.0.27-beta.58 (F125): past our map the snow stops at the water of the place, not at ours
    const size_t wet = snowhold::addWaters(reading.hold, own->water, own->nearWaterFrom, own->seaFrame,
                                           full.width, full.height);
    if (reading.hold.ownWidth)
        LOG_INFO("snow: %s - past it none under the waters there, each at its own level: over "
                 "%zu of the land's cells", name.c_str(), wet);
}

// 3.0.27-beta.58 (F121; gef_fild04 142-203,34 on TestHD 23.12: flat patches of the horizon's green under Geffen's
// wall): walls for the steps of our own ground the makers left without one - the third mesh's last chunks, drawn in the
// 3D view alone; behind what the models show there
void MapWorld::OwnMaking::closeSteps() {
    if (own->pitWalls || own->outskirts.chunks.empty()) return;
    LARGE_INTEGER from, to, hz;
    QueryPerformanceCounter(&from);
    const auto clearOf = [](const std::vector<OwnGround::Picture>& pictures) {
        return [&pictures](int which, float u, float v) {
            const size_t t = size_t(which);
            if (which < 0 || t >= pictures.size() || pictures[t].levels.empty()) return false;
            const OwnGround::Picture& p = pictures[t];
            const auto at = [](float place, int size) {
                return std::clamp(int((place - std::floor(place)) * float(size)), 0, size - 1);
            };
            const size_t row = size_t(at(v, p.height)) * size_t(p.width);
            const size_t texel = row + size_t(at(u, p.width));
            return texel < p.levels[0].size() && (p.levels[0][texel] >> 24) < 128;
        };
    };
    groundsteps::Options steps;
    if (own->nearOnly) steps.least = groundsteps::kHair;  // the game's own cells there
    steps.leftOut = &own->fillerTextures;
    steps.clear = clearOf(own->textures), steps.modelClear = clearOf(own->modelTextures);
    steps.models = &own->models, steps.sides = &modelSides;
    groundsteps::Told told;
    const terrain::Mesh walls = groundsteps::build(full, own->atlas, sun, steps, &told);
    own->stepsFrom = own->outskirts.chunks.size();
    nearring::appendMesh(own->outskirts, walls, {});
    QueryPerformanceCounter(&to);
    QueryPerformanceFrequency(&hz);
    if (told.steps || told.filled)
        LOG_INFO("own ground: %s - %zu of its steps with no wall of the makers' closed for the "
                 "3D view (%zu in the picture of a wall beside, %zu behind a model there), %zu "
                 "left as the models fill them, %zu an island's rim; %zu triangles, %.1f ms",
                 name.c_str(), told.steps, told.beside, told.behind, told.filled, told.rims,
                 walls.indices.size() / 3,
                 double(to.QuadPart - from.QuadPart) * 1000.0 / double(hz.QuadPart));
}

void MapWorld::OwnMaking::waterPictures() {
    if (waters.nearQuads || waters.farQuads || waters.farCut)
        LOG_INFO("near ring: %s - its neighbours' water, %zu cells, the next maps' %zu (kind %d), "
                 "%zu cells of it on to the shores drawn, %zu past the land drawn left out, %zu of its "
                 "corners off their level, down to where they end",
                 name.c_str(), waters.nearQuads, waters.farQuads, waters.kind, waters.farGrown, waters.farCut,
                 waters.farRun);
    // its pictures: ours, or the first watery neighbour's where we have none (3.0.24-beta.62)
    const bool ours = (w.waterKnown && own->nearWaterFrom > 0) || waters.kind < 0;
    const int waterKind = ours ? w.waterType : waters.kind;
    if (!own->water.vertices.empty()) {
        // its 32 pictures as the game reads them (FUN_004e3b80: water%d%02d.jpg under 워터; a kind it has none of: the
        // kind modulo 6), as many as there are one after another
        for (int kind : {waterKind, waterKind % 6}) {
            for (int f = 0; f < 32 && !own->water.vertices.empty(); ++f) {
                char file[40];
                std::snprintf(file, sizeof file, "\xBF\xF6\xC5\xCD\\water%d%02d.jpg", kind, f);
                OwnGround::Picture pic = reading.picture(file, false);
                if (pic.levels.empty()) break;
                own->waterPictures.push_back(std::move(pic));
            }
            if (!own->waterPictures.empty() || kind == waterKind % 6) break;
        }
        LOG_INFO("own ground: %s's %s - level %.1f, waves %.1f, %u cells, %u pictures",
                 name.c_str(), w.waterType == 4 ? "lava" : "water", w.waterLevel, w.waveHeight,
                 unsigned(own->water.vertices.size() / 4), unsigned(own->waterPictures.size()));
    }
}

void MapWorld::OwnMaking::tellGround() {
    LOG_INFO("own ground: %s - %u cells' worth in %u chunks, %u triangles, %u of %u textures, "
             "lightmaps %dx%d; %u cells under models kept no higher than the game's",
             name.c_str(), unsigned(full.cells.size()), unsigned(own->mesh.chunks.size()),
             unsigned(own->mesh.indices.size() / 3), found, unsigned(full.textures.size()),
             own->atlas.width, own->atlas.height, own->restingCells);
}

// 3.0.4-beta.20: room left in the game's memory (core/own_ground.hpp roomFor) - the far models let go, then the smooth
// ground, then all of it
own_ground::Room MapWorld::OwnMaking::fitMemory() {
    MEMORYSTATUSEX mem{};
    mem.dwLength = sizeof mem;
    const uint64_t freeBytes = GlobalMemoryStatusEx(&mem) ? mem.ullAvailVirtual : ~uint64_t(0);
    const auto bytes = [](const terrain::Mesh& m) {
        return uint64_t(m.vertices.capacity()) * sizeof(terrain::Vertex) +
               uint64_t(m.indices.capacity()) * sizeof(uint32_t);
    };
    const own_ground::Room room = own_ground::roomFor(freeBytes, bytes(own->models), bytes(own->mesh));
    if (room != own_ground::Room::Whole) {
        own->models = terrain::Mesh();
        std::vector<OwnGround::Picture>().swap(own->modelTextures);
        own->outskirts = terrain::Mesh();  // 3.0.20-beta.30
        own->waterFlat = terrain::Mesh();  // 3.0.24-beta.129: the game's water near then
        // 3.0.20-beta.42: and the sea with it - without the land the sea lay round the dry sides too
        std::vector<float>().swap(own->seaFrame);
        own->sea = vessels::SeaGrid();  // 3.0.24-beta.131: no ships on a sea not drawn
        std::vector<uint8_t>().swap(own->edgeCorners);
    }
    own->seaBlocks = own_ground::seaBlocksOf(own->seaFrame, float(outskirts::kSeaTile) * full.zoom);
    if (room == own_ground::Room::Coarse) {  // the plain ground near too (distant empty: mesh all)
        own->mesh = std::move(own->distant);
        own->distant = terrain::Mesh();
    }
    if (sizeof(void*) == 4 || room != own_ground::Room::Whole)
        LOG_INFO("own ground: %s - %u MB of the game's memory free with it made%s", name.c_str(),
                 unsigned(freeBytes >> 20),
                 room == own_ground::Room::NoModels ? ": the far models let go"
                 : room == own_ground::Room::Coarse ? ": the far models and the smooth ground let go"
                 : room == own_ground::Room::None   ? ": none of it - the game's own ground"
                                                    : "");
    if (room == own_ground::Room::None) own.reset();
    if (whiteRisk) own.reset();  // 3.0.18-beta.204
    // 3.0.23-beta.6: for its walls alone - the far models and the water not wanted (the game's own, as with «Своя
    // земля» off); none of its walls built: nothing to draw
    // 3.0.24-beta.62: for the near ring alone and none of it built (no neighbour read): nothing to draw
    if (own && own->nearOnly && !own->nearRing) own.reset();
    if (own && own->wallsOnly) {
        own->models = terrain::Mesh();
        std::vector<OwnGround::Picture>().swap(own->modelTextures);
        std::vector<OwnGround::Picture>().swap(own->waterPictures);
        own->water = decltype(own->water)();
        if (!own->pitWalls) own.reset();
        else
            LOG_INFO("own ground: %s - read for the 3D view's room walls alone («Своя земля» off): "
                     "the game's ground stays its own", name.c_str());
    }
    return room;
}

void MapWorld::OwnMaking::castSun(own_ground::Room room) {
    reading.goOn();
    const bool made = run && room == own_ground::Room::Whole;  // (else some of it is let go)
    own->sunCasters = made ? std::move(casters) : sunCastersOf(*own);
    if (!made) own->sunTops = sunTopsOf(*own);
    own->sunMade = true;
}

// what the map's own is given without: let go by the thread once the map is given
void MapWorld::OwnMaking::leaveTheRest() {
    if (!run) return;  // (no memory to spare without: gone here)
    reading.after.push_back(std::make_shared<std::vector<NearMap>>(std::move(nearMaps)));
    reading.after.push_back(std::shared_ptr<nearring::Merged>(std::move(merged)));
    reading.after.push_back(std::shared_ptr<nearring::FarGround>(std::move(farGround)));
}

}  // namespace uagfx::gpu
