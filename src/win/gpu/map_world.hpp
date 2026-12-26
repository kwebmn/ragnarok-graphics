#pragma once
#include <windows.h>

#include <array>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "core/cave_vault.hpp"
#include "core/far_tiles.hpp"
#include "core/garlands.hpp"
#include "core/grass_beds.hpp"
#include "core/ground_heights.hpp"
#include "core/map_axes.hpp"
#include "core/map_reads.hpp"
#include "core/rsw.hpp"
#include "core/snow_hold.hpp"
#include "core/snowdrifts.hpp"
#include "win/gpu/own_ground_data.hpp"

namespace uagfx::gpu {

// 0.25: the map the game shows, as its .rsw describes it - the lamps' lights its makers placed and its effects (the
// game shows effect ids up to 629 only) - read in the background from the client's data: the data folder, then the
// archives DATA.INI lists, in their order (zips and GRFs). And the axes that put the file's places into the game's
// world (core/map_axes.hpp), found from the torches seen and kept in uaro-graphics\map-axes.txt for the next runs.
class MapWorld {
public:
    MapWorld();
    ~MapWorld();
    MapWorld(const MapWorld&) = delete;
    MapWorld& operator=(const MapWorld&) = delete;

    void setGameDir(const std::string& dir);  // the game's folder: its data and the axes file
    void setMap(const std::string& name);     // "prontera"; "" none
    void poll();                              // the render thread, each frame: takes a finished read
    // 3.0.27-beta.69 (F168; core/next_map, core/map_reads): the map the player walks to, "" none - read before they
    // come there, when nothing else is; kept then, and given with that map's setMap to the next poll. `season`: what
    // is wanted of it by the year on it (setEaves, setDriftPosts, setSnowHold), the rest as the settings are now
    struct Season {
        bool eaves = false, driftPosts = false, snowHold = false;
    };
    void expect(const std::string& name, const Season& season);
    const rsw::World* world() const { return ready_ ? &read_.world : nullptr; }
    // 0.25.2: its lights but those on a torch - the makers put one on many torches to bake its glow into the ground,
    // and the torch lights that place itself.
    const std::vector<rsw::Light>& lamps() const { return lamps_; }
    map::Axes axes() const { return axes_; }
    // 2.6.18: its ground's heights (its .gnd, read with the .rsw) - where its walls stand; none not read
    const ground_heights::Ground* ground() const {
        return ready_ && !read_.ground.corners.empty() ? &read_.ground : nullptr;
    }
    // 2.7.34: the ground's height (the world's y) at the world's x and z - false with no .gnd read, the axes not found
    // or off the map
    bool groundAt(float x, float z, float& y) const;
    // 2.7.57: whether the ground at the world's x and z lies in a patch its makers laid by hand (ground_heights::
    // laidPatches) - false not known; laidKey() changes as what it says does (another read, the axes found), 0 never
    bool laidAt(float x, float z) const;
    // 3.0.18-beta.252 (R-9UNG8S «в замке трава плоская с отражением»): whether the ground at the world's x and z is a
    // hall's floor (ground_heights::interiorTexture: a castle's carpet, its green tiles) - false not known; known
    // once the .gnd is read and the axes found
    bool insideAt(float x, float z) const;
    bool hallsKnown() const { return ground() && axes_.known() && !read_.ground.inside.empty(); }
    // 3.0.20-beta.46 (R-HGTAKK «в пронте мигает трава, но по идее ее на асфальте быть не должно»): whether the ground
    // at the world's x and z is of a texture that is not green (ground_cells::grassyCells: paving, sand, rock) - no
    // grass's ground; false not known (the map's pictures are read with the own ground alone). The axes not found
    // yet: the file's own, as the own ground is drawn till then
    bool bareAt(float x, float z) const;
    bool bareKnown() const { return ground() && !read_.ground.bare.empty(); }
    uint64_t laidKey() const {
        return ground() && axes_.known() ? uint64_t(reads_) << 8 | uint64_t(axes_.x + 1) << 4 | uint64_t(axes_.z + 1)
                                         : 0;
    }
    // The base of a torch's flame seen this frame, in the game's world: the axes are found from them.
    void noteTorch(const map::Point& world);
    // 3.0.1-beta.3: the tops of its flower beds (core/grass_beds.hpp) in the game's world - the grass's ground too;
    // none not read or before the axes are known
    std::vector<grass_beds::Box> beds() const {
        return ready_ ? grass_beds::inWorld(read_.beds, axes_) : std::vector<grass_beds::Box>{};
    }
    // 3.0.20-beta.46 (R-3T9MZC «колоны как будто в воздухе»): a dungeon's posts (cave_vault::postOf of its models:
    // tall, wide-topped), the map file's places - the 3D view's vault comes down to them; none not read, no dungeon
    const std::vector<cave_vault::Post>& posts() const { return read_.posts; }
    // 3.0.20-beta.52: indoors (a house, a castle's hall) the walls' height by the map's tall models (cave_vault::
    // wallsByModels) - the 3D view's ceiling lies over it where the ground makes no walls; 0 not known, not indoors
    float wallsHeight() const { return read_.walls; }
    // 3.0.20-beta.54 (the owner's «делай 1-9», 5, part 2): the ceiling's colour by the room's walls - the upper half
    // of the map's tall models, in their textures' mean colours (cave_vault::wallTone); false: not known
    bool wallsColour(float out[3]) const {
        for (int k = 0; k < 3; ++k) out[k] = read_.wallsColour[k];
        return read_.wallsColourKnown;
    }
    // 3.0.20-beta.54: a dungeon's own rock for the 3D view's vault (cave_vault::rockPatch): a patch of one of its
    // ground's sheets with its levels (none: empty), the patch's texels a unit of the world, its mean colour (`known`
    // - the rock's own where no patch was found: the vault's noise in it)
    struct VaultRock {
        OwnGround::Picture patch;
        float texels = 6.4f;
        float mean[3] = {0.0f, 0.0f, 0.0f};
        bool known = false;
    };
    const VaultRock& vaultRock() const { return read_.rock; }
    // 3.0.20-beta.57 (R-J3GKD9 «тут другие комнаты видны»): a house's rooms (core/rooms) - for the 3D view's ceiling
    // over each room's own floor and for drawing the one the player is in alone; null: none known, not indoors
    const rooms::Map* rooms() const { return read_.rooms.count > 0 ? &read_.rooms : nullptr; }
    // 3.0.4-beta.10: the own ground (own_ground_data.hpp) read with the map while it is wanted - turned on for a map
    // read without it, the map is read again; none not wanted, not read yet, or no .gnd. Its pictures let go once the
    // renderer has them (ownPicturesUp).
    void setOwnGround(bool wanted);
    // 3.0.20-beta.71: [view3d] room_walls - a house's black blocks beside its rooms dressed in the rooms' wall
    // pictures as the own ground is read (core/room_blocks); a change shows from the next map read
    void setRoomWalls(bool wanted);
    // 3.0.23-beta.6: the own ground read for a map under a roof even with «Своя земля» off - its walls alone for the 3D
    // view (OwnGround::wallsOnly); turned on for a map read without it, the map is read again
    void setWallsWanted(bool wanted);
    // 3.0.23-beta.8 (the owner: «стены комнат на Direct3D 11»): the room walls' mesh alone read with a map under a roof
    // (core/pit_walls, raised to the ceiling) - Direct3D 11's 3D view draws them flat (core/flat_walls); empty: none
    void setFlatWalls(bool wanted);
    const terrain::Mesh& flatWalls() const { return read_.flatWalls; }
    // 3.0.22-beta.16 (the owner's R-D675ZA «склейка не очень», R-PTSZNW «горы в небе»): the outskirts' hills and
    // mountains - off while the horizon panorama is on (its own land rises past the map's edge; the outskirts' hid its
    // mountains' feet, their olive slopes a second land before it); from the next map read
    void setOutskirtsRelief(bool wanted);
    // 3.0.24-beta.61 (the owner 29.11: «Вариант 1: соседи в 3D вплотную»; core/near_ring): outdoors the neighbours on
    // the world sheet read with the map - their real ground as the third mesh (the outskirts left in the sheet's
    // gaps), their models with the far models, their water; from the next map read
    void setNearRing(bool wanted);
    // 3.0.24-beta.79 (the owner: «стыки между картами ... некрасиво»; [view3d] ease_seams): the neighbours' borders
    // by the seams eased (nearring::softenBorders); from the next map read
    void setEaseSeams(bool wanted);
    // 3.0.24-beta.159 (R-SC9HX6 «два Геффена»; [view3d] real_towns): a field's painted copy of the town beside it in
    // the ring left out (nearring::backdropOf) - ours from our models (OwnGround::leftOutOwn: the game's too, by the
    // driver), a neighbour field's from the ring; off: the town's copies of ours by the seam left out as before (.72)
    void setRealTowns(bool wanted);
    // 3.0.27-beta.8 (the owner 16.12 «а»: RO Classic+'s seam table; [view3d] seams_by_portals): the neighbours and the
    // next maps placed by the landing rule (worldplace::Rule::Landing) - a warp's landing on the warp, their painted
    // borders past the portals under ours; off: their edges touching (.63). The map's world built again at once
    void setSeamsByPortals(bool wanted);
    // 3.0.24-beta.80 (the owner: «посмотри на нарисованную карту мира», ideas 6 and 2; [view3d] far_maps, world_sea):
    // the next maps' real ground past the ring, the world map painting's open sea past a coast; from the next map read
    void setFarMaps(bool farMaps, bool worldSea, bool farTextures);  // 3.0.24-beta.155: far_textures
    // 3.0.27-beta.69 ([view3d] shadows): the own ground's tops told to the real shadows from the next map read on; let
    // go once they are on the card
    void setSunTops(bool wanted);
    void sunTopsUp();
    const OwnGround* ownGround() const { return read_.own && read_.own->map == shown_ ? read_.own.get() : nullptr; }
    // 3.0.25-beta.6 (the seasons page's 21; [effects] holiday_garlands): a town's garlands' bulbs along its roofs'
    // eaves (core/garlands), the file's places - read with the map while wanted; turned on in a town read without
    // them, it is read again. None: not wanted, not a town, not read yet. 3.0.25-beta.13 ([effects] season_icicles):
    // its icicles along the same eaves, found with them - wanted for either
    void setEaves(bool wanted);
    const std::vector<garlands::Bulb>& garlands() const { return read_.garlands; }
    const std::vector<garlands::Icicle>& icicles() const { return read_.icicles; }
    // 3.0.25-beta.35 (the owner 11.12 on the drifts page: the posts «да»; [effects] season_drift_posts): the feet of an
    // outdoor map's posts, lamps and thin trees standing on its ground (core snowdrifts::postOf), the file's places -
    // read with the map while wanted; turned on in a map read without them, it is read again. driftFeetRead(): the
    // map shown read with them wanted (none found: none)
    void setDriftPosts(bool wanted);
    const std::vector<snowdrifts::Foot>& driftFeet() const { return read_.driftFeet; }
    bool driftFeetRead() const { return ready_ && read_.wishes.driftPosts; }
    // 3.0.27-beta.51 (F87; core/snow_hold): an outdoor map's ground's own hold of the snow, ours and the neighbours' -
    // worked out with the map while wanted (the year's snow, its grass's colour); turned on for a map read without
    // it, the map is read again. None: not wanted, not read, not outdoors; snowHoldKey changes with it (0: none)
    void setSnowHold(bool wanted);
    const snowhold::Map* snowHold() const { return ready_ && !read_.snowHold.empty() ? &read_.snowHold : nullptr; }
    uint32_t snowHoldKey() const { return snowHold() ? reads_ : 0; }
    // 3.0.24-beta.74 (core/airships): the airship's model, read with the run's first map; null until then or unread
    const AirshipModel* airship() const { return airship_.get(); }
    // 3.0.24-beta.131 (core/vessels): the ships' and boats' models, read with the run's first map; null until then
    const VesselModels* vessels() const { return vessels_.get(); }
    // 3.0.25-beta.46 (core/sleigh): Lutie's sleigh, its reindeer and Santa, read with the run's first map; null until
    // then
    const SleighModel* sleigh() const { return sleigh_.get(); }
    void ownPicturesUp();
    // 3.0.6-beta.3: the last read asked for not taken yet (asked, under way, or done and not polled) - «Тест графіки»
    // waits for the own world's
    bool reading() const { return asked_ != taken_; }

private:
    // what a map is read for, told by the setters above: the thread looks at each at its place (mapreads::Look). The
    // settings' for any map, the season's for the one map
    struct Settings {
        bool ownGround = false;        // 3.0.4-beta.10
        bool roomWalls = true;         // 3.0.20-beta.71: [view3d] room_walls
        bool walls = false;            // 3.0.23-beta.6: the own ground for its walls alone
        bool flatWalls = false;        // 3.0.23-beta.8: Direct3D 11's 3D view's
        bool outskirtsRelief = true;   // 3.0.22-beta.16: off under the horizon panorama
        bool nearRing = false;         // 3.0.24-beta.61: the neighbours past the edges
        bool easeSeams = true;         // 3.0.24-beta.79: their borders by the seams eased
        bool realTowns = true;         // 3.0.24-beta.159: a field's painted copy of a town left out
        bool seamsByPortals = true;    // 3.0.27-beta.8: the maps placed by the landing rule
        bool farMaps = true;           // 3.0.24-beta.80: the next maps' real ground past the ring
        bool worldSea = true;          // 3.0.24-beta.80: the world map painting's open sea past a coast
        bool farTextures = true;       // 3.0.24-beta.155: their land in their own pictures (fartiles)
        // 3.0.27-beta.69: what the real shadows are told of its tops (sunTopsOf) - no read is made again for it, the
        // renderer works it out where it is not there
        bool sunTops = false;
        bool same(const Settings& o) const {
            return ownGround == o.ownGround && roomWalls == o.roomWalls && walls == o.walls &&
                   flatWalls == o.flatWalls && outskirtsRelief == o.outskirtsRelief && nearRing == o.nearRing &&
                   easeSeams == o.easeSeams && realTowns == o.realTowns && seamsByPortals == o.seamsByPortals &&
                   farMaps == o.farMaps && worldSea == o.worldSea && farTextures == o.farTextures;
        }
    };
    struct Wishes : Season {
        Settings settings;
    };
    // a map read: what the thread hands over, in the file's places
    struct Read {
        std::string name;
        uint32_t serial = 0;  // 3.0.6-beta.3: the ask's it answers
        bool ahead = false;   // 3.0.27-beta.69: begun before the player came, its season foretold
        Wishes wishes;        // as they were where the thread looked at them
        bool ok = false;      // its .rsw read
        rsw::World world;
        ground_heights::Ground ground;            // 2.6.18: its .gnd's heights (none: not read)
        std::vector<grass_beds::Box> beds;        // 3.0.1-beta.3: its flower beds' tops
        std::vector<cave_vault::Post> posts;      // 3.0.20-beta.46: a dungeon's posts
        std::vector<garlands::Bulb> garlands;     // 3.0.25-beta.6
        std::vector<garlands::Icicle> icicles;    // 3.0.25-beta.13
        std::vector<snowdrifts::Foot> driftFeet;  // 3.0.25-beta.35
        snowhold::Map snowHold;                   // 3.0.27-beta.51
        float walls = 0.0f;                       // 3.0.20-beta.52: indoors, the walls' height by the models
        float wallsColour[3] = {0.0f, 0.0f, 0.0f};  // 3.0.20-beta.54: and their upper part's colour
        bool wallsColourKnown = false;
        VaultRock rock;                  // 3.0.20-beta.54: a dungeon's own rock for its vault
        rooms::Map rooms;                // 3.0.20-beta.57: a house's rooms
        terrain::Mesh flatWalls;         // 3.0.23-beta.8: the room walls' mesh alone (Direct3D 11)
        std::unique_ptr<OwnGround> own;  // 3.0.4-beta.10
    };
    struct Shared;
    static DWORD WINAPI threadMain(void* self);
    void loop();
    void tryAxes();
    void ask(const std::string& name);  // the loader's thread reads it
    void askFor(mapreads::Look at);     // 3.0.27-beta.48: the map shown, for a wish told just now
    void tell();                        // the wishes to the thread
    void letGo(std::unique_ptr<Read> read);  // 3.0.27-beta.69: by the thread

