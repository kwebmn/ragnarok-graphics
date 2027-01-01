#include "win/context.hpp"

#include <cstdio>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "core/debug_views.hpp"
#include "core/map_load.hpp"
#include "core/reference_index.hpp"
#include "core/trodden_paths.hpp"
#include "win/chat_window.hpp"
#include "win/game_camera.hpp"
#include "win/log.hpp"
#include "win/map_start.hpp"
#include "win/model_census.hpp"
#include "win/pick_hook.hpp"
#include "win/picture_draw.hpp"
#include "win/profiler.hpp"
#include "win/qpc.hpp"
#include "win/real_ddraw.hpp"
#include "win/reference_load.hpp"

// The map: a new one told to the renderer, its loading (the pictures drawn meanwhile, its measure), the next one
namespace uagfx::win {
namespace {

// 3.0.2-beta.12: our cps.dll's count of what the game has inflated (files, bytes, microseconds; each wraps at 2^32);
// false with the game's own
bool inflatedSoFar(uint32_t out[3]) {
    using Fn = void(__cdecl*)(unsigned int out[3]);
    static Fn fn = nullptr;
    static bool looked = false;
    if (!looked) {
        looked = true;
        if (HMODULE cps = GetModuleHandleA("cps.dll"))
            fn = reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(cps, "uagfx_inflated")));
    }
    unsigned int now[3] = {};
    if (!fn) return false;
    fn(now);
    for (int i = 0; i < 3; ++i) out[i] = now[i];
    return true;
}

}  // namespace

// The map shown now: told to the renderer (its file, its warps, the next one), its chat field, its loading measured
void Context::followMap(bool waitForVblank) {
    // AI textures: the pack's index notes the maps textures are seen on (making them); 0.25: the map's file - its lamps
    // and the torches the game does not show.
    if ((config.ai.on() && renderer->remote()) || !config.remix)
        if (const std::string map = readGameMap(); map != map_) newMap(map);
    watchNewMapTyping();  // 3.0.17-beta.20, 3.0.18-beta.186
    // 3.0.29-beta.66: by the effects as they are drawn - by the file's own (config.effects) everyone on the automatic
    // set had none of the winter's ways
    if (!map_.empty() && warpsSent_ != map_ && trodden::cellUse(effects()).any()) tellWarps();
    tellNextMap();
    if (mapLightAt_ && GetTickCount64() >= mapLightAt_ && knownGameBuild()) {
        mapLightAt_ = 0;
        tellMapLight();
    }
    if (knownGameBuild()) {  // 3.0.2-beta.12: the world by the game's camera, read for it alone without DLSS
        float seen[12];
        watchMapLoad(readGameMap(), readGameCamera(seen), !waitForVblank || mapStarting());
    }
}

// 3.0.25-beta.3 ([effects] trodden_paths, trodden_grass): the map's warps from the reference once it is read - the
// renderer joins them over the map's .gat into the paths trodden between them; 3.0.25-beta.4: and for the winter's
// roads, paths and 3D grass (the renderer knows the season and the land's winter; the cells tell the map's roads from
// its grass). 3.0.29-beta.66: no reference here - none of them, so that the winter's roads and drifts come all the same
void Context::tellWarps() {
    const std::shared_ptr<const refindex::Index> index = reference::index();
    if (!index && !reference::none()) return;  // being read
    std::vector<std::pair<int, int>> warps;
    if (index)
        if (const auto it = index->maps.find(map_); it != index->maps.end())
            for (const refindex::Warp& w : it->second.warps) warps.emplace_back(w.x, w.y);
    renderer->setMapWarps(map_, warps);
    warpsSent_ = map_;
    LOG_INFO("trodden paths: %s's %zu warps to the renderer%s", map_.c_str(), warps.size(),
             index ? "" : " - not known, no reference here: no paths between them");
}

void Context::newMap(const std::string& map) {
    map_ = map;
    renderer->setMap(map);
    if (!map.empty()) nextMapSent_.clear();  // 3.0.27-beta.69: none expected with a new one
    modelcensus::mapChanged();  // 3.0.20-beta.3: the captured model nodes let go
    if (!map.empty()) LOG_INFO("map: %s", map.c_str());
    // 3.0.23-beta.5 (R-FPT4TT): a debug view on told at each map, with where to turn it off
    if (!map.empty())
        if (const std::string note = debugviews::note(config, language()); !note.empty()) sayOnScreen(utf8Wide(note));
    mapLightAt_ = map.empty() ? 0 : GetTickCount64() + 3000;  // 3.0.18-beta.5: the light the game holds
    // The chat's field empty: the battle mode's letters are the skills' again - watched for the map's first seconds
    mapCameMs_ = map.empty() ? 0 : GetTickCount64();
    typingTold_ = 0;
}

