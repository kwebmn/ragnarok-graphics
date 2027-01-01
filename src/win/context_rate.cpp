#include "win/context.hpp"

#include <algorithm>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

#include "core/card_speed.hpp"
#include "core/effect_costs.hpp"
#include "core/effect_groups.hpp"
#include "core/finer.hpp"
#include "core/first_game.hpp"
#include "core/layout.hpp"
#include "core/screen_rate.hpp"
#include "core/settings/schema.hpp"
#include "core/settings/strings.hpp"
#include "core/small_world.hpp"
#include "win/game_camera.hpp"
#include "win/log.hpp"
#include "win/paths.hpp"
#include "win/picture_draw.hpp"
#include "win/real_ddraw.hpp"
#include "win/startup.hpp"
#include "win/view3d.hpp"

// The frame rate: held by turning effects off (keep_fps), the card judged by it, its idle time spent on the picture
namespace uagfx::win {
int Context::keepAim(const Config& config) const {
    return effect_costs::keepTarget(config.keepFps, config.fpsLimit, config.vsync, screenHz_, config.keepEffects);
}

// 0.76: every half minute the effects' costs into uaro-graphics\effect-costs.txt (the settings app shows them);
// [frames] keep_fps - the frames counted in five-second windows while the game is in front with every improvement on;
// two slow windows in a row (under 90 % of it) turn the costliest effect off for the rest of the game.
void Context::keepFrameRate(const Config& config, HWND window) {
    const uint64_t now = GetTickCount64();
    notes_.tick(now);  // 3.0.4-beta.11: its line said long enough (3.0.22-beta.29: under Pause too)
    fps_.setNote(notes_.shown());
    effect_costs::Costs costs;
    const bool measured = renderer && renderer->effectCosts(costs);
    if (measured && now - costsWritten_ >= 30000) {
        costsWritten_ = now;  // whole: the settings app may read it this moment
        writeFileAtomic(gameDir() + "\\uaro-graphics\\effect-costs.txt", effect_costs::format(costs));
    }
    // 3.0.23-beta.2: [frames] keep_effects - as keep_fps 0: nothing off, what was turned off comes back
    if (config.keepFps <= 0 || config.keepEffects) {
        if (!keepOff_.empty()) effectsMade_ = false;  // 3.0.23-beta.2: the ones turned off made again at once
        keepOff_.clear();  // turned off: the effects come back (3.0.4-beta.35: the windows go on for the card's judge)
        keepMsaa_ = {};    // 3.0.24-beta.38: and MSAA as set
        keepSlow_ = 0;
    }
    if (config.keepFps <= 0 || config.keepEffects || !config.keepWorld) keepWorld_ = {};  // 3.0.28-beta.1
    // 3.0.5-beta.6: nor one of «Тест графіки» - its sets change every 15 s, and it turns nothing off
    if (!enhanced_ || !window || (GetForegroundWindow() != window && !drivenOverMcp()) || IsIconic(window) ||
        test_.running()) {
        keepSince_ = 0;  // a frame rate in the background says nothing
        return;
    }
    float seen[12];  // 3.0.4-beta.35: a map shown all the window long - the login's screens draw next to nothing
    const bool onMap = !map_.empty() && readGameCamera(seen);
    if (!keepSince_) {
        keepSince_ = now;
        keepFrames_ = 0;
        keepOnMap_ = onMap;
        return;
    }
    ++keepFrames_;
    keepOnMap_ = keepOnMap_ && onMap;
    if (now - keepSince_ < 5000) return;
    const double fps = double(keepFrames_) * 1000.0 / double(now - keepSince_);
    const bool windowOnMap = keepOnMap_;
    keepSince_ = now;
    keepFrames_ = 0;
    keepOnMap_ = onMap;
    // 3.0.19-beta.25: the window's screen's refresh, for keepAim
    if (const HMONITOR mon = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST)) {
        MONITORINFOEXW mi{};
        mi.cbSize = sizeof mi;
        DEVMODEW dm{};
        dm.dmSize = sizeof dm;
        if (GetMonitorInfoW(mon, &mi) && EnumDisplaySettingsW(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm) &&
            dm.dmDisplayFrequency > 1)
            screenHz_ = int(dm.dmDisplayFrequency);
    }
    GpuTiming gpu;  // 2.2.2: the card's own work - a game slow for the processor's part keeps its effects
    const double gpuMs = renderer && renderer->gpuTiming(gpu) ? gpu.gpuMs : -1.0;
    if (windowOnMap && !test_.running()) useIdleCard(config, fps, gpuMs, now);  // 3.0.28-beta.3
    if (finer_.level > 0) return;  // the idle time is spent on the picture: it goes back before anything is lowered
    if (windowOnMap) {
        judgeCard(config, fps, gpuMs);
        noteFirstGame(config, fps);  // 3.0.11-beta.61
    }
    if (config.keepFps <= 0 || config.keepEffects) return;
    // 3.0.19-beta.25 (R-GD8UMS: keep_fps 100 with vsync on a 60 Hz screen - the effects turned off one by one while
    // the game ran at the screen's 60): no higher than the game can go - the frame limit, with vsync the screen's
    const int aim = keepAim(config);
    if (aim != config.keepFps && keepAimTold_ < 3) {
        ++keepAimTold_;
        LOG_INFO("keep_fps: %d asked, %d held - %s", config.keepFps, aim,
                 config.vsync && screenHz_ > 0 && aim == screenHz_ ? "the screen's refresh with vsync"
                                                                   : "the frame limit");
    }
    keepSlow_ = effect_costs::slowForCard(fps, aim, gpuMs) ? keepSlow_ + 1 : 0;
    if (keepSlow_ < 2) return;
    keepSlow_ = 0;
    EffectSettings fx = effects();
    for (const std::string& k : keepOff_) effect_costs::drop(fx, k);
    std::set<std::string> passed = keepOff_;  // 3.0.4-beta.11: and what the player turned on in this game
    passed.insert(keepByHand_.begin(), keepByHand_.end());
    // 3.0.24-beta.38 (the owner: «оба»; the laptop's run: 4x MSAA 3-5 ms of a Radeon 610M's 16-21 ms frame): MSAA a
    // step lower first - Direct3D 12 alone draws it (scaledSamples_: what the renderer was given)
    const int drawn = renderer && !renderer->d3d11() && !renderer->remix() ? scaledSamples_ : 1;
    // 3.0.29-beta.34: the anime world's drawing by hand before it - several times dearer
    if (!effect_costs::handFirst(fx, passed) && effect_costs::lowerMsaa(config.msaa, drawn, keepMsaa_)) {
        char card[48] = "";
        if (gpuMs >= 0) std::snprintf(card, sizeof card, ", the card %.1f ms a frame", gpuMs);
        LOG_INFO("keep_fps: %.0f fps, under %d%s - MSAA %dx -> %s for this game", fps, aim, card, drawn,
                 keepMsaa_.to > 1 ? (std::to_string(keepMsaa_.to) + "x").c_str() : "off");
        const settings::Lang lang = language();
        const settings::Text to = keepMsaa_.to >= 4   ? settings::Text::Factor4
                                  : keepMsaa_.to >= 2 ? settings::Text::Factor2
                                                      : settings::Text::SmoothOff;
        const settings::Text from = drawn >= 8 ? settings::Text::Factor8
                                    : drawn >= 4 ? settings::Text::Factor4
                                                 : settings::Text::Factor2;
        sayOnScreen(utf8Wide(settings::fmt(settings::tr(lang, settings::Text::KeepFpsMsaaNote),
                                         {settings::tr(lang, from), settings::tr(lang, to),
                                          std::to_string(int(fps + 0.5)), std::to_string(aim)})));
        return;
    }
    // 3.0.5-beta.3: how far the card is over the frame keep_fps wants - the thinned grass goes first when the others
    // cannot make that up (R-UQKHFX)
    const double overMs = gpuMs >= 0.0 ? gpuMs - 0.85 * 1000.0 / double(aim) : -1.0;
    const std::string key = effect_costs::pickToDrop(fx, measured ? costs : effect_costs::Costs{}, passed, overMs);
    if (key.empty()) {  // 3.0.28-beta.1: no effect left - the world smaller (core/small_world)
        lowerWorld(config, fps, aim, gpuMs);
        return;
    }
    const double othersMs = key == "grass" && measured ? effect_costs::othersCost(fx, costs, passed) : 0.0;
    keepOff_.insert(key);
    effectsMade_ = false;  // 3.0.4-beta.35: the thinned grass is in the effects made
    const bool thin = key == "grass_thin";  // 3.0.4-beta.35: the grass thinned, not off
    const double ms = effect_costs::costOf(costs, thin ? "grass" : key);
    char cost[48] = "", card[48] = "";
    if (ms >= 0) std::snprintf(cost, sizeof cost, " (it cost %.2f ms)", ms);
    if (gpuMs >= 0) std::snprintf(card, sizeof card, ", the card %.1f ms a frame", gpuMs);
    if (thin)
        LOG_INFO("keep_fps: %.0f fps, under %d%s - the grass thinned for this game (its roots on every second row)%s",
                 fps, aim, card, cost);
    else if (othersMs > 0.0)  // 3.0.5-beta.3: the grass before the others - why
        LOG_INFO("keep_fps: %.0f fps, under %d%s - effects.grass off for this game%s, before the others: they cost "
                 "%.2f ms together, the card %.2f ms over", fps, aim, card, cost, othersMs, overMs);
    else
        LOG_INFO("keep_fps: %.0f fps, under %d%s - effects.%s off for this game%s", fps, aim, card, key.c_str(),
                 cost);
    // 3.0.4-beta.11: said on the screen too - the grass gone with nothing said looked like a fault (R-EQDYNE)
    const settings::IniSetting* s = settings::findSetting("effects." + key);
    const settings::Lang lang = language();
    const std::string name = s ? settings::tr(lang, s->label) : key;
    const std::string fpsNow = std::to_string(int(fps + 0.5)), target = std::to_string(aim);
    const settings::Text note = thin ? settings::Text::KeepFpsThinNote : settings::Text::KeepFpsOffNote;
    sayOnScreen(utf8Wide(thin ? settings::fmt(settings::tr(lang, note), {fpsNow, target})
                            : settings::fmt(settings::tr(lang, note), {name, fpsNow, target})));
}

