#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "core/climate.hpp"
#include "core/effect_costs.hpp"
#include "core/effect_groups.hpp"
#include "core/finer.hpp"
#include "core/game_camera.hpp"
#include "core/holiday.hpp"
#include "core/homun_ai.hpp"
#include "core/layout.hpp"
#include "core/light_mode.hpp"
#include "core/menu_window.hpp"
#include "core/outdoors.hpp"
#include "core/pad_layout.hpp"
#include "core/reference_index.hpp"
#include "core/safe_mode.hpp"
#include "core/scale.hpp"
#include "core/screen_rate.hpp"
#include "core/seasons.hpp"
#include "core/settings/strings.hpp"
#include "core/sleigh.hpp"
#include "core/small_world.hpp"
#include "core/ui_style.hpp"
#include "pad/win/client_memory.hpp"
#include "pad/win/runtime.hpp"
#include "win/answer_card.hpp"
#include "win/arrival.hpp"
#include "win/assumptio_patch.hpp"
#include "win/buff_column.hpp"
#include "win/buff_overlay.hpp"
#include "win/code_page.hpp"
#include "win/context.hpp"
#include "win/crisp/crisp.hpp"
#include "win/detail_window.hpp"
#include "win/dpi.hpp"
#include "win/dx7/ground_batch.hpp"
#include "win/effect_hook.hpp"
#include "win/game_camera.hpp"
#include "win/game_windows.hpp"
#include "win/homun_ai_files.hpp"
#include "win/hud_edit.hpp"
#include "win/interface_parts.hpp"
#include "win/laptop_frames.hpp"
#include "win/light_skills.hpp"
#include "win/loading_ahead.hpp"
#include "win/log.hpp"
#include "win/map_entry_hook.hpp"
#include "win/map_start.hpp"
#include "win/mcp_server.hpp"
#include "win/menu_window.hpp"
#include "win/model_census.hpp"
#include "win/notifier.hpp"
#include "win/npc_talk.hpp"
#include "win/npc_turns.hpp"
#include "win/options_card.hpp"
#include "win/pack_pictures.hpp"
#include "win/part_marks.hpp"
#include "win/party_panel.hpp"
#include "win/paths.hpp"
#include "win/picture_draw.hpp"
#include "win/profiler.hpp"
#include "win/qpc.hpp"
#include "win/read_ahead.hpp"
#include "win/real_ddraw.hpp"
#include "win/reference_load.hpp"
#include "win/resource_lock.hpp"
#include "win/server_night.hpp"
#include "win/shield_patch.hpp"
#include "win/sleigh_key.hpp"
#include "win/smooth_camera.hpp"
#include "win/sound_engine.hpp"
#include "win/sound_hook.hpp"
#include "win/startup.hpp"
#include "win/teleport_fade.hpp"
#include "win/time_lapse.hpp"
#include "win/uaui.hpp"
#include "win/window_mode.hpp"
#include "win/window_stack.hpp"
#include "win/words.hpp"

// The game's present (Flip, or its Blt onto the screen) by its steps, in their order: the scene ended and played, the
// settings' file looked at, the keys, the picture's sizes, the driver's interface laid out for the next frame
// (win/interface_parts), the map, the effects, the renderer's present, what the consoles asked for, the statistics.
// 3.0.29-beta.50: one function of a thousand lines in win/context till then.
namespace uagfx::win {
namespace {

// The keys of the game's window while it is in front, read once a present
struct Keys {
    bool front = false, ctrl = false, shift = false, alt = false;