// 3.0.18-beta.5 (the owner: «засветление стен» - the game's walls on in_sphinx1, moc_pryd05 half of the map's light):
// the light uaRO.exe holds for the map (its way 0x74A858, diffuse 0x74A868, all round 0x74A828, as FUN_004e4190 lights
// the ground by them), its environment at 0x7710B8 (the dark byte, the factors after it) and the lightmaps' flag
// 0x6E4BE8 - 3 s into a map, once
void Context::tellMapLight() const {
    float way[3] = {}, diffuse[3] = {}, round[3] = {}, env[10] = {};
    uint8_t dark[2] = {};
    uint32_t lightmaps = 0;
    if (!readGame(0x74A858, way, sizeof way) || !readGame(0x74A868, diffuse, sizeof diffuse) ||
        !readGame(0x74A828, round, sizeof round) || !readGame(0x7710B8, dark, sizeof dark) ||
        !readGame(0x7710C0, env, sizeof env) || !readGame(0x6E4BE8, &lightmaps, sizeof lightmaps))
        return;
    LOG_INFO("map light: %s as the game holds it - way %.3f %.3f %.3f, diffuse %.3f %.3f %.3f, all round %.3f "
             "%.3f %.3f; its environment: dark %u %u, %.3f %.3f %.3f | %.3f %.3f %.3f | %.3f %.3f %.3f | "
             "%.3f; lightmaps %u", map_.c_str(), way[0], way[1], way[2], diffuse[0], diffuse[1], diffuse[2],
             round[0], round[1], round[2], dark[0], dark[1], env[0], env[1], env[2], env[3], env[4], env[5],
             env[6], env[7], env[8], env[9], lightmaps);
}

// 3.0.27-beta.69 (F168): the map the player walks to, told to the renderer when it is another one. While the character
// is not known - a map loading - the last word stands: that is when it is needed
void Context::tellNextMap() {
    const ULONGLONG now = GetTickCount64();
    if (now - nextMapAt_ < 250) return;
    nextMapAt_ = now;
    int x = 0, y = 0, width = 0, height = 0;
    if (map_.empty() || !readPlayerCell(x, y, width, height)) return;
    std::string next;
    if (effects().nextMapAhead && effects().nearMaps) {
        if (doorsOf_ != map_) {
            const std::shared_ptr<const refindex::Index> index = reference::index();
            if (!index) return;  // not read yet
            doors_.clear();
            const auto it = index->maps.find(map_);
            if (it != index->maps.end())
                for (const refindex::Warp& w : it->second.warps) doors_.push_back({w.x, w.y, w.dest});
            doorsOf_ = map_;
        }
        next = nextMap_.at(map_, doors_, x, y);
    }
    if (next == nextMapSent_) return;
    nextMapSent_ = next;
    renderer->expectMap(next);
}

// 3.0.17-beta.20 (a player: «поки я сам не хочу щось написати щоб він був сплячим»), 3.0.18-beta.186 (the tester again:
// «обратно с портуешь через НПЦ чат стае активним і скіли не працюють бо пічатаються в строку»): a new map's first
// seconds - the battle mode's typing on with the chat's field empty and no Enter of the player's since the map came (an
// NPC's «Next» or a warp's menu before it, the game's own way in after): off, the letters the skills' again
void Context::watchNewMapTyping() {
    // 3.0.26-beta.7 (the owner 13.12: «чат активується при вінгі»): a teleport on the same map (a wing: no new name,
    // no map start) watched too
    if (const unsigned a = arrivals(); a != arrivalsSeen_) {
        arrivalsSeen_ = a;
        mapCameMs_ = GetTickCount64();
        typingTold_ = 0;
    }
    if (!mapCameMs_) return;
    const uint64_t now = GetTickCount64();
    if (now - mapCameMs_ > kTypingWatchMs) {
        mapCameMs_ = 0;
        return;
    }
    uint32_t battle = 0, typing = 0;
    if (!readGame(0x772D54, &battle, 4) || !battle || !readGame(0x772D58, &typing, 4) || !typing) return;
    if (lastEnterMs() > mapCameMs_) {  // the player's own Enter on this map: the typing is theirs
        mapCameMs_ = 0;
        return;
    }
    const unsigned long long into = static_cast<unsigned long long>(now - mapCameMs_);
    if (!chatwin::inputEmpty()) {
        if (typingTold_ < 1) {
            ++typingTold_;
            LOG_INFO("chat: the battle mode's typing on %llu ms into the new map, its field not empty - left as it is",
                     into);
        }
        return;
    }
    *reinterpret_cast<volatile uint32_t*>(uintptr_t(0x772D58)) = 0;
    if (typingTold_ < 3) {
        ++typingTold_;
        LOG_INFO("chat: the battle mode's typing off %llu ms into the new map or a teleport (its field empty, no "
                 "Enter of the player's here)", into);
    }
}

bool Context::drawsLoadingPicture() {
    Guard guard;
    loadPace_.of(mapStarts());
    return loadPace_.draws(qpc::nowMs());
}

void Context::loadingPictureLeft() {
    Guard guard;
    if (loadpace::sends(record.pendingBytes())) flush();
}

