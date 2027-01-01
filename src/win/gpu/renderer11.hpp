#pragma once
#include <windows.h>
#include <dxgiformat.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#include "core/config.hpp"
#include "core/drawn_picture.hpp"
#include "core/small_world.hpp"
#include "core/breath.hpp"
#include "core/critters.hpp"
#include "core/draw_batch.hpp"
#include "core/footsteps.hpp"
#include "core/frame_profile.hpp"
#include "core/game_camera.hpp"
#include "core/upload_later.hpp"
#include "core/game_models.hpp"
#include "core/game_models_card.hpp"
#include "core/game_models_place.hpp"
#include "core/model_census.hpp"
#include "core/own_ground.hpp"
#include "core/portal.hpp"
#include "core/cave_vault.hpp"
#include "core/trample.hpp"
#include "core/ground_cells.hpp"
#include "core/hills.hpp"
#include "core/living.hpp"
#include "core/seams.hpp"
#include "core/seasons.hpp"
#include "core/shader_cache.hpp"
#include "core/shader_variants.hpp"
#include "core/outdoors.hpp"
#include "core/point_shadows.hpp"
#include "core/weather.hpp"
#include "core/weather3d.hpp"
#include "core/wind.hpp"
#include "win/gpu/looks_worker.hpp"
#include "win/gpu/sharp_art_stats.hpp"
#include "win/gpu/draw_constants.hpp"
#include "win/gpu/map_world.hpp"
#include "win/gpu/own_sea.hpp"
#include "win/gpu/room_seen.hpp"
#include "core/own_ground_card.hpp"
#include "win/gpu/trodden_worker.hpp"
#include "win/gpu/horizon_baker.hpp"
#include "core/frame.hpp"
#include "core/ground_light.hpp"
#include "core/horizon.hpp"
#include "core/real_horizon_show.hpp"
#include "core/image.hpp"
#include "core/trees.hpp"
#include "core/map_objects.hpp"
#include "core/torch.hpp"
#include "core/retry_timer.hpp"
#include "win/gpu/frame_pacer.hpp"
#include "win/gpu/renderer.hpp"
#include "win/gpu/shaders.hpp"

struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11Texture2D;
struct ID3D11RenderTargetView;
struct ID3D11ShaderResourceView;
struct ID3D11DepthStencilView;
struct ID3D11VertexShader;
struct ID3D11PixelShader;
struct ID3D11InputLayout;
struct ID3D11Buffer;
struct ID3D11BlendState;
struct ID3D11DepthStencilState;
struct ID3D11RasterizerState;
struct ID3D11SamplerState;
struct ID3D11Query;
struct IDXGIFactory1;
struct IDXGISwapChain;

namespace uagfx::gpu {

class Ai11;

// 0.46: the game drawn with Direct3D 11 - for graphics cards without Direct3D 12 (Radeon HD 5000-7000, GeForce GTX
// 400-600 with old drivers, Intel HD 4000) and Windows 7 and 8. The same shaders as Direct3D 12's (shaders.cpp): the
// game's fixed function, the target at the window's size with the interface's filter, crisp text's twins, the
// picture fitted into the window with its sharpening; no DLSS. Feature level 11_0 takes shader model 5, 10_0 and 10_1
// shader model 4 (when the shaders compile for it). 0.47: the AI textures' ready pictures (ai11.hpp). 2.5-2.5.9: the
// effects, Direct3D 12's passes by the same shaders.
class Renderer11 {
public:
    Renderer11() = default;
    ~Renderer11();
    Renderer11(const Renderer11&) = delete;
    Renderer11& operator=(const Renderer11&) = delete;

