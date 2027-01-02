#pragma once
#include <windows.h>

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "core/finer.hpp"
#include "core/frame_stats.hpp"
#include "core/screen_rate.hpp"
#include "core/card_speed.hpp"
#include "core/check_probe.hpp"
#include "core/check_tour.hpp"
#include "core/effect_costs.hpp"
#include "core/small_world.hpp"
#include "core/light_mode.hpp"
#include "core/load_pace.hpp"
#include "core/map_load.hpp"
#include "core/seamless_map.hpp"
#include "core/glint.hpp"
#include "core/graphics_test.hpp"
#include "core/window_load.hpp"
#include "core/hit_flash.hpp"
#include "core/config.hpp"
#include "core/daylight.hpp"
#include "core/frame.hpp"
#include "core/frame_pace.hpp"
#include "core/image.hpp"
#include "core/json.hpp"
#include "core/mcp.hpp"
#include "core/next_map.hpp"
#include "core/overlay_line.hpp"
#include "core/parts_turn.hpp"
#include "core/pixel.hpp"
#include "core/scale.hpp"
#include "core/throttle.hpp"
#include "core/toggle_key.hpp"
#include "core/usage.hpp"
#include "core/window_panel.hpp"
#include "win/console.hpp"
#include "win/fps_overlay.hpp"
#include "win/gpu/renderer.hpp"
#include "win/gpu/thread_run.hpp"
#include "win/front_game.hpp"
#include "win/map_start.hpp"
#include "win/several_windows.hpp"
#include "win/window_switch.hpp"
#include "win/shadow.hpp"

namespace uagfx::win {

// What the DirectDraw objects share: the global lock (the client asks for DDSCL_MULTITHREADED; Bink may call from
// its own thread), the settings, the renderer, the frame being recorded, the display mode the client sees, the
// window and the CPU copy of the render target.
class Context {
public:
    static Context& get();
    void lock() { EnterCriticalSection(&cs_); }
    bool tryLock() { return TryEnterCriticalSection(&cs_) != FALSE; }  // 3.0.27-beta.50: not held by another thread now
    void unlock() { LeaveCriticalSection(&cs_); }
    // 3.0.24-beta.151: whether this thread is inside one of the driver's DirectDraw calls (holds the lock) - a
    // game's lock is never waited for with it held (win/resource_lock; R-STGQE9)
    bool heldHere() const { return uintptr_t(cs_.OwningThread) == GetCurrentThreadId(); }
    // 3.0.29-beta.82: how many times over - given up as often for such a wait (core/res_lock enterBeside): another
    // thread's DirectDraw calls come in between then, as they do between two of this thread's
    int timesHeld() const { return heldHere() ? int(cs_.RecursionCount) : 0; }

    Config config;
    // 2.2: the effects as drawn - the set and the groups made into the switches (effect_groups::effective). 2.5.11:
    // made once a change of `config` (settingsChanged) - each of the game's draws asks for them, and made anew each
    // time they were 2 % of the game's thread with Direct3D 11
    // 3.0.5-beta.6: while «Тест графіки» runs, the set it shows (the player's file is never written)
    const EffectSettings& effects() const;
    void settingsChanged() {  // `config` replaced
        effectsMade_ = false;
        classicFresh_ = false;
    }
    // 3.0.22-beta.25 (the owner 19.11: «надо переводить полностью в режим старого клиента, с интерфейсом»): the
    // settings the interface's parts take - `config`, or while Pause shows the game's own picture the old client's
    // (core classicLook: every part of the driver's off, the game's own windows back)
    const Config& interfaceConfig();
    // 3.0.4-beta.35: the card's level for the automatic set now - the start's, moved by its speed (core/card_speed)
    int cardLevel() const { return judge().level(); }
    gpu::Renderer* renderer = nullptr;
    FrameRecord record;
    int screenWidth = 0;  // the display mode the client sees: the DESKTOP's in a window, where it never sets one
    int screenHeight = 0;
    // 3.0.27-beta.91 (F221, 27.12: the way's footprints, the ring under the target, the cell under the mouse and the
    // threat's arc nowhere to be seen in a window): the picture the game draws the world in - its render target's;
    // all that is placed among the game's own vertices is counted for it
    int gameWidth() const { return shadow.width() > 0 ? shadow.width() : screenWidth; }
    int gameHeight() const { return shadow.height() > 0 ? shadow.height() : screenHeight; }
    PixelFormat screenFormat = PixelFormat::X8R8G8B8;
    HWND window = nullptr;
    bool windowApplied = false;  // [display] mode is applied at the first present, once the client's size is fixed
    bool firstPicture_ = false;  // 2.12: the first picture logged (core/safe_mode: the start went well)
    bool vblankWaited = false;   // WaitForVerticalBlank came before the next Blt onto the primary
    bool gameFullscreen = false;  // the game asked for DDSCL_FULLSCREEN ([display] mode = auto follows it)
    Shadow shadow;

