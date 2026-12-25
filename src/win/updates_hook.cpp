#include "win/updates_hook.hpp"

#include <windows.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <vector>

#include "core/config.hpp"
#include "core/game_weather.hpp"
#include "core/grf/grf.hpp"
#include "core/holiday.hpp"
#include "core/holiday_tree.hpp"
#include "core/layout.hpp"
#include "core/read_ahead.hpp"
#include "core/server_item_names.hpp"
#include "core/updates.hpp"
#include "core/updates_exe.hpp"
#include "win/damage_numbers.hpp"
#include "win/entry_hook.hpp"
#include "win/game_files.hpp"
#include "win/log.hpp"
#include "win/paths.hpp"

namespace uagfx::win {
namespace {

using GetDataFn = void*(__attribute__((thiscall))*)(void* self, const char* name, uint32_t* size);
using HasFileFn = bool(__attribute__((thiscall))*)(void* self, const char* name);
using ExistsFn = bool(__cdecl*)(const char* name);

uintptr_t g_getData = 0, g_hasFile = 0, g_exists = 0;  // the game's own, through their trampolines
CRITICAL_SECTION g_lock;
// 3.0.18-beta.251 (R-NGSWJM, core/updates.hpp HookPlan): the game's archive reads one at a time - its map loader
// thread and the game's thread (a castle's 3D models) each moved the archive's one window under the other's inflate
CRITICAL_SECTION g_turn;
bool g_inTurn = false;     // g_turn made (the game's GetData known)
bool g_updates = false;    // the folder's GRFs mounted over the game's
bool g_lookups = false;    // 3.0.24-beta.147: the game's CFileMgr::IsExist as this build has it (its first bytes known)
volatile LONG g_waits = 0;  // the reads that waited for another thread's
std::string g_dir;
std::vector<std::string> g_files;  // updates\'s GRFs, the later first
std::vector<std::unique_ptr<grf::Archive>> g_archives;
updates::Index g_index;
bool g_opened = false;
std::vector<std::string> g_lines;  // for the log, which opens at the driver's start

void say(const std::string& line) {
    g_lines.push_back(line);
    LOG_INFO("%s", line.c_str());  // the log open by now: there; else at the driver's start
}

// The archives, at the first lookup (the driver's load is in the loader's lock); under g_lock
void openOnce() {
    if (g_opened) return;
    g_opened = true;
    std::string mounted;
    for (const std::string& file : g_files) {
        auto a = std::make_unique<grf::Archive>();
        std::string why;
        if (!a->openToRead(layout::join(layout::join(g_dir, updates::kFolder), file), why)) {
            say("updates: " + file + " not mounted (" + why + ")");
            continue;
        }
        g_index.add(int(g_archives.size()), a->names());
        mounted += (mounted.empty() ? "" : ", ") + file + " (" + std::to_string(a->count()) + " files)";
        g_archives.push_back(std::move(a));
    }
    if (!mounted.empty()) say("updates: over the game's archives, the later first - " + mounted);
}

const updates::Hit* hitOf(const char* name) {  // under g_lock
    openOnce();
    return name ? g_index.find(name) : nullptr;
}

void* readUncounted(GetDataFn fn, void* self, const char* name, uint32_t* size);

// 3.0.19-beta.51 (core/frame_pace): the reads on the thread that presents (the game's), a frame - only that thread
// touches them; the thread's id read by the others too
std::atomic<DWORD> g_paceThread{0};
uint32_t g_paceReads = 0;
double g_paceReadMs = 0.0;
std::string g_paceSlowest;
double g_paceSlowestMs = 0.0;
std::vector<std::string> g_slowReads;  // 3.0.22-beta.2: the slow ones' names (core/read_ahead), the same thread's

double qpcMs() {
    static const double perMs = [] {
        LARGE_INTEGER hz{};
        QueryPerformanceFrequency(&hz);
        return hz.QuadPart > 0 ? double(hz.QuadPart) / 1000.0 : 0.0;
    }();
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    return perMs > 0.0 ? double(now.QuadPart) / perMs : 0.0;
}

void* readInTurn(GetDataFn fn, void* self, const char* name, uint32_t* size) {
    if (GetCurrentThreadId() != g_paceThread.load(std::memory_order_relaxed))
        return readUncounted(fn, self, name, size);
    const double from = qpcMs();
    void* const data = readUncounted(fn, self, name, size);
    const double ms = qpcMs() - from;
    ++g_paceReads;
    g_paceReadMs += ms;
    if (readahead::slow(ms) && name && g_slowReads.size() < 64) g_slowReads.emplace_back(name);
    if (ms > g_paceSlowestMs) {
        g_paceSlowestMs = ms;
        g_paceSlowest = name ? name : "?";
    }
    return data;
}

// 3.0.18-beta.251: the game's own GetData (`fn`: its trampoline when hooked) with no other thread reading its
// archives meanwhile - its whole read (the window mapped, the entry deciphered and inflated into its copy) one at a
// time. Nothing else is taken inside (no resource lock, no driver's wait): its map loader thread may hold the game's
// resource lock while it waits here, never the other way round. A wait told in the log (core/updates tellWait).
void* readUncounted(GetDataFn fn, void* self, const char* name, uint32_t* size) {
    if (!g_inTurn) return fn(self, name, size);
    if (!TryEnterCriticalSection(&g_turn)) {
        LARGE_INTEGER a{}, b{}, hz{};
        QueryPerformanceCounter(&a);
        EnterCriticalSection(&g_turn);
        QueryPerformanceCounter(&b);
        QueryPerformanceFrequency(&hz);
        const unsigned n = unsigned(InterlockedIncrement(&g_waits));
        const double ms = hz.QuadPart > 0 ? double(b.QuadPart - a.QuadPart) * 1000.0 / double(hz.QuadPart) : 0.0;
        if (updates::tellWait(n))
            LOG_INFO("files: %s waited %.2f ms for another thread's read of the game's archives (thread %lu; %u "
                     "reads waited so far) - read in turn, as a castle's 3D models beside the map's loader",
                     name ? name : "?", ms, GetCurrentThreadId(), n);
    }
    void* const data = fn(self, name, size);
    LeaveCriticalSection(&g_turn);
    return data;
}

// 3.0.19-beta.1 (the testers: the old client - «CPaletteRes :: Cannot find File : palette\몸\프리스트_남_4.pal», then
// uaRO_New.exe at 0x417B94 on every account's character select: the game draws the sprite through the palette it did
// not find): a dye's palette none of the game's archives has - the sprite's own palette in its place (the sprite's own
// colours, as the game draws such a dye in the world), a copy as the game's own makes it; null: no such sprite either
void* paletteStandIn(void* self, const char* name, uint32_t* size) {
    const std::string sprite = updates::paletteSprite(name);
    if (sprite.empty()) return nullptr;
    uint32_t got = 0;
    void* const spr = readInTurn(reinterpret_cast<GetDataFn>(g_getData), self, sprite.c_str(), &got);
    if (!spr) return nullptr;
    std::vector<uint8_t> palette;
    const bool has =
        updates::spritePalette(std::vector<uint8_t>(static_cast<uint8_t*>(spr), static_cast<uint8_t*>(spr) + got),
                               palette);
    VirtualFree(spr, 0, MEM_RELEASE);  // as the game's own FUN_0050d080
    void* const copy = has ? VirtualAlloc(nullptr, palette.size() + 8, MEM_COMMIT, PAGE_READWRITE) : nullptr;
    if (!copy) return nullptr;
    std::memcpy(copy, palette.data(), palette.size());
    if (size) *size = uint32_t(palette.size());
    static volatile LONG told = 0;
    if (InterlockedIncrement(&told) <= 20)
        LOG_INFO("files: %s is in none of the client's archives - its sprite's own palette (%s) in its place (the "
                 "game would crash drawing it: its Palettes.grf misses that dye)",
                 name, sprite.c_str());
    return copy;
}

// 3.0.27-beta.40 (R-PE3AWJ: «ResourceError : Can't find file izlude.rsw» three times, then the crash on the world it
// had not loaded - while the driver read the same map from the same data.grf): a file the game's own read did not
// give, read by the driver's reader of the client's archives (the loose files, updates\, DATA.INI's) - a copy as the
// game's own makes it, the reason told with the game's address space; the names that reader has not either asked
// once (core/updates Misses). Not for the driver's own reads (readGameFile: their callers read the archives then).
CRITICAL_SECTION g_ours;
bool g_oursMade = false;
thread_local bool t_driversRead = false;

// The game's free address space and its largest piece, in MB
void freeRoom(uint32_t& freeMb, uint32_t& largestMb) {
    uint64_t free = 0, largest = 0;
    MEMORY_BASIC_INFORMATION m{};
    for (uintptr_t at = 0x10000; VirtualQuery(reinterpret_cast<const void*>(at), &m, sizeof m) == sizeof m;) {
        if (m.State == MEM_FREE) {
            free += m.RegionSize;
            if (m.RegionSize > largest) largest = m.RegionSize;
        }
        const uintptr_t next = reinterpret_cast<uintptr_t>(m.BaseAddress) + m.RegionSize;
        if (next <= at) break;
        at = next;
    }
    freeMb = uint32_t(free >> 20);
    largestMb = uint32_t(largest >> 20);
}

void* oursInstead(const char* name, uint32_t* size) {
    if (!g_oursMade || !name || !*name || t_driversRead) return nullptr;
    static gamefiles::Reader* reader = nullptr;  // made at the first use, under g_ours
    static updates::Misses misses;
    std::vector<uint8_t> bytes;
    std::string from;
    bool found = false;
    EnterCriticalSection(&g_ours);
    try {
        if (!misses.known(name)) {
            if (!reader) reader = new gamefiles::Reader(g_dir);
            found = reader->read(name, bytes, &from);
            if (!found) misses.add(name);
        }
    } catch (const std::bad_alloc&) {
        found = false;
    }
    LeaveCriticalSection(&g_ours);
    if (!found) return nullptr;
    void* const copy = VirtualAlloc(nullptr, bytes.size() + 8, MEM_COMMIT, PAGE_READWRITE);
    static volatile LONG told = 0;
    if (InterlockedIncrement(&told) <= 20) {
        uint32_t freeMb = 0, largestMb = 0;
        freeRoom(freeMb, largestMb);
        LOG_INFO("files: the game could not read %s - %s (%u bytes, %s); the game's address space then %u MB free, "
                 "the largest piece %u MB",
                 name, copy ? "the driver's copy given in its place" : "the driver's copy could not be made either",
                 unsigned(bytes.size()), from.empty() ? "?" : from.c_str(), freeMb, largestMb);
    }
    if (!copy) return nullptr;
    if (!bytes.empty()) std::memcpy(copy, bytes.data(), bytes.size());
    if (size) *size = uint32_t(bytes.size());
    return copy;
}

bool __attribute__((thiscall)) hasFile(void* self, const char* name);

// 3.0.24-beta.147 (the owner's «да» 5.12 to the builder's server-items.grf): whether the game finds a file - updates\'s
// GRFs, its archives, its folder - by its own CFileMgr::IsExist (the hooked one when the updates are mounted); no way
// to ask (another build): an empty function, the HD client's own pictures alone
serveritems::Has gameLookup(void* self) {
    if (!self || !g_lookups) return {};
    return [self](const std::string& path) {
        return g_hasFile ? hasFile(self, path.c_str())
                         : reinterpret_cast<HasFileFn>(uintptr_t(updates_exe::kHasFile))(self, path.c_str());
    };
}

// 3.0.24-beta.137 (the owner 5.12: the server's items the client has no name for - «You got (1).»): the item name and
// description tables with a line for each of the server's items they lack (core/server_item_names) - a copy as the
// game's own makes one, the read one freed as the game frees it; the game's and the driver's readers alike. 3.0.24-
// beta.147: a picture's line (and a card's illustration) only where the game finds its files. 3.0.27-beta.65
// (R-PSGMNH): the table's own descriptions and slots' counts that are not so on the server put right
void* withServerItems(void* self, const char* name, void* data, uint32_t* size) {
    const serveritems::Table t = serveritems::tableOf(name);
    if (t == serveritems::Table::None || !size) return data;
    size_t added = 0, missing = 0, righted = 0;
    std::string text;
    try {
        text = serveritems::completed(t, std::string(static_cast<const char*>(data), *size), &added, gameLookup(self),
                                      &missing, &righted);
    } catch (const std::bad_alloc&) {
        return data;
    }
    using T = serveritems::Table;  // 3.0.24-beta.149: the descriptions and the slots by their own words
    const char* const what = t == T::Names || t == T::UnidentifiedNames                ? "names"
                             : t == T::Descriptions || t == T::UnidentifiedDescriptions ? "descriptions"
                             : t == T::SlotCounts                                       ? "slots"
                             : t == T::CardIllustrations                                ? "card illustrations"
                                                                                        : "pictures";
    static volatile LONG told = 0;
    char right[80] = "", left[200] = "";
    if (righted) std::snprintf(right, sizeof right, ", %zu of its own put right", righted);
    if (missing)
        std::snprintf(left, sizeof left, "; %zu left out - their pictures in none of the game's files (updates\\"
                      "2026-12-05-server-items.grf not downloaded yet, or another client)", missing);
    if (!added && !righted) {
        if (missing && InterlockedIncrement(&told) <= 24)
            LOG_INFO("item %s: %s - none of the server's items added%s", what, name, left);
        return data;
    }
    void* const copy = VirtualAlloc(nullptr, text.size() + 8, MEM_COMMIT, PAGE_READWRITE);
    if (!copy) return data;
    std::memcpy(copy, text.data(), text.size());
    VirtualFree(data, 0, MEM_RELEASE);  // as the game's own FUN_0050d080
    *size = uint32_t(text.size());
    if (InterlockedIncrement(&told) <= 24)  // 3.0.24-beta.145: and the pictures' tables, the unidentified names
        LOG_INFO("item %s: %s - %zu of the server's items it had none of added%s, by the server's item list%s", what,
                 name, added, right, left);
    return copy;
}

// 3.0.25-beta.6 (the seasons page's 22; core/holiday_tree.hpp): Prontera's map with Lutie's tree in it - [effects]
// holiday_tree with the seasons on (setHolidayTree, from the effects made), on the holiday's days (holiday) by the
// computer's calendar as the map is read; a copy as withServerItems' (the game's own let go)
// 3.0.25-beta.21 (RO Classic+ 9): the snowmen round it too - [effects] holiday_snowmen, a wish of its own
// 3.0.25-beta.46 (the owner 12.12 «делай 1,4,5,6» - the Christmas ideas' 4): the same tree in five more towns'
// maps - [effects] holiday_town_trees, their own model in its place left out (core/holiday_tree)
std::atomic<bool> g_treeWanted{false}, g_snowmenWanted{false}, g_townTreesWanted{false};
std::atomic<int> g_holiday{holiday::kAuto};

void* withHolidayTree(const char* name, void* data, uint32_t* size) {
    holiday::Decor decor;
    decor.tree = g_treeWanted.load();
    decor.snowmen = g_snowmenWanted.load();
    decor.towns = g_townTreesWanted.load();
    if (!size || (!decor.tree && !decor.snowmen && !decor.towns)) return data;
    const std::string town = holiday::treeTown(name);
    if (town.empty()) return data;
    SYSTEMTIME t{};
    GetLocalTime(&t);
    if (!holiday::on(g_holiday.load(), t.wMonth, t.wDay)) return data;
    std::vector<uint8_t> tree;
    try {
        tree = holiday::withTree(static_cast<const uint8_t*>(data), *size, decor, town);
    } catch (const std::bad_alloc&) {
        return data;
    }
    if (tree.empty()) {
        if (town == "prontera" ? (decor.tree || decor.snowmen) : decor.towns)
            LOG_INFO("holiday: %s is not a map file the tree goes into (another version) - as it is", name);
        return data;
    }
    void* const copy = VirtualAlloc(nullptr, tree.size() + 8, MEM_COMMIT, PAGE_READWRITE);
    if (!copy) return data;
    std::memcpy(copy, tree.data(), tree.size());
    VirtualFree(data, 0, MEM_RELEASE);  // as the game's own FUN_0050d080
    const uint32_t before = *size;  // 3.0.26-beta.27: kept for the log (it said the new size twice)
    *size = uint32_t(tree.size());
    if (town == "prontera")
        LOG_INFO("holiday: %s by the fountain - Lutie's tree's %d models and %d twinkles, the snowmen's %d (3 snowmen, "
                 "7 gifts, 2 Santa porings)",
                 name, decor.tree ? holiday::kTreeModels : 0, decor.tree ? holiday::kTreeTwinkles : 0,
                 decor.snowmen ? holiday::kSnowmenModels : 0);
    else  // 3.0.25-beta.46
        LOG_INFO("holiday: %s - Lutie's tree on its square (%d models, %d twinkles; %d bytes before, %zu now)", name,
                 holiday::kTreeModels, holiday::kTreeTwinkles, int(before), tree.size());
    return copy;
}

// 3.0.25-beta.14 (the owner 9.12 «посмотри на листья в пронте по мсп», «1 делай»; core/game_weather): the client's
// own weather table as the game reads it - data\etcinfo.txt, the game's first file, once at its start - its sakura's
// maps kept for the game's draws (dx7 device7: the sakura in its land's spring alone); the file itself as it is
SRWLOCK g_weatherLock = SRWLOCK_INIT;
std::vector<std::string> g_sakuraMaps;

void noteGameWeather(const char* name, const void* data, uint32_t size) {
    static const char kTable[] = "etcinfo.txt";
    const size_t n = std::strlen(name), t = sizeof kTable - 1;
    if (n < t || _stricmp(name + n - t, kTable) != 0 || (n > t && name[n - t - 1] != '\\' && name[n - t - 1] != '/'))
        return;
    std::vector<std::string> maps;
    std::string list;
    try {
        maps = game_weather::mapsWith(std::string_view(static_cast<const char*>(data), size), "sakura");
        for (const std::string& m : maps) list += (list.empty() ? "" : ", ") + m;
    } catch (const std::bad_alloc&) {
        return;
    }
    AcquireSRWLockExclusive(&g_weatherLock);
    g_sakuraMaps.swap(maps);
    ReleaseSRWLockExclusive(&g_weatherLock);
    LOG_INFO("game weather: the client's own %s - its sakura over %s (shown in their land's spring alone with "
             "[effects] seasons and season_sakura)",
             name, list.empty() ? "no map" : list.c_str());
}

// The game's file from an update: a copy as the game's own makes it (VirtualAlloc, 8 bytes more; it frees it); else
// the game's own, its reads one at a time (3.0.18-beta.251)
void* __attribute__((thiscall)) getData(void* self, const char* name, uint32_t* size) {
    static volatile LONG first = 0;  // 3.0.24-beta.141: the log open from the driver's load - the start's way told
    if (name && InterlockedExchange(&first, 1) == 0) LOG_INFO("start: the game's first file read: %s", name);
    void* copy = nullptr;
    if (g_updates) {
        EnterCriticalSection(&g_lock);
        try {
            if (const updates::Hit* hit = hitOf(name)) {
                std::vector<uint8_t> bytes;
                std::string why;
                if (g_archives[size_t(hit->archive)]->read(hit->name, bytes, why) &&
                    (copy = VirtualAlloc(nullptr, bytes.size() + 8, MEM_COMMIT, PAGE_READWRITE)) != nullptr) {
                    if (!bytes.empty()) std::memcpy(copy, bytes.data(), bytes.size());
                    if (size) *size = uint32_t(bytes.size());
                }
            }
        } catch (const std::bad_alloc&) {
            copy = nullptr;
        }
        LeaveCriticalSection(&g_lock);
    }
    void* data = copy;
    if (!data) {
        data = readInTurn(reinterpret_cast<GetDataFn>(g_getData), self, name, size);
        if (!data && name) data = oursInstead(name, size);  // 3.0.27-beta.40
        if (!data && name) data = paletteStandIn(self, name, size);  // 3.0.19-beta.1
    }
    if (data && name && size) noteGameWeather(name, data, *size);  // 3.0.25-beta.14
    if (data && name) data = withHolidayTree(name, data, size);  // 3.0.25-beta.6
    if (data && name) data = dmgnumwin::withLetter(name, data, size);  // 3.0.27-beta.12 (idea 15): the K
    return data && name ? withServerItems(self, name, data, size) : data;  // 3.0.24-beta.137
}

bool inUpdates(const char* name) {
    if (!g_updates) return false;
    EnterCriticalSection(&g_lock);
    bool found = false;
    try {
        found = hitOf(name) != nullptr;
    } catch (const std::bad_alloc&) {
    }
    LeaveCriticalSection(&g_lock);
    return found;
}

bool __attribute__((thiscall)) hasFile(void* self, const char* name) {
    return inUpdates(name) || reinterpret_cast<HasFileFn>(g_hasFile)(self, name);
}

bool __cdecl fileIsThere(const char* name) {
    return inUpdates(name) || reinterpret_cast<ExistsFn>(g_exists)(name);
}

bool known(uint32_t entry, const uint8_t* expect) {
    uint8_t now[updates_exe::kPrologue] = {};
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(uintptr_t(entry)), now, sizeof now,
                             &got) &&
           got == sizeof now && std::memcmp(now, expect, sizeof now) == 0;
}

}  // namespace