// 3.0.28-beta.1: keep_fps with no effect left to turn off - the world at 75 %, then 50 % ([frames] keep_world)
void Context::lowerWorld(const Config& config, double fps, int aim, double gpuMs) {
    if (!config.keepWorld || !renderer || renderer->remix()) return;
    const bool can = renderer->d3d11() || (!scaledUpscale_ && scaledSamples_ <= 1);
    if (keepWorldMap_ != map_) keepWorld_.beforeMs = -1;  // another map's frame says nothing of the step
    const auto drawn = [&] {
        return int(smallworld::shareOf(smallworld::drawnScale(config.worldScale, keepWorld_), light_) * 100.0 + 0.5);
    };
    const int was = drawn();
    const smallworld::Step step = smallworld::lower(config.worldScale, was, can, gpuMs, keepWorld_);
    if (step == smallworld::Step::None) return;
    keepWorldMap_ = map_;
    char card[48] = "";
    if (gpuMs >= 0) std::snprintf(card, sizeof card, ", the card %.1f ms a frame", gpuMs);
    if (step == smallworld::Step::Back) {
        LOG_INFO("keep_fps: %.0f fps, under %d%s - the smaller world made nothing faster: %d %% -> %d %% again", fps,
                 aim, card, was, drawn());
        return;
    }
    LOG_INFO("keep_fps: %.0f fps, under %d%s - no effect left, the world %d %% -> %d %% for this game", fps, aim, card,
             was, drawn());
    sayOnScreen(utf8Wide(settings::fmt(settings::tr(language(), settings::Text::KeepFpsWorldNote),
                                     {std::to_string(drawn()), std::to_string(int(fps + 0.5)),
                                      std::to_string(aim)})));
}