    static Keys now(HWND window) {
        Keys k;
        k.front = window && GetForegroundWindow() == window;
        k.ctrl = k.held(VK_CONTROL), k.shift = k.held(VK_SHIFT), k.alt = k.held(VK_MENU);
        return k;
    }
    bool held(int key) const { return front && GetAsyncKeyState(key) < 0; }
    bool ctrlShift(int key) const { return ctrl && shift && held(key); }
    bool ctrlAlt(int key) const { return ctrl && alt && held(key); }
};

}  // namespace

// What the steps hand on
struct Context::Present {
    const Rect& source;
    const bool waitForVblank;
    double from = 0.0;           // its begin: the driver's own work at it (logStats)
    bool foreground = true;      // the game in front, or driven over the MCP
    Keys keys{};                 // in the window really in front
    SIZE out{};                  // the window's real pixels
    std::string screenshot{};    // the file this picture goes into, "" none
    ScalePlan plan{};            // the target and its place in the window
    double k = 1.0;              // the target's pixels a game's one; its size
    int width = 0, height = 0;
    bool dlss = false, taa = false, upscale = false;  // the world drawn at a size of its own, over several frames
    gpu::PresentOptions options{};
    double rendererMs = 0.0;     // the renderer's present
    bool timed = false;          // the card's work is known: gpu
    GpuTiming gpu{};
};

void Context::present(const Rect& source, bool waitForVblank) {
    Present p{source, waitForVblank};
    endFrame(p);
    partMark("the frame handed over");  // 3.0.29-beta.54: this and the next four were told as the buffs' times
    if (!renderer) return;
    watchSettings();
    updateLight();  // 2.5.20
    if (window && IsIconic(window)) return presentMinimised();
    p.foreground = !window || GetForegroundWindow() == window || drivenOverMcp();  // 3.0.24-beta.42
    noteWindow(false, p.foreground);
    placeWindow(p);
    takeKeys(p);
    gameRules();
    studioKeys(p);
    p.out = window ? clientPixels(window, config.highResolution) : SIZE{shadow.width(), shadow.height()};
    askShot(p);
    sizePicture(p);
    partMark("the game's rules and sizes");
    layInterface(p);
    passView(p);
    followMap(waitForVblank);
    watchRate(p);
    passEffects();
    tellScale(p);
    showPicture(p);
    readCard(p);
    takeAsks(p);
    endPresent(p);
}

// The game's frame ended: what its draws gathered goes into the record, the record to the renderer
void Context::endFrame(Present& p) {
    resourcelock::frameEnd();  // 3.0.28-beta.41: a map's model loader held back goes on
    dx7::flushGroundBatch();  // 3.0.19-beta.50: the gathered ground cells into the frame before it goes
    dx7::setGroundBatch(config.batchGround);  // [quality] batch_ground, for the next frame
    // 3.0.20-beta.4: [view3d] own_models, for the next frame; 3.0.22-beta.18: none while the compare key shows the
    // game's own picture
    modelcensus::setOn(config.view3dOwnModels && enhanced_);
    // 3.0.26-beta.24: [effects] fix_assumptio_glow for the guards in the game's code - not the compare key's: it
    // keeps or leaves the game's own effects, which a picture switched back could not bring again
    assumptioGlowFrame(effects().fixAssumptioGlow);
    shieldLooksFrame(effects().fixShields);  // 3.0.29-beta.70: [effects] fix_shields, told as a look is set
    p.from = qpc::nowMs();               // 3.0.18-beta.161
    ++paceBegun_;                        // 3.0.19-beta.51
    paceRunFrom_ = gpu::RunMark::now();  // 3.0.19-beta.52
    partTimes().begin(p.from);           // 3.0.18-beta.169: and by its parts
    actorIndexFrame();                   // 3.0.18-beta.168: the actors' index read again at its next ask
    const uint32_t work = record.takeWork();
    paceWork_ += work;  // 3.0.19-beta.52
    drawSparkles();  // 2.7.14: a frame with no interface draw
    drawLate(work > 0);
    record.takeWork();  // the driver's own draws are not the game's
    flush();
    effectFrame();  // 0.27: the effects' primitives of the next frame
    monsters.frame();  // 2.7.10: this frame's monsters, where the next hits look for theirs
    if (hitProbe.frames > 0 && --hitProbe.frames == 0)  // 2.7.11: the probe's end
        LOG_INFO("hit flash probe: %d quads about %.0f,%.0f", hitProbe.lines, hitProbe.x, hitProbe.y);
}

// Nothing to show, and no vsync to hold the game's loop back
void Context::presentMinimised() {
    noteWindow(true, false);
    mcpFrame(false);  // 3.0.22-beta.35: the MCP answers minimised too, all but a screenshot
    checkFrame(true);  // 3.0.24-beta.57: the full check's clocks held meanwhile
    // 3.0.26-beta.20 (the owner 14.12: «если игра долго в фоне начинает гудеть видеокарта», «когда открываю с фона игру
    // она какбы лагает и потом отлагивает»): the game draws its frames minimised too, and the census's frame ends here
    // as at a shown frame's end - before, its list of the frame's nodes was never let go while minimised: each frame's
    // nodes added on, the whole list sent with each record and drawn by the renderer (prt_fild08 minimised 537 s: 13394
    // nodes a picture in place of 7, 59 million draws, the card busy 90 % of the time; on the way back the game's
    // thread stood 5 s waiting for the renderer's queue)
    modelcensus::frame();
    // 2.5.20: 5 on the battery; 3.0.3-beta.9: another game window's 2 - woken at once when it is switched to;
    // 3.0.26-beta.21 (the owner 14.12 «делаем»): 10 on the mains with [frames] save_power (were some 36 a second, 15 ms
    // apart, drawn by the card for nobody); save_power off or driven over the MCP - the 15 ms as before
    // 3.0.27-beta.69: none while the game loads a map
    const int fps = light::minimisedFps(config.savePower, drivenOverMcp(), light_);
    const int ms = light::minimisedWaitMs(fps, mapStarting());
    if (ms <= 0) return;
    if (HANDLE wake = ownWake())
        WaitForSingleObject(wake, DWORD(ms));
    else
        Sleep(DWORD(ms));
}

void Context::placeWindow(const Present& p) {
    if (!windowApplied && window) {
        // Not earlier: a windowed client sizes its back buffer from the window's client area (L3039), and that
        // logical size must stay the one from its settings, whatever the window becomes. The flag goes first:
        // SetWindowPos sends WM_MOVE, and the client may present again from its handler (L457929).
        windowApplied = true;
        applyWindowMode(window, config, gameFullscreen, shadow.width(), shadow.height());
        LOG_INFO("window: the game's window is %s", windowDpiAwareness(window));  // 3.0.11-beta.292
    }
    // 3.0.3-beta.2: several game windows - the name in the title, each character's window at its place, four times
    // a second. Here, before the frame is made, and not within itself: moving the window sends WM_MOVE, and the
    // client may present again from its handler (3.0.3-beta.4).
    if (!window || checkingWindows_ || GetTickCount64() - windowsAt_ < 250) return;
    windowsAt_ = GetTickCount64();
    checkingWindows_ = true;
    const std::string name = readOwnName();
    severalWindows_.check(window, name, config);
    windowSwitch_.check(window, p.foreground, name, config);  // 3.0.3-beta.6: the keys that switch the windows
    checkingWindows_ = false;
}

void Context::takeKeys(Present& p) {
    p.keys = Keys::now(window);
    // Pause or Scroll Lock in the game window: every improvement off - the game's size stretched like Windows does,
    // no interface filter, no sharpening - and on again, to compare without a restart.
    if (compareKey_.pressed(p.keys.held(VK_PAUSE) || p.keys.held(VK_SCROLL))) toggleCompare();
    if (fpsKey_.pressed(p.keys.ctrlShift(VK_F11))) {  // 0.54: the frame counter
        fpsShown_ = !fpsShown_;  // 2.2.1: written too - the console, the settings and the next start see it
        if (editIniFile(ourFile(layout::File::Ini), {{"frames", "fps_counter", fpsShown_ ? "1" : "0"}})) {
            config.fpsCounter = fpsShown_;  // what the file says now: not taken for a change of it
            LOG_INFO("frame counter: %s (Ctrl+Shift+F11)", fpsShown_ ? "on" : "off");
        }
    }
    if (photoKey_.pressed(p.keys.ctrlAlt(VK_F12))) {  // 3.0.4-beta.5: the game's interface out of the picture
        photo_ = !photo_;
        LOG_INFO("photo mode: %s (Ctrl+Alt+F12)", photo_ ? "on - the game's interface, the cursor and the panel hidden"
                                                         : "off");
    }
    partMark("settings, window and keys");
    // 3.0.22-beta.32 (the owner 20.11: «пускай будет мсп у всех»): [mcp] - the MCP server for an AI helper; its calls
    // run here, on the game's thread (win/context_mcp)
    mcpFrame(true);
    checkFrame(false);  // 3.0.24-beta.57: the full check's jobs (win/context_check)
    partMark("mcp");
    // 3.0.13-beta.16: a big shot - three frames at 200 % without the interface, the last one saved
    if (bigShotKey_.pressed(p.keys.ctrlAlt(VK_F11)) && bigShot_ == 0 && enhanced_) {
        bigShot_ = 3;
        LOG_INFO("big shot: Ctrl+Alt+F11 - the world alone drawn at 200 %% for a moment, saved whole");
    }
}

// What the settings change in the game itself: its camera, its walk, its words
void Context::gameRules() {
    const Config& ui = interfaceConfig();  // 3.0.22-beta.25: under Pause the old client's
    keepCameraFree(ui.cameraIndoor);  // 3.0.4-beta.5: building maps' camera as outdoors
    limitZoom(ui.cameraZoomLimit);    // 3.0.4-beta.17: no further out than the character is drawn
    tiltCamera(ui.cameraTilt);
    smoothcamwin::set(ui.cameraSmooth, config.cameraEven);  // its glide and its even following
    arrivalwin::set(ui.portalBehind);  // 3.0.29-beta.67: out of a portal with one's back to it
    arrivalwin::frame();
    npcturnswin::frame();  // 3.0.29-beta.70: no talk left waiting without its window
    quickTeleport(ui.quickTeleport);
    if (effects().crowdEffects) {  // 3.0.13-beta.20: whose skill effects stay whole
        friends_ = partywin::hereIds();
        uint32_t own = 0;
        if (readGame(0x771F7C, &own, 4) && own) friends_.push_back(own);  // the character's id (death_recap_watch's)
    }
    stillScreen(!config.screenShake);
    silentJokes(!config.skillJokes);
    noSwearFilter(!config.swearFilter);
    npcwin::setCutinEsc(ui.escCutin);
    uapad::runtime::setFollow(ui.follow);
    rememberCamera(config.cameraRemember);  // 3.0.11-beta.184: the zoom and tilt kept between the games (R-ANMTEJ)
    raiseWaterBoxes(enhanced_ && effects().ownGround);  // 3.0.4-beta.20: the game's water to its far plane
}

// 2.3: uaRO Studio's keys, the Developer mode's (2.15) - Ctrl+Shift+F9 the X-ray: the AI pictures' textures tinted by
// how they are shown ([debug] xray, written as the console's switch); F8 the texture under the game's cursor into the
// studio; F7 its picture off in the game and on again (A/B of one texture)
void Context::studioKeys(const Present& p) {
    if (xrayKey_.pressed(config.developer && p.keys.ctrlShift(VK_F9))) {
        const bool on = !config.xray;
        if (editIniFile(ourFile(layout::File::Ini), {{"debug", "xray", on ? "1" : "0"}})) {
            config.xray = on;
            LOG_INFO("X-ray: %s (Ctrl+Shift+F9)", on ? "on" : "off");
        }
    }
    uint8_t once = 0;
    int x = 0, y = 0;
    if (pickKey_.pressed(config.developer && p.keys.ctrlShift(VK_F8))) {
        POINT at{};
        RECT r{};
        if (readGameCursor(x, y)) {  // the game's own (DirectInput's), in its pixels
            once |= 2;
        } else if (GetCursorPos(&at) && ScreenToClient(window, &at) && GetClientRect(window, &r) && r.right > 0 &&
                   r.bottom > 0) {  // another build: Windows' cursor, the window's pixels to the game's
            x = int(int64_t(at.x) * shadow.width() / r.right);
            y = int(int64_t(at.y) * shadow.height() / r.bottom);
            once |= 2;
        }
    }
    if (abKey_.pressed(config.developer && p.keys.ctrlShift(VK_F7))) once |= 4;
    // Pause: the game's own everywhere, no tint; 2.7.8: bits 3-4 the ground seams' debug view ([debug] seams_view)
    const uint8_t studio = enhanced_ ? uint8_t((config.xray ? 1 : 0) | (std::clamp(config.seamsView, 0, 2) << 3)) : 0;
    if (studio != studioSent_ || once) {
        renderer->setStudio(uint8_t(studio | once), x, y);
        studioSent_ = studio;
    }
}

// The file this picture goes into: Ctrl+Shift+F12 - the picture as shown (4K, not the game's 1920x1080) into the game's
// ScreenShot folder (0.54); Ctrl+Shift+F10 - the same, then the settings app's «Нове звернення» with it and the map
// (2.13); a big shot's last frame; the full check's; the MCP's
void Context::askShot(Present& p) {
    const bool shot = shotKey_.pressed(p.keys.ctrlShift(VK_F12));
    // 3.0.20-beta.17 (the owner: «я жму контрол шифт ф10 а оно не выводит мне диалог, а предлагает прочитать»): always
    // «Нове звернення» - the answer card opens by a click alone (3.0.9-beta.4 took the key while it showed)
    bool report = reportKey_.pressed(p.keys.ctrlShift(VK_F10));
    if (menuReport_ > 0 && --menuReport_ == 0) report = true;  // 3.0.18-beta.121: «Надіслати звіт» in the menu
    const bool big = bigShot_ == 1;
    if (shot || report || big) {
        const std::string folder = gameDir() + "\\ScreenShot";
        CreateDirectoryA(folder.c_str(), nullptr);
        SYSTEMTIME t{};
        GetLocalTime(&t);
        char name[64];
        std::snprintf(name, sizeof name, "\\uaro-%s%04u%02u%02u-%02u%02u%02u.png", big ? "big-" : "", t.wYear, t.wMonth,
                      t.wDay, t.wHour, t.wMinute, t.wSecond);
        p.screenshot = folder + name;
        // 3.0.4-beta.25 (R-GXHFX8 «всеравно корабль разрезаный получается»): the game's camera with the shot - its
        // view (world -> view, rows) and the game's size: the picture made again offline exactly
        float view[12];
        if (readGameCamera(view))
            LOG_INFO("camera: the game's view with the shot %s - %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.4f "
                     "%.4f %.4f; the game %dx%d", name + 1, view[0], view[1], view[2], view[3], view[4], view[5],
                     view[6], view[7], view[8], view[9], view[10], view[11], gameWidth(), gameHeight());
        if (report) {
            // 3.0.18-beta.248 (the owner: «теперь он не нужен такой сложный»): a report's check shots gone
            // (3.0.18-beta.189, for Berserk's wash - solved in .229); their files of an earlier report deleted
            dropFolder(layout::join(gameDir(), layout::kReportChecks), "*.png");
            // 3.0.20-beta.44 (R-8UPTJW, R-P5WKZU a gate, R-HBPQ54 a bridge - parts of a model missing, and no report
            // had the console's models dump with it): every report writes the models round the player into both logs
            // by itself - who draws each (we, the game), its place, its faces shown
            if (config.view3dOwnModels) modelcensus::dumpAround();
            // 3.0.22-beta.10 (R-3SA4RB: the ground one flat white on Direct3D 11): its light map, as the card holds it
            renderer->askGroundLightCheck();
            startReport(p.screenshot, readGameMap(), reportNote_);
            reportNote_.clear();
        }
    }
    if (p.screenshot.empty()) p.screenshot = checkShotWanted();                    // 3.0.24-beta.57: its raw frame
    if (p.screenshot.empty()) p.screenshot = mcpwin::shotWanted(int(p.out.cx));  // 3.0.22-beta.32
}

// Stage 3: the scale for the window's real pixels, the target's size, its samples - who draws the world smaller or
// larger than the picture. The first present switches from the game's size: the start-up calibration has run by then
// (spec §4.3).
void Context::sizePicture(Present& p) {
    // Part 3: DLSS draws the world at its own size and shows it at the picture's - no supersampling on top of it
    // (DLAA at 150% would draw 2.25 times the pixels for nothing).
    const bool big = bigShot_ > 0;  // 3.0.13-beta.16: a big shot draws the world at 200 % itself
    const bool dlss = !big && renderer->upscales() && config.dlss != "off" && !light_.noUpscaler;  // 3.0.3-beta.3
    // 0.62: [display] ui_native - supersampling the world alone (Direct3D 12 in this process, no DLSS): the target the
    // picture's size, the world render_scale times it, made smaller into it; the interface at the picture's pixels.
    const bool nativeWanted = !big && !dlss && config.uiNative && config.highResolution && config.renderScale > 100 &&
                              !light_.noSupersampling && renderer->canSupersample();
    const bool uiNative =
        nativeWanted && renderer->setSupersample(enhanced_ ? config.renderScale / 100.0 : 1.0) && enhanced_;
    if (!nativeWanted) renderer->setSupersample(1.0);  // turned off in a running game
    // 0.75: [quality] taa - the renderer's own, where neither DLSS nor ui_native is used
    const bool taaWanted =
        !big && !dlss && !nativeWanted && config.taa && !light_.noSupersampling && renderer->canSupersample();
    const bool taa = taaWanted && renderer->setTaa(enhanced_) && enhanced_;
    if (!taaWanted) renderer->setTaa(false);
    const int renderScale = big                         ? 200
                            : dlss || uiNative || taa ? 100
                                                      : std::min(finer::scaleAt(config.renderScale, finer_.level),
                                                                 light_.renderScaleMax);
    renderer->setFiner(dlss && enhanced_ && finer_.level > 0);  // 3.0.28-beta.3 (core/finer)
    if (dlss && config.renderScale > 100 && !renderScaleNoted_) {
        renderScaleNoted_ = true;
        LOG_INFO("render_scale %d%% is not used with DLSS: it draws the world at its own size", config.renderScale);
    }
    p.plan = planScale(shadow.width(), shadow.height(), p.out.cx, p.out.cy, renderScale,
                       config.highResolution && enhanced_);
    // Stage 6: twins follow the scale with every improvement on, so Pause leaves them as they are.
    crisp::setScale(planScale(shadow.width(), shadow.height(), p.out.cx, p.out.cy, nativeWanted ? 100 : renderScale,
                              config.highResolution)
                        .k);
    // Stage 4: MSAA comes with the scale, so the calibration has drawn without it; Pause turns it off too.
    // Part 3: DLSS (in the 64-bit renderer) draws the world instead of MSAA; Pause turns it off as well. Without
    // DLSS in the renderer (no RTX card, no files) MSAA stays (0.8 review M4).
    p.dlss = dlss, p.taa = taa;
    p.upscale = enhanced_ && (dlss || uiNative || taa);
    const int msaa = effect_costs::msaaDrawn(config.msaa, keepMsaa_);  // 3.0.24-beta.38: keep_fps's step down
    const int samples = enhanced_ && !p.upscale && msaa > 1 && !light_.noSupersampling ? msaa : 1;
    if (p.plan.targetWidth != scaledWidth_ || p.plan.targetHeight != scaledHeight_ || samples != scaledSamples_ ||
        p.upscale != scaledUpscale_) {
        scaledWidth_ = p.plan.targetWidth;  // also when it fails: no new attempt every frame
        scaledHeight_ = p.plan.targetHeight;
        scaledSamples_ = samples;
        scaledUpscale_ = p.upscale;
        scaleMade_ = renderer->setScale(p.plan.k, p.plan.targetWidth, p.plan.targetHeight, samples, p.upscale);
    }
    p.k = scaleMade_ ? p.plan.k : 1.0;
    p.width = scaleMade_ ? p.plan.targetWidth : shadow.width();
    p.height = scaleMade_ ? p.plan.targetHeight : shadow.height();
}

// The driver's interface at this frame's scale - drawn into the game's next scene (endScene)
void Context::layInterface(const Present& p) {
    const Config& ui = interfaceConfig();
    if (window)
        windowSwitch_.frame(window, mainWindow_, enhanced_ ? config : classic_, p.k, p.width, p.height, gameFullscreen);
    partMark("window switch");
    // 3.0.4-beta.6: the buffs' times on the game's icons - none while the buffs' column hides them (3.0.11-beta.35)
    buffoverlay::frame(ui.buffTimers && !buffcolumn::hidingGameIcons(), float(p.k));
    partMark("buffoverlay");
    answercard::frame(window, p.k, p.width, p.height);  // 3.0.9-beta.4: the developer's answer
    partMark("answercard");
    // 3.0.11-beta.54: the new interface's parts - at the screen's own resolution when the render scale is a whole r
    // (their pixels r x r of the target: R-PVZH5M's 4K at 200 % painted them 4 times over) and at their size (auto:
    // smaller on a small game, R-JK5455)
    const double r = p.plan.r;
    const int stretch = scaleMade_ && r > 1.5 && std::fabs(r - std::round(r)) < 1e-3 ? int(std::lround(r)) : 1;
    setPartStretch(stretch);
    partsK_ = p.k / stretch, partsW_ = p.width / stretch, partsH_ = p.height / stretch;
    // 3.0.27-beta.14 (RO Classic+ idea 11): played with the controller steadily - [interface] pad_bigger a quarter
    // larger, pad_layout a layout of its own; arranging the interface, the side it began on (the mouse may do it)
    static padlayout::Side side;
    static bool padSide = false;
    const bool padNow = side.pad(uapad::runtime::look().shown, GetTickCount64());
    if (!hudedit::arranging()) padSide = padNow;
    // 3.0.27-beta.5 (the owner 15.12: «шрифт очень мелкий» on the laptop at 125 %): auto times the Windows scale left
    uistyle::setSize(padlayout::bigger(
        config.uiSize > 0 ? float(config.uiSize) / 100.0f
                          : uistyle::autoSize(shadow.width(), shadow.height(), scaleMade_ ? p.plan.s : 1.0,
                                              windowsScaleLeft(window, shadow.width(), shadow.height())),
        config.padBigger && padSide));
    uistyle::setText(float(config.textSize) / 100.0f);
    uistyle::setItems(float(config.itemWindows) / 100.0f);
    // 3.0.11-beta.74: [interface] pack_icons - the panels' icons from the AI texture pack; drawn again once it is read
    packpictures::setIconsOn(config.packIcons);
    hudedit::setLocked(config.lockLayout);
    hudedit::setLayoutOptions(config.layoutGrid, config.layoutGridStep, config.layoutPlaceholders);
    hudedit::setPadSide(config.padLayout && padSide);
    uistyle::setPictures(packpictures::iconsStamp());
    uaui::setMotion(config.uauiMotion);
    uaui::setEffects(config.uauiEffects);
    const unsigned codePage = gameCodePage(config);
    uaui::begin(window, codePage, partsK_, partsW_, partsH_, interfaceLook());
    partsTurn_.laid(whereNow());  // 3.0.27-beta.79 (F189)
    partMark("uaui begin");
    interfaceparts::frame({window, ui, config, effects(), *renderer, map_, iniPath(), settingsReads_, p.foreground,
                           codePage, partsK_, partsW_, partsH_});
    // 3.0.11-beta.108: who of the windows is shown - their stack's order (the last opened on top); 3.0.11-beta.109: one
    // opening where another stands goes beside it (3.0.29-beta.52: before the layout - no frame of it at its old place)
    windowstack::frame(partsW_, partsH_, partsK_);
    partMark("windowstack");
    uaui::end();  // laid out and rendered after its parts' frames
    partMark("uaui end");
    // 3.0.11-beta.75: «Розміщення інтерфейсу» (Ctrl+Shift+L) - over the parts placed this frame
    hudedit::setPerChar(config.layoutPerChar);
    homunai::Choices ai;  // 3.0.11-beta.290: our homunculus and mercenary AI's files and choices
    ai.aggressive = config.homunAggressive;
    ai.defend = config.homunDefend;
    ai.skills = config.homunSkills;
    homunaifiles::apply(config.homunAi, ai);
    hudedit::frame(window, partsK_, partsW_, partsH_);
    partMark("hudedit");
}

// The world's size and light, the frame's profile, the camera for the motion of its pixels
void Context::passView(const Present& p) {
    // 2.5.16: [quality] world_scale - Direct3D 11 draws the world smaller and makes it larger before the interface;
    // Pause draws it whole (the game's own picture to compare with). 3.0.27-beta.72: Direct3D 12 the map's ground and
    // houses (core/small_world); 3.0.28-beta.1: by the slider and keep_fps's last step too
    renderer->setWorldScale(
        enhanced_ ? smallworld::shareOf(smallworld::drawnScale(config.worldScale, keepWorld_), light_) : 1.0);
    renderer->setLight(enhanced_ ? light_.flags : uint8_t(0));  // 2.5.20: Pause shows the game's own picture
    // 3.0.5-beta.2: [debug] profile - the frame's spans too (frame_profile); 3.0.5-beta.6: on while the test runs
    renderer->setProfile(config.profile || test_.running());
    if (!p.upscale || !(p.dlss || p.taa)) return;
    const bool known = passCamera();
    if (known != cameraKnown_) {
        cameraKnown_ = known;
        LOG_INFO("%s: the game's camera %s", p.taa ? "TAA" : "DLSS",
                 known ? "found" : "not in view (no world shown, or another exe)");
    }
}

// What the frame rate decides: the AI pictures and the filtering, «Тест графіки», keep_fps, the light skills, the
// reads made ahead, the profile
void Context::watchRate(const Present& p) {
    // 2.2.1: the AI pictures' kinds as the file says now (a kind off hidden at once; 2.2.2: each kind of sprites
    // too); Pause: none
    const bool aiShown = enhanced_ && !light_.aiHidden;  // 2.5.20: super-light draws none of them
    renderer->setDrawQuality(enhanced_ && !light_.noAnisotropy ? config.anisotropy : 0,
                             enhanced_ && config.alphaToCoverage && !light_.noSupersampling,
                             aiShown ? aiKindsShown(config.aiNow) : uint8_t(0),
                             aiShown ? aiSpritesShown(config.aiNow) : uint8_t(0));
    testFrame(p.foreground);  // 3.0.5-beta.6: «Тест графіки» - its set is effects() below
    keepFrameRate(config, window);
    partMark("keepFrameRate");
    readaheadwin::frame(map_);  // 3.0.22-beta.2: the slow reads kept by map, a map's read ahead off this thread
    loadingahead::frame();      // 3.0.27-beta.78: the next loading picture
    // 3.0.18-beta.186: [frames] light_skills - the game's light skill effects when the frames run short in a crowd
    if (const int fps =
            lightskillswin::frame(config.lightSkills && !config.keepEffects, keepAim(config), p.foreground, map_);
        fps >= 0)
        sayOnScreen(utf8Wide(settings::fmt(say(settings::Text::LightSkillsOnNote),
                                         {std::to_string(fps), std::to_string(keepAim(config))})));
    // 0.87: [debug] profile; 3.0.5-beta.10: and while «Тест графіки» runs - where the game's thread goes on each set
    // (R-5A9BTU: Direct3D 11's «Високі» 63 ms of the processor a frame, nothing sampled with the profile off)
    Profiler::get().run(GetCurrentThreadId(), config.profile || test_.running() || view3dProfiling());
    Profiler::get().watch(GetCurrentThreadId(), window);  // 3.0.11-beta.94: the stall watch (R-3S33MK)
}

// The effects as this moment draws them: the set and the groups made into the switches, the clock, what holds off
void Context::passEffects() {
    EffectSettings fx = effects();
    clockEffects(fx);
    // 3.0.16-beta.37: [effects] hallucination_wave - the character under Hallucination now (its icon 34 in the game's
    // list of the player's icons, 0x728484..0x728488 - FUN_00593d00's)
    if (fx.hallucinationWave && inGameWorld()) {
        uint32_t range[2] = {0, 0};
        if (readGame(0x728484, range, sizeof range) && range[0] && range[1] > range[0] && range[1] - range[0] <= 4096) {
            std::vector<int32_t> icons((range[1] - range[0]) / 4);
            if (!icons.empty() && readGame(range[0], icons.data(), icons.size() * 4))
                fx.hallucinatingNow = std::find(icons.begin(), icons.end(), 34) != icons.end();
        }
    }
    if (!test_.running())  // 3.0.5-beta.6: the test measures the sets as they are
        for (const std::string& k : keepOff_) effect_costs::drop(fx, k);  // 0.76
    compareEffects(fx);
    // 3.0.25-beta.46 (core/sleigh): whether Santa's sleigh can fly now (win/gpu/sleigh: its switch with the seasons,
    // the holiday's days, the night; the 3D view outdoors; Direct3D 12 alone); 3.0.25-beta.48: Ctrl+Shift+S's shift
    // of its clock, the renderer's and the bells' alike
    bool sleighReady = enhanced_ && fx.seasons && fx.holidaySleigh && fx.nightNow >= sleigh::kNightFrom &&
                       camera::wideView() && !map_.empty() && outdoors(map_);
    if (sleighReady) {
        const Startup& st = startup();
        SYSTEMTIME t;
        GetLocalTime(&t);
        sleighReady = st.choice.renderer == Renderer::Uaro && st.choice.api != Api::D3d11 &&
                      holiday::on(fx.holiday, t.wMonth, t.wDay);
    }
    fx.sleighShift = sleighkey::frame(sleighReady);
    // Pause: the game's own picture; 3.0.22-beta.30 (the sky black a moment after Pause): held - the renderer keeps the
    // map's own ground however long Pause lasts (it let it go after 10 s and made it anew after)
    renderer->setEffects(enhanced_ ? fx : effectsHeld());
    audio::setSleigh(sleighReady && fx.holidaySleighBells, fx.sleighShift);  // 3.0.25-beta.46: its bells, their box
    serverNightFrame(enhanced_ && fx.noServerNight);      // 2.6.13: the server's night by the clock and «Ночь»
    mapEntryFrame(config.connection, window);             // 2.6.17: the way onto a map ([connection])
}

// 2.6.11: the minute for all that goes by the hour - the computer's clock, the server's or the player's chosen moment
void Context::clockEffects(EffectSettings& fx) {
    SYSTEMTIME t{};
    GetLocalTime(&t);
    // 2.6.19: «От сервера» - the server's night made a minute, the day going down or coming up a minute long
    const int server = fx.clock == daylight::kClockServer
                           ? serverClock_.minute(serverNightNow(), double(GetTickCount64()) / 1000.0)
                           : -1;
    // 3.0.25-beta.5 (the owner 9.12 «делай все» - the seasons page, item 18): the winter's short day where the
    // map's land has a winter (core/climate), by the month of the season shown
    const float shortDay = fx.seasons && fx.seasonShortDay && !map_.empty()
                               ? climate::shortDayIn(climate::of(map_), seasons::monthFor(fx.season, t.wMonth))
                               : 0.0f;
    applyClock(fx, t.wHour * 60 + t.wMinute, server, shortDay);
    // 3.0.22-beta.24 (the owner 19.11 «делай 1-4», 2): Ctrl+Shift+T - the time running fast in the clock's place
    if (const int lapsed = timelapsewin::frame(fx.clock, fx.dayNow, fx.timelapseSpeed); lapsed >= 0)
        applyLapse(fx, lapsed);
}

// 1.9.3: Tab held in the console - the chosen effect off while it is held (the file as it is, that key 0)
void Context::compareEffects(EffectSettings& fx) {
    const std::string& comparing = console_.comparing();
    if (comparing != consoleOff_) {
        consoleOff_ = comparing;
        std::string text;
        readTextFile(ourFile(layout::File::Ini), text);
        if (!comparing.empty()) {  // 2.2: after the set and the groups - the switch as it comes out, then off
            EffectSettings file = parseConfig(text).effects;
            for (int g = 0; g < kEffectGroups; ++g)  // a group held: all of it off
                if (comparing == std::string("effects.group_") + effect_groups::groupWord(g)) file.groups[g] = false;
            compareFx_ = effect_groups::looksStyled(effect_groups::effective(file, cardLevel()));
            if (const effect_groups::Member* fxm = effect_groups::memberOf(comparing)) compareFx_.*fxm->on = false;
        }
    }
    if (consoleOff_.empty()) return;
    const EffectSettings now = fx;
    fx = compareFx_;
    fx.nightNow = now.nightNow;
    fx.dayNow = now.dayNow;
    fx.hallucinatingNow = now.hallucinatingNow;  // 3.0.16-beta.37
}

// A line per change of the picture's geometry; while the window is being resized at most two a second and the final
// state once it settles (stage 3 review M7); it says when the target could not be made (0.4.1 review).
void Context::tellScale(const Present& p) {
    const SIZE& out = p.out;
    const ScalePlan& plan = p.plan;
    const bool changed = out.cx != lastOut_.cx || out.cy != lastOut_.cy || plan.k != lastPlan_.k ||
                         plan.targetWidth != lastPlan_.targetWidth || plan.targetHeight != lastPlan_.targetHeight ||
                         !(plan.picture == lastPlan_.picture);
    lastOut_ = out;
    lastPlan_ = plan;
    if (changed) {
        char line[320];
        std::snprintf(line, sizeof line,
                      "scale: game %dx%d, output %ldx%ld, s %.3f, r %.2f, k %.3f, target %dx%d%s, picture %dx%d at "
                      "%d,%d, %u reads of the frame so far",
                      shadow.width(), shadow.height(), out.cx, out.cy, plan.s, plan.r, plan.k, plan.targetWidth,
                      plan.targetHeight, scaleMade_ ? "" : " not made", plan.picture.width(), plan.picture.height(),
                      plan.picture.left, plan.picture.top, totalReads_);
        scaleLine_ = line;
    }
    const uint64_t now = GetTickCount64();
    if (changed ? scaleLog_.changed(now) : scaleLog_.due(now)) LOG_INFO("%s", scaleLine_.c_str());
}

gpu::PresentOptions Context::presentOptions(const Present& p) const {
    gpu::PresentOptions o;
    o.vsync = config.vsync && p.waitForVblank;
    o.allowTearing = config.allowTearing;
    // 0.85, [frames] save_power: in the background (another window in front) 15 frames a second, with no map shown
    // (the login, the character select) 60 (light::savePowerFps; 30 before 3.0.11-beta.188)
    // 2.5.20: the battery's; 3.0.28-beta.3: the monitor's while the card has room (core/screen_rate)
    o.fpsLimit = light::fpsLimit(screenrate::limit(config.fpsLimit, screenHz_, config.vsync, screenRate_), light_);
    o.pacerSleeps = light_.pacerSleeps;
    const int idle = light::savePowerFps(p.foreground, !map_.empty());
    if (config.savePower && idle && (o.fpsLimit <= 0 || o.fpsLimit > idle)) o.fpsLimit = idle;
    o.sharpen = enhanced_ && config.sharpen > 0 && !light_.noSharpen ? float(config.sharpen - 1) / 99.0f
                                                                     : -1.0f;  // 1-100 -> CAS 0..1
    o.foreground = p.foreground;
    o.vsyncSetting = config.vsync;
    o.screenshot = p.screenshot;
    o.screenshotWhole = bigShot_ == 1 && !p.screenshot.empty();  // 3.0.13-beta.16: the target at its own size
    o.hdr = config.hdr && enhanced_;  // 0.65: Pause shows the SDR picture
    o.hdrHighlights = config.hdrHighlights;
    o.reflexYield = config.reflexYield;
    o.thirdList = config.thirdList;
    o.screenHz = screenHz_;
    o.crossPresent = config.crossPresent;  // 3.0.19-beta.9: through the screen's card (gpu/cross_present.cpp)
    o.gpuPriority = config.gpuPriority;    // 3.0.27-beta.9 (#290): the 64-bit renderer first at the card in front
    return o;
}

// The sound's place behind other windows, then the renderer's present - or none: a loading picture, a map's change
void Context::showPicture(Present& p) {
    p.options = presentOptions(p);
    if (bigShot_ > 0) --bigShot_;
    gpu::PresentOptions& o = p.options;
    // 0.91: quieter in the background; the crowd's limiter thinned out. 3.0.3-beta.3: the music of the main game
    // window alone, unless [windows] others_music
    // 3.0.24-beta.64 (the owner 29.11 during the full check: «выключить еще и звук»): the volume behind other windows
    // by the window's real place - a game driven over the MCP counts as in front for its frames alone
    const bool reallyFront = !window || GetForegroundWindow() == window;
    soundFrame(reallyFront, mainWindow_ || config.windowOthersMusic, mainWindow_ || config.windowOthersSounds);
    notifier::frame(window, p.foreground, mainWindow_, config);  // 3.0.4-beta.3: whispers and the like from behind
    partMark("notifier");
    // 3.0.2-beta.13 (beta.12's measure: a map's 102 loading pictures waited 1.68 s for their presents, 60 a second):
    // the game's loading picture while a map loads - no frame limit, its present not waited for, and through
    // uaro-render64.exe at most 10 a second (the game draws it anew for each per cent of the map's models)
    bool shown = true;
    const bool loadingNow = mapStarting() || mapLoad_.loading();  // 3.0.2-beta.15: inside the game's map start
    // 3.0.25-beta.21 (RO Classic+'s «no loading screens», the owner's pick 10.12): [interface] seamless_maps - a map
    // changed from the world keeps the world's last picture on the screen while it loads (core/seamless_map), the
    // game's frames without the world after its map start too: Direct3D 12 - here or in uaro-render64.exe - is given
    // none of them (as 3.0.2-beta.13's ten a second), Direct3D 11 draws them and shows none; RTX Remix shows them
    const bool held = seamless_.frame(frameMs_, config.seamlessMaps && !renderer->remix(), loadingNow, frameWorld_);
    if (seamless_.endedMs() >= 0.0)
        LOG_INFO("map %s: the world's last picture stood %.2f s while it loaded%s", mapLoad_.map().c_str(),
                 seamless_.endedMs() / 1000.0,
                 seamless_.endedLong() ? " - the game's loading picture from then on, to the load's end" : "");
    // 3.0.27-beta.75: the map start's own first one too - the game asks for the screen's beat with it (0x559280), and
    // the new map's textures waited behind it for up to 33 ms
    if (loadingNow && (!p.waitForVblank || mapStarting())) {
        o.vsync = false;
        o.fpsLimit = 0;
        o.loading = true;
        loadPace_.of(mapStarts());
        const bool due = loadPace_.shows(frameMs_);  // 3.0.27-beta.75: what the game was let draw, or by the time
        shown = !renderer->remote() || due;
        if (shown && !held) ++loadShown_;
    }
    if (held) {
        shown = renderer->d3d11();
        o.hold = true;
    }
    const double from = qpc::nowMs();  // 3.0.18-beta.161: the renderer's present apart from our own work
    partTimes().mark("before the renderer's present", from);
    if (shown) renderer->present(window, p.out.cx, p.out.cy, p.source, o);
    p.rendererMs = qpc::nowMs() - from;
    partsBegin();  // the renderer's present not one of the driver's parts
    windowSwitch_.presented(light_.other);  // 3.0.3-beta.9: asked to be shown next - its whole picture answers
    if (!firstPicture_) {  // 2.12: the start went well (core/safe_mode)
        firstPicture_ = true;
        LOG_INFO("%s", safe::kFirstPicture);
    }
}

// 2.2.1: the card's work a frame - the counter's, the console's, «Тест графіки»'s, the statistics'
void Context::readCard(Present& p) {
    p.timed = renderer->gpuTiming(p.gpu);
    const GpuTiming* const gpu = p.timed ? &p.gpu : nullptr;
    rendererLoading_ = p.timed && p.gpu.loading;  // 3.0.6-beta.3: «Тест графіки» measures a set once it is done
    fps_.setGpu(gpu);
    // 3.0.4-beta.5: not in the photo mode's picture; 3.0.22-beta.28: the notes neither (Pause's line stood in the
    // owner's recordings)
    fps_.present(window, fpsShown_, photoNow());
    frameStats_.present(uint64_t(qpc::nowMs() * 1000.0));  // 3.0.24-beta.34: the MCP's perf (core/frame_stats)
    if (p.timed) lastGpu_ = p.gpu, lastGpuKnown_ = true;
    if (test_.running()) {  // 3.0.5-beta.6: the card's work of the set shown; the statistics leave the test out
        if (p.timed && p.gpu.serial != testGpuSerial_) {
            testGpuSerial_ = p.gpu.serial;
            test_.gpu(qpc::nowSeconds(), p.gpu.gpuMs, p.gpu.effects);
        }
        return;
    }
    noteUsage(p.foreground, p.out.cx, p.out.cy, gpu);
    // 3.0.22-beta.5 (idea 4): a laptop's frames with «Для ноутбука» and without it, for «Гра»
    laptopframes::frame(startup().computer.battery == 1, p.foreground && !map_.empty(), config, p.options.fpsLimit);
}

// What the console, «Налаштування» and the menu asked for
void Context::takeAsks(const Present& p) {
    // 2.6.22: the map for «Только на этой карте»; 3.0.18-beta.122: «Налаштування» wrote the file too
    const bool written = console_.present(window, p.foreground, iniPath(), config, map_, p.timed ? &p.gpu : nullptr);
    if (optionscardwin::takeChanged() || written) {  // read at once, at the next present
        settingsChecked_ = 0;
        settingsKnown_ = false;
    }
    if (console_.takeTestAsk()) testStart();  // 3.0.5-beta.6
    // 3.0.21-beta.7: the console is the laboratory - «Розмістити інтерфейс» (3.0.11-beta.75) is «Налаштування»'s,
    // and the console's first row leads to «Налаштування»
    if (optionscardwin::takeLayoutAsk()) hudedit::open(window, "«Налаштування»");
    if (console_.takeSettingsAsk()) optionscardwin::open("the console");
    if (detailwin::takeAsk() && !optionscardwin::open("Alt+D")) Console::askOpen();
    if (console_.takeDumpAsk()) modelcensus::dumpAround();  // 3.0.20-beta.22
    switch (menuwin::takeAsk()) {  // 3.0.18-beta.121 (the concept «Ігровий інтерфейс»): the menu's own, its card gone
        case uagfx::menuwin::Action::Settings:  // 3.0.18-beta.122: «Налаштування» (the console while it is off)
            if (!optionscardwin::toggleOpen("the menu")) Console::askOpen();
            break;
        case uagfx::menuwin::Action::Layout: hudedit::open(window, "the menu"); break;
        case uagfx::menuwin::Action::Test: testStart(); break;
        case uagfx::menuwin::Action::Report: menuReport_ = 3; break;  // the shot a few frames on: the menu gone
        default: break;
    }
}

void Context::endPresent(const Present& p) {
    ++stats_.frames;
    partMark("the rest of the present");  // 3.0.18-beta.169: what no mark above took
    partTimes().frame();
    const double ownMs = qpc::nowMs() - p.from - p.rendererMs;
    stats_.ownMs += ownMs;  // 3.0.18-beta.161
    // 3.0.21-beta.8 (R-SPPSF3 «когда открываю Alt-O начинает сильно гудеть на видеокарте вентилятор»): what
    // «Налаштування» costs - the frames a second, the card's work and ours while it was open against the five seconds
    // before, told as it closes
    if (windowLoad_.frame(qpc::nowSeconds(), optionscardwin::shown(), p.timed ? p.gpu.gpuMs : -1.0, ownMs))
        LOG_INFO("options: %s", windowLoad_.told().c_str());
    notePace(p.from, p.rendererMs, p.foreground && !p.options.loading);  // 3.0.19-beta.51
    modelcensus::frame();                             // 3.0.20-beta.1
    readTallyFrame(GetCurrentThreadId());             // the reads of the game's memory: this thread's, a frame
    uapad::clientmem::countOn(GetCurrentThreadId());  // the controller's checks of it likewise
    logStats(false);
}

}  // namespace uagfx::win
