#include "win/fast_clock.hpp"
#include "win/frame_recent.hpp"
#include "win/key_walk.hpp"
#include "win/laptop_frames.hpp"
#include "win/present_watch.hpp"
#include "win/read_ahead.hpp"
#include "win/threat_arc.hpp"
#include "win/exe_hot.hpp"
#include "win/model_census.hpp"
#include "win/game_files.hpp"
#include "win/ground_thin.hpp"
#include "win/tk_mission.hpp"
#include "win/updates_hook.hpp"
#include "win/holiday_hats.hpp"
#include "win/sleigh_key.hpp"
#include "win/view3d.hpp"
#include "win/walk_mode.hpp"
#include "win/upkeep_watch.hpp"
#include "win/context.hpp"

#include "core/address_room.hpp"
#include "core/climate.hpp"
#include "core/seasons.hpp"
#include "core/trees.hpp"
#include "win/dx7/ground_batch.hpp"
#include "win/dx7/game_texels.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include "core/options_card.hpp"
#include "core/part_clock.hpp"
#include "core/effect_costs.hpp"
#include "core/effect_exe.hpp"
#include "core/effect_groups.hpp"
#include "core/first_game.hpp"
#include "core/game_camera.hpp"
#include "core/grid_cell.hpp"
#include "core/ground_way.hpp"
#include "core/merc_ai.hpp"
#include "core/model_census.hpp"
#include "core/layout.hpp"
#include "core/live_config.hpp"
#include "core/outdoors.hpp"
#include "core/holiday.hpp"
#include "core/sleigh.hpp"
#include "core/small_world.hpp"
#include "core/scale.hpp"
#include "core/settings/ini_edit.hpp"
#include "core/settings/schema.hpp"
#include "core/shot_spec.hpp"
#include "core/texture_levels.hpp"
#include "core/ui_motion.hpp"
#include "core/ui_style.hpp"
#include "core/pad_layout.hpp"
#include "core/version.hpp"
#include "win/blind_patch.hpp"
#include "win/teleport_fade.hpp"
#include "win/grid_cell_hook.hpp"
#include "win/chat_patch.hpp"
#include "win/crisp/crisp.hpp"
#include "win/dpi.hpp"
#include "win/effect_hook.hpp"
#include "win/ftol_patch.hpp"
#include "win/text_sizes_hook.hpp"
#include "core/safe_mode.hpp"
#include "win/hit_hook.hpp"
#include "win/map_start.hpp"
#include "win/map_entry_hook.hpp"
#include "win/pick_hook.hpp"
#include "win/sharp_frames.hpp"
#include "win/sharp_specks.hpp"
#include "win/sort_guard.hpp"
#include "win/world_mouse.hpp"
#include "win/server_night.hpp"
#include "win/answer_card.hpp"
#include "win/minimap_proto.hpp"
#include "win/pack_pictures.hpp"
#include "win/client_tables.hpp"  // 3.0.25-beta.28: pumpIcons
#include "win/quest_progress_win.hpp"
#include "win/reference_load.hpp"  // 3.0.25-beta.3: the map's warps (the trodden paths)
#include "win/reference_window.hpp"
#include "win/buff_column.hpp"
#include "win/buff_overlay.hpp"
#include "win/cast_bar.hpp"
#include "win/mob_casts.hpp"
#include "win/chances_watch.hpp"
#include "win/smart_cast.hpp"
#include "win/smooth_camera.hpp"
#include "win/char_block.hpp"
#include "win/char_diary.hpp"
#include "win/exp_bars.hpp"
#include "win/exp_gain.hpp"
#include "win/code_page.hpp"
#include "win/party_frames.hpp"
#include "win/party_panel.hpp"
#include "win/hotbar.hpp"
#include "win/cursor_look.hpp"
#include "win/hud_edit.hpp"
#include "win/ground_items.hpp"
#include "win/homun_ai_files.hpp"
#include "win/hunt_panel.hpp"
#include "win/own_windows.hpp"
#include "win/pad_panels.hpp"
#include "win/recap_window.hpp"
#include "win/collection_window.hpp"
#include "win/quests_window.hpp"
#include "win/collection_watch.hpp"
#include "win/skill_wheel.hpp"
#include "win/mob_card.hpp"
#include "win/mvp_panel.hpp"
#include "win/chat_window.hpp"
#include "win/console_hint.hpp"
#include "win/item_window.hpp"
#include "win/stat_window.hpp"
#include "win/window_stack.hpp"
#include "pad/win/client_memory.hpp"
#include "pad/win/hooks.hpp"
#include "pad/win/runtime.hpp"
#include "win/ground_marks.hpp"
#include "win/pad_assign.hpp"
#include "win/mob_hp.hpp"
#include "win/world_signs.hpp"
#include "win/npc_tag.hpp"
#include "win/equip_window.hpp"
#include "win/npc_talk.hpp"
#include "win/shop_window.hpp"
#include "win/net_smooth.hpp"
#include "win/ammo_sound.hpp"
#include "win/far_bars.hpp"
#include "win/ask_card.hpp"
#include "win/info_card.hpp"
#include "win/cart_window.hpp"
#include "win/char_make.hpp"
#include "win/char_select.hpp"
#include "win/party_setup.hpp"
#include "win/guild_card.hpp"
#include "win/homun_card.hpp"
#include "win/merc_card.hpp"
#include "win/my_shop.hpp"
#include "win/vend_setup.hpp"
#include "win/options_card.hpp"
#include "win/server_card.hpp"
#include "win/social_card.hpp"
#include "win/pet_card.hpp"
#include "win/pick_card.hpp"
#include "win/old_windows.hpp"
#include "win/vend_shop.hpp"
#include "win/next_step.hpp"
#include "win/whisper_setup.hpp"
#include "win/login_card.hpp"
#include "win/site_http.hpp"
#include "win/login_refusal.hpp"
#include "win/macro_card.hpp"
#include "win/tip_window.hpp"
#include "win/emote_window.hpp"
#include "win/command_window.hpp"
#include "win/chatroom_window.hpp"
#include "win/room_window.hpp"
#include "win/detail_window.hpp"
#include "win/popup_window.hpp"
#include "win/whisper_window.hpp"
#include "win/chat_wheel.hpp"
#include "win/osk_window.hpp"
#include "win/msg_box.hpp"
#include "win/menu_window.hpp"
#include "win/net_predict.hpp"
#include "win/net_trail.hpp"
#include "win/net_watch.hpp"
#include "win/pad_carry.hpp"
#include "win/storage_window.hpp"
#include "win/trade_window.hpp"
#include "win/skill_window.hpp"
#include "win/pad_hint.hpp"
#include "win/key_hint.hpp"
#include "win/time_lapse.hpp"
#include "win/pad_tiles.hpp"
#include "win/target_card.hpp"
#include "win/tracker.hpp"
#include "win/notifier.hpp"
#include "win/platform.hpp"
#include "win/shadow_patch.hpp"
#include "core/debug_views.hpp"
#include "win/res_tree_patch.hpp"
#include "win/assumptio_patch.hpp"
#include "win/aura_patch.hpp"
#include "win/ground_stage_patch.hpp"
#include "win/mcp_server.hpp"
#include "win/sound_engine.hpp"
#include "win/sound_hook.hpp"
#include "win/gpu/adapters.hpp"
#include "win/equip_patch.hpp"
#include "win/item_name_guard.hpp"
#include "win/actor_class_guard.hpp"
#include "win/missing_file_box.hpp"
#include "win/skill_sp_gate_patch.hpp"
#include "win/resource_lock.hpp"
#include "win/game_camera.hpp"
#include "win/part_marks.hpp"
#include "win/safe_read.hpp"
#include "win/sprite_hook.hpp"
#include "win/start_screen.hpp"
#include "win/texture_hook.hpp"
#include "win/light_skills.hpp"
#include "win/load_pictures.hpp"
#include "win/loading_ahead.hpp"
#include "win/skill_saves.hpp"
#include "win/loading_bar.hpp"
#include "win/log.hpp"
#include "win/edge_arrow.hpp"
#include "win/low_hp_edge.hpp"
#include "win/uaui.hpp"
#include "win/carry_icon.hpp"
#include "win/uaui_showcase.hpp"
#include "win/thread_time.hpp"
#include "win/ui_cost.hpp"
#include "win/paths.hpp"
#include "win/picture_draw.hpp"
#include "win/profiler.hpp"
#include "win/real_ddraw.hpp"
#include "win/window_mode.hpp"
#include "win/weight_rules.hpp"
#include "win/window_guard.hpp"
#include "win/windows_draw.hpp"
#include "win/wings.hpp"
#include "win/party_marks.hpp"
#include "win/edge_walk.hpp"
#include "win/actor_names.hpp"
#include "win/head_bars.hpp"
#include "win/damage_numbers.hpp"  // 3.0.27-beta.12 (idea 15)

namespace uagfx::win {
namespace {

// 3.0.18-beta.169 (R-45Z47V: the driver's own work at a present grew 2.1 -> 4.7 ms in five minutes): each part of a
// present timed (core/part_clock), the dearest told every 30 s
partclock::Clock g_parts;
// 3.0.27-beta.14 (RO Classic+ idea 11): played with the controller steadily - its own layout, a quarter larger
padlayout::Side g_padSide;

double partNow() {
    static LARGE_INTEGER freq{};
    if (!freq.QuadPart) QueryPerformanceFrequency(&freq);
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return double(t.QuadPart) * 1000.0 / double(freq.QuadPart);
}

std::wstring wideOf(const std::string& utf8) {  // 2.15: a text of strings.cpp for the overlay
    const int n = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), int(utf8.size()), nullptr, 0);
    std::wstring w(size_t(n > 0 ? n : 0), L'\0');
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, utf8.data(), int(utf8.size()), &w[0], n);
    return w;
}

// The window in front, for the log: its class and its program (no title: it may name the player).
std::string foregroundName() {
    const HWND fg = GetForegroundWindow();
    if (!fg) return "no window";
    char cls[64] = "";
    GetClassNameA(fg, cls, sizeof cls);
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    std::string exe = "an unknown program";
    using QueryName = BOOL(WINAPI*)(HANDLE, DWORD, LPSTR, PDWORD);
    static const auto query = reinterpret_cast<QueryName>(
        reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA("kernel32.dll"), "QueryFullProcessImageNameA")));
    if (HANDLE p = query ? OpenProcess(0x1000 /* PROCESS_QUERY_LIMITED_INFORMATION */, FALSE, pid) : nullptr) {
        char path[MAX_PATH];
        DWORD n = MAX_PATH;
        if (query(p, 0, path, &n)) {
            exe = std::string(path, n);
            const size_t slash = exe.find_last_of("\\/");
            if (slash != std::string::npos) exe = exe.substr(slash + 1);
        }
        CloseHandle(p);
    }
    return std::string("\"") + cls + "\" of " + exe;
}

// 3.0.11-beta.102 (the concept «Контроллер в интерфейсе uaRO»: «Курсор при игре с контроллера скрыт и не прыгает;
// двинул мышь — он там, где был»): the game's cursor out of the frame while the controller plays and its stick walks
// by the map's cells (nothing to point at: the arrow on the ground shows the way)
// 3.0.11-beta.217 (core/merc_ai): the mercenary's AI files the game runs - an AI doing nothing where one is missing
void ensureMercAi() {
    const std::string dir = gameDir();
    for (const char* name : {"\\AI\\AI_M.lua", "\\AI\\USER_AI\\AI_M.lua"}) {
        const std::string path = dir + name;
        std::string now;
        if (fileExists(path) && readTextFile(path, now) && !mercai::needsOurs(now)) continue;
        const std::string folder = path.substr(0, path.find_last_of('\\'));
        const bool done = makeFolders(folder) && writeFileAtomic(path, mercai::text());
        LOG_INFO("merc: %s %s - the game's mercenary AI %s", name + 1, done ? "written" : "NOT written",
                 now.empty() ? "was missing" : "had no AI function");
    }
}

void hidePadCursor(FrameRecord& record, PadWalk walk) {
    static bool told = false;
    if (walk != PadWalk::Arrow || !uapad::runtime::look().shown) return;
    int cx = 0, cy = 0;
    if (!readGameCursor(cx, cy)) return;
    const int at = panel::cursorDraw(record, float(cx), float(cy));
    if (at < 0) return;
    record.dropCommand(size_t(at));
    if (!told) {
        told = true;
        LOG_INFO("pad: the game's cursor hidden while the controller plays (the mouse brings it back where it was)");
    }
}

}  // namespace

// 2.2.1: the settings played with, a line a stretch (core/usage.hpp) - with the player's leave only, while the game is
// in front and shows a map; the setup looked at once a second, not each frame.
void Context::noteUsage(bool foreground, long outWidth, long outHeight, const GpuTiming* gpu) {
    const ULONGLONG now = GetTickCount64();
    const double seconds = usageLast_ ? double(now - usageLast_) / 1000.0 : 0.0;
    usageLast_ = now;
    if (!config.statsSend || !foreground || map_.empty() || !renderer) return;
    if (!usage_.begun()) {
        const Startup& s = startup();
        usage::Machine m;
        m.version = kVersion;
        m.card = s.adapter;
        m.api = s.choice.renderer != Renderer::Uaro ? "system" : s.choice.api == Api::D3d11 ? "d3d11" : "d3d12";
        m.vendor = s.vendor;
        m.vramMb = s.vramMb;
        m.level = s.cardLevel;
        m.cpu = s.computer.cpu;  // 2.5.15
        m.cores = s.computer.cores;
        m.threads = s.computer.threads;
        m.ramMb = s.computer.ramMb;
        m.remote = renderer->remote();  // 2.2.2
        LARGE_INTEGER q;
        QueryPerformanceCounter(&q);
        usage_.begin(m, uint64_t(q.QuadPart) * 0x9e3779b97f4a7c15ull ^ (uint64_t(GetCurrentProcessId()) << 32) ^ now);
    }
    if (!usageSetupAt_ || now - usageSetupAt_ >= 1000) {
        usageSetupAt_ = now;
        usage::Setup u;
        u.game = std::to_string(gameWidth()) + "x" + std::to_string(gameHeight());
        u.output = std::to_string(outWidth) + "x" + std::to_string(outHeight);
        u.dlss = config.dlss;
        u.preset = effect_groups::presetToken(config.effects.preset);
        for (int g = 0; g < kEffectGroups; ++g)
            u.groups += std::string(g ? "," : "") + effect_groups::groupWord(g) + ":" +
                        (config.effects.groups[g] ? "1" : "0") + ":" + std::to_string(config.effects.groupStrength[g]);
        const EffectSettings drawn = enhanced_ ? effects() : effectsOff();
        for (int i = 0; i < effect_groups::memberCount(); ++i) {
            const effect_groups::Member& m = effect_groups::members()[i];
            if (drawn.*m.on) u.effects += std::string(u.effects.empty() ? "" : ",") + m.key;
        }
        u.aiKinds = enhanced_ ? aiKindsShown(config.aiNow) : 0;
        u.aiModel = config.ai.model + "/" + config.ai.spriteModel;
        u.fpsLimit = config.fpsLimit;  // 2.2.2
        u.vsync = config.vsync;
        u.safe = usageSafe_;
        usageSetup_ = u;
    }
    double gpuMs = -1.0;
    if (gpu && gpu->serial != usageGpuSerial_) {
        usageGpuSerial_ = gpu->serial;
        gpuMs = gpu->gpuMs;
        usageSafe_ = gpu->safeShaders > 0;
    }
    std::string lines;
    usage_.frame(seconds, outdoors(map_), gpuMs, usageSetup_, lines);
    writeUsage(lines);
}

// The lines to uaro-graphics\usage.jsonl, which the settings app sends and empties; past 4 MB nothing more (the app
// not run for long, or no leave in it any more).
void Context::writeUsage(const std::string& lines) {
    if (lines.empty()) return;
    const std::string path = gameDir() + "\\uaro-graphics\\usage.jsonl";
    WIN32_FILE_ATTRIBUTE_DATA a{};
    const bool full = GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &a) &&
                      (a.nFileSizeHigh || a.nFileSizeLow > (4u << 20));
    if (full) return;
    std::ofstream f(path, std::ios::binary | std::ios::app);
    f.write(lines.data(), std::streamsize(lines.size()));
}

// 3.0.25-beta.7 (the seasons page's 26-27): a part of the winter's interface - [effects] seasons and its own box,
// December to February («Season» → «Winter»: on any day)
static bool winterPart(const EffectSettings& fx, bool part) {
    if (!fx.seasons || !part) return false;
    const int month = seasons::monthFor(fx.season, trees::monthNow());
    return month == 12 || month <= 2;
}

EffectSettings Context::madeEffects(const EffectSettings& file) const {
    // 2.5.20: as the light modes leave them - super-light none, the battery's at most the weak set's
    EffectSettings e = light::effectsOf(effect_groups::effective(file, cardLevel()), light_);
    e = effect_groups::looksStyled(e);  // 3.0.18-beta.183: [effects] skill_looks
    // 3.0.4-beta.35: a card weak by its memory - the grass thinned (its roots on every second row), even raised by its
    // speed; keep_fps thins it too (keepOff_'s grass_thin)
    e.grassThin = startup().memoryLevel == 1;
    e.lean = startup().memoryLevel == 1;  // 3.0.24-beta.43: and the dearest effects' lean ways
    return e;
}

const EffectSettings& Context::effects() const {
    if (test_.running()) return testFx_;  // 3.0.5-beta.6: the set «Тест графіки» shows
    if (!effectsMade_) {
        effects_ = madeEffects(config.effects);
        effectsMade_ = true;
        // 3.0.25-beta.6: the holiday's tree (into Prontera's map as it is read) and the winter's sounds by them
        setHolidayTree(effects_.seasons && effects_.holidayTree, effects_.seasons && effects_.holidaySnowmen,
                       effects_.seasons && effects_.holidayTownTrees, effects_.holiday);
        setHolidayMusic(effects_.seasons && effects_.holidayMusic, effects_.holiday);  // 3.0.25-beta.21
        holidayhatswin::set(effects_.seasons && effects_.holidayHats, effects_.holiday);  // 3.0.25-beta.46
        audio::configureWinter(effects_.seasons, effects_.season, effects_.seasonWind, effects_.seasonCrunch);
    }
    return effects_;
}

void partMark(std::string_view name) { g_parts.mark(name, partNow()); }  // 3.0.18-beta.171

Context& Context::get() {
    static Context c;
    return c;
}

Context::Context() {
    InitializeCriticalSection(&cs_);
    // 3.0.3-beta.11 (the user: «счетчик кадров замер»): the frame counter and the console are windows of their own over
    // all others - hidden when the game window goes behind, not left over another game window with what they last said
    windowSwitch_.onLeave = [this] {
        fps_.hide();
        console_.hide();
    };
    windowSwitch_.onBehind = [this] { behind(); };  // 3.0.3-beta.12
    screenWidth = GetSystemMetrics(SM_CXSCREEN);  // what a windowed client sees until SetDisplayMode
    screenHeight = GetSystemMetrics(SM_CYSCREEN);
}