// 3.0.28-beta.3 (the look at the top view 27.12: strong cards idle for most of each frame): more frames first ([frames]
// by_screen), then a finer picture ([quality] finer) - each only with room for it, each back when it was too much
void Context::useIdleCard(const Config& config, double fps, double gpuMs, uint64_t now) {
    SYSTEM_POWER_STATUS power{};
    const bool battery = GetSystemPowerStatus(&power) && power.ACLineStatus == 0;
    const bool lowered = !keepOff_.empty() || keepMsaa_.to > 0 || keepWorld_.to > 0;  // for the frames already
    const bool dlss = renderer && renderer->upscales() && config.dlss != "off" && !light_.noUpscaler;
    finer::Window f;
    f.on = config.finer && !battery && !lowered && !config.superLight && config.frameGeneration < 2 &&
           (dlss || (config.highResolution && !config.uiNative && !config.taa && !(renderer && renderer->remix())));
    f.most = finer::steps(dlss, config.dlss == "dlaa", config.renderScale);
    f.grows = finer::growth(dlss, config.renderScale);
    f.seen = fps;
    f.gpuMs = gpuMs;
    f.nowMs = now;
    screenrate::Window w;
    w.on = config.framesByScreen && !lowered;
    w.fpsLimit = config.fpsLimit;
    w.hz = screenHz_;
    w.fps = fps;
    w.gpuMs = gpuMs;
    w.battery = battery;
    w.nowMs = now;
    // the finer picture was there first and leaves no room for the monitor's frames: they go before it
    const int rate = screenrate::judge(screenRate_, w);
    const int held = screenrate::limit(config.fpsLimit, screenHz_, false, screenRate_);
    if (rate)
        LOG_INFO("frames by the monitor: %s - %d a second (it shows %d, the card %.1f ms a frame, %.0f fps seen)",
                 rate > 0 ? "room for them" : "back", held, screenHz_, gpuMs, fps);
    f.fps = held > 0 ? held : std::max(60, screenHz_);
    if (rate) return;  // the next window tells of the new rate
    if (const int step = finer::judge(finer_, f))
        LOG_INFO("finer picture: %s - %s (the card %.1f ms a frame of %.1f, %.0f fps)", step > 0 ? "on" : "back",
                 dlss       ? (finer_.level ? "DLSS draws the world at its full size" : "DLSS as set")
                 : finer_.level ? "drawn at 200 %"
                                : "drawn as set",
                 gpuMs, 1000.0 / f.fps, fps);
}