    bool open(std::string& error);          // the renderer, at DirectDrawCreateEx; false: use another DirectDraw
    void close();                           // the client released DirectDraw: the renderer goes with it
    bool setTarget(int width, int height);  // the renderer's target and the shadow, in the screen format
    void flush();                           // plays the record on the GPU
    // 3.0.3-beta.12: the game's EndScene - the windows' panel into its scene (the game's cursor still in the record,
    // moved over it), then the scene to the GPU
    void endScene();
    // 3.0.11-beta.109 (the concept «Концепция окон и инвентаря», question 5 «да»): the game begins drawing its own
    // windows (win/windows_draw); at its EndScene they and its cursor go over the driver's interface. 3.0.11-beta.185:
    // told as the interface's faces the game filed before them (it files the windows before its scene begins - the
    // record's place then was the frame's start, and the world went over the driver's windows): its interface draws
    // past that many are its windows' (FrameRecord::interfaceDraw); SIZE_MAX not known
    // 3.0.24-beta.3 («Перевіряємо зараз»'s «Є проблема — звіт»): a report as the menu's «Надіслати звіт» asks it (its
    // shot a few frames on, the window gone), its words beginning with `note`
    void askReport(const std::string& note) {
        menuReport_ = 3;
        reportNote_ = note;
    }
    void markGameWindows(size_t facesBefore);
    // 3.0.27-beta.43: of them the NPC's picture alone filed first (win/windows_draw) - its faces end here: at EndScene
    // it goes back over the driver's panels, under its windows
    void markNpcPicture(size_t facesAfter);
    // 3.0.11-beta.190 (R-RCFQHR «строка хп поверх интерфейса»): at the game's BeginScene - its interface list's faces
    // in all (win/windows_draw interfaceFaces): its windows and its cursor are the faces from facesBefore to there; the
    // depth-sorted screen list drawn after them (the bars under the characters) stays under the driver's windows
    void markInterfaceEnd(size_t faces);
    bool readTarget(std::vector<uint32_t>& argb);
    void writeTarget(const Rect& rect, const uint32_t* argb);
    void flushIfFull();  // past FrameRecord::kFlushBytes: play the record now (a map's first frame, big writes)
    // Flip and WaitForVerticalBlank + Blt wait for vblank (when vsync is on); the loading bar's Blt shows at once
    // (spec §4.1), and so does Bink's.
    void present(const Rect& source, bool waitForVblank);
    // 3.0.27-beta.75 (F180): the game's loop over a map's models asks for each per cent (win/load_pictures) whether to
    // draw its loading picture; for one it did not draw, what it wrote into its textures goes on to the renderer
    bool drawsLoadingPicture();
    void loadingPictureLeft();
    bool enhanced() const { return enhanced_; }  // not paused (Pause or Scroll Lock: the game's own picture)
    hit_flash::Flashes flashes;  // 0.96: where hits landed (win/hit_hook.cpp), the monsters there flash
    hit_flash::Monsters monsters;  // 2.7.10: the monsters drawn last frame (Device7::record), each hit given to one
    // 2.7.11, diagnostics (the tester on 2.7.10: every hit «no monster drawn there»): a hit no monster took - the quads
    // drawn about its place over the next two frames go into the log (Device7::record), what they are and why
    struct HitProbe {
        float x = 0, y = 0;
        int frames = 0, lines = 0;
    } hitProbe;
    // 2.7.14: the cards' sparkles of this frame (Device7::record), drawn over the world once its sprites are - before
    // the first interface draw, or at the present (drawSparkles)
    struct Sparkle {
        DrawSetup setup;
        glint::Vertex v[glint::kSparkle];
    };
    std::vector<Sparkle> sparkles;
    // 2.7.25: Ruwach's orbs' heads this frame (device7), each a small ball of light drawn with the sparkles, and the
    // last orb sprite's setup made adding and untextured
    glint::OrbHeads orbHeads;
    DrawSetup orbSetup;
    int orbSprites = 0, orbOwn = 0, orbLogs = 0;  // 2.7.26: a frame's Ruwach sprites, the raised; lines logged
    void drawSparkles();
    void sayOnScreen(const std::wstring& note, bool evenOff = false);  // evenOff: under Pause too

private:
    bool gameWindowsMarked_ = false;      // 3.0.11-beta.109: the game drew its own windows this frame
    size_t gameWindowsFaces_ = SIZE_MAX;  // 3.0.11-beta.185: its interface's faces filed before them
    size_t interfaceFaces_ = SIZE_MAX;    // 3.0.11-beta.190: and in all, at its scene's begin
    size_t pictureFaces_ = SIZE_MAX;      // 3.0.27-beta.43: and with the NPC's picture filed, the first of them
    bool pictureTold_ = false;
    bool gameWindowsTold_ = false;
    int worldInWindowsTold_ = 0;  // 3.0.11-beta.294: the world's draws among the game's windows told
    Context();
    // 3.0.29-beta.50: a present by its steps, in this order (win/context_present) - `Present` what they hand on
    struct Present;
    void endFrame(Present& p);           // the game's frame played
    void presentMinimised();             // then nothing after it
    void placeWindow(const Present& p);  // its mode, once; the several windows' places
    void takeKeys(Present& p);           // the compare key, the counter, the photo mode; the MCP's calls
    void gameRules();                    // the settings of the game's own camera, walk and words
    void studioKeys(const Present& p);
    void askShot(Present& p);
    void sizePicture(Present& p);  // the scale, DLSS, TAA, MSAA
    void layInterface(const Present& p);
    void passView(const Present& p);
    void followMap(bool waitForVblank);
    void watchRate(const Present& p);
    void passEffects();
    void clockEffects(EffectSettings& fx);
    void compareEffects(EffectSettings& fx);
    void tellScale(const Present& p);
    gpu::PresentOptions presentOptions(const Present& p) const;
    void showPicture(Present& p);  // the renderer's present
    void readCard(Present& p);
    void takeAsks(const Present& p);  // of the console, «Налаштування», the menu
    void endPresent(const Present& p);
    bool passCamera();
    void newMap(const std::string& map);
    void tellMapLight() const;
    // One log line every 30 seconds and one at close: frames shown and reads of the frame from the GPU. Reads
    // should stay near 0 while playing: the per-frame Lock must not cause any (Review Focus 1).
    void logStats(bool final);
    // Stage 2 (spec §3.4): uaro-graphics.ini is looked at once a second while the game runs, and what applies now
    // is applied at once.
    void watchSettings();
    // 3.0.18-beta.172: uaro-graphics.ini's place - found once a second by watchSettings, not on the disk each frame
    const std::string& iniPath();
    std::string iniPath_;
    void noteWindow(bool minimized, bool foreground);  // a line when the game's window changes (0.10.1)
    struct Stats {
        unsigned frames = 0;
        unsigned readBacks = 0;
        DWORD since = 0;
        double cpuMs = -1.0;  // 2.5.15: the game's thread's processor time at the window's start (threadCpuMs)
        double ownMs = 0.0;   // 3.0.18-beta.161: the driver's own work at its presents (the renderer's present apart)
    };