    // The device and its shaders - from the update's readyShaders (3.0.27-beta.77), from shaderCache when a run kept
    // them, else compiled and kept there; the start screen is told of them.
    bool create(const std::string& shaderCache, const std::string& readyShaders, Renderer::StartSink sink,
                void* sinkContext, std::string& error);
    // 2.2.1: the card's work a frame, the last half second; false: not measured
    bool timing(GpuTiming& out) const {
        out = recent_;
        return recent_.gpuMs >= 0.0;
    }
    std::string adapterName() const { return adapter_; }
    bool setTarget(int width, int height);
    bool setScale(double k, int targetWidth, int targetHeight);
    // 2.5.16: [quality] world_scale - the world drawn at this share (0.5-1) of the picture and made larger before the
    // interface, which stays at the picture's pixels (an HD 6570: the world was most of the frame)
    void setWorldScale(double share) {  // 3.0.28-beta.33: whole with no card (smallworld::shareOn)
        worldScale_ = std::clamp(smallworld::shareOn(share, software_), 0.5, 1.0);
    }
    void setLight(uint8_t flags) { lightWanted_ = flags; }  // 2.5.20: taken at the next frame's start
    void setProfile(bool on) { profileWanted_ = on; }  // 3.0.5-beta.2: [debug] profile, taken at a frame's start
    // 3.0.5-beta.6: the graphics test's window ends at the frame's end (frame_profile::Flush)
    void profileCut(const std::string& tag, bool byCuts) { pflush_.cut(tag, byCuts); }
    uint32_t createTexture(int width, int height, int levels);
    // 2.5.13: under the number the game's side gave it (Direct3D 11 on its own thread: Remote numbers them)
    bool createTextureAs(uint32_t id, int width, int height, int levels);
    void releaseTexture(uint32_t id);
    void execute(const FrameRecord& record);
    bool readTarget(std::vector<uint32_t>& argb);
    void present(HWND window, int outputWidth, int outputHeight, const Rect& source, const PresentOptions& options);
    void saveScreenshot(const std::string& path);  // 0.54: the back buffer as it is now, to a PNG
    void setEffects(const EffectSettings& e) {  // 0.59: the colours (grade) are drawn here
        const bool season = e.season != effects_.season, weatherKind = e.weatherKind != effects_.weatherKind;
        // 3.0.25-beta.5: the season's weather turned on or off (weather::drawnKind)
        const bool seasonal = e.seasons != effects_.seasons || e.seasonSnowfall != effects_.seasonSnowfall;
        // 3.0.25-beta.7: the bright autumn's drier grass the map's year's, the crowns' season said again - their boxes
        const bool crowns = e.seasons != effects_.seasons || e.seasonAutumn != effects_.seasonAutumn ||
                            e.seasonBlossom != effects_.seasonBlossom || e.treeSeasons != effects_.treeSeasons;
        effects_ = e;
        if ((season || crowns) && !map_.empty()) {  // 2.6.22: another season chosen - the map's year at once (setMap)
            const living::Place was = place_;
            takeSeason();
            logCrowns();
            if (!(place_ == was)) critterWorld_.setPlace(place_);  // 2.7.5: its creatures anew if they change
        }
        if ((weatherKind || season || seasonal) && !map_.empty()) {  // 2.6.22: another weather chosen - at once
            takeWeather();
            weatherLogged_ = false;  // the log told it anew
        }
    }
    // 2.6.22: the map's trees, place and year by the month of the season chosen (effects.season)
    // 3.0.22-beta.24: a new map takes its year at once, another season chosen on it goes there by easeYear
    void takeSeason(bool newMap = false) {
        const int month = seasons::monthFor(effects_.season, trees::monthNow());
        season_ = trees::seasonOf(map_, month);
        place_ = living::placeOf(map_, outdoors_, season_ == trees::Season::Autumn);
        yearTarget_ = seasons::of(map_, month, outdoors_, place_);
        if (effects_.seasons && effects_.seasonAutumn) yearTarget_ = seasons::withBrightAutumn(yearTarget_, month);
        if (newMap) year_ = yearTarget_;
        place_ = seasons::withYear(place_, yearTarget_);  // 2.7.5: no insects in winter
    }
    // 3.0.22-beta.24 (the owner 19.11 «делай 1-4», 3): once a frame the year shown a step nearer the map's
    void easeYear() {
        const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
        const float seconds = yearAt_ < 0.0 ? 0.0f : float(std::min(now - yearAt_, 0.25));
        yearAt_ = now;
        if (!seasons::same(year_, yearTarget_))
            year_ = seasons::ease(year_, yearTarget_, seconds, float(effects_.seasonFade));
    }
    void setMap(const std::string& map) {  // 0.79: the region's look; 1.7: the trees' season
        map_ = map;
        outdoors_ = outdoors(map);
        grass_ = grassGrows(map);  // 3.0.18-beta.252: and a castle's courtyards
        castle_ = castleGrounds(map);
        hallsLogged_ = false;
        torchKeeper_.clear();  // 2.6.17: a new map's torches
        shine_ = floorShine(map);  // 2.5.17
        desert_ = desert(map);  // 2.5.2: the prints in the sand
        footTracker_.clear();
        breathTracker_.clear();  // 3.0.25-beta.13
        lavaLogged_ = false;
        takeSeason(true);  // 2.5.4: as Direct3D 12's; 2.6.22: the chosen season's; 3.0.22-beta.24: at once
        logCrowns();       // 3.0.25-beta.7
        waterLevelKnown_ = false;
        forgetGround();  // 3.0.27-beta.79 (F188)
        groundLifeLogged_ = grassLogged_ = false;
        critterWorld_.setPlace(place_);  // 2.5.4: a new map - everything goes
        crittersTime_ = 0.0f;
        takeWeather();  // 2.6.22: the map's own, or the one chosen; 3.0.25-beta.5: the season's (drawnKind)
        mistLogged_ = weatherLogged_ = false;
        mapWorld_.setMap(map);  // 2.5.1: its file - the lamps' lights
        mapWorld_.setSnowHold(snowHoldWanted());  // 3.0.27-beta.51: told with the map, read with it
        trodden_.newMap(map);   // 3.0.25-beta.3
        if (!map.empty()) fadeStart_ = waterTime();  // 2.5.2: the world comes in from black (0.83)
        groundMap_ = groundlight::Tally{};  // 3.0.22-beta.10: the new map's ground, its light map checked anew
        groundMapFrames_ = 0;
        groundMapAt_ = GetTickCount64();
        groundMapChecked_ = false;
    }
    void setGameDir(const std::string& dir) {  // 2.5.1: the map files (3.0.24-beta.58: the horizon's bake too)
        gameDir_ = dir;
        mapWorld_.setGameDir(dir);
        trodden_.setGameDir(dir);  // 3.0.25-beta.3: the map's .gat
    }
    // 3.0.25-beta.3: the map's warps (the driver's reference) - its trodden paths are made between them
    void setMapWarps(const std::string& map, const std::vector<std::pair<int, int>>& warps) {
        trodden_.setWarps(map, warps);
    }
    void noteObjectTexture(uint32_t id, uint8_t kind) { objectTextures_.note(id, objects::Kind(kind)); }  // 0.61
    void setUiSharp(bool sharp) { uiSharp_ = sharp; }
    void setWake(HANDLE event) { pacer_.setWake(event); }  // 3.0.3-beta.9
    void setStateCache(bool on) { stateCache_ = on; }  // 0.88: [debug] state_cache
    void setShaderVariants(bool on) { variantsWanted_ = on; }  // 2.5.16: [debug] shader_variants
    void setMergeDraws(bool on) { mergeDraws_ = on; }  // 0.90: [debug] merge_draws
    void setCamera(bool valid, const float view[12], float targetZ = 0);  // 0.99: the game's camera (the modern water)
    void setSeeThrough(const float hole[8], uint8_t flags) {  // 3.0.13-beta.26; .30 flags
        std::copy(hole, hole + 8, hole_);
        holeFlags_ = flags;
    }
    // 3.0.20-beta.10 (the owner's «делай все сразу»): «Моделі нашим рендером» - the game's still models the driver
    // captured, kept on the card (game_models11.cpp); the frame's list of those it left out of the game's draw; whether
    // the last picture could draw them (the driver's word)
    void addGameModel(const gamemodels::Node& n);
    void gameModelsFrame(const gamemodels::Frame& f) { modelsNow_.told(f); }
    bool gameModelsShown() const { return modelsNow_.shown(); }
    void setAnisotropy(int anisotropy) { anisotropy_ = anisotropy; }
    // 0.47: the AI textures from the texture pack (none made); false: off, the reason in the log.
    bool startAi(const std::string& gameDir, const AiSettings& settings);
    // Pause: the game's own textures (0); 2.2.1: the kinds shown; 2.2.2: the sprites' kinds shown
    void setAiShown(uint8_t kinds, uint8_t sprites);
    void requestIcon(uint64_t key, int width, int height, const uint32_t* argb);
    void setIconSink(Renderer::IconSink sink, void* context);
    void setLeftOutSink(Renderer::LeftOutSink sink, void* context) {  // 3.0.29-beta.27
        leftOutSink_ = sink;
        leftOutContext_ = context;
    }
    void setGameTexels(Renderer::GameTexels source, void* context) {  // 3.0.20-beta.82
        gameTexels_ = source;
        gameTexelsContext_ = context;
    }
    void askGroundLightCheck() { groundAsked_ = true; }  // 3.0.22-beta.10: a report - the next ground draw's
    void finish();
    bool lost() const { return lost_; }

private:
    struct Texture {
        ID3D11Texture2D* texture = nullptr;
        ID3D11ShaderResourceView* srv = nullptr;
        int width = 0, height = 0, levels = 1;
        std::vector<SpriteCell> cells;  // 0.60.1: a sprite cache's cells and what each holds (the shadows)
        bool leafy = false;             // 0.64: leaves (core/foliage.hpp): swayed in the world
        bool crown = false;             // 3.0.29-beta.19: the anime world's leaves (foliage::animeLeaves)
        int windows = -1;               // 3.0.29-beta.36: its marked windows (core/town_windows), -1 none known
        // 2.5.1: how much its picture looks like fire and its colour, or lights in its own colour (core/effect_light)
        float fire = 0.0f, fireColour[3] = {0, 0, 0};
        float light = 0.0f, lightColour[3] = {0, 0, 0};
        uint32_t looksSerial = 0;  // 3.0.20-beta.36: its last whole upload's (the looks of older pixels not taken)
        uint32_t looksFirst = 0;   // 3.0.20-beta.45: its first whole upload's - the looks of its own uploads taken
        // 1.14: its material (materials11.cpp) and the picture it was made from (the game's or the AI's)
        ID3D11Texture2D* mat = nullptr;
        ID3D11ShaderResourceView* matSrv = nullptr;
        const void* matFor = nullptr;
        // 3.0.29-beta.8: drawn anew for the anime world (drawn_pictures11.cpp), from the picture drawnFor
        ID3D11Texture2D* drawn = nullptr;
        ID3D11ShaderResourceView* drawnSrv = nullptr;
        const void* drawnFor = nullptr;
        bool drawnLeaves = false;
        ID3D11Texture2D* lines = nullptr;  // 3.0.29-beta.13: how far each point is from a line of the drawing
        ID3D11ShaderResourceView* linesSrv = nullptr;
        // 2.5.20: super-light - a view of its last level (or the last of 16 a side: transparent), and its level
        ID3D11ShaderResourceView* flat = nullptr;
        int flatLevel = 0;
        bool transparent = false;  // a texel of its level 0 not opaque
        // 3.0.20-beta.82 (the texel check's line): taken from pool_ (a texture the game let go of), level 0's
        // uploads since and whether one of them was the whole level
        bool pooled = false, sentWhole0 = false;
        uint32_t sent0 = 0;
    };
    struct Target {  // a picture drawn into and read from
        ID3D11Texture2D* texture = nullptr;
        ID3D11RenderTargetView* rtv = nullptr;
        ID3D11ShaderResourceView* srv = nullptr;
        int width = 0, height = 0;
        DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN;  // 2.5.21: the 16-bit world's B5G6R5 among them
    };
    // 1.0: the glow of the effects (glow11.cpp, as Direct3D 12's effects.cpp): from the world's first draw that adds
    // light the draws write that light into a second target too; at the interface it is shrunk level by level,
    // blurred back up and added onto the picture.
    static constexpr int kGlowLevels11 = 8;
    bool glowWanted() const {
        return effects_.glow && effects_.glowStrength > 0 && drawGlowPs_ && glowDownPs_ && glowUpPs_ && glowAddPs_;
    }
    bool startGlow();
    void addGlow();
    void glowPass(ID3D11PixelShader* ps, ID3D11ShaderResourceView* src, int srcW, int srcH, ID3D11RenderTargetView* dst,
                  int dstW, int dstH, ID3D11BlendState* blend, float factor, float strength, bool first);
    ID3D11PixelShader* drawGlowPs_ = nullptr;
    ID3D11PixelShader* drawLeanPs_ = nullptr;  // 2.5: draw_ps / draw_glow_ps without the world's extras
    ID3D11PixelShader* drawGlowLeanPs_ = nullptr;
    ID3D11PixelShader* waterGlowPs_ = nullptr;
    ID3D11PixelShader* glowDownPs_ = nullptr;
    ID3D11PixelShader* glowUpPs_ = nullptr;
    ID3D11PixelShader* glowAddPs_ = nullptr;
    Target glow_;
    Target glowChain_[kGlowLevels11];
    int glowLevels_ = 0;
    bool glowActive_ = false;  // the world's draws write into glow_ too
    bool glowDrawn_ = false;   // ... and some did this frame
    bool glowFailed_ = false;  // not made at this size
    bool makeTarget(Target& t, int width, int height, DXGI_FORMAT format);
    bool ensureGrass3dNearest(int w, int h);  // 3.0.24-beta.124
    // sixteen (2.5.20): D16 for the 16-bit world, else D32
    bool makeDepth(int width, int height, ID3D11Texture2D*& depth, ID3D11DepthStencilView*& dsv, bool sixteen);
    // 1.0.1: the game's fireflies drawn anew (torches11.cpp, firefly_ps as Direct3D 12's): taken from its draws, each
    // a soft blinking light added at the interface, behind what stands in front of it
    struct Fly11 {
        float x, y, rhw, size, alpha, colour[3], seed;
    };
    std::vector<Fly11> flies_;
    ID3D11PixelShader* fireflyPs_ = nullptr;
    // 1.14, the materials (materials11.cpp, as Direct3D 12's materials.cpp): made from a texture's picture by
    // material_ps, a few a frame, then read by the ground's and the models' draws (t2, shade() bit 28)
    ID3D11PixelShader* materialPs_ = nullptr;
    int materialsMade_ = 0;
    bool materialsLogged_ = false;
    bool materialsWanted() const { return effects_.materials && effects_.materialsStrength > 0 && materialPs_; }
    bool ensureMaterial(Texture& t, ID3D11ShaderResourceView* source);
    static void dropMaterial(Texture& t);
    ID3D11PixelShader* drawnPs_ = nullptr;  // 3.0.29-beta.8
    drawnpic::Counter drawnCount_;
    bool drawnWanted() const { return effects_.anime && effects_.animeDrawn && drawnPs_; }
    bool handWanted() const { return drawnWanted() && effects_.animeHand; }  // 3.0.29-beta.13
    bool hdPictures_ = false;
    bool ensureHand(Texture& t, ID3D11ShaderResourceView* source, bool ground);
    void handConstants(bool ground, Constants& c) const;
    void drawnState();  // what each of drawn_ps's passes stands on
    void drawnPicturesFrame();
    // 3.0.29-beta.36 (as Direct3D 12's): the towns' marked windows (town_windows11.cpp)
    struct WindowPic {
        ID3D11Texture2D* texture = nullptr;
        ID3D11ShaderResourceView* srv = nullptr;
    };
    std::unordered_map<int, WindowPic> windowPics_;
    int windowsLeft_ = 0;  // to be made this frame yet
    std::string windowsMap_;
    float windowsLit() const;
    void windowPicturesFrame();
    void dropWindowPictures();
    ID3D11ShaderResourceView* windowsOf(const Texture& t);
    bool ensureDrawn(Texture& t, ID3D11ShaderResourceView* source, bool ground);
    static void dropDrawn(Texture& t);
    void materialConstants(bool ground, Constants& c) const;
    bool firefliesWanted() const { return effects_.fireflies && effects_.firefliesBrightness > 0 && fireflyPs_; }
    bool takeFirefly(const FrameRecord& rec, const DrawCmd& d);
    void applyFireflies();
    void applyGrade();  // 0.59
    // 3.0.5-beta.4 (R-DEYFZY): with the world drawn smaller its colours are put off (gradeLater_) to the pass that
    // makes it larger (world_grade_ps) - the copy and the colours' own pass spared; a pass that draws over the world
    // before that (the weather, the fireflies, the darkness, the glow) has them put on first (gradeNow), as before
    void gradeNow();
    void gradePass();
    bool gradeLater_ = false;
    ID3D11PixelShader* worldGradePs_ = nullptr;
    ID3D11PixelShader* plainPs_ = nullptr;  // 3.0.28-beta.32: plain_ps, a copy of one tap; none: present_ps
    void applyNight();  // 0.63
    // 2.5: the low mists, the map's weather (or the motes) - Direct3D 12's haze.cpp and weather.cpp passes by the
    // same shaders, with the game's camera (setCamera) and the depth (t3) (2.7.17: the sky past the map's edge gone)
    void applyMist();
    void applySky3d();  // 3.0.19-beta.6: the 3D view's sky and haze (sky3d_ps)
    int skyPartsNow() const;  // 3.0.20-beta.72: the sky's parts with the far ranges (as Direct3D 12's)
    int waterSkyParts() const;  // 3.0.27-beta.59: those the water mirrors
    void skyPass(bool fill);  // 3.0.20-beta.48: the sky before the world's blended draws, the haze at its end
    void applyWeather();
    // 2.5.1: the soft shadows where surfaces meet (ao.cpp: a mask at a half or a quarter of the size, blurred twice,
    // multiplied in) - before the characters
    void applyAo();
    bool animeWanted() const { return effects_.anime && animeFlatPs_ && animePs_; }  // 3.0.29-beta.4
    void applyAnime();
    // 2.5.2: the bloom and the new map's fade (ao.cpp applyBloom: the bright
    // parts at a quarter of the size, blurred twice each way, added) - before the colours
    void applyBloom();
    float mapFadeNow();  // 1 when done
    // 2.5.2: the steps the characters left - prints in the snow and the sand, dust on dry ground (ao.cpp applySteps)
    // - and the rings on the water where they go (water_ps), the feet followed from the game's round shadows
    void applySteps();
    void noteFoot(const FrameRecord& rec, const DrawCmd& d);
    int stepKind() const {  // 1 snow, 2 sand, 3 dust, 0 none
        if (!effects_.footprints || !stepsPs_) return 0;
        return weather_ == weather::Kind::Snow || winterSnowLies() ? 1
               : desert_                                         ? 2
               : outdoors_ && effects_.stepDust                  ? 3
                                                                 : 0;
    }
    // 3.0.25-beta.4: the winter's snow on the ground (as Direct3D 12's)
    bool winterSnowLies() const {
        return effects_.seasons && effects_.seasonSnow && year_.snow > 0.0f && outdoors_ &&
               weatherChosen_ != weather::Kind::Snow;  // 3.0.25-beta.5: the season's own snowfall on it too
    }
    // 3.0.26-beta.19 ([effects] season_halo): the winter's snow on this map's ground (as Direct3D 12's)
    bool snowGroundShown() const {
        return seasonsShown() && effects_.seasonSnow && groundLifeWanted() && yearShown().snow > 0.0f;
    }
    std::string haloToldMap_;  // 3.0.26-beta.19: the gold halo told once a map
    // 3.0.29-beta.65 ([effects] season_snow_tone): the snow's tone as the shaders take it (as Direct3D 12's)
    uint32_t snowToneNow() const { return seasons::snowTone(effects_.seasonSnowTone, animeWanted()); }
    // 3.0.25-beta.5 (the owner 9.12 «делай все» - the seasons page, items 5, 12-19; renderer11.cpp, as Direct3D 12's):
    // the winter's air, water and day
    int monthShown() const;
    weather::Now weatherNow() const;  // drawn this moment: the map's own or the schedule's snow (kind None: none)
    void takeWeather();               // the map's: the chosen, the season's with the snowfall's box (drawnKind)
    seasons::Look yearShown() const;  // the year with the scheduled snowfall's snow on it (item 5)
    bool coolWanted() const;          // item 19
    float winterLight() const;        // 3.0.25-beta.15: Lutie's light, as Direct3D 12's
    night_look::Look nightLookNow() const;  // 3.0.27-beta.52: the light of the time, as Direct3D 12's
    float winterSky() const;          // item 17 (0-1)
    float iceNow() const;             // item 12 (0-1)
    float winterSeaNow() const;       // item 14 (0-1)
    bool seaWater() const;            // the map's water a sea's (kept by map)
    mutable std::string seaOf_;
    mutable bool seaKept_ = false;
    const SeaRidge& seaRidgeNow() const;  // 3.0.29-beta.34
    mutable SeaRidge seaRidgeKept_;
    mutable std::string seaRidgeOf_;
    bool snowfallTold_ = false, blizzardTold_ = false;
    static constexpr float kRippleLife = 1.6f;
    bool ripplesWanted() const { return effects_.ripples && effects_.water && waterPs_; }
    float stepLife() const {
        const float prints = stepKind() == 3 ? 0.9f : stepKind() == 1 ? 25.0f : stepKind() ? 14.0f : 0.0f;
        return std::max(std::max(prints, ripplesWanted() ? kRippleLife : 0.0f),
                        effects_.splashes ? 2.0f : 0.0f);
    }
    // 2.5.2: the chimneys' smoke (smoke_ps) and the lava (lava_ps) drawn by their own shaders, the lava lighting
    // around it in the torches' pass (draw.cpp, torches.cpp)
    bool smokeWanted() const { return effects_.smoke && smokePs_ && smokeGlowPs_; }
    bool lavaWanted() const { return effects_.lava && lavaPs_ && lavaGlowPs_; }
    bool lavaMap() const {
        const rsw::World* w = mapWorld_.world();
        return (w && w->waterType == 4) || map_ == "mag_dun01" || map_ == "mag_dun02" || map_ == "tak_run";
    }
    void noteLava(const FrameRecord& rec, const DrawCmd& d);
    // 2.5.3: the hot air shimmering (heat_ps, heat.cpp) over the flames, the burning skills and the lava, the
    // portals' air turning, the desert far off - its spots gathered by the torches' pass
    struct HeatSpot11 {
        float x, y, radius, strength;  // target pixels; below 0 a portal's swirl
    };
    std::vector<HeatSpot11> heatSpots_;
    void applyHeat();
    bool heatWanted() const { return effects_.heat && effects_.heatStrength > 0 && heatPs_; }
    // 3.0.16-beta.37 (impl.hpp's): [effects] hallucination_wave - how much the picture sways now (0-1)
    float waveLevel_ = 0.0f;
    double waveAt_ = 0.0;
    float waveNow() {
        const double now = double(GetTickCount64()) / 1000.0;
        const float step = float(std::clamp(now - waveAt_, 0.0, 0.25));
        waveAt_ = now;
        const bool on = effects_.hallucinationWave && effects_.hallucinatingNow;
        waveLevel_ = std::clamp(waveLevel_ + (on ? step / 2.0f : -step), 0.0f, 1.0f);
        return waveLevel_;
    }
    float heatUser() const { return float(std::clamp(effects_.heatStrength, 0, 200)) / 100.0f; }
    // 2.5.3: the portals (torches.cpp notePortal) followed from frame to frame - a soft light about each (2.7.54: by
    // the map warps' floors' middles, in lilac)
    bool portalsWanted() const { return effects_.portals && effects_.portalsStrength > 0; }
    // 2.7.54: the new portal - the game's own draws of the map warps shaded anew where it draws them (as draw.cpp)
    bool newPortalWanted() const {
        return portalsWanted() && effects_.portalNew && portalDrawPs_ && portalDrawGlowPs_;
    }
    ID3D11PixelShader* portalDrawPs_ = nullptr;
    ID3D11PixelShader* portalDrawGlowPs_ = nullptr;
    std::string warpsToldMap_;  // the map they were last told for
    void notePortal(const FrameRecord& rec, const DrawCmd& d);
    using PortalTrack11 = portal::Track;  // 2.7.50: followed by core/portal.hpp
    std::vector<PortalTrack11> portalTracks_;
    float portalTime_ = 0.0f;
    // 2.5.3: the forest's beams of light (ray_ps, draw.cpp 0.30) - their dust and light where they fall
    bool raysWanted() const { return effects_.rays && rayPs_ && rayGlowPs_; }
    struct RayPart11 {
        float middle[3], foot[3];
        float gameX, gameY;
    };
    std::vector<RayPart11> rayParts_;
    void noteRay(const FrameRecord& rec, const DrawCmd& d);
    // 2.5.3: the skills' sparks about the places the torches' pass gathered the skills' fire at (torches.cpp
    // applyEmbers), added; the floors' reflections indoors and in the rain (haze.cpp applyFloorReflections: at half
    // the size, then laid over)
    struct Ember11 {
        float x, y, size, strength, colour[3];
        bool fire;
    };
    std::vector<Ember11> embers_;
    void applyEmbers();
    void applyFloorReflections();
    float floorReflectAmount() const {
        if (!effects_.floorReflections || !floorReflectPs_ || !halfOverPs_) return 0.0f;
        const float user = float(std::clamp(effects_.floorReflectStrength, 0, 100)) / 100.0f;
        return weather_ == weather::Kind::Rain && effects_.weather ? std::min(1.0f, user * 1.6f)
               : outdoors_                                          ? 0.0f
                                                                    : user * shine_;  // 2.5.17
    }
    // 2.5.4: the living ground (ao.cpp applyGroundLife: sand drifting over the desert, snow glittering, a damp cave's
    // walls glistening, the season's snow and grass, wet in the rain) and the grass
    // (applyGrass: on the map's ground only - its cells from the frame's ground triangles), before the characters
    void applyGroundLife();
    void applyGrass();
    bool uploadTrample();  // 2.6.8: the steps' hold on the blades (core/trample.hpp) into its texture; false: none
    // 2.5.4: the living world's creatures and particles (critters.cpp: core/critters.hpp moved on, turned to the
    // screen, drawn over the world by critters_vs and critters_ps after the torches)
    void applyCritters();
    void noteCrown(const FrameRecord& rec, const DrawCmd& d);
    critters::Switches critterSwitches() const {
        critters::Switches on;
        on.butterflies = effects_.butterflies;
        on.dragonflies = effects_.butterflies && effects_.dragonflies;
        on.leaves = effects_.leafFall;
        on.embers = effects_.embers;
        on.splashes = effects_.splashes;
        on.drips = effects_.caveDrips;
        on.underwater = effects_.underwater;
        on.nightFireflies = effects_.nightFireflies;  // 2.6.11
        return on;
    }
    bool crittersNeedFeet() const { return effects_.splashes; }  // 3.0.25-beta.41: the birds gone
    bool crittersNeedFire() const { return effects_.embers; }  // 2.6.12
    // 2.5.5: the sun (actor_shadows.cpp): the way to it from the map's file, else the day's; on the screen
    bool mapSun(float toSun[3]) const;
    bool skySun(float toSun[3]) const;  // 3.0.22-beta.15 (Direct3D 12's): round the day while the sun moves
    float overcastNow() const;          // 3.0.29-beta.18 (Direct3D 12's): how much of a rain's overcast sky
    float sandStormNow() const;         // 3.0.22-beta.23 (Direct3D 12's): how much of a sandstorm now
    bool stormTold_ = false;
    float sunHeight() const;
    void sunGround(float out[3]) const;
    void sunOnScreen(float out[2]) const;
    // 2.5.5: the light in the air about the lights and from the sky (haze.cpp applyShafts); the characters lit by the
    // sun from their sides (sun_map.cpp spriteConstants); the shared wind (weather.cpp updateWind) the weather, the
    // sky, the grass and the sand go with
    void applyShafts();
    void spriteConstants(Constants& c, int gameWidth) const;  // 2.6.3: the game texture's width
    void updateWind();
    bool windShared() const { return effects_.sharedWind && cameraValid_; }
    void noteGround(const FrameRecord& rec, const DrawCmd& d);
    void noteWaterLevel(const FrameRecord& rec, const DrawCmd& d);
    // 2.5.9: the strong set's last four, as Direct3D 12's - the materials' depth along the view (parallax, bit 29)
    // with the remaster; the smooth hills (ground11.cpp: the last frame's ground's corners' normals, t3); the
    // ground's seams (ground11.cpp: strips across the cells' edges drawn as the ground is, from a record and buffers
    // of their own, before the soft shadows); the world's reflections in the water (mirror11.cpp: the last frame's
    // opaque world turned over the water's level at half the size, water_ps's t5)
    bool remaster() const { return effects_.tier == 2; }
    void sunInWorld(float out[3]) const;  // the way to the sun in the world, up along -y (materials11.cpp)
    float waterLife() const;              // water_ps's bits of the water's life and parts (draw.cpp waterLife)
    hills::Grid hillsGrid_;
    ID3D11Texture2D* hillsData_ = nullptr;  // R32_FLOAT, hills::kMostSide a side
    ID3D11ShaderResourceView* hillsSrv_ = nullptr;
    bool hillsUp_ = false, hillsTried_ = false, hillsLogged_ = false, hillsFailed_ = false;
    bool hillsWanted() const { return effects_.smoothHills && effects_.smoothHillsStrength > 0 && cameraValid_; }
    bool ensureHills();  // the texture holds this frame's grid; false: none this frame
    void hillsConstants(Constants& c) const;
    struct GroundGroup11 {  // a draw of the ground's state and textures: the seams' strips are drawn by them
        DrawSetup state;
        uint32_t texture[2] = {0, 0};
        bool keyed[2] = {false, false};
    };
    std::vector<GroundGroup11> groundGroups_;
    std::vector<uint32_t> groundTextures_;  // each group's texture (stage 0)
    FrameRecord seamRec_;
    seams::Cache seamsCache_;  // 2.5.11
    ID3D11Buffer* seamVertices_ = nullptr;
    ID3D11Buffer* seamIndices_ = nullptr;
    UINT seamVertexBytes_ = 0, seamIndexBytes_ = 0;
    bool seamPass_ = false;  // draw() draws a strip: no notes, no passes
    // 2.6.18 (Direct3D 12's darknessRec): blindness's darkness kept from its place among the world's draws and laid
    // over the world once its effects are drawn (applyDarkness, in seamVertices_ and seamIndices_ - the strips are
    // drawn by then); darknessLaid_: this frame's is down - one after it is drawn in its place
    FrameRecord darknessRec_;
    bool darknessPass_ = false, darknessLaid_ = false;
    // 3.0.20-beta.82 (R-9VCE45, core/texel_check.hpp): Assumptio's glow drawn from the game's own picture - its
    // texels on the card against the game's memory (Renderer::setGameTexels), the first kTexelChecks times a game
    static constexpr int kTexelChecks = 3;
    static constexpr size_t kMostCheckedTexels = 34000;  // a picture under the report's 140 000 bytes an image
    Renderer::GameTexels gameTexels_ = nullptr;
    void* gameTexelsContext_ = nullptr;
    int texelChecks_ = 0;
    void checkAddedTexels(const FrameRecord& rec, const DrawCmd& d, size_t stride);
    bool readTexels(const Texture& t, const Rect& r, std::vector<uint32_t>& out);
    // 3.0.22-beta.10 (R-3SA4RB: the laptop's ground one flat white, the third time - its own textures there,
    // core/ground_light.hpp): the ground's light map (stage 1) checked once a map, 3 s after its start, and at a
    // report - the map's ground draws by their stages' textures, the light map on the card against the game's memory,
    // at a report both as pictures (half their side)
    static constexpr int kGroundChecks = 24;                 // a game's, the reports' apart
    static constexpr size_t kMostLightTexels = 512 * 512;   // a light map read whole up to this
    groundlight::Tally groundMap_;
    uint64_t groundMapFrames_ = 0;
    ULONGLONG groundMapAt_ = 0;
    bool groundMapChecked_ = false, groundAsked_ = false;
    int groundChecks_ = 0;
    void checkGroundLight(const DrawCmd& d, const Texture* light, groundlight::Source source, bool pictures);
    // 3.0.13-beta.30: [effects] silhouette - the character's sprites drawn again where something hides them
    FrameRecord silhouetteRec_;
    FrameRecord silhouetteRaw_;  // 3.0.17-beta.24: the character's sprites as the game drew them, this picture
    bool silhouettePass_ = false, silhouetteLaid_ = false;
    void noteSilhouette(const FrameRecord& rec, const DrawCmd& d, const DrawSetup& s);
    void applySilhouette();
    void noteDarkness(const FrameRecord& rec, const DrawCmd& d, const DrawSetup& s);
    void applyDarkness();
    bool seamsDone_ = false, seamsLogged_ = false;
    bool seamsWanted() const { return effects_.groundSeams && cameraValid_ && outdoors_; }
    void applySeams();
    // 3.0.5-beta.13 (the user: «Швы на видеокарте»): the strips' pieces kept on the card (core/seams.hpp Store) -
    // each size's slots in a buffer of vertices (seam_vs's t6) and one of indices (t7), the pieces in view the
    // instances of a draw a batch and size (seamInstances_); the processor's strips (seamsCache_) when the card's way
    // is missing or failed
    seams::Store seamStore_;
    ID3D11VertexShader* seamVs_ = nullptr;
    ID3D11InputLayout* seamLayout_ = nullptr;
    struct SeamSlots11 {
        ID3D11Buffer* vertices = nullptr;
        ID3D11ShaderResourceView* vertexSrv = nullptr;
        ID3D11Buffer* indices = nullptr;
        ID3D11ShaderResourceView* indexSrv = nullptr;
        uint32_t slots = 0;  // room for so many
    };
    SeamSlots11 seamSlots_[2];
    ID3D11Buffer* seamInstances_ = nullptr;
    UINT seamInstanceBytes_ = 0;
    bool seamCardFailed_ = false;
    std::string seamsMap_;  // the map whose pieces the store holds
    int seamsLogIn_ = 0;    // frames to the map's line in the log
    struct SeamDraw11 {     // a draw of pieces: their size, the first instance and how many, the corners of each
        uint32_t size = 0, first = 0, count = 0, corners = 0;
    };
    SeamDraw11 seamDraw_;   // the one draw() issues now; count 0: the game's vertices
    // 3.0.20-beta.10: the game's still models on the card (game_models11.cpp, model_vs) - each face five uint4 in
    // modelFaces_ (its corners in the world with their colours, the texture coordinates, its flags), a node's faces in
    // runs of one texture; the frame's faces an instance each (modelInstances_), a draw a texture, at the world's first
    // blended draw or the interface (modelPass_: no notes, no passes); the game's model state and the fog learnt from
    // its draws of the picture
    struct ModelDraw11 {  // a draw of faces: the first instance and how many
        uint32_t first = 0, count = 0;
    };
    gamemodels::CardStore modelCards_;  // 3.0.20-beta.11: core/game_models_card - shared with Direct3D 12
    gamemodels::CardFrame modelFrame_;
    uint32_t modelsMap_ = 0;
    uint32_t modelFacesUp_ = 0, modelFacesRoom_ = 0;
    ID3D11Buffer* modelFaces_ = nullptr;
    ID3D11ShaderResourceView* modelFacesSrv_ = nullptr;
    ID3D11Buffer* modelInstances_ = nullptr;
    UINT modelInstanceBytes_ = 0;
    std::vector<uint32_t> modelInstanceData_;
    ID3D11VertexShader* modelVs_ = nullptr;
    ID3D11VertexShader* leafVs_ = nullptr;  // 3.0.20-beta.34: their leaves from the card (leaf_vs)
    ID3D11InputLayout* modelLayout_ = nullptr;
    FrameRecord modelRec_;
    std::vector<ModelDraw11> modelDraws_;
    ModelDraw11 modelDraw_;  // the one draw() issues now; count 0: the game's vertices
    bool modelPass_ = false, modelsDone_ = false, modelLikeTaken_ = false, modelLikeKnown_ = false;
    DrawSetup modelLike_;
    own_ground::Shading modelFog_;
    uint32_t modelFogVertices_ = 0;
    gamemodels::FrameState modelsNow_;
    uint64_t modelsDrawnFrames_ = 0, modelsDrawnFaces_ = 0, modelsDrawnNodes_ = 0, modelsUnknown_ = 0;
    // 3.0.20-beta.20 (the owner's «делай 1 и 2», 1): a whole texture of the game's goes to the card at once, its looks
    // and the AI pack's work on it after, a picture's budget at a time (core/upload_later); the counts for the log
    uploadlater::Queue laterLooks_;
    LooksWorker looksWorker_;  // 3.0.20-beta.36: their work on a thread of its own
    uint32_t looksSerialNext_ = 0;
    uint64_t laterQueued_ = 0, laterAtOnce_ = 0;
    double laterMostMs_ = 0;
    void workLater11(double budgetMs);
    void workLaterTaken11(double budgetMs);  // 3.0.20-beta.36: the looks' thread's
    // 3.0.20-beta.14 (stage 4): the frame's moving nodes' matrices' first uint4 in modelFaces_ (after the faces; holeG
    // of the draws), 0 none; of the nodes drawn, the moving ones
    uint32_t modelMatrices_ = 0;
    uint64_t modelsDrawnMoving_ = 0;
    const gamemodels::Node* modelNodeOf(const gamemodels::Frame& frame, size_t i, const float*& toView) const;
    void drawGameModels11();
    bool ensureModelFaces(uint32_t faces);
    void noteModelFog(const FrameRecord& rec, const DrawCmd& d);
    // 3.0.20-beta.12 (stage 3): the game's still models we drew this picture into the casters (casterVerts_, casters_)
    void noteModelCasters();
    std::vector<gamemodels::CardRun> modelRuns_;
    // 3.0.20-beta.13 (the owner: «не качаются деревья»): the game's still models' leaves drawn as the game's own trees
    // while any look of the leaves is on - a draw a node's leafy texture, placed by the processor, the world's path
    bool leavesOwnWay() const {
        return effects_.foliage || effects_.treeVolume || effects_.leafLight || effects_.treeTints ||
               (effects_.anime && effects_.animeLeaves);
    }
    bool leavesOf(const Texture& t) const { return effects_.anime && effects_.animeLeaves ? t.crown : t.leafy; }
    bool leafyTexture(uint32_t id) const {
        const auto it = textures_.find(id);
        return it != textures_.end() && leavesOf(it->second);
    }
    void drawGameLeaves11();
    // 3.0.20-beta.34 (the owner's «6,7,8,9», 8 - as Direct3D 12's 3.0.20-beta.33): the leaves from the card while
    // their look is on - leaf_vs, a tree's leafy run a draw, its sway and crown's look from its box (cardTreeLook);
    // the camera in modelFaces_ after the moving nodes' matrices, the frame's matrices kept for them
    bool leafPass_ = false;
    Constants leafLook_{};  // the draw's own
    uint32_t modelCameraAt_ = 0, modelMatricesKept_ = 0;  // uint4 in modelFaces_; 0 none
    FrameRecord leafCardRec_;
    std::vector<gamemodels::FramePart> modelParts_;  // 3.0.20-beta.37: the frame's faces gathered in parts
    std::vector<ModelDraw11> leafCardDraws_;
    std::vector<uint32_t> leafCardData_;
    std::vector<Constants> leafCardLooks_;
    bool leavesFromCard11() const {
        return effects_.leavesCard && modelVs_ && leafVs_ && modelLayout_ && leavesOwnWay() &&
               modelCards_.faces() < gamemodels::kCardMostFaces;
    }
    // 3.0.20-beta.40: this picture's leaves are the card's - its camera up (drawGameModels11)
    bool leavesOnCardNow11() const { return leavesFromCard11() && modelCameraAt_ != 0; }
    LeafLook leafLookNow() const;  // the trees' look now (draw's leafShading, the card's leaves)
    void drawGameLeavesCard11();
    FrameRecord leafRec_;
    gamemodels::Leaves leaves11_;  // 3.0.20-beta.16: placed a node each on the own ground's threads
    ID3D11Buffer* leafVertices_ = nullptr;
    UINT leafVertexBytes_ = 0;
    // 3.0.29-beta.27 (own_world11.cpp; the owner: «переноси»): what lies past the map's edges in the 3D view, as
    // Direct3D 12 draws it, «Своя земля» off - the neighbours' ground, models, the land and the sea past them, our own
    // ground past the game's sight; 3.0.29-beta.63: under a roof the walls and the ceilings of the map's rooms (the
    // owner: «стены комнат на Direct3D 11»). Read in the game's own process where it has the room
    // (own_ground::ringRoom); its pictures and its two meshes kept on the card (own_ground_card), a picture sends its
    // chunks' vertices' numbers
    struct GroundDraw11 {  // a draw of the ground's or the models' buffer: its indices, ground_vs's bits
        uint32_t first = 0, count = 0, bits = 0;
        bool models = false;
    };
    struct CardMesh11 {  // a mesh's buffer on the card and how much of it is up
        ID3D11Buffer* buffer = nullptr;
        ID3D11ShaderResourceView* srv = nullptr;
        own_ground::card::Layout layout;
        uint32_t up = 0;
    };
    struct OwnWorld11 {
        uint32_t serial = 0;
        bool groundUp = false, up = false, modelsReady = false;
        std::vector<uint32_t> ids, modelIds, waterIds;
        uint32_t atlas = 0;
        int part = 0, atlasRow = 0;  // what goes up now: its pictures, lightmaps, vertices, the models'...
        size_t picture = 0, level = 0;
        uint64_t bytes = 0, from = 0;
        int pictures = 0;
        double ms = 0.0, most = 0.0;
        own_ground::Shading shading;
        std::vector<uint32_t> colours[3];
        std::vector<uint8_t> fresh[3];
        float factors[3] = {-1.0f, -1.0f, -1.0f};
        ownsea::Light light;
        std::vector<float> cornerLight;
        CardMesh11 ground, models;
        own_ground::card::Lists groundLists, modelLists;
        own_models::Learning learning;
        uint32_t modelColours = 0;  // so many of the models' vertices have their colours up
        size_t modelChanges = 0;    // 3.0.29-beta.68: the learning's (its factors moved) they were made at
        uint64_t modelTints = ~0ull;
        // this picture's
        own_ground::Bend bend;
        bool drawn = false, ringDrawn = false, waterDrawn = false, oneSea = false, seaPast = false;
        bool roofed = false;  // 3.0.29-beta.63: nothing open overhead in it (shells::Parts) - no ceiling of the sky's
        float morph[2] = {0.0f, 0.0f}, modelsFrom = 0.0f;
        uint32_t modelsOurs = 0;
        FrameRecord rec, waterRec;
        std::vector<GroundDraw11> draws;
        std::vector<uint8_t> layers;  // each draw's (terrain::), 255 the models'
        std::vector<uint32_t> indices;
        ownsea::Making making;
        // the water: the game's of this picture, else the map's own
        uint32_t waterTexture = 0, waterColour = 0;
        bool waterGame = false, waterLikeKnown = false, phaseKnown = false;
        DrawSetup waterLike, like;
        bool likeKnown = false;  // kept over the pictures and the maps: none of the game's ground in sight
        bool likeTaken = false;  // 3.0.29-beta.67: this picture's taken
        int phase = 0;
        uint64_t phaseAt = 0;
        own_ground::SeaRim seaRim;
        uint32_t seaRimOf = 0;
        std::vector<uint32_t> bandFaces;
        uint64_t frames = 0, triangles = 0, sentChunks = 0;
    };
    OwnWorld11 own_;
    std::string ownFailedMap_;  // the card had no memory for this one's
    uint64_t ownWantedAt_ = 0;  // the 3D view last seen: the world past the edges kept a while after it
    uint32_t ownNextId_ = 0xF0000000u;
    ID3D11VertexShader* groundVs_ = nullptr;
    ID3D11Buffer* ownIndices_ = nullptr;
    ID3D11Buffer* ownVertices_ = nullptr;
    ID3D11Buffer* ownWaterIndices_ = nullptr;
    UINT ownIndexBytes_ = 0, ownVertexBytes_ = 0, ownWaterIndexBytes_ = 0;
    GroundDraw11 groundDraw_;                      // the one draw() issues now; count 0: the game's vertices
    bool ownPass_ = false, ownSoft_ = false;       // draw() draws ours: no notes, no passes
    int ownWater_ = 0;                             // 1 our water, 2 our lava
    std::vector<uint8_t> bandVertices_;            // the record's with the faces over the edge band left out
    Renderer::LeftOutSink leftOutSink_ = nullptr;  // the game's models left out (MapWorld's leftOutOwn)
    void* leftOutContext_ = nullptr;
    uint32_t leftOutTold_ = 0;
    bool ownWorldAsked() const;                    // by the settings and the view
    void ownWorldFrame();                          // present(): the settings told, the read one taken, put up
    void dropOwnWorld();
    void putUpOwnWorld(const OwnGround& g);
    bool putOwnLevel(const OwnGround::Picture& p, uint32_t& id, size_t level, bool looks);
    bool makeCardMesh(CardMesh11& m, const own_ground::card::Meshes& meshes, const char* what);
    bool putCardMesh(CardMesh11& m, const own_ground::card::Meshes& meshes, uint32_t most);
    void sendColours(CardMesh11& m, uint32_t first, uint32_t count, const uint32_t* colours);
    void putModelColours(const OwnGround& g);
    const OwnGround* ownShown() const;             // up on the card and wanted now; null: none
    float ownMostDepth() const;
    own_ground::Bend farBendNow() const;
    void seaLevelsTo(float out[3]) const;
    void drawOwnWorld11();                         // the ground and the models, with the world's opaque draws
    void drawOwnWater11(const FrameRecord& rec, size_t from);
    bool noteOwnWater11(const OwnGround& g, const FrameRecord& rec, const DrawCmd& d);
    void groundConstants11(Constants& c) const;
    const std::vector<uint8_t>& withoutBand(const FrameRecord& rec);
    void tellLeftOut();
    struct SeamBatch11 {    // applySeams' batch: the groups giving its state and textures, its pieces of each size
        uint32_t in = 0, shows = 0;
        std::vector<uint32_t> pieces[2];  // seamStore_.shown()'s
    };
    std::vector<SeamBatch11> seamBatches_;  // kept from frame to frame: no allocation a frame
    std::vector<uint32_t> seamInClass_, seamShowsClass_, seamInKinds_, seamShowsKinds_, seamInstanceData_;
    std::vector<SeamDraw11> seamDraws_;
    bool seamsOnCard() const { return seamVs_ && seamLayout_ && !seamCardFailed_; }
    bool applySeamsOnCard();  // false: the card's way failed (the processor's from now on)
    bool ensureSeamSlots(uint32_t size, uint32_t slots);
    struct Caster11 {  // an opaque draw of the world: its corners in casterVerts_ (x, y, z, u, v, colour's bits)
        uint32_t first = 0, count = 0;
        uint32_t texture = 0;
        bool alphaTest = false;
        float ref = 0.5f;
        float lo[3] = {0, 0, 0}, hi[3] = {0, 0, 0};  // 3.0.16-beta.35: its box in the world (the torches' shadows)
    };
    std::vector<float> casterVerts_, mirrorVerts_;  // this frame's; the last frame's, drawn into the mirror
    std::vector<Caster11> casters_, mirrorCasters_;
    // 3.0.20-beta.37 (the owner's «6,7,8,9», 9): the game's opaque draws noted for the casters, worked out together
    // on the frame's threads (flushCasters11) - a chunk's own lists, put after each other in the draws' order
    struct CasterPart11 {
        std::vector<float> verts;
        std::vector<Caster11> casters;
    };
    std::vector<const DrawCmd*> casterDraws_;
    const FrameRecord* casterRec_ = nullptr;
    std::vector<CasterPart11> casterParts_;
    void flushCasters11();
    static void casterOf11(const FrameRecord& rec, const DrawCmd& d, const DrawSetup& s, const camera::Projection& p,
                           const float* m, bool bgraVertices, std::vector<float>& casterVerts,
                           std::vector<Caster11>& casters);
    ID3D11VertexShader* mirrorVs_ = nullptr;
    ID3D11PixelShader* mirrorPs_ = nullptr;
    ID3D11InputLayout* mirrorLayout_ = nullptr;
    ID3D11Buffer* mirrorVb_ = nullptr;
    UINT mirrorVbBytes_ = 0;
    Target mirror_;
    ID3D11Texture2D* mirrorDepth_ = nullptr;
    ID3D11DepthStencilView* mirrorDsv_ = nullptr;
    bool mirrorDone_ = false, mirrorMade_ = false, mirrorLogged_ = false, mirrorFailed_ = false;
    bool mirrorCollecting() const {
        return effects_.worldReflections && effects_.water && remaster() && mirrorVs_ && mirrorPs_ && mirrorLayout_ &&
               !mirrorFailed_ && cameraValid_;
    }
    void noteCaster(const FrameRecord& rec, const DrawCmd& d, const DrawSetup& s);
    void applyMirror();  // once a frame, before its first water
    // 3.0.16-beta.35 (the owner: «перенести тени от факелов и отпечаток тел героев на D3D11»): [effects]
    // torch_shadows on Direct3D 11 (torch_shadows11.cpp, as Direct3D 12's torch_shadows.cpp) - this frame's casters
    // from the lights picked into the cube faces' atlas (torch_shadow_vs/ps), read by torch_light_ps (t5); the
    // characters standing, turned to each light
    ID3D11VertexShader* torchShadowVs_ = nullptr;
    ID3D11PixelShader* torchShadowPs_ = nullptr;
    ID3D11InputLayout* torchShadowLayout_ = nullptr;
    ID3D11Texture2D* shadowAtlas_ = nullptr;
    ID3D11DepthStencilView* shadowAtlasDsv_ = nullptr;
    ID3D11ShaderResourceView* shadowAtlasSrv_ = nullptr;
    ID3D11Buffer* torchShadowVb_ = nullptr;
    UINT torchShadowVbBytes_ = 0;
    bool shadowFailed_ = false, shadowLogged_ = false;
    std::vector<point_shadows::Standing> standing_;
    std::vector<std::array<float, 3>> shadowedLights_;  // the last ones with shadows (actor_shadows::without)
    bool shadowCollecting() const {
        return effects_.torchShadows && effects_.torchShadowsStrength > 0 && (effects_.torch || effects_.lamps) &&
               remaster() && torchShadowVs_ && torchShadowPs_ && torchShadowLayout_ && !shadowFailed_ &&
               cameraValid_;
    }
    std::vector<int> drawTorchShadows(const std::vector<point_shadows::Candidate>& lights);
    void noteStanding(const FrameRecord& rec, const DrawCmd& d);
    // a blended quad of the game's sprite cache that is a player's, a monster's or an NPC's: its source, 0 none
    uint8_t characterSource(const FrameRecord& rec, const DrawCmd& d, const DrawSetup& s) const;
    // 3.0.16-beta.35: [effects] body_stamp on Direct3D 11 (body_stamp11.cpp, as body_stamp.cpp)
    FrameRecord stampRec_;
    bool stampPass_ = false, stampLogged_ = false;
    void noteStamp(const FrameRecord& rec, const DrawCmd& d, const DrawSetup& s);
    bool stampable(const FrameRecord& rec, const DrawCmd& d, const DrawSetup& s) const;  // 3.0.20-beta.24: wings too
    void applyStamps();
    bool seasonsShown() const {
        return effects_.seasons && ((effects_.seasonSnow && year_.snow > 0.0f) ||
                                    (effects_.seasonGrass && (year_.dry > 0.0f || year_.lush > 0.0f)) ||
                                    (effects_.seasonDrifts && year_.wet > 0.0f));  // 3.0.25-beta.5: the thaw
    }
    bool rainWetShown() const { return effects_.rainWet && effects_.weather && weather_ == weather::Kind::Rain; }
    bool groundLifeWanted() const {
        return groundLifePs_ && ((effects_.sandDrift && place_.sand) || (effects_.wetWalls && place_.cave) ||
                                 seasonsShown() || rainWetShown() || troddenShown());
    }
    // 3.0.25-beta.3: the trodden paths (as Direct3D 12's, impl.hpp) - their cells on the card as RG32F
    // 3.0.25-beta.4: and the winter's roads and paths under its snow (as Direct3D 12's winterWays, groundWays)
    bool winterWays() const {  // 3.0.25-beta.6: and the roofs' (their height over the ground from the cells)
        return trodden::cellUse(effects_).winter && year_.snow > 0.0f && outdoors_;
    }
    // 3.0.25-beta.35: the drifts' parts that need the map's cells; the posts' feet (as Direct3D 12's)
    bool driftCells() const { return trodden::cellUse(effects_).drifts; }
    bool driftPostsWanted() const {
        return effects_.seasons && effects_.seasonSnow && effects_.seasonDriftPosts && year_.snow > 0.0f && outdoors_;
    }
    // 3.0.25-beta.7: the crowns' season shown (as Direct3D 12's treeSeasonShown), told in the log
    trees::Season crownsShown() const {
        return effects_.treeSeasons ? trees::shown(season_, map_, effects_.seasons, effects_.seasonBlossom,
                                                   effects_.seasonAutumn)
                                    : trees::Season::Green;
    }
    void logCrowns() const;
    float autumnMeadow() const {  // 3.0.25-beta.7: the bright autumn's grass yellowing (as Direct3D 12's)
        return effects_.seasons && effects_.seasonAutumn && outdoors_ && year_.snow <= 0.0f ? year_.dry : 0.0f;
    }
    float winterMeadow() const {  // 3.0.25-beta.4: the 3D grass's winter (as Direct3D 12's)
        return effects_.seasons && effects_.seasonGrass && outdoors_ ? year_.snow : 0.0f;
    }
    bool troddenWanted() const {
        return (trodden::cellUse(effects_).paths && grass_) || winterWays() || winterMeadow() > 0.0f;
    }
    bool troddenMade() const { return trodden_.made() && !trodden_.made()->texels.empty() && !troddenFailed_; }
    bool troddenShown() const { return effects_.troddenPaths && grass_ && troddenMade(); }
    int groundWays() const {
        if (!troddenMade()) return 0;
        const bool winter = winterWays();
        return (troddenShown() ? 1 : 0) + (winter && effects_.seasonRoads ? 2 : 0) +
               (winter && effects_.seasonPaths ? 4 : 0) + (winter && effects_.seasonRoofs ? 8 : 0) +
               (winter && driftCells() ? 16 : 0) +  // 3.0.25-beta.35: 16 the drifts
               (winter && snowToneNow() ? 32 : 0);  // 3.0.29-beta.65: 32 the snow's waves
    }
    bool uploadTrodden();
    // 3.0.27-beta.51 (F87, as Direct3D 12's; core/snow_hold): how much of the snow the ground holds by its own slope
    bool snowHoldWanted() const {
        return outdoors_ && effects_.seasons &&
               ((effects_.seasonSnow && year_.snow > 0.0f) ||
                (effects_.seasonGrass && (year_.dry > 0.0f || year_.lush > 0.0f)));
    }
    bool uploadSnowHold();
    bool uploadCells(ID3D11Texture2D*& data, ID3D11ShaderResourceView*& srv, int& width, int& height,
                     const float* texels, int w, int h, const char* what);
    bool grass3dWanted() const {  // 3.0.19-beta.37
        return effects_.grass && effects_.grassAmount > 0 && effects_.grass3d && grass3dVs_ && grass3dPs_ &&
               grass3dRootsPs_ &&
               grassHere() && cameraValid_ && camera::wideView();
    }
    void applyGrass3d();
    bool grassWanted() const {
        // 3.0.19-beta.10: not in the 3D view (a blade's length is in pixels, for the game's own distance)
        return effects_.grass && effects_.grassAmount > 0 && grassPs_ && grassHere() && cameraValid_ &&
               !camera::wideView();
    }
    bool wetWanted() const {
        return effects_.wetGround && effects_.weather && weather_ == weather::Kind::Rain && floorReflectPs_ &&
               halfOverPs_;
    }
    bool bloomWanted() {
        return (effects_.bloom ||
                mapFadeNow() < 1.0f) &&
               bloomDownPs_ && dofBlurPs_ && bloomApplyPs_;
    }
    bool aoWanted() const {
        return effects_.ao && effects_.aoStrength > 0 && aoPs_ && aoBlurPs_ && aoApplyPs_ && aoDepthPs_;
    }
    // A pass into a small target of its own: t0 and the depth (t3) read, the whole target written
    void maskPass(ID3D11PixelShader* ps, const Target& into, const Constants& c, ID3D11ShaderResourceView* t0,
                  ID3D11ShaderResourceView* depth, ID3D11ShaderResourceView* t2 = nullptr,
                  ID3D11ShaderResourceView* t1 = nullptr, ID3D11ShaderResourceView* t5 = nullptr,
                  const RECT* clip = nullptr);  // 3.0.5-beta.20: only these pixels when given
    void passSamplers();  // linear, clamped, at s0 and s1 - the passes' own
    // A pass over the whole picture: copy - 1 the picture copied now into t2 (sceneColor), 2 its copy as it is, 0
    // none; blend - 0 written whole, 1 blended over by its alpha, 2 multiplied in, 3 added, 4 premultiplied over;
    // depth - bound as t3 (sceneDepth); t0, t1 - bound as the first two textures
    void worldPass(ID3D11PixelShader* ps, const Constants& c, int copy = 1, int blend = 0,
                   ID3D11ShaderResourceView* depth = nullptr, ID3D11ShaderResourceView* t0 = nullptr,
                   ID3D11ShaderResourceView* t1 = nullptr, const RECT* clip = nullptr,  // D3D11_RECT
                   ID3D11ShaderResourceView* t5 = nullptr);  // 2.5.4: the grass's ground cells
    // 0.60.1: the characters' shadows (actor_shadows11.cpp, as Direct3D 12's actor_shadows.cpp - the sun's light
    // alone: no map's lamps without the camera)
    bool shadowsWanted() const {
        return effects_.actorShadows && effects_.actorShadowsStrength > 0 && shadowVs_ && shadowPs_ && shadowBlurPs_ &&
               shadowApplyPs_ && shadowLayout_;
    }
    void applyActorShadows(const FrameRecord& rec, size_t from);
    bool ensureShadowMask(int w, int h);
    // 0.61: the torches' light (torches11.cpp, as Direct3D 12's torch_light_ps): the flames the game draws noted,
    // their light onto the ground before the colours; the flames and their glow stay the game's. 2.6.18: false when
    // there is no room for another torch (a torch's second effect is the same torch: torch::take).
    bool noteTorch(const FrameRecord& rec, const DrawCmd& d);
    void applyTorchLight();
    bool torchesWanted() const { return effects_.torch && effects_.torchLight > 0 && torchLightPs_; }
    // 2.5.2: the new flame and its glow (torch_fire_ps) in place of the game's glow - and of its flame with
    // torch_flame on (torches.cpp takeTorch); true: the game's draw is not made
    bool flamesWanted() const { return effects_.torch && torchFirePs_; }
    bool takeTorch(const FrameRecord& rec, const DrawCmd& d);
    // 2.6.12: the torches off, a flame the game draws noted for the embers alone (critterFlames_)
    void noteCritterFlame(const FrameRecord& rec, const DrawCmd& d);
    ID3D11PixelShader* torchFirePs_ = nullptr;
    ID3D11PixelShader* dustPs_ = nullptr;  // 2.5.2: the maps' clouds of dust (core/map_glows.hpp)
    // 2.5.1: the fire of skills lights around it (torches.cpp noteFire): a draw that adds a fire-coloured picture,
    // or (skill_colours) one that lights in its own colour - its middle, depth, strength and colour, gathered by
    // place in the torches' light pass
    bool fireWanted() const { return effects_.fireLight && effects_.fireLightStrength > 0 && torchLightPs_; }
    struct FireSpark11 {
        float view[3];
        float strength;
        float colour[3];
        float gameX, gameY;
        bool orb = false;  // 2.7.21 (impl.hpp FireSpark)
        float left = 0.0f, right = 0.0f, bottom = 0.0f;  // 2.7.51: a portal's draw - its span on the screen
    };
    // 2.7.18 (torches.cpp): the fireflies in the grass at night (the last creatures' pass), each lighting the ground
    // under it a little
    struct NightGlow11 {
        map::Point at;
        float lit;
    };
    std::vector<NightGlow11> nightGlows_;
    bool nightGlowsWanted() const { return effects_.nightFireflies && effects_.firefliesLight && !nightGlows_.empty(); }
    float skillLightFloor() const {  // 2.7.19 (impl.hpp): at night a small bright ball's light lights around it too
        return 0.2f - 0.14f * float(std::clamp(effects_.nightNow, 0, 100)) / 100.0f;
    }
    std::vector<FireSpark11> fireSparks_;  // this frame's
    void noteFire(const FrameRecord& rec, const DrawCmd& d, float amount, const float colour[3], bool orb = false);
    bool compileShaders(const std::string& cacheFile, const std::string& readyFile, Renderer::StartSink sink,
                        void* sinkContext, std::string& error);
    // 2.5.16: the draw shader made for each state of the game's draws (core/shader_variants.hpp, variants11.cpp) - made
    // on a thread of their own as the states come and kept in the shader cache; the one for every state draws
    // meanwhile, and wherever one cannot be made
    struct VariantDone {
        shader_variants::Key key;
        ID3D11PixelShader* ps = nullptr;
    };
    std::unordered_map<shader_variants::Key, ID3D11PixelShader*, shader_variants::KeyHash> variants_;  // null: asked
    CRITICAL_SECTION variantLock_{};
    bool variantLockMade_ = false;
    std::vector<shader_variants::Key> variantJobs_;  // under the lock
    std::vector<VariantDone> variantDone_;           // under the lock
    std::vector<shader_cache::Shader> cacheShaders_;  // the cache file's, the variants added as they come (the lock)
    bool variantStop_ = false;                        // under the lock
    HANDLE variantThread_ = nullptr, variantWake_ = nullptr;
    bool variantsWanted_ = true, variantsUsable_ = false;
    unsigned variantsMade_ = 0, variantsLogged_ = 0;
    std::string variantCacheFile_;
    shader_variants::BaseKeys variantKeys_;  // 3.0.27-beta.77: what the states' are made from in this start
    size_t variantsKept_ = 0;                // of variants_, from the last start's file
    const char* variantProfile_ = "ps_5_0";
    void startVariants(const std::string& cacheFile, const char* profile, const shader_variants::BaseKeys& keys,
                       std::vector<shader_cache::Shader> shaders, const std::vector<shader_variants::State>& kept);
    ID3D11PixelShader* variantOf(shader_variants::Base base, const Constants& c);
    void collectVariants();  // at a present: the ones made since
    void stopVariants();
    static DWORD WINAPI variantMain(void* self);
    void variantLoop();
    bool makeTarget(Target& t, int width, int height) {
        return makeTarget(t, width, height, DXGI_FORMAT_B8G8R8A8_UNORM);
    }
    void dropTarget(Target& t);
    bool makeDepth(int width, int height, ID3D11Texture2D*& depth, ID3D11DepthStencilView*& dsv) {
        return makeDepth(width, height, depth, dsv, false);
    }
    bool makeStaging(int width, int height);
    bool uploadGeometry(const FrameRecord& rec);
    // A dynamic buffer, grown as needed, written whole: swizzle - the record whose draws' colours go in as R8G8B8A8
    // (no B8G8R8A8 vertices)
    bool fillBuffer(ID3D11Buffer*& buffer, UINT& capacity, UINT bind, const void* data, size_t bytes,
                    const FrameRecord* swizzle);
    void clear(const ClearCmd& c);
    void applyViewport();
    void upload(const FrameRecord& rec, const UploadCmd& u);
    void writeTarget(const FrameRecord& rec, const WriteTargetCmd& w);
    void draw(const FrameRecord& rec, const DrawCmd& d);
    // srcRect of a picture (its pixels) into dstRect of a target: bilinear when enlarged, the footprint's average
    // when shrunk; sharpen 0-1 sharpens (CAS), below 0 does not.
    // 3.0.5-beta.4: `ps` in place of present_ps, `grade` its r0-r6 (world_grade_ps: the colours on the way)
    void blit(ID3D11ShaderResourceView* src, int srcWidth, int srcHeight, const float srcRect[4],
              ID3D11RenderTargetView* dst, const Rect& dstRect, int dstWidth, int dstHeight, float sharpen,
              ID3D11PixelShader* ps = nullptr, const float grade[7] = nullptr);
    void bindTarget();  // the target, its depth, the game's viewport: for the game's draws
    void setConstants(const Constants& c);
    ID3D11BlendState* blendState(bool enable, uint32_t src, uint32_t dst, uint8_t writeMask);
    ID3D11DepthStencilState* depthState(bool enable, bool write, uint32_t func);
    ID3D11RasterizerState* rasterState(uint32_t cull, bool behind = false);
    ID3D11SamplerState* samplerState(const StageSetup& s, int aniso);
    bool ensureSwapChain(HWND window, UINT width, UINT height, bool wantTearing);
    void releaseSwapChain();
    void failed(const char* what, long hr);
    // 0.46.1: the GPU's time a frame, as Direct3D 12 logs it - timestamps around each record's work and the
    // picture's, summed (the GPU waits for the game between them); read 4 frames on, never waited for.
    void timeBegin();
    void timeEnd();
    void timeFrame();
    bool readTimes(UINT slot, bool wait);
    void logGpu(ULONGLONG now);

