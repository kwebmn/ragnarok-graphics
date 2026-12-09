#include "win/gpu/trodden_worker.hpp"

#include <windows.h>

#include "core/ground_way.hpp"
#include "core/walk_path.hpp"
#include "win/game_files.hpp"
#include "win/gpu/map_world.hpp"
#include "win/log.hpp"

namespace uagfx::gpu {

struct TroddenWorker::Shared {
    CRITICAL_SECTION lock;
    std::string gameDir;
    std::string asked;
    std::vector<std::pair<int, int>> warps;
    std::vector<uint8_t> road;
    bool waiting = false, busy = false;
    std::shared_ptr<const Made> done;
    std::unique_ptr<win::gamefiles::Reader> files;  // the thread's alone
    Shared() { InitializeCriticalSection(&lock); }
    ~Shared() { DeleteCriticalSection(&lock); }
};

namespace {

struct Job {
    std::shared_ptr<TroddenWorker::Shared> keep;  // alive as long as the thread
};

std::shared_ptr<const TroddenWorker::Made> make(win::gamefiles::Reader& files, const std::string& map,
                                                const std::vector<std::pair<int, int>>& warps,
                                                const std::vector<uint8_t>& road) {
    const ULONGLONG t0 = GetTickCount64();
    std::vector<uint8_t> bytes;
    groundway::Heights heights;
    if (!files.read("data\\" + map + ".gat", bytes) ||
        !groundway::parseGat(std::string(bytes.begin(), bytes.end()), heights)) {
        LOG_INFO("trodden paths: %s has no .gat to read - none", map.c_str());
        return nullptr;
    }
    walkpath::Cells cells;
    cells.w = heights.w;
    cells.h = heights.h;
    cells.walk.resize(size_t(heights.w) * size_t(heights.h));
    for (int y = 0; y < heights.h; ++y)
        for (int x = 0; x < heights.w; ++x)
            cells.walk[size_t(y) * size_t(heights.w) + size_t(x)] = heights.walkable(x, y) ? 1 : 0;
    auto made = std::make_shared<TroddenWorker::Made>();
    made->map = map;
    const bool roads = road.size() == cells.walk.size();
    made->mask = trodden::build(cells, warps, roads ? road : std::vector<uint8_t>{});
    made->texels = trodden::texels(made->mask, heights, roads ? road : std::vector<uint8_t>{});  // 3.0.25-beta.4
    size_t trod = 0;
    for (uint8_t t : made->mask.tread) trod += t >= 64 ? 1 : 0;
    LOG_INFO("trodden paths: %s - %zu warps joined, %zu of its %dx%d cells trodden%s, in %llu ms", map.c_str(),
             warps.size(), trod, heights.w, heights.h, roads ? " (its painted roads kept to)" : "",
             static_cast<unsigned long long>(GetTickCount64() - t0));
    return made;
}

DWORD WINAPI run(void* param) {
    std::unique_ptr<Job> job(static_cast<Job*>(param));
    TroddenWorker::Shared& s = *job->keep;
    for (;;) {
        EnterCriticalSection(&s.lock);
        if (!s.waiting) {
            s.busy = false;
            LeaveCriticalSection(&s.lock);
            return 0;
        }
        const std::string map = s.asked, dir = s.gameDir;
        const std::vector<std::pair<int, int>> warps = std::move(s.warps);
        const std::vector<uint8_t> road = std::move(s.road);
        s.warps.clear();
        s.road.clear();
        s.waiting = false;
        LeaveCriticalSection(&s.lock);
        if (!s.files) s.files = std::make_unique<win::gamefiles::Reader>(dir);
        std::shared_ptr<const TroddenWorker::Made> made = make(*s.files, map, warps, road);
        EnterCriticalSection(&s.lock);
        s.done = std::move(made);
        LeaveCriticalSection(&s.lock);
    }
}

}  // namespace

TroddenWorker::TroddenWorker() : shared_(std::make_shared<Shared>()) {}

TroddenWorker::~TroddenWorker() = default;

void TroddenWorker::setGameDir(const std::string& dir) {
    EnterCriticalSection(&shared_->lock);
    shared_->gameDir = dir;
    LeaveCriticalSection(&shared_->lock);
}

void TroddenWorker::ask(const std::string& map, std::vector<std::pair<int, int>> warps, std::vector<uint8_t> road) {
    Shared& s = *shared_;
    EnterCriticalSection(&s.lock);
    s.asked = map;
    s.warps = std::move(warps);
    s.road = std::move(road);
    s.waiting = true;
    if (!s.busy) {
        auto* job = new Job{shared_};
        const HANDLE t = CreateThread(nullptr, 0, &run, job, 0, nullptr);
        if (t) {
            s.busy = true;
            SetThreadPriority(t, THREAD_PRIORITY_BELOW_NORMAL);
            CloseHandle(t);
        } else {
            delete job;
            s.waiting = false;
            LOG_INFO("trodden paths: no thread for %s's (%lu)", map.c_str(), GetLastError());
        }
    }
    LeaveCriticalSection(&s.lock);
}

void TroddenWorker::setWarps(const std::string& map, std::vector<std::pair<int, int>> warps) {
    warpsMap_ = map;
    warps_ = std::move(warps);
}

void TroddenWorker::newMap(const std::string& map) {
    map_ = map;
    asked_ = fresh_ = false;
    made_.reset();
    ++serial_;
    since_ = GetTickCount64();
}

void TroddenWorker::poll(bool wanted, const MapWorld& world) {
    if (!wanted || map_.empty() || warpsMap_ != map_) return;
    if (!asked_) {
        const bool roads = world.bareKnown();
        if (!roads && GetTickCount64() - since_ < kRoadsWait) return;
        ask(map_, warps_, roads ? roadsOf(world) : std::vector<uint8_t>{});
        asked_ = true;
        return;
    }
    if (made_) return;
    if (std::shared_ptr<const Made> m = take(map_)) {
        made_ = std::move(m);
        fresh_ = true;
        ++serial_;
    }
}

std::vector<uint8_t> TroddenWorker::roadsOf(const MapWorld& world) {
    const ground_heights::Ground* g = world.ground();
    if (!g || !world.bareKnown()) return {};
    const int w = g->width * 2, h = g->height * 2;  // a .gnd cell is 2 x 2 of the .gat's
    std::vector<uint8_t> road(size_t(w) * size_t(h), 0);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const float wx = (float(x) + 0.5f - float(w / 2)) * trodden::kCellSide;
            const float wz = (float(y) + 0.5f - float(h / 2)) * trodden::kCellSide;
            road[size_t(y) * size_t(w) + size_t(x)] = world.bareAt(wx, wz) ? 1 : 0;
        }
    return road;
}

std::shared_ptr<const TroddenWorker::Made> TroddenWorker::take(const std::string& map) {
    Shared& s = *shared_;
    EnterCriticalSection(&s.lock);
    std::shared_ptr<const Made> out;
    if (s.done && s.done->map == map) out = std::move(s.done);
    s.done.reset();  // another map's: not kept
    LeaveCriticalSection(&s.lock);
    return out;
}

}  // namespace uagfx::gpu
