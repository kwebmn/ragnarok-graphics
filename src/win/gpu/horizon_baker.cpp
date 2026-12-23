#include "win/gpu/horizon_baker.hpp"

#include <algorithm>
#include <cstdio>
#include <functional>

#include "core/horizon.hpp"
#include "core/layout.hpp"
#include "core/real_horizon.hpp"
#include "core/real_horizon_bake.hpp"
#include "core/real_horizon_cache.hpp"
#include "core/real_horizon_twin.hpp"
#include "core/region_look.hpp"
#include "core/world_map.hpp"
#include "win/game_files.hpp"
#include "win/log.hpp"
#include "win/paths.hpp"

namespace uagfx::gpu {
namespace {

constexpr int kCacheMaps = 64;  // the strips kept on disk; the oldest go past it

uint64_t fnv(const std::string& s) {
    uint64_t h = 1469598103934665603ull;
    for (unsigned char c : s) h = (h ^ c) * 1099511628211ull;
    return h;
}

// Of what the 3D shows where it ends, for the keys (none: nothing)
std::string endText(const std::vector<uint8_t>& end) {
    if (end.empty()) return "";
    char s[32];
    std::snprintf(s, sizeof s, " end %016llx",
                  static_cast<unsigned long long>(fnv(std::string(end.begin(), end.end()))));
    return s;
}

// The bake's own helpers, below the normal priority (the renderer's - parallelChunks - are left to its frames): a
// round runs body(0 .. count - 1), the caller taking its share too (MinGW here has no std::thread)
class Helpers {
public:
    explicit Helpers(int n) {
        go_ = CreateSemaphoreA(nullptr, 0, 64, nullptr);
        done_ = CreateEventA(nullptr, TRUE, FALSE, nullptr);
        if (!go_ || !done_) return;
        for (int k = 0; k < n; ++k)
            if (HANDLE t = CreateThread(nullptr, 0, &main, this, 0, nullptr)) {
                SetThreadPriority(t, THREAD_PRIORITY_BELOW_NORMAL);
                threads_.push_back(t);
            }
    }
    ~Helpers() {
        quit_ = 1;
        if (!threads_.empty()) ReleaseSemaphore(go_, LONG(threads_.size()), nullptr);
        for (HANDLE t : threads_) {
            WaitForSingleObject(t, INFINITE);
            CloseHandle(t);
        }
        if (go_) CloseHandle(go_);
        if (done_) CloseHandle(done_);
    }
    Helpers(const Helpers&) = delete;
    Helpers& operator=(const Helpers&) = delete;
    int count() const { return int(threads_.size()); }
    void run(size_t count, const std::function<void(size_t)>& body) {
        body_ = &body;
        count_ = count;
        next_ = 0;
        const LONG helpers = count >= 2 ? LONG(threads_.size()) : 0;
        if (helpers > 0) {
            busy_ = helpers;
            ResetEvent(done_);
            ReleaseSemaphore(go_, helpers, nullptr);
        }
        jobs();
        if (helpers > 0) WaitForSingleObject(done_, INFINITE);
    }

private:
    static DWORD WINAPI main(void* self) {
        Helpers& h = *static_cast<Helpers*>(self);
        for (;;) {
            WaitForSingleObject(h.go_, INFINITE);
            if (h.quit_) return 0;
            h.jobs();
            if (InterlockedDecrement(&h.busy_) == 0) SetEvent(h.done_);
        }
    }
    void jobs() {
        for (;;) {
            const LONG n = InterlockedIncrement(&next_) - 1;
            if (n < 0 || size_t(n) >= count_) return;
            (*body_)(size_t(n));
        }
    }
    std::vector<HANDLE> threads_;
    HANDLE go_ = nullptr, done_ = nullptr;
    const std::function<void(size_t)>* body_ = nullptr;
    size_t count_ = 0;
    volatile LONG next_ = 0, busy_ = 0, quit_ = 0;
};

std::string folderOf(const std::string& gameDir) { return layout::join(gameDir, layout::kCache) + "\\horizon"; }

// A map's own files' sizes: another after a patch, the bake again (the cache key)
std::string stampOf(win::gamefiles::Reader& files, const std::string& map) {
    uint64_t gnd = 0, rsw = 0;
    files.sizeOf("data\\" + map + ".gnd", gnd);
    files.sizeOf("data\\" + map + ".rsw", rsw);
    char s[64];
    std::snprintf(s, sizeof s, " %llu %llu", static_cast<unsigned long long>(gnd),
                  static_cast<unsigned long long>(rsw));
    return map + s;
}

bool cached(const std::string& path, const std::string& key, realhz::Strip& out) {
    std::vector<uint8_t> bytes;
    return win::gamefiles::readWhole(path, bytes) && realhz::decode(std::string(bytes.begin(), bytes.end()), key, out);
}

// Kept for the next visit; past kCacheMaps strips the oldest go
bool keep(const std::string& gameDir, const std::string& path, const std::string& key, const realhz::Strip& s) {
    const std::string folder = folderOf(gameDir);
    CreateDirectoryA(folder.c_str(), nullptr);
    const bool ok = win::writeFileAtomic(path, realhz::encode(key, s));
    struct File {
        std::string name;
        FILETIME at;
    };
    std::vector<File> files;
    WIN32_FIND_DATAA f{};
    const HANDLE find = FindFirstFileA((folder + "\\*.hz").c_str(), &f);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            files.push_back({f.cFileName, f.ftLastWriteTime});
        } while (FindNextFileA(find, &f));
        FindClose(find);
    }
    if (int(files.size()) > kCacheMaps) {
        std::sort(files.begin(), files.end(),
                  [](const File& a, const File& b) { return CompareFileTime(&a.at, &b.at) < 0; });
        for (size_t i = 0; i + size_t(kCacheMaps) < files.size(); ++i)
            DeleteFileA((folder + "\\" + files[i].name).c_str());
    }
    return ok;
}

}  // namespace