void setHolidayTree(bool tree, bool snowmen, bool townTrees, int holiday) {
    g_holiday.store(holiday);
    g_treeWanted.store(tree);
    g_snowmenWanted.store(snowmen);
    g_townTreesWanted.store(townTrees);  // 3.0.25-beta.46
}

std::vector<std::string> clientSakuraMaps() {
    std::vector<std::string> out;
    AcquireSRWLockShared(&g_weatherLock);
    try {
        out = g_sakuraMaps;
    } catch (const std::bad_alloc&) {
        out.clear();
    }
    ReleaseSRWLockShared(&g_weatherLock);
    return out;
}

void installUpdates() {
    if (!GetModuleHandleA("dinput.dll")) return;  // the game alone (it imports DINPUT.dll), not setup.exe
    InitializeCriticalSection(&g_lock);
    InitializeCriticalSection(&g_turn);
    InitializeCriticalSection(&g_ours);  // 3.0.27-beta.40
    g_oursMade = true;
    std::string text;
    readTextFile(ourFile(layout::File::Ini), text);
    const bool on = parseConfig(text).clientUpdates;
    if (!on) g_lines.push_back("updates: off ([client] updates = 0) - the game's own archives alone");
    g_dir = gameDir();
    if (on) {
        std::vector<std::string> names;
        WIN32_FIND_DATAA f{};
        const std::string pattern = layout::join(layout::join(g_dir, updates::kFolder), "*.grf");
        HANDLE h = FindFirstFileA(pattern.c_str(), &f);
        if (h != INVALID_HANDLE_VALUE) {
            do {
                if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) names.push_back(f.cFileName);
            } while (FindNextFileA(h, &f));
            FindClose(h);
        }
        g_files = updates::lookupOrder(names);
    }
    // 3.0.18-beta.251 (R-NGSWJM): GetData hooked whatever the updates - its reads one at a time
    const bool lookupsKnown = known(updates_exe::kHasFile, updates_exe::kHasFileBytes) &&
                              known(updates_exe::kFileExists, updates_exe::kFileExistsBytes);
    g_lookups = lookupsKnown;  // 3.0.24-beta.147
    const updates::HookPlan plan = updates::hookPlan(known(updates_exe::kGetData, updates_exe::kGetDataBytes), on,
                                                     g_files.size(), lookupsKnown);
    if (!plan.inTurn) {
        g_lines.push_back("files: this build of uaRO.exe keeps its archives elsewhere - its reads not taken in turn"
                          ", no updates mounted");
        return;
    }
    if (!hookEntryBytes(updates_exe::kGetData, updates_exe::kGetDataBytes, updates_exe::kPrologue,
                        reinterpret_cast<const void*>(&getData), g_getData)) {
        g_lines.push_back("files: the game's GetData not hooked - its archives read as it reads them, no updates");
        return;
    }
    g_inTurn = true;
    g_lines.push_back("files: the game's archive reads one at a time (its CFileMgr::GetData hooked) - a castle's 3D "
                      "models on the game's thread and the map's loader thread no longer move each other's window "
                      "of the archive");
    if (!g_files.empty() && !plan.updates) {
        g_lines.push_back("updates: not mounted - this build of uaRO.exe keeps its archives elsewhere");
        return;
    }
    if (!plan.updates) return;  // nothing to put over the game's
    const bool ok = hookEntryBytes(updates_exe::kHasFile, updates_exe::kHasFileBytes, updates_exe::kPrologue,
                                   reinterpret_cast<const void*>(&hasFile), g_hasFile) &&
                    hookEntryBytes(updates_exe::kFileExists, updates_exe::kFileExistsBytes, updates_exe::kPrologue,
                                   reinterpret_cast<const void*>(&fileIsThere), g_exists);
    g_updates = ok;
    char line[160];
    std::snprintf(line, sizeof line, "updates: %u archive(s) in updates\\ %s", unsigned(g_files.size()),
                  ok ? "- mounted at the first lookup" : "- the hooks failed, not mounted");
    g_lines.push_back(line);
}