bool Context::open(std::string& error) {
    if (renderer) return true;
    // 0.40: what the start does, over the game's black window, until the renderer is ready (or is not).
    openStart(findGameWindow());
    struct CloseStart {
        ~CloseStart() { closeStart(); }
    } closeStartAtEnd;
    showStart(start::Progress{start::Stage::Renderer, 0, 0});
    ownWake();  // 3.0.3-beta.9: made before the 64-bit renderer starts - it opens it by this game's process
    gpu::Renderer* r = new gpu::Renderer;
    r->setStartSink([](void*, const start::Progress& p) { showStart(p); }, nullptr);
    bool remote = false;
    const AiSettings ai = light::aiAtStart(config);  // 3.0.27-beta.72: none in super-light with Direct3D 12 either
    // 0.46: Direct3D 11 (graphics cards without Direct3D 12) - none of what needs Direct3D 12 or the 64-bit process.
    const bool d3d11 = startup().choice.api == Api::D3d11;
    if (d3d11) {
        std::string why;
        const std::string shaders = ourFile(layout::File::ShadersD3d11);
        if (!r->createD3D11(shaders, layout::join(gameDir(), layout::kReadyShaders), why)) {
            error = "Direct3D 11: " + why;
            delete r;
            return false;
        }
        remote = true;  // made: no other renderer
        if (config.remix || config.bridge || config.dlss != "off")
            LOG_INFO("Direct3D 11: RTX Remix, the 64-bit renderer and DLSS need Direct3D 12 - off");
        if (drawnByRenderer(effects()))  // 0.46.1; 2.5.9: every effect of Direct3D 12's now
            LOG_INFO("Direct3D 11: the effects are drawn as with Direct3D 12 (the remaster's - parallax, the world "
                     "in the water - with the strong set); DLSS, TAA and the world drawn larger (render_scale over "
                     "100) need Direct3D 12");
    } else if (config.remix) {  // part 4 (test): Direct3D 9 for RTX Remix, its d3d9.dll next to uaRO.exe if there
        const std::string local = gameDir() + "\\d3d9.dll";
        const std::string dll = fileExists(local) ? local : systemDir() + "\\d3d9.dll";
        std::string why;
        remote = r->createRemix(dll, findGameWindow(), why);  // on the game's thread: DirectDrawCreateEx
        if (remote)
            LOG_INFO("remix: drawing through %s (Direct3D 9 fixed function, the world in world space)", dll.c_str());
        else
            LOG_ERROR("remix: %s; drawing with Direct3D 12", why.c_str());
    }
    if (config.frameGeneration && config.dlss == "off")
        LOG_INFO("frame generation %dx: off - it needs NVIDIA DLSS on (Smoothing page)", config.frameGeneration);
    gpu::setChosenAdapter(config.gpu);  // 0.50.2
    // 3.0.4-beta.8 (the user's idea 7): under Wine (Linux, the Steam Deck) the 64-bit renderer's picture would have to
    // cross processes - the game's own process draws, unless [renderer] bridge_wine
    const platform::Facts& where = platformFacts();
    LOG_INFO("platform: %s", platform::describe(where).c_str());
    const bool bridgeWanted = config.bridge || config.dlss != "off" || config.ai.on();
    if (!remote && bridgeWanted && !platform::bridgeAllowed(where, config.bridgeWine))
        LOG_INFO("bridge: not under Wine - its picture would cross processes (no DirectComposition there); DLSS and "
                 "the HD textures need it ([renderer] bridge_wine = 1 to try)");
    // Part 3: the 64-bit renderer - DLSS and the AI textures need it.
    if (!remote && bridgeWanted && platform::bridgeAllowed(where, config.bridgeWine)) {
        gpu::BridgeOptions o;
        o.hostExe = gameDir() + "\\uaro-graphics\\uaro-render64.exe";
        o.gameDir = gameDir();
        o.present = config.bridgePresent;
        o.dpiScale = config.bridgeDpiScale;
        o.logLevel = int(config.logLevel);
        o.logSlot = std::max(1, wlog::slot());  // 3.0.3-beta.1: uaro-render64-<slot>.log beside this game's
        o.dlss = config.dlss;
        o.dlssScale = config.dlssScale;  // 2.4.2
        o.dlssWait = config.dlssWait;    // 3.0.27-beta.95
        o.dlssWidth = config.dlssWidth;
        o.dlssHeight = config.dlssHeight;
        o.dlssModel = config.dlssModel;
        o.dlssJitterInverted = config.dlssJitterInverted;
        o.dlssMotionInverted = config.dlssMotionInverted;
        o.frameGeneration = config.dlss != "off" ? config.frameGeneration : 0;  // it uses DLSS's depth and motion
        o.reflex = config.reflex;  // 2.5.26
        o.shaderVariants = config.shaderVariants;  // 3.0.5-beta.3: Direct3D 12's states' own draw shaders
        o.recordScene = config.recordScene;        // 3.0.17-beta.7: [debug] record_scene
        o.ai = ai;
        o.gpu = config.gpu;
        std::string why;
        remote = r->createRemote(o, why);
        if (remote)
            LOG_INFO("bridge: drawing in uaro-render64.exe (64-bit), pictures: %s", o.present.c_str());
        else
            LOG_ERROR("bridge: %s; drawing in the game's process", why.c_str());
    }
    // 0.39.5; 2.8: uaro-graphics\cache; 3.0.24-beta.36: and uaro-render64.exe's (the same source); 3.0.27-beta.77:
    // before both the update's own
    r->setShaderCache(ourFile(layout::File::Shaders32), ourFile(layout::File::Shaders64),
                      layout::join(gameDir(), layout::kReadyShaders));
    if (!remote && !r->create(error)) {
        delete r;
        return false;
    }
    r->setWake(ownWake());  // 3.0.3-beta.9: the frame limit's wait ends when the window is switched to
    renderer = r;
    renderer->setUiSharp(config.uiFilter == UiFilter::Sharp);
    renderer->setStateCache(config.stateCache);  // 0.88
    if (!config.stateCache) LOG_INFO("Direct3D 11: every state set again each draw ([debug] state_cache = 0)");
    renderer->setMergeDraws(config.mergeDraws);  // 0.90
    renderer->setShaderVariants(config.shaderVariants);  // 2.5.16
    if (!config.shaderVariants)  // 3.0.5-beta.3: Direct3D 12's too
        LOG_INFO("%s: every draw with the one shader for every state ([debug] shader_variants = 0)",
                 d3d11 ? "Direct3D 11" : "Direct3D 12");
    if (!config.mergeDraws && !renderer->remote())  // 2.5: Direct3D 12 in this process gathers them too
        LOG_INFO("each of the game's draws by itself ([debug] merge_draws = 0)");
    renderer->preparePipelines(ourFile(layout::File::Pipelines));
    LOG_INFO("%s renderer on %s", d3d11 ? "Direct3D 11" : "Direct3D 12", renderer->adapterName().c_str());
    fpsShown_ = config.fpsCounter;  // 0.54
    fps_.setLabel(std::string(d3d11 ? "Direct3D 11" : "Direct3D 12") + (config.dlss != "off" ? " + DLSS" : ""));
    apiLabel_ = d3d11 ? "Direct3D 11" : "Direct3D 12";  // 3.0.24-beta.34: the MCP's perf
    // 0.47: the AI textures with Direct3D 11 - the texture pack's pictures, in the game's process (2.5.12: on its own
    // thread, which started them itself).
    // 2.5.20: super-light from the start - no AI picture is drawn: none read either (back with the next start)
    if (config.ai.on() && !ai.on())
        LOG_INFO("AI textures: not started - super-light ([quality] super_light)");
    const bool aiHere =
        d3d11 && ai.enabled && (renderer->remote() || renderer->startAiTextures(gameDir(), ai));
    crisp::setWindowArt(config.windowArt);  // 0.41: before the first twin
    crisp::install(config.crispText);
    // 3.0.18-beta.178 (the owner: «как в игре, только чётко»): the numbers' frames from sharp copies (win/sharp_frames)
    if (config.crispNumbers)
        LOG_INFO("sharp numbers: on - the damage digits, Miss, Guard, Critical!! and Lucky from the game's own "
                 "pictures, xBR four times larger");
    else
        LOG_INFO("sharp numbers: off (crisp_numbers = 0)");
    if (config.numberStyle != NumberStyle::Game)  // 3.0.25-beta.25 (RO Classic+ 8)
        LOG_INFO("number style: %s - the damage digits from edged copies of the game's own",
                 numberStyleToken(config.numberStyle));
    // AI textures (0.13): sprites through the game's sprite cache, cell by cell (sprite_hook.hpp); (0.14) the windows'
    // icons through crisp text's twins. 0.23: the torches' frames are known through it too - whenever the picture is
    // ours (not RTX Remix's), as the torches can be turned on in a running game.
    // 0.46.1: Direct3D 11 draws no torches; 0.47: its AI textures take the sprite frames when they are on.
    const bool cells = ai.on() && (ai.sprites() || ai.effects || ai.icons);
    // 0.61: Direct3D 11 draws the characters' shadows and the torches' light now: they know the sprites by it too.
    const EffectSettings drawn = effects();
    const bool d3d11Hook = (aiHere && cells) || drawn.actorShadows || drawn.torch || drawn.glint ||
                           drawn.hitFlash || drawn.deathFlash ||
                           drawn.bodyTints ||  // 0.95, 0.96, 3.0.16-beta.7, .13: the sprites' kinds
                           config.crispNumbers ||  // 3.0.18-beta.178: the numbers' frames as the game writes them
                           config.numberStyle != NumberStyle::Game;  // 3.0.25-beta.25: and their look
    if (d3d11 ? d3d11Hook : ((cells && renderer->remote()) || !config.remix)) installSpriteHook();
    installEffectHook();  // 0.27: the level 99 aura softer (Device7::record)
    view3dwin::install();  // 3.0.19-beta.6: Ctrl+Shift+V, the 3D view
    groundthin::install();  // 3.0.19-beta.42: the game's far ground cells fewer in it
    exehotwin::install();    // 3.0.19-beta.49: its vertex projection and its faces' sort ours
    modelcensus::install();  // 3.0.20-beta.1: stage 1 of «Модели нашим рендером» - measured, nothing changed
    wings::install();     // 3.0.18-beta.230: the nine headgears' wings (win/wings)
    gamefiles::warmUp(gameDir());  // 3.0.19-beta.44: the game's archives' tables read ahead, off the game's thread
    setFullColour(config.fullColour);  // 2.5.18: the textures in their pictures' own colours
    setFastTextures(config.fastTextures);  // 2.5.20
    setSpriteDyes(config.aiNow.dyes);      // 2.5.23
    if (!config.remix) installTextureHook();
    installMapStartHook();             // 3.0.2-beta.15: a map's loading known whatever its camera holds
    installPickHook(config.fastPick);  // 0.89: the cell under the mouse without testing the whole map
    installSortGuard();                // 3.0.11-beta.148 (R-DEHAHA): the see-through faces' sort, a NaN depth mended
    installWorldMouse();               // 3.0.11-beta.24: the driver's parts are windows for the game's cursor
    installWindowsDraw();              // 3.0.11-beta.53: the replaced windows hidden before the game draws them
    installLoadPictures();             // 3.0.27-beta.75: a map's loading picture ten times a second at most
    loadingahead::install();           // 3.0.27-beta.78: and it unpacked ahead, while the map before is played
    installSkillSaves();               // 3.0.27-beta.76: from map to map only the changed skill levels written
    installWindowGuard();              // 3.0.11-beta.194 (R-ZS5B2D): Enter through a freed window's name
    buffcolumn::installBuffIcons();    // 3.0.11-beta.35: the game's status icons hidden for the buffs' column
    chatwin::install();                // 3.0.11-beta.41: the game's chat lines read for the new chat
    msgboxwin::install();              // 3.0.11-beta.151: the game's message boxes' words caught
    loginrefusal::install();           // 3.0.11-beta.172: the server's refusals of a login in words
    dmgnumwin::install();              // 3.0.27-beta.12 (RO Classic+ idea 15): the damage numbers' own ways
    installFastFtol(config.fastFtol);  // 2.5.20: float to integer without switching the x87
    if (!config.recordEffects)  // 3.0.28-beta.39: an old record is not sent with the reports
        DeleteFileA(layout::join(gameDir(), layout::kEffectCapture).c_str());
    installTextSizes();                // 3.0.28-beta.37: the game's words measured once
    installChatFix();                  // 2.6.12: Enter in the chat box while a map loads (R-PVF8AV)
    installShadowFix();                // 3.0.4-beta.9: a shadow drawn while a map loads (R-VBDSCP)
    installAuraFix();                  // 3.0.22-beta.31: a level 99's teleport on the same map (R-JBG5MM)
    installAssumptioGlowFix();         // 3.0.26-beta.24: Assumptio's glow after a buffer NPC's cast
    installGroundStageFix();           // 3.0.24-beta.31: the ground's light map stage whole (R-F4GZ3T)
    installResTreeFix();               // 3.0.23-beta.4: malangdo's entry (R-WS4ETW, R-NE7JVF)
    installWearGuard();                // 3.0.18-beta.174: an item worn at more places than the game takes (R-ZGN2US)
    installItemNameGuard();            // 3.0.24-beta.136: an item with no shown name (R-SRDKYB)
    actorclassguard::install();        // 3.0.24-beta.151: a player's figure sent a class with no name (R-NX46YS)
    resourcelock::install();           // 3.0.24-beta.151: the game's cache under its own lock (malangdo)
    missingfilebox::install();         // 3.0.24-beta.157: no box for a minimap's missing picture (mal_in02)
    installSkillSpGateFix();           // 3.0.24-beta.161: skills at 0 SP usable (Item Appraisal, Prepare Potion)
    installBlindFix();                 // 2.6.18: blindness's darkness over the whole screen (R-MCVUC8)
    installGridCell();                 // 3.0.11-beta.215: no cell under the mouse while the controller plays
    ensureMercAi();                    // 3.0.11-beta.217: AI\AI_M.lua - hiring a mercenary errored without it
    installHitHook();                  // 0.96: the hits' sounds (the flash itself is effects.hit_flash)
    weightrules::install();            // 3.0.11-beta.202: the game's line about the weight at uaRO's 70 %
    renderer->setIconSink(&crisp::iconReady, nullptr);
    // 3.0.24-beta.159 (R-SC9HX6): the near ring's left-out models - the game's own of them hidden in the 3D view
    renderer->setLeftOutSink(
        [](void*, const std::string& map, const float* places, size_t count) {
            modelcensus::leftOutCame(map, places, count);
        },
        nullptr);
    // 3.0.25-beta.29 (R-3GTWBA): the nodes the renderer has none of given back to the game
    renderer->setUnknownModelsSink(
        [](void*, const uint32_t* ids, size_t count) { modelcensus::unknownCame(ids, count); }, nullptr);
    renderer->setGameTexels(&dx7::gameTexels, nullptr);  // 3.0.20-beta.82 (R-9VCE45)
    renderer->setGameDir(gameDir());  // 0.25: the maps' files (uaro-render64.exe has the folder already)
    crisp::setAiIcons(ai.on() && ai.icons && (renderer->remote() || aiHere) && config.crispText, ai.uiPieces);
    dropFolder(layout::join(gameDir(), layout::kPortraits), "*.bgra");  // 3.0.27-beta.77: the characters' snapshots
    return true;
}

void Context::close() {
    Profiler::get().stop();  // 0.87
    if (usage_.begun()) {  // 2.2.1: the last stretch of the statistics, the game ending
        std::string lines;
        usage_.close(lines);
        writeUsage(lines);
    }
    flush();
    if (scaleLog_.pending()) LOG_INFO("%s", scaleLine_.c_str());  // the last change, before the final stats
    logStats(true);
    crisp::uninstall();  // the game's methods back; the twins' textures go before the renderer
    delete renderer;     // waits for the GPU
    renderer = nullptr;
    record.reset();
    window = nullptr;
    windowApplied = false;
    scaleLog_ = Throttle(500);
    scaledWidth_ = scaledHeight_ = 0;
    scaledSamples_ = 1;
    scaledUpscale_ = false;
    scaleMade_ = true;
    lastOut_ = SIZE{};
    lastPlan_ = ScalePlan{};
}

bool Context::setTarget(int width, int height) {
    if (renderer) renderer->setWindow(window);
    if (!renderer || !renderer->setTarget(width, height)) return false;
    scaledWidth_ = width;  // the renderer is back at the game's size until the next present
    scaledSamples_ = 1;    // and at one sample per pixel
    scaledUpscale_ = false;
    scaledHeight_ = height;
    scaleMade_ = true;     // that target exists (0.4.2 review)
    record.reset();
    installShadowHandler();
    if (!shadow.resize(width, height, screenFormat)) {
        LOG_ERROR("cannot allocate the %dx%d CPU copy of the target", width, height);
        return false;
    }
    return true;
}

namespace {
// 3.0.27-beta.90 (F221): the way's draw (win/ground_way) in the frame as it goes to the renderer - once in 5 seconds
void tellWay(const FrameRecord& r) {
    static ULONGLONG at = 0;
    if (GetTickCount64() - at < 5000) return;
    for (size_t i = 0; i < r.commands().size(); ++i) {
        const Command& c = r.commands()[i];
        if (c.type != Cmd::Draw || r.draws()[c.index].effectId != uagfx::groundway::kDrawId) continue;
        at = GetTickCount64();
        size_t later = 0;  // the world's draws after it
        for (size_t k = i + 1; k < r.commands().size(); ++k)
            later += r.commands()[k].type == Cmd::Draw && !r.commands()[k].ui;
        LOG_DEBUG("ground way: in the frame sent - command %zu of %zu, the interface from %zu, %zu of the world's "
                  "draws after it", i, r.commands().size(), r.firstInterface(), later);
        return;
    }
}
}  // namespace