    HMODULE dll_ = nullptr;
    Ai11* ai_ = nullptr;  // 0.47
    Renderer::IconSink iconSink_ = nullptr;
    void* iconContext_ = nullptr;
    ID3D11Device* device_ = nullptr;
    ID3D11DeviceContext* ctx_ = nullptr;
    unsigned level_ = 0;  // D3D_FEATURE_LEVEL
    IDXGIFactory1* factory_ = nullptr;
    std::string adapter_;
    bool bgraVertices_ = true;  // B8G8R8A8 vertex colours: else they are turned into R8G8B8A8 on the way
    bool lost_ = false;

    ID3D11VertexShader* drawVs_ = nullptr;
    ID3D11PixelShader* drawPs_ = nullptr;
    // 0.99: the modern water (water_vs/water_ps as Direct3D 12's): the picture and the depth as they were before the
    // frame's first water (scene_, depthCopy_), the game's camera backwards
    ID3D11VertexShader* waterVs_ = nullptr;
    ID3D11PixelShader* waterPs_ = nullptr;
    ID3D11Texture2D* depthCopy_ = nullptr;
    ID3D11DepthStencilView* depthCopyDsv_ = nullptr;
    ID3D11ShaderResourceView* depthCopySrv_ = nullptr;
    bool waterCopied_ = false;  // this frame's copies made (or could not be)
    bool waterMore_ = false;    // 3.0.24-beta.53: a later run of the water's timed (kTimeWaterMore11)
    bool waterReady_ = false;   // ... and the water is drawn from them
    // 3.0.24-beta.129 (Direct3D 12's drawWaterSky): the sky the water reflects, once a frame into a small picture
    // after its copies (water_sky_ps) - its draws read it at t1 (stage0.y bit 30)
    ID3D11PixelShader* waterSkyPs_ = nullptr;
    Target waterSky_;
    bool waterSkyFailed_ = false;
    bool waterSkyReady_ = false;
    bool drawWaterSky();
    bool cameraValid_ = false;
    float viewToWorld_[12] = {};
    LARGE_INTEGER waterClock_{};
    unsigned long long waterCells_ = 0;
    float waterTime();
    // 3.0.24-beta.42 (the laptop's effects run: the water's timer said its copies alone - keep_fps took it for cheap):
    // kTimeWater11 open from the copies through the water's own draws, closed at the first draw that is no water
    bool waterTiming_ = false;
    void endWaterTiming();
    bool copyForWater();
    ID3D11VertexShader* presentVs_ = nullptr;
    ID3D11PixelShader* presentPs_ = nullptr;
    ID3D11PixelShader* gradePs_ = nullptr;  // 0.59
    ID3D11VertexShader* shadowVs_ = nullptr;  // 0.60.1
    ID3D11PixelShader* shadowPs_ = nullptr;
    ID3D11PixelShader* shadowBlurPs_ = nullptr;
    ID3D11PixelShader* shadowApplyPs_ = nullptr;
    ID3D11InputLayout* shadowLayout_ = nullptr;
    ID3D11Buffer* shadowVb_ = nullptr;
    size_t shadowVbBytes_ = 0;
    ID3D11ShaderResourceView* depthSrv_ = nullptr;
    ID3D11Texture2D* depthSrvOf_ = nullptr;  // the depth buffer depthSrv_ reads
    // 0.67, soft particles: the depth tested but not written, while the effect reads it (t3)
    ID3D11DepthStencilView* readOnlyDsv_ = nullptr;
    ID3D11Texture2D* readOnlyDsvOf_ = nullptr;
    bool depthViews();  // depthSrv_ and readOnlyDsv_ for depth_; false when they cannot be made
    ID3D11BlendState* maxBlend_ = nullptr;   // the mask: the darkest shadow
    ID3D11BlendState* mulBlend_ = nullptr;   // onto the picture: multiplied
    Target shadowMask_[2];
    bool groundDrawn_ = false, shadowsDone_ = false, shadowsLogged_ = false;
    // 0.61: the torches' light
    ID3D11PixelShader* torchLightPs_ = nullptr;
    ID3D11PixelShader* nightPs_ = nullptr;  // 0.63
    bool nightDone_ = false;
    ID3D11Texture2D* lightData_ = nullptr;  // two texels a light (torch_light_ps's t1)
    ID3D11ShaderResourceView* lightDataSrv_ = nullptr;
    objects::Textures objectTextures_;
    std::vector<torch::Flame> flames_;  // this frame's
    torch::Keeper torchKeeper_;         // 2.6.17: the game's flames kept steady (core/torch.hpp)
    std::string uprightToldMap_;  // 3.0.18-beta.191: the map the flames' true places were told for
    bool lightDone_ = false, lightLogged_ = false;
    // 2.5: the mists and the weather (applyMist, applyWeather)
    ID3D11PixelShader* mistPs_ = nullptr;
    ID3D11PixelShader* sky3dPs_ = nullptr;  // 3.0.19-beta.6
    ID3D11PixelShader* sky3dHazePs_ = nullptr;  // 3.0.20-beta.48: the haze apart (sky3d_haze_ps)
    // 3.0.22-beta.11 (core/horizon; as Direct3D 12's horizon.cpp): the horizon panorama's strip - [0] its land's colour
    // and coverage (the sky passes' t1), [1] the normal, the shadow and the haze (t0); 3.0.24-beta.58: baked on the CPU
    // by the baker's thread (the map's real neighbours), its rows copied in a few a frame (horizonShow_)
    Target horizon_[2];
    HorizonBaker horizonBaker_;
    HorizonBaker::Result horizonPending_;  // taken, its rows going up
    realhz::Show horizonShow_;
    bool horizonShown_ = false, horizonFailed_ = false;
    float horizonFade_ = 0.0f;
    std::string gameDir_;
    void horizonFrame();  // the sky's fill pass, first: the strip asked, taken, its next rows up; whether shown now
    void horizonUploadRows();
    bool skyFillDone_ = false;
    bool frameFogSeen_ = false;  // 3.0.22-beta.19 (R-QB3SBW, as Direct3D 12's): the world's game fog this frame
    float frameFog_[3] = {0.0f, 0.0f, 0.0f};
    ID3D11PixelShader* weatherPs_ = nullptr;
    // 3.0.5-beta.19: the particles as small quads (weather_vs, weather_quad_ps) - not sand's
    ID3D11VertexShader* weatherVs_ = nullptr;
    ID3D11PixelShader* weatherQuadPs_ = nullptr;
    // 3.0.19-beta.40: in the 3D view the particles in the world round the eye (as Direct3D 12's applyWeather3d)
    ID3D11VertexShader* weather3dVs_ = nullptr;
    ID3D11PixelShader* weather3dPs_ = nullptr;
    std::string weather3dLogged_;
    float weather3dDrift_[2] = {0.0f, 0.0f};
    void applyWeather3d(int kind, const weather3d::Field& field);
    bool mistDone_ = false, weatherDone_ = false;
    bool sky3dDone_ = false;  // 3.0.19-beta.6: the 3D view's sky
    std::string sky3dLogged_;
    std::string caveLookLogged_;  // 3.0.24-beta.11
    bool mistLogged_ = false, weatherLogged_ = false;
    bool outdoors_ = false;
    // 3.0.18-beta.252 (R-9UNG8S «в замке трава плоская с отражением»): as Direct3D 12's mapGrass, mapCastle
    bool grass_ = false, castle_ = false, hallsLogged_ = false;
    bool grassHere() const { return grass_ && (!castle_ || mapWorld_.hallsKnown()); }
    void dropHalls();
    void forgetGround() {  // 3.0.27-beta.79 (F188): with the map, as Direct3D 12's
        groundTris_.clear();
        groundGroups_.clear();
        groundTextures_.clear();
        groundCells_ = {};
        groundCellsUp_ = false;
    }
    float shine_ = 0.0f;  // 2.5.17: how much the map's floor reflects under a roof (floorShine)
    weather::Kind weather_ = weather::Kind::None;
    weather::Kind weatherChosen_ = weather::Kind::None;  // 3.0.25-beta.5: as chosen, before the season's change
    float cameraTargetZ_ = 0.0f;  // the view depth of what the camera looks at (setCamera), 0 unknown
    float hole_[8] = {};          // 3.0.13-beta.26: the hole round the character (setSeeThrough)
    uint8_t holeFlags_ = 0;       // .30: 1 fade_models, 2 silhouette
    // 2.5.1: the soft shadows; the map's file (the lamps' lights, torches11.cpp)
    ID3D11PixelShader* aoPs_ = nullptr;
    ID3D11PixelShader* aoBlurPs_ = nullptr;
    ID3D11PixelShader* aoApplyPs_ = nullptr;
    Target aoTarget_[2];
    ID3D11PixelShader* aoDepthPs_ = nullptr;  // 3.0.5-beta.21: their pixels' view depths once (ao_depth_ps)
    Target aoDepth_;
    bool aoDone_ = false, aoLogged_ = false;
    ID3D11PixelShader* animeFlatPs_ = nullptr;  // 3.0.29-beta.4: [effects] anime
    ID3D11PixelShader* animePs_ = nullptr;
    Target anime_[2];
    bool animeDone_ = false, animeLogged_ = false;
    MapWorld mapWorld_;
    // 2.5.2: the bloom's two quarter-size targets and shaders; the new map's fade
    ID3D11PixelShader* bloomDownPs_ = nullptr;
    ID3D11PixelShader* dofBlurPs_ = nullptr;
    ID3D11PixelShader* bloomApplyPs_ = nullptr;
    Target bloom_[2];
    bool bloomDone_ = false, bloomLogged_ = false;
    float fadeStart_ = -1.0f;  // the effects' clock when the map changed; below 0 none
    // 2.5.2: the footprints and the ripples; the chimneys' smoke and the lava
    ID3D11PixelShader* stepsPs_ = nullptr;
    ID3D11Texture2D* stepsData_ = nullptr;  // two texels a step (steps_ps's t1); 3.0.5-beta.9 its tiles' rows under
    std::vector<float> stepsTexels_;        // what goes into it each frame (core/step_tiles.hpp fill)
    ID3D11ShaderResourceView* stepsDataSrv_ = nullptr;
    footsteps::Tracker footTracker_;
    trample::Grid trample_;                     // 2.6.8: the steps' hold on the grass, made once a frame
    // 3.0.19-beta.32: a dungeon's vault for the 3D sky (Direct3D 12's haze.cpp vaultTexture) - sky3d_ps's t1
    ID3D11ShaderResourceView* vaultTexture();
    cave_vault::Vault vaultMap_;
    uint64_t vaultKey_ = 0;
    bool vaultMade_ = false, vaultUploaded_ = false, vaultFailed_ = false;
    ID3D11Texture2D* vaultData_ = nullptr;
    ID3D11ShaderResourceView* vaultSrv_ = nullptr;
    // 3.0.20-beta.54: the map's own rock for its vault (as Direct3D 12's vaultRockTexture) - sky3d_ps's t0
    ID3D11ShaderResourceView* vaultRockTexture();
    ID3D11Texture2D* vaultRock_ = nullptr;
    ID3D11ShaderResourceView* vaultRockSrv_ = nullptr;
    uint64_t vaultRockKey_ = 0;
    int vaultRockLevels_ = 0;
    bool vaultRockFailed_ = false;
    // 3.0.20-beta.57 (R-J3GKD9; as Direct3D 12's roomsTexture, roomNow): a house's rooms a cell, the player's room
    ID3D11ShaderResourceView* roomsTexture(const SeenRoom& room);
    SeenRoom roomNow() const;
    bool inAnotherRoom(const FrameRecord& rec, const DrawCmd& d);  // 3.0.20-beta.59 (as Direct3D 12's)
    SeenRoom frameRoom_{-1, false};
    ID3D11Texture2D* roomsMap_ = nullptr;
    ID3D11ShaderResourceView* roomsSrv_ = nullptr;
    uint64_t roomsKey_ = 0;
    bool roomsFailed_ = false;
    ID3D11Texture2D* trampleData_ = nullptr;    // its texels (grass_ps's t1)
    ID3D11ShaderResourceView* trampleSrv_ = nullptr;
    TroddenWorker trodden_;  // 3.0.25-beta.3
    ID3D11Texture2D* troddenData_ = nullptr;
    ID3D11ShaderResourceView* troddenSrv_ = nullptr;
    int troddenWidth_ = 0, troddenHeight_ = 0;
    bool troddenFailed_ = false;
    ID3D11Texture2D* snowHoldData_ = nullptr;  // 3.0.27-beta.51
    ID3D11ShaderResourceView* snowHoldSrv_ = nullptr;
    int snowHoldWidth_ = 0, snowHoldHeight_ = 0;
    uint32_t snowHoldKey_ = 0;
    bool snowHoldFailed_ = false;
    bool trampleFailed_ = false;
    // the round shadows' middles drawn this frame, in the world; 3.0.25-beta.42: with their gaits
    std::vector<footsteps::Foot> frameFeet_;
    // 3.0.25-beta.42 ([effects] footprints_by_gait; as Direct3D 12's): the frame's round shadows with the gaits of the
    // layers on them, from its record once a frame (noteGaits, holiday11.cpp); noteFoot takes each shadow's
    bool gaitsWanted() const {
        return effects_.footprints && effects_.footprintsByGait &&
               (stepKind() || ripplesWanted() || crittersNeedFeet());
    }
    void noteGaits(const FrameRecord& rec, size_t from);
    std::vector<gait::ShadowGait> frameGaits_;
    bool gaitsNoted_ = false;
    std::string gaitsLoggedMap_;
    bool stepsDone_ = false, stepsLogged_ = false, desert_ = false;
    ID3D11PixelShader* smokePs_ = nullptr;
    ID3D11PixelShader* smokeGlowPs_ = nullptr;
    ID3D11PixelShader* lavaPs_ = nullptr;
    ID3D11PixelShader* lavaGlowPs_ = nullptr;
    std::vector<FireSpark11> lavaCells_;  // this frame's cells of lava: their middles light around them
    std::vector<FireSpark11> portalSparks_;  // 2.5.3: this frame's portal draws (strength: their size, game pixels)
    bool smokeLogged_ = false, lavaLogged_ = false;
    // 2.5.3: the heat haze, the forest's beams
    ID3D11PixelShader* heatPs_ = nullptr;
    ID3D11Texture2D* heatData_ = nullptr;  // a texel a spot (heat_ps's t1)
    ID3D11ShaderResourceView* heatDataSrv_ = nullptr;
    bool heatDone_ = false, heatLogged_ = false, raysLogged_ = false;
    ID3D11PixelShader* rayPs_ = nullptr;
    ID3D11PixelShader* rayGlowPs_ = nullptr;
    // 2.5.3: the skills' sparks, the floors' reflections, the rain's splashes
    ID3D11PixelShader* embersPs_ = nullptr;
    ID3D11Texture2D* embersData_ = nullptr;  // two texels a place (embers_ps's t1)
    ID3D11ShaderResourceView* embersDataSrv_ = nullptr;
    ID3D11PixelShader* floorReflectPs_ = nullptr;
    ID3D11PixelShader* halfOverPs_ = nullptr;
    Target floor_;
    bool floorDone_ = false, floorLogged_ = false;
    ID3D11PixelShader* splashPs_ = nullptr;
    // 2.5.4: the living ground, the grass
    ID3D11PixelShader* groundLifePs_ = nullptr;
    ID3D11PixelShader* snowLightPs_[3] = {};  // 3.0.28-beta.1 (core/snow_light): as Direct3D 12's snowLight
    Target snowLight_[3];
    bool snowLightFailed_ = false;
    bool ensureSnowLight();
    ID3D11PixelShader* grassPs_ = nullptr;
    ID3D11PixelShader* grassMaskPs_ = nullptr;  // 3.0.5-beta.12: where a blade's root can stand (grass_mask_ps)
    Target grassMask_;
    // 3.0.5-beta.20: the picture's 8 x 8 tiles - with a marked root (grass_tiles_ps, grassTiles_), able to reach one
    // (grass_near_ps, under grassMask_'s own rows)
    ID3D11PixelShader* grassTilesPs_ = nullptr;
    ID3D11PixelShader* grassNearPs_ = nullptr;
    Target grassTiles_;
    living::Place place_;
    seasons::Look year_;        // 3.0.22-beta.24: as shown now
    seasons::Look yearTarget_;  // 3.0.22-beta.24: the map's, year_ going there
    double yearAt_ = -1.0;
    float waterLevel_ = 0.0f;  // the last water seen, its height in the world (up is -y)
    std::string planeToldFor_;  // 3.0.24-beta.107: the map the mirror's plane was told for
    // 3.0.25-beta.43 (impl.hpp): the map water draws' far corners, dry steps' splashes left out were told for; times
    std::string farWaterMap_, drySplashMap_;
    int farWaterTold_ = 0, drySplashTold_ = 0;
    void dropStaleWaterNote();  // a level noted before the map's file was read, not its water (draw.cpp's)
    std::string snowLineToldFor_;  // 3.0.25-beta.11: the map the snow's water line was told for
    std::string driftsToldFor_;    // 3.0.25-beta.35: the map the drifts were told for
    int driftsTold_ = 0;           // 3.0.25-beta.36: what was told (snowdrifts::toldOf)
    float waterTop_ = 0.0f;    // 2.7.3: the highest its waves have come on this map (the grass's line)
    bool waterLevelKnown_ = false, waterLevelNoted_ = false;
    // this frame's ground in the world: the next frame's cells (2.5.9: and hills), this frame's seams (ground11.cpp)
    std::vector<seams::Triangle> groundTris_;
    ground_cells::Grid groundCells_;
    ID3D11Texture2D* groundCellsData_ = nullptr;  // R32G32: each cell's lowest and highest y
    ID3D11ShaderResourceView* groundCellsSrv_ = nullptr;
    bool groundCellsUp_ = false;  // this frame's grid in the texture
    bool groundLifeDone_ = false, grassDone_ = false, groundLifeLogged_ = false, grassLogged_ = false;
    trodden::WaysClock waysClock_;  // 3.0.25-beta.15: as Direct3D 12's
    // 2.5.4: the living world
    ID3D11VertexShader* crittersVs_ = nullptr;
    // 3.0.19-beta.37 (the owner: «сделай» - the 3D view's grass on Direct3D 11 too): as Direct3D 12's (core/grass3d)
    ID3D11VertexShader* grass3dVs_ = nullptr;
    ID3D11PixelShader* grass3dPs_ = nullptr;
    ID3D11PixelShader* grass3dRootsPs_ = nullptr;  // 3.0.20-beta.47: the meadow's roots, each found once a frame
    Target grass3dRoots_;
    // 3.0.24-beta.108 (Direct3D 12's grass3dRootsLast), 3.0.24-beta.110: the roots held from frame to frame - the
    // frame's own (grass3dRootsNow_) and the last frame's held ones (grass3dRootsLast_, swapped with grass3dRoots_)
    // into grass3dRoots_ by meadow_hold_ps; the eye, the map and the grid they were found by
    ID3D11PixelShader* grass3dHoldPs_ = nullptr;
    // 3.0.24-beta.124 (Direct3D 12's grass3dNearest): the nearest blade each pixel shows (meadow_near_ps, blend MIN)
    // before the blades are laid - only it laid there (meadow_ps, t5)
    ID3D11PixelShader* grass3dNearestPs_ = nullptr;
    Target grass3dNearest_;
    ID3D11BlendState* nearestBlend_ = nullptr;
    bool grass3dNearestFailed_ = false;
    // 3.0.24-beta.111 (Direct3D 12's grass3dCard): the cards' picture with its mips, its sampler (s1), made once
    ID3D11Texture2D* grassCard_ = nullptr;
    ID3D11ShaderResourceView* grassCardSrv_ = nullptr;
    ID3D11SamplerState* grassCardSampler_ = nullptr;
    bool grassCardFailed_ = false;
    bool ensureGrassCard();
    Target grass3dRootsNow_;
    Target grass3dRootsLast_;
    float grass3dLastEye_[3] = {0.0f, 0.0f, 0.0f};
    std::string grass3dLastMap_;
    int grass3dLastSide_ = 0, grass3dLastRings_ = 0;
    float grass3dLastStep_ = 0.0f;
    bool grass3dDone_ = false;
    std::string grass3dLogged_;
    ID3D11PixelShader* crittersPs_ = nullptr;
    ID3D11Texture2D* crittersData_ = nullptr;  // four texels a sprite (critters_vs's and critters_ps's t1)
    ID3D11ShaderResourceView* crittersDataSrv_ = nullptr;
    critters::World critterWorld_;
    std::vector<critters::Crown> frameCrowns_;   // this frame's trees in sight (noteCrown)
    std::vector<critters::Point> critterFires_;  // this frame's flames' tips (the torches' pass)
    std::vector<torch::Flame> critterFlames_;    // 2.6.12: this frame's flames with the torches off
    float crittersTime_ = 0.0f, crittersStepsSeen_ = 0.0f;
    bool crittersLogged_ = false;
    // 3.0.25-beta.6: the holiday's lights (holiday11.cpp; as Direct3D 12's holiday.cpp) - the garlands, the fireworks
    ID3D11VertexShader* holidayVs_ = nullptr;
    ID3D11PixelShader* holidayPs_ = nullptr;
    ID3D11Texture2D* holidayData_ = nullptr;  // three texels a light (holiday_vs's and holiday_ps's t1)
    ID3D11ShaderResourceView* holidayDataSrv_ = nullptr;
    bool holidayDone_ = false, holidayFireworksLogged_ = false;
    std::string holidayLoggedMap_;
    bool garlandsWanted() const;  // a town's, the holiday's days ([effects] holiday_garlands)
    float fireworksNow() const;   // the show's strength now (0 none)
    bool holidayTreeShown() const;  // 3.0.25-beta.41: Lutie's tree on Prontera's square ([effects] holiday_tree)
    std::string treeGreenToldFor_;  // 3.0.25-beta.41: the map the snow left Lutie's tree alone on was told for
    int firstStarPartNow() const;   // 3.0.25-beta.46: the first star's sky part (as Direct3D 12's holiday.cpp)
    mutable std::string firstStarToldFor_;
    // 3.0.25-beta.13 ([effects] season_icicles, season_breath; as Direct3D 12's holiday.cpp): a town's icicles while
    // its snow lies; the players' breath where the snow lies outdoors - their mouths noted once a frame from the
    // record (noteBreath), their puffs followed by breathTracker_ (waterTime's clock)
    bool iciclesWanted() const;
    bool breathWanted() const;
    void noteBreath(const FrameRecord& rec, size_t from);
    breath::TextureOf spriteCellsOf();  // 3.0.25-beta.42: the sprite caches' cells as the textures hold them now
    breath::Tracker breathTracker_;
    bool breathNoted_ = false;
    std::string breathLoggedMap_;
    void applyHoliday();
    // 2.5.5: the light in the air, the shared wind
    ID3D11PixelShader* shaftsPs_ = nullptr;
    int shaftLights_ = 0;  // the lights of this frame's torches' pass (lightData_)
    int skillAirFirst_ = 0, skillAirEnd_ = 0;  // 2.7.36 (torches.cpp): the skills' lights in it
    Target shafts_;        // 2.5.7: the light in the air at half the size
    bool shaftsDone_ = false;
    float windClock_ = -1.0f;
    wind::Wind windNow_;
    float windScreenX_ = 0.0f;
    wind::Drift weatherDrift_;
    unsigned long long clockStart_ = 0;
    ID3D11VertexShader* clearVs_ = nullptr;
    ID3D11PixelShader* clearPs_ = nullptr;
    ID3D11InputLayout* layout_[2] = {nullptr, nullptr};  // one UV set, two
    ID3D11Buffer* constants_ = nullptr;
    ID3D11Buffer* clearConstants_ = nullptr;
    ID3D11Buffer* vertices_ = nullptr;
    ID3D11Buffer* indices_ = nullptr;
    UINT vertexBytes_ = 0, indexBytes_ = 0;
    bool geometry_ = false;  // this record's vertices are in vertices_
    Texture white_;
    std::unordered_map<uint32_t, Texture> textures_;
    uint32_t nextTexture_ = 1;
    std::unordered_map<uint64_t, ID3D11BlendState*> blends_;
    std::unordered_map<uint64_t, ID3D11DepthStencilState*> depths_;
    std::unordered_map<uint64_t, ID3D11RasterizerState*> rasters_;
    std::unordered_map<uint64_t, ID3D11SamplerState*> samplers_;

