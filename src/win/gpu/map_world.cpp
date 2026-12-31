#include "win/gpu/map_world.hpp"

#include <algorithm>
#include <atomic>
#include <deque>
#include <map>
#include <set>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <new>
#include <numeric>
#include <unordered_map>

#include "core/airships.hpp"
#include "core/gap_pictures.hpp"
#include "core/garlands.hpp"
#include "core/seam_lifts.hpp"
#include "core/vessels.hpp"
#include "core/sleigh.hpp"
#include "core/config.hpp"
#include "core/far_shore.hpp"
#include "core/far_tiles.hpp"
#include "core/full_colour.hpp"
#include "core/gnd.hpp"
#include "core/grf/grf.hpp"
#include "core/ground_colours.hpp"
#include "core/ground_holes.hpp"
#include "core/ground_steps.hpp"
#include "core/jpeg_image.hpp"
#include "core/land_light.hpp"
#include "core/land_pictures.hpp"
#include "core/near_ring.hpp"
#include "core/ring_black.hpp"
#include "core/ring_colour.hpp"
#include "core/ring_light.hpp"
#include "core/ring_slopes.hpp"
#include "core/ring_spans.hpp"
#include "core/ring_stands.hpp"
#include "core/ring_water.hpp"
#include "core/seam_rim.hpp"
#include "core/outdoors.hpp"
#include "core/outskirts.hpp"
#include "core/pit_walls.hpp"
#include "core/own_ground.hpp"
#include "core/own_models.hpp"
#include "core/room_blocks.hpp"
#include "core/pack_source.hpp"
#include "core/real_horizon.hpp"
#include "core/view3d.hpp"
#include "core/world_ocean.hpp"
#include "core/real_horizon_mesh.hpp"
#include "core/reference_index.hpp"
#include "core/reference_pack.hpp"
#include "core/world_map.hpp"
#include "core/world_place.hpp"
#include "core/twin_fit.hpp"
#include "core/layout.hpp"
#include "core/updates.hpp"
#include "core/zip.hpp"
#include "win/game_files.hpp"
#include "win/gpu/helpers.hpp"
#include "win/log.hpp"
#include "win/threads.hpp"