bool HorizonBaker::Ask::operator==(const Ask& o) const {
    return map == o.map && gameDir == o.gameDir && region == o.region && k == o.k && w == o.w && h == o.h &&
           mapRadius == o.mapRadius && axisX == o.axisX && axisZ == o.axisZ && nearCut == o.nearCut &&
           worldSea == o.worldSea && end == o.end;
}

std::string HorizonBaker::Ask::text() const {
    char s[96];
    std::snprintf(s, sizeof s, " %.2f %dx%d %.0f %d %d %.0f", double(k), w, h, double(mapRadius), axisX, axisZ,
                  double(nearCut));
    return map + " " + region + s + (worldSea ? "" : " land") + endText(end);
}

HorizonBaker::Ask horizonAsk(const std::string& map, const std::string& gameDir, int farLandmarks, bool worldSea,
                             const horizon::Level& level, const ground_heights::Ground& g, const map::Axes& axes,
                             const rsw::World* world, float nearCut, const std::vector<uint8_t>* end) {
    HorizonBaker::Ask a;
    a.map = map;
    a.gameDir = gameDir;
    // 3.0.24-beta.156 (R-GHNBP2, malangdo): a map in the sea - its outline mostly under its water - the open ocean
    const bool seaRound = world && world->waterKnown &&
                          ground_heights::rimUnderWater(g, world->waterLevel) >= horizon::kOceanRim;
    a.region = horizon::climateRegion(map, region_look::of(map, 100).region, seaRound);  // 3.0.22-beta.17
    a.k = float(std::clamp(farLandmarks, 1, 4));
    a.w = level.width, a.h = level.height;
    a.mapRadius = 0.5f * float(std::max(g.width, g.height)) * g.zoom;
    a.axisX = axes.known() ? axes.x : 1;
    a.axisZ = axes.known() ? axes.z : 1;
    a.nearCut = std::max(0.0f, nearCut);
    a.worldSea = worldSea;
    if (end && a.nearCut > 0.0f) a.end = *end;
    return a;
}

struct HorizonBaker::Shared {
    CRITICAL_SECTION lock;
    HANDLE wake = nullptr;
    bool stop = false;
    Ask wanted;
    volatile LONG serial = 0;  // the asks so far
    Result result;
    LONG resultSerial = -1;
    bool fresh = false;
};

HorizonBaker::HorizonBaker() : shared_(std::make_unique<Shared>()) {
    InitializeCriticalSection(&shared_->lock);
    shared_->wake = CreateEventA(nullptr, FALSE, FALSE, nullptr);
    thread_ = shared_->wake ? CreateThread(nullptr, 0, &threadMain, this, 0, nullptr) : nullptr;
    if (!thread_) LOG_ERROR("horizon: no thread for its bake - the far land stays away");
}

