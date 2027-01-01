#include "win/reference_load.hpp"

#include <windows.h>

#include <ctime>
#include <string>
#include <vector>

#include "core/layout.hpp"
#include "core/pack_source.hpp"
#include "core/reference_pack.hpp"
#include "core/reference_quests.hpp"
#include "core/reference_route.hpp"
#include "core/reference_walk.hpp"
#include "core/walk_grid.hpp"
#include "win/game_files.hpp"
#include "win/log.hpp"
#include "win/paths.hpp"
#include "win/threads.hpp"

namespace uagfx::win::reference {
namespace {

constexpr ULONGLONG kLookEveryMs = 30000;

struct Loader {
    CRITICAL_SECTION lock;  // as the driver's other threads (no std::thread: no winpthread beside the game)
    Loader() { InitializeCriticalSection(&lock); }
    std::shared_ptr<const refindex::Index> current;
    bool busy = false;
    unsigned long long stamp = 0;  // pack.json's time of the last read; 0 none
    ULONGLONG lookedAt = 0;
    bool toldNone = false;
};

Loader& loader() {
    static Loader l;
    return l;
}

unsigned long long writeTime(const std::string& path) {
    WIN32_FILE_ATTRIBUTE_DATA a{};
    if (!GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &a)) return 0;
    return (static_cast<unsigned long long>(a.ftLastWriteTime.dwHighDateTime) << 32) | a.ftLastWriteTime.dwLowDateTime;
}

// 3.0.11-beta.8: the maps' walkable parts - the package's file, read once (by the pack's thread, one at a time)
std::shared_ptr<const walkgrid::Grids> walkable() {
    static std::shared_ptr<const walkgrid::Grids> grids;
    static bool tried = false;
    if (tried) return grids;
    tried = true;
    std::string path = layout::join(gameDir(), layout::kWalkable);
    std::string file, manifest;
    auto read = std::make_shared<walkgrid::Grids>();
    refwalk::Manifest m;  // 3.0.18-beta.246: the site's newer file (the watcher's) before the package's own
    if (readTextFile(layout::join(gameDir(), layout::kReferenceWalkable), manifest) && refquests::parse(manifest, m)) {
        const std::string site = layout::join(gameDir(), std::string(layout::kReference) + "\\" + refwalk::fileName(m));
        std::string bytes;
        if (readTextFile(site, bytes) && refquests::verify(bytes, m) && walkgrid::read(bytes, *read)) {
            grids = std::move(read);
            LOG_INFO("reference: the walkable parts of %zu maps (the site's %s)", grids->size(), site.c_str());
            return grids;
        }
        read = std::make_shared<walkgrid::Grids>();
    }
    if (readTextFile(path, file) && walkgrid::read(file, *read)) {
        grids = std::move(read);
        LOG_INFO("reference: the walkable parts of %zu maps (%s)", grids->size(), layout::kWalkable);
    } else {
        LOG_INFO("reference: %s cannot be read - the routes go by whole maps", path.c_str());
    }
    return grids;
}

// 3.0.11-beta.16: the site's quests beside the pack (the watcher's quests.json and its file), and the items they take
void readQuests(refindex::Index& ix) {
    std::string text, gz, json;
    refquests::Manifest m;
    if (!readTextFile(layout::join(gameDir(), layout::kReferenceQuests), text) || !refquests::parse(text, m)) return;
    const std::string file = layout::join(gameDir(), std::string(layout::kReference) + "\\" + refquests::fileName(m));
    if (!readTextFile(file, gz) || !refquests::verify(gz, m) || !refindex::gunzip(gz, json) ||
        !refquests::read(json, ix.quests)) {
        LOG_INFO("reference: %s is not the quests their manifest names - none read", file.c_str());
        return;
    }
    for (size_t q = 0; q < ix.quests.size(); ++q)
        for (const auto& [item, n] : ix.quests[q].items) ix.questsOf[item].push_back(int(q));
    LOG_INFO("reference: %zu quests of the site", ix.quests.size());
}

std::shared_ptr<refindex::Index> packOf() {  // null: none, or not whole
    const ULONGLONG started = GetTickCount64();
    std::string text, gz, json;
    refpack::Manifest m;
    auto index = std::make_shared<refindex::Index>();
    const std::string manifest = layout::join(gameDir(), layout::kReferenceManifest);
    bool ok = readTextFile(manifest, text) && refpack::parse(text, m);
    if (ok) {
        const std::string pack = layout::join(gameDir(), std::string(layout::kReference) + "\\" + refpack::fileName(m));
        ok = readTextFile(pack, gz) && refpack::verify(gz, m) && refindex::gunzip(gz, json) &&
             refindex::build(json, *index);
        if (ok) {  // 3.0.11-beta.7: the client's names of the maps, for «Довідник»
            gamefiles::Reader files(gameDir());
            std::vector<uint8_t> bytes;
            if (files.read("data\\mapnametable.txt", bytes, nullptr))
                index->mapNames = refindex::mapNames(std::string(bytes.begin(), bytes.end()));
            index->walk = walkable();  // 3.0.11-beta.8: and the routes' graph over them, once a pack
            index->graph = refroute::prepare(*index);
            readQuests(*index);  // 3.0.11-beta.16
        }
        if (ok)
            LOG_INFO("reference: the pack of %s (commit %s): %zu maps, %zu monsters, %zu route nodes, read in %llu ms",
                     refpack::dateOf(m).c_str(), m.commit.substr(0, 8).c_str(), index->maps.size(),
                     index->mobs.size(), index->graph ? index->graph->nodes.size() : size_t(0),
                     static_cast<unsigned long long>(GetTickCount64() - started));
        else
            LOG_INFO("reference: %s is not the pack its manifest names (or not whole) - none read", pack.c_str());
    }
    return ok ? index : nullptr;
}

DWORD WINAPI readPack(void*) {  // its own thread: the pack's JSON is a megabyte
    std::shared_ptr<refindex::Index> index;
    win::attempt("reference pack", [&] { index = packOf(); });
    Loader& l = loader();
    EnterCriticalSection(&l.lock);
    if (index) l.current = std::move(index);
    l.busy = false;
    LeaveCriticalSection(&l.lock);
    return 0;
}

// 3.0.11-beta.11: the world map, made once a sheet on a thread of its own (some 180 minimaps from the game's files)
struct WorldMaker {
    CRITICAL_SECTION lock;
    WorldMaker() { InitializeCriticalSection(&lock); }
    std::shared_ptr<const World> current;
    bool busy = false;
    unsigned long long stamp = 0;
    ULONGLONG lookedAt = 0;
};

WorldMaker& worldMaker() {
    static WorldMaker w;
    return w;
}

const std::string kUi = "\xC0\xAF\xC0\xFA\xC0\xCE\xC5\xCD\xC6\xE4\xC0\xCC\xBD\xBA";  // 유저인터페이스

std::shared_ptr<World> worldOf() {  // null: none yet
    const ULONGLONG started = GetTickCount64();
    std::string text;
    auto w = std::make_shared<World>();
    const bool ok = readTextFile(layout::join(gameDir(), layout::kReferenceWorld), text) &&
                    worldmap::parse(text, w->sheet);
    if (ok) {
        const int d = World::detail;
        w->argb.assign(size_t(w->sheet.w * d) * size_t(w->sheet.h * d), worldmap::kGround);
        gamefiles::Reader files(gameDir());
        size_t put = 0;
        std::vector<uint8_t> bytes;
        std::vector<uint32_t> argb;
        for (const worldmap::Tile& t : w->sheet.world) {
            int pw = 0, ph = 0;
            if (!files.read("data\\texture\\" + kUi + "\\map\\" + t.map + ".bmp", bytes, nullptr) ||
                !pack::decodeBmp(bytes.data(), bytes.size(), argb, pw, ph))
                continue;
            const worldmap::Tile big{t.map, t.l * d, t.t * d, t.w * d, t.h * d};
            worldmap::put(w->argb, w->sheet.w * d, w->sheet.h * d, big, argb, pw, ph);
            ++put;
        }
        LOG_INFO("reference: the world map - %zu maps on the sheet, %zu with the game's pictures, made in %llu ms",
                 w->sheet.world.size(), put, static_cast<unsigned long long>(GetTickCount64() - started));
    } else {
        LOG_INFO("reference: no world map (%s) yet - the watcher fetches it at the game's start",
                 layout::kReferenceWorld);
    }
    return ok ? w : nullptr;
}

DWORD WINAPI makeWorld(void*) {
    std::shared_ptr<World> w;
    win::attempt("reference world map", [&] { w = worldOf(); });
    WorldMaker& m = worldMaker();
    EnterCriticalSection(&m.lock);
    if (w) m.current = std::move(w);
    m.busy = false;
    LeaveCriticalSection(&m.lock);
    return 0;
}

struct Live {  // 3.0.11-beta.10: online.json, small - read on the game's thread when it changes
    std::shared_ptr<const reflive::Online> current;
    unsigned long long stamp = 0;
    ULONGLONG lookedAt = 0;
};

}  // namespace

