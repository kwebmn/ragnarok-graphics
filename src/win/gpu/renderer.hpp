#pragma once
#include <windows.h>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "core/config.hpp"
#include "core/effect_costs.hpp"
#include "core/frame.hpp"
#include "core/game_models.hpp"
#include "core/gpu_timing.hpp"
#include "core/image.hpp"
#include "core/load_parts.hpp"
#include "core/start_screen.hpp"

struct ID3D12Device;

namespace uagfx::gpu {

class Remote;
class Remix9;
class Renderer11;
class Upscaler;
class Supersample;
class Taa;

// Part 3: the renderer in the 64-bit process uaro-render64.exe ([renderer] bridge = 1).
struct BridgeOptions {
    std::string hostExe;             // uaro-render64.exe
    std::string gameDir;             // its log, uaro-render64.log, goes there
    std::string present = "auto";    // auto: the game's window, else a composition surface; window; composition
    bool dpiScale = true;            // composition: scaled for Windows scaling of a DPI-unaware game window
    std::string dlss = "off";        // off, dlaa, quality, balanced, performance, ultra, custom (2.4.2)
    bool dlssWait = false;           // 3.0.27-beta.95: [quality] dlss_wait
    int dlssScale = 75;              // 2.4.2: custom - % of the screen, or width x height when written (0: by %)
    int dlssWidth = 0;
    int dlssHeight = 0;
    std::string dlssModel = "auto";  // 2.4.2: DLSS's network - auto, k, j, l or m
    int frameGeneration = 0;          // 2-4: DLSS frame generation, 0 none
    bool reflex = true;               // 2.5.26: [frames] reflex - NVIDIA Reflex with DLSS
    bool dlssJitterInverted = false;  // test switches ([quality] dlss_jitter, dlss_motion)
    bool dlssMotionInverted = false;
    AiSettings ai;                    // AI textures ([ai])
    int logLevel = 1;                // LogLevel
    int logSlot = 1;                 // 3.0.3-beta.1: the game's log's slot - uaro-render64.exe's log takes it too
    std::string gpu;                 // 0.50.2: [renderer] gpu, "" the fast card
    std::string shaderCache;  // its shaders' file
    bool stateCache = true;   // [debug] state_cache, merge_draws
    bool mergeDraws = true;
    bool shaderVariants = true;  // 2.5.16: [debug] shader_variants
    bool recordScene = false;    // 3.0.17-beta.7: [debug] record_scene (core/scene_record.hpp)
};

// 3.0.2-beta.12: the game's thread in the bridge to uaro-render64.exe since the start (nothing without one)
struct BridgeTimes {
    double sentMs = 0.0;     // its frames' draws written and sent
    double shownMs = 0.0;    // its waits for the presents
    double roomMs = 0.0;     // 3.0.27-beta.72 (F176): its waits for room in the bridge - most of them inside sentMs
    double megabytes = 0.0;  // all it sent
    uint32_t full = 0, woken = 0;  // the messages that found no room, how often it looked again
};

struct PresentOptions {
    bool vsync = true;
    bool allowTearing = false;  // used only with vsync off, when Windows supports it
    int fpsLimit = 0;           // 0 = no limit
    float sharpen = -1.0f;      // CAS sharpness 0..1 of the picture on screen; below 0 = none
    bool foreground = true;     // the game's window is in front: frame generation only then
    bool vsyncSetting = true;   // vsync as set (vsync above is off for a Blt that shows at once); Remix's interval
    std::string screenshot;     // 0.54: the picture as shown, to this PNG file (Ctrl+Shift+F12); "" none
    bool screenshotWhole = false;  // 3.0.13-beta.16: the target at its own size (Direct3D 12), not the window's
    bool hdr = false;           // 0.65: [display] hdr - HDR10 where the monitor shows HDR (Direct3D 12)
    int hdrHighlights = 100;    // 3.0.26-beta.20: [display] hdr_highlights - % of the most over white (twice)
    bool crossPresent = false;  // 3.0.19-beta.9: [renderer] cross_present - shown through the screen's card
    bool gpuPriority = false;   // 3.0.27-beta.9 (#290): [renderer] gpu_priority (host/gpu_priority)
    bool pacerSleeps = false;   // 2.5.20: the battery saver - fps_limit kept by sleeping alone (FramePacer)
    // 3.0.2-beta.13: the game's loading picture while a map loads - the game's thread does not wait for its present
    // (Reflex's, frame generation's); not sent to the renderer
    bool loading = false;
    // 3.0.25-beta.21: [interface] seamless_maps - the frame drawn and not shown, the window keeping its picture (the
    // world's before the map's load): Direct3D 11's; Direct3D 12 is given no such frame, Remix none
    bool hold = false;
    // 3.0.28-beta.18: [frames] reflex_yield and the monitor's rate (0: not known) - the game's side alone
    bool reflexYield = false;
    bool thirdList = false;  // 3.0.28-beta.23: [frames] third_list, Direct3D 12's
    int screenHz = 0;
};

// Direct3D 12 behind the DirectDraw surfaces: plays frame records onto the render target the client draws into,
// reads that target back for the client and shows it in the window. Called under the driver's global lock.
class Renderer {
public:
    Renderer();
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    bool create(std::string& error);  // device, queue, heaps, shaders; false when Direct3D 12 is not usable
    // Part 3: the same, in uaro-render64.exe; false (and nothing left running) when that process cannot draw.
    bool createRemote(const BridgeOptions& o, std::string& error);
    bool remote() const { return remote_ != nullptr; }
    bool upscales() const;  // part 3: DLSS is ready (in uaro-render64.exe)
    // Part 4: through Direct3D 9's fixed function - RTX Remix when d3d9Path is its d3d9.dll (remix9.hpp).
    bool createRemix(const std::string& d3d9Path, HWND window, std::string& error);  // window: the game's, or null
    bool remix() const { return remix_ != nullptr; }
    // 0.46: with Direct3D 11 (renderer11.hpp) - graphics cards without Direct3D 12; its shaders kept in shaderCache.
    // 3.0.27-beta.77: `ready` as setShaderCache's
    bool createD3D11(const std::string& shaderCache, const std::string& ready, std::string& error);
    bool d3d11() const { return d3d11_ != nullptr; }
    void setWindow(HWND window);  // the game's window, as soon as it is known (Direct3D 9 makes its device on it)
    std::string adapterName() const;
    void setUiSharp(bool sharp);  // [display] ui_filter for interface draws
    // 3.0.3-beta.9: the game's wake (core/game_windows wakeName) - the frame limit's wait ends at it; after create().
    // The 64-bit renderer opens it by the game's process itself.
    void setWake(HANDLE event);
    void setStateCache(bool on);  // 0.88: [debug] state_cache (Direct3D 11)
    void setMergeDraws(bool on);  // 0.90: [debug] merge_draws (Direct3D 11)
    // 1B review M8: builds the pipelines whose keys file lists, so effects do not stutter the first time they are
    // drawn, and adds every new pipeline to it.
    void preparePipelines(const std::string& file);
    bool setTarget(int width, int height);  // the client's size: target (BGRA8) and depth (D32) at k = 1, black
    // Stage 3: from now on draw into a target k times the game's size (targetWidth x targetHeight); the current
    // picture is stretched into it, as the back buffer keeps its contents across a present. Stage 4: with `samples`
    // samples per pixel (1, 2, 4 or 8; fewer when the card or its memory has not that many).
    // Part 3: with upscale (and an upscaler, uaro-render64.exe) the world is drawn smaller with a jitter and DLSS
    // makes the target's size of it; MSAA is off then.
    bool setScale(double k, int targetWidth, int targetHeight, int samples = 1, bool upscale = false);
    // Part 3: the game's view matrix of the frame being drawn (false: not known - no motion).
    void setCamera(bool valid, const float view[12], float targetZ = 0);  // 1.4.2: targetZ - the character's depth
    // 3.0.13-beta.26: core/model_fade.hpp holeOf (zeros: none); .30 flags: 1 fade_models, 2 silhouette
    void setSeeThrough(const float hole[8], uint8_t flags);
    // 3.0.20-beta.3 (stage 2a of «Модели нашим рендером»): a static model node of the game's as it draws it, captured
    // by the driver - Direct3D 12's (through the bridge too) keep it; Direct3D 11 none
    void addGameModel(const gamemodels::Node& n);
    // 3.0.20-beta.4 (stage 2b): the frame's nodes the renderer draws in place of the game's; whether it drew them in
    // one of the last pictures (the driver's: through the bridge; the renderer's own: the last picture)
    void gameModelsFrame(const gamemodels::Frame& f);
    bool gameModelsLately() const;
    bool gameModelsShown() const;
    int samples() const;  // of the target now
    // Stage 4: anisotropic filtering of the world's textures (0 = off, else 2-16), and alpha testing as coverage in
    // draws without blending while the target has several samples.
    // aiShown: AI textures drawn instead of the game's (off with Pause, to compare).
    // 2.2.1: aiKinds - the kinds of AI pictures shown (aiKindsShown's bits), 0 none; 2.2.2: aiSprites - the sprites'
    // kinds shown (aiSpritesShown's bits)
    void setDrawQuality(int anisotropy, bool alphaToCoverage, uint8_t aiKinds = 0xFF, uint8_t aiSprites = 0xFF);
    // 2.3, uaRO Studio's keys in the game (bridge::StudioKeys): bit 0 the X-ray; bit 1 a pick at (x, y), the cursor
    // in the game's picture; bit 2 the picked texture's picture off or on again. Direct3D 12 alone.
    void setStudio(uint8_t flags, int x, int y);
    // 0.18: [effects] as they apply now (off with Pause); nothing in Remix's Direct3D 9.
    void setEffects(const EffectSettings& e);

