#pragma once
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "core/far_shore.hpp"
#include "core/far_tiles.hpp"
#include "core/gnd.hpp"
#include "core/ground_colours.hpp"
#include "core/land_light.hpp"
#include "core/land_pictures.hpp"
#include "core/near_ring.hpp"
#include "core/outskirts.hpp"
#include "core/own_ground.hpp"
#include "core/own_models.hpp"
#include "core/real_horizon.hpp"
#include "core/ring_colour.hpp"
#include "core/ring_slopes.hpp"
#include "core/ring_stands.hpp"
#include "core/ring_water.hpp"
#include "core/rsm.hpp"
#include "core/seam_lifts.hpp"
#include "core/shells.hpp"
#include "core/world_map.hpp"
#include "core/world_place.hpp"
#include "win/gpu/helpers.hpp"
#include "win/gpu/map_files.hpp"
#include "win/gpu/map_world.hpp"
#include "win/locks.hpp"

// 3.0.29-beta.49: how the maps' thread reads one map (MapWorld::loop was one function of 3400 lines). What several
// steps share stands in the structures here, each step is a function by its name, their order is in Reading::make and
// OwnMaking::make: what runs beside what is to be seen there. map_reading.cpp - the map's own files; _own - its own
// ground; _ring - the maps round it, placed and merged; _models - their models; _land - the land and the waters past
// them; _shell - under a roof the walls and ceilings round its rooms, the roofs of its caves
namespace uagfx::gpu {

// what the thread shares with the rest of MapWorld, under the lock
struct MapWorld::Shared {
    CRITICAL_SECTION lock;
    HANDLE wake = nullptr;
    bool stop = false;
    std::string gameDir;    // set before the first map
    mapreads::Reads reads;  // the maps to read; the thread takes the latest
    Wishes wishes, ahead;   // the map's asked for; 3.0.27-beta.69: the next one's
    std::unique_ptr<Read> done;  // a finished read, till the next poll
    std::unique_ptr<Read> kept;  // 3.0.27-beta.69: the next map's, till the player comes there (Reads::keeps)
    std::vector<std::unique_ptr<Read>> gone;  // 3.0.27-beta.69: let go - by the thread: 0.2 GB, no frame waits for it
    std::shared_ptr<const AirshipModel> airship;  // 3.0.24-beta.74: once made, kept for the run
    std::shared_ptr<const VesselModels> vessels;  // 3.0.24-beta.131: likewise
    std::shared_ptr<const SleighModel> sleigh;    // 3.0.25-beta.46: likewise
};

// what the thread keeps from one map to the next
struct MapWorld::Kept {
    MapFiles files;
    std::vector<worldplace::Link> warps;  // 3.0.24-beta.63: the near ring's neighbours placed by them
    std::string warpsFrom;
    bool airshipTried = false;  // 3.0.24-beta.74
    bool vesselsTried = false;  // 3.0.24-beta.131
    bool sleighTried = false;   // 3.0.25-beta.46
    std::unique_ptr<Helpers> helpers;  // 3.0.27-beta.70 (F167): made at the first map with a ring
    // 3.0.24-beta.92 (the desktop check 29.11: past the ring one flat lime): the next maps' pictures' mean colours by
    // name (lower case; < 0 not read), 3.0.27-beta.58 with where they show
    std::map<std::string, fartiles::Look> farLooks;
};

// 3.0.27-beta.69: a read given up on the way - thrown out of it
struct ReadLeft {};

// one map read
struct MapWorld::Reading {
    Reading(Shared& of, Kept& with, const std::string& gameDir, const std::string& map, uint32_t number, bool isAhead,
            ULONGLONG from)
        : shared(of), kept(with), dir(gameDir), name(map), serial(number), ahead(isAhead), begun(from) {}
    Reading(const Reading&) = delete;
    Reading& operator=(const Reading&) = delete;
    void make();