std::shared_ptr<const reflive::Live> live() {
    static std::shared_ptr<const reflive::Live> current;  // the game's thread alone
    static unsigned long long stamp = 0;
    static ULONGLONG lookedAt = 0;
    const ULONGLONG now = GetTickCount64();
    if (lookedAt == 0 || now - lookedAt >= kLookEveryMs) {
        lookedAt = now;
        const std::string path = layout::join(gameDir(), layout::kReferenceLive);
        const unsigned long long time = writeTime(path);
        std::string text;
        auto read = std::make_shared<reflive::Live>();
        if (time && time != stamp && readTextFile(path, text) && reflive::read(text, *read)) {
            stamp = time;
            current = std::move(read);
        }
    }
    if (!current || !reflive::fresh(*current, static_cast<long long>(std::time(nullptr)))) return nullptr;
    return current;
}

Live& onlineFile() {
    static Live l;  // the game's thread alone (the window, the minimap)
    return l;
}

std::shared_ptr<const reflive::Online> online() {
    Live& l = onlineFile();
    const ULONGLONG now = GetTickCount64();
    if (l.lookedAt == 0 || now - l.lookedAt >= kLookEveryMs) {
        l.lookedAt = now;
        const std::string path = layout::join(gameDir(), layout::kReferenceOnline);
        const unsigned long long stamp = writeTime(path);
        std::string text;
        auto read = std::make_shared<reflive::Online>();
        if (stamp && stamp != l.stamp && readTextFile(path, text) && reflive::read(text, *read)) {
            l.stamp = stamp;
            l.current = std::move(read);
        }
    }
    if (!l.current || !reflive::fresh(*l.current, static_cast<long long>(std::time(nullptr)))) return nullptr;
    return l.current;
}