    uint32_t createTexture(int width, int height, int levels);  // an ARGB8 texture; 0 on failure
    void releaseTexture(uint32_t id);                           // freed once the GPU no longer uses it
    // 0.23.1, 0.24: the texture is a frame of a map object the driver draws anew (core/map_objects.hpp: objects::Kind;
    // 0 none) - a 32-bit frame of its sprite, which the game draws from a texture of its own.
    void noteObjectTexture(uint32_t id, uint8_t kind);

    void execute(const FrameRecord& record);        // submits, does not wait
    bool readTarget(std::vector<uint32_t>& argb);   // waits; the game's width * height values, row-major
    // source: in game pixels; shown fitted into a swap chain of outputWidth x outputHeight (real pixels, stage 3).
    void present(HWND window, int outputWidth, int outputHeight, const Rect& source, const PresentOptions& options);

    // uaro-render64.exe's side of the bridge: a texture under the id the driver gave it; the composition surface
    // the game's window shows (when it takes no swap chain from this process); whether the last present found no
    // way to show the picture; whether the GPU is lost.
    bool createTextureAs(uint32_t id, int width, int height, int levels);
    // 2.5.16: [quality] world_scale - Direct3D 11 draws the world at this share (0.5-1) of the picture and makes it
    // larger before the interface; nothing elsewhere
    void setWorldScale(double share);
    // 3.0.28-beta.3 (core/finer): [quality] finer under DLSS - the world at the picture's own size (DLAA) while the
    // card has room, else the player's mode; nothing without DLSS
    void setFiner(bool on);
    // 2.5.20: the light modes' flags (core/light_mode.hpp light::Flag) - Direct3D 11's: the world's textures as their
    // colour alone, a 16-bit world, mip levels without blending; Direct3D 12 keeps its own picture
    void setLight(uint8_t flags);
    // 3.0.5-beta.2 (the user: «давай сделаем анализ, где именно идет больше всего расчетов»): [debug] profile - each
    // frame cut into spans, the card's and the processor's time of each into the log every 10 s (core/frame_profile)
    void setProfile(bool on);
    // 3.0.5-beta.6: the graphics test (core/graphics_test) - the profile's window so far into the log under `tag`
    // («profile [test 2/5 low]: ...»), "" dropped; the next windows by these cuts alone while `byCuts`
    void profileCut(const std::string& tag, bool byCuts);
    void setShaderVariants(bool on);  // 2.5.16: [debug] shader_variants (Direct3D 11)
    void setUpscaler(Upscaler* u);   // before setScale
    // 0.62: [display] ui_native - the world `ratio` times the picture, made smaller into it, the interface at the
    // picture's pixels (setScale with upscale then); false where it cannot (Direct3D 11, the 64-bit renderer).
    bool setSupersample(double ratio);
    bool setTaa(bool on);  // 0.75: [quality] taa - Direct3D 12 in the game's process; false when it is not used
    // 0.76: what the effects cost a frame, the last half minute (Direct3D 12 in the game's process); false: unknown
    bool effectCosts(effect_costs::Costs& out) const;
    // 2.2.1: the card's work a frame, the last half second (every renderer that times it); false: not measured
    bool gpuTiming(GpuTiming& out) const;
    BridgeTimes bridgeTimes() const;  // 3.0.2-beta.12: the game's thread in the bridge so far; nothing without it
    // 3.0.19-beta.42 (core/ground_thin): the driver - the renderer process drew its own ground in place of the game's
    // lately (only there: Direct3D 12 through the bridge); the renderer process - it did in the last picture
    bool ownGroundLately() const;
    bool ownGroundShown() const;
    bool canSupersample() const { return !remote_ && !d3d11_ && !remix_; }
    // 0.39.5, before create(): the shaders' code is kept in this file between starts - compiled once, not each time.
    // 3.0.24-beta.36: `other` the other renderer's (the game's process and uaro-render64.exe share the source): its
    // code taken for what this one's file has not. 3.0.27-beta.77: `ready` the update's file (layout kReadyShaders) -
    // made at the ship, so that the first start after an update compiles none
    void setShaderCache(const std::string& file, const std::string& other, const std::string& ready);
    // Before create(): Direct3D 12 and DXGI from this module (Streamline's sl.interposer.dll, so that frame
    // generation can take over the swap chain) instead of the system's.
    void setApi(HMODULE module);
    // Before create(): called with the device as soon as it exists, before anything is made on it (Streamline wants
    // slSetD3DDevice before the command queue, 0.10 log: "API hook is activated without device being created").
    void setOnDevice(void (*fn)(void* context, ID3D12Device* device), void* context);
    // AI textures (ai_textures.hpp, uaro-render64.exe): after create(). false: off, the reason in the log.
    bool startAiTextures(const std::string& gameDir, const AiSettings& settings);
    // 0.43, the pack builder (uaro-render64.exe --pack): the networks alone, after create(); then a picture at a time,
    // waiting for it - 4 times the size, by the network of its group (1.6: ai::Group), border as AiTextures::enlarge's.
    bool startAiForPack(const std::string& gameDir, const AiSettings& settings, std::string& error);
    bool enlargeForPack(int group, const uint32_t* argb, int width, int height, uint32_t border,
                        std::vector<uint32_t>& out, std::string& error);
    std::string packNetName(int group) const;
    // 2.3, uaRO Studio's engine (uaro-render64.exe --studio): the networks' pipelines alone, after create(); then a
    // picture 4 times as large by any model ("general", "anime", "anime6b", "gameai"; denoise for the general one,
    // -1 its default), the model loaded when it is first asked for. border as AiTextures::enlarge's.
    bool startAiForStudio(const std::string& gameDir, std::string& error);
    bool enlargeByModel(const std::string& model, int denoise, const uint32_t* argb, int width, int height,
                        uint32_t border, std::vector<uint32_t>& out, std::string& error);
    // The map the game shows ("prontera"; "" none): the texture pack's index notes the textures seen on it (AI
    // textures made); 0.25: its file is read for its lamps and the torches the game does not show.
    void setMap(const std::string& map);
    // 3.0.27-beta.69 (F168; core/next_map): the map the player walks to, "" none - Direct3D 12's 64-bit renderer reads
    // its world before they come there
    void expectMap(const std::string& map);
    // 3.0.27-beta.70 (F173): uaro-render64.exe's loop, with no message of the driver's there: whether there is a new
    // map's world to put up onto the card meanwhile; a little of it (some 2 ms) - how many ms to wait for a message
    // before the next of it
    bool idleWork() const;
    int idle();
    // 3.0.27-beta.72 (F176): uaro-render64.exe's thread after each thing it did while a map loads (core/load_parts):
    // the map's first picture shown, the load's line goes into the log
    void loadStep(loadparts::Part part);
    // 3.0.29-beta.1: a message handled (or the new world's parts put up) since `from` (the performance counter), its
    // name static - for a long frame's line, without what the frame's own counters tell already
    void handling();
    void handled(const char* name, long long from);
    void idled(long long ticks);  // 3.0.28-beta.47: that thread's wait for a message, for a long frame's line
    bool loading() const;  // 3.0.27-beta.75 (F180): from a map's name to its first picture shown
    // 0.25: the game's folder - its data and DATA.INI (the driver's own renderer; uaro-render64.exe has it at start).
    void setGameDir(const std::string& dir);
    // 3.0.25-beta.3 (the trodden paths, [effects] trodden_paths / trodden_grass): the map's warps' cells (x east, y
    // north) from the driver's reference - the renderer joins them over the map's .gat it reads itself
    void setMapWarps(const std::string& map, const std::vector<std::pair<int, int>>& warps);
    // AI icons (0.14): a picture the game copies into one of its windows - w x h straight ARGB, transparent where its
    // key skips - for the network; the picture made larger comes to the sink, keyed as asked. In the driver the sink
    // gets it from the bridge; in uaro-render64.exe the sink sends it over the bridge.
    using IconSink = void (*)(void* context, uint64_t key, int width, int height, const uint32_t* argb);
    // 0.40, before create() or createRemote(): told what the start does (core/start_screen.hpp) - the shaders loaded
    // or compiled one by one; through the bridge uaro-render64.exe's DLSS and AI textures too.
    using StartSink = void (*)(void* context, const start::Progress& progress);
    void setStartSink(StartSink sink, void* context);
    void requestIcon(uint64_t key, int width, int height, const uint32_t* argb);
    void setIconSink(IconSink sink, void* context);
    // 3.0.20-beta.82 (R-9VCE45, core/texel_check.hpp): where the renderer gets the game's own texels of a texture -
    // its copy on the card checked against them (Direct3D 11: Assumptio's glow, the first three times a game)
    using GameTexels = bool (*)(void* context, uint32_t texture, const Rect& r, std::vector<uint32_t>& argb);
    void setGameTexels(GameTexels source, void* context);
    // 3.0.24-beta.159 (R-SC9HX6 «два Геффена»; [view3d] real_towns): the map's models that are a field's painted copy
    // of the town beside it in the 3D view's near ring - told when the ring is drawn (`count` places of 9 floats: each
    // its .rsw's pos, rot, scale) and when it is not any more (none, the map empty). In the driver the sink gets them
    // from the bridge (win/model_census hides the game's own); in uaro-render64.exe it sends them over the bridge.
    using LeftOutSink = void (*)(void* context, const std::string& map, const float* places, size_t count);
    void setLeftOutSink(LeftOutSink sink, void* context);
    // 3.0.25-beta.29 (R-3GTWBA, malangdo: the ship's deck things hung in the air - the driver left the ship's node to
    // the renderer, which had none of it): the frame's nodes the renderer has none of, twice a second at most while
    // there are any. In the driver the sink gets them from the bridge (win/model_census gives them back to the game);
    // in uaro-render64.exe it sends them over the bridge.
    using UnknownModelsSink = void (*)(void* context, const uint32_t* ids, size_t count);
    void setUnknownModelsSink(UnknownModelsSink sink, void* context);
    // 3.0.22-beta.10 (R-3SA4RB, core/ground_light.hpp): a report - the next ground draw's light map checked against
    // the game's memory, both as pictures (Direct3D 11)
    void askGroundLightCheck();
    // Part 3, DLSS started after the device (in the background, so that the game does not wait for it): the DXGI
    // factory becomes Streamline's (upgrade = slUpgradeInterface) and the swap chain is made again through it at the
    // next present, so that Streamline sees every present. False: the factory stays the system's.
    bool upgradeFactory(bool (*upgrade)(void** object));
    void finish();                   // waits until the GPU has done everything submitted
    ID3D12Device* device() const;
    void setPresentSurface(HANDLE surface);
    bool presentRefused() const;
    bool lost() const;

    struct Impl;

private:
    Impl* impl_;
    Remote* remote_ = nullptr;
    Remix9* remix_ = nullptr;
    Renderer11* d3d11_ = nullptr;
    Supersample* supersample_ = nullptr;  // 0.62
    Taa* taa_ = nullptr;                  // 0.75
};

}  // namespace uagfx::gpu