card_speed::Judge& Context::judge() const {
    if (!judgeMade_) {
        judge_ = card_speed::Judge(startup().cardLevel, startup().cardSettled);
        judgeMade_ = true;
    }
    return judge_;
}

// 3.0.4-beta.35 (the user: «у людей отключается трава на слабых видеокартах»): a window on a map for the card's judge
// (core/card_speed.hpp) - the automatic set alone has a card's level to move; its verdict written for the next games
// and the settings app (uaro-graphics\card-level.txt). 3.0.11-beta.58 (the autopilot): every card, the whole ladder
void Context::judgeCard(const Config& config, double fps, double gpuMs) {
    // 3.0.23-beta.2: [frames] keep_effects - «Авто» keeps its set (judged no more while it is on)
    if (config.effects.preset != EffectPreset::Auto || config.keepEffects) return;
    // 3.0.19-beta.25 (R-GD8UMS): with vsync no higher than the screen's refresh (a 60 Hz screen at the limit's 100)
    const int target = effect_costs::keepTarget(config.fpsLimit > 0 ? config.fpsLimit : 60, 0, config.vsync, screenHz_);
    const int before = judge().level();
    const card_speed::Step step = judge().window(fps, target, gpuMs, keepAim(config));  // .25: the held target
    if (step == card_speed::Step::None) return;
    effectsMade_ = false;
    keepSlow_ = 0;  // 3.0.11-beta.58: the set moved this window - keep_fps counts again from the next one
    const Startup& s = startup();
    const settings::Lang lang = s.lang;
    const int now = judge().level();
    const auto setName = [lang](int level) { return settings::tr(lang, settings::effectsSetText(level)); };
    switch (step) {
        case card_speed::Step::Raise:  // not written: a game ended on trial starts the next one on the set before
            LOG_INFO("card level: %s keeps up - its own work %.1f ms a frame of %.1f, %.0f fps, for a minute on the "
                     "maps: the set %d on trial", s.adapter.c_str(), gpuMs, 1000.0 / double(target), fps, now);
            sayOnScreen(utf8Wide(settings::fmt(settings::tr(lang, settings::Text::CardRaisedNote), {setName(now)})));
            return;
        case card_speed::Step::Keep:
            LOG_INFO("card level: %s - the set %d kept (three minutes on it without the card holding the game back)%s",
                     s.adapter.c_str(), now, judge().settled() ? ", judged" : "");
            break;
        case card_speed::Step::Back:
            LOG_INFO("card level: %s - %.0f fps, under %d with the card %.1f ms a frame: the set %d too much, back to "
                     "%d, judged", s.adapter.c_str(), fps, config.keepFps > 0 ? config.keepFps : target, gpuMs, before,
                     now);
            sayOnScreen(utf8Wide(settings::fmt(settings::tr(lang, settings::Text::CardLoweredNote),
                                             {setName(before), setName(now)})));
            break;
        case card_speed::Step::Lower:
            LOG_INFO("card level: %s - holding the game back half a minute (%.0f fps, the card %.1f ms a frame): the "
                     "set %d -> %d, judged", s.adapter.c_str(), fps, gpuMs, before, now);
            sayOnScreen(utf8Wide(settings::fmt(settings::tr(lang, settings::Text::CardSlowNote),
                                             {setName(before), setName(now)})));
            break;
        case card_speed::Step::None: return;
    }
    writeFileAtomic(gameDir() + "\\uaro-graphics\\card-level.txt",
                    card_speed::format({now, judge().settled(), s.adapter}));
}