std::shared_ptr<const refnow::File> now() {
    static std::shared_ptr<const refnow::File> current;  // the game's thread alone (the login screen)
    static unsigned long long stamp = 0;
    static ULONGLONG lookedAt = 0;
    const ULONGLONG tick = GetTickCount64();
    if (lookedAt == 0 || tick - lookedAt >= (current ? kLookEveryMs : 2000)) {  // the login comes seconds after
        lookedAt = tick;
        const std::string path = layout::join(gameDir(), layout::kReferenceNow);
        const unsigned long long time = writeTime(path);
        std::string text;
        auto read = std::make_shared<refnow::File>();
        if (time && time != stamp && readTextFile(path, text) && refnow::read(text, *read)) {
            stamp = time;
            current = std::move(read);
        }
    }
    if (!current || !refnow::fresh(*current, static_cast<long long>(std::time(nullptr)))) return nullptr;
    return current;
}

long long onlineSeen() {
    online();  // read again when due
    const Live& l = onlineFile();
    return l.current ? l.current->at : 0;
}

std::shared_ptr<const World> world() {
    WorldMaker& m = worldMaker();
    EnterCriticalSection(&m.lock);
    const ULONGLONG now = GetTickCount64();
    if (!m.busy && (m.lookedAt == 0 || now - m.lookedAt >= kLookEveryMs)) {
        m.lookedAt = now;
        const unsigned long long stamp = writeTime(layout::join(gameDir(), layout::kReferenceWorld));
        if (stamp && stamp != m.stamp) {
            const HANDLE t = win::startThread("reference world map", &makeWorld);
            if (t) {
                m.stamp = stamp;
                m.busy = true;
                CloseHandle(t);
            }
        }
    }
    std::shared_ptr<const World> current = m.current;
    LeaveCriticalSection(&m.lock);
    return current;
}

std::shared_ptr<const refindex::Index> index() {
    Loader& l = loader();
    EnterCriticalSection(&l.lock);
    const ULONGLONG now = GetTickCount64();
    if (!l.busy && (l.lookedAt == 0 || now - l.lookedAt >= kLookEveryMs)) {
        l.lookedAt = now;
        const unsigned long long packTime = writeTime(layout::join(gameDir(), layout::kReferenceManifest));
        // 3.0.11-beta.16: and the quests' manifest - either changed, the whole read again
        const unsigned long long stamp =
            packTime ? packTime + writeTime(layout::join(gameDir(), layout::kReferenceQuests)) : 0;
        if (!stamp && !l.toldNone) {
            l.toldNone = true;
            LOG_INFO("reference: none here yet (%s) - the game's watcher fetches it with the new minimap on",
                     layout::kReferenceManifest);
        }
        if (stamp && stamp != l.stamp) {
            const HANDLE t = win::startThread("reference pack", &readPack);
            if (t) {
                l.stamp = stamp;
                l.busy = true;
                CloseHandle(t);
            }
        }
    }
    std::shared_ptr<const refindex::Index> current = l.current;
    LeaveCriticalSection(&l.lock);
    return current;
}

bool none() {
    Loader& l = loader();
    EnterCriticalSection(&l.lock);
    const bool nothing = l.lookedAt != 0 && !l.busy && !l.current;
    LeaveCriticalSection(&l.lock);
    return nothing;
}

}  // namespace uagfx::win::reference