HorizonBaker::~HorizonBaker() {
    if (thread_) {
        EnterCriticalSection(&shared_->lock);
        shared_->stop = true;
        InterlockedIncrement(&shared_->serial);  // a bake under way stops between neighbours
        LeaveCriticalSection(&shared_->lock);
        SetEvent(shared_->wake);
        WaitForSingleObject(thread_, INFINITE);
        CloseHandle(thread_);
    }
    if (shared_->wake) CloseHandle(shared_->wake);
    DeleteCriticalSection(&shared_->lock);
}

void HorizonBaker::ask(const Ask& a) {
    if (!thread_ || (asked_ && a == last_)) return;
    last_ = a;
    asked_ = true;
    EnterCriticalSection(&shared_->lock);
    shared_->wanted = a;
    InterlockedIncrement(&shared_->serial);
    shared_->fresh = false;
    LeaveCriticalSection(&shared_->lock);
    SetEvent(shared_->wake);
}

bool HorizonBaker::take(Result& out) {
    EnterCriticalSection(&shared_->lock);
    const bool got = shared_->fresh && shared_->resultSerial == shared_->serial;
    if (got) {
        out = std::move(shared_->result);
        shared_->result = Result{};
        shared_->fresh = false;
    }
    LeaveCriticalSection(&shared_->lock);
    return got;
}

DWORD WINAPI HorizonBaker::threadMain(void* self) {
    static_cast<HorizonBaker*>(self)->loop();
    return 0;
}