void logUpdates() {
    for (const std::string& line : g_lines) LOG_INFO("%s", line.c_str());
}

bool readGameFile(const std::string& name, std::string& out) {
    constexpr uintptr_t kFileMgr = 0x74BA18;  // the game's CFileMgr (its pak list at +4, «loose first» at +0xC)
    static const bool knownBuild = known(updates_exe::kGetData, updates_exe::kGetDataBytes);
    void* const self = reinterpret_cast<void*>(kFileMgr);
    uint32_t size = 0;
    void* data = nullptr;
    if (!g_getData && !knownBuild) return false;
    // 3.0.18-beta.145 (the tester's crashes in cps.dll right after a map's start, R-MUC6HW, R-7FSHCZ: the game's
    // thread then stuck at 0x513220): the game reads its files under its resource manager's lock (g_resMgr 0x74BAD8,
    // its critical section at +0x40, FUN_005131f0) - the map's model loader thread FUN_004ea130 reads while the map
    // starts. Ours took the files beside that lock: two readers in the game's archives at once. Now under it too (once
    // the manager is made: 0x74BB84 bit 0).
    constexpr uintptr_t kResLock = 0x74BB18, kResMade = 0x74BB84;
    const bool made = knownBuild && (*reinterpret_cast<volatile uint32_t*>(kResMade) & 1);
    CRITICAL_SECTION* const lock = made ? reinterpret_cast<CRITICAL_SECTION*>(kResLock) : nullptr;
    // 3.0.18-beta.147 (R-STGQE9: .145's wait froze the game entering comodo - the loader holds the lock and waits for
    // the driver, the driver's frame waited for the lock): never waited - taken now or not at all; not: false, the
    // caller's own reader of the archives (readClientFile) takes the file instead
    if (lock && !TryEnterCriticalSection(lock)) {
        static int told = 0;
        if (told++ < 5)
            LOG_INFO("files: %s read by our own reader - the game's files busy (a map loading)", name.c_str());
        return false;
    }
    t_driversRead = true;  // 3.0.27-beta.40: the caller's own reader takes a file the game's does not give
    if (g_getData) data = getData(self, name.c_str(), &size);  // hooked: the updates, then the game's own in turn
    else data = readInTurn(reinterpret_cast<GetDataFn>(uintptr_t(updates_exe::kGetData)), self, name.c_str(), &size);
    t_driversRead = false;
    if (lock) LeaveCriticalSection(lock);
    if (!data) return false;
    out.assign(static_cast<const char*>(data), size);
    VirtualFree(data, 0, MEM_RELEASE);  // as the game's own FUN_0050d080
    return true;
}

void takeFrameReads(framepace::GameFrame& frame) {
    g_paceThread.store(GetCurrentThreadId(), std::memory_order_relaxed);
    frame.reads = g_paceReads;
    frame.readMs = g_paceReadMs;
    frame.slowest.swap(g_paceSlowest);
    frame.slowestMs = g_paceSlowestMs;
    g_paceReads = 0;
    g_paceReadMs = g_paceSlowestMs = 0.0;
    g_paceSlowest.clear();
}

std::vector<std::string> takeSlowReads() {
    std::vector<std::string> out;
    out.swap(g_slowReads);
    return out;
}

}  // namespace uagfx::win
