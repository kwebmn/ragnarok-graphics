#pragma once
#include <windows.h>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "core/bridge_outbox.hpp"
#include "core/config.hpp"
#include "core/game_models.hpp"
#include "core/frame.hpp"
#include "core/image.hpp"
#include "core/reflex_pace.hpp"
#include "core/scene_record.hpp"
#include "win/bridge/channel.hpp"
#include "win/bridge/composition.hpp"
#include "win/gpu/bridge_options.hpp"
#include "win/gpu/renderer.hpp"

namespace uagfx::gpu {

// Part 3: the renderer in uaro-render64.exe, driven from the game's process. Every call goes through the shared block;
// only setTarget, setScale and readTarget wait for an answer. Texture ids are given out here. (2.5.12-3.0.21-beta.15:
// or Direct3D 11 on a thread of its own in this process - [renderer] render_thread, removed in 3.0.21-beta.16.)
class Remote {
public:
    Remote() = default;
    ~Remote();  // asks the renderer process to finish, and ends it if it does not
    Remote(const Remote&) = delete;
    Remote& operator=(const Remote&) = delete;

    bool start(const BridgeOptions& o, std::string& error);
    std::string adapterName() const { return adapter_; }
    bool upscales() const { return upscales_; }  // DLSS is ready in the renderer
    BridgeTimes bridgeTimes() const;  // 3.0.2-beta.12: the game's thread here so far
    // 3.0.19-beta.42: the renderer drew its own ground in place of the game's lately (bridge::Channel)
    bool ownGroundLately() const { return channel_.ownGroundLately(); }
    bool gameModelsLately() const { return channel_.gameModelsLately(); }  // 3.0.20-beta.4
    // 2.2.1: the renderer's work a frame, as it last sent it (Msg::Timing, twice a second)
    bool timing(GpuTiming& out) const {
        out = timing_;
        return timing_.gpuMs >= 0.0;
    }
    void setUiSharp(bool sharp);
    void setWorldScale(double share);  // 2.5.16: sent when it changes
    void setFiner(bool on);            // 3.0.28-beta.3: likewise
    void setLight(uint8_t flags);      // 2.5.20: sent when they change
    void setProfile(bool on);          // 3.0.5-beta.2: [debug] profile, sent when it changes
    void profileCut(const std::string& tag, bool byCuts);  // 3.0.5-beta.6: the graphics test's window ends
    void preparePipelines(const std::string& file);
    bool setTarget(int width, int height);
    bool setScale(double k, int width, int height, int samples, bool upscale);
    void setCamera(bool valid, const float view[12], float targetZ = 0);
    void setSeeThrough(const float hole[8], uint8_t flags);  // 3.0.13-beta.26
    void sendGameModel(const gamemodels::Node& n);             // 3.0.20-beta.3
    void sendGameModelsFrame(const gamemodels::Frame& f);      // 3.0.20-beta.4
    void setMap(const std::string& map);
    void expectMap(const std::string& map);  // 3.0.27-beta.69
    void setMapWarps(const std::string& map, const std::vector<std::pair<int, int>>& warps);  // 3.0.25-beta.3
    void sendIcon(uint64_t key, int width, int height, const uint32_t* argb);
    void setIconSink(Renderer::IconSink sink, void* context) {
        iconSink_ = sink;
        iconContext_ = context;
    }
    void setLeftOutSink(Renderer::LeftOutSink sink, void* context) {  // 3.0.24-beta.159
        leftOutSink_ = sink;
        leftOutContext_ = context;
    }
    void setUnknownModelsSink(Renderer::UnknownModelsSink sink, void* context) {  // 3.0.25-beta.29
        unknownSink_ = sink;
        unknownContext_ = context;
    }
    void setStartSink(Renderer::StartSink sink, void* context) {  // 0.40
        startSink_ = sink;
        startContext_ = context;
    }
    int samples() const { return samples_; }
    void setDrawQuality(int anisotropy, bool alphaToCoverage, uint8_t aiKinds, uint8_t aiSprites);
    void setStudio(uint8_t flags, int x, int y);  // 2.3
    void setEffects(const EffectSettings& e);  // sent when they change
    uint32_t createTexture(int width, int height, int levels);
    void releaseTexture(uint32_t id);
    void noteObjectTexture(uint32_t id, uint8_t kind);  // 0.23.1
    void execute(const FrameRecord& record);
    bool readTarget(std::vector<uint32_t>& argb);
    void present(HWND window, int outputWidth, int outputHeight, const Rect& source, const PresentOptions& options);

private:
    bool send(bridge::Msg type, const std::vector<uint8_t>& payload);
    // Waits for the answer `want`, handling what else arrives meanwhile; false when the renderer is gone or slow.
    // 3.0.24-beta.36: `whileHeard` - also over when it is silent for core/start_wait's time (its start)
    bool await(bridge::Msg want, std::vector<uint8_t>& reply, DWORD ms, bool whileHeard = false);
    void handle(bridge::Msg type, const uint8_t* data, uint32_t size);
    void drain();  // what has arrived, without waiting
    void setLost(const std::string& why);
    void showOn(HWND window, int outputWidth);  // the composition surface, when the renderer asked for one