// 3.0.2-beta.12 (the client build session: prt_fild08 loads in 3.7 s, cps.dll's inflating 6 times as fast changed
// nothing): each map's loading measured by itself - from its loading picture to its world (core/map_load.hpp), the
// game's thread sampled meanwhile (Profiler), with the frames shown, the bridge's times and cps.dll's inflating over
// it; one block in the log at its end.
void Context::watchMapLoad(const std::string& map, bool world, bool picture) {
    frameMs_ = qpc::nowMs();
    frameWorld_ = world && !map.empty();  // 3.0.25-beta.21: what a seamless map change keeps on the screen
    using Event = map_load::Watch::Event;
    const Event event = mapLoad_.frame(frameMs_, map, world, picture, mapStarting());
    if (event == Event::Began) {
        loadPictures_ = loadShown_ = loadGameFrames_ = 0;
        loadPace_.begin(mapStarts());
        loadAt_ = frameMs_;
        loadTimes_ = mapTimes();
        loadBridge_ = renderer->bridgeTimes();
        loadInflatedKnown_ = inflatedSoFar(loadInflated_);
        pickCounts(loadPicks_, loadChecked_, loadTheirsMs_);
        Profiler::get().open(GetCurrentThreadId());
    } else if (map.empty() && !mapLoad_.loading()) {
        Profiler::get().drop();  // 3.0.27-beta.75: the way out of a map led to the character list
    }
    if ((event == Event::Began || event == Event::None) && mapLoad_.loading())
        ++(picture ? loadPictures_ : loadGameFrames_);  // 3.0.2-beta.13: the game's loading picture shows at once
    switch (event) {
    case Event::Began:
    case Event::None:
        break;
    case Event::Ended: {
        const std::string prefix = "map " + mapLoad_.map();
        char head[360], before[152] = "";
        // 3.0.27-beta.75: of the time before its loading picture, the game's way out of the old map and its start here
        const double out = loadAt_ - loadTimes_.left, start = loadAt_ - loadTimes_.began;
        if (mapLoad_.beforeMs() >= 0 && out <= mapLoad_.beforeMs() && start >= 0 && start <= out)
            std::snprintf(before, sizeof before,
                          " (the old map's last frame %.2f s before it; the game on its way out of that map from %.2f "
                          "s before it, starting this one from %.2f)",
                          mapLoad_.beforeMs() / 1000.0, out / 1000.0, start / 1000.0);
        else if (mapLoad_.beforeMs() >= 0)
            std::snprintf(before, sizeof before, " (the old map's last frame %.2f s before it)",
                          mapLoad_.beforeMs() / 1000.0);
        std::snprintf(head, sizeof head,
                      "loaded in %.2f s from its loading picture to its world%s; %u loading pictures (%u shown; %u "
                      "per cents more had none drawn) and %u game frames meanwhile",
                      mapLoad_.loadMs() / 1000.0, before, loadPictures_, loadShown_, loadPace_.left(),
                      loadGameFrames_);
        std::vector<std::string> more;
        char line[320];
        if (renderer->remote()) {
            const gpu::BridgeTimes now = renderer->bridgeTimes(), &was = loadBridge_;
            std::snprintf(line, sizeof line,
                          "%s: the bridge - %.2f s the frames' draws written and sent, %.2f s waiting for the 64-bit "
                          "renderer's presents; %.1f MB sent in all, %u messages found it full - %.2f s till there was "
                          "room (woken %u times)",
                          prefix.c_str(), (now.sentMs - was.sentMs) / 1000.0, (now.shownMs - was.shownMs) / 1000.0,
                          now.megabytes - was.megabytes, now.full - was.full, (now.roomMs - was.roomMs) / 1000.0,
                          now.woken - was.woken);
            more.push_back(line);
        }
        uint32_t inflated[3] = {};
        if (loadInflatedKnown_ && inflatedSoFar(inflated)) {
            std::snprintf(line, sizeof line, "%s: cps.dll inflated %u files, %.1f MB in %.2f s", prefix.c_str(),
                          inflated[0] - loadInflated_[0], double(inflated[1] - loadInflated_[1]) / 1048576.0,
                          double(inflated[2] - loadInflated_[2]) / 1e6);
            more.push_back(line);
        }
        unsigned picks = 0, checked = 0;
        double theirsMs = 0.0;
        pickCounts(picks, checked, theirsMs);
        if (picks != loadPicks_) {  // 3.0.2-beta.13
            std::snprintf(line, sizeof line,
                          "%s: the cell under the mouse - %u picks, %u of them checked against the game's own (%.2f s)",
                          prefix.c_str(), picks - loadPicks_, checked - loadChecked_,
                          (theirsMs - loadTheirsMs_) / 1000.0);
            more.push_back(line);
        }
        Profiler::get().close(prefix, head, more);
        break;
    }
    case Event::Dropped:
        Profiler::get().drop();
        if (*mapLoad_.droppedWhy())  // 3.0.2-beta.15: a map's start not measured says why
            LOG_INFO("map %s: its loading not measured - %s", mapLoad_.map().c_str(), mapLoad_.droppedWhy());
        break;
    }
}

}  // namespace uagfx::win