    // 3.0.27-beta.69: a read of use to no one any more, or in another's way, is left - before each file and the steps
    // that take long
    void goOn();
    // 3.0.27-beta.70 (F167): a read the player waits for with helpers, in half the processor's threads at the most; one
    // ahead alone - it has the time, the game and the renderer the processor. (32 bits: alone - the more at once, the
    // more of the little memory there)
    void withHelpers();
    // the wishes at the place the thread looks at them; those it was made with go with the read
    Wishes lookAt(mapreads::Look at);
    // a file of the game's: the data folder first, then its archives; a model's (an empty one where it is not read)
    bool readGame(const std::string& given, std::vector<uint8_t>& out);
    bool readModel(const std::string& file, rsm::Model& into);
    // a texture in full colour with its mipmaps, each half of the one before; `keyed`: the magenta see-through
    // (3.0.4-beta.14, the models' leaves and fences, as the game keys them; 3.0.9-beta.3 the ground's too - R-6JBVTG,
    // Izlude's bridge and wall). 3.0.20-beta.53: `mips` false - its first level alone, for what only looks at it
    OwnGround::Picture picture(const std::string& file, bool keyed, bool mips = true);
    // 3.0.27-beta.70 (F167): many of them after those there already, by the helpers, each as `fit` leaves it
    void pictures(const std::vector<std::string>& names, std::vector<OwnGround::Picture>& into,
                  OwnGround::Picture (*fit)(OwnGround::Picture) = nullptr);
    // 3.0.27-beta.51 (F87): whether the ground's own hold of the snow is wanted: looked at once, as late as that ground
    // lives - told with the map's first pictures, the map is not read again for it
    bool wantHold();
    void toldHold(const char* whose) const;

    // 3.0.25-beta.6 (the owner 9.12 «делай все, все нравится» - the seasons page's 21; [effects] holiday_garlands): a
    // town's garlands - its roofs' eaves (core/garlands), each model as the map places it, its plants' none; each file
    // read once (not kept: a town's hundred and more). 3.0.25-beta.13: the icicles along the same eaves
    // 3.0.25-beta.35 (the owner 11.12 on the drifts page: the posts «да»): an outdoor map's posts, lamps and thin trees
    // (core snowdrifts::postOf: tall, thin at the foot, standing on the ground) - their feet, the drifts' heaps round
    // them; the models read once for the eaves and the posts both
    struct Stands {
        bool eaves = false, posts = false;  // what it was made for
        std::vector<garlands::Bulb> bulbs;
        std::vector<garlands::Icicle> icicles;
        std::vector<snowdrifts::Foot> feet;
    };
    Stands standsOf(bool eavesToo, bool postsToo);
    // 3.0.29-beta.46: them beside the ground, by the wishes as they are told till then - they are looked at late all
    // the same (a season tells its own with the map's first pictures), and made anew then where they are others
    void beginStands();

    Shared& shared;
    Kept& kept;
    const std::string dir;  // the game's
    const std::string name;
    uint32_t serial;
    const bool ahead;
    const ULONGLONG begun;
    parallel::For run;  // the helpers'; none: this thread alone
    Wishes wished;
    rsw::World w;
    bool ok = false;  // its .rsw read
    std::vector<uint8_t> gb;  // its .gnd's bytes, where they are from ("": nowhere)
    std::string gfrom;
    // 2.6.18: its ground's heights, where its .rsw came from or after it (the walls between a fire and a shadow)
    ground_heights::Ground ground;
    // 3.0.29-beta.27: in the game's own process (Direct3D 11) by the room its memory has
    mapwishes::Part part = mapwishes::Part::None;
    bool inGame = false;
    own_ground::RingRoom room4 = own_ground::RingRoom::Ring;
    bool nearRing = false;  // 3.0.24-beta.61
    VaultRock rock;                  // 3.0.20-beta.54
    rooms::Map roomsOfMap;           // 3.0.20-beta.57
    std::unique_ptr<OwnGround> own;  // 3.0.4-beta.10
    // 3.0.27-beta.51 (F87): the ground's own hold of the snow (core/snow_hold), from the ground as it is drawn - the
    // neighbours' with ours where they were read
    snowhold::Map hold;
    bool holdLooked = false;
    std::vector<grass_beds::Box> beds;
    std::vector<cave_vault::Post> posts;
    // 3.0.20-beta.52 (the owner's «делай 1-9», 5): indoors - a house, a castle's hall - the walls' height by its tall
    // models, for the 3D view's ceiling where the ground makes no walls
    float walls = 0.0f, wallsColour[3] = {0.0f, 0.0f, 0.0f};
    bool wallsColourKnown = false;
    // its models' middles (own_models::Middles), on another thread as well, and how many vertices they are of
    own_models::Middles middles;
    size_t middlesOf = 0;
    std::vector<std::shared_ptr<void>> after;  // what is let go once the map is given
    Stands stands;
    Branch standsBranch{true};  // (after all it reads)

private:
    void readWorld();
    bool readAlone(const char* file, float scale, AirshipModel& into, std::string& why);
    void readAirship();
    void readVessels();
    void readSleigh();
    void readGround();
    void makeOwn();
    void holdAlone();
    void readRooms();
    void vaultRock(const gnd::Ground& lite);
    void bareCells(const gnd::Ground& lite);
    void readBeds();
    void readPosts();
    void readEaves();
    void readWalls();
    void give();
    const rsm::Model& modelOf(const std::string& file);  // each file read once
    std::map<std::string, rsm::Model> readModels;
};

// Its own ground (3.0.4-beta.10) with the maps round it (3.0.24-beta.61), made of its whole .gnd. A step on a thread of
// its own is a Branch, begun and joined in make(); left behind by a throw they are waited for before what they read
// goes
struct MapWorld::OwnMaking {
    OwnMaking(Reading& of, gnd::Ground&& its);
    void make();

