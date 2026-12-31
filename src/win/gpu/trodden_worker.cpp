#include "win/gpu/trodden_worker.hpp"

#include <windows.h>

#include "core/ground_way.hpp"
#include "core/map_axes.hpp"
#include "core/outdoors.hpp"
#include "core/snowdrifts.hpp"
#include "core/walk_path.hpp"
#include "win/game_files.hpp"
#include "win/gpu/map_world.hpp"
#include "win/log.hpp"
#include "win/threads.hpp"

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
    // 3.0.27-beta.51: of its cells not green the roads people tread (core trodden paintedRoads: none on a bare land)
    const std::vector<uint8_t> trodden = roads ? trodden::paintedRoads(road, cells, town(map)) : std::vector<uint8_t>{};
    made->mask = trodden::build(cells, warps, trodden);
    made->texels = trodden::texels(made->mask, heights, roads ? road : std::vector<uint8_t>{}, &trodden);
    size_t trod = 0, ofRoads = 0;
    for (uint8_t t : made->mask.tread) trod += t >= 64 ? 1 : 0;
    for (uint8_t r : trodden) ofRoads += r;
    LOG_INFO("trodden paths: %s - %zu warps joined, %zu of its %dx%d cells trodden%s, in %llu ms; %zu cells of painted "
             "roads%s", map.c_str(), warps.size(), trod, heights.w, heights.h,
             roads && ofRoads ? " (its painted roads kept to)" : "",
             static_cast<unsigned long long>(GetTickCount64() - t0), ofRoads,
             !roads ? " (its pictures not known)" : ofRoads ? "" : " (none, or the land itself bare)");
    // 3.0.25-beta.35 (the owner 11.12 on the drifts page): the winter's drifts by the cells one cannot walk on - the
    // walls, the trees, the rocks, the cliffs (core snowdrifts) - the texels' third float, the map's own wind
    const ULONGLONG t1 = GetTickCount64();
    const snowdrifts::Wind wind = snowdrifts::windOf(map);
    const std::vector<float> drifts = snowdrifts::field(heights, made->mask.tread, wind, snowdrifts::seedOf(map));
    made->texels = snowdrifts::texels(made->texels, drifts);
    // 3.0.25-beta.38: a cell's drift its place (core snowdrifts packPlace) - the cells one walks on within a drift's
    // reach of an obstacle's face, those of them by a drift a cell wide or more
    size_t deep = 0, some = 0;
    for (float v : drifts) {
        float d = 0.0f, r = 0.0f;
        snowdrifts::unpackPlace(v, d, r);
        const bool under = r >= 0.02f && d >= 0.0f && d < r;
        some += under ? 1 : 0;
        deep += under && r >= 1.0f ? 1 : 0;
    }
    LOG_INFO("snowdrifts: %s - %zu cells under a drift, %zu by a wide one; its wind toward x %.2f, z %.2f; in %llu ms",
             map.c_str(), some, deep, double(wind.x), double(wind.z),
             static_cast<unsigned long long>(GetTickCount64() - t1));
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
        std::shared_ptr<const TroddenWorker::Made> made;
        win::attempt("trodden paths", [&] {
            if (!s.files) s.files = std::make_unique<win::gamefiles::Reader>(dir);
            made = make(*s.files, map, warps, road);
        });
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
        const HANDLE t = win::startThread("trodden paths", &run, job);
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
    postsPut_ = false;  // 3.0.25-beta.35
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
    if (!made_) {
        std::shared_ptr<const Made> m = take(map_);
        if (!m) return;
        made_ = std::move(m);
        fresh_ = true;
        ++serial_;
    }
    // 3.0.25-beta.35: the posts' heaps once the map's posts are read and its axes known (their feet the file's places)
    if (!postsPut_ && world.driftFeetRead() && world.axes().known()) putPosts(world);
}

void TroddenWorker::putPosts(const MapWorld& world) {
    postsPut_ = true;
    const std::vector<snowdrifts::Foot>& feet = world.driftFeet();
    const int w = made_->mask.w, h = made_->mask.h;
    if (feet.empty() || made_->texels.size() != size_t(w) * size_t(h) * 4) {
        LOG_INFO("snowdrifts: %s - no posts standing on its ground", map_.c_str());
        return;
    }
    const map::Axes axes = world.axes();
    std::vector<snowdrifts::Foot> inCells;
    inCells.reserve(feet.size());
    for (const snowdrifts::Foot& f : feet) {  // the game's world, then its cells (x east, y north; middles at +0.5)
        const map::Point p = map::toWorld(axes, map::Point{f.x, 0.0f, f.z});
        inCells.push_back(snowdrifts::Foot{p.x / trodden::kCellSide + float(w / 2),
                                           p.z / trodden::kCellSide + float(h / 2)});
    }
    std::vector<float> heaps(size_t(w) * size_t(h), 0.0f);
    snowdrifts::addPosts(heaps, w, h, inCells, snowdrifts::windOf(map_));
    auto copy = std::make_shared<Made>(*made_);
    snowdrifts::putPosts(copy->texels, heaps);
    made_ = std::move(copy);
    fresh_ = true;  // the card's again; the cells' own (the grass's, serial_) as they were
    LOG_INFO("snowdrifts: %s - snow heaped round %zu posts' feet", map_.c_str(), feet.size());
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
