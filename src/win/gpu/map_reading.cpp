#include "win/gpu/map_reading.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>
#include <numeric>

#include "core/airships.hpp"
#include "core/cave_vault.hpp"
#include "core/full_colour.hpp"
#include "core/ground_cells.hpp"
#include "core/jpeg_image.hpp"
#include "core/outdoors.hpp"
#include "core/pack_source.hpp"
#include "core/pit_walls.hpp"
#include "core/sleigh.hpp"
#include "core/snow_hold.hpp"
#include "core/text.hpp"
#include "core/vessels.hpp"
#include "win/log.hpp"

namespace uagfx::gpu {

using text::lower;

namespace {

// its mipmaps after its first level, each half of the one before
void addLevels(OwnGround::Picture& p) {
    for (int w = p.width, h = p.height; !p.levels.empty() && (w > 1 || h > 1);) {
        std::vector<uint32_t> half;
        int hw = 0, hh = 0;
        full_colour::halve(p.levels.back(), w, h, half, hw, hh);
        if (half.empty()) break;
        p.levels.push_back(std::move(half));
        w = hw, h = hh;
    }
}

unsigned readOf(const std::vector<OwnGround::Picture>& pictures) {
    unsigned n = 0;
    for (const OwnGround::Picture& p : pictures) n += p.levels.empty() ? 0 : 1;
    return n;
}

}  // namespace

void MapWorld::Reading::make() {
    kept.files.of(dir);
    readWorld();
    readAirship();
    readVessels();
    readSleigh();
    if (ok) {
        readGround();
        makeOwn();
        holdAlone();
        readRooms();
        readBeds();
        readPosts();
    }
    readEaves();
    readWalls();
    raiseWalls();
    give();
}

void MapWorld::Reading::goOn() {
    bool left = false;
    {
        win::Locked l(shared.lock);
        left = shared.stop || shared.reads.leave();
    }
    if (left) throw ReadLeft{};
}

void MapWorld::Reading::withHelpers() {
    if (sizeof(void*) != 8 || ahead) return;
    if (!kept.helpers) {
        SYSTEM_INFO si{};
        GetSystemInfo(&si);
        kept.helpers = std::make_unique<Helpers>(parallel::helpersOf(int(si.dwNumberOfProcessors)));
        LOG_INFO("map objects: the world round a map read by %d thread(s) (%lu of the processor's)",
                 kept.helpers->count() + 1, static_cast<unsigned long>(si.dwNumberOfProcessors));
    }
    run = kept.helpers->asked();
}

MapWorld::Wishes MapWorld::Reading::lookAt(mapreads::Look at) {
    win::Locked l(shared.lock);
    shared.reads.look(at);
    return shared.reads.ahead() ? shared.ahead : shared.wishes;
}

bool MapWorld::Reading::readGame(const std::string& given, std::vector<uint8_t>& out) {
    goOn();
    return kept.files.read(given, out);
}

bool MapWorld::Reading::readModel(const std::string& file, rsm::Model& into) {
    std::vector<uint8_t> bytes;
    std::string why;
    if (readGame("data\\model\\" + file, bytes) && rsm::parse(bytes.data(), bytes.size(), into, why)) return true;
    into = {};
    return false;
}

OwnGround::Picture MapWorld::Reading::picture(const std::string& file, bool keyed, bool mips) {
    OwnGround::Picture pic;
    std::vector<uint8_t> tb;
    std::vector<uint32_t> argb;
    int pw = 0, ph = 0;
    bool alpha = false;
    const std::string low = lower(file);
    const bool tga = low.size() > 4 && low.compare(low.size() - 4, 4, ".tga") == 0;
    const bool jpg = low.size() > 4 && low.compare(low.size() - 4, 4, ".jpg") == 0;  // the water's
    if (!readGame("data\\texture\\" + file, tb) ||
        !(tga   ? pack::decodeTga(tb.data(), tb.size(), argb, pw, ph, alpha)
          : jpg ? jpeg::decode(tb.data(), tb.size(), argb, pw, ph)
                : pack::decodeBmp(tb.data(), tb.size(), argb, pw, ph)) ||
        pw <= 0 || ph <= 0)
        return pic;
    // keyed to the game's own see-through texel (0x0421 in its 16 bits): the AI textures know it
    if (keyed && !tga) pic.keyed = full_colour::keyMagenta(argb);
    pic.width = pw;
    pic.height = ph;
    pic.levels.push_back(std::move(argb));
    if (mips) addLevels(pic);
    return pic;
}

void MapWorld::Reading::pictures(const std::vector<std::string>& names, std::vector<OwnGround::Picture>& into,
                                 OwnGround::Picture (*fit)(OwnGround::Picture)) {
    const size_t from = into.size();
    into.resize(from + names.size());
    parallel::all(run, names.size(), [&](size_t k) {
        into[from + k] = fit ? fit(picture(names[k], true)) : picture(names[k], true);
    });
}

bool mayCover(const OwnGround::Picture& p) {
    size_t k = 0;
    while (k + 1 < p.levels.size() && std::max(p.width >> k, p.height >> k) > 64) ++k;
    const int pw = std::max(p.width >> k, 1), ph = std::max(p.height >> k, 1);
    return k < p.levels.size() && p.levels[k].size() >= size_t(pw) * size_t(ph) &&
           outskirts::plainPicture(p.levels[k].data(), pw, ph);
}

OwnGround::Picture smallPicture(OwnGround::Picture p) {
    while ((p.width > nearring::kNearTexels || p.height > nearring::kNearTexels) && p.levels.size() > 1) {
        p.levels.erase(p.levels.begin());
        p.width = std::max(p.width >> 1, 1), p.height = std::max(p.height >> 1, 1);
    }
    return p;
}

void MapWorld::Reading::readWorld() {
    std::vector<uint8_t> bytes;
    std::string from, error;
    kept.files.readWhole("data\\" + name + ".rsw", bytes, from);
    if (from.empty()) {
        LOG_INFO("map objects: %s.rsw is in neither the data folder nor DATA.INI's archives", name.c_str());
    } else if (!rsw::parse(bytes.data(), bytes.size(), w, error)) {
        LOG_INFO("map objects: %s.rsw (%s): %s", name.c_str(), from.c_str(), error.c_str());
    } else {
        ok = true;
        unsigned torches = 0, hidden = 0;
        for (const rsw::Effect& e : w.effects) {
            torches += e.id == 47;
            hidden += e.id > 629;
        }
        LOG_INFO("map objects: %s from %s - %u lamps, %u effects (%u torches, %u the game does not show)",
                 name.c_str(), from.c_str(), unsigned(w.lights.size()), unsigned(w.effects.size()), torches,
                 hidden);
    }
}

// a model of the game's by itself, at the middle with no turn, with its pictures; false: not read, and why
bool MapWorld::Reading::readAlone(const char* file, float scale, AirshipModel& into, std::string& why) {
    std::vector<uint8_t> bytes;
    rsm::Model model;
    if (!readGame(std::string("data\\model\\") + file, bytes) || !rsm::parse(bytes.data(), bytes.size(), model, why)) {
        if (why.empty()) why = "not among the game's files";
        return false;
    }
    rsw::Model at;
    at.file = file;
    at.scale[0] = at.scale[1] = at.scale[2] = scale;
    std::vector<std::string> names;
    into.mesh = own_models::place({at}, {&model}, 1, 1, 10.0f, names);
    pictures(names, into.pictures);
    return true;
}

// 3.0.24-beta.74 (the owner 29.11: «сделай просто дерижабли и чтобы их было видно на картах, чтобы они медленно
// двигались в небе»): the airship's model and pictures with the run's first map - Izlude's own (core/airships kModel);
// the renderer turns and moves it
void MapWorld::Reading::readAirship() {
    if (kept.airshipTried) return;
    auto model = std::make_shared<AirshipModel>();
    std::string why;
    if (readAlone(airships::kModel, 1.0f, *model, why)) {
        LOG_INFO("airships: the model read - %u triangles, %u of %u pictures",
                 unsigned(model->mesh.indices.size() / 3), readOf(model->pictures), unsigned(model->pictures.size()));
        win::Locked l(shared.lock);
        shared.airship = std::move(model);
    } else {
        LOG_INFO("airships: the model not read (%s)", why.c_str());
    }
    kept.airshipTried = true;
}

// 3.0.24-beta.131 (the owner 1.12: «в море корабли плавать должны, а в озерах лодки»; core/vessels): the ships' and the
// boats' models and pictures with the run's first map, each at its kind's scale
void MapWorld::Reading::readVessels() {
    if (kept.vesselsTried) return;
    auto models = std::make_shared<VesselModels>();
    unsigned read = 0, triangles = 0;
    std::string missing;
    const auto readOne = [&](const vessels::Kind& kind, AirshipModel& into) {
        std::string why;
        if (readAlone(kind.file, kind.scale, into, why)) ++read, triangles += unsigned(into.mesh.indices.size() / 3);
        else missing += (missing.empty() ? "" : ", ") + why;
    };
    for (int k = 0; k < vessels::kShipKinds; ++k) readOne(vessels::kShips[k], models->ships[k]);
    for (int k = 0; k < vessels::kBoatKinds; ++k) readOne(vessels::kBoats[k], models->boats[k]);
    LOG_INFO("vessels: %u of %d models read (ships and boats), %u triangles%s%s", read,
             vessels::kShipKinds + vessels::kBoatKinds, triangles, missing.empty() ? "" : "; not read: ",
             missing.c_str());
    win::Locked l(shared.lock);
    shared.vessels = std::move(models);
    kept.vesselsTried = true;
}

// 3.0.25-beta.46 (the owner 12.12 «делай 1,4,5,6»; core/sleigh): Lutie's sleigh, its reindeer and Santa with the run's
// first map - the model as the airship's at kScale, the NPCs' sprites as the game has them (their palette pictures with
// mipmaps, their actions)
void MapWorld::Reading::readSleigh() {
    if (kept.sleighTried) return;
    auto model = std::make_shared<SleighModel>();
    std::string why;
    readAlone(sleigh::kModel, sleigh::kScale, model->sleigh, why);
    const auto sprite = [&](const char* base, SleighModel::Sprite& into) {
        std::vector<uint8_t> sb, ab;
        spritefile::Sprite sp;
        if (!readGame(std::string(base) + ".spr", sb) || !readGame(std::string(base) + ".act", ab) ||
            !spritefile::readSpr(std::string(sb.begin(), sb.end()), sp) ||
            !spritefile::readAct(std::string(ab.begin(), ab.end()), into.act))
            return false;
        for (const spritefile::Image& im : sp.palette) {
            OwnGround::Picture pic;
            pic.width = im.w;
            pic.height = im.h;
            if (im.w > 0 && im.h > 0) pic.levels.push_back(im.argb);
            addLevels(pic);
            into.pictures.push_back(std::move(pic));
        }
        return !into.pictures.empty() && !into.act.actions.empty();
    };
    const bool deer = sprite(sleigh::kReindeerSprite, model->reindeer);
    const bool santa = sprite(sleigh::kSantaSprite, model->santa);
    LOG_INFO("sleigh: Lutie's sleigh read - %u triangles, %u of %u pictures%s%s; its reindeer %s, Santa %s",
             unsigned(model->sleigh.mesh.indices.size() / 3), readOf(model->sleigh.pictures),
             unsigned(model->sleigh.pictures.size()), why.empty() ? "" : " - ", why.c_str(),
             deer ? "read" : "not read", santa ? "read" : "not read");
    if (!deer) model->reindeer = SleighModel::Sprite{};
    if (!santa) model->santa = SleighModel::Sprite{};
    win::Locked l(shared.lock);
    shared.sleigh = std::move(model);
    kept.sleighTried = true;
}

bool MapWorld::Reading::wantHold() {
    if (!holdLooked) {
        wished.snowHold = lookAt(mapreads::Look::Snow).snowHold;
        holdLooked = true;
    }
    return wished.snowHold && outdoors(name);
}

void MapWorld::Reading::toldHold(const char* whose) const {
    LOG_INFO("snow: %s - its ground's own hold of it by its slopes, %dx%d cells (%s), the land's past it %dx%d",
             name.c_str(), hold.width - 2 * snowhold::kMargin, hold.height - 2 * snowhold::kMargin, whose,
             hold.landWidth, hold.landHeight);
}

MapWorld::Reading::Stands MapWorld::Reading::standsOf(bool eavesToo, bool postsToo) {
    Stands out;
    out.eaves = eavesToo, out.posts = postsToo;
    if (eavesToo || postsToo) try {
        std::map<std::string, std::vector<size_t>> byFile;
        for (size_t i = 0; i < w.models.size(); ++i) byFile[lower(w.models[i].file)].push_back(i);
        garlands::Finder finder;
        const auto floor = [&](float x, float z, float& y) {
            return ground_heights::heightAt(ground, x, z, y);
        };
        std::vector<float> corners;
        unsigned eaveFiles = 0;
        const ULONGLONG postsFrom = GetTickCount64();
        for (const auto& [key, instances] : byFile) {
            const bool plant = garlands::plantModel(w.models[instances.front()].file);
            if (plant && !postsToo) continue;  // the garlands: its plants' none
            rsm::Model model;
            readModel(w.models[instances.front()].file, model);
            eaveFiles += plant ? 0u : 1u;
            for (size_t i : instances) {
                corners.clear();
                for (const rsm::Face& f : model.faces)
                    for (int k = 0; k < 3; ++k) {
                        float p[3] = {f.pos[k][0], f.pos[k][1], f.pos[k][2]};
                        rsw::placeInMap(w.models[i], p);
                        corners.insert(corners.end(), p, p + 3);
                    }
                if (eavesToo && !plant) finder.noteDraw(corners, floor);
                snowdrifts::Foot foot;
                float lowest = 0.0f, groundY = 0.0f;
                // standing: its lowest point no higher than kPostGround over the ground there (up is -y)
                if (postsToo && snowdrifts::postOf(corners, foot, lowest) && floor(foot.x, foot.z, groundY) &&
                    lowest >= groundY - snowdrifts::kPostGround)
                    out.feet.push_back(foot);
            }
        }
        if (eavesToo) {
            out.bulbs = finder.bulbs();
            out.icicles = finder.icicles();
            LOG_INFO("map objects: %s - %u garland bulbs and %u icicles along its roofs' eaves (%u of its %u "
                     "models' files, its plants' none)",
                     name.c_str(), unsigned(out.bulbs.size()), unsigned(out.icicles.size()), eaveFiles,
                     unsigned(w.models.size()));
        }
        if (postsToo)
            LOG_INFO("map objects: %s - %u posts, lamps and thin trees standing on its ground (of its %u "
                     "models, %u files) - the drifts heap round their feet; %llu ms",
                     name.c_str(), unsigned(out.feet.size()), unsigned(w.models.size()),
                     unsigned(byFile.size()), static_cast<unsigned long long>(GetTickCount64() - postsFrom));
    } catch (const std::bad_alloc&) {
        out.bulbs.clear();
        out.icicles.clear();
        out.feet.clear();
        LOG_INFO("map objects: %s - no room to read its models for the garlands and the drifts: none", name.c_str());
    }
    return out;
}

void MapWorld::Reading::beginStands() {
    if (!run) return;
    const Wishes told = [&] {  // not looked at yet: another may still be told
        win::Locked l(shared.lock);
        return shared.wishes;
    }();
    const bool eavesToo = told.eaves && town(name), postsToo = told.driftPosts && outdoors(name);
    if ((eavesToo || postsToo) && !ground.corners.empty())
        standsBranch.begin([this, eavesToo, postsToo] { stands = standsOf(eavesToo, postsToo); });
}

void MapWorld::Reading::readGround() {
    std::string why;
    kept.files.readWhole("data\\" + name + ".gnd", gb, gfrom);
    if (gfrom.empty())
        LOG_INFO("map objects: %s.gnd is in neither the data folder nor DATA.INI's archives", name.c_str());
    else if (!ground_heights::parse(gb.data(), gb.size(), ground, why))
        LOG_INFO("map objects: %s.gnd (%s): %s", name.c_str(), gfrom.c_str(), why.c_str());
    wished.settings = lookAt(mapreads::Look::Ground).settings;
    // 3.0.29-beta.27: in the game's own process (Direct3D 11) by the room its memory has
    part = mapwishes::partOf(wished.settings, kindOf(name));
    inGame = sizeof(void*) == 4 && part == mapwishes::Part::Ring;
    if (inGame) {
        MEMORYSTATUSEX mem{};
        mem.dwLength = sizeof mem;
        const uint64_t freeBytes = GlobalMemoryStatusEx(&mem) ? mem.ullAvailVirtual : 0;
        room4 = own_ground::ringRoom(freeBytes);
        LOG_INFO("near ring: %s - %u MB of the game's memory free: %s", name.c_str(), unsigned(freeBytes >> 20),
                 room4 == own_ground::RingRoom::Ring   ? "the maps round it read"
                 : room4 == own_ground::RingRoom::Land ? "the plain land and the sea alone, no neighbours"
                                                       : "nothing read past its edges (the launcher's "
                                                         "4 GB mark of uaRO.exe gives it room)");
    }
    nearRing = wished.settings.nearRing && room4 == own_ground::RingRoom::Ring;
}

// 3.0.4-beta.10: the own ground - its whole .gnd, its textures. 3.0.4-beta.20: no room for it in the game's memory
// (32-bit) - the game's own ground, the game goes on. 3.0.23-beta.6: or, «Своя земля» off, for the 3D view's walls of a
// map under a roof alone. 3.0.24-beta.62 (the owner: «всем»): «Своя земля» off, outdoors - read for the near ring
// alone: the neighbours' ground, ours past the game's sight, the models and the water there (the game's ground kept)
void MapWorld::Reading::makeOwn() {
    if (part == mapwishes::Part::None || room4 == own_ground::RingRoom::None || gfrom.empty()) return;
    try {
        gnd::Ground full;
        std::string why;
        if (!gnd::parse(gb.data(), gb.size(), full, why)) {
            LOG_INFO("own ground: %s.gnd (%s): %s", name.c_str(), gfrom.c_str(), why.c_str());
            return;
        }
        own = std::make_unique<OwnGround>();
        own->wallsOnly = part == mapwishes::Part::Walls;
        own->nearOnly = part == mapwishes::Part::Ring;
        withHelpers();
        beginStands();
        OwnMaking(*this, std::move(full)).make();
    } catch (const std::bad_alloc&) {
        own.reset();
        LOG_INFO("own ground: %s - no room for it in the game's memory: the game's own ground", name.c_str());
    }
}

void MapWorld::Reading::holdAlone() {
    if (holdLooked || !wantHold() || gfrom.empty()) return;  // 3.0.27-beta.51: no own ground made
    try {
        gnd::Ground lite;
        std::string why;
        if (gnd::parse(gb.data(), gb.size(), lite, why)) {
            outskirts::Options filler;
            filler.water = w.waterKnown;
            filler.waterLevel = w.waterLevel;
            hold = snowhold::of(lite, outskirts::pitsOf(lite, filler), float(lite.width) * 0.5f,
                                float(lite.height) * 0.5f);
            toldHold("its own, the game's ground");
        }
    } catch (const std::bad_alloc&) {
        hold = snowhold::Map{};
        LOG_INFO("snow: %s - no room for its ground's own hold of it: by the picture's depth", name.c_str());
    }
}

// 3.0.20-beta.53 (the owner's «делай 1-9», 8 - «трава не на камне у всех»): beta.46's mask of the cells whose own
// texture is not green - where the own ground did not give it (it is off or was not made; Direct3D 11 has none): the
// ground's file once more, its tops' textures read one at a time, none kept. 3.0.20-beta.54: and a dungeon's own rock
// for the 3D view's vault, the same way
void MapWorld::Reading::readRooms() {
    const bool wantBare = ground.width > 0 && ground.bare.empty() && grassGrows(name);
    const bool wantRock = cave_vault::forMap(name);
    // 3.0.20-beta.57 (R-J3GKD9): a house's rooms - its floors joined side to side
    const bool wantRooms = cave_vault::ceilingFor(name, outdoors(name));
    // 3.0.23-beta.8: Direct3D 11's room walls - their mesh alone (no own ground there)
    wished.settings.flatWalls = lookAt(mapreads::Look::FlatWalls).settings.flatWalls;
    const bool wantFlat = wished.settings.flatWalls && wished.settings.roomWalls && pitwalls::wallsFor(name);
    if (gfrom.empty() || !(wantBare || wantRock || wantRooms || wantFlat)) return;
    try {
        gnd::Ground lite;
        std::string why;
        if (!gnd::parse(gb.data(), gb.size(), lite, why)) return;
        if (wantFlat) {
            flatWallsMesh = pitwalls::build(lite, terrain::lightmapAtlas(lite), terrain::Sun{},
                                            cave_vault::kCeilingFlat);
            if (!flatWallsMesh.indices.empty())
                LOG_INFO("map objects: %s - its room walls for the 3D view, %u faces (Direct3D 11's, flat in "
                         "the walls' colour; [view3d] room_walls)", name.c_str(),
                         unsigned(flatWallsMesh.indices.size() / 6));
        }
        if (wantRooms) {
            roomsOfMap = rooms::build(lite);
            float lowest = 0.0f, highest = 0.0f;
            for (int r = 1; r <= roomsOfMap.count; ++r) {
                const float up = roomsOfMap.floor[size_t(r)];
                lowest = r == 1 ? up : std::min(lowest, up);
                highest = r == 1 ? up : std::max(highest, up);
            }
            LOG_INFO("map objects: %s is %d room(s) side by side (floors joined side to side, %d cells at "
                     "least), their floors %.0f to %.0f up - the 3D view's ceiling over each one's own "
                     "floor, the one the player is in drawn alone ([view3d] one_room)",
                     name.c_str(), roomsOfMap.count, rooms::kLeastCells, double(lowest), double(highest));
        }
        if (wantRock) vaultRock(lite);
        if (wantBare && lite.width == ground.width && lite.height == ground.height) bareCells(lite);
    } catch (const std::bad_alloc&) {
        if (wantBare) ground.bare.clear();
        rock = VaultRock{};
        roomsOfMap = rooms::Map{};
        LOG_INFO("map objects: %s - no room to read its ground's textures: the grass by the screen's colour "
                 "alone, the vault's own stone", name.c_str());
    }
}

// a dungeon's own rock (cave_vault::rockPatch): its colour, a patch of it with its mipmaps
void MapWorld::Reading::vaultRock(const gnd::Ground& lite) {
    OwnGround::Picture held;  // the one picture in memory: the last asked for - the patch's, if any
    const cave_vault::Patch found =
        cave_vault::rockPatch(lite, [&](size_t texture, ground_cells::Picture& out) {
            held = picture(lite.textures[texture], true, false);
            if (held.levels.empty()) return false;
            out = {held.width, held.height, held.levels[0].data()};
            return true;
        });
    rock.known = found.known;
    rock.texels = found.texels;
    std::copy(found.mean, found.mean + 3, rock.mean);
    if (found.side > 0 && !held.levels.empty() && found.x + found.side <= held.width &&
        found.y + found.side <= held.height) {
        std::vector<uint32_t> cut(size_t(found.side) * size_t(found.side));
        for (int y = 0; y < found.side; ++y)
            std::copy_n(held.levels[0].data() + size_t(found.y + y) * size_t(held.width) +
                            size_t(found.x),
                        size_t(found.side), cut.data() + size_t(y) * size_t(found.side));
        rock.patch.width = rock.patch.height = found.side;
        rock.patch.levels.push_back(std::move(cut));
        addLevels(rock.patch);
    }
    if (found.side > 0)
        LOG_INFO("map objects: %s's own rock for the 3D view's vault - a patch of %dx%d texels of "
                 "its ground's %s (at %d, %d), %.1f units of the world across, its colour %.2f %.2f "
                 "%.2f", name.c_str(), found.side, found.side,
                 lite.textures[size_t(found.texture)].c_str(), found.x, found.y,
                 double(float(found.side) / found.texels), double(found.mean[0]),
                 double(found.mean[1]), double(found.mean[2]));
    else if (found.known)
        LOG_INFO("map objects: %s's ground has no patch of rock large enough for the 3D view's vault "
                 "- its rock's colour alone (%.2f %.2f %.2f) on the vault's own stone", name.c_str(),
                 double(found.mean[0]), double(found.mean[1]), double(found.mean[2]));
    else
        LOG_INFO("map objects: %s's ground shows no rock of its own (or its pictures were not read) "
                 "- the 3D view's vault as before", name.c_str());
}

// the cells no grass grows on
void MapWorld::Reading::bareCells(const gnd::Ground& lite) {
    OwnGround::Picture held;  // the one picture in memory
    size_t read = 0, missing = 0;
    int waits = 0;
    const std::vector<uint8_t> grassy = ground_cells::grassyCells(
        lite, [&](size_t texture, ground_cells::Picture& out) {
            held = picture(lite.textures[texture], true, false);
            // the game's archives may be busy while it loads the map (3.0.18-beta.204): once more
            for (; held.levels.empty() && waits < 3; ++waits) {
                Sleep(250);
                held = picture(lite.textures[texture], true, false);
            }
            if (held.levels.empty()) {
                ++missing;
                return false;
            }
            ++read;
            out = {held.width, held.height, held.levels[0].data()};
            return true;
        });
    size_t bare = 0;
    ground.bare.resize(grassy.size());
    for (size_t i = 0; i < grassy.size(); ++i) {
        ground.bare[i] = grassy[i] ? uint8_t(0) : uint8_t(1);
        bare += grassy[i] ? 0 : 1;
    }
    LOG_INFO("grass: %s - %zu of its %zu cells' own textures are not green (under %.2f by the grass's "
             "measure: paving, sand, rock) - no grass on them; without the own ground: %zu of its "
             "tops' textures read one at a time, %zu not found (their cells as before)",
             name.c_str(), bare, grassy.size(), double(ground_cells::kGrassy), read, missing);
}

const rsm::Model& MapWorld::Reading::modelOf(const std::string& file) {
    const auto [at, fresh] = readModels.try_emplace(lower(file));
    if (fresh) readModel(file, at->second);
    return at->second;
}

// 3.0.1-beta.3 (R-SA3W7Y): its flower beds' tops, the grass's ground too - each bed's model read once
void MapWorld::Reading::readBeds() {
    for (const rsw::Model& m : w.models) {
        if (!grass_beds::bedModel(m.file)) continue;
        for (const grass_beds::Box& b : grass_beds::place(modelOf(m.file), m)) beds.push_back(b);
    }
    if (!beds.empty())
        LOG_INFO("map objects: %u flower beds' tops on %s - the grass grows on them", unsigned(beds.size()),
                 name.c_str());
}

// 3.0.20-beta.46 (R-3T9MZC «колоны как будто в воздухе», pay_dun00): a dungeon's posts - its models that stand tall and
// wide-topped (cave_vault::postOf); the 3D view's vault comes down to those that reach its walls' height
void MapWorld::Reading::readPosts() {
    if (!cave_vault::postsFor(name)) return;  // 3.0.24-beta.11: not Comodo's lamp posts (R-BYS7WU)
    for (const rsw::Model& m : w.models) {
        cave_vault::Post post;
        if (cave_vault::postOf(modelOf(m.file), m, post)) posts.push_back(post);
    }
    LOG_INFO("map objects: %u of %s's %u models stand as posts (tall, wide-topped) - the 3D view's vault "
             "comes down to those that reach its walls' height",
             unsigned(posts.size()), name.c_str(), unsigned(w.models.size()));
}

// what stands on its ground for the garlands, the icicles and the drifts: made beside the ground, or here
void MapWorld::Reading::readEaves() {
    const Wishes now = lookAt(mapreads::Look::Eaves);
    wished.eaves = now.eaves;
    wished.driftPosts = now.driftPosts;  // 3.0.25-beta.35
    const bool eavesHere = ok && wished.eaves && town(name) && !ground.corners.empty();
    const bool postsHere = ok && wished.driftPosts && outdoors(name) && !ground.corners.empty();
    standsBranch.join();
    if (stands.eaves != eavesHere || stands.posts != postsHere) stands = standsOf(eavesHere, postsHere);
}

// 3.0.20-beta.52 (the owner's «делай 1-9», 5): indoors - a house, a castle's hall - the walls' height by its tall
// models, for the 3D view's ceiling where the ground makes no walls
void MapWorld::Reading::readWalls() {
    if (!ok || !cave_vault::ceilingFor(name, outdoors(name))) return;
    try {
        std::vector<float> tall;
        // 3.0.20-beta.54: and their upper part's colour, the ceiling's - each texture's mean colour read once
        cave_vault::Tone tone;
        std::map<std::string, cave_vault::Mean> meanOf;
        for (const rsw::Model& m : w.models) {
            const rsm::Model& model = modelOf(m.file);
            const float h = cave_vault::tallOf(model, m);
            if (h < cave_vault::kPostLeast) continue;
            tall.push_back(h);
            std::vector<cave_vault::Mean> means(model.textures.size());
            for (size_t t = 0; t < model.textures.size(); ++t) {
                const auto [known, fresh] = meanOf.try_emplace(lower(model.textures[t]));
                if (fresh) {
                    const OwnGround::Picture pic = picture(model.textures[t], true, false);
                    if (!pic.levels.empty())
                        known->second = cave_vault::meanOf(pic.levels[0].data(), pic.levels[0].size());
                }
                means[t] = known->second;
            }
            cave_vault::wallTone(model, m, means, tone);
        }
        walls = cave_vault::wallsByModels(tall);
        wallsColourKnown = cave_vault::toneOf(tone, wallsColour);
        LOG_INFO("map objects: %s is indoors - %u of its %u models stand tall, the walls' height by them %.0f, "
                 "their upper part's colour %.2f %.2f %.2f%s (the 3D view's ceiling; %u of their textures read)",
                 name.c_str(), unsigned(tall.size()), unsigned(w.models.size()), double(walls),
                 double(wallsColour[0]), double(wallsColour[1]), double(wallsColour[2]),
                 wallsColourKnown ? "" : " - not known", unsigned(meanOf.size()));
    } catch (const std::bad_alloc&) {
        wallsColourKnown = false;
        LOG_INFO("map objects: %s - no room to read its walls' textures: the ceiling in its plain stone", name.c_str());
    }
}

// 3.0.22-beta.22 (R-GK3ZCT): the pits' walls up to the room's ceiling - its walls' height by the models, as the 3D
// view's ceiling over the room's floor (cave_vault::buildCeiling)
void MapWorld::Reading::raiseWalls() {
    const float tall = walls > 0.0f ? walls + cave_vault::kCeilingOver : cave_vault::kCeilingFlat;
    if (!flatWallsMesh.indices.empty()) pitwalls::raise(flatWallsMesh, tall);  // 3.0.23-beta.8: Direct3D 11's likewise
    if (own && own->pitWalls) {
        pitwalls::raise(own->outskirts, tall);
        LOG_INFO("own ground: %s - its pits' walls %.0f high (the ceiling's)", name.c_str(), double(tall));
    }
}

// the read given to the frame's next poll (MapWorld::poll), or kept for the player's coming there
void MapWorld::Reading::give() {
    if (own) try {  // 3.0.27-beta.73: here, where there is time
        const bool theirs = run && own->models.vertices.size() == middlesOf;  // (else let go meanwhile)
        own->modelMiddles = theirs ? std::move(middles) : own_models::Middles(own->models);
    } catch (const std::bad_alloc&) {
        LOG_INFO("own ground: %s - no room for its models' middles: the game's colours not learnt", name.c_str());
    }
    auto read = std::make_unique<Read>();
    read->name = name;
    read->ahead = ahead;
    read->wishes = wished;
    read->ok = ok;
    read->world = std::move(w);
    read->ground = std::move(ground);
    read->beds = std::move(beds);
    read->posts = std::move(posts);
    read->garlands = std::move(stands.bulbs);   // 3.0.25-beta.6
    read->icicles = std::move(stands.icicles);  // 3.0.25-beta.13
    read->driftFeet = std::move(stands.feet);   // 3.0.25-beta.35
    read->snowHold = std::move(hold);           // 3.0.27-beta.51
    read->walls = walls;
    std::copy(wallsColour, wallsColour + 3, read->wallsColour);
    read->wallsColourKnown = wallsColourKnown;
    read->rock = std::move(rock);
    read->rooms = std::move(roomsOfMap);
    read->flatWalls = std::move(flatWallsMesh);  // 3.0.23-beta.8
    read->own = std::move(own);
    mapreads::Given given = mapreads::Given::None;
    {
        win::Locked l(shared.lock);
        given = shared.reads.done(serial);
        read->serial = serial;
        if (given != mapreads::Given::None)
            read.swap(given == mapreads::Given::Asked ? shared.done : shared.kept);  // the one before gone here
    }
    if (ahead)
        LOG_INFO("map objects: %s read ahead in %llu ms - %s", name.c_str(),
                 static_cast<unsigned long long>(GetTickCount64() - begun),
                 given == mapreads::Given::Kept    ? "kept till the player comes there"
                 : given == mapreads::Given::Asked ? "the player is there already"
                                                   : "not wanted any more");
}

}  // namespace uagfx::gpu