    win::bridge::Channel channel_;
    win::bridge::Composition composition_;
    PROCESS_INFORMATION process_{};
    std::string who_ = "the 64-bit renderer";  // in the log
    BridgeOptions options_;
    std::string adapter_;
    uint32_t nextTexture_ = 0;
    double worldScale_ = 1.0;  // 2.5.16: the last sent
    bool finer_ = false;       // 3.0.28-beta.3: likewise
    uint8_t light_ = 0;        // 2.5.20: the last sent
    bool profile_ = false;     // 3.0.5-beta.2: the last sent
    uint32_t presentsSent_ = 0;
    // 2.1.1: the game's thread's time here - its draws written and sent, its wait for the renderer's presents -
    // logged every 30 s
    LONGLONG sendTicks_ = 0, waitTicks_ = 0, since_ = 0;
    LONGLONG sendTotal_ = 0, waitTotal_ = 0;  // 3.0.2-beta.12: never reset - a map's loading takes their differences
    uint32_t frames_ = 0;
    void timeLog();
    int samples_ = 1;
    bool upscales_ = false;
    GpuTiming timing_;
    // 3.0.28-beta.18: whether the game waits for each frame shown (core/reflex_pace), judged each second
    reflexpace::State pace_;
    LONGLONG paceSince_ = 0, paceWaited_ = 0;
    uint32_t paceFrames_ = 0;
    void judgePace(const PresentOptions& o, bool waits);
    // 3.0.28-beta.47: the game's frame's end here (the wait in it), a frame lately, whether the last one waited or was
    // a loading picture's; coming up to the shown ones (reflexpace::Ease)
    reflexpace::Ease ease_;
    LONGLONG frameEnd_ = 0;
    double usualMs_ = 0.0;
    bool waited_ = false, loaded_ = false;
    void waitShown();
    bool lost_ = false;
    bool directTold_ = false;  // 3.0.19-beta.29: the records written straight into the ring, told once
    bool needSurface_ = false;  // the renderer could not make a swap chain for the game's window
    EffectSettings effects_;  // as last sent
    bool effectsSent_ = false;
    Renderer::IconSink iconSink_ = nullptr;  // AI icons that came back (Msg::IconDone)
    void* iconContext_ = nullptr;
    Renderer::LeftOutSink leftOutSink_ = nullptr;  // 3.0.24-beta.159: the near ring's (Msg::LeftOutModels)
    void* leftOutContext_ = nullptr;
    Renderer::UnknownModelsSink unknownSink_ = nullptr;  // 3.0.25-beta.29 (R-3GTWBA): Msg::GameModelsUnknown
    void* unknownContext_ = nullptr;
    Renderer::StartSink startSink_ = nullptr;  // 0.40: what the renderer's start does (Msg::StartProgress)
    void* startContext_ = nullptr;
    // 3.0.27-beta.50: a message being written and sent (remote.cpp) - a room of its own (core/bridge_outbox.hpp), the
    // other threads' waiting till it is in the ring
    class Message;
    bridge::Outbox outbox_;
    uint32_t heldUpTold_ = 0;
    // 3.0.17-beta.7: [debug] record_scene - what send() sends, into uaro-graphics\scene-record.bin
    scenerecord::Recorder record_;
    HANDLE recordFile_ = INVALID_HANDLE_VALUE;
    void recordMessage(bridge::Msg type, const std::vector<uint8_t>& payload);
};

}  // namespace uagfx::gpu