    // 3.0.24-beta.61 (the owner 29.11: «Вариант 1: соседи в 3D вплотную», «всем»; core/near_ring): outdoors the
    // neighbours on the world sheet - read, lifted to this map's level, merged with it (their textures and lightmaps
    // after ours): the third mesh of their real ground below
    struct NearMap {
        std::string map;
        gnd::Ground g;
        rsw::World w;
        bool world = false;
        bool sea = false;  // 3.0.24-beta.69: a sea's map (seaMap) - a hole beside it sea
        float dx = 0, dz = 0, lift = 0;
        // 3.0.24-beta.159: a field's by our town - its .gat's decks (nearring::decksOf) over its ground as read, before
        // the ring heals and eases it
        std::vector<uint8_t> decks;
        // 3.0.29-beta.46: where its .gat lets walk (nearring::walkOf), read with it and once, not by each step that
        // asks; whether it is there
        std::vector<uint8_t> walk;
        bool gat = false;
        // 3.0.24-beta.160: its models on its painted copy's floor levelled (nearring::onFloor)
        std::vector<size_t> floorProps;
        // 3.0.27-beta.59: its models on its land laid on the sea's bed (ringstands::onLaid)
        std::vector<size_t> onLaid;
        // 3.0.27-beta.19: a town by our field (a field by our town) placed onto the field's painted copy of the town
        // (core/twin_fit) - the copy's floor not levelled: the town stands on it
        bool onCopy = false;
        // 3.0.27-beta.42 (R-B5FYPU): a town by our field (a field by our town) placed by its bridge
        // (twinfit::bridgeFit) - its seam with ours not stitched, the cliff there of its picture
        bool byBridge = false;
        std::vector<uint32_t> light;  // 3.0.27-beta.46: its cells' lightmaps as read (Piece::light)
        own_models::Light modelLight;  // 3.0.29-beta.68: its models'
        // 3.0.27-beta.48: its makers' own pits (outskirts::pitsOf), its filler past the lids (nearring::leftFiller) -
        // the land's
        std::vector<uint8_t> pits, left;
        // 3.0.27-beta.54 (core/ring_slopes): its corners before the first ease, its cells under a house
        ringslopes::Heights makers;
        std::vector<uint8_t> houses;
        std::vector<float> madeY;  // 3.0.27-beta.55: its models' heights then (core/ring_stands)
        size_t healed = 0;         // its filler's cells healed
    };
    // 3.0.24-beta.80 (idea 6): the next maps past the ring - their real ground in the outskirts' place, their water
    // with the neighbours'
    struct FarMap {
        std::string map;
        gnd::Ground g;
        rsw::World w;
        bool world = false;
        float dx = 0, dz = 0, lift = 0;
        std::vector<uint8_t> left;  // 3.0.27-beta.48: its filler past the lids (Piece::left)
    };