namespace uagfx::gpu {
namespace {

std::string lower(std::string s) {
    for (char& c : s) c = c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
    return s;
}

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

}  // namespace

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

namespace {

// 3.0.27-beta.69: a read given up on the way - thrown out of it (MapWorld::loop)
struct ReadLeft {};

// What the settings mean on a map (core/map_wishes) - its neighbours read by the 64-bit renderer alone
mapwishes::Kind kindOf(const std::string& map) { return {outdoors(map), sizeof(void*) == 8}; }

struct Locked {
    explicit Locked(CRITICAL_SECTION& c) : lock(c) { EnterCriticalSection(&lock); }
    ~Locked() { LeaveCriticalSection(&lock); }
    Locked(const Locked&) = delete;
    Locked& operator=(const Locked&) = delete;
    CRITICAL_SECTION& lock;
};
struct OneAtATime {
    OneAtATime() { InitializeCriticalSection(&lock); }
    ~OneAtATime() { DeleteCriticalSection(&lock); }
    OneAtATime(const OneAtATime&) = delete;
    OneAtATime& operator=(const OneAtATime&) = delete;
    CRITICAL_SECTION lock;
};

}  // namespace

MapWorld::MapWorld() : shared_(new Shared) {
    InitializeCriticalSection(&shared_->lock);
    shared_->wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
}

MapWorld::~MapWorld() {
    if (thread_) {
        EnterCriticalSection(&shared_->lock);
        shared_->stop = true;
        LeaveCriticalSection(&shared_->lock);
        SetEvent(shared_->wake);
        WaitForSingleObject(thread_, INFINITE);  // a read under way is left first: the thread uses what goes next
        CloseHandle(thread_);
    }
    if (shared_->wake) CloseHandle(shared_->wake);
    DeleteCriticalSection(&shared_->lock);
}

void MapWorld::setGameDir(const std::string& dir) {
    gameDir_ = dir;
    EnterCriticalSection(&shared_->lock);
    shared_->gameDir = dir;
    LeaveCriticalSection(&shared_->lock);
    // The axes found in an earlier run.
    std::vector<uint8_t> b;
    if (win::gamefiles::readWhole(dir + "\\uaro-graphics\\map-axes.txt", b)) {
        int x = 0, z = 0;
        const std::string text(b.begin(), b.end());
        if (std::sscanf(text.c_str(), "x %d z %d", &x, &z) == 2 && (x == 1 || x == -1) && (z == 1 || z == -1)) {
            axes_ = map::Axes{int8_t(x), 1, int8_t(z)};
            LOG_INFO("map objects: the maps' axes x %+d, z %+d (uaro-graphics\\map-axes.txt)", x, z);
        }
    }
}

void MapWorld::setMap(const std::string& name) {
    if (name == shown_) return;
    shown_ = name;
    ready_ = false;
    letGo(std::make_unique<Read>(std::move(read_)));
    read_ = Read{};
    placed_.clear();
    lamps_.clear();
    seen_.clear();
    ask(name);
    if (!name.empty()) expect("", Season{});  // 3.0.27-beta.69: a way off the map before ("": between two maps)
}

void MapWorld::letGo(std::unique_ptr<Read> read) {
    if (!read || !thread_) return;  // (no thread: nothing read yet)
    {
        Locked l(shared_->lock);
        shared_->gone.push_back(std::move(read));
    }
    SetEvent(shared_->wake);
}

// 3.0.27-beta.69: the one read ahead is given to the next poll, or its read under way goes on for this ask - made for
// the settings as they are now, that is
void MapWorld::ask(const std::string& name) {
    if (name.empty() || gameDir_.empty()) return;
    std::unique_ptr<Read> gone;
    uint32_t served = 0;
    {
        Locked l(shared_->lock);
        mapreads::Reads& reads = shared_->reads;
        if (!shared_->ahead.settings.same(wishes_.settings)) reads.expect("");
        served = reads.serve(name);
        asked_ = served ? served : reads.ask(name);
        if (served) {
            gone = std::move(shared_->done);
            shared_->done = std::move(shared_->kept);
            shared_->done->serial = served;
        } else if (!reads.keeps()) {
            gone = std::move(shared_->kept);
        }
        if (thread_) SetThreadPriority(thread_, THREAD_PRIORITY_NORMAL);
    }
    letGo(std::move(gone));
    if (served) {
        LOG_INFO("map objects: %s - read before the player came there: its world at once", name.c_str());
        return;
    }
    if (!thread_) thread_ = win::startThread("map reader", &MapWorld::threadMain, this);
    SetEvent(shared_->wake);
}

// 3.0.27-beta.48: a wish of the map shown told, one the thread looks at there: the map read again for it - unless the
// read asked for or under way has yet to come to it, 3.0.27-beta.69: or one made ahead waits for the next poll (it
// looks at what that one was made for)
void MapWorld::askFor(mapreads::Look at) {
    bool inTime = false;
    {
        Locked l(shared_->lock);
        inTime = shared_->reads.inTime(shown_, at) ||
                 (shared_->done && shared_->done->ahead && shared_->done->name == shown_);
    }
    if (!inTime) ask(shown_);
}

void MapWorld::expect(const std::string& name, const Season& season) {
    if (gameDir_.empty()) return;
    std::unique_ptr<Read> gone;
    bool fresh = false;
    {
        Locked l(shared_->lock);
        Wishes& a = shared_->ahead;
        if (!a.settings.same(wishes_.settings) || a.eaves != season.eaves || a.driftPosts != season.driftPosts ||
            a.snowHold != season.snowHold)
            shared_->reads.expect("");  // what was read of it was read for others
        static_cast<Season&>(a) = season;
        a.settings = wishes_.settings;
        fresh = shared_->reads.expect(name);
        if (!shared_->reads.keeps()) gone = std::move(shared_->kept);
    }
    letGo(std::move(gone));
    if (!fresh) return;
    if (!thread_) thread_ = win::startThread("map reader", &MapWorld::threadMain, this);
    SetEvent(shared_->wake);
}

void MapWorld::tell() {
    Locked l(shared_->lock);
    shared_->wishes = wishes_;
}

void MapWorld::setSettings(const Settings& now) {
    const Settings was = wishes_.settings;
    if (now.same(was) && now.sunShadows == was.sunShadows) return;
    wishes_.settings = now;
    tell();
    dropUnwanted();
    if (mapwishes::groundAgain(was, now, kindOf(shown_))) askFor(mapreads::Look::Ground);
}

void MapWorld::dropUnwanted() {
    const OwnGround* own = read_.own.get();
    const Settings& s = wishes_.settings;
    if (!own || s.ownGround || (own->wallsOnly && s.walls) || (own->nearOnly && mapwishes::keepsAlone(s))) return;
    auto gone = std::make_unique<Read>();
    gone->own = std::move(read_.own);
    letGo(std::move(gone));
}

void MapWorld::setEaves(bool wanted) {
    if (wanted == wishes_.eaves) return;
    wishes_.eaves = wanted;
    tell();
    if (!wanted) {
        read_.garlands.clear();
        read_.icicles.clear();
        read_.wishes.eaves = false;
        return;
    }
    if (!read_.wishes.eaves && town(shown_)) askFor(mapreads::Look::Eaves);  // read again for them
}

void MapWorld::setDriftPosts(bool wanted) {
    if (wanted == wishes_.driftPosts) return;
    wishes_.driftPosts = wanted;
    tell();
    if (!wanted) {
        read_.driftFeet.clear();
        read_.wishes.driftPosts = false;
        return;
    }
    if (!read_.wishes.driftPosts && outdoors(shown_)) askFor(mapreads::Look::Eaves);  // read again for them
}

void MapWorld::setSnowHold(bool wanted) {
    if (wanted == wishes_.snowHold) return;
    wishes_.snowHold = wanted;
    tell();
    if (!wanted) {
        read_.snowHold = snowhold::Map{};
        read_.wishes.snowHold = false;
        return;
    }
    if (!read_.wishes.snowHold && outdoors(shown_)) askFor(mapreads::Look::Snow);  // read again for it
}

void MapWorld::sunUp() {
    if (!read_.own || !read_.own->sunMade) return;
    read_.own->sunMade = false;  // (wanted once more by another card: worked out anew)
    auto gone = std::make_unique<Read>();
    gone->own = std::make_unique<OwnGround>();
    std::swap(gone->own->sunTops, read_.own->sunTops);
    std::swap(gone->own->sunCasters, read_.own->sunCasters);
    letGo(std::move(gone));
}

void MapWorld::setFlatWalls(bool wanted) {
    if (wanted == wishes_.settings.flatWalls) return;
    wishes_.settings.flatWalls = wanted;
    tell();
    // 3.0.29-beta.28: a room's alone - outdoors there are none, and each turn to the 3D view read the map again
    if (wanted && read_.flatWalls.indices.empty() && pitwalls::wallsFor(shown_))
        askFor(mapreads::Look::FlatWalls);  // read again for them
}

void MapWorld::ownPicturesUp() {
    OwnGround* own = read_.own.get();
    if (!own) return;
    auto gone = std::make_unique<Read>();  // 3.0.27-beta.69: some 130 MB of them - by the thread
    gone->own = std::make_unique<OwnGround>();
    for (std::vector<OwnGround::Picture>* pictures : {&own->textures, &own->modelTextures, &own->waterPictures})
        for (OwnGround::Picture& p : *pictures) {
            gone->own->textures.emplace_back();
            gone->own->textures.back().levels.swap(p.levels);
        }
    letGo(std::move(gone));
    // 3.0.20-beta.50: the lightmaps kept where there is room (the 64-bit renderer) - the ground's light without its
    // painted shadows is made of them when the 3D view's real shadows are turned on, any time
    if (sizeof(void*) == 4) std::vector<uint32_t>().swap(own->atlas.argb);
}

void MapWorld::poll() {
    std::unique_ptr<Read> read;
    {
        Locked l(shared_->lock);
        if (!airship_ && shared_->airship) airship_ = shared_->airship;  // 3.0.24-beta.74
        if (!vessels_ && shared_->vessels) vessels_ = shared_->vessels;  // 3.0.24-beta.131
        if (!sleigh_ && shared_->sleigh) sleigh_ = shared_->sleigh;      // 3.0.25-beta.46
        if (shared_->done && shared_->done->name == shown_) read = std::move(shared_->done);
    }
    if (!read) return;
    std::swap(read_, *read);
    if (read->own) letGo(std::move(read));  // 3.0.27-beta.69: the read before of this map
    taken_ = read_.serial;
    ++reads_;
    ready_ = read_.ok;
    const Wishes made = read_.wishes;
    const Settings& set = wishes_.settings;
    if (!wishes_.eaves) {  // read before they were turned off
        read_.garlands.clear();
        read_.icicles.clear();
        read_.wishes.eaves = false;
    }
    if (!wishes_.driftPosts) read_.driftFeet.clear(), read_.wishes.driftPosts = false;
    if (!wishes_.snowHold) read_.snowHold = snowhold::Map{}, read_.wishes.snowHold = false;
    dropUnwanted();  // read before it was turned off
    if (read_.own) read_.own->serial = ++ownSerial_;
    // 3.0.27-beta.69: a read begun ahead whose season was foretold wrong, or whose settings changed since: shown, and
    // read again
    if (read_.ahead && ready_ && asked_ == taken_ &&
        (mapwishes::groundAgain(made.settings, set, kindOf(shown_)) ||
         (wishes_.eaves && !made.eaves && town(shown_)) ||
         (outdoors(shown_) && ((wishes_.driftPosts && !made.driftPosts) || (wishes_.snowHold && !made.snowHold))))) {
        LOG_INFO("map objects: %s - read ahead for other wishes than now: once more", shown_.c_str());
        ask(shown_);
    }
    if (!ready_) return;
    placed_.clear();
    std::vector<map::Point> torches;  // the game's and those it does not show (red, green, purple)
    for (const rsw::Effect& e : read_.world.effects) {
        if (e.id == 47) placed_.push_back(map::Point{e.pos[0], e.pos[1], e.pos[2]});
        if (e.id == 47 || e.id == 690 || e.id == 691 || e.id == 696)
            torches.push_back(map::Point{e.pos[0], e.pos[1], e.pos[2]});
    }
    lamps_.clear();
    for (const rsw::Light& l : read_.world.lights) {
        bool onTorch = false;
        for (const map::Point& t : torches)
            onTorch = onTorch || std::hypot(l.pos[0] - t.x, l.pos[2] - t.z) < 20.0f;
        if (!onTorch) lamps_.push_back(l);
    }
    tryAxes();
}

bool MapWorld::groundAt(float x, float z, float& y) const {
    const ground_heights::Ground* g = ground();
    if (!g || !axes_.known()) return false;
    const map::Point at = map::toWorld(axes_, map::Point{x, 0.0f, z});  // the signs: the file's place, and back
    float h = 0.0f;
    if (!ground_heights::heightAt(*g, at.x, at.z, h)) return false;
    y = float(axes_.y) * h;
    return true;
}

bool MapWorld::laidAt(float x, float z) const {
    const ground_heights::Ground* g = ground();
    if (!g || !axes_.known()) return false;
    const map::Point at = map::toWorld(axes_, map::Point{x, 0.0f, z});
    return ground_heights::laidAt(*g, at.x, at.z);
}

bool MapWorld::insideAt(float x, float z) const {
    if (!hallsKnown()) return false;
    const map::Point at = map::toWorld(axes_, map::Point{x, 0.0f, z});
    return ground_heights::insideAt(read_.ground, at.x, at.z);
}

bool MapWorld::bareAt(float x, float z) const {
    if (!bareKnown()) return false;
    const map::Point at = map::toWorld(axes_.known() ? axes_ : map::Axes{1, 1, 1}, map::Point{x, 0.0f, z});
    return ground_heights::bareAt(read_.ground, at.x, at.z);
}

void MapWorld::noteTorch(const map::Point& world) {
    if (axes_.known() || seen_.size() >= 64) return;
    for (const map::Point& s : seen_)  // the same torch again
        if (std::fabs(s.x - world.x) < 3.0f && std::fabs(s.z - world.z) < 3.0f) return;
    seen_.push_back(world);
    tryAxes();
}

void MapWorld::tryAxes() {
    if (axes_.known() || placed_.size() < 3 || seen_.size() < 4) return;
    float spread = 0.0f;
    const map::Axes a = map::fitAxes(placed_, seen_, &spread);
    if (!a.known()) return;
    axes_ = a;
    LOG_INFO("map objects: the maps' axes found on %s: x %+d, z %+d (%u torches, %.1f units off)", shown_.c_str(),
             int(a.x), int(a.z), unsigned(seen_.size()), spread);
    seen_.clear();
    std::FILE* f = std::fopen((gameDir_ + "\\uaro-graphics\\map-axes.txt").c_str(), "wb");
    if (f) {
        std::fprintf(f, "x %d z %d\r\n", int(a.x), int(a.z));
        std::fclose(f);
    }
}

DWORD WINAPI MapWorld::threadMain(void* self) {
    static_cast<MapWorld*>(self)->loop();
    return 0;
}

void MapWorld::loop() {
    struct Archive {
        std::string path;
        bool grf = false;
        bool tried = false;
        bool ok = false;
        zip::Index zip;
        grf::Archive g;
    };
    std::vector<std::unique_ptr<Archive>> archives;
    std::string listedFor;
    std::vector<worldplace::Link> warps;  // 3.0.24-beta.63: the near ring's neighbours placed by them
    std::string warpsFrom;
    bool airshipTried = false;  // 3.0.24-beta.74
    bool vesselsTried = false;  // 3.0.24-beta.131
    bool sleighTried = false;   // 3.0.25-beta.46
    std::unique_ptr<Helpers> helpers;  // 3.0.27-beta.70 (F167): made at the first map with a ring
    std::string name;
    ULONGLONG begun = 0;
    for (;;) try {
        std::string dir;
        uint32_t serial = 0;
        bool stop = false, asked = false, ahead = false;
        std::vector<std::unique_ptr<Read>> gone;
        {
            Locked l(shared_->lock);
            gone.swap(shared_->gone);
            stop = shared_->stop;
            dir = shared_->gameDir;
            asked = !stop && !dir.empty() && shared_->reads.take(name, serial);
            ahead = asked && shared_->reads.ahead();
            // 3.0.27-beta.69: the next map's gives way to the game and the picture (raised where it is asked for)
            if (asked)
                SetThreadPriority(GetCurrentThread(), ahead ? THREAD_PRIORITY_BELOW_NORMAL : THREAD_PRIORITY_NORMAL);
        }
        gone.clear();
        if (stop) return;
        if (!asked) {
            WaitForSingleObject(shared_->wake, INFINITE);
            continue;
        }
        begun = GetTickCount64();
        if (ahead) LOG_INFO("map objects: %s - the player is near the way there: read ahead", name.c_str());
        // 3.0.27-beta.69: a read of use to no one any more, or in another's way, is left - before each file and the
        // steps that take long
        const auto goOn = [&] {
            bool left = false;
            {
                Locked l(shared_->lock);
                left = shared_->stop || shared_->reads.leave();
            }
            if (left) throw ReadLeft{};
        };
        // 3.0.27-beta.70 (F167): a read the player waits for with helpers, in half the processor's threads at the most;
        // one ahead alone - it has the time, the game and the renderer the processor. (32 bits: alone - the more at
        // once, the more of the little memory there)
        parallel::For run;
        const auto withHelpers = [&] {
            if (sizeof(void*) != 8 || ahead) return;
            if (!helpers) {
                SYSTEM_INFO si{};
                GetSystemInfo(&si);
                helpers = std::make_unique<Helpers>(parallel::helpersOf(int(si.dwNumberOfProcessors)));
                LOG_INFO("map objects: the world round a map read by %d thread(s) (%lu of the processor's)",
                         helpers->count() + 1, static_cast<unsigned long>(si.dwNumberOfProcessors));
            }
            run = helpers->asked();
        };
        // the wishes at the place the thread looks at them; those it was made with go with the read
        Wishes wished;
        const auto lookAt = [&](mapreads::Look at) {
            Locked l(shared_->lock);
            shared_->reads.look(at);
            return shared_->reads.ahead() ? shared_->ahead : shared_->wishes;
        };
        if (listedFor != dir) {  // DATA.INI's archives, opened when first looked in
            listedFor = dir;
            archives.clear();
            for (const std::string& file : win::gamefiles::archives(dir)) {
                auto a = std::make_unique<Archive>();
                a->path = file.find(':') != std::string::npos ? file : dir + "\\" + file;
                const std::string ext = lower(file.size() > 4 ? file.substr(file.size() - 4) : "");
                if (ext != ".grf" && ext != ".zip" && ext != ".gpf") continue;
                a->grf = ext != ".zip";
                archives.push_back(std::move(a));
            }
        }
        // 3.0.24-beta.140: by the game's alias table, as the game loads it (06guild_01 -> guild_vs2's files)
        const std::string entry = win::gamefiles::Reader::realName(dir, "data\\" + name + ".rsw");
        std::vector<uint8_t> bytes;
        std::string from, error;
        if (win::gamefiles::readWhole(dir + "\\" + entry, bytes)) from = "the data folder";
        // an archive opened when first looked in (2.0: also for the models, which may lie in a later one)
        const auto open = [&](Archive& a) {
            if (a.tried) return a.ok;
            a.tried = true;
            const auto maps = [](const std::string& n) {  // 2.0: and the models, for the trees
                return n.size() > 4 && (n.compare(n.size() - 4, 4, ".rsw") == 0 ||
                                        n.compare(n.size() - 4, 4, ".rsm") == 0 ||
                                        n.compare(n.size() - 4, 4, ".gnd") == 0 ||  // 2.6.18: its ground
                                        (n.compare(0, 13, "data\\texture\\") == 0 &&  // 3.0.4-beta.10: its pictures
                                         n.compare(n.size() - 4, 4, ".bmp") == 0));
            };
            std::string why;
            a.ok = a.grf ? a.g.openToRead(a.path, why) : a.zip.open(a.path, maps, why);  // 2.3.1: reading alone
            if (!a.ok) LOG_INFO("map objects: %s cannot be read (%s)", a.path.c_str(), why.c_str());
            return a.ok;
        };
        for (size_t i = 0; i < archives.size() && from.empty(); ++i) {
            Archive& a = *archives[i];
            open(a);
            if (!a.ok) continue;
            if (a.grf ? a.g.find(entry) && a.g.read(entry, bytes, error)
                      : a.zip.has(entry) && a.zip.read(entry, bytes, error))
                from = a.path.substr(a.path.find_last_of('\\') + 1);
        }
        rsw::World w;
        bool ok = false;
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
        // a file of the game's: the data folder first, then its archives (names as written, or lower case)
        // (3.0.20-beta.54: the readers here - the walls' colour indoors reads pictures too). 3.0.27-beta.70 (F167): and
        // the pictures and by the helpers - one of them at an archive at a time, its bytes inflated by each itself
        OneAtATime atArchives;
        const auto readGame = [&](const std::string& given, std::vector<uint8_t>& out) {
            goOn();
            const std::string entry = win::gamefiles::Reader::realName(dir, given);  // 3.0.24-beta.140
            const std::string low = lower(entry);
            if (win::gamefiles::readWhole(dir + "\\" + entry, out)) return true;
            std::string readWhy;
            for (size_t i = 0; i < archives.size() * 2; ++i) {  // each by both names
                Archive& a = *archives[i / 2];
                const std::string& as = i % 2 ? low : entry;
                grf::Archive::Stored stored;
                {
                    Locked l(atArchives.lock);
                    if (!open(a)) continue;
                    if (!a.grf) {
                        if (i % 2 && a.zip.has(low) && a.zip.read(low, out, readWhy)) return true;
                        continue;
                    }
                    if (!a.g.find(as) || !a.g.fetch(as, stored, readWhy)) continue;
                }
                if (grf::Archive::unpack(stored, out, readWhy)) return true;
            }
            return false;
        };
        // a texture in full colour with its mipmaps, each half of the one before; `keyed`: the magenta
        // see-through (3.0.4-beta.14, the models' leaves and fences, as the game keys them; 3.0.9-beta.3
        // the ground's too - R-6JBVTG, Izlude's bridge and wall)
        // (3.0.20-beta.53: `mips` false - its first level alone, for what only looks at it)
        const auto picture = [&](const std::string& name, bool keyed, bool mips = true) {
            OwnGround::Picture pic;
            std::vector<uint8_t> tb;
            std::vector<uint32_t> argb;
            int pw = 0, ph = 0;
            bool alpha = false;
            const std::string low = lower(name);
            const bool tga = low.size() > 4 && low.compare(low.size() - 4, 4, ".tga") == 0;
            const bool jpg = low.size() > 4 && low.compare(low.size() - 4, 4, ".jpg") == 0;  // the water's
            if (!readGame("data\\texture\\" + name, tb) ||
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
            while (mips && (pw > 1 || ph > 1)) {
                std::vector<uint32_t> half;
                int hw = 0, hh = 0;
                full_colour::halve(pic.levels.back(), pw, ph, half, hw, hh);
                if (half.empty()) break;
                pic.levels.push_back(std::move(half));
                pw = hw, ph = hh;
            }
            return pic;
        };
        // 3.0.27-beta.70 (F167): many of them after those there already, by the helpers, each as `kept` leaves it
        const auto pictures = [&](const std::vector<std::string>& names, std::vector<OwnGround::Picture>& into,
                                  OwnGround::Picture (*kept)(OwnGround::Picture) = nullptr) {
            const size_t from = into.size();
            into.resize(from + names.size());
            parallel::all(run, names.size(), [&](size_t k) {
                into[from + k] = kept ? kept(picture(names[k], true)) : picture(names[k], true);
            });
        };
        // 3.0.27-beta.45 (cmd_fild08's hill between two neighbours in stripes - cliffs, a sand's rim, a river's bed
        // laid side by side): whether the land may be covered in a picture, by its texels (a level of 64 at the most)
        const auto mayCover = [](const OwnGround::Picture& p) {
            size_t k = 0;
            while (k + 1 < p.levels.size() && std::max(p.width >> k, p.height >> k) > 64) ++k;
            const int pw = std::max(p.width >> k, 1), ph = std::max(p.height >> k, 1);
            return k < p.levels.size() && p.levels[k].size() >= size_t(pw) * size_t(ph) &&
                   outskirts::plainPicture(p.levels[k].data(), pw, ph);
        };
        // 3.0.24-beta.74 (the owner 29.11: «сделай просто дерижабли и чтобы их было видно на каждой карте и они
        // двигались в небе»): the airship's model and pictures with the run's first map - Izlude's own (core/airships
        // kModel), at the middle with no turn; the renderer turns and moves it
        if (!airshipTried) {
            std::vector<uint8_t> mb;
            rsm::Model file;
            std::string why;
            if (readGame(std::string("data\\model\\") + airships::kModel, mb) &&
                rsm::parse(mb.data(), mb.size(), file, why)) {
                auto model = std::make_shared<AirshipModel>();
                rsw::Model at;
                at.file = airships::kModel;
                std::vector<std::string> names;
                model->mesh = own_models::place({at}, {&file}, 1, 1, 10.0f, names);
                unsigned read = 0;
                pictures(names, model->pictures);
                for (const OwnGround::Picture& p : model->pictures) read += p.levels.empty() ? 0 : 1;
                LOG_INFO("airships: the model read - %u triangles, %u of %u pictures",
                         unsigned(model->mesh.indices.size() / 3), read, unsigned(names.size()));
                Locked l(shared_->lock);
                shared_->airship = std::move(model);
            } else {
                LOG_INFO("airships: the model not read (%s)", why.empty() ? "not among the game's files" : why.c_str());
            }
            airshipTried = true;
        }
        // 3.0.24-beta.131 (the owner 1.12: «в море корабли плавать должны, а в озерах лодки»; core/vessels): the
        // ships' and the boats' models and pictures with the run's first map, each at its kind's scale
        if (!vesselsTried) {
            auto models = std::make_shared<VesselModels>();
            unsigned read = 0, triangles = 0;
            std::string missing;
            const auto readOne = [&](const vessels::Kind& kind, AirshipModel& into) {
                std::vector<uint8_t> mb;
                rsm::Model file;
                std::string why;
                if (!readGame(std::string("data\\model\\") + kind.file, mb) ||
                    !rsm::parse(mb.data(), mb.size(), file, why)) {
                    missing += missing.empty() ? "" : ", ";
                    missing += why.empty() ? "not among the game's files" : why;
                    return;
                }
                rsw::Model at;
                at.file = kind.file;
                at.scale[0] = at.scale[1] = at.scale[2] = kind.scale;
                std::vector<std::string> names;
                into.mesh = own_models::place({at}, {&file}, 1, 1, 10.0f, names);
                pictures(names, into.pictures);
                ++read;
                triangles += unsigned(into.mesh.indices.size() / 3);
            };
            for (int k = 0; k < vessels::kShipKinds; ++k) readOne(vessels::kShips[k], models->ships[k]);
            for (int k = 0; k < vessels::kBoatKinds; ++k) readOne(vessels::kBoats[k], models->boats[k]);
            LOG_INFO("vessels: %u of %d models read (ships and boats), %u triangles%s%s", read,
                     vessels::kShipKinds + vessels::kBoatKinds, triangles, missing.empty() ? "" : "; not read: ",
                     missing.c_str());
            {
                Locked l(shared_->lock);
                shared_->vessels = std::move(models);
            }
            vesselsTried = true;
        }
        // 3.0.25-beta.46 (the owner 12.12 «делай 1,4,5,6»; core/sleigh): Lutie's sleigh, its reindeer and Santa with
        // the run's first map - the model as the airship's at kScale, the NPCs' sprites as the game has them (their
        // palette pictures with mipmaps, their actions)
        if (!sleighTried) {
            auto model = std::make_shared<SleighModel>();
            std::vector<uint8_t> mb;
            rsm::Model file;
            std::string why;
            unsigned read = 0;
            if (readGame(std::string("data\\model\\") + sleigh::kModel, mb) &&
                rsm::parse(mb.data(), mb.size(), file, why)) {
                rsw::Model at;
                at.file = sleigh::kModel;
                at.scale[0] = at.scale[1] = at.scale[2] = sleigh::kScale;
                std::vector<std::string> names;
                model->sleigh.mesh = own_models::place({at}, {&file}, 1, 1, 10.0f, names);
                pictures(names, model->sleigh.pictures);
                for (const OwnGround::Picture& p : model->sleigh.pictures) read += p.levels.empty() ? 0 : 1;
            }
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
                    int pw = im.w, ph = im.h;
                    while (!pic.levels.empty() && (pw > 1 || ph > 1)) {
                        std::vector<uint32_t> half;
                        int hw = 0, hh = 0;
                        full_colour::halve(pic.levels.back(), pw, ph, half, hw, hh);
                        if (half.empty()) break;
                        pic.levels.push_back(std::move(half));
                        pw = hw, ph = hh;
                    }
                    into.pictures.push_back(std::move(pic));
                }
                return !into.pictures.empty() && !into.act.actions.empty();
            };
            const bool deer = sprite(sleigh::kReindeerSprite, model->reindeer);
            const bool santa = sprite(sleigh::kSantaSprite, model->santa);
            LOG_INFO("sleigh: Lutie's sleigh read - %u triangles, %u of %u pictures%s%s; its reindeer %s, Santa %s",
                     unsigned(model->sleigh.mesh.indices.size() / 3), read, unsigned(model->sleigh.pictures.size()),
                     why.empty() ? "" : " - ", why.c_str(), deer ? "read" : "not read", santa ? "read" : "not read");
            if (!deer) model->reindeer = SleighModel::Sprite{};
            if (!santa) model->santa = SleighModel::Sprite{};
            {
                Locked l(shared_->lock);
                shared_->sleigh = std::move(model);
            }
            sleighTried = true;
        }
        // 2.6.18: its ground's heights, where its .rsw came from or after it (the walls between a fire and a shadow)
        ground_heights::Ground ground;
        MapWorld::VaultRock rock;        // 3.0.20-beta.54
        rooms::Map roomsOfMap;           // 3.0.20-beta.57
        terrain::Mesh flatWallsMesh;     // 3.0.23-beta.8: Direct3D 11's room walls
        std::unique_ptr<OwnGround> own;  // 3.0.4-beta.10
        // 3.0.27-beta.51 (F87): the ground's own hold of the snow (core/snow_hold), from the ground as it is drawn -
        // the neighbours' with ours where they were read. Its wish looked at once, as late as that ground lives: told
        // with the map's first pictures, the map is not read again for it
        snowhold::Map hold;
        bool holdLooked = false;
        const auto wantHold = [&] {
            if (!holdLooked) {
                wished.snowHold = lookAt(mapreads::Look::Snow).snowHold;
                holdLooked = true;
            }
            return wished.snowHold && outdoors(name);
        };
        const auto toldHold = [&](const char* whose) {
            LOG_INFO("snow: %s - its ground's own hold of it by its slopes, %dx%d cells (%s), the land's past it %dx%d",
                     name.c_str(), hold.width - 2 * snowhold::kMargin, hold.height - 2 * snowhold::kMargin, whose,
                     hold.landWidth, hold.landHeight);
        };
        // a model's file (the data folder, then the archives); an empty model where it is not read
        const auto readModel = [&](const std::string& file, rsm::Model& model) {
            std::vector<uint8_t> mb;
            std::string why;
            if (!readGame("data\\model\\" + file, mb) || !rsm::parse(mb.data(), mb.size(), model, why))
                model = rsm::Model{};
        };
        // 3.0.25-beta.6 (the owner 9.12 «делай все, все нравится» - the seasons page's 21; [effects]
        // holiday_garlands): a town's garlands - its roofs' eaves (core/garlands), each model as the map places it,
        // its plants' none; each file read once (not kept: a town's hundred and more). 3.0.25-beta.13: the icicles
        // along the same eaves
        // 3.0.25-beta.35 (the owner 11.12 on the drifts page: the posts «да»): an outdoor map's posts, lamps and thin
        // trees (core snowdrifts::postOf: tall, thin at the foot, standing on the ground) - their feet, the drifts'
        // heaps round them; the models read once for the eaves and the posts both
        struct Stands {
            bool eaves = false, posts = false;  // what it was made for
            std::vector<garlands::Bulb> bulbs;
            std::vector<garlands::Icicle> icicles;
            std::vector<snowdrifts::Foot> feet;
        };
        const auto standsOf = [&](bool eavesToo, bool postsToo) {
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
                LOG_INFO("map objects: %s - no room to read its models for the garlands and the drifts: none",
                         name.c_str());
            }
            return out;
        };
        // 3.0.29-beta.46: beside the ground, by the wishes as they are told till then - they are looked at late all the
        // same (a season tells its own with the map's first pictures), and made anew then where they are others
        Stands stands;
        Branch standsBranch{true};
        // its models' middles (own_models::Middles) and how many vertices they are of, on another likewise
        own_models::Middles middles;
        size_t middlesOf = 0;
        std::vector<std::shared_ptr<void>> after;  // what is let go once the map is given
        if (ok) {
            const std::string gnd = win::gamefiles::Reader::realName(dir, "data\\" + name + ".gnd");  // .140
            std::vector<uint8_t> gb;
            std::string gfrom, why;
            if (win::gamefiles::readWhole(dir + "\\" + gnd, gb)) gfrom = "the data folder";
            for (size_t i = 0; i < archives.size() && gfrom.empty(); ++i) {
                Archive& a = *archives[i];
                if (!open(a)) continue;
                if (a.grf ? a.g.find(gnd) && a.g.read(gnd, gb, why) : a.zip.has(gnd) && a.zip.read(gnd, gb, why))
                    gfrom = a.path.substr(a.path.find_last_of('\\') + 1);
            }
            if (gfrom.empty())
                LOG_INFO("map objects: %s.gnd is in neither the data folder nor DATA.INI's archives", name.c_str());
            else if (!ground_heights::parse(gb.data(), gb.size(), ground, why))
                LOG_INFO("map objects: %s.gnd (%s): %s", name.c_str(), gfrom.c_str(), why.c_str());
            wished.settings = lookAt(mapreads::Look::Ground).settings;
            const bool roomWalls = wished.settings.roomWalls;  // 3.0.20-beta.71
            const bool outskirtsRelief = wished.settings.outskirtsRelief;  // 3.0.22-beta.16
            // 3.0.29-beta.27: in the game's own process (Direct3D 11) by the room its memory has
            const mapwishes::Part part = mapwishes::partOf(wished.settings, kindOf(name));
            const bool inGame = sizeof(void*) == 4 && part == mapwishes::Part::Ring;
            own_ground::RingRoom room4 = own_ground::RingRoom::Ring;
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
            const bool nearRing = wished.settings.nearRing && room4 == own_ground::RingRoom::Ring;  // 3.0.24-beta.61
            const bool easeSeams = wished.settings.easeSeams;  // 3.0.24-beta.79
            const bool realTowns = wished.settings.realTowns;  // 3.0.24-beta.159
            const bool seamsByPortals = wished.settings.seamsByPortals;  // 3.0.27-beta.8
            const bool farMapsWanted = wished.settings.farMaps;  // 3.0.24-beta.80
            const bool worldSeaWanted = wished.settings.worldSea;
            const bool farTexturesWanted = wished.settings.farTextures;  // 3.0.24-beta.155
            const bool sunShadowsWanted = wished.settings.sunShadows;  // 3.0.27-beta.69
            // 3.0.4-beta.10: the own ground - its whole .gnd, its textures. 3.0.4-beta.20: no room for it in the game's
            // memory (32-bit) - the game's own ground, the game goes on
            // 3.0.23-beta.6: or, «Своя земля» off, for the 3D view's walls of a map under a roof alone
            // 3.0.24-beta.62 (the owner: «всем»): «Своя земля» off, outdoors - read for the near ring alone: the
            // neighbours' ground, ours past the game's sight, the models and the water there (the game's ground kept)
            if (part != mapwishes::Part::None && room4 != own_ground::RingRoom::None && !gfrom.empty()) try {
                own = std::make_unique<OwnGround>();
                own->wallsOnly = part == mapwishes::Part::Walls;
                own->nearOnly = part == mapwishes::Part::Ring;
                gnd::Ground full;
                if (!gnd::parse(gb.data(), gb.size(), full, why)) {
                    LOG_INFO("own ground: %s.gnd (%s): %s", name.c_str(), gfrom.c_str(), why.c_str());
                    own.reset();
                } else {
                    withHelpers();
                    if (run) {
                        const Wishes told = [&] {  // not looked at yet: another may still be told
                            Locked l(shared_->lock);
                            return shared_->wishes;
                        }();
                        const bool eavesToo = told.eaves && town(name), postsToo = told.driftPosts && outdoors(name);
                        if ((eavesToo || postsToo) && !ground.corners.empty())
                            standsBranch.begin([&, eavesToo, postsToo] { stands = standsOf(eavesToo, postsToo); });
                    }
                    // 3.0.20-beta.71 (the owner's check list, 18 «есть стены чёрные», his pick (a) of the interiors'
                    // options): in a house the makers' black blocks beside the rooms given the room's own wall
                    // picture - for the 3D view (core/room_blocks); before the filler's own textures and the pictures
                    if (roomWalls && cave_vault::ceilingFor(name, outdoors(name))) {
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
                    // 3.0.27-beta.66 (F158): the makers' forgotten white row along our edge - in the land's look
                    // alone; the game's own keeps its white (gameCells below)
                    std::vector<groundcolours::GameCell> gameCells;
                    if (outdoors(name)) groundcolours::mendWhiteEdge(full, &gameCells);
                    // 3.0.27-beta.66 (F160): no sky through the ground at the foot of a tower
                    if (const size_t closed = outdoors(name) ? groundholes::mend(full, &gameCells) : 0)
                        LOG_INFO("own ground: %s - %zu cells its makers laid no ground on, small holes under its "
                                 "towers and houses, closed", name.c_str(), closed);
                    bool ourSea = false;  // a sea's map (nearring::seaMap)
                    {  // 3.0.20-beta.48 (the audit's question 3): the makers' filler round the ground (BACKSIDE.BMP,
                       // BLACK.BMP; dry) the 3D view's land takes - its cells' tops given textures of their own, for
                       // the renderer to leave out where the land is drawn. Before the pictures are read (theirs too)
                        outskirts::Options filler;
                        filler.water = w.waterKnown;
                        filler.waterLevel = w.waterLevel;
                        // 3.0.27-beta.48 (nif_fild02's chasm: a light patch of land in it): the makers' own pits
                        // stay as the file has them - outdoors, where the land would take them
                        if (outdoors(name)) own->pits = outskirts::pitsOf(full, filler);
                        filler.pits = &own->pits;
                        // 3.0.27-beta.49 (ve_fild03's north from above: a black patch cut off straight by the land):
                        // its makers' black paint round it taken off in the ring's lids
                        if (outdoors(name)) own->outside = outskirts::outsideOf(full, filler);
                        filler.outside = &own->outside;
                        ourSea = nearring::seaMap(full, filler);  // 3.0.27-beta.53 (F109): not by their frame alone
                        if (!own->outside.empty())
                            LOG_INFO("own ground: %s - %zu cells round it its makers painted black: in the 3D view in "
                                     "their own pictures and light", name.c_str(),
                                     size_t(std::count_if(own->outside.begin(), own->outside.end(),
                                                          [](int32_t s) { return s >= 0; })));
                        own->fillerTextures = outskirts::splitFiller(full, filler);
                        // 3.0.24-beta.85 (R-B5URTU): the edge's cells blackened by their colour too; 3.0.27-beta.23
                        // (cmd_fild08): and the makers' black line along the filler (outskirts::fillerCellsOf)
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
                                LOG_INFO("own ground: %s - the makers' dark line along its ends off %zu cells",
                                         name.c_str(), ends);
                        }
                        if (!own->pits.empty())  // 3.0.27-beta.50: their ways out their frame shut
                            LOG_INFO("own ground: %s - %zu cells of a pit of its makers' own left black as in the "
                                     "game, %zu of them their frame across its way out, in the 3D view at its floor's "
                                     "height", name.c_str(),
                                     size_t(std::count_if(own->pits.begin(), own->pits.end(),
                                                          [](uint8_t p) { return p != 0; })),
                                     size_t(std::count(own->pits.begin(), own->pits.end(), outskirts::kPitShut)));
                    }
                    // 3.0.24-beta.61 (the owner 29.11: «Вариант 1: соседи в 3D вплотную», «всем»; core/near_ring):
                    // outdoors the neighbours on the world sheet - read, lifted to this map's level, merged with it
                    // (their textures and lightmaps after ours): the third mesh of their real ground below
                    struct NearMap {
                        std::string map;
                        gnd::Ground g;
                        rsw::World w;
                        bool world = false;
                        bool sea = false;  // 3.0.24-beta.69: a sea's map (seaMap) - a hole beside it sea
                        float dx = 0, dz = 0, lift = 0;
                        // 3.0.24-beta.159: a field's by our town - its .gat's decks (nearring::decksOf) over its
                        // ground as read, before the ring heals and eases it
                        std::vector<uint8_t> decks;
                        // 3.0.29-beta.46: where its .gat lets walk (nearring::walkOf), read with it and once, not by
                        // each step that asks; whether it is there
                        std::vector<uint8_t> walk;
                        bool gat = false;
                        // 3.0.24-beta.160: its models on its painted copy's floor levelled (nearring::onFloor)
                        std::vector<size_t> floorProps;
                        // 3.0.27-beta.59: its models on its land laid on the sea's bed (ringstands::onLaid)
                        std::vector<size_t> onLaid;
                        // 3.0.27-beta.19: a town by our field (a field by our town) placed onto the field's painted
                        // copy of the town (core/twin_fit) - the copy's floor not levelled: the town stands on it
                        bool onCopy = false;
                        // 3.0.27-beta.42 (R-B5FYPU): a town by our field (a field by our town) placed by its bridge
                        // (twinfit::bridgeFit) - its seam with ours not stitched, the cliff there of its picture
                        bool byBridge = false;
                        std::vector<uint32_t> light;  // 3.0.27-beta.46: its cells' lightmaps as read (Piece::light)
                        // 3.0.27-beta.48: its makers' own pits (outskirts::pitsOf), its filler past the lids
                        // (nearring::leftFiller) - the land's
                        std::vector<uint8_t> pits, left;
                        // 3.0.27-beta.54 (core/ring_slopes): its corners before the first ease, its cells under a house
                        ringslopes::Heights makers;
                        std::vector<uint8_t> houses;
                        std::vector<float> madeY;  // 3.0.27-beta.55: its models' heights then (core/ring_stands)
                        size_t healed = 0;         // its filler's cells healed
                    };
                    std::vector<NearMap> nearMaps;
                    std::unique_ptr<nearring::Merged> merged;
                    ringwater::Waters ringWaters;  // 3.0.27-beta.43: the waters over its cells
                    landlight::Field landLight;    // 3.0.27-beta.62: the light of the land past it
                    ULONGLONG landMs = 0;          // telling it and that land's pictures
                    // 3.0.27-beta.8 ([view3d] seams_by_portals with ease_seams): the stitch's change of each merged
                    // cell's height - the neighbours' models there moved with their ground
                    std::vector<float> stitchMoved;
                    // 3.0.24-beta.61: the neighbours' models' files, each read once; 3.0.27-beta.54: by the ring's
                    // ground already (their houses' feet: core/ring_slopes)
                    std::map<std::string, std::unique_ptr<rsm::Model>> nearFiles;
                    const auto readModel = [&readGame](const std::string& file, rsm::Model& into) {
                        std::vector<uint8_t> mb;
                        std::string modelWhy;
                        if (readGame("data\\model\\" + file, mb) && rsm::parse(mb.data(), mb.size(), into, modelWhy))
                            return true;
                        into = {};
                        return false;
                    };
                    const auto nearFileOf = [&](const rsw::Model& mo) -> const rsm::Model* {
                        std::unique_ptr<rsm::Model>& f = nearFiles[lower(mo.file)];
                        if (!f) {
                            f = std::make_unique<rsm::Model>();
                            readModel(mo.file, *f);
                        }
                        return f->faces.empty() ? nullptr : f.get();
                    };
                    // 3.0.27-beta.70 (F167): those of a map's models not read yet at once, by the helpers
                    const auto readNearFiles = [&](const std::vector<rsw::Model>& models) {
                        std::vector<std::pair<const std::string*, rsm::Model*>> fresh;
                        for (const rsw::Model& mo : models) {
                            std::unique_ptr<rsm::Model>& f = nearFiles[lower(mo.file)];
                            if (!f) f = std::make_unique<rsm::Model>(), fresh.push_back({&mo.file, f.get()});
                        }
                        parallel::all(run, fresh.size(),
                                      [&](size_t k) { readModel(*fresh[k].first, *fresh[k].second); });
                    };
                    // 3.0.24-beta.80 (idea 6): the next maps past the ring - their real ground in the outskirts'
                    // place, their water with the neighbours'
                    struct FarMap {
                        std::string map;
                        gnd::Ground g;
                        rsw::World w;
                        bool world = false;
                        float dx = 0, dz = 0, lift = 0;
                        std::vector<uint8_t> left;  // 3.0.27-beta.48: its filler past the lids (Piece::left)
                    };
                    std::vector<FarMap> farMaps;
                    std::vector<std::vector<float>> farMeans;  // their pictures' colours
                    std::vector<nearring::Piece> farPieces;    // («far» a macro of Windows' headers)
                    std::unique_ptr<nearring::FarGround> farGround;
                    // 3.0.24-beta.80 (idea 2): our tile on the sheet (the world map painting's pixels)
                    struct {
                        bool known = false;
                        float l = 0, t = 0, w = 0, h = 0;
                    } ourTile;
                    // the world map painting's open sea at a ground cell of ours, 0 none or unwanted - 3.0.27-beta.54:
                    // its share there, its coast smooth (before: the painting's cells as they are - a stair of
                    // upright walls down to the sea's bed)
                    const auto paintedSea = [&](int x, int y) {
                        if (!ourTile.known || !w.waterKnown || !worldSeaWanted || !(ourTile.w > 0.0f) ||
                            !(ourTile.h > 0.0f))
                            return 0.0f;
                        return worldmap::openSea(ourTile.l + float(x) / float(full.width) * ourTile.w,
                                                 ourTile.t + ourTile.h -  // the sheet's y down: south
                                                     float(y) / float(full.height) * ourTile.h);
                    };
                    size_t healedOurs = 0, healedTheirs = 0;  // 3.0.24-beta.62: the makers' filler healed
                    const ULONGLONG nearFrom = GetTickCount64();
                    // 3.0.4-beta.14: its models, each file read once, placed as the map places them
                    // 3.0.24-beta.160: read before the near ring is made - a field's painted copy of a town found by
                    // their sizes there (its sunken floor levelled in the ring)
                    std::vector<std::string> modelNames, modelAsked;  // in lower case; as the map asks for them
                    std::vector<rsm::Model> files;
                    std::vector<uint8_t> filesOk;
                    std::vector<size_t> fileOf;
                    std::unordered_map<std::string, size_t> numberOf;
                    for (const rsw::Model& m : w.models) {
                        const auto [its, first] = numberOf.try_emplace(lower(m.file), modelNames.size());
                        if (first) modelNames.push_back(its->first), modelAsked.push_back(m.file);
                        fileOf.push_back(its->second);
                    }
                    files.resize(modelNames.size()), filesOk.resize(modelNames.size());
                    parallel::all(run, files.size(),
                                  [&](size_t k) { filesOk[k] = readModel(modelAsked[k], files[k]); });
                    std::vector<const rsm::Model*> perInstance;
                    for (size_t k : fileOf) perInstance.push_back(filesOk[k] ? &files[k] : nullptr);
                    // 3.0.24-beta.159 (R-SC9HX6 «два Геффена»; [view3d] real_towns): a field's painted copy of the town
                    // beside it in the ring (its makers' backdrop by the seam: gef_fild07's 46 of Geffen's walls,
                    // towers and houses 120-350 in front of the real ones) left out of ours - the town's own drawn
                    // there instead; the game's own of them hidden by the driver while the ring is drawn (leftOutOwn)
                    std::vector<char> ownLeftOut(w.models.size(), 0);
                    // 3.0.27-beta.19: of them the copies of a town placed onto them (NearMap::onCopy)
                    std::vector<char> ownStoodOn(w.models.size(), 0);
                    // 3.0.27-beta.20: of them the field's own pieces (no twin in the town: nearring::kOwnPiece), and
                    // the places of those kept over a sunken copy (its gate walls on the pit's rim)
                    std::vector<char> ownPiece(w.models.size(), 0);
                    std::vector<std::pair<float, float>> ownPieces;
                    std::vector<uint8_t> ourGat;  // 3.0.24-beta.160: a field's .gat - its decks and its walk map
                    // 3.0.27-beta.96 (F223): «Своя земля» and the neighbours off - a ring of none of them: the lids
                    // over the makers' black by our edge and the plain land past them (not in a map hung in the sky)
                    // 3.0.29-beta.28 (TestHD 30.12, jawaii): and with them on where the map has none beside it - it
                    // had no ring at all then, its sea ending at the edge (nearRing counts only the maps read)
                    const bool landAlone = own->nearOnly && wished.settings.landPast && !view3d::hungMap(name);
                    // .62: 64-bit alone; 3.0.29-beta.27: or asked for in the game's process
                    if ((sizeof(void*) == 8 || inGame) && (nearRing || landAlone) && !own->wallsOnly &&
                        outdoors(name)) {
                        std::vector<uint8_t> sb;
                        worldmap::Sheet sheet;
                        std::vector<realhz::Neighbour> round, past;  // of them the next maps past those
                        if (win::gamefiles::readWhole(layout::join(dir, layout::kReferenceWorld), sb) &&
                            worldmap::parse(std::string(sb.begin(), sb.end()), sheet)) {
                            if (nearRing) round = realhz::neighbours(sheet, name, 1);
                            if (nearRing && farMapsWanted) past = realhz::neighbours(sheet, name, 2);
                            std::set<std::string> taken = {name};
                            for (const realhz::Neighbour& n : round) taken.insert(n.map);
                            past.erase(std::remove_if(past.begin(), past.end(),
                                                      [&taken](const realhz::Neighbour& n) {
                                                          return taken.count(n.map) != 0;
                                                      }),
                                       past.end());
                        }
                        const auto readNear = [&](const realhz::Neighbour& n, NearMap& nm) {
                            std::vector<uint8_t> nb;
                            std::string nwhy;
                            if (!readGame("data\\" + n.map + ".gnd", nb) ||
                                !gnd::parse(nb.data(), nb.size(), nm.g, nwhy))
                                return;  // its files not here: the outskirts on that side
                            nm.map = n.map;
                            nm.dx = n.dx, nm.dz = n.dz;
                            outskirts::nameFiller(nm.g);          // 3.0.27-beta.63
                            groundcolours::mendWhiteEdge(nm.g);  // 3.0.27-beta.66
                            groundholes::mend(nm.g);             // 3.0.27-beta.66
                            nm.light = nearring::lightsOf(nm.g);
                            nm.world = readGame("data\\" + n.map + ".rsw", nb) &&
                                       rsw::parse(nb.data(), nb.size(), nm.w, nwhy);
                            // 3.0.24-beta.159 ([view3d] real_towns): a field by our town - where its walk map
                            // stands over its ground, for its backdrop of us (nearring::backdropOf)
                            std::vector<uint8_t> gat;
                            nm.gat = readGame("data\\" + n.map + ".gat", gat);
                            if (nm.gat) nm.walk = nearring::walkOf(gat, nm.g.width, nm.g.height);
                            if (nm.gat && realTowns && nm.world && realhz::landmark(name) && fieldMap(n.map))
                                nm.decks = nearring::decksOf(gat, nm.g);
                            // 3.0.24-beta.62: its black filler round it its real ground's (no black at the seam)
                            outskirts::Options theirFiller;
                            theirFiller.water = nm.world && nm.w.waterKnown;
                            theirFiller.waterLevel = nm.w.waterLevel;
                            nm.pits = outskirts::pitsOf(nm.g, theirFiller);  // 3.0.27-beta.48
                            theirFiller.pits = &nm.pits;
                            const std::vector<int32_t> outside = outskirts::outsideOf(nm.g, theirFiller);
                            theirFiller.outside = &outside;  // 3.0.27-beta.49
                            // 3.0.24-beta.73 (R-RSEB5W): at its real ground's height, over its filler's own too
                            // (the game never draws its black) - izlude's band stood 45 over its sea
                            // 3.0.27-beta.43: and its frame under its water (moc_fild17's canal round it)
                            const std::vector<uint8_t> wetFrame = nearring::wetFrameOf(nm.g, theirFiller);
                            nm.healed = nearring::healFiller(nm.g, theirFiller, nullptr,
                                                             wetFrame.empty() ? nullptr : &wetFrame);
                            nm.lift = nearring::liftOf(full, nm.g, w.waterKnown, w.waterLevel,
                                                       nm.world && nm.w.waterKnown, nm.w.waterLevel, nm.dx, nm.dz);
                            // 3.0.24-beta.62: a sea's map (Izlude, Alberta) a sea floor under its open cells - its
                            // water laid over them below, no holes in its sea
                            nm.sea = nm.world && nm.w.waterKnown && nearring::seaMap(nm.g, nm.w.waterLevel);
                            if (nm.sea) nm.g = nearring::seaFloor(nm.g, nm.w.waterLevel);
                        };
                        const auto readNext = [&](const realhz::Neighbour& n, FarMap& fm) {
                            std::vector<uint8_t> fb;
                            std::string fwhy;
                            if (!readGame("data\\" + n.map + ".gnd", fb) ||
                                !gnd::parse(fb.data(), fb.size(), fm.g, fwhy))
                                return;
                            fm.map = n.map;
                            fm.dx = n.dx, fm.dz = n.dz;
                            outskirts::nameFiller(fm.g);          // 3.0.27-beta.63
                            groundcolours::mendWhiteEdge(fm.g);  // 3.0.27-beta.66
                            fm.world = readGame("data\\" + n.map + ".rsw", fb) &&
                                       rsw::parse(fb.data(), fb.size(), fm.w, fwhy);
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
                        };
                        // 3.0.27-beta.70 (F167): each by itself, all of them at once by the helpers, the warps too
                        std::vector<NearMap> nearRead(round.size());
                        std::vector<FarMap> farRead(past.size());
                        parallel::all(run, round.empty() ? 0 : 1 + round.size() + past.size(), [&](size_t k) {
                            if (k == 0) loadWarps(dir, warps, warpsFrom);
                            else if (k <= round.size()) readNear(round[k - 1], nearRead[k - 1]);
                            else readNext(past[k - 1 - round.size()], farRead[k - 1 - round.size()]);
                        });
                        for (NearMap& nm : nearRead)
                            if (!nm.map.empty()) healedTheirs += nm.healed, nearMaps.push_back(std::move(nm));
                        // 3.0.24-beta.63 (R-NV4XPK, R-JKZHES - Payon's south bridge: «мосты не сходятся. и таких много
                        // мест»): the sheet's tiles are a picture's (Payon 393 cells high for its 360: a 20-cell gap
                        // filled with made-up land, pay_fild01 11 cells aside) - placed by the warps between the maps,
                        // edges touching; else touching the ones beside them on the sheet; one over another left out
                        // 3.0.27-beta.8 ([view3d] seams_by_portals): the landing rule - a warp's landing on the warp,
                        // the maps' painted borders past their portals over each other (ours drawn there); the next
                        // maps by the warps from these (placeNext) - off: the edges touching, the next by the sheet
                        const auto tileOf = [&sheet](const std::string& m, worldplace::Map& at) {
                            for (const worldmap::Tile& t : sheet.world)
                                if (t.map == m) at.l = float(t.l), at.t = float(t.t), at.sw = float(t.w),
                                                at.sh = float(t.h);
                        };
                        worldplace::Map oursAt;
                        std::vector<worldplace::Map> places;
                        // 3.0.27-beta.59 (core/seam_lifts): our water's level (NaN: none, or lava); one of the maps
                        // round ours as they take it; what their lifts became, for the log
                        const float ourSurface =
                            nearring::shownWater(full, w.waterKnown, w.waterType, w.waterLevel);
                        const auto bodyOf = [](const auto& m, bool held, bool next) {
                            seamlift::Body b;
                            b.map = m.map, b.g = &m.g, b.dx = m.dx, b.dz = m.dz, b.lift = m.lift;
                            if (m.world && m.w.waterKnown && m.w.waterType != 4) b.level = m.w.waterLevel;
                            b.held = held, b.hung = nearring::hungGround(m.g), b.next = next;
                            b.left = m.left.empty() ? nullptr : &m.left;
                            return b;
                        };
                        const auto howLifted = [](const std::vector<seamlift::Body>& bodies,
                                                  const std::vector<float>& lifts) {
                            std::string how;
                            for (size_t k = 0; k < bodies.size() && k < lifts.size(); ++k) {
                                if (!(std::fabs(lifts[k] - bodies[k].lift) > 0.5f)) continue;
                                char line[96];
                                std::snprintf(line, sizeof line, "%s%s %+.1f -> %+.1f", how.empty() ? "" : ", ",
                                              bodies[k].map.c_str(), double(bodies[k].lift), double(lifts[k]));
                                how += line;
                            }
                            return how;
                        };
                        if (!nearMaps.empty() || landAlone)  // (.27-beta.98: the open sea round it without them too)
                            for (const worldmap::Tile& t : sheet.world)  // 3.0.24-beta.80 (idea 2)
                                if (t.map == name)
                                    ourTile.known = true, ourTile.l = float(t.l), ourTile.t = float(t.t),
                                    ourTile.w = float(t.w), ourTile.h = float(t.h);
                        if (!nearMaps.empty()) {
                            oursAt.map = name, oursAt.w = full.width * 2, oursAt.h = full.height * 2;
                            tileOf(name, oursAt);
                            for (const NearMap& nm : nearMaps) {
                                worldplace::Map at;
                                at.map = nm.map, at.w = nm.g.width * 2, at.h = nm.g.height * 2;
                                at.dx = nm.dx, at.dz = nm.dz;
                                tileOf(nm.map, at);
                                places.push_back(at);
                            }
                            worldplace::place(oursAt, places, warps,
                                              seamsByPortals ? worldplace::Rule::Landing : worldplace::Rule::Edges);
                            // 3.0.27-beta.19 (the owner 17.12 «посмотри склейку по мсп, там проблемы»: from gef_fild07
                            // Geffen's west gate a cliff 48 over the field, its walls 10 cells short of the field's
                            // painted copy of them; [view3d] real_towns): a town by a field placed onto the field's
                            // copy of it - the twins of their models (core/twin_fit): the offset and the height of
                            // them all; the town's lift the copy's, not the dry medians' (Geffen's floor in its bowl,
                            // its rim at the field's grass)
                            std::string onCopyHow, byBridgeHow;
                            if (seamsByPortals && realTowns) {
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
                                const auto overItsWater = [](const std::vector<twinfit::Model>& all,
                                                             const rsw::World& wd, const gnd::Ground& g) {
                                    std::vector<twinfit::Model> out;
                                    if (!wd.waterKnown) return out;
                                    for (const twinfit::Model& m : all)
                                        if (twinfit::overWater(g, wd.waterLevel, m.x, m.z)) out.push_back(m);
                                    return out;
                                };
                                const std::vector<twinfit::Model> ourModels = modelsOf(w);
                                for (size_t i = 0; i < nearMaps.size(); ++i) {
                                    NearMap& nm = nearMaps[i];
                                    worldplace::Map& at = places[i];
                                    if (!at.keep || !nm.world || realhz::landmark(nm.map) != ourField) continue;
                                    const float s = ourField ? 1.0f : -1.0f;  // the town's middle from the field's
                                    const std::vector<twinfit::Model> theirs = modelsOf(nm.w);
                                    const twinfit::Fit f = twinfit::fit(ourField ? ourModels : theirs,
                                                                        ourField ? theirs : ourModels,
                                                                        s * at.dx * 5.0f, s * at.dz * 5.0f);
                                    if (!f.found) {
                                        // 3.0.27-beta.42 (R-B5FYPU, the owner on pay_fild01 20.12 «мост порезаный»:
                                        // the field's bridge ending over the river at its edge, Payon's bank 4-5 cells
                                        // past it - the warps land on the two ends of the bridge, the landing rule put
                                        // Payon 32 GAT cells south of the field's copy of it): no painted copy - the
                                        // town placed by its bridge, the field's spans over its water and their twins
                                        // in the town (core/twin_fit; the census: pay_fild01 and Payon alone, both
                                        // ways); the lift by the water as it was (the decks within 5 of each other)
                                        const std::vector<twinfit::Model> fieldWet =
                                            ourField ? overItsWater(ourModels, w, full)
                                                     : overItsWater(theirs, nm.w, nm.g);
                                        const twinfit::Fit b =
                                            twinfit::bridgeFit(fieldWet, ourField ? theirs : ourModels,
                                                               s * at.dx * 5.0f, s * at.dz * 5.0f);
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
                            std::vector<NearMap> kept;
                            std::string how;
                            for (size_t i = 0; i < nearMaps.size(); ++i) {
                                const worldplace::Map& at = places[i];
                                char line[128];
                                std::snprintf(line, sizeof line, "%s%s %s (%.0f, %.0f)", how.empty() ? "" : ", ",
                                              at.map.c_str(),
                                              !at.keep       ? "left out"
                                              : at.via == 2 ? "by a warp"
                                              : at.via == 1 ? "touching"
                                                             : "by the sheet",
                                              double(at.dx), double(at.dz));
                                how += line;
                                if (at.keep && (at.inX != 0.0f || at.inZ != 0.0f)) {
                                    std::snprintf(line, sizeof line, " in (%.0f, %.0f)", double(at.inX),
                                                  double(at.inZ));
                                    how += line;
                                }
                                if (!at.keep) continue;
                                nearMaps[i].dx = at.dx, nearMaps[i].dz = at.dz;
                                kept.push_back(std::move(nearMaps[i]));
                            }
                            nearMaps = std::move(kept);
                            LOG_INFO("near ring: %s - placed %s (%zu warps known): %s", name.c_str(),
                                     seamsByPortals ? "by the portals" : "edges touching", warps.size(), how.c_str());
                            if (!onCopyHow.empty())
                                LOG_INFO("near ring: %s - onto the fields' painted copies of the towns (their models' "
                                         "twins; [view3d] real_towns): %s", name.c_str(), onCopyHow.c_str());
                            if (!byBridgeHow.empty())
                                LOG_INFO("near ring: %s - by the bridges over the fields' water (their spans' twins; "
                                         "[view3d] real_towns), the seam not stitched: %s",
                                         name.c_str(), byBridgeHow.c_str());
                            // 3.0.27-beta.59 (F128; yuno_fild07's castle bridge leaning 45 degrees, a cliff round
                            // Rachel): their heights by their portals and their seams, all of them together
                            // (core/seam_lifts) - the medians of the dry ground (liftOf) know nothing of where two maps
                            // meet. A town on its painted copy or by its bridge as laid (.20: from moc_fild12 Morocc
                            // onto its copy 83.5 lower, moc_fild19 beside it left - a cliff 30 between them)
                            if (seamsByPortals) {
                                std::vector<seamlift::Body> bodies;
                                for (const NearMap& nm : nearMaps)
                                    bodies.push_back(bodyOf(nm, nm.onCopy || nm.byBridge, false));
                                const std::vector<float> lifts = seamlift::lay(
                                    name, full, nearring::hungGround(full), ourSurface, bodies, warps);
                                for (size_t k = 0; k < nearMaps.size() && k < lifts.size(); ++k)
                                    nearMaps[k].lift = lifts[k];
                                const std::string liftsHow = howLifted(bodies, lifts);
                                if (!liftsHow.empty())
                                    LOG_INFO("near ring: %s - the maps round it at the heights their portals and their "
                                             "seams ask for (core/seam_lifts; [view3d] seams_by_portals): %s",
                                             name.c_str(), liftsHow.c_str());
                            }
                        }
                        // 3.0.24-beta.80 (the owner 29.11: «посмотри на нарисованную карту мира, как должен выглядеть
                        // мир», idea 6 «надо делать»): the next maps past these on the sheet - their real ground in
                        // the made-up land's place (by the sheet, lifted to ours; their filler healed), their water
                        if (!nearMaps.empty() && farMapsWanted) {
                            std::string farHow;
                            for (FarMap& fm : farRead)
                                if (!fm.map.empty()) farMaps.push_back(std::move(fm));
                            // 3.0.27-beta.8 ([view3d] seams_by_portals): by the warps from the ring's maps (the
                            // landing rule), the others by the sheet as before
                            std::vector<worldplace::Map> next;
                            if (seamsByPortals && !farMaps.empty()) {
                                for (const FarMap& fm : farMaps) {
                                    worldplace::Map at;
                                    at.map = fm.map, at.w = fm.g.width * 2, at.h = fm.g.height * 2;
                                    at.dx = fm.dx, at.dz = fm.dz;
                                    tileOf(fm.map, at);
                                    next.push_back(at);
                                }
                                worldplace::placeNext(oursAt, places, next, warps);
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
                        // 3.0.24-beta.73 (R-RSEB5W «а можно чтото с этими стыками сделать между картами?»): a sea's
                        // neighbour's land by its edge that no one walks on (its .gat) - the makers' backdrop of the
                        // land past it (izlude's north: Prontera's cliff and meadow, 45 over its sea, a long strip
                        // between prt_fild06's sea and its own) - laid on its sea's bed where past that edge lies a
                        // map's water (ours or a neighbour's; a hole of the sheet none - its sea a guess)
                        // 3.0.27-beta.26 (alb2trea on .25: round tur_dun01 a square wall 43 over the open sea - its
                        // makers' frame, past it no map): a hole of the sheet as the outskirts lay it - their sea by
                        // a sea's map (holeSea over ours and the neighbours'), there the makers' frame alone laid
                        // down; the next maps' past the ring no hole - land as before (their real ground lies there;
                        // their water none: alberta's corner 100 over its sea by a next map's lake in the census)
                        size_t sunkBackdrop = 0;
                        std::string sunkWhere;
                        if (!nearMaps.empty()) {
                            std::vector<nearring::Box> boxes{{{0, 0, full.width, full.height}, ourSea}};
                            std::vector<const gnd::Ground*> boxGround{&full};
                            std::vector<float> boxLevel{w.waterKnown ? w.waterLevel : std::nanf("")};
                            const auto box = [&](const gnd::Ground& g, float dx, float dz, float lift, bool sea,
                                                 float level) {
                                int x0 = 0, y0 = 0;
                                nearring::firstCellOf(full, {&g, dx, dz, lift}, x0, y0);
                                boxes.push_back({{x0, y0, x0 + g.width, y0 + g.height}, sea});
                                boxGround.push_back(&g), boxLevel.push_back(level);
                            };
                            for (const NearMap& o : nearMaps)
                                box(o.g, o.dx, o.dz, o.lift, o.sea,
                                    o.world && o.w.waterKnown ? o.w.waterLevel : std::nanf(""));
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
                                // 3.0.27-beta.59 (cmd_fild07 looking north-west: cmd_fild04's palms in the open sea):
                                // what stood on that land goes with it
                                std::vector<const rsm::Model*> stood;
                                readNearFiles(nm.w.models);
                                for (const rsw::Model& mo : nm.w.models) stood.push_back(nearFileOf(mo));
                                const std::vector<uint8_t> goes =
                                    ringstands::onLaid(made, laid, nm.g.width, nm.g.height, nm.g.zoom,
                                                       nm.w.waterLevel, nm.w.models, stood);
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
                        if (!nearMaps.empty() && realTowns && fieldMap(name)) {
                            std::vector<uint8_t> decks;
                            if (readGame("data\\" + name + ".gat", ourGat)) decks = nearring::decksOf(ourGat, full);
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
                                const float r = mo.rot[1] * 3.14159265f / 180.0f, c = std::cos(r), sn = std::sin(r);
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
                                        if (!nearring::twinAt(townAt, nearring::fileKey(mo.file), mo.pos[0], mo.pos[2],
                                                              nearring::kOwnPiece))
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
                        if (!nearMaps.empty() || landAlone) {
                            // 3.0.24-beta.160 (the owner's «да, делай оба пункта одной бетой»: «под спрятанной копией
                            // ... мощёная яма глубиной около 8 клеток с тёмными стенками ... поднять этот пол до уровня
                            // травы вокруг»): a field's painted copy of the town beside it - the makers' sunken floor
                            // under it (gef_fild07, gef_fild00, gef_fild04: a paved pit 30-60 under the field, dark
                            // walls) levelled with the field round it in the 3D view: the ring draws it (ours there its
                            // own textures - nearring::splitFloor - left out of our ground then), its props hidden
                            std::vector<uint8_t> copyFloor;
                            std::vector<int32_t> floorSurfaces;
                            size_t floorProps = 0;
                            const bool copyOfTown =
                                std::find(ownLeftOut.begin(), ownLeftOut.end(), char(1)) != ownLeftOut.end();
                            if (!ourGat.empty() && copyOfTown) {
                                std::vector<std::pair<float, float>> copyAt, stoodAt, places;
                                for (size_t i = 0; i < w.models.size(); ++i) {
                                    places.push_back({w.models[i].pos[0], w.models[i].pos[2]});
                                    if (ownLeftOut[i]) (ownStoodOn[i] ? stoodAt : copyAt).push_back(places.back());
                                }
                                const std::vector<uint8_t> walk = nearring::walkOf(ourGat, full.width, full.height);
                                // 3.0.27-beta.19: a copy with the town placed onto it - its floor the town's own, as
                                // the makers laid it (Geffen's in its bowl): not levelled; our props on it hidden
                                // with the copy (the town's own stand there)
                                if (!stoodAt.empty()) {
                                    const std::vector<uint8_t> stood =
                                        nearring::copyFloorOf(full, walk, w.waterKnown, w.waterLevel, stoodAt);
                                    const std::vector<size_t> onStood = nearring::onFloor(full, stood, places);
                                    // 3.0.27-beta.20 (the check of .19 on TestHD: from gef_fild07 Geffen's west wall
                                    // down to its battlements - the town in its bowl on the copy's floor 40 under the
                                    // field, the field's gate wall on the pit's rim hidden with the copy): over a
                                    // sunken copy the field's own pieces off its floor kept - its gate as the makers
                                    // put it, the town in its bowl behind it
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
                                        if (!ownLeftOut[i]) ownLeftOut[i] = 1, ++floorProps;
                                }
                                if (!copyAt.empty())
                                    copyFloor = nearring::copyFloorOf(full, walk, w.waterKnown, w.waterLevel, copyAt);
                                if (!copyFloor.empty()) {
                                    const std::vector<uint8_t> split =
                                        nearring::splitFloor(full, copyFloor, floorSurfaces);
                                    if (!split.empty()) {
                                        own->fillerTextures.resize(split.size(), 0);
                                        for (size_t t = 0; t < split.size(); ++t) own->fillerTextures[t] |= split[t];
                                    }
                                    for (const size_t i : nearring::onFloor(full, copyFloor, places))
                                        if (!ownLeftOut[i]) ownLeftOut[i] = 1, ++floorProps;
                                }
                            }
                            // 3.0.24-beta.160: from the town, a field's copy of us - the same floor levelled in the
                            // field's ground before the seam is eased; its props there left out with the copy
                            size_t townFloors = 0;
                            std::string townFloorsWhere;
                            if (realTowns && realhz::landmark(name)) {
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
                            }
                            if (townFloors)
                                LOG_INFO("near ring: %s - the fields' painted copies of it: their sunken floors "
                                         "levelled with the field round them ([view3d] real_towns): %s",
                                         name.c_str(), townFloorsWhere.c_str());
                            // 3.0.24-beta.62: our filler healed and handed to the ring - a lid over the game's black
                            // (the near ring alone keeps the game's ground), the seam eased to it
                            gnd::Ground ours = full;
                            std::vector<uint8_t> oursHealed;
                            outskirts::Options ourFiller;
                            ourFiller.water = w.waterKnown;
                            ourFiller.waterLevel = w.waterLevel;
                            ourFiller.pits = &own->pits;  // 3.0.27-beta.48
                            ourFiller.outside = &own->outside;  // 3.0.27-beta.49
                            // 3.0.24-beta.86: the ring alone - the game's faces there left out in the 3D view
                            // (Renderer::dropBand): the lid at the ground's own height, no ridge over the black.
                            // 3.0.25-beta.30 (hugel's rim: «Своя земля» on, a white strip 4.5 over the sea along its
                            // east edge, a black band under it - the lid at the filler's 2.8, our walls from the bed up
                            // to it): with our own ground likewise - its faces over the band left out (healOurBand)
                            healedOurs = nearring::healOurBand(full, ours, ourFiller, oursHealed, own->fillerTextures);
                            if (!copyFloor.empty()) {  // 3.0.24-beta.160: the copy's floor levelled in the ring's
                                nearring::unsplit(ours, floorSurfaces);
                                const size_t made = nearring::levelFloor(ours, copyFloor);
                                oursHealed.resize(copyFloor.size(), 0);
                                for (size_t c = 0; c < copyFloor.size(); ++c) oursHealed[c] |= copyFloor[c];
                                LOG_INFO("near ring: %s - its painted copy of the town's sunken floor levelled with "
                                         "the field round it in the 3D view: %zu cells (the ring's), %zu of its props "
                                         "on it hidden with the copy ([view3d] real_towns)",
                                         name.c_str(), made, floorProps);
                            }
                            own->bandCells = oursHealed;  // .25-beta.30: the band's water with our own ground too
                            // 3.0.24-beta.79 (the owner 29.11 on gef_fild07: «стыки между картами ... некрасиво»,
                            // idea 1): the neighbours' borders by the seams - the makers' ledges, trenches and ridges
                            // no one walks on - eased to the ground across (ours as it is, two neighbours to their
                            // middle); their models there moved with their ground ([view3d] ease_seams)
                            if (easeSeams) {
                                goOn();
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
                                const size_t eased = nearring::softenBorders(ours, borders, run);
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
                            // 3.0.24-beta.76 (R-3YAQNJ «потрібно заповнити порожнини»): the gaps of nothing between
                            // the maps' ground filled across (not in a map hung in the sky)
                            std::vector<uint8_t> keepOpen;
                            for (const NearMap& nm : nearMaps) keepOpen.push_back(nearring::hungGround(nm.g) ? 1 : 0);
                            std::vector<uint8_t> oursLeft;
                            parallel::all(run, nearMaps.size() + 1, [&](size_t k) {
                                if (k == nearMaps.size()) {
                                    oursLeft = nearring::leftFiller(ours, ourFiller);
                                    return;
                                }
                                NearMap& nm = nearMaps[k];
                                // 3.0.27-beta.48 (the census of 176 rings: on 26 the neighbours' filler past its lids
                                // black, on 7 nothing drawn over ours under a neighbour's rectangle): the land's (a
                                // map hung in the sky as it is)
                                if (keepOpen[k]) return;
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
                            goOn();
                            merged = std::make_unique<nearring::Merged>(nearring::merge(
                                ours, pieces, &oursHealed, &full, oursLeft.empty() ? nullptr : &oursLeft, &own->pits,
                                run));
                            // 3.0.27-beta.19 (the owner 17.12 «похоже там какаято проблема с высотами и склейкой»:
                            // over gef_fild07 long straight cliffs where two neighbours meet, gef_fild06|08 by y 336):
                            // their seams eased to the middle of them before ours is stitched ([view3d] ease_seams) -
                            // their water kept, a map hung in the sky left as it is; their models moved with them
                            std::vector<float> betweenMoved;
                            std::vector<float> levels;  // each neighbour's water, lifted (NaN: none known)
                            std::vector<ringwater::Level> pieceWaters;
                            for (const NearMap& nm : nearMaps) {
                                levels.push_back(nm.world && nm.w.waterKnown && nm.w.waterType != 4
                                                     ? nm.w.waterLevel + nm.lift
                                                     : std::nanf(""));
                                pieceWaters.push_back({levels.back(), nm.w.waveHeight});
                            }
                            // 3.0.27-beta.43: the cells the maps' waters lie on, before any easing
                            const ringwater::Level ourWaters{
                                w.waterKnown && w.waterType != 4 ? w.waterLevel : std::nanf(""), w.waveHeight};
                            const std::vector<uint8_t> wetBefore =
                                ringwater::wetCells(*merged, pieceWaters, ourWaters);
                            goOn();
                            const std::vector<uint8_t> beds = nearring::bedCorners(*merged, levels);  // .59: too
                            if (easeSeams) {
                                betweenMoved.assign(merged->g.cells.size(), 0.0f);
                                const size_t between = nearring::easeBetween(*merged, nearring::kBetween, levels,
                                                                             keepOpen, &betweenMoved);
                                if (between)
                                    LOG_INFO("near ring: %s - the seams between the neighbours eased to the middle "
                                             "of them: %zu corners ([view3d] ease_seams)", name.c_str(), between);
                                else
                                    betweenMoved.clear();
                            }
                            // 3.0.24-beta.87 (R-B5URTU's left): a gap between two waters gets their water too - the
                            // surface over a cell of the merged grid: ours' or the neighbour's whose it is, where wet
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
                            goOn();
                            const size_t gaps = nearring::fillGaps(*merged, nearring::kGapFill, keepOpen, mergedWater);
                            if (gaps)
                                LOG_INFO("near ring: %s - %zu cells of nothing between the maps' ground filled across",
                                         name.c_str(), gaps);
                            if (const size_t bare = nearring::openBare(*merged, keepOpen))  // 3.0.27-beta.47
                                LOG_INFO("near ring: %s - %zu cells of the neighbours' with no ground by their outer "
                                         "edges and of the makers' filler past the lids: the land past them goes on "
                                         "into those",
                                         name.c_str(), bare);
                            // 3.0.27-beta.8 ([view3d] seams_by_portals): our seam meets the neighbours' walked
                            // land (their painted border under ours) - eased wider with ease_seams, their models
                            // with it
                            // 3.0.27-beta.42 (R-B5FYPU): a neighbour placed by its bridge as placed - stitched,
                            // its bank sank into our river from our edge (the bridge's end over the water again);
                            // 3.0.27-beta.44: but its bed under its water, met by ours
                            std::vector<uint8_t> heldByBridge;
                            for (const NearMap& nm : nearMaps) heldByBridge.push_back(nm.byBridge ? 1 : 0);
                            if (seamsByPortals && easeSeams)
                                nearring::stitch(*merged, nearring::kStitchLanding, &stitchMoved, &heldByBridge,
                                                 &levels, &beds);
                            else  // 3.0.27-beta.54: its changes told with ease_seams - the models with their ground
                                nearring::stitch(*merged, nearring::kStitch, easeSeams ? &stitchMoved : nullptr,
                                                 &heldByBridge, &levels, &beds);
                            // 3.0.27-beta.54 (TestHD 22.12, Geffen's west gate in winter: a bare green wall 55 high
                            // where the makers' plateau is flat - the eases' own, 39858 such cells over 180 rings;
                            // houses by the seams on ground turned under them): spread over the ground round them
                            if (easeSeams) {
                                const ULONGLONG slopesFrom = GetTickCount64();
                                std::vector<ringslopes::Piece> slopes(nearMaps.size());
                                std::vector<size_t> housesOf(nearMaps.size(), 0);
                                for (size_t k = 0; k < nearMaps.size(); ++k)
                                    if (!nearMaps[k].byBridge && !keepOpen[k] && nearMaps[k].world)
                                        readNearFiles(nearMaps[k].w.models);
                                parallel::all(run, nearMaps.size(), [&](size_t k) {
                                    NearMap& nm = nearMaps[k];
                                    ringslopes::Piece& p = slopes[k];
                                    p.makers = &nm.makers, p.width = nm.g.width, p.height = nm.g.height;
                                    nearring::firstCellOf(full, {&nm.g, nm.dx, nm.dz, nm.lift}, p.x0, p.y0);
                                    p.x0 += merged->ox, p.y0 += merged->oy;
                                    p.level = levels[k];
                                    p.held = nm.byBridge || keepOpen[k];
                                    if (p.held || !nm.world) return;
                                    for (const rsw::Model& mo : nm.w.models) {
                                        const auto f = nearFiles.find(lower(mo.file));  // (none added meanwhile)
                                        float foot[4];
                                        if (f == nearFiles.end() || f->second->faces.empty() ||
                                            !ringslopes::houseFoot(mo, *f->second, foot))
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
                            goOn();
                            // 3.0.27-beta.25 (moc_fild12 on TestHD 17.12: a black slit along its south crest): a
                            // neighbour's filler under its water - its sea's floor - stitched up out of it painted as
                            // the land beside it
                            // 3.0.27-beta.43 (TestHD 22.12 from pay_fild01 across the river by Payon's bridge: a
                            // black strip and a dry pebble bed; the census of the 74 rings: 7 thousand edges where a
                            // water hung over lower ground or two of them met in a step): the ring's waters as one,
                            // over the ground as it lies now - ours' level at our edge, the higher's between two
                            ringWaters = ringwater::over(*merged, wetBefore, pieceWaters, ourWaters);
                            if (ringWaters.flooded || ringWaters.dried || ringWaters.fallen)
                                LOG_INFO("near ring: %s - the neighbours' waters over the eased ground: let in over "
                                         "%zu cells dry in their maps, none over %zu raised out of them, none on %zu "
                                         "fallen with their ground down a chasm's side",
                                         name.c_str(), ringWaters.flooded, ringWaters.dried, ringWaters.fallen);
                            const size_t risen = nearring::paintRisenFiller(*merged, levels, ringWaters.surface);
                            if (risen)
                                LOG_INFO("near ring: %s - %zu cells of the neighbours' black filler under their water "
                                         "raised out of it by the seams: the land's picture beside them",
                                         name.c_str(), risen);
                            // 3.0.27-beta.49: our ground's picture on into the neighbours' chasms, fading out
                            if (const size_t mouths = nearring::lightMouths(*merged, ringWaters.surface))
                                LOG_INFO("near ring: %s - our ground goes on into the neighbours' chasms, fading out "
                                         "in their black: %zu cells",
                                         name.c_str(), mouths);
                            // 3.0.27-beta.61 (TestHD 24.12, gef_fild04 looking east: soot on a hillside between
                            // mjolnir_02 and mjolnir_06): their gorges' black as far as the ring has the gorges
                            {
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
                                const ringblack::Told told =
                                    ringblack::lighten(*merged, gorges, ringWaters.surface);
                                if (told.lightened || told.raised || told.ends)
                                    LOG_INFO("near ring: %s - the makers' black of the neighbours' gorges the ring "
                                             "has shallower: %zu cells lighter, %zu of their chasms raised beside "
                                             "lit ground given its picture; %zu of the dim ends of their maps lit; "
                                             "%llu ms",
                                             name.c_str(), told.lightened, told.raised, told.ends,
                                             static_cast<unsigned long long>(GetTickCount64() - blackFrom));
                            }
                            // 3.0.27-beta.64 (F157, hu_fild03 towards Hugel): what each map's makers would have laid
                            // past its edge - into the gaps filled between them here, for the soft rims over the next
                            // map and the land further on; the ring's cells have their pictures from here on
                            {
                                goOn();
                                const ULONGLONG pastFrom = GetTickCount64();
                                nearring::layPast(*merged, own->fillerCells, run);
                                const ULONGLONG gapsFrom = GetTickCount64();
                                uint32_t seed = 2166136261u;  // the map's name hashed (FNV-1a), as the outskirts'
                                for (const char c : name) seed = (seed ^ uint8_t(c)) * 16777619u;
                                const gappictures::Told told = gappictures::paint(*merged, seed);
                                LOG_INFO("near ring: %s - each map's ground laid on past its edge as its makers lay it "
                                         "(%llu ms), into %zu cells between them (%zu pictures over others, %llu ms)",
                                         name.c_str(), static_cast<unsigned long long>(gapsFrom - pastFrom), told.cells,
                                         told.over, static_cast<unsigned long long>(GetTickCount64() - gapsFrom));
                            }
                            if (!betweenMoved.empty()) {  // 3.0.27-beta.19: the models with the seams between them too
                                if (stitchMoved.size() != betweenMoved.size())
                                    stitchMoved.assign(betweenMoved.size(), 0.0f);
                                for (size_t c = 0; c < betweenMoved.size(); ++c) stitchMoved[c] += betweenMoved[c];
                            }
                            // 3.0.27-beta.32 (TestHD 18.12 on .31: from gef_fild13 a straight black line along
                            // gef_fild09's north edge east of Geffen - the next map gef_fild00's lake 20.6 over
                            // gef_fild09's beside it, each lifted to ours on its own): a next map whose water meets the
                            // ring's laid at that water's level, its ground with it
                            if (!farMaps.empty()) {
                                goOn();
                                // 3.0.27-beta.58 (louyang looking west: gon_fild01's water 52 over the sea past
                                // lou_fild01, a box standing in it): one that meets none of the ring's by the sea
                                // past its maps (nearring::seaMeetLift)
                                std::vector<nearring::Box> seaMaps;
                                std::vector<float> seaLevels;
                                seaMaps.push_back({{merged->ox, merged->oy, merged->ox + full.width,
                                                    merged->oy + full.height},
                                                   ourSea});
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
                                                                : nearring::holeSeaLevel(seaMaps, seaLevels, x, y,
                                                                                         painted, ourSurface);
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
                                    float lift = nearring::waterMeetLift(*merged, ours, np, levels, ourSurface,
                                                                         nearring::kWaterMeets, &meets, &by);
                                    if (!std::isfinite(lift))
                                        by = -2, lift = nearring::seaMeetLift(full, np, seaAt, &meets);
                                    if (!std::isfinite(lift)) continue;
                                    const bool there = std::fabs(lift - fm.lift) <= 0.5f;
                                    bodies.back().held = true, bodies.back().lift = there ? fm.lift : lift;
                                    if (there) continue;
                                    char line[192];
                                    std::snprintf(line, sizeof line, "%s%s %+.1f -> %+.1f (by %s, %zu cells)",
                                                  metHow.empty() ? "" : ", ", fm.map.c_str(), double(fm.lift),
                                                  double(lift),
                                                  by >= 0 && size_t(by) < nearMaps.size()
                                                      ? nearMaps[size_t(by)].map.c_str()
                                                  : by == -1 ? "ours"
                                                             : "the sea",
                                                  meets);
                                    metHow += line;
                                    fm.lift = lift;
                                }
                                if (!metHow.empty())
                                    LOG_INFO("near ring: %s - the next maps' water laid at that it meets: %s",
                                             name.c_str(), metHow.c_str());
                                // 3.0.27-beta.59 (F128): the others by their portals and seams, round the ring and
                                // those as they are, their rivers and lakes that end by the sea one water with it
                                if (seamsByPortals) {
                                    const std::vector<float> lifts = seamlift::lay(
                                        name, full, nearring::hungGround(full), ourSurface, bodies, warps, seaAt);
                                    for (size_t k = 0; k < farMaps.size() && nearMaps.size() + k < lifts.size(); ++k)
                                        farMaps[k].lift = lifts[nearMaps.size() + k];
                                    const std::string liftsHow = howLifted(bodies, lifts);
                                    if (!liftsHow.empty())
                                        LOG_INFO("near ring: %s - the next maps at the heights their portals and their "
                                                 "seams ask for (core/seam_lifts): %s",
                                                 name.c_str(), liftsHow.c_str());
                                }
                            }
                            // 3.0.24-beta.80 (idea 6): the next maps on our grid - eased by their edges against
                            // nothing, whole up to the ring's own land and ours
                            if (!farMaps.empty()) {
                                // 3.0.24-beta.92 (the desktop check 29.11: past the ring one flat lime to the horizon):
                                // their pictures' mean colours - each read once (farLooks_, kept for the next maps)
                                // 3.0.27-beta.58 (TestHD 23.12: purple patches on the far hills round Ayothaya,
                                // Gonryun's edge): as the game keys them, their see-through part no colour of
                                // theirs - and a cell of it alone no ground of their map: the land's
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
                                        if (!farLooks_.count(key) && asked.insert(key).second)
                                            unread.push_back(&fg.textures[tex]);
                                    }
                                }
                                meansRead = unread.size();
                                std::vector<fartiles::Look> freshLooks(unread.size());
                                parallel::all(run, unread.size(), [&](size_t k) {
                                    const OwnGround::Picture pic = picture(*unread[k], true, false);
                                    if (!pic.levels.empty())
                                        freshLooks[k] = fartiles::lookOf(pic.levels[0], pic.width, pic.height);
                                });
                                for (size_t k = 0; k < unread.size(); ++k)
                                    farLooks_.emplace(lower(*unread[k]), freshLooks[k]);
                                for (size_t k = 0; k < farMaps.size(); ++k) {
                                    const gnd::Ground& fg = farMaps[k].g;
                                    const std::vector<uint8_t>& used = usedOf[k];
                                    farMeans[k].assign(fg.textures.size() * 3, -1.0f);
                                    std::vector<fartiles::Look> looks(fg.textures.size());
                                    for (size_t tex = 0; tex < used.size(); ++tex) {
                                        if (!used[tex]) continue;
                                        looks[tex] = farLooks_[lower(fg.textures[tex])];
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
                        }
                    }
                    // a picture at most kNearTexels a side (a neighbour's: its larger levels let go)
                    const auto smallPicture = [](OwnGround::Picture p) -> OwnGround::Picture {
                        while ((p.width > nearring::kNearTexels || p.height > nearring::kNearTexels) &&
                               p.levels.size() > 1) {
                            p.levels.erase(p.levels.begin());
                            p.width = std::max(p.width >> 1, 1), p.height = std::max(p.height >> 1, 1);
                        }
                        return p;
                    };
                    own->map = name;
                    own->width = full.width;
                    own->height = full.height;
                    own->zoom = full.zoom;
                    own->sunless = sun_shadows::sunlessOf(full);  // 3.0.20-beta.50: for the trial of real shadows
                    unsigned found = 0;
                    pictures(full.textures, own->textures);
                    for (const OwnGround::Picture& p : own->textures) found += p.levels.empty() ? 0 : 1;
                    // 3.0.18-beta.204 (R-7XY449, a tester's «зайшов і відразу побіліло»: the ground white - the game's
                    // corners' colour on a white picture, as a texture not there is drawn): one not read is read again
                    // (the game's archives may be busy while it loads the map); one still not there that a surface
                    // shows - the game's own ground on this map, not a white one
                    for (int again = 0; again < 3 && found < full.textures.size(); ++again) {
                        Sleep(250);
                        for (size_t i = 0; i < full.textures.size(); ++i)
                            if (own->textures[i].levels.empty()) {
                                own->textures[i] = picture(full.textures[i], true);
                                found += own->textures[i].levels.empty() ? 0 : 1;
                            }
                    }
                    bool whiteRisk = false;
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
                    // 3.0.27-beta.70 (F167): the land past the edges in two steps - by the shape of the ring, whole now
                    // but for its lights and its pictures, the next maps' ground and the land's plan on a thread of
                    // their own; those told it after them, while that is at it (outskirts::planOf)
                    const nearring::Merged shape = merged ? nearring::shapeOf(*merged) : nearring::Merged{};
                    outskirts::Runs farRuns;  // 3.0.27-beta.59 (F137): the next maps' waters down to where they end
                    outskirts::Options ring;
                    ring.relief = outskirtsRelief;  // 3.0.22-beta.16: the panorama's land past it instead
                    ring.water = w.waterKnown;
                    ring.waterLevel = w.waterLevel;
                    ring.pits = &own->pits;  // 3.0.27-beta.48
                    uint32_t seed = 2166136261u;  // the map's name hashed (FNV-1a): its own hills, every time
                    for (const char c : name) seed = (seed ^ uint8_t(c)) * 16777619u;
                    ring.seed = seed;
                    size_t plain = 0;  // 3.0.27-beta.45: the pictures the land may be covered in (mayCover)
                    for (size_t t = 0; t < full.textures.size() && t < own->textures.size(); ++t) {
                        const bool may = mayCover(own->textures[t]);
                        ring.plain.push_back(may ? 1 : 0);
                        plain += may ? 1 : 0;
                    }
                    // 3.0.24-beta.61: where a neighbour lies its real ground, not the land made up
                    if (merged) {
                        ring.covered = [&shape](int x, int y) { return shape.covers(x + shape.ox, y + shape.oy); };
                        // 3.0.24-beta.93 (morocc south: a neighbour a table with cliffs over the land past it):
                        // the ring's own ground there - the land by its edge eased to it; 3.0.24-beta.95: under
                        // its water that water's surface (no dry trench by a river's mouth)
                        ring.ringHeight = [&shape, &ringWaters](int x, int y) {
                            return nearring::ringHeightAt(shape, x + shape.ox, y + shape.oy, ringWaters.surface);
                        };
                        ring.ringBed = [&shape, &ringWaters](int x, int y) {
                            return nearring::ringBedAt(shape, x + shape.ox, y + shape.oy, ringWaters.surface);
                        };
                        // 3.0.27-beta.59 (F134): and its very height at a corner of its edge, no wall between
                        ring.ringEdge = [&shape, &ringWaters](int x, int y) {
                            return nearring::ringEdgeAt(shape, x + shape.ox, y + shape.oy, ringWaters.surface);
                        };
                        ring.lids = &own->bandCells;  // 3.0.27-beta.53 (F109)
                    }
                    // 3.0.27-beta.58 (F119): the waters over the ring's cells - the sea past them goes from the
                    // level of each sea to the next one's, a bank up out of a lower river; each neighbour keeps
                    // its own water (3.0.24-beta.73, prontera's sea frame over prt_fild07's meadows: a land's
                    // alone, a sea's at our level; a sea's at another lay under the frame)
                    outskirts::SeaStats seaStats;
                    if (merged)
                        ring.ringWater = [&shape, &ringWaters, &nearMaps](int x, int y, int k, bool& sea) {
                            int of = -2;
                            const float at =
                                ringwater::surfaceAt(shape, ringWaters.surface, x + shape.ox, y + shape.oy, k, of);
                            sea = of >= 0 && size_t(of) < nearMaps.size() && nearMaps[size_t(of)].sea;
                            return at;
                        };
                    ring.seaStats = &seaStats;
                    ring.runs = &farRuns;
                    // 3.0.24-beta.69 (Q3; the owner 29.11 01:20: «если дыра листа рядом с морской картой,
                    // рисовать там море, а не землю»; the full check: south of Alberta a flat green slab over the
                    // sea): a hole by a sea's map (ours or a neighbour) sea - the land sunk to the bed, our frame
                    // 3.0.24-beta.80 (idea 6): the next maps' real ground where they lie - the sea's frame left
                    // out over it where it is wholly theirs or under their water (3.0.27-beta.58), kept over
                    // their edges eased to it
                    if (!farPieces.empty())
                        ring.farGround = [&farGround](int x, int y, outskirts::FarPoint& p) {
                            p = farGround->at(x, y);
                            return p.share > 0.0f;
                        };
                    std::vector<nearring::Box> holeMaps;
                    if (merged) {
                        holeMaps.push_back(
                            {{shape.ox, shape.oy, shape.ox + full.width, shape.oy + full.height}, ourSea});
                        // 3.0.27-beta.58 (F120; Gonryun from ama_fild01): none of a neighbour hung in the sky -
                        // no land's map there but the land and the sea round it, on under it
                        for (size_t k = 0; k < shape.rects.size() && k < nearMaps.size(); ++k)
                            if (!shape.hung[k]) holeMaps.push_back({shape.rects[k], nearMaps[k].sea});
                        nearring::hideCorners(holeMaps, [&](int x, int y) {  // 3.0.27-beta.58 (F122)
                            return std::isfinite(nearring::ringBedAt(shape, x, y, ringWaters.surface));
                        });
                        size_t seas = 0;
                        for (const nearring::Box& b : holeMaps) seas += b.sea ? 1 : 0;
                        if (seas && w.waterKnown) {
                            ring.seaHoles = true;
                            ring.holeSea = [&shape, &holeMaps](int x, int y) {
                                return nearring::holeSea(holeMaps, x + shape.ox, y + shape.oy);
                            };
                            LOG_INFO("near ring: %s - the sheet's holes by %zu sea's map(s) of %zu are sea",
                                     name.c_str(), seas, holeMaps.size());
                        }
                    }
                    // 3.0.24-beta.80 (the owner 29.11: «посмотри на нарисованную карту мира», idea 2): past a
                    // coast the world map painting's open sea (worldmap::openSea) - the land sunk to the sea's bed,
                    // our sea's frame over it; a map with water of its own ([view3d] world_sea)
                    if (ourTile.known && w.waterKnown && worldSeaWanted && ourTile.w > 0.0f && ourTile.h > 0.0f) {
                        const int gw = full.width, gh = full.height;
                        size_t oceanSeen = 0;
                        for (int y = -outskirts::kRing; y <= gh + outskirts::kRing; y += 16)
                            for (int x = -outskirts::kRing; x <= gw + outskirts::kRing; x += 16)
                                oceanSeen += paintedSea(x, y) > 0.0f ? 1 : 0;
                        if (oceanSeen) {
                            const std::function<float(int, int)> holes = ring.holeSea;
                            // 3.0.27-beta.48 (nif_fild02's south pit a hollow 24 deep under a sheet of sea: the
                            // sheet's Niflheim lies in that sea): past the lands' maps (nearring::pastMaps)
                            std::vector<nearring::Box> lands = holeMaps;
                            const int ox = merged ? shape.ox : 0, oy = merged ? shape.oy : 0;
                            if (!merged) lands.push_back({{0, 0, gw, gh}, ourSea});
                            ring.seaHoles = true;
                            ring.holeSea = [holes, &paintedSea, lands, ox, oy](int x, int y) {
                                float past = paintedSea(x, y);
                                if (past > 0.0f) past *= nearring::pastMaps(lands, x + ox, y + oy);
                                return past < 1.0f && holes ? nearring::seaOfBoth(past, holes(x, y)) : past;
                            };
                            LOG_INFO("near ring: %s - the world map's open sea round it (%zu of its samples)",
                                     name.c_str(), oceanSeen);
                        }
                    }
                    const int ow = full.width, oh = full.height;
                    // 3.0.27-beta.19 (the owner 17.12 «посмотри склейку по мсп»: from gef_fild07 a green
                    // plateau over the ring on the horizon, its face sheer): by the ring's land at its
                    // height, eased into their own ([view3d] ease_seams)
                    const auto ringHeight = [&shape](int x, int y) {
                        const int X = x + shape.ox, Y = y + shape.oy;  // a corner of the merged grid
                        float sum = 0.0f;
                        int k = 0;
                        for (int dy = -1; dy <= 0; ++dy)
                            for (int dx = -1; dx <= 0; ++dx) {
                                const int cx = X + dx, cy = Y + dy;
                                if (cx < 0 || cy < 0 || cx >= shape.g.width || cy >= shape.g.height) continue;
                                const gnd::Cell& c = shape.g.cells[size_t(cy) * size_t(shape.g.width) +
                                                                size_t(cx)];
                                if (c.top < 0 || shape.hangs(cx, cy)) continue;  // .58: over the land
                                sum += c.h[(dx == -1 ? 1 : 0) | (dy == -1 ? 2 : 0)], ++k;
                            }
                        return k ? sum / float(k) : std::nanf("");
                    };
                    goOn();
                    std::shared_ptr<outskirts::Plan> landPlan;  // one for its heights and its mesh
                    Branch landBranch{run != nullptr};          // (made after all it reads)
                    landBranch.begin([&] {
                        if (!farPieces.empty())
                            farGround = std::make_unique<nearring::FarGround>(nearring::farGroundOf(
                                full, farPieces, outskirts::kRing + 2 * outskirts::kChunkCells,
                                [&shape, ow, oh](int x, int y) {
                                    const bool ourOwn = x >= 0 && y >= 0 && x < ow && y < oh;
                                    return ourOwn || shape.covers(x + shape.ox, y + shape.oy);
                                },
                                easeSeams ? std::function<float(int, int)>(ringHeight) : nullptr,
                                // 3.0.27-beta.59 (F137): their waters into the ring's by its edge, no others
                                [&shape, &ringWaters](int x, int y) {
                                    return nearring::ringWaterAt(shape, x + shape.ox, y + shape.oy, ringWaters.surface);
                                },
                                run));
                        landPlan = outskirts::planOf(full, ring);
                    });
                    // 3.0.27-beta.70 (F167): the lights on another while the pictures are read and the models placed
                    Branch lightBranch{run != nullptr};
                    lightBranch.begin([&] {
                        if (merged) {  // 3.0.27-beta.46 (F49): the neighbours' painted light to ours along the seams
                            // 3.0.27-beta.62 (F150; um_fild03 looking north east: past the neighbours a square in
                            // another light): the land past them in the light and the colour of the ground beside it,
                            // each place of it by that nearest to it - told before the light is eased, their edges to
                            // it
                            const ULONGLONG landFrom = GetTickCount64();
                            goOn();
                            landLight =
                                landlight::fieldOf(*merged, ringWaters.surface, own->fillerCells,
                                                   w.waterKnown ? w.waterLevel : std::nanf(""), outskirts::kRing);
                            landMs = GetTickCount64() - landFrom;
                            ringlight::Land beside;
                            beside.field = &landLight, beside.surface = &ringWaters.surface;
                            if (w.waterKnown) beside.level = w.waterLevel;
                            ringlight::Eased e =
                                ringlight::ease(*merged, int(own->sunless.lit), ringlight::kReach, beside);
                            if (e.cells)
                                LOG_INFO("near ring: %s - the neighbours' painted light eased along the seams: %zu "
                                         "cells, %zu of them healed or filled, %zu lightmaps (%zu another without our "
                                         "shadows), the dark rim off %zu of ours",
                                         name.c_str(), e.cells, e.lent, e.lightmaps, e.at.size(), e.ours);
                            sun_shadows::giveOwn(own->sunless, e.at, std::move(e.sunless));
                        }
                        goOn();
                        own->atlas = terrain::lightmapAtlas(merged ? merged->g : full);  // ours first: the same places
                    });
                    own->shade = sun_shadows::shadeOf(full);
                    // 3.0.4-beta.26: the smooth hills' light; 3.0.27-beta.62 (F151): the makers' border, the land
                    // past the edges over it, none of it
                    own->cornerNormals =
                        own_ground::cornerNormals(full, outdoors(name) ? &own->fillerCells : nullptr);
                    // 3.0.4-beta.12: the strips between the cells, none round a patch laid by hand
                    const std::vector<uint8_t>* laid = ground.laid.size() == full.cells.size() ? &ground.laid : nullptr;
                    if (merged)  // 3.0.24-beta.61: the neighbours' textures after ours, small
                        pictures({merged->g.textures.begin() + std::ptrdiff_t(full.textures.size()),
                                  merged->g.textures.end()},
                                 own->textures, smallPicture);
                    // 3.0.27-beta.46 (TestHD 22.12, Hugel's north, cmd_fild08: the land past the edges one flat colour
                    // from its first day): the land's own names for the ground's pictures - the same ones, drawn again
                    // and again (outskirts::Options::landTextures, OwnGround::Picture::of); the next maps' after them
                    // 3.0.27-beta.62 (F152): the neighbours' as well - the land past them in those
                    const int landTextures = int(own->textures.size());
                    for (size_t t = 0; t < size_t(landTextures); ++t) {
                        OwnGround::Picture named;
                        named.of = int(t);
                        own->textures.push_back(std::move(named));
                    }
                    // 3.0.24-beta.92: a plain white picture - the land over the next maps in their own colours
                    // (outskirts::Options::farTexture)
                    int farWhite = -1;
                    if (!farPieces.empty()) {
                        OwnGround::Picture white;
                        white.width = white.height = 4;
                        for (const size_t texels : {16u, 4u, 1u}) white.levels.emplace_back(texels, 0xFFFFFFFFu);
                        farWhite = int(own->textures.size());
                        own->textures.push_back(std::move(white));
                    }
                    for (size_t i = 0; i < w.models.size(); ++i) {
                        if (!ownLeftOut[i]) continue;
                        perInstance[i] = nullptr;
                        const rsw::Model& mo = w.models[i];
                        own->leftOutOwn.insert(own->leftOutOwn.end(), mo.pos, mo.pos + 3);
                        own->leftOutOwn.insert(own->leftOutOwn.end(), mo.rot, mo.rot + 3);
                        own->leftOutOwn.insert(own->leftOutOwn.end(), mo.scale, mo.scale + 3);
                    }
                    std::vector<std::string> modelTextureNames;
                    std::vector<uint8_t> modelSides;  // 3.0.27-beta.58: from where each face is seen (ground_steps)
                    own->models = own_models::place(w.models, perInstance, full.width, full.height, full.zoom,
                                                    modelTextureNames, &modelSides, run);
                    pictures(modelTextureNames, own->modelTextures);
                    own->modelFiles = unsigned(modelNames.size());
                    for (bool ok : filesOk) own->modelFilesRead += ok ? 1 : 0;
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
                    // 3.0.6-beta.3 (R-RSK2JR «дирка на сходах в комодо»): the ground after its models - where one
                    // rests on it, its smooth patch no higher than the game's plain cells
                    const std::vector<uint8_t> resting = terrain::restingOn(full, own->models);
                    // 3.0.24-beta.61: the neighbours' models after ours - each file read once, kept by the far
                    // horizon's rule (all of a town's, a field's big ones and every 8th other), their textures small
                    size_t nearModels = 0;
                    own->nearModelsFrom = own->models.chunks.size();  // 3.0.24-beta.62: theirs after ours
                    if (merged) {
                        std::map<std::string, int> textureAt;
                        for (size_t t = 0; t < modelTextureNames.size(); ++t)
                            textureAt.emplace(lower(modelTextureNames[t]), int(t));
                        // 3.0.24-beta.71 (R-R5PM44 «тут стык двойная стена ... и таких мест много»): a field keeps by
                        // its edge a copy of the town's wall it borders (the game's backdrop seen from the field) -
                        // with the town drawn too there stood two walls; a neighbour's model of a file of ours within
                        // kSeamCopy of our place left out (the far horizon's R-GD27VW leaves them all out there)
                        std::set<std::string> ourFiles;
                        for (size_t i = 0; i < w.models.size(); ++i)
                            if (!ownLeftOut[i]) ourFiles.insert(lower(w.models[i].file));  // .159: the shown ones
                        // 3.0.24-beta.85 (R-B5URTU «мост поломаный»): our places of each file - a neighbour's copy
                        // going on from one of them end to end kept (nearring::seamGoesOn)
                        std::map<std::string, std::vector<std::pair<float, float>>> ourAt;
                        std::map<std::string, std::vector<float>> ourY;  // 3.0.24-beta.103: each place's height
                        for (size_t i = 0; i < w.models.size(); ++i) {
                            const rsw::Model& mo = w.models[i];
                            if (ownLeftOut[i]) continue;  // 3.0.24-beta.159
                            ourAt[lower(mo.file)].push_back({mo.pos[0], mo.pos[2]});
                            ourY[lower(mo.file)].push_back(mo.pos[1]);
                        }
                        const auto ourPlaces = ourAt;  // 3.0.27-beta.43: ours alone (the spans going on join ourAt)
                        size_t seamGoingOn = 0;
                        size_t spansOverOurs = 0;  // 3.0.27-beta.41: of them wholly over our map, by its rule
                        size_t theirOwn = 0;  // 3.0.27-beta.43: of a file of ours, yet no copy (nearring::copyOfOurs)
                        constexpr float kSeamCopy = 200.0f;
                        const float ourHalfX = float(full.width) * full.zoom * 0.5f;
                        const float ourHalfZ = float(full.height) * full.zoom * 0.5f;
                        size_t seamCopies = 0, backdropLeft = 0;
                        size_t overOurs = 0;  // 3.0.27-beta.8: over ours or another's cells (seams_by_portals)
                        size_t byOwnPieces = 0;  // 3.0.27-beta.20: of them a town's by the field's own pieces kept
                        size_t stitchedModels = 0;  // 3.0.27-beta.8: moved with the stitched ground
                        size_t leaning = 0;         // .56: of them
                        size_t grownOut = 0, grownBack = 0;  // .68: with the tree they grow on
                        size_t spansDown = 0, pastPosts = 0;  // .68: cut by the seam
                        const bool fieldOfOurs = fieldMap(name);
                        // 3.0.27-beta.19: our models left out for a town by us (its painted copy, the props on its
                        // floor) by their files - its own over ours kept where they stood (nearring::twinAt)
                        std::map<std::string, std::vector<std::pair<float, float>>> ourHidden;
                        for (size_t i = 0; i < w.models.size() && i < ownLeftOut.size(); ++i)
                            if (ownLeftOut[i])
                                ourHidden[nearring::fileKey(w.models[i].file)].push_back(
                                    {w.models[i].pos[0], w.models[i].pos[2]});
                        struct Kept {
                            const NearMap* nm;
                            std::vector<rsw::Model> keep;
                            std::vector<const rsm::Model*> files;
                            std::vector<std::string> names;
                            terrain::Mesh placed;
                        };
                        std::vector<Kept> theirsKept;
                        for (const NearMap& nm : nearMaps) {
                            if (!nm.world) continue;
                            readNearFiles(nm.w.models);
                            std::vector<rsw::Model> keep;
                            std::vector<const rsm::Model*> keepFiles;
                            const bool town = realhz::landmark(nm.map);
                            float mx = 0, mz = 0;
                            nearring::offsetOf(full, {&nm.g, nm.dx, nm.dz, nm.lift}, mx, mz);
                            // 3.0.24-beta.72: a town's structures by the seam of files of ours its copies (seamCopy -
                            // a field's trees stay); 3.0.24-beta.85: but those going on from ours end to end kept, one
                            // after another (a bridge's spans: the second goes on from the first)
                            // 3.0.24-beta.159 ([view3d] real_towns): a town beside a field of ours - our copy of it
                            // left out above, the town's own stay but where ours by it are still shown (a bridge)
                            std::set<std::string> nearOurs;
                            const bool theirField = fieldMap(nm.map);
                            const bool townByOurField = realTowns && fieldOfOurs && town;
                            if (townByOurField) {
                                const float thx = float(nm.g.width) * nm.g.zoom * 0.5f;
                                const float thz = float(nm.g.height) * nm.g.zoom * 0.5f;
                                for (size_t i = 0; i < w.models.size(); ++i) {
                                    const rsw::Model& mo = w.models[i];
                                    if (!ownLeftOut[i] && nearring::fromBox(mo.pos[0], mo.pos[2], mx - thx, mz - thz,
                                                                            mx + thx, mz + thz) <=
                                                              nearring::kBackdropReach)
                                        nearOurs.insert(lower(mo.file));
                                }
                            }
                            const std::set<std::string>& copiedFiles = townByOurField ? nearOurs : ourFiles;
                            std::vector<size_t> copies;
                            for (size_t k = 0; k < nm.w.models.size(); ++k) {
                                const rsw::Model& mo = nm.w.models[k];
                                const bool bySeam = std::fabs(mx + mo.pos[0]) < ourHalfX + kSeamCopy &&
                                                    std::fabs(mz + mo.pos[2]) < ourHalfZ + kSeamCopy;
                                if (bySeam && copiedFiles.count(lower(mo.file)) &&
                                    nearring::seamCopy(name, nm.map, mo.file))
                                    copies.push_back(k);
                            }
                            std::vector<char> leftOut(nm.w.models.size(), 0);
                            for (const size_t k : copies) leftOut[k] = 1;
                            // 3.0.24-beta.103 (the owner's frame: payon's south bridge in two halves, the neighbour's
                            // lower): a copy kept at the height of ours it goes on from (its lift and ease undone)
                            std::map<size_t, float> keptY;
                            std::vector<size_t> handed;  // 3.0.27-beta.41: wholly over ours - by the rule below
                            std::vector<char> handedOver(nm.w.models.size(), 0);
                            for (bool more = !copies.empty(); more;) {
                                more = false;
                                for (const size_t k : copies) {
                                    if (!leftOut[k] || handedOver[k]) continue;
                                    const rsw::Model& mo = nm.w.models[k];
                                    const rsm::Model* f = nearFileOf(mo);
                                    if (!f) continue;
                                    const float ex = (f->hi[0] - f->lo[0]) * std::fabs(mo.scale[0]);
                                    const float ez = (f->hi[2] - f->lo[2]) * std::fabs(mo.scale[2]);
                                    const float r = mo.rot[1] * 3.14159265f / 180.0f, c = std::cos(r), s = std::sin(r);
                                    // its long way turned as rsw::placeInMap turns (x' = c x + s z, z' = -s x + c z)
                                    const float ax = ex >= ez ? c : s, az = ex >= ez ? -s : c;
                                    std::vector<std::pair<float, float>>& places = ourAt[lower(mo.file)];
                                    if (!nearring::seamGoesOn(mx + mo.pos[0], mz + mo.pos[2], ax, az,
                                                              std::max(ex, ez), std::min(ex, ez), places))
                                        continue;
                                    std::vector<float>& heights = ourY[lower(mo.file)];
                                    const float y = nearring::seamCopyHeight(mx + mo.pos[0], mz + mo.pos[2], places,
                                                                             heights, mo.pos[1] + nm.lift);
                                    places.push_back({mx + mo.pos[0], mz + mo.pos[2]});
                                    heights.push_back(y);
                                    more = true;
                                    // 3.0.27-beta.41 (R-XAEE5X «какаято лажа с мостом»: from pay_fild01 Payon's real
                                    // bridge, laid by the landing rule 32 cells south of the field's own, kept as its
                                    // next two spans at its height - the deck flush with the grass past the gate): one
                                    // wholly over our own ground no span of ours - the next still goes on from it -
                                    // but by the rule for the neighbour's models over our map below
                                    if (seamsByPortals && merged &&
                                        nearring::spanInsideOurs(mx + mo.pos[0], mz + mo.pos[2], std::max(ex, ez),
                                                                 ourHalfX, ourHalfZ) &&
                                        nearring::ownerAt(shape, full, mx + mo.pos[0], mz + mo.pos[2]) == -1) {
                                        handedOver[k] = 1;
                                        handed.push_back(k);
                                        ++spansOverOurs;
                                        continue;
                                    }
                                    keptY[k] = y - nm.lift;  // its own map's place (the ring lifts it by nm.lift)
                                    leftOut[k] = 0;
                                    ++seamGoingOn;
                                }
                            }
                            // 3.0.24-beta.159 (R-SC9HX6; [view3d] real_towns): from the town, the field beside it -
                            // its painted copy of us past kSeamCopy too (gef_fild07's row 230 off Geffen's edge), by
                            // nearring::backdropOf in the field's own world
                            const bool fieldByOurTown = realTowns && realhz::landmark(name) && theirField;
                            std::vector<std::pair<float, float>> painted;  // 3.0.27-beta.43: that copy's places
                            if (fieldByOurTown) {
                                std::map<std::string, std::vector<std::pair<float, float>>> usAt;
                                for (const rsw::Model& mo : w.models)
                                    usAt[nearring::fileKey(mo.file)].push_back({mo.pos[0] - mx, mo.pos[2] - mz});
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
                                     nearring::backdropOf(nm.map, name, fieldModels, fhx, fhz, usAt, -ourHalfX - mx,
                                                          -ourHalfZ - mz, ourHalfX - mx, ourHalfZ - mz)) {
                                    painted.push_back({mx + nm.w.models[k].pos[0], mz + nm.w.models[k].pos[2]});
                                    if (!leftOut[k] && !keptY.count(k)) leftOut[k] = 1, ++backdropLeft;
                                }
                            }
                            // 3.0.27-beta.43 (TestHD 22.12: from Payon pay_fild01's own gate gone from the bridge's
                            // south end, pay_gld's houses and fences by the seam too - Payon has some of their files
                            // 400-1650 off): with the painted copies known by themselves (real_towns), and between two
                            // towns, one of a file of ours alone is the neighbour's own but where ours stands
                            if (fieldByOurTown || townByOurField || (!fieldOfOurs && !theirField))
                                for (const size_t k : copies) {
                                    if (!leftOut[k] || handedOver[k]) continue;
                                    const rsw::Model& mo = nm.w.models[k];
                                    const auto at = ourPlaces.find(lower(mo.file));
                                    if (at != ourPlaces.end() && nearring::copyOfOurs(mx + mo.pos[0], mz + mo.pos[2],
                                                                                      at->second, painted))
                                        continue;
                                    leftOut[k] = 0;
                                    ++theirOwn;
                                }
                            for (const size_t k : nm.floorProps)  // 3.0.24-beta.160: on its copy's floor levelled
                                if (k < leftOut.size() && !leftOut[k] && !keptY.count(k)) leftOut[k] = 1;
                            for (const size_t k : nm.onLaid)  // 3.0.27-beta.59: on its land laid on the sea's bed
                                if (k < leftOut.size() && !leftOut[k] && !keptY.count(k)) leftOut[k] = 1;
                            // 3.0.27-beta.8 ([view3d] seams_by_portals): its painted border past its portal lies
                            // under ours now - its models there (and over another's cells) left out as its ground
                            // there is; a town by our field with real_towns keeps its own over ours (our painted copy
                            // of it hidden: the town itself stands there). 3.0.27-beta.19 (the census: of 2248 such
                            // 1108 more than 10 off our ground, 377 in the air - Payon's over pay_fild08, glast_01's
                            // pillars 120-170 over gef_fild06's edge): those where our copy of them stood
                            // (nearring::twinAt: its walls' places 30-70 off our ground) or on our ground alone
                            // 3.0.27-beta.59 (offline, the 180 rings: Prontera without its gate from prt_fild08, once
                            // laid as high as its road asks): a town by its portal, not onto our copy of it, keeps
                            // those over our cells by the ground there (core/ring_stands), and they go with ours
                            const bool madeKnown = merged && !nm.madeY.empty() && nm.madeY.size() == nm.w.models.size();
                            ringstands::Place place;
                            if (madeKnown) {
                                place.makers = &nm.makers, place.width = nm.g.width, place.height = nm.g.height;
                                place.zoom = nm.g.zoom, place.lift = nm.lift, place.index = int(&nm - nearMaps.data());
                                nearring::firstCellOf(full, {&nm.g, nm.dx, nm.dz, nm.lift}, place.x0, place.y0);
                                place.x0 += shape.ox, place.y0 += shape.oy;
                                if (nm.w.waterKnown && nm.w.waterType != 4) place.water = nm.w.waterLevel;
                                place.surface = &ringWaters.surface;
                                place.overOurs = seamsByPortals && townByOurField && !nm.onCopy;
                            }
                            std::vector<rsw::Model> made;  // theirs as their file has them, before any ease
                            if (madeKnown) made = nm.w.models;
                            for (size_t k = 0; k < made.size(); ++k) made[k].pos[1] = nm.madeY[k];
                            std::vector<char> byPlace(leftOut.size(), 0);  // .68: left out by its place alone
                            if (seamsByPortals && merged) {
                                for (const size_t k : handed) leftOut[k] = 0;  // 3.0.27-beta.41: by this rule too
                                const int piece = int(&nm - nearMaps.data());
                                std::vector<uint8_t> stays;
                                if (place.overOurs) {
                                    std::vector<const rsm::Model*> madeFiles(made.size(), nullptr);
                                    for (size_t k = 0; k < made.size(); ++k) {
                                        const float x = mx + made[k].pos[0], z = mz + made[k].pos[2];
                                        const bool asked = !leftOut[k] && !keptY.count(k);
                                        if (asked && nearring::ownerAt(shape, full, x, z) == -1)
                                            madeFiles[k] = nearFileOf(made[k]);
                                    }
                                    stays = ringstands::overOurs(shape, place, made, madeFiles);
                                }
                                for (size_t k = 0; k < nm.w.models.size(); ++k) {
                                    if (leftOut[k] || keptY.count(k)) continue;
                                    const rsw::Model& mo = nm.w.models[k];
                                    const float x = mx + mo.pos[0], z = mz + mo.pos[2];
                                    const int o = nearring::ownerAt(shape, full, x, z);
                                    if (o == piece || o == -2) continue;
                                    // 3.0.27-beta.20: a town's by our own piece kept over its copy (Geffen's trees
                                    // past its west wall in gef_fild07's gate towers) left out
                                    const bool byOwn = o == -1 && townByOurField &&
                                                       nearring::nearAny(ownPieces, x, z, nearring::kOwnPiece);
                                    if (o == -1 && townByOurField && !byOwn &&
                                        (nearring::twinAt(ourHidden, nearring::fileKey(mo.file), x, z) ||
                                         (place.overOurs
                                              ? stays[k] != 0
                                              : nearring::sitsOnOurs(shape, full, x, mo.pos[1] + nm.lift, z))))
                                        continue;
                                    leftOut[k] = 1;
                                    ++overOurs;
                                    byOwnPieces += byOwn;
                                    byPlace[k] = !byOwn;
                                }
                            }
                            // 3.0.27-beta.68 (moc_fild02 301,265, where players stand: vines hanging in the sky):
                            // leaves and vines go with the tree they grow on (core/ring_stands) - out with a trunk
                            // left out, back over our cells with one that stays
                            std::vector<int32_t> grown(leftOut.size(), -1);  // those back: what they grow on
                            if (madeKnown && std::count(leftOut.begin(), leftOut.end(), char(1))) {
                                std::vector<const rsm::Model*> madeFiles;
                                for (const rsw::Model& mo : made) madeFiles.push_back(nearFileOf(mo));
                                const ringstands::Grown got = ringstands::grownOn(
                                    place, made, madeFiles, std::vector<uint8_t>(leftOut.begin(), leftOut.end()));
                                for (size_t k = 0; k < made.size(); ++k) {
                                    const char out = got.out[k] ? 1 : 0;
                                    if (out == leftOut[k] || keptY.count(k) || (leftOut[k] && !byPlace[k])) continue;
                                    leftOut[k] = out;
                                    grownOut += size_t(out);
                                    if (!out) grown[k] = got.on[k];
                                }
                            }
                            std::vector<realhz::Stood> stood;
                            std::vector<size_t> which;
                            std::vector<const rsm::Model*> with;
                            for (size_t k = 0; k < nm.w.models.size(); ++k) {
                                const rsw::Model& mo = nm.w.models[k];
                                if (leftOut[k]) {
                                    ++seamCopies;
                                    continue;
                                }
                                const rsm::Model* f = nearFileOf(mo);
                                if (!f) continue;
                                const float height = (f->hi[1] - f->lo[1]) * std::fabs(mo.scale[1]);
                                const float width = std::max(f->hi[0] - f->lo[0], f->hi[2] - f->lo[2]) *
                                                    std::fabs(mo.scale[0]);
                                const float over = realhz::groundAt(nm.g, mo.pos[0], mo.pos[2]) - mo.pos[1];  // .50
                                stood.push_back({mo.pos[0], mo.pos[1], mo.pos[2], height, width, over});
                                which.push_back(k), with.push_back(f);
                            }
                            std::vector<uint8_t> keeps = realhz::keptModels(stood, realhz::keepsAll(nm.map));  // .51
                            // 3.0.27-beta.55 (Geffen's town wall sunk to its battlements from the fields round it):
                            // with the ground they stand on, by the ring as it lies now (core/ring_stands); .56: walls,
                            // fences, walks and slabs leaning as it does
                            std::vector<ringstands::Change> theirChange;
                            std::vector<int32_t> on(keeps.size(), -1);  // .68: `grown` by their places in `which`
                            if (madeKnown) {
                                std::vector<rsw::Model> shown;
                                std::vector<const rsm::Model*> shownFiles;
                                std::vector<float> given(keeps.size(), std::nanf(""));  // spans going on from ours
                                for (size_t n = 0; n < keeps.size(); ++n) {
                                    shown.push_back(made[which[n]]);
                                    shownFiles.push_back(keeps[n] ? with[n] : nullptr);
                                    const auto ky = keptY.find(which[n]);
                                    if (ky != keptY.end()) given[n] = ky->second - shown.back().pos[1];
                                    if (grown[which[n]] < 0) continue;
                                    const size_t by = size_t(grown[which[n]]);
                                    const auto it = std::lower_bound(which.begin(), which.end(), by);
                                    const bool there = it != which.end() && *it == by;
                                    on[n] = there ? int32_t(it - which.begin()) : int32_t(n);
                                }
                                theirChange = ringstands::changesOf(shape, place, shown, shownFiles, given, on);
                                // 3.0.27-beta.68 (mjolnir_04 384,174 E: a footbridge ending in the sky before the
                                // player): its bridges cut by the seam come down to our ground or to our bridge,
                                // rails go on no further than to their first post (core/ring_spans)
                                std::vector<rsw::Model> all = shown;
                                std::vector<const rsm::Model*> allFiles = shownFiles;
                                for (size_t k = 0; k < made.size(); ++k)
                                    if (leftOut[k] && byPlace[k])
                                        all.push_back(made[k]), allFiles.push_back(nearFileOf(made[k]));
                                std::vector<uint8_t> cut(all.size(), 1);
                                std::fill_n(cut.begin(), shown.size(), uint8_t(0));
                                std::vector<ringstands::Change> now = theirChange;
                                now.resize(all.size());
                                const ringspans::Ends ends =
                                    ringspans::endsOf(shape, place, all, allFiles, cut, now,
                                                      {&w.models, &perInstance, -mx, -nm.lift, -mz});
                                size_t past = 0;
                                for (size_t n = 0; n < shown.size(); ++n)
                                    if (keeps[n] && ends.out[n]) shownFiles[n] = nullptr, keeps[n] = 0, ++past;
                                if (past || !ends.lands.empty())
                                    theirChange = ringstands::changesOf(shape, place, shown, shownFiles, given, on,
                                                                        ends.lands);
                                spansDown += ends.lands.size() / 2, pastPosts += past;
                            }
                            for (size_t n = 0; n < keeps.size(); ++n) {
                                if (!keeps[n]) continue;
                                const size_t k = which[n];
                                const rsw::Model& mo = nm.w.models[k];
                                if (on[n] >= 0 && !std::isfinite(theirChange[n].down))
                                    continue;  // .68: it would stand in our ground, or what it grows on is not there
                                grownBack += on[n] >= 0;
                                keep.push_back(mo);
                                if (const auto ky = keptY.find(k); ky != keptY.end()) keep.back().pos[1] = ky->second;
                                else if (n < theirChange.size() && std::isfinite(theirChange[n].down)) {
                                    const ringstands::Change& way = theirChange[n];
                                    const bool leans = std::hypot(way.lean[0], way.lean[1]) > 0.01f;
                                    if (std::fabs(way.down) > 0.05f || leans) ++stitchedModels;
                                    leaning += leans;
                                    keep.back().pos[1] = nm.madeY[k] + way.down;
                                    std::copy(way.lean, way.lean + 2, keep.back().lean);
                                } else if (!stitchMoved.empty() && merged) {  // 3.0.27-beta.8: the stitched ground's
                                    const long at = nearring::cellOf(shape, full, mx + mo.pos[0], mz + mo.pos[2]);
                                    if (at >= 0 && size_t(at) < stitchMoved.size()) {
                                        keep.back().pos[1] += stitchMoved[size_t(at)];
                                        if (stitchMoved[size_t(at)] != 0.0f) ++stitchedModels;
                                    }
                                }
                                keepFiles.push_back(with[n]);
                            }
                            nearModels += keep.size();
                            theirsKept.push_back({&nm, std::move(keep), std::move(keepFiles), {}, {}});
                        }
                        // in their order after ours. 3.0.29-beta.46: each map's by all the helpers, one map after
                        // another (the one with the most of them held up the rest: 377 ms by Einbroch)
                        size_t vertices = own->models.vertices.size(), indices = own->models.indices.size();
                        for (Kept& of : theirsKept) {
                            const gnd::Ground& g = of.nm->g;
                            of.placed = own_models::place(of.keep, of.files, g.width, g.height, g.zoom, of.names,
                                                          nullptr, run);
                            vertices += of.placed.vertices.size(), indices += of.placed.indices.size();
                        }
                        own->models.vertices.reserve(vertices), own->models.indices.reserve(indices);
                        std::vector<std::string> fresh;  // their pictures not among those there
                        for (Kept& of : theirsKept) {
                            std::vector<int> remap;
                            for (const std::string& t : of.names) {
                                const auto at =
                                    textureAt.emplace(lower(t), int(own->modelTextures.size() + fresh.size()));
                                if (at.second) fresh.push_back(t);
                                remap.push_back(at.first->second);
                            }
                            float ox = 0, oz = 0;
                            nearring::offsetOf(full, {&of.nm->g, of.nm->dx, of.nm->dz, of.nm->lift}, ox, oz);
                            nearring::appendMesh(own->models, of.placed, remap, ox, of.nm->lift, oz, run);
                            of.placed = {};
                        }
                        pictures(fresh, own->modelTextures, smallPicture);
                        if (seamCopies || seamGoingOn || spansOverOurs || theirOwn)
                            LOG_INFO("near ring: %s - %zu of the neighbours' models left out by the seam (copies of "
                                     "ours: a field's backdrop of the town's wall; %zu of them its painted copy of "
                                     "us past it, [view3d] real_towns; %zu over our map or another's, [view3d] "
                                     "seams_by_portals - %zu of them a town's by our own pieces over its copy), %zu "
                                     "kept going on from ours (a bridge's spans; %zu more wholly over our map, by its "
                                     "rule for that), %zu of a file of ours their own (ours of it not there)",
                                     name.c_str(), seamCopies, backdropLeft, overOurs, byOwnPieces, seamGoingOn,
                                     spansOverOurs, theirOwn);
                        if (grownOut || grownBack)
                            LOG_INFO("near ring: %s - %zu of the neighbours' leaves and vines left out with the trees "
                                     "they grow on, %zu back with theirs",
                                     name.c_str(), grownOut, grownBack);
                        if (spansDown || pastPosts)
                            LOG_INFO("near ring: %s - %zu ends of the neighbours' bridges cut by the seam come down to "
                                     "our ground or bridge, %zu pieces of rails past their first post left out",
                                     name.c_str(), spansDown, pastPosts);
                        if (stitchedModels)
                            LOG_INFO("near ring: %s - %zu of the neighbours' models moved with their ground eased by "
                                     "our seam ([view3d] seams_by_portals, ease_seams), %zu of them leaning with it",
                                     name.c_str(), stitchedModels, leaning);
                    }
                    // 3.0.29-beta.46: every model is placed - their middles meanwhile (below, where there is no helper)
                    middlesOf = own->models.vertices.size();
                    Branch middlesBranch{run != nullptr};
                    if (run) middlesBranch.begin([&] { middles = own_models::Middles(own->models); });
                    lightBranch.join();
                    goOn();
                    // 3.0.7-beta.3 (R-YXZM7Y «посмотри насчет освещения стен»): the walls lit as the game lights them
                    // by the map's light (FUN_004e4190), not as the ground beside them - a wall turned from the sun
                    // was up to twice as bright as the game's
                    const terrain::Sun sun = w.lightKnown ? terrain::sunOf(w.lightLongitude, w.lightLatitude,
                                                                           w.lightDiffuse, w.lightAmbient)
                                                          : terrain::Sun{};
                    // 3.0.27-beta.47 (TestHD 22.12: the bands of light by the seams, the dark pit of the land by
                    // cmd_fild08's river): the ground's corners in the same light, by the file - ours till the game
                    // draws them, the neighbours' ground and the land past the edges begin in them
                    const float ourLevel = w.waterKnown ? w.waterLevel : std::nanf("");
                    groundcolours::Corners corners =
                        groundcolours::cornersOf(full, sun, own->fillerCells, ourLevel);
                    groundcolours::gameCells(corners, full, sun, gameCells);  // 3.0.27-beta.66
                    // 3.0.29-beta.46: the ring's own colours meanwhile
                    std::vector<uint32_t> ringTints;
                    Branch tintsBranch{run != nullptr};
                    if (merged)
                        tintsBranch.begin([&] {
                            ringTints = ringcolour::tintsOf(*merged, &own->fillerCells, &corners,
                                                            landLight.any() ? &landLight : nullptr);
                        });
                    // 3.0.27-beta.54 (prt_fild08's south cliff on TestHD 22.12: a light slit along it): straight by
                    // what others draw there - the land past the edges over the filler, the ring's lids
                    std::vector<uint8_t> others = own->fillerCells;
                    others.resize(full.cells.size(), 0);
                    for (size_t i = 0; i < own->bandCells.size() && i < others.size(); ++i)
                        others[i] |= own->bandCells[i];
                    goOn();
                    // (3.0.24-beta.62: for the near ring alone the plain one - ours drawn past the sight only)
                    own->mesh = terrain::build(full, own->nearOnly ? 1 : sizeof(void*) == 8 ? 3 : 2, own->atlas, laid,
                                               &resting, &sun, {}, &others, run);
                    goOn();
                    // (3.0.24-beta.62: for the near ring alone that one is all - no second plain one)
                    if (!own->nearOnly)
                        own->distant = terrain::build(full, 1, own->atlas, nullptr, nullptr, &sun, {}, nullptr, run);
                    // 3.0.29-beta.46: what the sun's shadows are cast from meanwhile (sunCastersOf)
                    const bool sunHere =
                        !own->wallsOnly && !own->nearOnly && sunShadowsWanted && outdoors(name);
                    sun_shadows::Casters casters;
                    Branch castersBranch{run != nullptr};
                    if (run && sunHere) castersBranch.begin([&] { casters = sunCastersOf(*own); });
                    {  // 3.0.20-beta.30 (the owner's «6,7,8,9», 6): the land past its edges - the 3D view's horizon
                        ring.farTexture = farWhite;  // 3.0.24-beta.92: the next maps in their own colours
                        ring.landTextures = landTextures;  // 3.0.27-beta.46
                        // 3.0.27-beta.62 (F152; ve_fild03's grey rock round the brown fields past it, in straight
                        // lines): past a neighbour the land in that one's pictures
                        landpictures::Field beside;
                        if (merged) {
                            const ULONGLONG landFrom = GetTickCount64();
                            std::vector<uint8_t> may = ring.plain;
                            size_t theirs = 0;
                            for (size_t t = may.size(); t < size_t(landTextures); ++t) {
                                may.push_back(mayCover(own->textures[t]) ? 1 : 0);
                                theirs += may.back();
                            }
                            beside = landpictures::fieldOf(*merged, ringWaters.surface, may, ourLevel, seed);
                            if (beside.any()) ring.landPictures = &beside;
                            LOG_INFO("near ring: %s - the land past the maps: the light and the colour of the ground "
                                     "beside it %s, past the neighbours %s (%zu of theirs plain enough); %llu ms",
                                     name.c_str(), landLight.any() ? "told" : "not known",
                                     beside.any() ? "in their pictures" : "in ours", theirs,
                                     static_cast<unsigned long long>(landMs + GetTickCount64() - landFrom));
                        }
                        if (merged) {
                            // 3.0.27-beta.53 (F107): the land begins in the pictures of the ground as it is drawn
                            ring.shown = nearring::shownOf(*merged, own->fillerCells);
                            ring.laid = nearring::laidOf(*merged);  // 3.0.27-beta.64
                        }
                        // 3.0.24-beta.155 (R-PE6GJP, cmd_fild02: «в дали есть без текстур горы»; the owner's «делать»;
                        // [view3d] far_textures): over the next maps each chunk its own picture of their pictures
                        // (core/far_tiles), baked as the outskirts ask for it - their pictures read once each, small
                        // (fartiles::kTheirTexels a side at most), those their cells within the outskirts' reach wear
                        std::map<std::string, OwnGround::Picture> farPictures;  // by the name in lower case
                        std::vector<fartiles::Source> farSources;
                        size_t farTiles = 0, farTileBytes = 0;
                        ULONGLONG farReadMs = 0;
                        std::atomic<uint32_t> farBakeMs{0};  // (3.0.27-beta.70: by several threads, theirs together)
                        if (!farPieces.empty() && farTexturesWanted) {
                            const ULONGLONG readFrom = GetTickCount64();
                            const int reach = outskirts::kRing + 2 * outskirts::kChunkCells;
                            // 3.0.29-beta.46: what each of them wears first, then the pictures by all the helpers,
                            // each once, and a map each its nearest cells (75 ms one after another by Einbroch)
                            std::vector<const std::string*> wanted;  // a picture's name, in their order
                            std::vector<OwnGround::Picture*> into;
                            std::vector<std::vector<uint8_t>> wears;  // by the source: 1 by a texture of its own
                            for (const FarMap& fm : farMaps) {
                                const gnd::Ground& fg = fm.g;
                                if (fg.width <= 0 || fg.height <= 0 ||
                                    fg.cells.size() < size_t(fg.width) * size_t(fg.height))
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
                                        if (X < -reach || Y < -reach || X >= full.width + reach ||
                                            Y >= full.height + reach)
                                            continue;
                                        const gnd::Cell& c = fg.cells[size_t(ly) * size_t(fg.width) + size_t(lx)];
                                        if (c.top < 0 || size_t(c.top) >= fg.surfaces.size()) continue;
                                        const int tex = fg.surfaces[size_t(c.top)].texture;
                                        if (tex >= 0 && size_t(tex) < used.size()) used[size_t(tex)] = 1;
                                    }
                                src.textures.resize(fg.textures.size());
                                for (size_t t = 0; t < used.size(); ++t) {
                                    if (!used[t]) continue;
                                    const auto at = farPictures.emplace(lower(fg.textures[t]), OwnGround::Picture{});
                                    if (at.second) wanted.push_back(&fg.textures[t]), into.push_back(&at.first->second);
                                }
                                farSources.push_back(std::move(src));
                                wears.push_back(std::move(used));
                            }
                            parallel::all(run, wanted.size(), [&](size_t k) {
                                // 3.0.27-beta.58: its see-through part no colour (before: purple hills)
                                OwnGround::Picture p = picture(*wanted[k], true);
                                const int most = fartiles::kTheirTexels;
                                while ((p.width > most || p.height > most) && p.levels.size() > 1) {
                                    p.levels.erase(p.levels.begin());
                                    p.width = std::max(p.width >> 1, 1), p.height = std::max(p.height >> 1, 1);
                                }
                                *into[k] = std::move(p);
                            });
                            parallel::all(run, farSources.size(), [&](size_t k) {
                                fartiles::Source& src = farSources[k];
                                bool any = false;
                                for (size_t t = 0; t < wears[k].size(); ++t) {
                                    if (!wears[k][t]) continue;
                                    const OwnGround::Picture& p = farPictures.at(lower(src.g->textures[t]));
                                    if (p.levels.empty()) continue;
                                    src.textures[t] = fartiles::Texture{p.width, p.height, &p.levels};
                                    any = true;
                                }
                                if (any) fartiles::prepare(src);  // past their edges their nearest cells
                                else src.g = nullptr;
                            });
                            farSources.erase(std::remove_if(farSources.begin(), farSources.end(),
                                                            [](const fartiles::Source& of) { return !of.g; }),
                                             farSources.end());
                            farReadMs = GetTickCount64() - readFrom;
                        }
                        const int farFirst = int(own->textures.size());
                        if (!farSources.empty()) {
                            ring.farTile = [&, farFirst](int ox, int oy, float dmin) {
                                goOn();  // (asked for by outskirts::build all the way through it)
                                const ULONGLONG bakeFrom = GetTickCount64();
                                outskirts::FarTile tile;
                                const int side = fartiles::texelsOfCell(dmin) * outskirts::kChunkCells;
                                // where none of theirs lies, the far ground's own colour there (its pictures' means)
                                const nearring::FarGround& fgr = *farGround;
                                std::vector<uint32_t> px = fartiles::bake(
                                    farSources, ox, oy, outskirts::kChunkCells, side, [&fgr](float x, float y) {
                                        const outskirts::FarPoint p = fgr.at(int(std::lround(x)), int(std::lround(y)));
                                        const float* a = p.albedo[0] >= 0.0f ? p.albedo : outskirts::kEarth;
                                        uint32_t c = 0xFF000000u;
                                        for (int ch = 0; ch < 3; ++ch)
                                            c |= uint32_t(std::clamp(int(a[ch] * 255.0f + 0.5f), 0, 255))
                                                 << (16 - 8 * ch);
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
                                farBakeMs += uint32_t(GetTickCount64() - bakeFrom);
                                return tile;
                            };
                            ring.farTileKept = [&](const outskirts::FarTile& tile) {
                                auto& pic = *static_cast<OwnGround::Picture*>(tile.its.get());
                                for (const std::vector<uint32_t>& l : pic.levels) farTileBytes += l.size() * 4;
                                own->textures.push_back(std::move(pic));
                                ++farTiles;
                                return int(own->textures.size()) - 1;
                            };
                        }
                        ring.light = &corners;  // 3.0.27-beta.47: the land begins in the ground's own light
                        ring.landLight = landLight.any() ? &landLight : nullptr;  // 3.0.27-beta.62: and goes on in it
                        ring.run = run;
                        landBranch.join();
                        terrain::Mesh ringMesh, overSeams;
                        std::unique_ptr<ringcolour::Rim> ringRim;  // 3.0.27-beta.47: and in the ring's by its edge
                        if (merged) {
                            goOn();
                            // 3.0.24-beta.89 (R-B5URTU's left: a dark fin in payon's river): the ring's nothing at the
                            // outskirts' height - its walls to it end at the land past the ring, not at the editor's 0
                            gnd::Ground ringGround = nearring::ringOnly(*merged);
                            nearring::nothingAtLand(ringGround, *merged,
                                                    outskirts::heightsOf(*landPlan, -merged->ox, -merged->oy,
                                                                         merged->g.width - merged->ox,
                                                                         merged->g.height - merged->oy, run));
                            // 3.0.24-beta.96 (the desktop check 30.11: light strips along alb2trea's edges - a sea
                            // floor at 63 by a bed at 107.7, no wall between; census: alberta 1827 such steps, morocc
                            // 6525, up to 265 high): every step with no wall gets one - no gap one sees the sky through
                            // 3.0.27-beta.42 (R-B5FYPU): by a neighbour placed by its bridge (not stitched) a cliff
                            // 15-75 high along the seam - of its picture (Payon's wall), not our river bed's grass
                            std::vector<uint8_t> byBridgeCells;
                            if (std::any_of(nearMaps.begin(), nearMaps.end(),
                                            [](const NearMap& nm) { return nm.byBridge; })) {
                                byBridgeCells.assign(merged->owner.size(), 0);
                                for (size_t i = 0; i < merged->owner.size(); ++i) {
                                    const int o = merged->owner[i];
                                    byBridgeCells[i] = o >= 0 && size_t(o) < nearMaps.size() &&
                                                       nearMaps[size_t(o)].byBridge;
                                }
                            }
                            // 3.0.27-beta.58 (Gonryun from ama_fild01, Yuno's guild ground from Yuno): none down a
                            // neighbour's edge in the sky
                            const std::vector<uint8_t> hanging = nearring::hangingCells(*merged);
                            const size_t closed =
                                nearring::closeSteps(ringGround, nearring::kStepLeast,
                                                     byBridgeCells.empty() ? nullptr : &byBridgeCells,
                                                     hanging.empty() ? nullptr : &hanging);
                            if (closed)
                                LOG_INFO("near ring: %s - %zu steps between cells closed by walls (gaps one saw the "
                                         "sky through)",
                                         name.c_str(), closed);
                            // 3.0.24-beta.91 (alberta: alb2trea's sea light cyan by alberta's dark one): a sea's map's
                            // bed darker the deeper under its water, as the outskirts' (a river's as the game has it)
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
                            goOn();
                            // 3.0.27-beta.47: the neighbours' ground in the game's own light, one map with ours
                            // (core/ring_colour)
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
                            seamsBranch.begin([&] { overSeams = seamrim::over(sm, ringGround, own->atlas, seams); });
                            ringMesh = terrain::build(ringGround, 1, own->atlas, nullptr, nullptr, &sun,
                                                      [&colours](int x, int y, terrain::Face face, int corner) {
                                                          return colours.of(x, y, face, corner);
                                                      },
                                                      nullptr, run);
                            seamsBranch.join();
                            goOn();
                            if (!overSeams.batches.empty())
                                LOG_INFO("near ring: %s - %zu cells by the seams begin in the map's across them",
                                         name.c_str(), overSeams.vertices.size() / 4);
                            // and in the smooth hills' light, ours by the seams the same
                            const std::vector<float> normals = ringcolour::hillNormals(sm, own->cornerNormals);
                            for (terrain::Mesh* mesh : {&ringMesh, &overSeams}) {
                                ringcolour::giveNormals(*mesh, sm, normals, run);
                                nearring::moveToOurs(*mesh, sm, full);
                            }
                            ringRim = std::make_unique<ringcolour::Rim>(sm, ringGround, colours, &normals,
                                                                        &own->fillerCells);
                            ring.ringColour = [&ringRim](int x, int y, float height, outskirts::RingCorner& out) {
                                return ringRim->at(x, y, height, out);
                            };
                        }
                        ring.normals = &own->cornerNormals;  // 3.0.27-beta.47: its smooth hills' light from ours on
                        outskirts::BedStats bed;  // 3.0.25-beta.33 (hugel's rim): for the log
                        ring.bedStats = &bed, ring.end = &own->end;
                        goOn();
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
                        ring.landLight = nullptr;
                        if (farGround && farTexturesWanted)
                            LOG_INFO("far textures: %s - %zu chunks over the next maps in their own pictures (%zu KB), "
                                     "baked in %llu ms from %zu of theirs read in %llu ms (%zu maps)",
                                     name.c_str(), farTiles, farTileBytes / 1024,
                                     static_cast<unsigned long long>(farBakeMs.load()), farPictures.size(),
                                     static_cast<unsigned long long>(farReadMs), farSources.size());
                        if (merged) {
                            const size_t nearCells = (ringMesh.vertices.size() + overSeams.vertices.size()) / 4;
                            // 3.0.24-beta.96 ([view3d] hide_part)
                            own->ringChunks = ringMesh.chunks.size() + overSeams.chunks.size();
                            // the land after them (3.0.29-beta.46: the three at once - no copy of a copy)
                            terrain::Mesh land = std::move(own->outskirts);
                            terrain::Mesh& all = own->outskirts = terrain::Mesh();
                            // with some to spare: the ground's steps come after them (groundsteps)
                            all.vertices.reserve(ringMesh.vertices.size() + overSeams.vertices.size() +
                                                 land.vertices.size() + 32768);
                            all.indices.reserve(ringMesh.indices.size() + overSeams.indices.size() +
                                                land.indices.size() + 49152);
                            for (terrain::Mesh* mesh : {&ringMesh, &overSeams, &land}) {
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
                                     own->nearOnly ? "alone («Своя земля» off: the game's ground kept)"
                                                   : "with «Своя земля»",
                                     static_cast<unsigned long long>(GetTickCount64() - nearFrom));
                        }
                        // 3.0.22-beta.22 (the owner's R-GK3ZCT «тут тоже походу стен нету»): in a house or a hall
                        // the makers' pits standing for walls (the Pyramids' mazes) given upright walls for the 3D
                        // view, in the third mesh (no land past a house's edges is drawn) - their height the
                        // ceiling's, set once the models tell it (below)
                        // 3.0.22-beta.47 (the owner: «да, для всех»): every map under a roof (pitwalls::wallsFor)
                        if (roomWalls && pitwalls::wallsFor(name)) {
                            terrain::Mesh raised = pitwalls::build(full, own->atlas, sun, cave_vault::kCeilingFlat,
                                                                   own->fromAbove);
                            if (!raised.chunks.empty()) {
                                own->outskirts = std::move(raised);
                                own->seaFrame.clear();
                                own->pitWalls = true;
                                own->edgeCorners.assign(size_t(full.width + 1) * size_t(full.height + 1), 0);
                                for (const terrain::Vertex& v : own->outskirts.vertices) {
                                    const uint32_t corner = v.blend & 0xFFFFFFu;
                                    if (corner < own->edgeCorners.size()) own->edgeCorners[corner] = 1;
                                }
                                // 3.0.27-beta.47: no land past a room's edges - the void round it a hole of its own:
                                // its corners' dark the floor's and the walls' over them, as in the game
                                for (uint8_t& kind : own->fillerCells)
                                    if (kind == outskirts::kNoGround) kind = outskirts::kHole;
                                corners = groundcolours::cornersOf(full, sun, own->fillerCells, ourLevel);
                            }
                        }
                        own->cornersGame = std::move(corners.game);
                        own->cornersLand = std::move(corners.land);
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
                    goOn();
                    // 3.0.27-beta.70 (F167): on another while its waters are made and what follows
                    Branch cellsBranch{run != nullptr};
                    // the sun's shadows told of our tops (sunTopsOf) beside them
                    Branch topsBranch{run != nullptr};
                    if (run && sunHere) topsBranch.begin([&] { own->sunTops = sunTopsOf(*own); });
                    cellsBranch.begin([&] {
                        // 3.0.20-beta.41: the grass's cells of the whole map (60 ms here, not on the renderer's
                        // thread);
                        // 3.0.20-beta.42: the land's own within the map's rectangle too (the open cells it fills)
                        // (3.0.24-beta.62: none for the near ring alone - the grass keeps the game's ground's)
                        const auto cellsOfAll = [&] {
                            own->cells = ground_cells::ofMeshes({&own->mesh, &own->distant, &own->outskirts},
                                                                full.width, full.height, full.zoom, 1, 1, 1);
                        };
                        // 3.0.20-beta.46 (R-HGTAKK): the cells whose own texture is not green - no grass's ground
                        const auto greenCells = [&] {
                            std::vector<ground_cells::Picture> pictures(own->textures.size());
                            for (size_t i = 0; i < own->textures.size(); ++i) {
                                const OwnGround::Picture& p = own->textures[i];
                                if (!p.levels.empty()) pictures[i] = {p.width, p.height, p.levels[0].data()};
                            }
                            const std::vector<uint8_t> grassy = ground_cells::grassyCells(full, pictures);
                            size_t bare = 0;
                            if (grassy.size() == size_t(ground.width) * size_t(ground.height)) {
                                ground.bare.resize(grassy.size());
                                for (size_t i = 0; i < grassy.size(); ++i) {
                                    ground.bare[i] = grassy[i] ? uint8_t(0) : uint8_t(1);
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
                    });
                    // 3.0.24-beta.131 (the owner 1.12: «в море корабли плавать должны, а в озерах лодки»;
                    // core/vessels): the open sea round the map its ships sail - its sea's frame over land sunk under
                    // the water -, and the lakes its boats keep to: off their shores, the cells players walk (its
                    // .gat) and every cell under a model of the map's reaching within kOver of the water (piers,
                    // bridges, rocks)
                    // (3.0.29-beta.46: beside the waters too)
                    Branch vesselsBranch{run != nullptr};
                    if (w.waterKnown && w.waterType != 4)
                        vesselsBranch.begin([&] {
                            goOn();
                            // 3.0.24-beta.132 (the owner: «и учти чтобы корабли не врезались»): the models standing in
                            // it kept off too (the near ring's piers, rocks, moored ships)
                            own->sea = vessels::seaOf(own->outskirts, own->seaFrame, full.width, full.height, full.zoom,
                                                      &own->models);
                            std::vector<uint8_t> keepOff(full.cells.size(), 0);
                            std::vector<uint8_t> gatBytes;
                            if (readGame("data\\" + name + ".gat", gatBytes)) {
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
                            own->lakes =
                                vessels::lakesOf(full, w.waterLevel, w.waveHeight, own->sea, keepOff);
                            size_t room = 0;
                            for (const vessels::Lake& l : own->lakes) room += l.roomCells.size();
                            LOG_INFO("vessels: %s - the open sea round it %zu squares of %d cells for ships; %zu "
                                     "lake(s) for boats, %zu cells of room", name.c_str(), own->sea.openCount(),
                                     vessels::kSeaStep, own->lakes.size(), room);
                        });
                    LOG_INFO("own ground: %s's walls lit as the game lights them - its light's way %.3f %.3f %.3f "
                             "(longitude %d, latitude %d%s), diffuse %.2f %.2f %.2f, all round %.2f %.2f %.2f",
                             name.c_str(), sun.way[0], sun.way[1], sun.way[2], w.lightLongitude, w.lightLatitude,
                             w.lightKnown ? "" : ", none in the file: the game's", sun.diffuse[0], sun.diffuse[1],
                             sun.diffuse[2], sun.ambient[0], sun.ambient[1], sun.ambient[2]);
                    // 3.0.4-beta.20: its water (460 of the client's 921 maps have some; lava on 3)
                    if (w.waterKnown) {
                        own->water = terrain::water(full, w.waterLevel, w.waveHeight);
                        own->waterType = w.waterType;
                        own->waterLevel = w.waterLevel;
                        own->waterAnim = std::max(w.waterAnim, 1);
                        own->waveHeight = w.waveHeight;  // 3.0.4-beta.23: the game holds pitch and speed whole
                        own->wavePitch = int(w.wavePitch);
                        own->waveSpeed = int(w.waveSpeed);
                    }
                    // 3.0.24-beta.62: the neighbours' water after ours (drawn at any depth), each at its own level
                    // lifted; lava left out. 3.0.24-beta.73: every one - our sea's frame no longer lies over them
                    // (outskirts::seaFrame leaves the near ring's rectangles out)
                    own->nearWaterFrom = own->water.chunks.size();
                    int nearWaterKind = -1;
                    size_t nearWaterQuads = 0;
                    // 3.0.24-beta.94 (gef_fild07 358 + 5500 cells, geffen 13507: their water drawn twice where they lie
                    // over ours or another's): each on its own cells of the merged grid alone; 3.0.27-beta.43: all of
                    // them and the gaps' one mesh (ringwater), sloped where two waters meet
                    if (own->nearRing && merged) {
                        const terrain::Mesh theirs = ringwater::meshOf(*merged, full, ringWaters.surface);
                        nearring::appendMesh(own->water, theirs, {});
                        nearWaterQuads = theirs.vertices.size() / 4;
                        const size_t cells = std::min(merged->owner.size(), ringWaters.surface.size() / 4);
                        for (size_t i = 0; i < cells && nearWaterKind < 0; ++i) {
                            const int k = merged->owner[i];
                            if (k >= 0 && size_t(k) < nearMaps.size() && std::isfinite(ringWaters.surface[i * 4]))
                                nearWaterKind = nearMaps[size_t(k)].w.waterType;
                        }
                    }
                    size_t farWaterQuads = 0;  // 3.0.24-beta.80 (idea 6): the next maps' too
                    // 3.0.27-beta.58 (F33): each on to the shore the land drawn there gives it (core/far_shore)
                    std::vector<farshore::Sheet> farSheets;
                    std::vector<const FarMap*> farOf;
                    size_t farGrown = 0, farCut = 0, farRun = 0;
                    const nearring::FarGround* land = farGround.get();
                    if (own->nearRing) {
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
                        goOn();
                        // 3.0.27-beta.58 (Gonryun, Yuno: plates of water in the sky): none where no land is drawn
                        farCut = farshore::cut(farSheets, full, own->outskirts, own->ringChunks);
                        // 3.0.27-beta.59 (F137): with their ground by the ring's edge, down to where they end
                        farRun = farshore::runOut(farSheets, farRuns);
                        farGrown = farshore::grow(farSheets, full, own->outskirts, own->ringChunks, own->seaFrame,
                                                  outskirts::kRing,
                                                  [land](int x, int y) { return land && land->underRing(x, y); });
                        for (size_t k = 0; k < farSheets.size(); ++k) {
                            const FarMap& fm = *farOf[k];
                            const terrain::Mesh theirs =
                                nearring::waterOf(full, {&fm.g, fm.dx, fm.dz, fm.lift}, fm.w.waterLevel,
                                                  std::move(farSheets[k].wet), farSheets[k].top);
                            if (theirs.vertices.empty()) continue;  // 3.0.27-beta.58: cut whole - its kind no one's
                            nearring::appendMesh(own->water, theirs, {});
                            farWaterQuads += theirs.vertices.size() / 4;
                            if (nearWaterKind < 0) nearWaterKind = fm.w.waterType;
                        }
                    }
                    // 3.0.24-beta.100 (a dark line along hugel's sea edges: its edge filler healed down to the sea's
                    // bed, dry in the file - neither the game's water nor ours over it; census hugel 237 cells): water
                    // over our healed lids under our water's level, drawn as the neighbours' (from the near plane)
                    if (own->nearRing && merged && w.waterKnown && own->bandCells.size() == full.cells.size()) {
                        gnd::Ground healedOurs;  // (its cells alone are asked for)
                        healedOurs.width = full.width, healedOurs.height = full.height, healedOurs.zoom = full.zoom;
                        healedOurs.cells = full.cells;
                        for (int y = 0; y < full.height; ++y)
                            for (int x = 0; x < full.width; ++x) {
                                const size_t at = size_t(y + merged->oy) * size_t(merged->g.width) +
                                                  size_t(x + merged->ox);
                                if (at < merged->g.cells.size())
                                    healedOurs.cells[size_t(y) * size_t(full.width) + size_t(x)] = merged->g.cells[at];
                            }
                        const terrain::Mesh lids =
                            nearring::bandWaterOf(full, healedOurs, own->bandCells, w.waterLevel, w.waveHeight);
                        if (!lids.vertices.empty()) {
                            nearring::appendMesh(own->water, lids, {});
                            LOG_INFO("near ring: %s - water over %zu of our edge's cells healed under its level",
                                     name.c_str(), lids.vertices.size() / 4);
                        }
                    }
                    std::vector<FarMap>().swap(farMaps);  // their grounds no longer wanted
                    if (wantHold()) {  // 3.0.27-beta.51
                        hold = merged ? snowhold::of(merged->g, merged->pit,
                                                     float(full.width) * 0.5f + float(merged->ox),
                                                     float(full.height) * 0.5f + float(merged->oy))
                                      : snowhold::of(full, own->pits, float(full.width) * 0.5f,
                                                     float(full.height) * 0.5f);
                        snowhold::addLand(hold, own->outskirts, full.width, full.height);  // 3.0.27-beta.53
                        toldHold(merged ? "its neighbours' with it" : "its own");
                        // 3.0.27-beta.58 (F125): past our map the snow stops at the water of the place, not at ours
                        const size_t wet = snowhold::addWaters(hold, own->water, own->nearWaterFrom, own->seaFrame,
                                                               full.width, full.height);
                        if (hold.ownWidth)
                            LOG_INFO("snow: %s - past it none under the waters there, each at its own level: over "
                                     "%zu of the land's cells", name.c_str(), wet);
                    }
                    // 3.0.24-beta.129 ([view3d] one_sea): our water joined into rectangles for the 3D view (lava left
                    // the game's)
                    if (w.waterKnown && w.waterType != 4)
                        own->waterFlat = terrain::waterFlat(full, w.waterLevel, w.waveHeight);
                    vesselsBranch.join();
                    // 3.0.27-beta.58 (F121; gef_fild04 142-203,34 on TestHD 23.12: flat patches of the horizon's
                    // green under Geffen's wall): walls for the steps of our own ground the makers left without one -
                    // the third mesh's last chunks, drawn in the 3D view alone; behind what the models show there
                    cellsBranch.join(), topsBranch.join();  // (they read the outskirts' mesh)
                    if (!own->pitWalls && !own->outskirts.chunks.empty()) {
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
                    if (nearWaterQuads || farWaterQuads || farCut)
                        LOG_INFO("near ring: %s - its neighbours' water, %zu cells, the next maps' %zu (kind %d), "
                                 "%zu cells of it on to the shores drawn, %zu past the land drawn left out, %zu of its "
                                 "corners off their level, down to where they end",
                                 name.c_str(), nearWaterQuads, farWaterQuads, nearWaterKind, farGrown, farCut, farRun);
                    // its pictures: ours, or the first watery neighbour's where we have none (3.0.24-beta.62)
                    const int waterKind = w.waterKnown && own->nearWaterFrom > 0 ? w.waterType
                                          : nearWaterKind >= 0                    ? nearWaterKind
                                                                                  : w.waterType;
                    if (!own->water.vertices.empty()) {
                        // its 32 pictures as the game reads them (FUN_004e3b80: water%d%02d.jpg under 워터; a kind
                        // it has none of: the kind modulo 6), as many as there are one after another
                        for (int kind : {waterKind, waterKind % 6}) {
                            for (int f = 0; f < 32 && !own->water.vertices.empty(); ++f) {
                                char file[40];
                                std::snprintf(file, sizeof file, "\xBF\xF6\xC5\xCD\\water%d%02d.jpg", kind, f);
                                OwnGround::Picture pic = picture(file, false);
                                if (pic.levels.empty()) break;
                                own->waterPictures.push_back(std::move(pic));
                            }
                            if (!own->waterPictures.empty() || kind == waterKind % 6) break;
                        }
                        LOG_INFO("own ground: %s's %s - level %.1f, waves %.1f, %u cells, %u pictures",
                                 name.c_str(), w.waterType == 4 ? "lava" : "water", w.waterLevel, w.waveHeight,
                                 unsigned(own->water.vertices.size() / 4), unsigned(own->waterPictures.size()));
                    }
                    LOG_INFO("own ground: %s - %u cells' worth in %u chunks, %u triangles, %u of %u textures, "
                             "lightmaps %dx%d; %u cells under models kept no higher than the game's",
                             name.c_str(), unsigned(full.cells.size()), unsigned(own->mesh.chunks.size()),
                             unsigned(own->mesh.indices.size() / 3), found, unsigned(full.textures.size()),
                             own->atlas.width, own->atlas.height, own->restingCells);
                    // 3.0.4-beta.20: room left in the game's memory (core/own_ground.hpp roomFor) - the far models let
                    // go, then the smooth ground, then all of it
                    MEMORYSTATUSEX mem{};
                    mem.dwLength = sizeof mem;
                    const uint64_t freeBytes = GlobalMemoryStatusEx(&mem) ? mem.ullAvailVirtual : ~uint64_t(0);
                    const auto bytes = [](const terrain::Mesh& m) {
                        return uint64_t(m.vertices.capacity()) * sizeof(terrain::Vertex) +
                               uint64_t(m.indices.capacity()) * sizeof(uint32_t);
                    };
                    const own_ground::Room room = own_ground::roomFor(freeBytes, bytes(own->models), bytes(own->mesh));
                    castersBranch.join(), middlesBranch.join();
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
                    // 3.0.23-beta.6: for its walls alone - the far models and the water not wanted (the game's own,
                    // as with «Своя земля» off); none of its walls built: nothing to draw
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
                    if (own && sunHere) {
                        goOn();
                        const bool made = run && room == own_ground::Room::Whole;  // (else some of it is let go)
                        own->sunCasters = made ? std::move(casters) : sunCastersOf(*own);
                        if (!made) own->sunTops = sunTopsOf(*own);
                        own->sunMade = true;
                    }
                    if (run) {  // (no memory to spare without: gone here)
                        after.push_back(std::make_shared<std::vector<NearMap>>(std::move(nearMaps)));
                        after.push_back(std::shared_ptr<nearring::Merged>(std::move(merged)));
                        after.push_back(std::shared_ptr<nearring::FarGround>(std::move(farGround)));
                    }
                }
            } catch (const std::bad_alloc&) {
                own.reset();
                LOG_INFO("own ground: %s - no room for it in the game's memory: the game's own ground", name.c_str());
            }
            if (!holdLooked && wantHold() && !gfrom.empty()) try {  // 3.0.27-beta.51: no own ground made
                gnd::Ground lite;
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
            // 3.0.20-beta.53 (the owner's «делай 1-9», 8 - «трава не на камне у всех»): beta.46's rule - no grass on a
            // cell whose own texture is not green - where the own ground did not give it (it is off or was not made;
            // Direct3D 11 has none): the ground's file once more, its tops' textures read one at a time, none kept.
            // 3.0.20-beta.54: and a dungeon's own rock for the 3D view's vault, the same way
            const bool wantBare = ground.width > 0 && ground.bare.empty() && grassGrows(name);
            const bool wantRock = cave_vault::forMap(name);
            // 3.0.20-beta.57 (R-J3GKD9): a house's rooms - its floors joined side to side
            const bool wantRooms = cave_vault::ceilingFor(name, outdoors(name));
            // 3.0.23-beta.8: Direct3D 11's room walls - their mesh alone (no own ground there)
            wished.settings.flatWalls = lookAt(mapreads::Look::FlatWalls).settings.flatWalls;
            const bool wantFlat = wished.settings.flatWalls && roomWalls && pitwalls::wallsFor(name);
            if (!gfrom.empty() && (wantBare || wantRock || wantRooms || wantFlat)) try {
                gnd::Ground lite;
                const bool parsed = gnd::parse(gb.data(), gb.size(), lite, why);
                if (parsed && wantFlat) {
                    flatWallsMesh = pitwalls::build(lite, terrain::lightmapAtlas(lite), terrain::Sun{},
                                                    cave_vault::kCeilingFlat);
                    if (!flatWallsMesh.indices.empty())
                        LOG_INFO("map objects: %s - its room walls for the 3D view, %u faces (Direct3D 11's, flat in "
                                 "the walls' colour; [view3d] room_walls)", name.c_str(),
                                 unsigned(flatWallsMesh.indices.size() / 6));
                }
                if (parsed && wantRooms) {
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
                if (parsed && wantRock) {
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
                        for (int pw = found.side, ph = found.side; pw > 1 || ph > 1;) {
                            std::vector<uint32_t> half;
                            int hw = 0, hh = 0;
                            full_colour::halve(rock.patch.levels.back(), pw, ph, half, hw, hh);
                            if (half.empty()) break;
                            rock.patch.levels.push_back(std::move(half));
                            pw = hw, ph = hh;
                        }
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
                if (parsed && wantBare && lite.width == ground.width && lite.height == ground.height) {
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
            } catch (const std::bad_alloc&) {
                if (wantBare) ground.bare.clear();
                rock = MapWorld::VaultRock{};
                roomsOfMap = rooms::Map{};
                LOG_INFO("map objects: %s - no room to read its ground's textures: the grass by the screen's colour "
                         "alone, the vault's own stone", name.c_str());
            }
        }
        // a model's file read once
        std::deque<std::pair<std::string, rsm::Model>> readModels;  // a deque: a model given out stays where it is
        const auto modelOf = [&](const std::string& file) -> const rsm::Model& {
            const std::string key = lower(file);
            for (const auto& known : readModels)
                if (known.first == key) return known.second;
            rsm::Model model;
            readModel(file, model);
            readModels.emplace_back(key, std::move(model));
            return readModels.back().second;
        };
        // 3.0.1-beta.3 (R-SA3W7Y): its flower beds' tops, the grass's ground too - each bed's model read once
        std::vector<grass_beds::Box> beds;
        for (const rsw::Model& m : w.models) {
            if (!ok || !grass_beds::bedModel(m.file)) continue;
            for (const grass_beds::Box& b : grass_beds::place(modelOf(m.file), m)) beds.push_back(b);
        }
        // 3.0.20-beta.46 (R-3T9MZC «колоны как будто в воздухе», pay_dun00): a dungeon's posts - its models that
        // stand tall and wide-topped (cave_vault::postOf); the 3D view's vault comes down to those that reach its
        // walls' height
        std::vector<cave_vault::Post> posts;
        if (ok && cave_vault::postsFor(name)) {  // 3.0.24-beta.11: not Comodo's lamp posts (R-BYS7WU)
            for (const rsw::Model& m : w.models) {
                cave_vault::Post post;
                if (cave_vault::postOf(modelOf(m.file), m, post)) posts.push_back(post);
            }
            LOG_INFO("map objects: %u of %s's %u models stand as posts (tall, wide-topped) - the 3D view's vault "
                     "comes down to those that reach its walls' height",
                     unsigned(posts.size()), name.c_str(), unsigned(w.models.size()));
        }
        if (!beds.empty())
            LOG_INFO("map objects: %u flower beds' tops on %s - the grass grows on them", unsigned(beds.size()),
                     name.c_str());
        {
            const Wishes now = lookAt(mapreads::Look::Eaves);
            wished.eaves = now.eaves;
            wished.driftPosts = now.driftPosts;  // 3.0.25-beta.35
        }
        const bool eavesHere = ok && wished.eaves && town(name) && !ground.corners.empty();
        const bool postsHere = ok && wished.driftPosts && outdoors(name) && !ground.corners.empty();
        standsBranch.join();
        if (stands.eaves != eavesHere || stands.posts != postsHere) stands = standsOf(eavesHere, postsHere);
        // 3.0.20-beta.52 (the owner's «делай 1-9», 5): indoors - a house, a castle's hall - the walls' height by its
        // tall models, for the 3D view's ceiling where the ground makes no walls
        float walls = 0.0f, wallsColour[3] = {0.0f, 0.0f, 0.0f};
        bool wallsColourKnown = false;
        if (ok && cave_vault::ceilingFor(name, outdoors(name))) try {
            std::vector<float> tall;
            // 3.0.20-beta.54: and their upper part's colour, the ceiling's - each texture's mean colour read once
            cave_vault::Tone tone;
            std::vector<std::pair<std::string, cave_vault::Mean>> meanOfTexture;
            for (const rsw::Model& m : w.models) {
                const rsm::Model& model = modelOf(m.file);
                const float h = cave_vault::tallOf(model, m);
                if (h < cave_vault::kPostLeast) continue;
                tall.push_back(h);
                std::vector<cave_vault::Mean> means(model.textures.size());
                for (size_t t = 0; t < model.textures.size(); ++t) {
                    const std::string key = lower(model.textures[t]);
                    size_t k = 0;
                    while (k < meanOfTexture.size() && meanOfTexture[k].first != key) ++k;
                    if (k == meanOfTexture.size()) {
                        const OwnGround::Picture pic = picture(model.textures[t], true, false);
                        cave_vault::Mean mean;
                        if (!pic.levels.empty()) mean = cave_vault::meanOf(pic.levels[0].data(), pic.levels[0].size());
                        meanOfTexture.emplace_back(key, mean);
                    }
                    means[t] = meanOfTexture[k].second;
                }
                cave_vault::wallTone(model, m, means, tone);
            }
            walls = cave_vault::wallsByModels(tall);
            wallsColourKnown = cave_vault::toneOf(tone, wallsColour);
            LOG_INFO("map objects: %s is indoors - %u of its %u models stand tall, the walls' height by them %.0f, "
                     "their upper part's colour %.2f %.2f %.2f%s (the 3D view's ceiling; %u of their textures read)",
                     name.c_str(), unsigned(tall.size()), unsigned(w.models.size()), double(walls),
                     double(wallsColour[0]), double(wallsColour[1]), double(wallsColour[2]),
                     wallsColourKnown ? "" : " - not known", unsigned(meanOfTexture.size()));
        } catch (const std::bad_alloc&) {
            wallsColourKnown = false;
            LOG_INFO("map objects: %s - no room to read its walls' textures: the ceiling in its plain stone",
                     name.c_str());
        }
        // 3.0.22-beta.22 (R-GK3ZCT): the pits' walls up to the room's ceiling - its walls' height by the models, as
        // the 3D view's ceiling over the room's floor (cave_vault::buildCeiling)
        if (!flatWallsMesh.indices.empty())  // 3.0.23-beta.8: Direct3D 11's likewise
            pitwalls::raise(flatWallsMesh, walls > 0.0f ? walls + cave_vault::kCeilingOver : cave_vault::kCeilingFlat);
        if (own && own->pitWalls) {
            const float tall = walls > 0.0f ? walls + cave_vault::kCeilingOver : cave_vault::kCeilingFlat;
            pitwalls::raise(own->outskirts, tall);
            LOG_INFO("own ground: %s - its pits' walls %.0f high (the ceiling's)", name.c_str(), double(tall));
        }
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
        read->garlands = std::move(stands.bulbs);  // 3.0.25-beta.6
        read->icicles = std::move(stands.icicles);  // 3.0.25-beta.13
        read->driftFeet = std::move(stands.feet);  // 3.0.25-beta.35
        read->snowHold = std::move(hold);  // 3.0.27-beta.51
        read->walls = walls;
        std::copy(wallsColour, wallsColour + 3, read->wallsColour);
        read->wallsColourKnown = wallsColourKnown;
        read->rock = std::move(rock);
        read->rooms = std::move(roomsOfMap);
        read->flatWalls = std::move(flatWallsMesh);  // 3.0.23-beta.8
        read->own = std::move(own);
        mapreads::Given given;
        {
            Locked l(shared_->lock);
            given = shared_->reads.done(serial);
            read->serial = serial;
            if (given != mapreads::Given::None)
                read.swap(given == mapreads::Given::Asked ? shared_->done : shared_->kept);  // the one before gone here
        }
        if (ahead)
            LOG_INFO("map objects: %s read ahead in %llu ms - %s", name.c_str(),
                     static_cast<unsigned long long>(GetTickCount64() - begun),
                     given == mapreads::Given::Kept    ? "kept till the player comes there"
                     : given == mapreads::Given::Asked ? "the player is there already"
                                                       : "not wanted any more");
    } catch (const ReadLeft&) {
        LOG_INFO("map objects: %s's read left after %llu ms - not wanted any more, or another waits", name.c_str(),
                 static_cast<unsigned long long>(GetTickCount64() - begun));
    } catch (const std::exception& e) {
        // 3.0.29-beta.47 (the audit's task 12: such an error ended the game): no memory for it, as a rule - the map is
        // drawn as one whose files are not there, the next one read as ever
        LOG_ERROR("map objects: %s's read ended after %llu ms - %s; the map is drawn without its world round it",
                  name.c_str(), static_cast<unsigned long long>(GetTickCount64() - begun), e.what());
        auto none = std::make_unique<Read>();
        none->name = name;
        Locked l(shared_->lock);
        if (shared_->reads.failed(none->serial)) none.swap(shared_->done);
    }
}

}  // namespace uagfx::gpu