void Context::flush() {
    if (!renderer || record.empty()) return;
    // Also when execute throws (out of memory): played again, the record's draws would show twice (0.5.2 review 2c).
    struct Done {
        Context& c;
        ~Done() {
            c.record.reset();
            c.shadow.gpuChanged();
        }
    } done{*this};
    // Part 4: the world goes back into world space with the camera of this frame; 0.19: the modern water draws its
    // waves and reflections in the world, with the same camera; 0.23, 0.24: the torches' flicker and the smoke's
    // wisps keep to their places in the world with it; 0.25, 0.28: the map file's lamps and fireflies stand in it.
    // 0.46.1: Direct3D 11 draws none of them.
    if (wlog::enabled(LogLevel::Debug)) tellWay(record);  // 3.0.27-beta.90 (F221)
    const EffectSettings fx = effects();
    // 1.8.4: every effect the renderer draws itself - the grass, the living world, the materials... need the camera
    // too (only the older ones were listed: alone, the newer ones went without it)
    const bool world = drawnByRenderer(fx);
    // 2.5: Direct3D 11 takes it too - its water (0.99, never given it until now), haze, sky and weather
    // 3.0.20-beta.9: and the game's still models by the renderer ([view3d] own_models) - placed by this camera
    // 3.0.22-beta.30 (the owner's video session: «при включении Pause ... мелькают странные ракурсы сверху»): under
    // Pause too - the renderer kept the 3D view's last camera all Pause long (its sky and haze over the old picture)
    if (renderer->remix() || !enhanced_ || world || config.view3dOwnModels) {
        float view[12];
        float targetZ = 0;
        const bool known = readGameCamera(view);
        if (!known || !readCameraTargetDepth(targetZ)) targetZ = 0;
        noteGroundFactors();  // 3.0.20-beta.80
        noteCharacter(known);  // 3.0.27-beta.45
        renderer->setCamera(known, view, targetZ);
    }
    // 3.0.13-beta.26: [effects] fade_models - the hole round the character, told while there is one
    const bool hole = enhanced_ && hole_[3] > 0.0f;
    if (hole || holeSent_) {
        const float none[8] = {};
        renderer->setSeeThrough(hole ? hole_ : none, hole ? holeFlags_ : uint8_t(0));
        holeSent_ = hole;
    }
    modelcensus::beforeRecord();  // 3.0.20-beta.4: the frame's nodes left out of the game's draw, before its draws
    renderer->execute(record);
}

bool Context::readTarget(std::vector<uint32_t>& argb) {
    flush();
    ++stats_.readBacks;
    ++totalReads_;
    return renderer && renderer->readTarget(argb);
}

void Context::writeTarget(const Rect& rect, const uint32_t* argb) {
    record.writeTarget(rect, argb);
    flushIfFull();
}

double Context::nowMs() const {
    static LARGE_INTEGER freq{};
    if (!freq.QuadPart) QueryPerformanceFrequency(&freq);
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return double(t.QuadPart) * 1000.0 / double(freq.QuadPart);
}

void Context::flushIfFull() {
    if (record.full()) flush();
}

bool Context::drawsLoadingPicture() {
    Guard guard;
    loadPace_.of(mapStarts());
    return loadPace_.draws(nowMs());
}