    Target target_;  // the game's picture at the window's size (k times the game's)
    // 2.5.16: the world's smaller picture (world_scale) and what goes with it. While the world is drawn it is swapped
    // with the picture's (target_, its depth and their views, scale_): every pass draws on what target_ is - the
    // frame's clear, the game's world draws and their effects - and before the interface's first draw it is made
    // larger into the picture's, which takes the interface.
    struct WorldSet {
        Target target;
        ID3D11Texture2D* depth = nullptr;
        ID3D11DepthStencilView* dsv = nullptr;
        ID3D11ShaderResourceView* depthSrv = nullptr;
        ID3D11Texture2D* depthSrvOf = nullptr;
        ID3D11DepthStencilView* readOnlyDsv = nullptr;
        ID3D11Texture2D* readOnlyDsvOf = nullptr;
        double scale = 1.0;
        bool sixteen = false;  // 2.5.20: B5G6R5 and D16 (super-light)
    };
    WorldSet world_;
    double worldScale_ = 1.0;
    // 2.5.20: the light modes' flags (core/light_mode.hpp light::Flag): wanted, and taken at a frame's start
    uint8_t lightWanted_ = 0, light_ = 0;
    bool world16Ok_ = false;  // B5G6R5 can be drawn into, blended and sampled; D16 depth
    ID3D11ShaderResourceView* flatView(Texture& t);
    bool inWorld_ = false;      // world_ holds the picture's set now
    bool frameOpen_ = false;    // the frame's first execute is behind
    bool scaled_ = false;       // a present was made: the start-up calibration is over
    float worldSharpen_ = 0.3f;  // the world's own sharpening made larger (-1: the present sharpens all of it)
    bool ensureWorld();  // the smaller picture of world_scale's size; false: the world is drawn whole
    void swapWorld();
    void enterWorld();   // at the frame's start
    void exitWorld();    // at the interface's first draw, the present, anything that needs the whole picture
    void dropWorld();
    Target scene_;   // 0.59: its copy the colours are read from
    // 2.5.21: the picture into scene_, made of its size and format first (CopyResource between two formats copies
    // nothing: super-light's 16-bit world gave the passes an old copy); false: no memory for it
    bool copyScene();
    // 2.7.47: the picture before the night (applyNight copies scene_ into it, keepDay) - the light gives a surface its
    // own colours back from it (torch_light_ps, t0); dayKept_ this frame's, with the tint and the saturation
    // night_ps gave it
    Target day_;
    bool dayKept_ = false;
    float dayTint_[3] = {1.0f, 1.0f, 1.0f}, daySaturation_ = 0.0f;
    void keepDay(const Constants& c);
    // 3.0.5-beta.20 (the user: «делай 1 и 2»): applyNight leaves the copy to the light's pass - made there (scene_
    // still the picture before the night) only when it has light to draw; nightLook_: night_ps's look for it
    bool dayWanted_ = false;
    Constants nightLook_{};
    EffectSettings effects_;
    std::string map_;
    trees::Season season_ = trees::Season::Green;
    bool worldDrawn_ = false, gradeDone_ = false;  // this frame
    ID3D11Texture2D* depth_ = nullptr;
    ID3D11DepthStencilView* dsv_ = nullptr;
    Target game_;  // the game's size: its own pixels on the way in, the picture on the way out
    ID3D11Texture2D* staging_ = nullptr;
    int gameWidth_ = 0, gameHeight_ = 0;
    double scale_ = 1.0;
    ViewportCmd gameViewport_;
    bool targetBound_ = false;
    // 0.88: what the game's draws bound last - a draw calls only for what differs (an old graphics driver spends much
    // of the processor on each call, and on Direct3D 11 that is the game's own thread). Forgotten when the target is
    // bound anew: every other pass resets targetBound_ before it binds anything of its own.
    struct Bound {
        bool valid = false;
        ID3D11BlendState* blend = nullptr;
        ID3D11DepthStencilState* depth = nullptr;
        ID3D11RasterizerState* raster = nullptr;
        ID3D11SamplerState* samplers[2] = {nullptr, nullptr};
        ID3D11ShaderResourceView* srvs[2] = {nullptr, nullptr};
        ID3D11InputLayout* layout = nullptr;
        unsigned topology = 0;  // a D3D11_PRIMITIVE_TOPOLOGY (0 none)
        ID3D11Buffer* vertexBuffer = nullptr;  // bound at an offset of `phase` bytes with `stride`
        UINT stride = 0, phase = 0;
        ID3D11Buffer* indexBuffer = nullptr;
        ID3D11VertexShader* vs = nullptr;  // 0.99
        ID3D11PixelShader* ps = nullptr;
    } bound_;
    // 0.90: a draw call's state - the game's draws with the same one and their vertices one after another go to the
    // driver as one draw call (core/draw_batch.hpp); the views it reads are held while it is gathered
    struct Issue {
        Constants c{};
        ID3D11BlendState* blend = nullptr;
        ID3D11DepthStencilState* depth = nullptr;
        ID3D11RasterizerState* raster = nullptr;
        ID3D11SamplerState* samplers[2] = {nullptr, nullptr};
        // 1.14: [2] the material (t2); 2.5.9: [3] the hills' normals (t3); 3.0.29-beta.36: [4] a wall's windows (t5)
        ID3D11ShaderResourceView* srvs[5] = {nullptr, nullptr, nullptr, nullptr, nullptr};
        ID3D11InputLayout* layout = nullptr;
        ID3D11VertexShader* vs = nullptr;  // 0.99: the game's draw's, or the water's
        ID3D11PixelShader* ps = nullptr;
        uint32_t primitive = 0, firstIndex = 0, indexCount = 0;  // a draw by itself: its own
        SeamDraw11 seam;  // 3.0.5-beta.13: the seams' pieces on the card (count 0: none)
        ModelDraw11 model;  // 3.0.20-beta.10: the game's still models' faces on the card (count 0: none)
        GroundDraw11 ground;  // 3.0.29-beta.27: the world past the map's edges (count 0: none)
        bool sameState(const Issue& o) const;
    };
    void flushBatch();     // the gathered draw call to the driver (3.0.5-beta.2: timed under [debug] profile)
    void flushGathered();  // its work
    Issue issue_;
    batch::Batch batch_;
    ID3D11Buffer* quadIndices_ = nullptr;  // batch::quadIndices: the quads as lists of triangles
    bool mergeDraws_ = true;
    // 0.88: what the constant buffer holds - the same constants are not written again
    Constants constantsNow_{};
    bool constantsKnown_ = false;
    bool stateCache_ = true;
    bool uiSharp_ = true;
    int anisotropy_ = 0;