    // what its steps take of the reading, by their names there
    Reading& reading;
    const std::string& name;
    const rsw::World& w;
    const mapwishes::Settings& set;
    const parallel::For& run;
    std::unique_ptr<OwnGround>& own;

    // its ground, as its makers laid it but for their slips; 3.0.29-beta.68: the light on its models, by its files
    gnd::Ground full;
    own_models::Light modelLight;
    // 3.0.27-beta.66 (F158): the makers' forgotten white row along our edge - in the land's look alone; the game's own
    // keeps its white
    std::vector<groundcolours::GameCell> gameCells;
    bool ourSea = false;  // a sea's map (nearring::seaMap)
    // 3.0.4-beta.14: its models, each file read once, placed as the map places them. 3.0.24-beta.160: read before the
    // near ring is made - a field's painted copy of a town found by their sizes there (its sunken floor levelled in the
    // ring)
    std::vector<std::string> modelNames, modelAsked;  // in lower case; as the map asks for them
    std::vector<rsm::Model> files;
    std::vector<uint8_t> filesOk;
    std::vector<size_t> fileOf;                  // by the model
    std::vector<const rsm::Model*> perInstance;  // likewise; null: not read, or left out
    // 3.0.24-beta.159 (R-SC9HX6 «два Геффена»; [view3d] real_towns): a field's painted copy of the town beside it in
    // the ring (its makers' backdrop by the seam: gef_fild07's 46 of Geffen's walls, towers and houses 120-350 in front
    // of the real ones) left out of ours - the town's own drawn there instead; the game's own of them hidden by the
    // driver while the ring is drawn (leftOutOwn)
    std::vector<char> ownLeftOut;
    std::vector<char> ownStoodOn;  // 3.0.27-beta.19: of them the copies of a town placed onto them (NearMap::onCopy)
    // 3.0.27-beta.20: of them the field's own pieces (no twin in the town: nearring::kOwnPiece), and the places of
    // those kept over a sunken copy (its gate walls on the pit's rim)
    std::vector<char> ownPiece;
    std::vector<std::pair<float, float>> ownPieces;
    std::vector<uint8_t> ourGat;  // 3.0.24-beta.160: a field's .gat - its decks and its walk map

    // the maps round it
    // 3.0.27-beta.96 (F223): «Своя земля» and the neighbours off - a ring of none of them: the lids over the makers'
    // black by our edge and the plain land past them (not in a map hung in the sky). 3.0.29-beta.28 (TestHD 30.12,
    // jawaii): and with them on where the map has none beside it - it had no ring at all then, its sea ending at the
    // edge (nearRing counts only the maps read)
    bool landAlone = false;
    std::vector<NearMap> nearMaps;
    std::vector<FarMap> farMaps;
    // 3.0.24-beta.61: the neighbours' models' files, each read once; 3.0.27-beta.54: by the ring's ground already
    // (their houses' feet: core/ring_slopes)
    std::map<std::string, std::unique_ptr<rsm::Model>> nearFiles;
    struct {  // 3.0.24-beta.80 (idea 2): our tile on the sheet (the world map painting's pixels)
        bool known = false;
        float l = 0, t = 0, w = 0, h = 0;
    } ourTile;
    std::unique_ptr<nearring::Merged> merged;
    ringwater::Waters ringWaters;  // 3.0.27-beta.43: the waters over its cells
    // 3.0.27-beta.8 ([view3d] seams_by_portals with ease_seams): the stitch's change of each merged cell's height - the
    // neighbours' models there moved with their ground
    std::vector<float> stitchMoved;
    std::vector<std::vector<float>> farMeans;  // the next maps' pictures' colours
    std::vector<nearring::Piece> farPieces;    // («far» a macro of Windows' headers)
    std::unique_ptr<nearring::FarGround> farGround;
    size_t healedOurs = 0, healedTheirs = 0;  // 3.0.24-beta.62: the makers' filler healed
    ULONGLONG nearFrom = 0;                   // begun with them