void Context::loadingPictureLeft() {
    Guard guard;
    if (loadpace::sends(record.pendingBytes())) flush();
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

void Context::updateLight() {
    const ULONGLONG now = GetTickCount64();
    if (!config.batterySaver) {
        onBattery_ = false;
    } else if (!powerChecked_ || now - powerChecked_ >= 3000) {  // a cable pulled out is seen within 3 seconds
        powerChecked_ = now;
        SYSTEM_POWER_STATUS p{};
        onBattery_ = GetSystemPowerStatus(&p) && p.ACLineStatus == 0;
    }
    // 3.0.3-beta.3: several game windows - the ones not played in light, while another one is the main;
    // 3.0.3-beta.9: one asked to be shown next draws whole behind it, one wholly behind another one 2 frames a second
    const bool foreground = !window || GetForegroundWindow() == window || drivenOverMcp();  // 3.0.24-beta.42
    mainWindow_ = frontGame_.main(foreground) || windowSwitch_.summoned(foreground);
    const light::Role role = mainWindow_              ? light::Role::Main
                             : windowSwitch_.hidden() ? light::Role::Hidden
                                                      : light::Role::Other;
    const light::Overrides o = light::overridesOf(config, onBattery_, role);
    if (o == light_) return;
    if (o.other && (!light_.other || o.fpsMax != light_.fpsMax))
        LOG_INFO("windows: another game window is the main one - this one light: no effects, AI pictures or DLSS, "
                 "half the render scale, %d frames a second%s",
                 o.fpsMax, role == light::Role::Hidden ? " (wholly behind another game window)" : "");
    else if (!o.other && light_.other)
        LOG_INFO("windows: the main game window - the settings as the file has them");
    if (o.superLight != light_.superLight)
        LOG_INFO("super-light: %s", o.superLight ? "on - no effects, no AI pictures, the map's ground and houses at "
                                                   "half size, their textures as their colour alone where they have "
                                                   "mip levels, no DLSS; Direct3D "
                                                   "11: the characters at half size with them, 16-bit"
                                                 : "off - the settings as the file has them");
    if (o.battery != light_.battery) {
        if (o.battery)
            LOG_INFO("battery saver: on the battery - %d frames at most, the effects at most the weak set's, the world "
                     "at 75 %% at most", o.fpsMax);
        else
            LOG_INFO("battery saver: %s - the settings as the file has them",
                     config.batterySaver ? "on the mains" : "off");
    }
    light_ = o;
    effectsMade_ = false;  // effects() made again
}

// 2.7.14: the cards' sparkles (Device7::record) - added light of their own kind: no soft particle (2.7.14)
void Context::drawSparkles() {
    for (const Sparkle& s : sparkles) {
        DrawCmd cmd;
        cmd.state = record.addState(s.setup);
        cmd.effect = uint8_t(effect_exe::Kind::Glint);
        cmd.primitive = d3d7::PT_TRIANGLELIST;
        cmd.fvf = d3d7::FVF_TL1;
        record.draw(cmd, s.v, glint::kSparkle, nullptr, 0);
    }
    sparkles.clear();
    if (orbSprites > 0 && orbLogs < 3) {  // 2.7.26: which of Ruwach's sprites the ball is on, the first frames
        ++orbLogs;
        const glint::OrbHeads::Head* h = orbHeads.heads().empty() ? nullptr : &orbHeads.heads()[0];
        LOG_INFO("orbs of light: %d of Ruwach's sprites, %d of them up in the air (the others its shadows); the head "
                 "%.0f pixels across, alpha %.2f, at %.0f,%.0f",
                 orbSprites, orbOwn, h ? h->size : 0.0f, h ? h->alpha : 0.0f, h ? h->x : 0.0f, h ? h->y : 0.0f);
    }
    orbSprites = orbOwn = 0;
    for (const glint::OrbHeads::Head& h : orbHeads.heads()) {  // 2.7.25
        glint::Vertex v[glint::kOrb];
        glint::orb(h.x, h.y, h.z, h.rhw, h.size, v);
        DrawCmd cmd;
        cmd.state = record.addState(orbSetup);
        cmd.effect = uint8_t(effect_exe::Kind::Glint);
        cmd.primitive = d3d7::PT_TRIANGLELIST;
        cmd.fvf = d3d7::FVF_TL1;
        record.draw(cmd, v, glint::kOrb, nullptr, 0);
    }
    orbHeads.clear();
}

void Context::markGameWindows(size_t facesBefore) {
    Guard guard;
    if (gameWindowsMarked_) return;  // the first time a frame
    gameWindowsMarked_ = true;
    gameWindowsFaces_ = facesBefore;
}

void Context::markNpcPicture(size_t facesAfter) {
    Guard guard;
    if (pictureFaces_ == SIZE_MAX) pictureFaces_ = facesAfter;  // the first time a frame, as its windows' mark
}

void Context::markInterfaceEnd(size_t faces) {
    Guard guard;
    interfaceFaces_ = faces;
}

uitheme::Look Context::interfaceLook() const {
    uitheme::Look look = lookOf(config);
    look.winter = winterPart(effects(), effects().seasonUi);  // 3.0.25-beta.7: winter's frost on the windows
    return look;
}

partsturn::Where Context::whereNow() const { return {mapStarts(), mapStarting(), inGameWorld()}; }

bool Context::drawOwnParts() {
    switch (partsTurn_.of(whereNow())) {
        case partsturn::Parts::All: return false;
        case partsturn::Parts::LoadingBar:
            if (partsK_ <= 0.0) break;  // no present yet
            uaui::begin(window, true, gameCodePage(config), partsK_, partsW_, partsH_, interfaceLook());
            uaui::anew();  // 3.0.27-beta.80 (F191): the bar alone, not a panel's size corner under the pointer
            loadingbarwin::frame(interfaceConfig().loadingBar, partsK_, partsW_, partsH_);
            uaui::end();
            uaui::draw(record, *renderer, uaui::Layer::Top);
            break;
        case partsturn::Parts::Pointer:
            hidePadCursor(record, config.padWalk);
            cursorlook::draw(record, *renderer);
            break;
    }
    return true;
}

void Context::endScene() {
    // 3.0.3-beta.12 (the user's R-KVTEMT: «всеравно курсор не видно»): the scene goes to the GPU here, before the
    // present - beta.9's and beta.11's panel, put in at the present, found no cursor in an empty record and covered it
    const uint32_t sceneWork = record.takeWork();
    paceWork_ += sceneWork;  // 3.0.19-beta.52: the game's draws, for the frame's pace
    const bool drawn = sceneWork > 0;
    // 3.0.11-beta.215: the next frames' cell under the mouse - none while the cursor is hidden (hidePadCursor's rule)
    // 3.0.16-beta.7: [interface] mouse_cell - the game's cell hidden, ours drawn (win/ground_marks)
    hideGridCell(gridcell::hides(config.padWalk == PadWalk::Arrow, uapad::runtime::look().shown) ||
                 interfaceConfig().mouseCell);  // 3.0.22-beta.25: the old client's cell under Pause
    if (photoNow()) {  // 3.0.4-beta.5: the photo mode - the world alone (.16: a big shot)
        const size_t dropped = record.dropInterface();
        // 3.0.22-beta.30 (the owner's video session: «выключается режим фото: возвращаются чат и окна» after Pause):
        // the first frames after the compare key - what the photo mode left out of them
        if (photoToldFrames_ > 0) {
            --photoToldFrames_;
            LOG_INFO("photo mode: %zu of the game's interface draws left out of a frame after the compare key (the "
                     "driver's windows not drawn)", dropped);
        }
    }
    if (drawn && renderer && !photoNow() && partsTurn_.of(whereNow()) == partsturn::Parts::All)
        buffoverlay::draw(record, *renderer);  // 3.0.4-beta.6: the buffs' times
    const bool parts = panelSlot_.endScene(drawn) && renderer && !photoNow();
    if (parts && drawOwnParts()) {  // 3.0.27-beta.79 (F189): a map's loading picture, another place's first one
        record.takeWork();
    } else if (parts) {
        hidePadCursor(record, config.padWalk);  // 3.0.11-beta.102: no cursor while the controller plays
        // 3.0.11-beta.109 (the concept «Концепция окон и инвентаря», question 5 «да»): the game's own windows (the ones
        // the driver does not draw anew - the arrows' list, the storage, the trade, its options) and its cursor out of
        // the frame while the driver's interface is drawn, back after the driver's windows: over them
        // 3.0.11-beta.185: from its interface's draw past the faces it filed before its windows - the world and the
        // names over the heads, the chat's balloons stay under the driver's windows
        // 3.0.11-beta.190 (R-RCFQHR): to the interface list's end - the depth-sorted screen list after it (the bars
        // under the characters) stays under the driver's windows
        // 3.0.27-beta.43: the NPC's picture, the first of them, back over the panels and under the driver's windows
        std::vector<Command> game, picture;
        size_t sorted = 0;
        if (gameWindowsMarked_ && gameWindowsFaces_ != SIZE_MAX) {
            const size_t from = record.interfaceDraw(gameWindowsFaces_);
            const size_t to = interfaceFaces_ != SIZE_MAX && interfaceFaces_ >= gameWindowsFaces_
                                  ? record.interfaceDraw(interfaceFaces_)
                                  : record.commands().size();
            sorted = record.commands().size() - std::min(to, record.commands().size());
            const size_t mid = pictureFaces_ != SIZE_MAX && pictureFaces_ > gameWindowsFaces_
                                   ? record.interfaceDraw(pictureFaces_)
                                   : from;
            size_t world = 0;  // 3.0.11-beta.294 (R-WTXHXN): the world's draws among them stay under the panels
            FrameRecord::TakenInterface taken = record.takeInterface(from, mid, to, world);
            game = std::move(taken.over);
            picture = std::move(taken.under);
            if (!picture.empty() && !pictureTold_) {
                pictureTold_ = true;
                LOG_INFO("windows: the NPC's picture (%zu draws) under the driver's windows, over its panels",
                         picture.size());
            }
            if (world > 0 && worldInWindowsTold_ < 5) {
                ++worldInWindowsTold_;
                LOG_INFO("windows: %zu of the world's draws among the game's own windows (from its interface draw "
                         "%zu, %zu faces filed before them%s) - kept under the driver's interface",
                         world, from, gameWindowsFaces_,
                         interfaceFaces_ == SIZE_MAX ? ", its interface list's end not known" : "");
            }
        }
        // 3.0.11-beta.193 (R-9RSSAW): the game's cursor is among them - while they are out, a part looking for it
        // (panel::cursorDraw, to stay under it) finds none, not the bar under the mouse
        record.setCursorAside(!game.empty() || !picture.empty());
        if (!game.empty() && !gameWindowsTold_) {
            gameWindowsTold_ = true;
            LOG_INFO("windows: the game's own windows and its cursor (%zu draws) over the driver's interface; the "
                     "world, the %zu faces filed before them (the names, the balloons) and %zu after its interface "
                     "list (the bars under the characters) under it",
                     game.size(), gameWindowsFaces_, sorted);
        }
        lowhpedge::draw(record, *renderer);     // 3.0.11-beta.50: the low HP edge, there too
        uaui::draw(record, *renderer, uaui::Layer::World);  // 3.0.18-beta.38: uaUI's over the world
        groundwin::draw(record, *renderer);  // 3.0.11-beta.283: the items on the ground named, under the bars
        worldsigns::draw(record, *renderer);  // 3.0.16-beta.7: the shops' and the rooms' signs
        mobhpwin::draw(record, *renderer);      // 3.0.11-beta.95: the monsters' HP bars, under the cast
        npctagwin::draw(record, *renderer);     // 3.0.11-beta.256: the controller's NPC plate
        expgainwin::draw(record, *renderer);    // 3.0.11-beta.237: a kill's experience over the monster
        castwin::draw(record, *renderer);       // 3.0.11-beta.48: the cast over the hero, under the panels
        minimapproto::draw(record, *renderer);  // 3.0.11-beta.1: the new minimap (prototype)
        trackerwin::draw(record, *renderer);    // 3.0.11-beta.70: the tracker (under the buffs' tips)
        buffcolumn::draw(record, *renderer);    // 3.0.11-beta.35: the buffs' column under it
        charpanel::draw(record, *renderer);     // 3.0.11-beta.36
        uaui::draw(record, *renderer);          // 3.0.18-beta.7: uaUI's parts (beta.27: once - it was twice)
        targetpanel::draw(record, *renderer);   // 3.0.11-beta.38: the target's card
        partywin::draw(record, *renderer);      // 3.0.11-beta.39: the party's panel
        merccardwin::blockDraw(record, *renderer);  // 3.0.11-beta.216: the mercenary's block
        huntwin::draw(record, *renderer);  // 3.0.11-beta.278: «Полювання»
        mvpwin::draw(record, *renderer);  // 3.0.11-beta.280: the bosses' timers
        mobcardwin::draw(record, *renderer);  // 3.0.11-beta.279: the monster's card
        hotbarwin::draw(record, *renderer);     // 3.0.11-beta.40: the hotbar
        chatwin::draw(record, *renderer);       // 3.0.11-beta.41: the chat
        expbars::draw(record, *renderer);       // 3.0.11-beta.236: the experience's strip at the bottom
        minimapproto::drawBig(record, *renderer);  // 3.0.11-beta.201: the big map over the panels, under the windows
        if (!picture.empty()) record.putBack(picture);  // 3.0.27-beta.43
        // 3.0.11-beta.108: «Речі», «Характеристики», «Навички», «Спорядження», the NPC talk, the shop and «Довідник»
        // in their stack's order - the last opened or clicked in on top (they were each in a place of its own)
        windowstack::draw(record, *renderer);
        uaui::draw(record, *renderer, uaui::Layer::Windows);  // 3.0.18-beta.27: uaUI's windows over the panels
        minimapproto::drawBig(record, *renderer, true);  // 3.0.11-beta.260: or over them, raised by a press
        itemswin::drawToast(record, *renderer);   // 3.0.11-beta.112: «+N …» of a thing come into the bag
        loginwin::drawToast(record, *renderer);   // 3.0.11-beta.175: «… додано на полицю»
        loginwin::drawVeil(record, *renderer);    // 3.0.11-beta.203: «Вхід у гру…» over the way in
        if (!game.empty()) record.putBack(game);  // 3.0.11-beta.109: the game's own windows over them
        record.setCursorAside(false);
        answercard::draw(record, *renderer);  // 3.0.9-beta.4: the developer's answer
        windowSwitch_.draw(record, *renderer);
        padtileswin::draw(record, *renderer);   // 3.0.11-beta.90: the controller's windows' tile
        padassignwin::draw(record, *renderer);  // 3.0.11-beta.91: «Призначити»
        padcarrywin::draw(record, *renderer);   // 3.0.11-beta.121: the carried thing over its place
        chatwheelwin::draw(record, *renderer);  // 3.0.11-beta.214: the chat wheel (the Talk button held)
        oskwin::draw(record, *renderer);        // 3.0.11-beta.214: the on-screen keyboard
        padhintwin::draw(record, *renderer);    // 3.0.11-beta.92: the controller's hint line
        hudedit::draw(record, *renderer);       // 3.0.11-beta.75: the parts' frames while they are placed
        uaui::draw(record, *renderer, uaui::Layer::Top);  // 3.0.18-beta.69: over everything of ours (the veil)
        carryicon::draw(record, *renderer);  // 3.0.18-beta.91: a dragged thing's icon over the windows
        cursorlook::draw(record, *renderer);    // 3.0.11-beta.198: the interface's cursor over all of it
        record.takeWork();  // the driver's own draws are not the game's
    }
    gameWindowsMarked_ = false;  // 3.0.11-beta.109: the next frame's own
    interfaceFaces_ = pictureFaces_ = SIZE_MAX;
    flush();
}

// 3.0.3-beta.12 (R-KVTEMT: «звуки со второго окна слышно»): a game window behind another one - on its full screen the
// game no longer presents there, and what its presents did stopped with them: its sounds' fade (the background's
// volume, the other windows quiet) and its entry for the other windows' panels (its HP and SP)
void Context::behind() {
    Guard guard;
    if (!window || !renderer) return;
    if (!checkingWindows_ && GetTickCount64() - windowsAt_ >= 250) {
        windowsAt_ = GetTickCount64();
        checkingWindows_ = true;
        windowSwitch_.check(window, false, readOwnName(), config);
        checkingWindows_ = false;
    }
    mainWindow_ = frontGame_.main(false);
    soundFrame(false, mainWindow_ || config.windowOthersMusic, mainWindow_ || config.windowOthersSounds);
    // 3.0.25-beta.41 (the MCP check 11.12: «notify: the game behind - told from now» ten times a second): in front
    // while driven over the MCP, as its presents say (drivenOverMcp) - this timer and they took turns till now
    notifier::frame(window, drivenOverMcp(), mainWindow_, config);  // 3.0.4-beta.3
    answercard::behind(window);                                       // 3.0.9-beta.4: a new answer told from behind
    // 3.0.26-beta.13 (R-B3F24Y, R-QCJNUC: one tester's full screen, «Одразу в гру» and away at once): the way onto a
    // map - a quick restart's held selection, its pings - lived in the presents: behind, the selection never went and
    // the character server closed the quiet connection a minute on; the game's login loop polls its connection behind
    // too (uaRO.exe 0x5A0180 - only its drawing is skipped), so what is queued here goes out
    mapEntryFrame(config.connection, window);
    nettrailwin::frame(config.reportDisconnects, map_, drivenOverMcp());  // a drop's file: behind, not in front
    chatwin::voiceBehind(window);  // 3.0.26-beta.14: the chat's microphone paused while the game is out of sight
    // 3.0.26-beta.15 (the MCP check of .14, 13.12: on the login screen the game behind drew nothing for minutes and
    // every MCP call timed out - only the minimised branch of the presents answered): answered from here too, all
    // but a screenshot
    mcpFrame(false);
}

// The compare key's turn (Pause, Scroll Lock); 3.0.22-beta.32: the MCP's «pause» too
void Context::toggleCompare() {
    enhanced_ = !enhanced_;
    // 3.0.22-beta.30 (the owner's video session: «выключается режим фото» after Pause): the photo mode told too
    LOG_INFO("compare key: improvements %s (the photo mode %s)", enhanced_ ? "on" : "off", photo_ ? "on" : "off");
    photoToldFrames_ = photo_ ? 3 : 0;
    // 3.0.22-beta.18 (the owner's R-WSFMDB: «когда отключаешь графику то все нововведения отключались совсем и
    // работала старая графика»): the 3D view too - the game's own camera while they are off; 3.0.22-beta.30 (the
    // owner's video session: «было первое лицо, становится вид из-за спины»): held as it is and back the same -
    // the view, the free camera and its flight, the look, the zoom (it was turned off and asked anew); the own
    // models and the 3D view's thin ground follow enhanced_ below
    view3dwin::hold(!enhanced_, enhanced_ ? "the compare key - the improvements back"
                                          : "the compare key (Pause, Scroll Lock) - the game's own picture");
    // 2.15 said on the screen while they were off (a stray press looked like a broken game); 3.0.22-beta.29 (the
    // owner: «убери надпись про паузу ... пускай будет тупо старый клиент без надписи»): no line - whatever was
    // said goes too, and nothing more is said while they are off (core/overlay_line Notes)
    notes_.toggled();
    fps_.setNote(notes_.shown());
    // 3.0.22-beta.25: and the old client's interface - the driver's parts off, the game's windows back (ui below)
    classicFresh_ = false;
    if (!enhanced_) LOG_INFO("compare key: the old client's interface too - the driver's windows and bars off");
}

void Context::present(const Rect& source, bool waitForVblank) {
    dx7::flushGroundBatch();  // 3.0.19-beta.50: the gathered ground cells into the frame before it goes
    dx7::setGroundBatch(config.batchGround);  // [quality] batch_ground, for the next frame
    // 3.0.20-beta.4: [view3d] own_models, for the next frame; 3.0.22-beta.18: none while the compare key shows the
    // game's own picture
    modelcensus::setOn(config.view3dOwnModels && enhanced_);
    // 3.0.26-beta.24: [effects] fix_assumptio_glow for the guards in the game's code - not the compare key's: it
    // keeps or leaves the game's own effects, which a picture switched back could not bring again
    assumptioGlowFrame(effects().fixAssumptioGlow);
    const double presentFrom = nowMs();  // 3.0.18-beta.161: the driver's own work at a present (logStats)
    ++paceBegun_;                          // 3.0.19-beta.51
    paceRunFrom_ = gpu::RunMark::now();    // 3.0.19-beta.52
    g_parts.begin(presentFrom);           // 3.0.18-beta.169: and by its parts
    actorIndexFrame();                     // 3.0.18-beta.168: the actors' index read again at its next ask
    // 3.0.3-beta.8: whether the game drew this picture anew - the windows' panel goes over such a one alone: the
    // target keeps its pixels across a present, and over the same picture again the panel would darken itself.
    // 3.0.3-beta.12: put into the game's scene at its EndScene; here only into a picture drawn without one
    const uint32_t presentWork = record.takeWork();
    paceWork_ += presentWork;  // 3.0.19-beta.52
    const bool drawnAnew = presentWork > 0;
    drawSparkles();  // 2.7.14: a frame with no interface draw
    if (panelSlot_.present(drawnAnew) && renderer && !photoNow() && !drawOwnParts()) {
        hidePadCursor(record, config.padWalk);  // 3.0.11-beta.102
        lowhpedge::draw(record, *renderer);     // 3.0.11-beta.50
        g_parts.mark("lowhpedge draw", nowMs());
        uaui::draw(record, *renderer, uaui::Layer::World);  // 3.0.18-beta.38: uaUI's over the world
        g_parts.mark("uaui draw", nowMs());
        groundwin::draw(record, *renderer);  // 3.0.11-beta.283
        g_parts.mark("groundwin draw", nowMs());
        worldsigns::draw(record, *renderer);  // 3.0.16-beta.7
        g_parts.mark("worldsigns draw", nowMs());
        mobhpwin::draw(record, *renderer);      // 3.0.11-beta.95
        g_parts.mark("mobhpwin draw", nowMs());
        npctagwin::draw(record, *renderer);     // 3.0.11-beta.256
        g_parts.mark("npctagwin draw", nowMs());
        expgainwin::draw(record, *renderer);    // 3.0.11-beta.237
        g_parts.mark("expgainwin draw", nowMs());
        castwin::draw(record, *renderer);       // 3.0.11-beta.48
        g_parts.mark("castwin draw", nowMs());
        minimapproto::draw(record, *renderer);  // 3.0.11-beta.1
        g_parts.mark("minimapproto draw", nowMs());
        trackerwin::draw(record, *renderer);    // 3.0.11-beta.70
        g_parts.mark("trackerwin draw", nowMs());
        buffcolumn::draw(record, *renderer);    // 3.0.11-beta.35
        g_parts.mark("buffcolumn draw", nowMs());
        charpanel::draw(record, *renderer);     // 3.0.11-beta.36
        g_parts.mark("charpanel draw", nowMs());
        uaui::draw(record, *renderer);          // 3.0.18-beta.27: uaUI's parts here too
        g_parts.mark("uaui draw", nowMs());
        targetpanel::draw(record, *renderer);   // 3.0.11-beta.38
        g_parts.mark("targetpanel draw", nowMs());
        partywin::draw(record, *renderer);      // 3.0.11-beta.39
        g_parts.mark("partywin draw", nowMs());
        merccardwin::blockDraw(record, *renderer);  // 3.0.11-beta.216
        g_parts.mark("merccardwin blockDraw", nowMs());
        huntwin::draw(record, *renderer);  // 3.0.11-beta.278
        g_parts.mark("huntwin draw", nowMs());
        mvpwin::draw(record, *renderer);  // 3.0.11-beta.280
        g_parts.mark("mvpwin draw", nowMs());
        mobcardwin::draw(record, *renderer);  // 3.0.11-beta.279
        g_parts.mark("mobcardwin draw", nowMs());
        hotbarwin::draw(record, *renderer);     // 3.0.11-beta.40
        g_parts.mark("hotbarwin draw", nowMs());
        chatwin::draw(record, *renderer);       // 3.0.11-beta.41
        g_parts.mark("chatwin draw", nowMs());
        expbars::draw(record, *renderer);       // 3.0.11-beta.236
        g_parts.mark("expbars draw", nowMs());
        minimapproto::drawBig(record, *renderer);  // 3.0.11-beta.201
        g_parts.mark("minimapproto drawBig", nowMs());
        windowstack::draw(record, *renderer);  // 3.0.11-beta.108
        g_parts.mark("windowstack draw", nowMs());
        uaui::draw(record, *renderer, uaui::Layer::Windows);  // 3.0.18-beta.27
        g_parts.mark("uaui draw", nowMs());
        minimapproto::drawBig(record, *renderer, true);  // 3.0.11-beta.260
        g_parts.mark("minimapproto drawBig", nowMs());
        itemswin::drawToast(record, *renderer);  // 3.0.11-beta.112
        g_parts.mark("itemswin drawToast", nowMs());
        loginwin::drawToast(record, *renderer);  // 3.0.11-beta.175
        g_parts.mark("loginwin drawToast", nowMs());
        loginwin::drawVeil(record, *renderer);   // 3.0.11-beta.203
        g_parts.mark("loginwin drawVeil", nowMs());
        answercard::draw(record, *renderer);  // 3.0.9-beta.4
        g_parts.mark("answercard draw", nowMs());
        windowSwitch_.draw(record, *renderer);
        g_parts.mark("windowSwitch draw", nowMs());
        padtileswin::draw(record, *renderer);   // 3.0.11-beta.90
        g_parts.mark("padtileswin draw", nowMs());
        padassignwin::draw(record, *renderer);  // 3.0.11-beta.91
        g_parts.mark("padassignwin draw", nowMs());
        chatwheelwin::draw(record, *renderer);  // 3.0.11-beta.214
        g_parts.mark("chatwheelwin draw", nowMs());
        oskwin::draw(record, *renderer);        // 3.0.11-beta.214
        g_parts.mark("oskwin draw", nowMs());
        padhintwin::draw(record, *renderer);    // 3.0.11-beta.92
        g_parts.mark("padhintwin draw", nowMs());
        hudedit::draw(record, *renderer);       // 3.0.11-beta.75
        g_parts.mark("hudedit draw", nowMs());
        uaui::draw(record, *renderer, uaui::Layer::Top);  // 3.0.18-beta.69
        g_parts.mark("uaui draw", nowMs());
        carryicon::draw(record, *renderer);  // 3.0.18-beta.91: a dragged thing's icon over the windows
        g_parts.mark("carryicon draw", nowMs());
        cursorlook::draw(record, *renderer);    // 3.0.11-beta.198
        g_parts.mark("cursorlook draw", nowMs());
    }
    record.takeWork();  // the driver's own draws are not the game's
    flush();
    effectFrame();  // 0.27: the effects' primitives of the next frame
    monsters.frame();  // 2.7.10: this frame's monsters, where the next hits look for theirs
    if (hitProbe.frames > 0 && --hitProbe.frames == 0)  // 2.7.11: the probe's end
        LOG_INFO("hit flash probe: %d quads about %.0f,%.0f", hitProbe.lines, hitProbe.x, hitProbe.y);
    if (!renderer) return;
    watchSettings();
    updateLight();  // 2.5.20
    if (window && IsIconic(window)) {  // minimised: nothing to show, and no vsync to hold the game's loop back
        noteWindow(true, false);
        mcpFrame(false);  // 3.0.22-beta.35: the MCP answers minimised too, all but a screenshot
        checkFrame(true);  // 3.0.24-beta.57: the full check's clocks held meanwhile
        // 3.0.26-beta.20 (the owner 14.12: «если игра долго в фоне начинает гудеть видеокарта», «когда открываю с фона
        // игру она какбы лагает и потом отлагивает»): the game draws its frames minimised too, and the census's frame
        // ends here as at a shown frame's end (below) - before, its list of the frame's nodes was never let go while
        // minimised: each frame's nodes added on, the whole list sent with each record and drawn by the renderer
        // (prt_fild08 minimised 537 s: 13394 nodes a picture in place of 7, 59 million draws, the card busy 90 % of
        // the time; on the way back the game's thread stood 5 s waiting for the renderer's queue)
        modelcensus::frame();
        // 2.5.20: 5 on the battery; 3.0.3-beta.9: another game window's 2 - woken at once when it is switched to;
        // 3.0.26-beta.21 (the owner 14.12 «делаем»): 10 on the mains with [frames] save_power (were some 36 a second,
        // 15 ms apart, drawn by the card for nobody); save_power off or driven over the MCP - the 15 ms as before
        // 3.0.27-beta.69: none while the game loads a map
        const int fps = light::minimisedFps(config.savePower, drivenOverMcp(), light_);
        const int ms = light::minimisedWaitMs(fps, mapStarting());
        if (ms <= 0) return;
        if (HANDLE wake = ownWake())
            WaitForSingleObject(wake, DWORD(ms));
        else
            Sleep(DWORD(ms));
        return;
    }
    const bool foreground = !window || GetForegroundWindow() == window || drivenOverMcp();  // 3.0.24-beta.42
    noteWindow(false, foreground);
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
    if (window && !checkingWindows_ && GetTickCount64() - windowsAt_ >= 250) {
        windowsAt_ = GetTickCount64();
        checkingWindows_ = true;
        const std::string name = readOwnName();
        severalWindows_.check(window, name, config);
        windowSwitch_.check(window, foreground, name, config);  // 3.0.3-beta.6: the keys that switch the windows
        checkingWindows_ = false;
    }
    // Pause or Scroll Lock in the game window: every improvement off - the game's size stretched like Windows does,
    // no interface filter, no sharpening - and on again, to compare without a restart.
    const bool keyDown = window && GetForegroundWindow() == window &&
                         (GetAsyncKeyState(VK_PAUSE) < 0 || GetAsyncKeyState(VK_SCROLL) < 0);
    if (compareKey_.pressed(keyDown)) toggleCompare();
    const Config& ui = interfaceConfig();  // 3.0.22-beta.25: the interface's settings (Pause: the old client's)
    // 0.54: Ctrl+Shift+F11 - the frame counter
    const bool fpsDown = window && GetForegroundWindow() == window && GetAsyncKeyState(VK_CONTROL) < 0 &&
                         GetAsyncKeyState(VK_SHIFT) < 0 && GetAsyncKeyState(VK_F11) < 0;
    if (fpsKey_.pressed(fpsDown)) {  // 2.2.1: written too - the console, the settings and the next start see it
        fpsShown_ = !fpsShown_;
        if (editIniFile(ourFile(layout::File::Ini), {{"frames", "fps_counter", fpsShown_ ? "1" : "0"}})) {
            config.fpsCounter = fpsShown_;  // what the file says now: not taken for a change of it
            LOG_INFO("frame counter: %s (Ctrl+Shift+F11)", fpsShown_ ? "on" : "off");
        }
    }
    // 3.0.4-beta.5 (the user's idea 5): Ctrl+Alt+F12 - the photo mode, the game's interface out of the picture
    const bool photoDown = window && GetForegroundWindow() == window && GetAsyncKeyState(VK_CONTROL) < 0 &&
                           GetAsyncKeyState(VK_MENU) < 0 && GetAsyncKeyState(VK_F12) < 0;
    if (photoKey_.pressed(photoDown)) {
        photo_ = !photo_;
        LOG_INFO("photo mode: %s (Ctrl+Alt+F12)", photo_ ? "on - the game's interface, the cursor and the panel hidden"
                                                         : "off");
    }
    // 3.0.22-beta.32 (the owner 20.11: «пускай будет мсп у всех»): [mcp] - the MCP server for an AI helper; its calls
    // run here, on the game's thread (win/context_mcp)
    mcpFrame(true);
    checkFrame(false);  // 3.0.24-beta.57: the full check's jobs (win/context_check)
    // 3.0.13-beta.16: Ctrl+Alt+F11 - a big shot: three frames at 200 % without the interface, the last one saved
    const bool bigDown = window && GetForegroundWindow() == window && GetAsyncKeyState(VK_CONTROL) < 0 &&
                         GetAsyncKeyState(VK_MENU) < 0 && GetAsyncKeyState(VK_F11) < 0;
    if (bigShotKey_.pressed(bigDown) && bigShot_ == 0 && enhanced_) {
        bigShot_ = 3;
        LOG_INFO("big shot: Ctrl+Alt+F11 - the world alone drawn at 200 %% for a moment, saved whole");
    }
    keepCameraFree(ui.cameraIndoor);  // 3.0.4-beta.5: building maps' camera as outdoors
    limitZoom(ui.cameraZoomLimit);     // 3.0.4-beta.17: no further out than the character is drawn
    tiltCamera(ui.cameraTilt);  // 3.0.13-beta.5: [camera] tilt
    // 3.0.28-beta.5: and its following even
    smoothcamwin::set(ui.cameraSmooth, config.cameraEven);  // 3.0.27-beta.11 (RO Classic+ idea 19): the camera's glide
    quickTeleport(ui.quickTeleport);  // 3.0.13-beta.7: [interface] quick_teleport
    if (effects().crowdEffects) {  // 3.0.13-beta.20: whose skill effects stay whole
        friends_ = partywin::hereIds();
        uint32_t own = 0;
        if (readGame(0x771F7C, &own, 4) && own) friends_.push_back(own);  // the character's id (death_recap_watch's)
    }
    stillScreen(!config.screenShake);     // 3.0.13-beta.8: [interface] screen_shake
    silentJokes(!config.skillJokes);      // 3.0.13-beta.8: [interface] skill_jokes
    noSwearFilter(!config.swearFilter);   // 3.0.13-beta.9: [interface] swear_filter
    npcwin::setCutinEsc(ui.escCutin);  // 3.0.13-beta.10: [interface] esc_cutin
    uapad::runtime::setFollow(ui.follow);  // 3.0.13-beta.11: [interface] follow
    rememberCamera(config.cameraRemember);  // 3.0.11-beta.184: the zoom and tilt kept between the games (R-ANMTEJ)
    raiseWaterBoxes(enhanced_ && effects().ownGround);  // 3.0.4-beta.20: the game's water to its far plane
    // 2.3: Ctrl+Shift+F9 - uaRO Studio's X-ray: the AI pictures' textures tinted by how they are shown; written too,
    // as Ctrl+Shift+F11 is ([debug] xray, the console's switch)
    const bool xrayDown = window && GetForegroundWindow() == window && GetAsyncKeyState(VK_CONTROL) < 0 &&
                          GetAsyncKeyState(VK_SHIFT) < 0 && GetAsyncKeyState(VK_F9) < 0;
    if (xrayKey_.pressed(xrayDown && config.developer)) {  // 2.15: uaRO Studio's keys - the Developer mode's
        const bool on = !config.xray;
        if (editIniFile(ourFile(layout::File::Ini), {{"debug", "xray", on ? "1" : "0"}})) {
            config.xray = on;
            LOG_INFO("X-ray: %s (Ctrl+Shift+F9)", on ? "on" : "off");
        }
    }
    // 2.3: Ctrl+Shift+F8 - the texture under the game's cursor into uaRO Studio; Ctrl+Shift+F7 - its picture off in
    // the game, and on again (A/B of one texture)
    const bool ctrlShift = window && GetForegroundWindow() == window && GetAsyncKeyState(VK_CONTROL) < 0 &&
                           GetAsyncKeyState(VK_SHIFT) < 0 && config.developer;  // 2.15: the Developer mode's
    uint8_t once = 0;
    int cursorX = 0, cursorY = 0;
    if (pickKey_.pressed(ctrlShift && GetAsyncKeyState(VK_F8) < 0)) {
        POINT p{};
        RECT r{};
        if (readGameCursor(cursorX, cursorY)) {  // the game's own (DirectInput's), in its pixels
            once |= 2;
        } else if (GetCursorPos(&p) && ScreenToClient(window, &p) && GetClientRect(window, &r) && r.right > 0 &&
                   r.bottom > 0) {  // another build: Windows' cursor, the window's pixels to the game's
            cursorX = int(int64_t(p.x) * shadow.width() / r.right);
            cursorY = int(int64_t(p.y) * shadow.height() / r.bottom);
            once |= 2;
        }
    }
    if (abKey_.pressed(ctrlShift && GetAsyncKeyState(VK_F7) < 0)) once |= 4;
    // Pause: the game's own everywhere, no tint; 2.7.8: bits 3-4 the ground seams' debug view ([debug] seams_view)
    const uint8_t studio = enhanced_ ? uint8_t((config.xray ? 1 : 0) | (std::clamp(config.seamsView, 0, 2) << 3)) : 0;
    if (studio != studioSent_ || once) {
        renderer->setStudio(uint8_t(studio | once), cursorX, cursorY);
        studioSent_ = studio;
    }
    // 0.54: Ctrl+Shift+F12 - the picture as shown (4K, not the game's 1920x1080) into the game's ScreenShot folder
    const bool shotDown = window && GetForegroundWindow() == window && GetAsyncKeyState(VK_CONTROL) < 0 &&
                          GetAsyncKeyState(VK_SHIFT) < 0 && GetAsyncKeyState(VK_F12) < 0;
    // 2.13: Ctrl+Shift+F10 - «Звернення»: the same shot, then the settings app's «Нове звернення» with it and the map
    const bool reportDown = window && GetForegroundWindow() == window && GetAsyncKeyState(VK_CONTROL) < 0 &&
                            GetAsyncKeyState(VK_SHIFT) < 0 && GetAsyncKeyState(VK_F10) < 0;
    const bool shotNow = shotKey_.pressed(shotDown);
    // 3.0.20-beta.17 (the owner: «я жму контрол шифт ф10 а оно не выводит мне диалог, а предлагает прочитать»): always
    // «Нове звернення» - the answer card opens by a click alone (3.0.9-beta.4 took the key while it showed)
    bool reportNow = reportKey_.pressed(reportDown);
    if (menuReport_ > 0 && --menuReport_ == 0) reportNow = true;  // 3.0.18-beta.121: «Надіслати звіт» in the menu
    std::string screenshot;
    const bool bigNow = bigShot_ == 1;  // 3.0.13-beta.16: the big shot's last frame
    if (shotNow || reportNow || bigNow) {
        const std::string folder = gameDir() + "\\ScreenShot";
        CreateDirectoryA(folder.c_str(), nullptr);
        SYSTEMTIME t{};
        GetLocalTime(&t);
        char name[64];
        std::snprintf(name, sizeof name, "\\uaro-%s%04u%02u%02u-%02u%02u%02u.png", bigNow ? "big-" : "", t.wYear,
                      t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
        screenshot = folder + name;
        // 3.0.4-beta.25 (R-GXHFX8 «всеравно корабль разрезаный получается»): the game's camera with the shot - its
        // view (world -> view, rows) and the game's size: the picture made again offline exactly
        float view[12];
        if (readGameCamera(view))
            LOG_INFO("camera: the game's view with the shot %s - %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.4f "
                     "%.4f %.4f; the game %dx%d", name + 1, view[0], view[1], view[2], view[3], view[4], view[5],
                     view[6], view[7], view[8], view[9], view[10], view[11], gameWidth(), gameHeight());
        if (reportNow) {
            // 3.0.18-beta.248 (the owner: «теперь он не нужен такой сложный»): a report's check shots gone
            // (3.0.18-beta.189, for Berserk's wash - solved in .229); their files of an earlier report deleted
            dropFolder(layout::join(gameDir(), layout::kReportChecks), "*.png");
            // 3.0.20-beta.44 (R-8UPTJW, R-P5WKZU a gate, R-HBPQ54 a bridge - parts of a model missing, and no report
            // had the console's models dump with it): every report writes the models round the player into both logs
            // by itself - who draws each (we, the game), its place, its faces shown
            if (config.view3dOwnModels) modelcensus::dumpAround();
            // 3.0.22-beta.10 (R-3SA4RB: the ground one flat white on Direct3D 11): its light map, as the card holds it
            if (renderer) renderer->askGroundLightCheck();
            startReport(screenshot, readGameMap(), reportNote_);
            reportNote_.clear();
        }
    }
    if (screenshot.empty()) screenshot = checkShotWanted();  // 3.0.24-beta.57: the full check's raw frame
    // Stage 3: the window's real pixels and the scale for them. The first present switches from the game's size:
    // the start-up calibration has run by then (spec §4.3).
    const SIZE out = window ? clientPixels(window, config.highResolution) : SIZE{shadow.width(), shadow.height()};
    if (screenshot.empty()) screenshot = mcpwin::shotWanted(int(out.cx));  // 3.0.22-beta.32: the MCP's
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
    const ScalePlan plan = planScale(shadow.width(), shadow.height(), out.cx, out.cy, renderScale,
                                     config.highResolution && enhanced_);
    // Stage 6: twins follow the scale with every improvement on, so Pause leaves them as they are.
    crisp::setScale(planScale(shadow.width(), shadow.height(), out.cx, out.cy, nativeWanted ? 100 : renderScale,
                              config.highResolution)
                        .k);
    // Stage 4: MSAA comes with the scale, so the calibration has drawn without it; Pause turns it off too.
    // Part 3: DLSS (in the 64-bit renderer) draws the world instead of MSAA; Pause turns it off as well. Without
    // DLSS in the renderer (no RTX card, no files) MSAA stays (0.8 review M4).
    const bool upscale = enhanced_ && (dlss || uiNative || taa);
    const int msaa = effect_costs::msaaDrawn(config.msaa, keepMsaa_);  // 3.0.24-beta.38: keep_fps's step down
    const int samples = enhanced_ && !upscale && msaa > 1 && !light_.noSupersampling ? msaa : 1;
    if (plan.targetWidth != scaledWidth_ || plan.targetHeight != scaledHeight_ || samples != scaledSamples_ ||
        upscale != scaledUpscale_) {
        scaledWidth_ = plan.targetWidth;  // also when it fails: no new attempt every frame
        scaledHeight_ = plan.targetHeight;
        scaledSamples_ = samples;
        scaledUpscale_ = upscale;
        scaleMade_ = renderer->setScale(plan.k, plan.targetWidth, plan.targetHeight, samples, upscale);
    }
    // 3.0.3-beta.8: the windows' panel at this frame's scale - drawn into the next present's record
    if (window)
        windowSwitch_.frame(window, mainWindow_, enhanced_ ? config : classic_, scaleMade_ ? plan.k : 1.0,
                            scaleMade_ ? plan.targetWidth : shadow.width(),
                            scaleMade_ ? plan.targetHeight : shadow.height(), gameFullscreen);
    // 3.0.4-beta.6: the buffs' times on the game's icons - none while the buffs' column hides them (3.0.11-beta.35)
    buffoverlay::frame(ui.buffTimers && !buffcolumn::hidingGameIcons(), float(scaleMade_ ? plan.k : 1.0));
    g_parts.mark("buffoverlay", nowMs());
    // 3.0.9-beta.4: the developer's answer - its card at this frame's scale, drawn into the next present's record
    answercard::frame(window, scaleMade_ ? plan.k : 1.0, scaleMade_ ? plan.targetWidth : shadow.width(),
                      scaleMade_ ? plan.targetHeight : shadow.height());
    g_parts.mark("answercard", nowMs());
    // 3.0.11-beta.54: the new interface's parts - at the screen's own resolution when the render scale is a whole r
    // (their pixels r x r of the target: R-PVZH5M's 4K at 200 % painted them 4 times over) and at their size (auto:
    // smaller on a small game, R-JK5455); their k, width and height these
    const int stretch =
        scaleMade_ && plan.r > 1.5 && std::fabs(plan.r - std::round(plan.r)) < 1e-3 ? int(std::lround(plan.r)) : 1;
    setPartStretch(stretch);
    const double pk = (scaleMade_ ? plan.k : 1.0) / stretch;
    const int pw = (scaleMade_ ? plan.targetWidth : shadow.width()) / stretch;
    const int ph = (scaleMade_ ? plan.targetHeight : shadow.height()) / stretch;
    // 3.0.27-beta.5 (the owner 15.12: «шрифт очень мелкий» on the laptop at 125 %): auto times the Windows scale left;
    // 3.0.27-beta.14 (RO Classic+ idea 11): [interface] pad_bigger - a quarter larger on the controller's side
    // - arranging the interface, the side it began on (its layout and its size: the mouse may do the arranging)
    static bool padSide = false;
    const bool padNow = g_padSide.pad(uapad::runtime::look().shown, GetTickCount64());
    if (!hudedit::arranging()) padSide = padNow;
    uistyle::setSize(padlayout::bigger(
        config.uiSize > 0 ? float(config.uiSize) / 100.0f
                          : uistyle::autoSize(shadow.width(), shadow.height(), scaleMade_ ? plan.s : 1.0,
                                              windowsScaleLeft(window, shadow.width(), shadow.height())),
        config.padBigger && padSide));
    uistyle::setText(float(config.textSize) / 100.0f);  // 3.0.11-beta.67: [interface] text_size
    uistyle::setItems(float(config.itemWindows) / 100.0f);  // 3.0.15-beta.9: [interface] item_windows
    // 3.0.11-beta.74: [interface] pack_icons - the panels' icons from the AI texture pack; drawn again once it is read
    packpictures::setIconsOn(config.packIcons);
    hudedit::setLocked(config.lockLayout);  // 3.0.11-beta.77: [interface] lock_layout
    // 3.0.27-beta.14 (RO Classic+ idea 11): the grid, the parts not shown framed; the controller's own layout
    hudedit::setLayoutOptions(config.layoutGrid, config.layoutGridStep, config.layoutPlaceholders);
    hudedit::setPadSide(config.padLayout && padSide);
    uistyle::setPictures(packpictures::iconsStamp());
    // 3.0.11-beta.1: [interface] minimap - the new interface's minimap prototype in the game's own one's corner
    minimapproto::Show minimapShow{ui.newMinimap, config.minimapNpcs, config.minimapWarps, config.minimapMobs,
                                   config.minimapWay, config.minimapHd};
    minimapShow.kafra = config.minimapKafra;  // 3.0.11-beta.119: the map's layers
    minimapShow.party = config.minimapParty;
    minimapShow.viewFan = config.minimapView;  // 3.0.11-beta.187
    minimapShow.classic = config.minimapClassic;  // 3.0.11-beta.222
    minimapShow.scheme = config.minimapStyle == MapStyle::Scheme;  // 3.0.11-beta.120: the maps' picture
    minimapShow.netBadge = config.netBadge;                         // 3.0.11-beta.122: the round trip's badge
    minimapShow.clock = config.cornerClock;                         // 3.0.27-beta.11 (idea 14): the clock's plate
    if (const EffectSettings& fx = effects(); fx.seasons && fx.seasonMinimap)  // 3.0.25-beta.7: the winter's picture
        minimapShow.winterMonth = seasons::monthFor(fx.season, trees::monthNow());
    uaui::setMotion(config.uauiMotion);  // 3.0.18-beta.58
    uaui::setEffects(config.uauiEffects);  // 3.0.18-beta.61
    // 3.0.18-beta.75 (stage 6): uaUI always - the old painters are gone ([interface] uaui read and dropped)
    uaui::begin(window, true, gameCodePage(config), pk, pw, ph,
                interfaceLook());  // 3.0.18-beta.11: uaUI's frame, its parts next
    partsK_ = pk, partsW_ = pw, partsH_ = ph;
    partsTurn_.laid(whereNow());  // 3.0.27-beta.79 (F189)
    g_parts.mark("uaui begin", nowMs());
    netwatchwin::frame();  // 3.0.11-beta.122: the map server's connection read each second (the minimap's badge)
    nettrailwin::frame(config.reportDisconnects, map_, foreground);  // 3.0.20-beta.60: a lost connection told
    g_parts.mark("netwatchwin", nowMs());
    netsmoothwin::setOn(ui.smoothFixes);  // 3.0.11-beta.123: [interface] smooth_fixes
    netwatchwin::setQuickAcks(config.quickAcks);  // 3.0.11-beta.128: [debug] quick_acks
    netwatchwin::setPatientLink(config.connection.patientLink);  // 3.0.27-beta.9 (#289): [connection] patient_link
    uapad::hooks::setLoginMark(config.loginMark);  // 3.0.24-beta.139: [debug] login_mark
    netpredictwin::setOn(ui.predictWalk);     // 3.0.11-beta.130: [interface] predict_walk
    minimapproto::frame(window, minimapShow, pk, pw, ph);
    g_parts.mark("minimapproto", nowMs());
    // 3.0.11-beta.35: [interface] buffs - the buffs' column under the new minimap, the game's icons hidden
    buffcolumn::frame(window, ui.buffs, ui.buffsOverflow, pk, pw, ph);
    g_parts.mark("buffcolumn", nowMs());
    trackerwin::frame(window, ui.tracker, pk, pw, ph);  // 3.0.11-beta.70: left of the buffs' column
    g_parts.mark("trackerwin", nowMs());
    nextstepwin::frame(window, ui.nextStep, config, iniPath(), pk, pw, ph);  // 3.0.27-beta.89: the newcomer's card
    g_parts.mark("nextstepwin", nowMs());
    motion::setOn(config.animations);  // 3.0.11-beta.46: [interface] animations - the new interface's motion
    // 3.0.11-beta.47: its grounds; 3.0.11-beta.200: the windows whole while the game's «opaque» is on
    uint32_t opaque = 0;
    readGame(optionscard::kOpaqueFlag, &opaque, sizeof opaque);
    uistyle::set(config.hudOpacity, optionscard::windowOpacity(config.windowOpacity, opaque != 0));
    // 3.0.11-beta.36: [interface] character - the character block at the top left, the game's Basic Info hidden
    {  // 3.0.18-beta.120 (the concept «Ігровий інтерфейс»): the character block's second row - the windows switched on
        closedwin::Switches own;
        own.reference = ui.referenceWindow, own.hunt = ui.huntPanel, own.mvp = ui.mvpTimers;
        own.tracker = ui.tracker, own.party = ui.partyPanel, own.recap = ui.deathRecap;
        own.collection = ui.collection;  // 3.0.25-beta.22: «Колекція»
        own.quests = ui.quests;          // 3.0.27-beta.92: «Квесты»
        collectionwatch::setOn(ui.killCounts, ui.collection, gameCodePage(config));  // the kills, the book
        chancewatch::setOn(ui.refineChance, ui.tamingChance, ui.pharmacyChance);  // 3.0.25-beta.23: the chances
        itemswin::setGearBonuses(ui.gearBonuses);  // 3.0.27-beta.13 (idea 18): the gear's bonuses in its tips
        smartcastwin::setOn(ui.smartCast);  // 3.0.25-beta.24: a skill's key on what is under the cursor
        smartcastwin::setHealLowest(ui.healLowest);  // 3.0.27-beta.10 (#291): the heal keys on the most hurt
        partymarkswin::setOn(ui.partyMarks, gameCodePage(config));  // 3.0.27-beta.10 (#292): the party's marks
        // 3.0.27-beta.16 (RO Classic+ idea 22): a click past the map's edge - on to the next map, by the ring's rule
        edgewalkwin::setOn(ui.edgeWalk, config.effects.seamsByPortals, gameCodePage(config));
        uapad::runtime::targetRules(ui.targetSkipTaken, ui.targetSkipPlants, ui.targetBossesFirst, ui.healLowest,
                                    ui.targetSkipPassive, ui.targetAfterKill);  // .27-beta.11 (idea 10)
        partywin::setBuffs(ui.partyBuffs);  // 3.0.25-beta.24: the party panel's buffs
        own.view3d = ui.view3dButtons && view3dwin::available();  // 3.0.21-beta.12: the 3D view's two looks
        ownwin::setSwitches(own);
        ownwin::setKeys(config.ownKeys);  // 3.0.18-beta.125
    }
    charpanel::frame(window, ui.character, ui.levelMarks, gameCodePage(config), pk, pw, ph);
    g_parts.mark("charpanel", nowMs());
    chardiarywin::frame(gameCodePage(config));  // 3.0.11-beta.273: the characters' diary
    g_parts.mark("chardiarywin", nowMs());
    expgainwin::frame(ui.expGain, pk, pw, ph);  // 3.0.11-beta.237: [interface] exp_gain (the bars' label)
    threatarcwin::labels(pk, pw, ph);  // 3.0.19-beta.37: the threat's arcs' distances
    g_parts.mark("expgainwin", nowMs());
    expbars::frame(ui.expBars, pk, pw, ph);  // 3.0.11-beta.236: [interface] exp_bars, the bottom's strip
    g_parts.mark("expbars", nowMs());
    // 3.0.11-beta.38: [interface] target - the target's card at the top middle
    targetpanel::frame(window, ui.targetCard, ui.padHints, ui.targetOfTarget, ui.bossFrame, gameCodePage(config), pk,
                       pw, ph);  // 3.0.27-beta.12 (idea 17): whom it hits, the boss's frame
    g_parts.mark("targetpanel", nowMs());
    groundmarks::look(ui.targetRing);  // 3.0.11-beta.87: the target's ring on the ground
    groundmarks::walkLook(config.walkArrow, ui.walkMark);  // 3.0.11-beta.103: the stick's arrow's look
    keywalk::setEnabled(ui.arrowsWalk);                    // 3.0.18-beta.207: the arrows walk
    keywalk::setSpace(ui.spaceAction);                     // 3.0.18-beta.209: Space acts
    walkmodewin::frame(ui, iniPath());                     // 3.0.18-beta.208: the walk mode
    view3dwin::frame(config);                                  // 3.0.19-beta.6: the 3D view
    if (int text = 0, arg = 0; view3dwin::takeNote(text, arg))  // 3.0.22-beta.24: the flight's points
        sayOnScreen(wideOf(settings::fmt(settings::tr(language(), settings::Text(text)), {std::to_string(arg)})));
    // 3.0.19-beta.42; 3.0.22-beta.18 (R-WSFMDB): never while the compare key shows the game's own picture - the own
    // ground off then, the game's far cells left out drew no ground at all (comodo all water)
    groundthin::setOn(config.view3dFastGround && enhanced_);
    groundthin::setOurs(config.fastCells && enhanced_);
    setTextSizes(config.textSizes);  // 3.0.28-beta.37
    groundthin::frame();
    presentwatchwin::frame(*renderer, config, iniPath(), window, gameCodePage(config));  // 3.0.19-beta.8
    groundmarks::groundTimers(ui.groundTimers);  // 3.0.16-beta.21
    groundmarks::serverSpot(ui.serverPosition);  // 3.0.27-beta.11 (RO Classic+ idea 20)
    hotbarwin::setTimers(ui.groundTimers);       // 3.0.16-beta.22: on the slots too
    groundmarks::skillCells(ui.skillCells);                // 3.0.11-beta.142: a ground skill's cells
    threatarcwin::setOn(config.view3dThreat);                  // 3.0.19-beta.36: the 3D view's threat's arc
    groundmarks::mouseCell(ui.mouseCell);                  // 3.0.16-beta.7: the cell under the mouse
    groundmarks::wallCell(ui.wallCell);                    // 3.0.25-beta.3: red where one cannot walk
    uapad::runtime::setRing(ui.targetRing != TargetRing::Off);  // 3.0.11-beta.95: the pad's fake mark off then
    uapad::runtime::setDirectWalk(config.padWalk == PadWalk::Arrow);  // 3.0.11-beta.88: the stick without the mouse
    uapad::runtime::setTiles(ui.padTiles);                        // 3.0.11-beta.90: Start opens the tile
    padtileswin::frame(window, pk, pw, ph);
    g_parts.mark("padtileswin", nowMs());
    padassignwin::frame(window, pk, pw, ph);  // 3.0.11-beta.91: «Призначити»
    g_parts.mark("padassignwin", nowMs());
    chatwheelwin::frame(window, gameCodePage(config), pk, pw, ph);  // 3.0.11-beta.214: the chat wheel
    g_parts.mark("chatwheelwin", nowMs());
    oskwin::frame(window, gameCodePage(config), pk, pw, ph);        // 3.0.11-beta.214: the on-screen keyboard
    g_parts.mark("oskwin", nowMs());
    padhintwin::frame(window, ui.padHints, pk, pw, ph);  // 3.0.11-beta.92: the hint line in the interface's style
    keyhintwin::frame(window, ui, pk, pw, ph);  // 3.0.21-beta.13: the key hints (Alt in the 3D view, ...)
    g_parts.mark("padhintwin", nowMs());
    // 3.0.11-beta.39: [interface] party - the party's panel under the character block
    partywin::setAlarm(ui.partyAlarm);  // 3.0.11-beta.282
    partywin::frame(window, ui.partyPanel, gameCodePage(config), pk, pw, ph);
    g_parts.mark("partywin", nowMs());
    // 3.0.27-beta.13 (RO Classic+ idea 16): [interface] party_frames - the members' own frames, from the panel's rows
    partyframeswin::frame(window, ui.partyPanel && ui.partyFrames, pk, pw, ph);
    g_parts.mark("partyframeswin", nowMs());
    // 3.0.11-beta.41: [interface] chat - the chat at the bottom left, the game's own out of sight (before the hotbar:
    // it keeps clear of it)
    chatwin::setFade(config.chatFade);  // 3.0.11-beta.240
    chatwin::setLog(config.chatLog);  // 3.0.13-beta.3
    chatwin::setLongLines(config.longChat);  // 3.0.13-beta.12
    chatwin::setOwnLine(config.chatOwnLine);  // 3.0.26-beta.3
    chatwin::setLook(config.chatLook == ChatLook::Classic);  // 3.0.26-beta.5
    chatwin::setMention(config.chatMention);                // 3.0.26-beta.6
    chatwin::setTimes(config.chatTimes);
    chatwin::setPersonTabs(config.chatPersonTabs);
    chatwin::setEventsOneRow(config.chatEventsOneRow);  // 3.0.26-beta.8
    chatwin::setVoice(config.chatVoice, config.chatVoiceLanguage);  // 3.0.26-beta.14
    chatwin::setColours(config.chatParty, config.chatGuild, config.chatOwn, config.chatOthers);  // 3.0.13-beta.3
    chatwin::frame(window, ui.chat, gameCodePage(config), pk, pw, ph);
    g_parts.mark("chatwin", nowMs());
    // 3.0.11-beta.50: [interface] low_hp_edge - the screen's edges red at low HP (0: none)
    lowhpedge::frame(ui.lowHpEdge, pk, pw, ph);
    g_parts.mark("lowhpedge", nowMs());
    // 3.0.11-beta.48: [interface] cast - the character's cast over the hero, the game's own gauge hidden
    mobhpwin::setPercent(config.mobHpPercent);  // 3.0.11-beta.293
    mobhpwin::setBossBars(ui.bossBars);     // 3.0.13-beta.3
    mobhpwin::setWhoHits(ui.whoHits);       // 3.0.13-beta.13
    mobhpwin::frame(window, ui.mobHp, pk, pw, ph);  // 3.0.11-beta.95
    g_parts.mark("mobhpwin", nowMs());
    worldsigns::frame(ui.worldSigns, gameCodePage(config), pk, pw, ph);  // 3.0.16-beta.7
    g_parts.mark("worldsigns", nowMs());
    groundwin::frame(window, ui.dropNames, ui.dropHighlight, gameCodePage(config), pk, pw, ph);  // .283
    g_parts.mark("groundwin", nowMs());
    npctagwin::frame(window, gameCodePage(config), pk, pw, ph);  // 3.0.11-beta.256
    g_parts.mark("npctagwin", nowMs());
    // 3.0.27-beta.11 (RO Classic+ idea 9): every actor's name on the screen, each kind its own switch
    actornameswin::frame(window, actornames::Switches{ui.namesMonsters, ui.namesNpcs, ui.namesPlayers, ui.namesPets},
                         gameCodePage(config), pk, pw, ph);
    g_parts.mark("actornames", nowMs());
    // 3.0.27-beta.12 (RO Classic+ idea 8): the bars over the heads - yours and the party's, each part its own switch
    headbarswin::frame(window,
                       headbars::Switches{ui.headBarSelf, ui.headBarsParty, ui.headBarNumbers, ui.headBarTicks,
                                          ui.headBarHideFull},
                       pk, pw, ph);
    g_parts.mark("headbars", nowMs());
    // 3.0.27-beta.12 (RO Classic+ idea 15): the game's own damage digits - short, without MISS, their way
    dmgnumwin::frame(ui.shortNumbers, ui.missHidden, ui.numberMotion);
    castwin::frame(window, ui.castLabel, gameCodePage(config), pk, pw, ph);
    g_parts.mark("castwin", nowMs());
    mobcastwin::frame(window, ui.monsterCasts, gameCodePage(config), pk, pw, ph);  // 3.0.27-beta.9 (#293)
    g_parts.mark("mobcastwin", nowMs());
    // 3.0.11-beta.40: [interface] hotbar - the hotkeys' bar at the bottom middle, the game's own hidden
    hotbarwin::setDelayRing(ui.delayRing);  // 3.0.11-beta.276
    hotbarwin::setPotionWarn(ui.potionWarn);  // 3.0.11-beta.281
    hotbarwin::setSupplies(config.hotbarSupplies);  // 3.0.16-beta.8
    hotbarwin::setNeeds(config.skillNeeds, config.comboWindow);  // 3.0.16-beta.13
    hotbarwin::setMore(config.hotbarNext, config.hotbarThird, config.hotbarOwn, config.hotbarNextShape,
                       config.hotbarThirdShape, config.hotbarOwnShape, config.hotbarSets);  // 3.0.27-beta.15
    upkeepwatch::setOn(config.brokenGear, config.petHunger);
    hotbarwin::frame(window, ui.hotbar, config.hotbarPerCharacter, ui.padHints, config.hotbarAmmo,
                     ui.groundCounts, gameCodePage(config), pk, pw, ph);  // .125 the ammo's pill, .143 the walls
    g_parts.mark("hotbarwin", nowMs());
    consolehint::frame(gameCodePage(config));  // 3.0.17-beta.11: where the settings are, once (.21-beta.7: Alt+O)
    tkmissionwin::frame(gameCodePage(config));  // 3.0.22-beta.4: the Taekwon mission's monster in the chat
    edgewalkwin::frame();  // 3.0.27-beta.16 (RO Classic+ idea 22): the walk to the next map, a leg at a time
    g_parts.mark("consolehint", nowMs());
    farbars::setOn(ui.farBars);      // 3.0.20-beta.84 (R-7WTVBF): [interface] far_bars
    ammosound::frame(ui.ammoSound);  // 3.0.11-beta.129: [interface] ammo_sound - the chime at 10 left and at none
    g_parts.mark("ammosound", nowMs());
    clienttables::pumpIcons();  // 3.0.25-beta.28 (R-WVP27C): the icons put off read ahead, a few a frame
    // 3.0.11-beta.42: [interface] items and status - «Речі» and «Характеристики» while the game's own are open
    itemswin::frame(window, ui.itemsWindow, gameCodePage(config), pk, pw, ph, ui.itemToast);
    g_parts.mark("itemswin", nowMs());
    statswin::frame(window, ui.statusWindow, pk, pw, ph);
    g_parts.mark("statswin", nowMs());
    skillswin::frame(window, ui.skillsWindow, gameCodePage(config), pk, pw, ph);  // 3.0.11-beta.96: «Навички»
    g_parts.mark("skillswin", nowMs());
    equipwin::frame(window, ui.equipWindow, gameCodePage(config), pk, pw, ph);    // 3.0.11-beta.97
    g_parts.mark("equipwin", nowMs());
    npcwin::frame(window, ui.npcWindow, config.npcRemember, gameCodePage(config), pk, pw, ph);  // .98, .255
    g_parts.mark("npcwin", nowMs());
    shopwin::frame(window, ui.shopWindow, gameCodePage(config), pk, pw, ph);      // 3.0.11-beta.100
    g_parts.mark("shopwin", nowMs());
    storagewin::frame(window, ui.storageWindow, gameCodePage(config), pk, pw, ph);  // 3.0.11-beta.115
    g_parts.mark("storagewin", nowMs());
    tradewin::frame(window, ui.tradeWindow, gameCodePage(config), pk, pw, ph);      // 3.0.11-beta.116
    g_parts.mark("tradewin", nowMs());
    menuwin::setRecap(ui.deathRecap);  // 3.0.11-beta.277
    menuwin::frame(window, ui.menuWindow, gameCodePage(config), pk, pw, ph);        // 3.0.11-beta.140
    g_parts.mark("menuwin", nowMs());
    infocardwin::setElementColours(config.elementColours);  // 3.0.18-beta.144
    infocardwin::setItemWords(config.itemWords);            // 3.0.28-beta.31
    infocardwin::frame(window, ui.cardWindows, gameCodePage(config), pk, pw, ph);  // 3.0.11-beta.149
    g_parts.mark("infocardwin", nowMs());
    askcardwin::frame(window, ui.askWindows, ui.countWindow, gameCodePage(config), pk, pw, ph);  // .150, .155
    g_parts.mark("askcardwin", nowMs());
    msgboxwin::setRelogin(config.connection.autoRelogin);  // 3.0.22-beta.3: [connection] auto_relogin
    msgboxwin::frame(window, ui.messageBoxes, gameCodePage(config), pk, pw, ph);   // 3.0.11-beta.151
    g_parts.mark("msgboxwin", nowMs());
    weightrules::frame();  // 3.0.11-beta.202: msgstringtable's line about the weight at 70 %
    g_parts.mark("weightrules", nowMs());
    sitehttp::pump();  // 3.0.11-beta.180: the site's answers on the game's thread (the login screen's site account)
    loginwin::setWinter(winterPart(effects(), effects().seasonLogin));  // 3.0.25-beta.7: the snow over it
    loginwin::frame(window, ui.loginWindow, config.loginStatus, config.loginNews, config.loginView,
                    gameCodePage(config), pk, pw, ph);  // .151, .173, .174, .177
    g_parts.mark("loginwin", nowMs());
    charselectwin::setCarousel(config.charCarousel);  // 3.0.11-beta.275
    charselectwin::setPortraits(config.portraits);    // 3.0.27-beta.77
    charselectwin::frame(window, ui.charSelectWindow, gameCodePage(config), pk, pw, ph);  // 3.0.11-beta.152
    g_parts.mark("charselectwin", nowMs());
    charmakewin::frame(window, ui.charMakeWindow, gameCodePage(config), pk, pw, ph);      // 3.0.11-beta.153
    g_parts.mark("charmakewin", nowMs());
    cartwin::frame(window, ui.cartWindow, gameCodePage(config), pk, pw, ph);              // 3.0.11-beta.154
    g_parts.mark("cartwin", nowMs());
    myshopwin::setChime(config.saleChime);             // 3.0.24-beta.23: «Моя лавка»'s sale chime
    vendshopwin::frame(window, ui.vendWindow, gameCodePage(config), pk, pw, ph);          // 3.0.11-beta.156
    g_parts.mark("vendshopwin", nowMs());
    pickcardwin::frame(window, ui.pickWindows, gameCodePage(config), pk, pw, ph);         // 3.0.11-beta.157
    g_parts.mark("pickcardwin", nowMs());
    oldwindows::frame();  // 3.0.18-beta.1: the game's windows not redrawn, told as they first show
    g_parts.mark("oldwindows", nowMs());
    loadingbarwin::frame(ui.loadingBar, pk, pw, ph);  // 3.0.18-beta.180: the map loading bar
    g_parts.mark("loadingbarwin", nowMs());
    partysetupwin::frame(window, ui.partySetupWindow, gameCodePage(config), pk, pw, ph);  // 3.0.11-beta.158
    g_parts.mark("partysetupwin", nowMs());
    petcardwin::frame(window, ui.petWindow, gameCodePage(config), pk, pw, ph);            // 3.0.11-beta.159
    g_parts.mark("petcardwin", nowMs());
    homuncardwin::frame(window, ui.homunWindow, gameCodePage(config), pk, pw, ph);        // 3.0.11-beta.160
    g_parts.mark("homuncardwin", nowMs());
    merccardwin::frame(window, ui.mercWindow, gameCodePage(config), pk, pw, ph);          // 3.0.11-beta.161
    g_parts.mark("merccardwin", nowMs());
    merccardwin::blockFrame(window, ui.mercWindow, gameCodePage(config), pk, pw, ph);     // 3.0.11-beta.216
    g_parts.mark("merccardwin blockFrame", nowMs());
    huntwin::frame(window, ui.huntPanel, gameCodePage(config), pk, pw, ph);  // 3.0.11-beta.278
    g_parts.mark("huntwin", nowMs());
    mobcardwin::frame(window, ui.mobCard, pk, pw, ph);  // 3.0.11-beta.279
    g_parts.mark("mobcardwin", nowMs());
    mvpwin::frame(window, ui.mvpTimers, pk, pw, ph);  // 3.0.11-beta.280
    g_parts.mark("mvpwin", nowMs());
    recapwin::frame(window, ui.deathRecap, pk, pw, ph);  // 3.0.18-beta.120: «Що мене вбило» on its own
    g_parts.mark("recapwin", nowMs());
    collectionwin::frame(window, ui.collection, pk, pw, ph);  // 3.0.25-beta.22: «Колекція»
    g_parts.mark("collectionwin", nowMs());
    padpanels::frame();  // 3.0.18-beta.135: the pad's ring on a panel's button
    g_parts.mark("padpanels", nowMs());
    {  // 3.0.18-beta.132: the pad's skill wheel held
        int wheel = -1, sector = -1;
        if (!uapad::runtime::wheelNow(wheel, sector)) wheel = -1;
        skillwheelwin::frame(wheel, sector, pk, pw, ph);
        g_parts.mark("skillwheelwin", nowMs());
    }
    // 3.0.18-beta.122: «Налаштування»; 3.0.18-beta.172 (R-2CKVU6: 0.11 ms a frame closed - ourFile looked
    // for the file on the disk each frame) the path watchSettings found
    optionscardwin::setSettings(&config, iniPath());
    optionscardwin::frame(window, ui.optionsWindow, gameCodePage(config), pk, pw, ph);    // 3.0.11-beta.162
    g_parts.mark("optionscardwin", nowMs());
    socialcardwin::frame(window, ui.socialWindow, gameCodePage(config), pk, pw, ph);      // 3.0.11-beta.163
    g_parts.mark("socialcardwin", nowMs());
    servercardwin::frame(window, ui.serverWindow, gameCodePage(config), pk, pw, ph);      // 3.0.11-beta.164
    g_parts.mark("servercardwin", nowMs());
    guildcardwin::frame(window, ui.guildWindow, gameCodePage(config), pk, pw, ph);        // 3.0.11-beta.165
    g_parts.mark("guildcardwin", nowMs());
    myshopwin::frame(window, ui.myShopWindow, gameCodePage(config), pk, pw, ph);          // 3.0.11-beta.166
    g_parts.mark("myshopwin", nowMs());
    vendsetupwin::frame(window, ui.vendSetupWindow, gameCodePage(config), pk, pw, ph);    // 3.0.16-beta.33
    g_parts.mark("vendsetupwin", nowMs());
    whispersetupwin::frame(window, ui.whisperSetupWindow, gameCodePage(config), pk, pw, ph);  // .168
    g_parts.mark("whispersetupwin", nowMs());
    macrocardwin::frame(window, ui.macroWindow, gameCodePage(config), pk, pw, ph);        // 3.0.11-beta.169
    g_parts.mark("macrocardwin", nowMs());
    tipwin::frame(window, ui.tipWindow, gameCodePage(config), pk, pw, ph);                // 3.0.11-beta.204
    g_parts.mark("tipwin", nowMs());
    emotewin::frame(window, ui.emoteWindow, gameCodePage(config), pk, pw, ph);            // 3.0.11-beta.205
    g_parts.mark("emotewin", nowMs());
    commandwin::frame(window, ui.commandWindow, gameCodePage(config), pk, pw, ph);        // 3.0.11-beta.206
    g_parts.mark("commandwin", nowMs());
    chatroomwin::frame(window, ui.chatRoomWindows, gameCodePage(config), pk, pw, ph);     // 3.0.11-beta.207
    g_parts.mark("chatroomwin", nowMs());
    roomwin::frame(window, ui.chatRoomWindows, gameCodePage(config), pk, pw, ph);         // 3.0.11-beta.208
    g_parts.mark("roomwin", nowMs());
    detailwin::frame(ui.detailConsole);                                                   // 3.0.11-beta.209
    g_parts.mark("detailwin", nowMs());
    popupwin::frame(window, ui.popupMenus, gameCodePage(config), pk, pw, ph);              // 3.0.11-beta.211
    g_parts.mark("popupwin", nowMs());
    whisperwin::frame(window, ui.whisperWindows, gameCodePage(config), pk, pw, ph);        // 3.0.11-beta.212
    g_parts.mark("whisperwin", nowMs());
    // 3.0.11-beta.7: [interface] reference - «Довідник» (Ctrl+F)
    referencewin::frame(window, ui.referenceWindow, pk, pw, ph);
    // 3.0.19-beta.4: the character's quests' steps from the site while «Довідник» is open (its quest cards say them)
    questprogresswin::frame(referencewin::isOpen() || questswin::isOpen(), gameCodePage(config));
    questswin::frame(window, ui.quests, pk, pw, ph);  // 3.0.27-beta.92: «Квесты»
    g_parts.mark("referencewin", nowMs());
    padcarrywin::frame(window, pk, pw, ph);  // 3.0.11-beta.121: a thing the controller carries - its places now
    g_parts.mark("padcarrywin", nowMs());
    uaui_showcase::frame(config.uauiShowcase);  // 3.0.18-beta.11: uaUI's components for the developers
    g_parts.mark("uaui_showcase", nowMs());
    edgearrowwin::frame(pk);  // 3.0.24-beta.117: the 3D view's lock off the screen - an arrow at the edge
    g_parts.mark("edgearrow", nowMs());
    // 3.0.11-beta.198: [interface] cursor (3.0.18-beta.69: before uaUI's end - its document shown this frame)
    cursorlook::frame(ui.cursorLook, pk, ui.cursorNow);
    g_parts.mark("cursorlook", nowMs());
    uaui::end();  // 3.0.18-beta.11: uaUI laid out and rendered after its parts' frames
    g_parts.mark("uaui end", nowMs());
    windowstack::frame(pw, ph, pk);  // 3.0.11-beta.108: who of them is shown - their stack's order (the last opened on
    g_parts.mark("windowstack", nowMs());
                                     // top); 3.0.11-beta.109: one opening where another stands goes beside it
    // 3.0.11-beta.75: «Розміщення інтерфейсу» (Ctrl+Shift+L, the console) - over the parts placed this frame
    hudedit::setPerChar(config.layoutPerChar);  // 3.0.11-beta.288
    {  // 3.0.11-beta.290: our homunculus and mercenary AI's files and choices
        homunai::Choices ai;
        ai.aggressive = config.homunAggressive;
        ai.defend = config.homunDefend;
        ai.skills = config.homunSkills;
        homunaifiles::apply(config.homunAi, ai);
    }
    hudedit::frame(window, pk, pw, ph);
    g_parts.mark("hudedit", nowMs());
    // 2.5.16: [quality] world_scale - Direct3D 11 draws the world smaller and makes it larger before the interface;
    // Pause draws it whole (the game's own picture to compare with). 3.0.27-beta.72: Direct3D 12 the map's ground and
    // houses (core/small_world); 3.0.28-beta.1: by the slider and keep_fps's last step too
    renderer->setWorldScale(
        enhanced_ ? smallworld::shareOf(smallworld::drawnScale(config.worldScale, keepWorld_), light_) : 1.0);
    renderer->setLight(enhanced_ ? light_.flags : uint8_t(0));  // 2.5.20: Pause shows the game's own picture
    // 3.0.5-beta.2: [debug] profile - the frame's spans too (frame_profile); 3.0.5-beta.6: on while the test runs
    renderer->setProfile(config.profile || test_.running());
    if (upscale && (dlss || taa)) {  // the camera of the frame being shown: the motion of its pixels
        float view[12];
        float targetZ = 0;
        const bool known = readGameCamera(view);
        if (!known || !readCameraTargetDepth(targetZ)) targetZ = 0;
        noteGroundFactors();  // 3.0.20-beta.80
        noteCharacter(known);  // 3.0.27-beta.45
        renderer->setCamera(known, view, targetZ);
        if (known != cameraKnown_) {
            cameraKnown_ = known;
            LOG_INFO("%s: the game's camera %s", taa ? "TAA" : "DLSS",
                     known ? "found" : "not in view (no world shown, or another exe)");
        }
    }
    // AI textures: the pack's index notes the maps textures are seen on (making them); 0.25: the map's file - its lamps
    // and the torches the game does not show.
    if ((config.ai.on() && renderer->remote()) || !config.remix) {
        const std::string map = readGameMap();
        if (map != map_) {
            map_ = map;
            renderer->setMap(map);
            if (!map.empty()) nextMapSent_.clear();  // 3.0.27-beta.69: none expected with a new one
            modelcensus::mapChanged();  // 3.0.20-beta.3: the captured model nodes let go
            if (!map.empty()) LOG_INFO("map: %s", map.c_str());
            // 3.0.23-beta.5 (R-FPT4TT): a debug view on told at each map, with where to turn it off
            if (!map.empty())
                if (const std::string note = debugviews::note(config, language()); !note.empty())
                    sayOnScreen(wideOf(note));
            mapLightAt_ = map.empty() ? 0 : GetTickCount64() + 3000;  // 3.0.18-beta.5: the light the game holds
            // 3.0.17-beta.20 (a player: «поки я сам не хочу щось написати щоб він був сплячим»): a new map with the
            // chat's field empty - the battle mode's letters are the skills' again
            // 3.0.18-beta.186 (the tester again: the chat active after an NPC teleport): watched for the map's first
            // seconds too (watchNewMapTyping)
            mapCameMs_ = map.empty() ? 0 : GetTickCount64();
            typingTold_ = 0;
        }
    }
    watchNewMapTyping();  // 3.0.17-beta.20, 3.0.18-beta.186
    // 3.0.25-beta.3 ([effects] trodden_paths, trodden_grass): the map's warps from the reference once it is read - the
    // renderer joins them over the map's .gat into the paths trodden between them
    // 3.0.25-beta.4: and for the winter's roads, paths and 3D grass (the renderer knows the season and the land's
    // winter; the cells tell the map's roads from its grass)
    const EffectSettings& ways = config.effects;
    const bool winterWays =
        ways.seasons && ((ways.seasonSnow && (ways.seasonRoads || ways.seasonPaths)) || ways.seasonGrass);
    if ((ways.troddenPaths || ways.troddenGrass || winterWays) && !map_.empty() && warpsSent_ != map_)
        if (const std::shared_ptr<const refindex::Index> index = reference::index()) {
            std::vector<std::pair<int, int>> warps;
            const auto it = index->maps.find(map_);
            if (it != index->maps.end())
                for (const refindex::Warp& w : it->second.warps) warps.emplace_back(w.x, w.y);
            renderer->setMapWarps(map_, warps);
            warpsSent_ = map_;
            LOG_INFO("trodden paths: %s's %zu warps to the renderer", map_.c_str(), warps.size());
        }
    tellNextMap();
    // 3.0.18-beta.5 (the owner: «засветление стен» - the game's walls on in_sphinx1, moc_pryd05 half of the map's
    // light): the light uaRO.exe holds for the map (its way 0x74A858, diffuse 0x74A868, all round 0x74A828, as
    // FUN_004e4190 lights the ground by them), its environment at 0x7710B8 (the dark byte, the factors after it) and
    // the lightmaps' flag 0x6E4BE8 - 3 s into a map, once
    if (mapLightAt_ && GetTickCount64() >= mapLightAt_ && knownGameBuild()) {
        mapLightAt_ = 0;
        float way[3] = {}, diffuse[3] = {}, round[3] = {}, env[10] = {};
        uint8_t dark[2] = {};
        uint32_t lightmaps = 0;
        if (readGame(0x74A858, way, sizeof way) && readGame(0x74A868, diffuse, sizeof diffuse) &&
            readGame(0x74A828, round, sizeof round) && readGame(0x7710B8, dark, sizeof dark) &&
            readGame(0x7710C0, env, sizeof env) && readGame(0x6E4BE8, &lightmaps, sizeof lightmaps))
            LOG_INFO("map light: %s as the game holds it - way %.3f %.3f %.3f, diffuse %.3f %.3f %.3f, all round %.3f "
                     "%.3f %.3f; its environment: dark %u %u, %.3f %.3f %.3f | %.3f %.3f %.3f | %.3f %.3f %.3f | "
                     "%.3f; lightmaps %u", map_.c_str(), way[0], way[1], way[2], diffuse[0], diffuse[1], diffuse[2],
                     round[0], round[1], round[2], dark[0], dark[1], env[0], env[1], env[2], env[3], env[4], env[5],
                     env[6], env[7], env[8], env[9], lightmaps);
    }
    if (knownGameBuild()) {  // 3.0.2-beta.12: the world by the game's camera, read for it alone without DLSS
        float seen[12];
        watchMapLoad(readGameMap(), readGameCamera(seen), !waitForVblank || mapStarting());
    }
    // 2.2.1: the AI pictures' kinds as the file says now (a kind off hidden at once; 2.2.2: each kind of sprites
    // too); Pause: none
    const bool aiShown = enhanced_ && !light_.aiHidden;  // 2.5.20: super-light draws none of them
    renderer->setDrawQuality(enhanced_ && !light_.noAnisotropy ? config.anisotropy : 0,
                             enhanced_ && config.alphaToCoverage && !light_.noSupersampling,
                             aiShown ? aiKindsShown(config.aiNow) : uint8_t(0),
                             aiShown ? aiSpritesShown(config.aiNow) : uint8_t(0));
    testFrame(foreground);  // 3.0.5-beta.6: «Тест графіки» - its set is effects() below
    keepFrameRate(config, window);
    g_parts.mark("keepFrameRate", nowMs());
    readaheadwin::frame(map_);  // 3.0.22-beta.2: the slow reads kept by map, a map's read ahead off this thread
    loadingahead::frame();      // 3.0.27-beta.78: the next loading picture
    // 3.0.18-beta.186: [frames] light_skills - the game's light skill effects when the frames run short in a crowd
    if (const int fps =
            lightskillswin::frame(config.lightSkills && !config.keepEffects, keepAim(config), foreground, map_);
        fps >= 0)
        sayOnScreen(wideOf(settings::fmt(settings::tr(language(), settings::Text::LightSkillsOnNote),
                                         {std::to_string(fps), std::to_string(keepAim(config))})));
    // 0.87: [debug] profile; 3.0.5-beta.10: and while «Тест графіки» runs - where the game's thread goes on each set
    // (R-5A9BTU: Direct3D 11's «Високі» 63 ms of the processor a frame, nothing sampled with the profile off)
    Profiler::get().run(GetCurrentThreadId(), config.profile || test_.running() || view3dProfiling());
    Profiler::get().watch(GetCurrentThreadId(), window);  // 3.0.11-beta.94: the stall watch (R-3S33MK)
    // 2.2: the set and the groups made into the switches; 0.63: how much night now, by the clock; 0.74: the minute
    EffectSettings fx = effects();
    {  // 2.6.11: the minute for all that goes by the hour - the computer's clock or the player's chosen moment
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
    }
    // 3.0.22-beta.24 (the owner 19.11 «делай 1-4», 2): Ctrl+Shift+T - the time running fast in the clock's place
    if (const int lapsed = timelapsewin::frame(fx.clock, fx.dayNow, fx.timelapseSpeed); lapsed >= 0)
        applyLapse(fx, lapsed);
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
    // 1.9.3: Tab held in the console - the chosen effect off while it is held (the file as it is, that key 0)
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
    if (!consoleOff_.empty()) {
        const int night = fx.nightNow, day = fx.dayNow;
        const bool hallucinating = fx.hallucinatingNow;  // 3.0.16-beta.37
        fx = compareFx_;
        fx.nightNow = night;
        fx.dayNow = day;
        fx.hallucinatingNow = hallucinating;
    }
    // Pause: the game's own picture; 3.0.22-beta.30 (the sky black a moment after Pause): held - the renderer keeps the
    // map's own ground however long Pause lasts (it let it go after 10 s and made it anew after)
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
    renderer->setEffects(enhanced_ ? fx : effectsHeld());
    audio::setSleigh(sleighReady && fx.holidaySleighBells, fx.sleighShift);  // 3.0.25-beta.46: its bells, their box
    serverNightFrame(enhanced_ && fx.noServerNight);      // 2.6.13: the server's night by the clock and «Ночь»
    mapEntryFrame(config.connection, window);             // 2.6.17: the way onto a map ([connection])
    // A line per change of the picture's geometry; while the window is being resized at most two a second and the
    // final state once it settles (stage 3 review M7); it says when the target could not be made (0.4.1 review).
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
    gpu::PresentOptions o;
    o.vsync = config.vsync && waitForVblank;
    o.allowTearing = config.allowTearing;
    // 0.85, [frames] save_power: in the background (another window in front) 15 frames a second, with no map shown
    // (the login, the character select) 60 (light::savePowerFps; 30 before 3.0.11-beta.188); minimised - the minimised
    // branch above (light::minimisedFps, 3.0.26-beta.21).
    // 2.5.20: the battery's; 3.0.28-beta.3: the monitor's while the card has room (core/screen_rate)
    o.fpsLimit = light::fpsLimit(screenrate::limit(config.fpsLimit, screenHz_, config.vsync, screenRate_), light_);
    o.pacerSleeps = light_.pacerSleeps;
    const int idle = light::savePowerFps(foreground, !map_.empty());
    if (config.savePower && idle && (o.fpsLimit <= 0 || o.fpsLimit > idle)) o.fpsLimit = idle;
    o.sharpen = enhanced_ && config.sharpen > 0 && !light_.noSharpen ? float(config.sharpen - 1) / 99.0f
                                                                     : -1.0f;  // 1-100 -> CAS 0..1
    o.foreground = foreground;
    o.vsyncSetting = config.vsync;
    o.screenshot = screenshot;
    o.screenshotWhole = bigShot_ == 1 && !screenshot.empty();  // 3.0.13-beta.16: the target at its own size
    if (bigShot_ > 0) --bigShot_;
    o.hdr = config.hdr && enhanced_;  // 0.65: Pause shows the SDR picture
    o.hdrHighlights = config.hdrHighlights;  // 3.0.26-beta.20
    o.reflexYield = config.reflexYield;  // 3.0.28-beta.18
    o.thirdList = config.thirdList;      // 3.0.28-beta.23
    o.screenHz = screenHz_;
    o.crossPresent = config.crossPresent;  // 3.0.19-beta.9: through the screen's card (gpu/cross_present.cpp)
    o.gpuPriority = config.gpuPriority;    // 3.0.27-beta.9 (#290): the 64-bit renderer first at the card in front
    // 0.91: quieter in the background; the crowd's limiter thinned out. 3.0.3-beta.3: the music of the main game
    // window alone, unless [windows] others_music
    // 3.0.24-beta.64 (the owner 29.11 during the full check: «выключить еще и звук»): the volume behind other windows
    // by the window's real place - a game driven over the MCP counts as in front for its frames alone
    const bool reallyFront = !window || GetForegroundWindow() == window;
    soundFrame(reallyFront, mainWindow_ || config.windowOthersMusic, mainWindow_ || config.windowOthersSounds);
    notifier::frame(window, foreground, mainWindow_, config);  // 3.0.4-beta.3: whispers and the like from behind
    g_parts.mark("notifier", nowMs());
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
    if (loadingNow && (!waitForVblank || mapStarting())) {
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
    const double rendererFrom = nowMs();  // 3.0.18-beta.161: the renderer's present apart from our own work
    g_parts.mark("before the renderer's present", rendererFrom);  // 3.0.18-beta.169
    if (shown) renderer->present(window, out.cx, out.cy, source, o);
    const double rendererMs = nowMs() - rendererFrom;
    g_parts.begin(nowMs());  // the renderer's present not one of the driver's parts
    windowSwitch_.presented(light_.other);  // 3.0.3-beta.9: asked to be shown next - its whole picture answers
    if (!firstPicture_) {  // 2.12: the start went well (core/safe_mode)
        firstPicture_ = true;
        LOG_INFO("%s", safe::kFirstPicture);
    }
    GpuTiming gpuNow;  // 2.2.1: the card's work a frame - the counter's and the console's
    const bool timed = renderer->gpuTiming(gpuNow);
    rendererLoading_ = timed && gpuNow.loading;  // 3.0.6-beta.3: «Тест графіки» measures a set once it is done
    fps_.setGpu(timed ? &gpuNow : nullptr);
    // 3.0.4-beta.5: not in the photo mode's picture; 3.0.22-beta.28: the notes neither (Pause's line stood in the
    // owner's recordings)
    fps_.present(window, fpsShown_, photoNow());
    frameStats_.present(uint64_t(nowMs() * 1000.0));  // 3.0.24-beta.34: the MCP's perf (core/frame_stats)
    if (timed) lastGpu_ = gpuNow, lastGpuKnown_ = true;
    if (test_.running()) {  // 3.0.5-beta.6: the card's work of the set shown; the statistics leave the test out
        if (timed && gpuNow.serial != testGpuSerial_) {
            testGpuSerial_ = gpuNow.serial;
            test_.gpu(testClockS(), gpuNow.gpuMs, gpuNow.effects);
        }
    } else {
        noteUsage(foreground, out.cx, out.cy, timed ? &gpuNow : nullptr);  // 2.2.1
        // 3.0.22-beta.5 (idea 4): a laptop's frames with «Для ноутбука» and without it, for «Гра»
        laptopframes::frame(startup().computer.battery == 1, foreground && !map_.empty() && renderer, config,
                            o.fpsLimit);
    }
    if (console_.present(window, foreground, iniPath(), config, map_,
                         timed ? &gpuNow : nullptr)) {  // 1.9.3; 2.6.22: the map for «Только на этой карте»
        settingsChecked_ = 0;  // read at once, at the next present
        settingsKnown_ = false;
    }
    if (optionscardwin::takeChanged()) {  // 3.0.18-beta.122: «Налаштування» wrote the file - read it at once
        settingsChecked_ = 0;
        settingsKnown_ = false;
    }
    if (console_.takeTestAsk()) testStart();  // 3.0.5-beta.6
    // 3.0.21-beta.7: the console is the laboratory - «Розмістити інтерфейс» (3.0.11-beta.75) is «Налаштування»'s,
    // and the console's first row leads to «Налаштування»
    if (optionscardwin::takeLayoutAsk()) hudedit::open(window, "«Налаштування»");
    if (console_.takeSettingsAsk()) optionscardwin::open("the console");
    if (detailwin::takeAsk() && !optionscardwin::open("Alt+D")) Console::askOpen();
    if (console_.takeDumpAsk()) modelcensus::dumpAround();               // 3.0.20-beta.22
    switch (menuwin::takeAsk()) {  // 3.0.18-beta.121 (the concept «Ігровий інтерфейс»): the menu's own, its card gone
        case uagfx::menuwin::Action::Settings:  // 3.0.18-beta.122: «Налаштування» (the console while it is off)
            if (!optionscardwin::toggleOpen("the menu")) Console::askOpen();
            break;
        case uagfx::menuwin::Action::Layout: hudedit::open(window, "the menu"); break;
        case uagfx::menuwin::Action::Test: testStart(); break;
        case uagfx::menuwin::Action::Report: menuReport_ = 3; break;  // the shot a few frames on: the menu gone
        default: break;
    }
    ++stats_.frames;
    g_parts.mark("the rest of the present", nowMs());  // 3.0.18-beta.169: what no mark above took
    g_parts.frame();
    const double ownMs = nowMs() - presentFrom - rendererMs;
    stats_.ownMs += ownMs;  // 3.0.18-beta.161
    // 3.0.21-beta.8 (R-SPPSF3 «когда открываю Alt-O начинает сильно гудеть на видеокарте вентилятор»): what
    // «Налаштування» costs - the frames a second, the card's work and ours while it was open against the five seconds
    // before, told as it closes
    if (windowLoad_.frame(nowMs() / 1000.0, optionscardwin::shown(), timed ? gpuNow.gpuMs : -1.0, ownMs))
        LOG_INFO("options: %s", windowLoad_.told().c_str());
    notePace(presentFrom, rendererMs, foreground && !o.loading);  // 3.0.19-beta.51
    modelcensus::frame();                                         // 3.0.20-beta.1
    readTallyFrame(GetCurrentThreadId());                // the reads of the game's memory: this thread's, a frame
    uapad::clientmem::countOn(GetCurrentThreadId());     // the controller's checks of it likewise
    logStats(false);
}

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

// 3.0.2-beta.12 (the client build session: prt_fild08 loads in 3.7 s, cps.dll's inflating 6 times as fast changed
// nothing): each map's loading measured by itself - from its loading picture to its world (core/map_load.hpp), the
// game's thread sampled meanwhile (Profiler), with the frames shown, the bridge's times and cps.dll's inflating over
// it; one block in the log at its end.
void Context::watchMapLoad(const std::string& map, bool world, bool picture) {
    LARGE_INTEGER now, f;
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&f);
    frameMs_ = double(now.QuadPart) * 1000.0 / double(f.QuadPart);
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

// 0.76: every half minute the effects' costs into uaro-graphics\effect-costs.txt (the settings app shows them);
// [frames] keep_fps - the frames counted in five-second windows while the game is in front with every improvement on;
// two slow windows in a row (under 90 % of it) turn the costliest effect off for the rest of the game.
// 3.0.17-beta.20 (a player: «поки я сам не хочу щось написати щоб він був сплячим»), 3.0.18-beta.186 (the tester again:
// «обратно с портуешь через НПЦ чат стае активним і скіли не працюють бо пічатаються в строку»): a new map's first
// seconds - the battle mode's typing on with the chat's field empty and no Enter of the player's since the map came (an
// NPC's «Next» or a warp's menu before it, the game's own way in after): off, the letters the skills' again
void Context::noteGroundFactors() {
    float f[3] = {1.0f, 1.0f, 1.0f};
    if (!knownGameBuild() || !readGame(::uagfx::modelcensus::kFactors, f, sizeof f)) f[0] = f[1] = f[2] = 1.0f;
    camera::setGroundFactors(f);
    if (!groundFactorsTold_ && (f[0] != 1.0f || f[1] != 1.0f || f[2] != 1.0f)) {
        groundFactorsTold_ = true;
        LOG_INFO("own ground: the game draws its ground in the factors %.3f %.3f %.3f now (uaRO.exe 0x7710E4 - the "
                 "night, a dungeon's darkness): the own ground's walls in them too", f[0], f[1], f[2]);
    }
}

void Context::noteCharacter(bool known) {
    float view[12], at[3] = {};
    known = known && readCameraAndTarget(view, at);
    camera::setCharacter(known, at);
}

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

bool Context::drivenOverMcp() const {  // 3.0.24-beta.42
    return light::drivenOverMcp(config.mcpEnabled, mcpCalledMs_, GetTickCount64());
}

int Context::keepAim(const Config& config) const {
    return effect_costs::keepTarget(config.keepFps, config.fpsLimit, config.vsync, screenHz_, config.keepEffects);
}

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
    // 3.0.24-beta.38 (the owner: «оба»; the laptop's run: 4x MSAA 3-5 ms of a Radeon 610M's 16-21 ms frame): MSAA a
    // step lower first - Direct3D 12 alone draws it (scaledSamples_: what the renderer was given)
    const int drawn = renderer && !renderer->d3d11() && !renderer->remix() ? scaledSamples_ : 1;
    if (effect_costs::lowerMsaa(config.msaa, drawn, keepMsaa_)) {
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
        sayOnScreen(wideOf(settings::fmt(settings::tr(lang, settings::Text::KeepFpsMsaaNote),
                                         {settings::tr(lang, from), settings::tr(lang, to),
                                          std::to_string(int(fps + 0.5)), std::to_string(aim)})));
        return;
    }
    EffectSettings fx = effects();
    for (const std::string& k : keepOff_) effect_costs::drop(fx, k);
    std::set<std::string> passed = keepOff_;  // 3.0.4-beta.11: and what the player turned on in this game
    passed.insert(keepByHand_.begin(), keepByHand_.end());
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
    sayOnScreen(wideOf(thin ? settings::fmt(settings::tr(lang, note), {fpsNow, target})
                            : settings::fmt(settings::tr(lang, note), {name, fpsNow, target})));
}

// 3.0.4-beta.35: a line on the screen for 10 s (the frame counter's)
const Config& Context::interfaceConfig() {
    if (enhanced_) return config;
    if (!classicFresh_) {
        classic_ = classicLook(config);
        classicFresh_ = true;
    }
    return classic_;
}

void Context::sayOnScreen(const std::wstring& note, bool evenOff) {
    notes_.say(note, GetTickCount64(), enhanced_, evenOff);
    fps_.setNote(notes_.shown());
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
    sayOnScreen(wideOf(settings::fmt(settings::tr(language(), settings::Text::KeepFpsWorldNote),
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
            sayOnScreen(wideOf(settings::fmt(settings::tr(lang, settings::Text::CardRaisedNote), {setName(now)})));
            return;
        case card_speed::Step::Keep:
            LOG_INFO("card level: %s - the set %d kept (three minutes on it without the card holding the game back)%s",
                     s.adapter.c_str(), now, judge().settled() ? ", judged" : "");
            break;
        case card_speed::Step::Back:
            LOG_INFO("card level: %s - %.0f fps, under %d with the card %.1f ms a frame: the set %d too much, back to "
                     "%d, judged", s.adapter.c_str(), fps, config.keepFps > 0 ? config.keepFps : target, gpuMs, before,
                     now);
            sayOnScreen(wideOf(settings::fmt(settings::tr(lang, settings::Text::CardLoweredNote),
                                             {setName(before), setName(now)})));
            break;
        case card_speed::Step::Lower:
            LOG_INFO("card level: %s - holding the game back half a minute (%.0f fps, the card %.1f ms a frame): the "
                     "set %d -> %d, judged", s.adapter.c_str(), fps, gpuMs, before, now);
            sayOnScreen(wideOf(settings::fmt(settings::tr(lang, settings::Text::CardSlowNote),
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

const std::string& Context::iniPath() {
    if (iniPath_.empty()) iniPath_ = ourFile(layout::File::Ini);
    return iniPath_;
}

void Context::watchSettings() {
    const uint64_t now = GetTickCount64();
    if (settingsChecked_ && now - settingsChecked_ < 1000) return;
    settingsChecked_ = now;
    const std::string path = ourFile(layout::File::Ini);
    iniPath_ = path;  // 3.0.18-beta.172: the frame's users take it from here - not a file lookup each frame
    WIN32_FILE_ATTRIBUTE_DATA a{};
    if (!GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &a)) return;  // no file: the defaults stay
    const uint64_t size = (uint64_t(a.nFileSizeHigh) << 32) | a.nFileSizeLow;
    if (settingsKnown_ && CompareFileTime(&a.ftLastWriteTime, &settingsTime_) == 0 && size == settingsSize_) return;
    std::string text;
    if (!readTextFile(path, text)) return;  // the settings app is replacing it right now: the next look reads it
    settingsKnown_ = true;
    settingsTime_ = a.ftLastWriteTime;
    settingsSize_ = size;
    const LiveUpdate u = liveUpdate(config, parseConfig(text));
    config.written = u.next.written;  // 3.0.27-beta.73: what the settings' windows show - a value put back too
    if (u.applied.empty() && u.waiting.empty()) return;
    const Config was = config;
    config = u.next;  // render_scale, high_resolution, sharpen, vsync and fps_limit are read at every present
    settingsChanged();
    // 3.0.4-beta.11: an effect the player turns on now is theirs for this game - keep_fps leaves it (and gives back
    // one it had turned off)
    for (const std::string& k : effect_costs::turnedOn(was.effects, config.effects)) {
        keepByHand_.insert(k);
        if (keepOff_.erase(k)) LOG_INFO("keep_fps: effects.%s turned on again by the player - back on", k.c_str());
    }
    if (config.uiFilter != was.uiFilter) renderer->setUiSharp(config.uiFilter == UiFilter::Sharp);
    if (config.language != was.language)  // 3.0.11-beta.174: our words in the language chosen in the settings app
        setLanguage(
            settings::windowLang(settings::parseLang(config.language), PRIMARYLANGID(GetUserDefaultUILanguage())));
    if (config.crispText != was.crispText) {
        if (config.crispText) {
            crisp::install(true);
        } else {
            crisp::uninstall();
            LOG_INFO("crisp text: off (crisp_text = 0)");  // as at a start without it: the Diagnostics page reads it
        }
    }
    if (config.windowArt != was.windowArt) crisp::setWindowArt(config.windowArt);  // 0.41: the windows redrawn
    if (config.fullColour != was.fullColour) setFullColour(config.fullColour);  // 2.5.18: the textures loaded next
    if (config.aiNow.dyes != was.aiNow.dyes) setSpriteDyes(config.aiNow.dyes);  // 2.5.23: the frames written next
    if (config.logLevel != was.logLevel) wlog::setLevel(config.logLevel);
    if (config.fpsCounter != was.fpsCounter) fpsShown_ = config.fpsCounter;  // 2.2.1: at once
    if (config.sound.output != was.sound.output) soundOutput(config.sound.output);  // 3.0.4-beta.1
    if (config.sound.ambience != was.sound.ambience || config.sound.ambienceVolume != was.sound.ambienceVolume)
        audio::configureAmbience(config.sound.ambience, config.sound.ambienceVolume);  // 3.0.4-beta.7
    if (config.statsSend && usage_.begun()) {  // 2.2.1: what was changed in the game - what was liked, or not
        std::string lines;  // 2.2.2: the effects by what is drawn (a set made the player's own changes nothing)
        for (const std::string& a : usage::changes(was.effects, config.effects, cardLevel(), u.applied))
            usage_.change(a, lines);
        writeUsage(lines);
    } else if (!config.statsSend && was.statsSend && usage_.begun()) {
        std::string lines;
        usage_.close(lines);  // the leave taken back: the stretch so far, then nothing more
        writeUsage(lines);
    }
    std::string line = "settings: uaro-graphics.ini changed:";
    for (size_t i = 0; i < u.applied.size(); ++i) line += (i ? ", " : " ") + u.applied[i];
    if (!u.waiting.empty()) line += u.applied.empty() ? " at the next start:" : "; at the next start:";
    for (size_t i = 0; i < u.waiting.size(); ++i) line += (i ? ", " : " ") + u.waiting[i];
    LOG_INFO("%s", line.c_str());
}

// 0.10 logs: with frame generation on the game stood still twice for seconds - minimised, it turned out, and the log
// could not say why. Now it says when the window goes behind another or is minimised, which window took the front,
// and when it is back.
void Context::noteWindow(bool minimized, bool foreground) {
    const uint64_t now = GetTickCount64();
    std::string line;
    if (minimized != minimized_) {
        minimized_ = minimized;
        if (minimized) {
            minimizedAt_ = now;
            line = "the game's window is minimized, nothing is drawn (in front: " + foregroundName() + ")";
        } else {
            char text[96];
            std::snprintf(text, sizeof text, "the game's window is back after %.1f s",
                          double(now - minimizedAt_) / 1000.0);
            line = text;
        }
    } else if (!minimized && foreground != foreground_) {
        foreground_ = foreground;
        if (!foreground) {
            behindAt_ = now;
            line = "the game's window is behind " + foregroundName();
        } else {
            char text[96];
            std::snprintf(text, sizeof text, "the game's window is in front again after %.1f s",
                          double(now - behindAt_) / 1000.0);
            line = text;
        }
    }
    if (line.empty() || windowLines_ > 40) return;
    ++windowLines_;
    LOG_INFO("%s%s", line.c_str(), windowLines_ > 40 ? " (its changes are not logged any more)" : "");
}

// 3.0.19-beta.51 (R-EWK4E4: moc_fild10's 3D view at 56.6 fps under its limit of 60, each side some 7 ms to spare a
// frame - frames lost in jerks; core/frame_pace): this present's frame by its parts - the game's own from the last
// present's end, ours, the renderer's - with the game's archive reads in it. Not a loading picture's, nor one behind
// another window, nor the first after such or after a present cut short.
void Context::notePace(double from, double rendererMs, bool counts) {
    const double end = nowMs();
    framepace::GameFrame f;
    takeFrameReads(f);
    Profiler::get().shown();  // 3.0.28-beta.8: every one, a loading picture's and the first after it too
    const bool whole = paceBegun_ == paceEnded_ + 1;
    paceEnded_ = paceBegun_;
    f.draws = paceWork_;  // 3.0.19-beta.52
    paceWork_ = 0;
    if (counts && whole && !paceSkipped_ && paceEnd_ > 0.0) {
        f.made = std::max(0.0, from - paceEnd_);
        f.renderer = rendererMs;
        f.own = std::max(0.0, end - from - rendererMs);
        const gpu::RunMark& a = paceRunEnd_;
        const gpu::RunMark& b = paceRunFrom_;
        if (a.tsc && b.tsc > a.tsc && b.cycles >= a.cycles)
            f.ran = framepace::ranOf(f.made, b.cycles - a.cycles, b.tsc - a.tsc);
        framerecent::add(f);  // 3.0.22-beta.2: an NPC's talk opening told by its frames
        pace_.add(f);
    }
    paceSkipped_ = !counts;
    paceEnd_ = end;
    paceRunEnd_ = gpu::RunMark::now();
}

void Context::logStats(bool final) {
    const DWORD now = GetTickCount();
    if (!stats_.since) stats_.since = now;
    if (stats_.cpuMs < 0.0) stats_.cpuMs = threadCpuMs();
    const DWORD ms = now - stats_.since;
    if (!final && ms < 30000) return;
    // 2.5.15: how much of a core the game's thread had - its own work and ours in it, not its waits
    char busy[96] = "";
    if (ms && stats_.frames)
        std::snprintf(busy, sizeof busy, "; the game's thread busy %.0f %% of a core (%.1f ms a frame)",
                      (threadCpuMs() - stats_.cpuMs) * 100.0 / ms, (threadCpuMs() - stats_.cpuMs) / stats_.frames);
    char full[96] = "";  // 2.5.18
    if (fullColourTextures())
        std::snprintf(full, sizeof full, "; %u textures written in full colour so far (%u MB waiting)",
                      fullColourTextures(), unsigned(TextureLevels::fullBytes() >> 20));
    if (stats_.frames || stats_.readBacks)
        LOG_INFO("%u frames in %.1f s (%.1f fps), %u reads of the frame from the GPU%s%s%s%s%s", stats_.frames,
                 ms / 1000.0, ms ? stats_.frames * 1000.0 / ms : 0.0, stats_.readBacks, crisp::stats().c_str(),
                 sharpframes::stats().c_str(), sharpspecks::stats().c_str(), busy, full);
    if (const std::string pace = pace_.line(); !pace.empty()) LOG_INFO("%s", pace.c_str());  // 3.0.19-beta.51
    pace_.clear();
    // 3.0.18-beta.161 (the owner: «делай 1 и 2» - the costs measured before the game's access is redone): the
    // driver's own work at a present, the game's memory it read (each read a call into Windows) and the controller's
    // checks of that memory (a VirtualQuery each)
    if (stats_.frames) {
        uint32_t checks = 0;
        double checksMs = 0;
        uapad::clientmem::takeQueries(checks, checksMs);
        const std::string reads = takeReadTally();
        tellFastClock();  // 3.0.28-beta.13
        if (const std::string parts = g_parts.take(18); !parts.empty())
            LOG_INFO("%s; %s; %s", parts.c_str(), takeWordsCounts().c_str(),  // 3.0.18-beta.177: GDI's measures
                     takeTextSizesCounts().c_str());
        LOG_INFO("the driver's frame: %.2f ms of its own work at a present (the renderer's present apart); %s; the "
                 "controller's memory checks %.0f a frame (%.2f ms); %u reads of places gone (3.0.18-beta.165)",
                 stats_.ownMs / stats_.frames, reads.empty() ? "game memory: none read" : reads.c_str(),
                 checks / double(stats_.frames), checksMs / stats_.frames, saferead::takeFaults());
    }
    {  // 3.0.22-beta.42 (R-C8SA9Z: std::bad_alloc after two graphics tests): the game's address space, every 30 s
        // 3.0.22-beta.43 (the owner: «делать» - who holds it): by use - the files mapped in and the modules by name
        using MappedNameFn = DWORD(WINAPI*)(HANDLE, LPVOID, LPWSTR, DWORD);
        static const MappedNameFn mappedName = reinterpret_cast<MappedNameFn>(
            reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA("kernel32.dll"), "K32GetMappedFileNameW")));
        const auto fileOf = [](const wchar_t* path) {
            const wchar_t* slash = wcsrchr(path, L'\\');
            return utf8Of(slash ? slash + 1 : path);
        };
        std::map<uintptr_t, std::string> named;  // an allocation's name, once
        std::vector<addressroom::Region> regions;
        MEMORY_BASIC_INFORMATION m{};
        for (uintptr_t at = 0x10000; VirtualQuery(reinterpret_cast<LPCVOID>(at), &m, sizeof m) && m.RegionSize;) {
            addressroom::Region g{uint64_t(at), uint64_t(m.RegionSize),
                                  m.State == MEM_FREE     ? addressroom::Kind::Free
                                  : m.State == MEM_COMMIT ? addressroom::Kind::Committed
                                                          : addressroom::Kind::Reserved,
                                  m.Type == MEM_MAPPED  ? addressroom::Use::Mapped
                                  : m.Type == MEM_IMAGE ? addressroom::Use::Image
                                                        : addressroom::Use::Private,
                                  std::string()};
            if (m.State != MEM_FREE && m.Type != MEM_PRIVATE) {
                const uintptr_t base = reinterpret_cast<uintptr_t>(m.AllocationBase);
                auto it = named.find(base);
                if (it == named.end()) {
                    wchar_t path[MAX_PATH] = {};
                    if (m.Type == MEM_IMAGE)
                        GetModuleFileNameW(reinterpret_cast<HMODULE>(m.AllocationBase), path, MAX_PATH);
                    else if (mappedName)
                        mappedName(GetCurrentProcess(), m.AllocationBase, path, MAX_PATH);
                    it = named.emplace(base, path[0] ? fileOf(path) : std::string("(no name)")).first;
                }
                g.name = it->second;
            }
            regions.push_back(std::move(g));
            const uintptr_t next = reinterpret_cast<uintptr_t>(m.BaseAddress) + m.RegionSize;
            if (next <= at) break;
            at = next;
        }
        const addressroom::Room r = addressroom::sum(regions);
        LOG_INFO("memory: the game's address space - %u MB free (the largest piece %u MB), %u MB committed, %u MB "
                 "reserved; private %u MB, files mapped %u MB, modules %u MB - the largest named: %s",
                 r.freeMb, r.largestFreeMb, r.committedMb, r.reservedMb, r.privateMb, r.mappedMb, r.imageMb,
                 addressroom::ownersLine(r, 8).c_str());
    }
    // 3.0.11-beta.55 (R-9PP79T): the new interface's pictures painted meanwhile, and what they cost
    if (const std::string paints = uicost::take(); !paints.empty())
        LOG_INFO("interface: pictures painted in %.0f s - %s", ms / 1000.0, paints.c_str());
    stats_ = Stats{};
    stats_.since = now;
    stats_.cpuMs = threadCpuMs();
}

}  // namespace uagfx::win