// 3.0.11-beta.61 (the autopilot): the first game's first minute on the maps - its windows' median frames and the
// effects set then, into the outcome written at its start (an install's first game only: no file, nothing)
void Context::noteFirstGame(const Config& config, double fps) {
    if (firstGameNoted_) return;
    firstMapFps_.push_back(fps);
    if (firstMapFps_.size() < size_t(card_speed::kRaiseWindows)) return;
    firstGameNoted_ = true;
    const std::string path = layout::join(gameDir(), layout::kFirstGame);
    std::string text;
    firstgame::Outcome o;
    if (!readTextFile(path, text) || !firstgame::parse(text, o) || o.map || firstgame::complete(o)) return;
    std::vector<double> v = firstMapFps_;
    std::nth_element(v.begin(), v.begin() + std::ptrdiff_t(v.size() / 2), v.end());
    o.map = true;
    o.fps = int(v[v.size() / 2] + 0.5);
    o.level = effect_groups::setLevel(config.effects.preset, cardLevel());
    writeFileAtomic(path, firstgame::format(o));
    LOG_INFO("first game: a minute on the maps - %d frames a second (the median), the effects set %d", o.fps, o.level);
}

// 3.0.19-beta.27 (R-VHXXKS: in the 3D view the game's thread 15.4-16.7 ms a frame, the renderer waiting on it - the
// game's own transforming or the driver's handling of its 3000 draws?): once a game the profile samples its thread
// for 21 s from the 3D view's 5th second - two tallies in the log, the driver's own places by its functions (the
// build's link map names them)
bool Context::view3dProfiling() {
    if (view3dProfiled_) return false;
    if (!view3dwin::active()) {
        view3dSince_ = 0;  // left before it was done: from the start the next time
        return false;
    }
    const uint64_t now = GetTickCount64();
    if (!view3dSince_) view3dSince_ = now;
    const uint64_t in = now - view3dSince_;
    if (in >= 26000) {
        view3dProfiled_ = true;
        LOG_INFO("3D view: the game's thread sampled for 21 s - the profile's tallies above");
        return false;
    }
    return in >= 5000;
}

}  // namespace uagfx::win