    // its pictures and its models placed
    unsigned found = 0;      // its ground's pictures there
    bool whiteRisk = false;  // one a surface shows is not: the game's own ground
    int landTextures = 0;    // the first of the land's own names for them
    int farWhite = -1;       // 3.0.24-beta.92: a plain white picture - the land over the next maps in their own colours
    std::vector<std::string> modelTextureNames;
    std::vector<uint8_t> modelSides;  // 3.0.27-beta.58: from where each face is seen (ground_steps)
    std::vector<uint8_t> resting;     // the cells a model rests on
    size_t nearModels = 0;

    // the land past the edges: what it is told (outskirts::Options), whole before its plan is made of it
    // 3.0.27-beta.70 (F167): in two steps - by the shape of the ring, whole now but for its lights and its pictures,
    // the next maps' ground and the land's plan on a thread of their own; those told it after them, while that is at it
    nearring::Merged shape;
    outskirts::Options ring;
    outskirts::Runs farRuns;  // 3.0.27-beta.59 (F137): the next maps' waters down to where they end
    outskirts::SeaStats seaStats;
    std::vector<nearring::Box> holeMaps;
    uint32_t seed = 2166136261u;  // the map's name hashed (FNV-1a): its own hills, every time
    size_t plain = 0;   // 3.0.27-beta.45: the pictures the land may be covered in (mayCover)
    std::shared_ptr<outskirts::Plan> landPlan;  // one for its heights and its mesh
    landlight::Field landLight;                 // 3.0.27-beta.62: the light of the land past the ring
    ULONGLONG landMs = 0;                       // telling it and that land's pictures

    // the lights
    // 3.0.7-beta.3 (R-YXZM7Y «посмотри насчет освещения стен»): the walls lit as the game lights them - by the map's
    // light (FUN_004e4190), not as the ground beside them - a wall turned from the sun was up to twice as bright as the
    // game's
    terrain::Sun sun;
    float ourLevel = 0.0f;  // our water's; NaN: none
    // 3.0.27-beta.47 (TestHD 22.12: the bands of light by the seams, the dark pit of the land by cmd_fild08's river):
    // the ground's corners in the same light, by the file - ours till the game draws them, the neighbours' ground and
    // the land past the edges begin in them
    groundcolours::Corners corners;
    std::vector<uint32_t> ringTints;  // the ring's own colours
    bool sunHere = false;             // 3.0.29-beta.46: what the sun's shadows are cast from is made here
    sun_shadows::Casters casters;

    struct {  // the waters past ours, in cells
        int kind = -1;
        size_t nearQuads = 0, farQuads = 0;
        size_t farGrown = 0, farCut = 0, farRun = 0;
    } waters;

    struct {  // 3.0.29-beta.63: under a roof the walls and ceilings round its rooms, the roofs of its caves
        bool wanted = false;
        int white = 0;  // the lightmap they wear
        std::vector<shellmesh::Pixels> pictures;  // the ground's own, as they were read
        shells::Shells plan;
        double planMs = 0.0;
    } shell;

    // (after all they read)
    Branch landBranch, lightBranch, middlesBranch, tintsBranch, castersBranch, cellsBranch, topsBranch, vesselsBranch,
        shellBranch;

private:
    // map_reading_own.cpp: the ground
    void mendGround();
    void splitFiller();
    void readOurModels();
    void readTextures();
    void shadeGround();
    void addPictures();
    void placeModels();
    void lightCorners();
    void tintRing();
    void buildGround();
    void countCells();
    void sailWaters();
    void closeSteps();
    void waterPictures();
    void holdSnow();
    void tellGround();
    own_ground::Room fitMemory();
    void castSun(own_ground::Room room);
    void leaveTheRest();

