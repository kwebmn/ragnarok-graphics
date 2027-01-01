#include "win/context.hpp"

#include <algorithm>
#include <string>

#include "core/layout.hpp"
#include "core/light_mode.hpp"
#include "core/merc_ai.hpp"
#include "core/scale.hpp"
#include "win/actor_class_guard.hpp"
#include "win/assumptio_patch.hpp"
#include "win/aura_patch.hpp"
#include "win/blind_patch.hpp"
#include "win/buff_column.hpp"
#include "win/chat_patch.hpp"
#include "win/chat_window.hpp"
#include "win/crisp/crisp.hpp"
#include "win/damage_numbers.hpp"
#include "win/dx7/game_texels.hpp"
#include "win/effect_hook.hpp"
#include "win/equip_patch.hpp"
#include "win/exe_hot.hpp"
#include "win/ftol_patch.hpp"
#include "win/game_camera.hpp"
#include "win/game_files.hpp"
#include "win/game_windows.hpp"
#include "win/gpu/adapters.hpp"
#include "win/gpu/bridge_options.hpp"
#include "win/grid_cell_hook.hpp"
#include "win/ground_stage_patch.hpp"
#include "win/ground_thin.hpp"
#include "win/hit_hook.hpp"
#include "win/hp_patch.hpp"
#include "win/item_name_guard.hpp"
#include "win/load_pictures.hpp"
#include "win/loading_ahead.hpp"
#include "win/log.hpp"
#include "win/login_refusal.hpp"
#include "win/map_start.hpp"
#include "win/missing_file_box.hpp"
#include "win/model_census.hpp"
#include "win/msg_box.hpp"
#include "win/paths.hpp"
#include "win/pick_hook.hpp"
#include "win/platform.hpp"
#include "win/profiler.hpp"
#include "win/real_ddraw.hpp"
#include "win/res_tree_patch.hpp"
#include "win/resource_lock.hpp"
#include "win/shadow_patch.hpp"
#include "win/shield_patch.hpp"
#include "win/skill_saves.hpp"
#include "win/skill_sp_gate_patch.hpp"
#include "win/skin_names_hook.hpp"
#include "win/sort_guard.hpp"
#include "win/sprite_hook.hpp"
#include "win/start_screen.hpp"
#include "win/startup.hpp"
#include "win/text_sizes_hook.hpp"
#include "win/texture_hook.hpp"
#include "win/view3d.hpp"
#include "win/weight_rules.hpp"
#include "win/window_guard.hpp"
#include "win/window_mode.hpp"
#include "win/windows_draw.hpp"
#include "win/wings.hpp"
#include "win/world_mouse.hpp"

// The renderer started and the game's functions hooked, at its DirectDrawCreateEx; all of it let go at its end
namespace uagfx::win {
namespace {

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

}  // namespace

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
    warmReadTally();                   // 3.0.28-beta.40: not within a frame at the first half minute
    installTextSizes();                // 3.0.28-beta.37: the game's words measured once
    installChatFix();                  // 2.6.12: Enter in the chat box while a map loads (R-PVF8AV)
    installShadowFix();                // 3.0.4-beta.9: a shadow drawn while a map loads (R-VBDSCP)
    installHpShare();                  // 3.0.29-beta.70: the HP told before its most (R-JHCJV4)
    installAuraFix();                  // 3.0.22-beta.31: a level 99's teleport on the same map (R-JBG5MM)
    installAssumptioGlowFix();         // 3.0.26-beta.24: Assumptio's glow after a buffer NPC's cast
    installShieldLooks();              // 3.0.29-beta.70: the shields the game has no look for (R-2KR9SK)
    installGroundStageFix();           // 3.0.24-beta.31: the ground's light map stage whole (R-F4GZ3T)
    installResTreeFix();               // 3.0.23-beta.4: malangdo's entry (R-WS4ETW, R-NE7JVF)
    installWearGuard();                // 3.0.18-beta.174: an item worn at more places than the game takes (R-ZGN2US)
    installItemNameGuard();            // 3.0.24-beta.136: an item with no shown name (R-SRDKYB)
    actorclassguard::install();        // 3.0.24-beta.151: a player's figure sent a class with no name (R-NX46YS)
    installSkinNames();                // 3.0.28-beta.46: the skin asked once for each picture of the interface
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

}  // namespace uagfx::win