    IDXGISwapChain* swap_ = nullptr;
    ID3D11RenderTargetView* backRtv_ = nullptr;
    HWND swapWindow_ = nullptr;
    UINT swapWidth_ = 0, swapHeight_ = 0, swapFlags_ = 0;
    UINT failedWidth_ = 0, failedHeight_ = 0;
    RetryTimer swapRetry_{2000};
    bool tearing_ = false;
    bool copyShown();
    bool software_ = false;  // 3.0.28-beta.14: Windows' Basic Render Driver, no card
    Rect picture_;
    FramePacer pacer_;  // 0.85: [frames] fps_limit

    static constexpr UINT kTimedFrames = 4;
    static constexpr UINT kStamps = 16;  // 8 spans a frame; more of them stretch the last
    struct FrameTimes {
        ID3D11Query* disjoint = nullptr;
        ID3D11Query* stamps[kStamps] = {};
        ID3D11Query* effect[20][2] = {};  // 0.89: the effects' own spans (EffectTime11; ... 2.7.17: 17; .53: 19)
        unsigned effectBegun = 0, effectEnded = 0;  // bits by EffectTime11
        UINT used = 0;          // stamps ended
        bool open = false;      // its disjoint begun: this frame is timed
        bool inSpan = false;    // a span begun, its end not yet
        bool pending = false;   // ended, its data not read yet
    };
    FrameTimes times_[kTimedFrames];
    // 0.89: the effects timed one by one on the card (the log's "GPU: effects a frame" line)
    enum EffectTime11 {
        kTimeShadows11, kTimeLight11, kTimeNight11, kTimeGrade11, kTimeMist11, kTimeWeather11,
        kTimeAo11, kTimeBloom11, kTimeSteps11, kTimeHeat11, kTimeShafts11,
        kTimeGlow11, kTimeWater11, kTimeFloor11, kTimeGrass11,  // 2.5.9: the last four
        // 2.5.15: the game's world draws (with the effects drawn amid them) and its interface's - apart from the
        // effects' own passes in the log, not in their costs (an HD 6570: 46-57 ms a frame, effects a few of them)
        kTimeWorld11, kTimeUi11,
        // 3.0.24-beta.53 (item 12: the game's water in several runs a frame, the first alone timed): the later runs,
        // from the first's draw, its end written anew at each later run's end - their time the water's
        kTimeWaterMore11,
        kTimeGroundLife11,  // 3.0.24-beta.53 (item 13): the living ground - the sand, the wet walls, the year, the rain
        kTimeAnime11,  // 3.0.29-beta.4
        kEffectTimes11
    };
    static_assert(kEffectTimes11 == 20, "FrameTimes::effect holds 20");
    static bool drawsTimer(int e) { return e == kTimeWorld11 || e == kTimeUi11; }
    void effectBegin(EffectTime11 e);  // once a frame each, in an open frame
    void effectEnd(EffectTime11 e);
    void timeDraws(bool ui, bool before);  // 2.5.15: at each game's draw - the world's and the interface's spans
    struct EffectSpan {  // the scope of an effect's pass
        Renderer11& r;
        EffectTime11 e;
        EffectSpan(Renderer11& renderer, EffectTime11 effect) : r(renderer), e(effect) { r.effectBegin(e); }
        ~EffectSpan() { r.effectEnd(e); }
        EffectSpan(const EffectSpan&) = delete;
        EffectSpan& operator=(const EffectSpan&) = delete;
    };
    double effectMs_[kEffectTimes11] = {};
    double recentMs_ = 0.0, recentEffectMs_[kEffectTimes11] = {};  // 2.2.1: the half second's, for timing()
    uint32_t recentFrames_ = 0;
    double recentPresentMs_ = 0.0;  // 3.0.19-beta.8: the presents' time, the half second (core/present_watch)
    // 3.0.24-beta.36 (the laptop's run: the MCP's perf said cpu 0 on Direct3D 11): the drawing's processor time, the
    // half second - as stats_.ticks (the swap chain's present not in it), for timing()'s cpuMs
    LONGLONG recentCpuTicks_ = 0;
    ULONGLONG recentSince_ = 0;
    GpuTiming recent_;
    // 0.89: what the frames ask of the processor and the driver, the log every half minute - draws, the driver's
    // calls made and spared, the processor's time in drawing; the game's textures made, reused, freed
    struct Stats {
        uint64_t frames = 0, draws = 0, calls = 0, spared = 0, made = 0, reused = 0, freed = 0, uploaded = 0;
        uint64_t batches = 0;  // 0.90: the draw calls the game's draws went in
        LONGLONG ticks = 0;
        // 3.0.19-beta.43 (R-XHRKGN, R-MMMP29: Geffen's and Aldebaran's paving one flat light colour): the ground's
        // draws (two sets of coordinates) by their first texture - the game's, its HD copy, none given, not there;
        // 3.0.22-beta.10 (R-3SA4RB, core/ground_light.hpp): and by their light map (stage 1), its op
        groundlight::Tally ground;
        // 3.0.20-beta.39 (the owner's «6,7,8,9», 9): the game's draws by their kind (as Direct3D 12's) - timed in
        // every kKindEvery-th picture alone (a clock read twice a draw is dear on an old processor)
        uint64_t kindFrames = 0, kindDraws[6] = {};
        LONGLONG kindTicks[6] = {};
    } stats_;
    SharpArtStats sharpArt_;  // 3.0.20-beta.68: the skills' painted pictures (gpu/sharp_art_stats.hpp)
    static constexpr uint64_t kKindEvery = 8;
    // 3.0.19-beta.43: as Direct3D 12's noteDrawnWhite - a draw's texture that is not there drawn white, told once
    // each, 12 at most
    std::vector<uint32_t> whiteTold_;
    void noteDrawnWhite(uint32_t id, int stage);
    // 0.89: textures the game let go, kept for its next one of the same size and levels - it makes and frees small
    // ones again and again, and an old driver takes long to make each
    struct Pooled {
        ID3D11Texture2D* texture = nullptr;
        ID3D11ShaderResourceView* srv = nullptr;
        int width = 0, height = 0, levels = 1;
    };
    std::vector<Pooled> pool_;
    size_t pooledBytes_ = 0;
    UINT timeSlot_ = 0;
    bool timing_ = false;   // the queries were made
    bool untimed_ = false;  // this frame's slot was still busy: the frame is not timed
    double gpuMs_ = 0.0;
    uint32_t gpuFrames_ = 0;
    ULONGLONG gpuSince_ = 0;
    std::map<std::pair<std::string, long>, int> failures_;  // a failure of each place and code logged once
    // 3.0.5-beta.2 (the user: «давай сделаем анализ, где именно идет больше всего расчетов»): [debug] profile - each
    // frame cut into spans by marks (pmark: a time stamp of the card's and the processor's clock), read 4 frames on
    // and never waited for, summed into the log every 10 s (core/frame_profile.hpp); the processor's parts apart
    static constexpr UINT kMarks11 = 192;  // more marks a frame stretch the last span
    struct ProfileFrame {
        ID3D11Query* disjoint = nullptr;
        ID3D11Query* stamps[kMarks11] = {};
        const char* names[kMarks11] = {};
        LONGLONG cpu[kMarks11] = {};
        UINT used = 0;
        bool open = false, pending = false;
        double frameMs = 0.0;  // since the frame before it closed
        // ms: the game's draws' own work and Direct3D 11's calls for them, the geometry's and the textures' uploads,
        // the frame limit's wait and Present's
        double drawsOwn = 0.0, calls = 0.0, geometry = 0.0, textures = 0.0, pacer = 0.0, presented = 0.0;
    };
    static const char* effectName11(int e);  // the log's names of EffectTime11, the world's and the interface's too
    void pmark(const char* name);  // a span begins (the same name as the last: it goes on)
    void profileOpen();            // at a frame's first work: its marks begin, when its slot is free
    ProfileFrame* profileClose();  // after the picture went into the window: the frame closed, else none
    void profileRead(UINT slot);   // a closed frame's spans into the window, once the card has them
    void profileDrop();
    void profiledDraw(const FrameRecord& rec, const DrawCmd& d);
    double profileMs(LONGLONG ticks) const { return double(ticks) / qpcPerMs_; }
    bool profileWanted_ = false, profileOn_ = false;
    bool profileFailed_ = false;  // no time stamps for it: not tried again
    ProfileFrame pframes_[kTimedFrames];
    UINT pslot_ = 0;
    frame_profile::Window pwindow_;
    frame_profile::Flush pflush_;  // 3.0.5-beta.6: every 10 s, or at the graphics test's cuts
    ULONGLONG profileSince_ = 0;
    LONGLONG lastClosed_ = 0;
    double qpcPerMs_ = 1.0;
    bool inDraw_ = false;
    LONGLONG flushInDraw_ = 0;  // Direct3D 11's calls inside the draw being done
};

}  // namespace uagfx::gpu