    // map_reading_ring.cpp: the maps round it. While they are read and placed:
    struct Placing {
        worldmap::Sheet sheet;
        std::vector<realhz::Neighbour> round, past;  // of them the next maps past those
        std::vector<FarMap> farRead;
        worldplace::Map oursAt;
        std::vector<worldplace::Map> places;
        // 3.0.27-beta.59 (core/seam_lifts): our water's level (NaN: none, or lava)
        float ourSurface = 0.0f;
    };
    void readRound();
    void readSheet(Placing& placing);
    void readNear(const realhz::Neighbour& n, NearMap& nm);
    void readNext(const realhz::Neighbour& n, FarMap& fm);
    void readMaps(Placing& placing);
    void placeNear(Placing& placing);
    void placeOntoCopies(Placing& placing, std::string& onCopyHow, std::string& byBridgeHow);
    void liftNear(Placing& placing);
    void placeNext(Placing& placing);
    void sinkBackdrops();
    void leaveOutCopies();
    // while they are merged into the ring (nearring::Merged):
    struct Merging {
        // 3.0.24-beta.160: a field's painted copy of a town - its sunken floor
        std::vector<uint8_t> copyFloor;
        std::vector<int32_t> floorSurfaces;
        size_t floorProps = 0;
        gnd::Ground ours;  // our ground as the ring takes it
        std::vector<uint8_t> oursHealed, oursLeft;
        outskirts::Options ourFiller;
        std::vector<uint8_t> keepOpen;  // by the neighbour: a map hung in the sky
        std::vector<float> levels;      // each neighbour's water, lifted (NaN: none known)
        std::vector<ringwater::Level> pieceWaters;
        ringwater::Level ourWaters;
        std::vector<uint8_t> wetBefore, beds;
        std::vector<float> betweenMoved;
    };
    void mergeRing(Placing& placing);
    void levelOurCopy(Merging& merging);
    void levelTheirCopies();
    void healOurs(Merging& merging);
    void easeBorders(Merging& merging);
    void mergeMaps(Merging& merging);
    void easeBetween(Merging& merging);
    void fillGaps(Merging& merging);
    void stitchSeams(Merging& merging);
    void spreadSlopes(Merging& merging);
    void pourWaters(Merging& merging);
    void lightenGorges();
    void layPast();
    void liftNext(Placing& placing, Merging& merging);
    void colourNext();
    float paintedSea(int x, int y) const;
    const rsm::Model* nearFileOf(const rsw::Model& mo);
    void readNearFiles(const std::vector<rsw::Model>& models);

    // map_reading_models.cpp: the neighbours' models after ours
    struct TheirModels;
    struct OneMaps;
    void placeTheirModels();
    void noteOurs(TheirModels& all);
    void copiesBySeam(TheirModels& all, OneMaps& of);
    void spansGoingOn(TheirModels& all, OneMaps& of);
    void paintedCopies(TheirModels& all, OneMaps& of);
    void theirOwnBack(TheirModels& all, OneMaps& of);
    void standAsMade(OneMaps& of);
    void overCells(TheirModels& all, OneMaps& of);
    void grownWithTrees(TheirModels& all, OneMaps& of);
    void chooseShown(TheirModels& all, OneMaps& of);
    void standOnRing(TheirModels& all, OneMaps& of);
    void keepModels(TheirModels& all, OneMaps& of);
    void joinModels(TheirModels& all);
    void tellModels(const TheirModels& all) const;

    // map_reading_land.cpp: the land and the waters past them
    void tellLand();
    void tellHoles();
    void tellPaintedSea();
    float ringHeight(int x, int y) const;
    void planLand();
    void easeLights();
    struct LandPast;
    void buildLand();
    void landPictures(LandPast& past);
    void readFarPictures(LandPast& past);
    void bakeFarTiles(LandPast& past);
    void buildRing(LandPast& past);
    void buildOutskirts(LandPast& past);
    void joinRing(LandPast& past);
    void tellOutskirts(const outskirts::BedStats& bed) const;
    void layWaters();
    void layFarWaters();
    void layLidWaters();

    // map_reading_shell.cpp: under a roof the walls and the ceilings in its place
    void askShells();
    void planShells();
    void buildShells();
    void makeShellsAlone();
};

// what the settings mean on a map (core/map_wishes) - its neighbours read by the 64-bit renderer alone
mapwishes::Kind kindOf(const std::string& map);
// 3.0.27-beta.45 (cmd_fild08's hill between two neighbours in stripes - cliffs, a sand's rim, a river's bed laid side
// by side): whether the land may be covered in a picture, by its texels (a level of 64 at the most)
bool mayCover(const OwnGround::Picture& p);
// a picture at most nearring::kNearTexels a side (a neighbour's: its larger levels let go)
OwnGround::Picture smallPicture(OwnGround::Picture p);
// its mipmaps after its first level, each half of the one before
void addLevels(OwnGround::Picture& p);

}  // namespace uagfx::gpu