    std::unique_ptr<Shared> shared_;  // with the loader's thread
    // 3.0.24-beta.92 (the desktop check 29.11: past the ring one flat lime): the next maps' pictures' mean colours by
    // name (lower case; < 0 not read), 3.0.27-beta.58 with where they show - the loader's thread's alone, kept for
    // the maps after
    std::map<std::string, fartiles::Look> farLooks_;
    HANDLE thread_ = nullptr;
    std::string gameDir_;
    std::string shown_;  // the map read_ is of
    Wishes wishes_;
    Read read_;
    bool ready_ = false;
    uint32_t reads_ = 0;  // 2.7.57: the maps read so far (laidKey)
    map::Axes axes_;
    std::vector<map::Point> placed_;  // the file's torches (effect 47)
    std::vector<rsw::Light> lamps_;
    std::vector<map::Point> seen_;    // where torches were seen, until the axes are known
    uint32_t asked_ = 0, taken_ = 0;  // 3.0.6-beta.3: the reads' numbers - the last asked for, the last taken
    uint32_t ownSerial_ = 0;
    std::shared_ptr<const AirshipModel> airship_;  // 3.0.24-beta.74
    std::shared_ptr<const VesselModels> vessels_;   // 3.0.24-beta.131
    std::shared_ptr<const SleighModel> sleigh_;     // 3.0.25-beta.46
};

}  // namespace uagfx::gpu