    CRITICAL_SECTION cs_;
    Stats stats_;
    // 3.0.19-beta.51 (core/frame_pace): the game's side's long frames; the presents begun and the ones that ran to
    // their end (one cut short leaves the next frame out: its time spans it), the last one's end
    framepace::GameTally pace_;
    uint32_t paceBegun_ = 0, paceEnded_ = 0;
    double paceEnd_ = 0.0;
    bool paceSkipped_ = true;
    // 3.0.19-beta.52 (R-GHP9SJ): the game's draws since the last present (taken at its EndScene and the present); the
    // thread's marks at this present's start and the last one's end - how much of the game's own frame it ran
    uint32_t paceWork_ = 0;
    gpu::RunMark paceRunFrom_, paceRunEnd_;
    gpu::BridgeTimes paceBridge_;  // 3.0.28-beta.42: as at the last present
    void notePace(double from, double rendererMs, bool counts);
    int scaledWidth_ = 0;  // the target size the last scale plan asked for (stage 3)
    int scaledHeight_ = 0;
    int scaledSamples_ = 1;  // and its samples per pixel (stage 4)
    bool scaledUpscale_ = false;  // and whether DLSS draws the world (part 3)
    bool cameraKnown_ = false;    // the game's camera was read last frame (part 3, for the log)
    std::string map_;  // the map the game showed at the last present (AI textures)
    std::string warpsSent_;  // 3.0.25-beta.3: the map whose warps the renderer has (the trodden paths)
    // 3.0.27-beta.69 (core/next_map): the map the player walks to, four times a second - the shown one's ways off it by
    // the reference, what the renderer was told last
    nextmap::Chooser nextMap_;
    std::vector<nextmap::Door> doors_;
    std::string doorsOf_, nextMapSent_;
    ULONGLONG nextMapAt_ = 0;
    void tellNextMap();
    void tellWarps();  // 3.0.29-beta.66: the map's warps to the renderer, once a map
    ULONGLONG mapLightAt_ = 0;  // 3.0.18-beta.5: when to log the light the game holds for the map (0: done)
    // 3.0.2-beta.12: a map's loading measured (watchMapLoad) - the frames over it, the bridge's times and cps.dll's
    // count at its start; 3.0.2-beta.13: its loading pictures and the game's frames apart, the ones shown, the picks
    map_load::Watch mapLoad_;
    SeveralWindows severalWindows_;  // 3.0.3-beta.2: the name in the title, each character's window at its place
    WindowSwitch windowSwitch_;      // 3.0.3-beta.6: the windows' list the games share, the keys that switch them
    panel::FrameSlot panelSlot_;     // 3.0.3-beta.12: the panel into the game's scene at its EndScene, once a frame
    // 3.0.27-beta.79 (F189, core/parts_turn): the interface's parts are drawn as laid out at the last present - not
    // over a map's loading picture (its bar alone, laid out for that very picture) nor over another place's first one
    partsturn::Turn partsTurn_;
    double partsK_ = 0.0;  // the last present's: the target's pixels a game's one, the target's size
    int partsW_ = 0, partsH_ = 0;
    uitheme::Look interfaceLook() const;
    partsturn::Where whereNow() const;
    bool drawOwnParts();  // those of a picture that takes not all of them, drawn; false: it takes all
    void drawInterface(std::vector<Command>& game, std::vector<Command>& picture);
    void drawLate(bool drawnAnew);
    void behind();                   // 3.0.3-beta.12: behind another window, by the clock - what the presents did
    ULONGLONG windowsAt_ = 0;  // 3.0.3-beta.7: checked by the clock (a light window draws 10 frames a second)
    bool checkingWindows_ = false;  // 3.0.3-beta.4: a present from the game's WM_MOVE handler meanwhile skips it
    FrontGame frontGame_;      // 3.0.3-beta.3: which running game is the main one
    bool mainWindow_ = true;   // this one, at the last updateLight
    double frameMs_ = 0.0;  // this present's time (QueryPerformanceCounter, ms)
    uint32_t loadPictures_ = 0, loadShown_ = 0, loadGameFrames_ = 0;
    loadpace::Pace loadPace_;  // 3.0.27-beta.75: which of the game's loading pictures are drawn, which are shown
    double loadAt_ = 0.0;      // 3.0.27-beta.75: the load's first picture (frameMs_'s clock), and what came before it
    MapTimes loadTimes_;
    // 3.0.25-beta.21: [interface] seamless_maps - the world's last picture kept on the screen while a map loads; the
    // frame's world as watchMapLoad saw it (the game's camera on a map's name)
    seamless::Hold seamless_;
    bool frameWorld_ = false;
    gpu::BridgeTimes loadBridge_;
    uint32_t loadInflated_[3] = {};
    bool loadInflatedKnown_ = false;
    unsigned loadPicks_ = 0, loadChecked_ = 0;
    double loadTheirsMs_ = 0.0;
    bool renderScaleNoted_ = false;  // the log has said render_scale is not used with DLSS
    ToggleKey compareKey_;  // Pause or Scroll Lock: every improvement off and on, to compare
    bool enhanced_ = true;
    Config classic_;             // 3.0.22-beta.25: classicLook(config), made when asked after a change
    bool classicFresh_ = false;
    mutable EffectSettings effects_;  // 2.5.11: effects(), made from `config`
    mutable bool effectsMade_ = false;
    EffectSettings madeEffects(const EffectSettings& file) const;  // as drawn: the set, the light modes, thin grass
    // 3.0.5-beta.6 (the user: «есть также идея сделать некий режим теста в игре ... чтобы не стоять кучу времени»):
    // «Тест графіки» from the console (core/graphics_test; win/context_test.cpp) - each set drawn in turn as effects()
    // for the frame alone, the camera written on its path, keep_fps and the card's judge held, the profile cut at the
    // sets, the result's table sent by the settings app (--test-report) and its answer said on the screen
    void testStart();
    void testFrame(bool foreground);  // each present before its effects: the step, the set, the camera; the stops
    void testStop(const char* why);
    void testFinish();  // the last set measured: the player's camera back, the result made a moment later
    void testSend();
    void testWatchSent();
    void testNote(const std::string& utf8);  // the frame counter's line, at once
    // 3.0.5-beta.7: started by the settings app's «Тест графіки» - the test on the first map after kWaitS seconds
    void testCountdown(bool foreground);
    bool testMarkTaken_ = false, testWaiting_ = false;
    double testWaitSince_ = 0.0;
    std::string testWaitMap_;
    EffectSettings testSet(graphics_test::Set s) const;
    graphics_test::Run test_;
    EffectSettings testFx_;
    graphics_test::Pose testStart_;  // the player's camera: the path turns from it, it is eased back at the end
    float testFrom_ = 0.0f, testTo_ = 0.0f;
    std::string testMap_;
    double testLastS_ = 0.0;
    uint32_t testGpuSerial_ = 0;
    bool rendererLoading_ = false;  // 3.0.6-beta.3: its last word (GpuTiming::loading) - a test's set settles on
    int testLeftShown_ = -1;      // the progress line's seconds as last shown
    uint64_t testSendAt_ = 0;     // the result made then: the renderers' last lines in their logs first
    uint64_t testSentUntil_ = 0;  // the settings app's answer looked for till then
    uint64_t testSentLook_ = 0;
    // 2.5.20: the light modes (core/light_mode.hpp) - what they take from `config` now, and the laptop's power
    light::Overrides light_;
    bool onBattery_ = false;
    ULONGLONG powerChecked_ = 0;
    void updateLight();
    ToggleKey fpsKey_;  // 0.54: Ctrl+Shift+F11 - the frame counter
    ToggleKey photoKey_;  // 3.0.4-beta.5: Ctrl+Alt+F12 - the photo mode
    ToggleKey bigShotKey_;  // 3.0.13-beta.16: Ctrl+Alt+F11 - a big shot
    bool photo_ = false;  // the game's interface, the windows' panel and the counter out of the picture
    int photoToldFrames_ = 0;  // 3.0.22-beta.30: the frames after the compare key told in the log (the photo mode's)
    // 3.0.13-beta.16 (the owner's pick 20 of «50 идей»: «Режим скриншота»): Ctrl+Alt+F11 - the frames left of a big
    // shot: the world alone at 200 % (no DLSS, TAA, own interface scale), the target saved whole at the last
    int bigShot_ = 0;
    // 3.0.13-beta.20: [effects] crowd_effects - the character and the party's members here, as the frame began
    std::vector<uint32_t> friends_;
    std::unordered_map<uint32_t, uint64_t> touched_;  // a target a friend hit of late, and when
    float hole_[8] = {};    // 3.0.13-beta.26: the hole round the character (setSeeThrough)
    uint8_t holeFlags_ = 0;  // .30
    bool holeSent_ = false;  // a hole told the renderer - zeros once when it goes
public:
    // the character, a party member here, or one of them hit within 3 s (its effects theirs: a bolt on a monster)
    bool friendOf(uint32_t id) const {
        if (std::find(friends_.begin(), friends_.end(), id) != friends_.end()) return true;
        const auto it = touched_.find(id);
        return it != touched_.end() && GetTickCount64() - it->second < 3000;
    }
    // 3.0.13-beta.26: [effects] fade_models - the hole round the character this frame (Device7::BeginScene)
    void setSeeThrough(const float hole[8], uint8_t flags) {  // .30: flags 1 fade_models, 2 silhouette
        std::copy(hole, hole + 8, hole_);
        holeFlags_ = flags;
    }
    void noteHit(uint32_t source, uint32_t target) {  // 3.0.13-beta.20: from the packets
        if (friends_.empty() || std::find(friends_.begin(), friends_.end(), source) == friends_.end()) return;
        if (touched_.size() > 256) touched_.clear();
        touched_[target] = GetTickCount64();
    }
private:
    bool photoNow() const { return photo_ || bigShot_ > 0; }
    // 2.2.1: the statistics of the settings played with, with the player's leave ([stats] send; core/usage.hpp)
    usage::Recorder usage_;
    usage::Setup usageSetup_;
    bool usageBattery_ = false;  // 3.0.29-beta.43: told of in the statistics
    ULONGLONG usageLast_ = 0, usageSetupAt_ = 0;
    uint32_t usageGpuSerial_ = 0;
    bool usageSafe_ = false;  // 2.2.2: the drawing process made shaders without their newest features
    void noteUsage(bool foreground, long outWidth, long outHeight, const GpuTiming* gpu);
    void writeUsage(const std::string& lines);
    ToggleKey shotKey_;  // 0.54: Ctrl+Shift+F12 - a screenshot at the picture's full size
    ToggleKey reportKey_;  // 2.13: Ctrl+Shift+F10 - the same, and «Нове звернення» with it
    int menuReport_ = 0;   // 3.0.18-beta.121: «Надіслати звіт» in the menu - presents left before its shot
    std::string reportNote_;  // 3.0.24-beta.3: the words a report asked for this way begins with (a check's)
    ToggleKey xrayKey_;  // 2.3: Ctrl+Shift+F9, uaRO Studio's X-ray
    ToggleKey pickKey_, abKey_;  // 2.3: Ctrl+Shift+F8 the texture under the cursor, Ctrl+Shift+F7 its A/B
    uint8_t studioSent_ = 0xFF;  // 2.3: the studio's keys the renderer has
    bool fpsShown_ = false;
    // 0.76: [frames] keep_fps - the frames counted since keepSince_, slow windows in a row, the effects turned off for
    // this game; the effects' costs written for the settings app every half minute
    void keepFrameRate(const Config& config, HWND window);
    void useIdleCard(const Config& config, double fps, double gpuMs, uint64_t now);  // 3.0.28-beta.3
    void watchNewMapTyping();  // 3.0.18-beta.186
    // 3.0.20-beta.80 (the owner: «засветление стен»): the factors uaRO.exe draws its ground with this moment
    // (0x7710E4, E8, EC - FUN_004E5E20) into camera::setGroundFactors, for the own ground's walls; 1 when not read
    void noteGroundFactors();
    bool groundFactorsTold_ = false;
    // 3.0.27-beta.45: where the character stands into camera::setCharacter, with the camera - the low fog's level and
    // what lies round the character, whichever way the 3D view looks; `known` the camera is
    void noteCharacter(bool known);
    static constexpr uint64_t kTypingWatchMs = 5000;
    uint64_t mapCameMs_ = 0;  // when this map came (0: none watched)
    unsigned arrivalsSeen_ = 0;  // 3.0.26-beta.7: the map's starts and moves known (a wing's on the same map too)
    int typingTold_ = 0;
    void watchMapLoad(const std::string& map, bool world, bool picture);  // 3.0.2-beta.12
    uint64_t keepSince_ = 0;
    unsigned keepFrames_ = 0;
    int keepSlow_ = 0;
    int keepAimTold_ = 0;  // 3.0.19-beta.25: keep_fps held to the screen's refresh / the frame limit - told
    // 3.0.24-beta.42 (the owner: «в случае с мсп надо бы такое ограничение снимать»): the last MCP call - the game
    // driven from afar (light::drivenOverMcp) is in front for its frames, its light and its keep_fps
    uint64_t mcpCalledMs_ = 0;
    bool drivenOverMcp() const;
    // 3.0.19-beta.27: the game's thread sampled once a game in the 3D view (view3dProfiling)
    uint64_t view3dSince_ = 0;
    bool view3dProfiled_ = false;
    bool view3dProfiling();
    screenrate::State screenRate_;  // 3.0.28-beta.3: [frames] by_screen
    finer::State finer_;            // likewise [quality] finer
    int screenHz_ = 0;     // 3.0.19-beta.25: the game window's screen's refresh (keepFrameRate's windows), 0 unknown
    int keepAim(const Config& config) const;  // core effect_costs::keepTarget with it
    std::set<std::string> keepOff_;
    smallworld::Cap keepWorld_;  // 3.0.28-beta.1: the world's share for the rest of the game, no effect left
    std::string keepWorldMap_;   // the map it was lowered on
    void lowerWorld(const Config& config, double fps, int aim, double gpuMs);
    effect_costs::MsaaCap keepMsaa_;  // 3.0.24-beta.38: keep_fps's MSAA for the rest of the game (lowered first)
    // 3.0.4-beta.11 (R-EQDYNE «нету травы»): the switches the player turned on in this game, which keep_fps leaves,
    // and its choice said on the screen for 10 s (the frame counter's line)
    std::set<std::string> keepByHand_;
    overlayline::Notes notes_;  // 3.0.22-beta.29: the corner's note - none under Pause (core/overlay_line)
    // 3.0.4-beta.35 (the user: «у людей отключается трава на слабых видеокартах»): a weak card judged by how it draws,
    // over keep_fps's windows - only those on a map the whole window (the game's camera read every frame)
    card_speed::Judge& judge() const;
    void judgeCard(const Config& config, double fps, double gpuMs);
    // 3.0.11-beta.61 (the autopilot): an install's first game - its first minute on the maps into its outcome
    void noteFirstGame(const Config& config, double fps);
    std::vector<double> firstMapFps_;
    bool firstGameNoted_ = false;
    void toggleCompare();  // the compare key's turn (Pause, Scroll Lock) - the MCP's «pause» too
    // 3.0.22-beta.32 (the client's MCP; win/mcp_server, core/mcp): a tool run on the game's thread (win/context_mcp)
    mcp::CallResult mcpCall(const std::string& tool, const json::Value& args);
    void mcpFrame(bool shown);  // 3.0.22-beta.35: each frame, minimised too (`shown` false: no picture)
    // 3.0.24-beta.57 (the plan 2026-11-28-full-check-probe-tour): the full check's jobs, run in the
    // frames (win/context_check; core/check_probe and core/check_tour say each step)
    mcp::CallResult checkCall(const std::string& tool, const json::Value& args);
    void checkFrame(bool minimised);
    std::string checkShotWanted();  // the raw frame the probe asks this frame, "" none
    void probeFrame(uint64_t ms, bool minimised);
    void tourFrame(uint64_t ms);
    void probeTrace();             // the row's trace: the frames, the passes, the windows' words, the logs
    void checkWrite(const std::string& key, const std::string& value);
    void checkLine(const json::Value& row);  // a line of the check file
    checkprobe::Job probe_;
    checktour::Job tour_;
    bool probeOn_ = false, tourOn_ = false, probePhoto_ = false, photoBefore_ = false;
    std::string checkFile_, writeRefused_;
    bool shotWanted_ = false, shotSent_ = false;
    std::vector<uint32_t> frameBefore_, frameAfter_;
    int beforeW_ = 0, beforeH_ = 0, afterW_ = 0, afterH_ = 0;
    std::map<std::string, double> passesBefore_;
    std::map<std::string, uint64_t> printBefore_, printAgain_;  // again: just before the write (its own moves)
    uint64_t logAt_[2] = {0, 0};
    mutable card_speed::Judge judge_{0, true};
    mutable bool judgeMade_ = false;
    bool keepOnMap_ = false;
    uint64_t costsWritten_ = 0;
    FpsOverlay fps_;
    // 3.0.24-beta.34 (the plan 2026-11-27-mcp-full-test): the MCP's perf - the presents of the last
    // minute, the renderer's last half second, the API's words
    framestats::Window frameStats_;
    GpuTiming lastGpu_;
    bool lastGpuKnown_ = false;
    std::string apiLabel_;
    windowload::Watch windowLoad_;  // 3.0.21-beta.8 (R-SPPSF3): what «Налаштування» costs, told as it closes
    Console console_;               // 1.9.3: ~ - the effects' switches over the game
    std::string consoleOff_;        // the effect the console holds off, and the settings without it
    EffectSettings compareFx_;
    daylight::ServerClock serverClock_;  // 2.6.19: the Clock's «От сервера»
    Throttle scaleLog_{500};  // the scale line while the window is being resized (stage 3 review M7)
    SIZE lastOut_{};
    ScalePlan lastPlan_;
    unsigned totalReads_ = 0;  // since start, in the scale line: the start-up calibration came first (review M4)
    std::string scaleLine_;    // the latest scale line: written now, by the throttle later, or at close
    bool scaleMade_ = true;    // whether setScale made that target (0.4.1 review)
    uint64_t settingsChecked_ = 0;  // GetTickCount64 of the last look at uaro-graphics.ini
    bool settingsKnown_ = false;    // its write time and size below are those of the text read last
    FILETIME settingsTime_{};
    uint64_t settingsSize_ = 0;
    unsigned settingsReads_ = 0;  // 3.0.29-beta.44: how many times it has been read ("Settings" builds its rows by it)
    bool minimized_ = false;  // the game's window, as the last present saw it
    bool foreground_ = true;
    uint64_t minimizedAt_ = 0;
    uint64_t behindAt_ = 0;
    int windowLines_ = 0;
};

// Holds the global lock for a scope; every DirectDraw / Direct3D method starts with one.
class Guard {
public:
    Guard() { Context::get().lock(); }
    ~Guard() { Context::get().unlock(); }
    Guard(const Guard&) = delete;
    Guard& operator=(const Guard&) = delete;
};

}  // namespace uagfx::win
