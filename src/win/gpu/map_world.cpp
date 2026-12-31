#include "win/gpu/map_world.hpp"

#include <cmath>
#include <cstdio>
#include <new>

#include "core/outdoors.hpp"
#include "core/pit_walls.hpp"
#include "win/game_files.hpp"
#include "win/gpu/map_reading.hpp"
#include "win/log.hpp"
#include "win/threads.hpp"

namespace uagfx::gpu {

mapwishes::Kind kindOf(const std::string& map) { return {outdoors(map), sizeof(void*) == 8}; }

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
        win::Locked l(shared_->lock);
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
        win::Locked l(shared_->lock);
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
        win::Locked l(shared_->lock);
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
        win::Locked l(shared_->lock);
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
    win::Locked l(shared_->lock);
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
        win::Locked l(shared_->lock);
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

// the maps' thread: each map asked for read (map_reading.hpp), what is let go let go here
void MapWorld::loop() {
    Kept kept;
    std::string name;
    ULONGLONG begun = 0;
    for (;;) try {
        std::string dir;
        uint32_t serial = 0;
        bool stop = false, asked = false, ahead = false;
        std::vector<std::unique_ptr<Read>> gone;
        {
            win::Locked l(shared_->lock);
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
        Reading(*shared_, kept, dir, name, serial, ahead, begun).make();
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
        win::Locked l(shared_->lock);
        if (shared_->reads.failed(none->serial)) none.swap(shared_->done);
    }
}

}  // namespace uagfx::gpu