void HorizonBaker::loop() {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    std::unique_ptr<Helpers> helpers;  // made at the first bake (a renderer not drawing the 3D view makes none)
    realhz::ParallelFor run;
    std::unique_ptr<win::gamefiles::Reader> files;
    std::string filesOf;
    LONG done = 0;
    for (;;) {
        WaitForSingleObject(shared_->wake, INFINITE);
        EnterCriticalSection(&shared_->lock);
        const bool stop = shared_->stop;
        const Ask a = shared_->wanted;
        const LONG serial = shared_->serial;
        LeaveCriticalSection(&shared_->lock);
        if (stop) return;
        if (serial == done || a.map.empty() || a.gameDir.empty() || a.w <= 0 || a.h <= 0) continue;
        done = serial;
        if (!helpers) {
            SYSTEM_INFO si{};
            GetSystemInfo(&si);
            // half the processor's threads (this one among them), eight at most: ~1 s on a desktop, room kept for
            // the game and the renderer
            helpers = std::make_unique<Helpers>(std::clamp(int(si.dwNumberOfProcessors) / 2 - 1, 0, 7));
            if (helpers->count() > 0)
                run = [h = helpers.get()](size_t count, const std::function<void(size_t)>& body) {
                    h->run(count, body);
                };
            LOG_INFO("horizon: its bake on %d thread(s) (%lu of the processor's)", helpers->count() + 1,
                     static_cast<unsigned long>(si.dwNumberOfProcessors));
        }
        if (!files || filesOf != a.gameDir) {
            files = std::make_unique<win::gamefiles::Reader>(a.gameDir);
            filesOf = a.gameDir;
        }
        const auto another = [this, serial] { return shared_->serial != serial; };  // another ask, or the end
        const ULONGLONG t0 = GetTickCount64();
        realhz::Strip strip;
        bool real = false;
        // the world sheet (the site's, kept by the app) and this map's neighbours on it
        std::vector<uint8_t> sheetBytes;
        worldmap::Sheet sheet;
        const std::string sheetText =
            win::gamefiles::readWhole(layout::join(a.gameDir, layout::kReferenceWorld), sheetBytes)
                ? std::string(sheetBytes.begin(), sheetBytes.end())
                : std::string();
        const bool onSheet = !sheetText.empty() && worldmap::parse(sheetText, sheet);
        const std::vector<realhz::Neighbour> ns =
            onSheet ? realhz::neighbours(sheet, a.map) : std::vector<realhz::Neighbour>{};
        const std::string path = folderOf(a.gameDir) + "\\" + a.map + ".hz";
        if (!ns.empty()) {
            std::vector<std::string> stamps{stampOf(*files, a.map)};
            if (a.nearCut > 0.0f) stamps.push_back("near " + std::to_string(int(a.nearCut)));  // 3.0.24-beta.61
            if (!a.worldSea) stamps.push_back("no world sea");  // 3.0.27-beta.48
            if (!a.end.empty()) stamps.push_back(endText(a.end));  // 3.0.27-beta.58
            for (const realhz::Neighbour& n : ns) stamps.push_back(stampOf(*files, n.map));
            const std::string key = realhz::cacheKey(realhz::kBakeVersion, a.k, fnv(sheetText), stamps, a.w, a.h);
            if (cached(path, key, strip)) {
                real = true;
                LOG_INFO("horizon: %s - its %d neighbours from the cache (%llu ms)", a.map.c_str(), int(ns.size()),
                         static_cast<unsigned long long>(GetTickCount64() - t0));
            } else {
                realhz::BakeAsk b;
                b.map = a.map;
                b.k = a.k;
                b.w = a.w, b.h = a.h;
                b.haze = horizon::climateOf(a.region).haze;
                b.nearCut = a.nearCut;
                b.worldSea = a.worldSea;
                b.end = a.end;
                const realhz::ReadFile read = [&files](const std::string& e, std::vector<uint8_t>& out) {
                    return files->read(e, out);
                };
                realhz::BakeStats st;
                if (realhz::bake(sheet, b, read, another, run, strip, st)) {
                    real = true;
                    const bool kept = keep(a.gameDir, path, key, strip);
                    LOG_INFO("horizon: %s - %d neighbours (%d read), read %.0f ms, built %.0f ms, drawn %.0f ms, "
                             "%.0f ms in all (%dx%d, K %.1f)%s",
                             a.map.c_str(), st.neighbours, st.read, st.readMs, st.buildMs, st.drawMs, st.wallMs, a.w,
                             a.h, double(a.k), kept ? ", cached" : ", not cached");
                } else if (st.stopped) {
                    LOG_INFO("horizon: %s - its bake left for another map", a.map.c_str());
                    continue;
                } else {
                    LOG_INFO("horizon: %s - none of its %d neighbours read (%.0f ms): its climate", a.map.c_str(),
                             st.neighbours, st.wallMs);
                }
            }
        }
        if (!real) {  // off the sheet: the climate's invented land, at the weak cards' size (cached too)
            const horizon::Level lv = horizon::levelForCard(1);
            // 3.0.24-beta.156 (R-GHNBP2): marched kClimateSteps (the weak level's 64 floated the far peaks) - the
            // steps in the key, the strips of 64 baked anew
            char radius[48];
            std::snprintf(radius, sizeof radius, " %.0f, %d steps", double(a.mapRadius), horizon::kClimateSteps);
            const std::string key = realhz::cacheKey(realhz::kBakeVersion, 0.0f, fnv(a.region),
                                                     {"climate " + a.region + radius}, lv.width, lv.height);
            const ULONGLONG c0 = GetTickCount64();
            if (cached(path, key, strip)) {
                LOG_INFO("horizon: %s - the %s climate from the cache (%llu ms)", a.map.c_str(),
                         a.region.empty() ? "default" : a.region.c_str(),
                         static_cast<unsigned long long>(GetTickCount64() - c0));
            } else {
                realhz::begin(strip, lv.width, lv.height);
                realhz::proceduralStrip(strip, horizon::climateOf(a.region), a.mapRadius, horizon::kClimateSteps,
                                        run);
                if (another()) continue;
                keep(a.gameDir, path, key, strip);
                LOG_INFO("horizon: %s - the %s climate on the CPU (%llu ms, %dx%d)", a.map.c_str(),
                         a.region.empty() ? "default" : a.region.c_str(),
                         static_cast<unsigned long long>(GetTickCount64() - c0), lv.width, lv.height);
            }
        }
        realhz::mirror(strip, a.axisX, a.axisZ);
        Result r;
        r.ask = a;
        r.w = strip.w, r.h = strip.h;
        r.land = std::move(strip.land);
        r.light = std::move(strip.light);
        r.real = real;
        EnterCriticalSection(&shared_->lock);
        if (serial == shared_->serial) {
            shared_->result = std::move(r);
            shared_->resultSerial = serial;
            shared_->fresh = true;
        }
        LeaveCriticalSection(&shared_->lock);
    }
}

}  // namespace uagfx::gpu
