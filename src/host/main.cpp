// uaro-render64.exe (part 3): draws for the 32-bit driver in uaRO.exe with Direct3D 12 in a 64-bit process, so that
// what exists only for 64-bit programs - DLSS, frame generation - can come next. The driver starts it with
//   uaro-render64.exe --channel <shared block> --parent <game pid> --dir "<game folder>" --log <level> [--log-slot N]
//                     --present auto|window|composition
// and it ends with the game. 0.43: the settings app starts it to make the texture pack (host/pack_builder.hpp):
//   uaro-render64.exe --pack build|drop --dir "<game folder>" --ai <[ai] settings> --kinds <what>
//                     [--quality 90] [--fresh 1] [--out "<pack>"] [--status "<file>"]
//                     [--map <map> --map-kinds ground,models --remake 1] (2.2.5: one map's textures)
//                     [--colours 8,77] (2.2.5: the most hair and clothes colours made; -1 every one)
// 2.3: uaRO Studio starts a copy of it as its engine (host/studio_engine.hpp):
//   uaro-render64.exe --studio <pipe> --dir "<game folder>"
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "core/game_models.hpp"
#include "core/bridge_protocol.hpp"
#include "core/bridge_wire.hpp"
#include "core/game_windows.hpp"
#include "core/version.hpp"
#include "host/pack_builder.hpp"
#include "host/shader_maker.hpp"
#include "host/studio_engine.hpp"
#include "core/late_start.hpp"
#include "core/load_parts.hpp"
#include "core/render_place.hpp"
#include "host/draw_looks.hpp"
#include "host/frame_threads.hpp"
#include "host/faults.hpp"
#include "host/gpu_priority.hpp"
#include "host/hang_watch.hpp"
#include "host/start_looks.hpp"
#include "host/streamline.hpp"
#include "win/bridge/channel.hpp"
#include "win/bridge/serve.hpp"
#include "win/gpu/adapters.hpp"
#include "win/gpu/renderer.hpp"
#include "win/crash.hpp"
#include "win/log.hpp"
#include "win/paths.hpp"
#include "win/threads.hpp"

using namespace uagfx;
using bridge::Msg;
using bridge::WireReader;
using bridge::WireWriter;

namespace {

// 3.0.20-beta.83 (R-EGT98G, core/render_place.hpp): the renderer's steps into the bridge's block
win::bridge::Channel* g_placeChannel = nullptr;
void placeStep(uint32_t step) {
    if (g_placeChannel) g_placeChannel->placeStep(step);
}

loadparts::Part partOf(Msg type) {  // 3.0.27-beta.72 (F176): of a map's load
    switch (type) {
    case Msg::CreateTexture: return loadparts::Part::Textures;
    case Msg::Execute: return loadparts::Part::Records;
    case Msg::Present: return loadparts::Part::Shown;
    default: return loadparts::Part::Rest;
    }
}

struct Args {
    std::string channel;
    DWORD parent = 0;
    std::string dir = ".";
    int log = 1;
    int logSlot = 1;  // 3.0.3-beta.1: its game's window (that game's log's slot): uaro-render64-<slot>.log
    std::string present = "auto";
    std::string dlss = "off";
    bool dlssWait = false;  // 3.0.27-beta.95: the first map waits for DLSS's start
    int dlssScale = 75;  // 2.4.2: dlss = custom - its share of the screen, or its size (0: by the share)
    int dlssWidth = 0, dlssHeight = 0;
    std::string dlssModel = "auto";
    bool jitterInverted = false;
    bool motionInverted = false;
    int generation = 0;
    bool reflex = true;  // 2.5.26: [frames] reflex
    bool variants = true;  // 3.0.5-beta.3: [debug] shader_variants - the game's states' own draw shaders
    AiSettings ai;  // [ai]
    std::string gpu;  // 0.50.2: [renderer] gpu ("" the fast card)
    host::PackArgs pack;  // 0.43: --pack
    std::string studio;   // 2.3: --studio <pipe>, uaRO Studio's engine
    std::string makeShaders;  // 3.0.27-beta.77: --make-shaders <file>, the ship's (host/shader_maker)
};

// The driver's command line: words, "quoted words".
Args parseArgs() {
    std::vector<std::string> words;
    const char* p = GetCommandLineA();
    while (*p) {
        while (*p == ' ') ++p;
        if (!*p) break;
        std::string w;
        if (*p == '"') {
            for (++p; *p && *p != '"'; ++p) w += *p;
            if (*p) ++p;
        } else {
            for (; *p && *p != ' '; ++p) w += *p;
        }
        words.push_back(w);
    }
    Args a;
    int colours[2] = {-2, -2};  // 2.2.5: none given
    for (size_t i = 1; i + 1 < words.size(); ++i) {
        const std::string& k = words[i];
        const std::string& v = words[i + 1];
        if (k == "--channel") a.channel = v;
        else if (k == "--parent") a.parent = DWORD(std::strtoul(v.c_str(), nullptr, 10));
        else if (k == "--dir") a.dir = v;
        else if (k == "--log") a.log = std::atoi(v.c_str());
        else if (k == "--log-slot") a.logSlot = std::atoi(v.c_str());
        else if (k == "--present") a.present = v;
        else if (k == "--dlss") a.dlss = v;
        else if (k == "--dlss-scale") a.dlssScale = std::clamp(std::atoi(v.c_str()), 33, 100);
        else if (k == "--dlss-size") {
            const size_t x = v.find('x');
            a.dlssWidth = x == std::string::npos ? 0 : std::max(0, std::atoi(v.substr(0, x).c_str()));
            a.dlssHeight = x == std::string::npos ? 0 : std::max(0, std::atoi(v.substr(x + 1).c_str()));
        } else if (k == "--dlss-model") a.dlssModel = v;
        else if (k == "--dlss-wait") a.dlssWait = v == "1";  // 3.0.27-beta.95
        else if (k == "--dlss-jitter") a.jitterInverted = v == "inverted";
        else if (k == "--dlss-motion") a.motionInverted = v == "inverted";
        else if (k == "--fg") a.generation = std::atoi(v.c_str());
        else if (k == "--reflex") a.reflex = v != "0";
        else if (k == "--variants") a.variants = v != "0";  // 3.0.5-beta.3
        else if (k == "--ai") a.ai = parseAiArgument(v);
        else if (k == "--gpu") a.gpu = v == "auto" ? "" : v;
        else if (k == "--pack") a.pack.mode = v;
        else if (k == "--kinds") a.pack.choice = pack::parseChoice(v);
        else if (k == "--quality") a.pack.quality = std::clamp(std::atoi(v.c_str()), 1, 100);
        else if (k == "--fresh") a.pack.fresh = v == "1";
        else if (k == "--redo") {  // 1.6
            for (size_t from = 0; from <= v.size();) {
                size_t comma = v.find(',', from);
                if (comma == std::string::npos) comma = v.size();
                ai::Group g;
                ai::Family f;  // 2.5.28: a family's word (of before) - its groups
                const std::string word = v.substr(from, comma - from);
                if (ai::parseGroup(word, g)) {
                    a.pack.redo[size_t(g)] = true;
                } else if (ai::parseFamily(word, f)) {
                    for (int i = 0; i < ai::kGroups; ++i)
                        if (ai::familyOf(ai::Group(i)) == f) a.pack.redo[size_t(i)] = true;
                }
                from = comma + 1;
            }
        }
        else if (k == "--map") a.pack.map = v;  // 2.2.5: one map's textures
        else if (k == "--map-kinds") {
            a.pack.mapGround = v.find("ground") != std::string::npos;
            a.pack.mapModels = v.find("models") != std::string::npos;
        }
        else if (k == "--remake") a.pack.remake = v == "1";
        else if (k == "--colours") {  // 2.2.5: the most hair and clothes colours, "20,77" (applied after --kinds)
            const size_t comma = v.find(',');
            colours[0] = std::atoi(v.c_str());
            colours[1] = comma == std::string::npos ? colours[0] : std::atoi(v.c_str() + comma + 1);
        }
        else if (k == "--studio") a.studio = v;  // 2.3
        else if (k == "--make-shaders") a.makeShaders = v;  // 3.0.27-beta.77
        else if (k == "--out") a.pack.out = v;
        else if (k == "--status") a.pack.status = v;
        else continue;
        ++i;
    }
    if (colours[0] >= -1) a.pack.choice.maxHairColour = colours[0];
    if (colours[1] >= -1) a.pack.choice.maxClothColour = colours[1];
    return a;
}

std::atomic<win::bridge::Channel*> g_channel{nullptr};

// Every log line also goes to the driver, which writes it into uaro-graphics.log with "render64:" in front - when
// there is room: a line never waits (it may come from Streamline's own thread while the main one waits to send).
void forward(LogLevel level, const char* text) {
    win::bridge::Channel* channel = g_channel.load();  // once: it goes at shutdown (0.10 review 10)
    if (!channel) return;
    std::vector<uint8_t> out;
    WireWriter w(out);
    w.u8(uint8_t(level));
    w.str(text);
    channel->trySend(Msg::Log, out);
}

// Part 3: DLSS without frame generation starts on a thread of its own once the device exists, so that the game
// shows its picture at once: NVIDIA's start takes some five seconds (0.10 logs), and the game's window stayed
// black all that time.
struct LateDlss {
    host::Dlss* dlss = nullptr;
    ID3D12Device* device = nullptr;
    std::string folder, logs, mode, why;
    std::atomic<int> state{0};  // 0 starting, 1 ready, 2 not there
    ULONGLONG started = 0;
    HANDLE thread = nullptr;
    bool done = false;  // the main thread has acted on the state
    // 3.0.20-beta.76 (core/late_start.hpp), the main thread's: the picture's handing over to Streamline keeps out of
    // a map's first seconds - the last map's name's tick (0: none so far), when the handing over first came due
    uint64_t mapAt = 0, switchAsked = 0;
    bool mapHeld = false;  // 3.0.25-beta.20 (core/late_start holdsMap): a map has waited for the start - one at most
};

bool startDlss(LateDlss* late, std::string& why) {
    // 3.0.25-beta.18 (R-5CCAWA: four of the renderer's deaths came while this start ran - the main thread stuck in a
    // texture's creation at a map's start): its steps told in the log, and to the hang watch for its lines
    const ULONGLONG began = GetTickCount64();
    host::hangwatch::sideStep("Streamline's own start (slInit)");
    host::startlooks::begin();  // 3.0.27-beta.71 (F174)
    bool ok = late->dlss->init(late->folder, late->logs, late->mode, 0, true, why);
    const ULONGLONG started = GetTickCount64();
    host::startlooks::told("Streamline's own start");
    if (ok) {
        LOG_INFO("DLSS: Streamline started in the background in %.1f s; the device given to it now",
                 double(started - began) / 1000.0);
        host::hangwatch::sideStep("the device given to Streamline (slSetD3DDevice, the checks)");
        ok = late->dlss->attach(late->device, why);
        LOG_INFO("DLSS: Streamline %s the device in %.1f s", ok ? "took" : "did not take",
                 double(GetTickCount64() - started) / 1000.0);
        host::startlooks::told("the device given to Streamline");
    }
    return ok;
}

DWORD WINAPI startDlssLate(void* context) {
    auto* late = static_cast<LateDlss*>(context);
    std::string why;
    bool ok = false;
    if (!win::attempt("DLSS start", [&] { ok = startDlss(late, why); })) ok = false, why = "an error in its start";
    host::startlooks::end();
    host::hangwatch::sideStep(nullptr);
    late->why = why;
    late->state.store(ok ? 1 : 2, std::memory_order_release);
    return 0;
}

class Host {
public:
    int run(const Args& a);

private:
    void dispatch(Msg type, const uint8_t* data, uint32_t size);
    void present(const uint8_t* data, uint32_t size);
    // AI icons (0.14): one made larger goes back to the driver.
    static void iconDone(void* self, uint64_t key, int width, int height, const uint32_t* argb);
    // 0.40: what the start does, to the driver: it shows it over the game's window until the Hello.
    static void startProgress(void* self, const start::Progress& p);
    // 3.0.24-beta.159: the near ring's left-out models (Renderer::LeftOutSink) to the driver
    static void leftOut(void* self, const std::string& map, const float* places, size_t count);
    // 3.0.25-beta.29 (R-3GTWBA): the frame's nodes the renderer has none of (Renderer::UnknownModelsSink) to the driver
    static void unknownModels(void* self, const uint32_t* ids, size_t count);
    // DLSS started in the background: on, or the reason it is not; `atOnce` (3.0.25-beta.20): not kept out of a map's
    // first seconds - the map waited for it (holdMapForDlss), its pictures not made yet
    void checkLateDlss(bool atOnce = false);
    void holdMapForDlss();  // 3.0.25-beta.20 (core/late_start holdsMap)

    win::bridge::Channel channel_;
    gpu::Renderer renderer_;
    win::bridge::Server server_{renderer_, channel_};  // 2.5.12: the messages shared with Direct3D 11's thread
    host::Dlss dlss_;  // after the renderer: Streamline shuts down before the device goes
    std::string presentMode_;
    bool surface_ = false;      // the driver gave a composition surface
    bool surfaceAsked_ = false;
    std::vector<uint8_t> out_;
    std::vector<uint8_t> iconOut_;  // its own: an icon comes back in the middle of other work
    std::vector<uint8_t> startOut_;  // 0.40
    std::vector<uint8_t> leftOutOut_;  // 3.0.24-beta.159
    std::vector<uint8_t> unknownOut_;  // 3.0.25-beta.29
    LateDlss late_;
    bool lateHeldTold_ = false;  // 3.0.20-beta.76
    bool mapWaits_ = false, mapFreeTold_ = false;  // 3.0.27-beta.95: [quality] dlss_wait
};

void Host::startProgress(void* self, const start::Progress& p) {
    Host& h = *static_cast<Host*>(self);
    h.startOut_.clear();
    WireWriter w(h.startOut_);
    w.u8(uint8_t(p.stage));
    w.i32(p.done);
    w.i32(p.total);
    h.channel_.send(Msg::StartProgress, h.startOut_);
}

void Host::iconDone(void* self, uint64_t key, int width, int height, const uint32_t* argb) {
    Host& h = *static_cast<Host*>(self);
    h.iconOut_.clear();
    WireWriter w(h.iconOut_);
    w.u64(key);
    w.i32(width);
    w.i32(height);
    if (width > 0 && height > 0 && argb) w.bytes(argb, size_t(width) * size_t(height) * 4);  // 0x0: there is none
    h.channel_.send(Msg::IconDone, h.iconOut_);
}

void Host::leftOut(void* self, const std::string& map, const float* places, size_t count) {
    Host& h = *static_cast<Host*>(self);
    h.leftOutOut_.clear();
    WireWriter w(h.leftOutOut_);
    w.str(map);
    w.u32(uint32_t(places ? count : 0));
    if (places && count) w.bytes(places, count * 9 * sizeof(float));
    h.channel_.send(Msg::LeftOutModels, h.leftOutOut_);
}

void Host::unknownModels(void* self, const uint32_t* ids, size_t count) {
    Host& h = *static_cast<Host*>(self);
    h.unknownOut_.clear();
    WireWriter w(h.unknownOut_);
    gamemodels::writeUnknown(w, std::vector<uint32_t>(ids, ids + std::min<size_t>(count, gamemodels::kMostUnknown)));
    h.channel_.send(Msg::GameModelsUnknown, h.unknownOut_);
}

int Host::run(const Args& a) {
    presentMode_ = a.present;
    std::string error;
    if (!channel_.open(a.channel, error)) {
        LOG_ERROR("bridge: %s", error.c_str());
        return 2;
    }
    HANDLE parent = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, a.parent);
    if (!parent) parent = OpenProcess(SYNCHRONIZE, FALSE, a.parent);
    channel_.setPeer(parent);
    g_channel = &channel_;
    wlog::setSink(forward);
    // Part 3: DLSS. Frame generation takes over the swap chain, so with it Streamline starts before the first
    // Direct3D call of the process and Direct3D 12 and DXGI come through its interposer. Without it Streamline starts
    // in the background once the device exists (LateDlss) and takes over only the DXGI factory - still seeing every
    // present (0.10 log: "presentCommon() was not observed": its bookkeeping and clean-up run there).
    const std::string folder = a.dir + "\\uaro-graphics\\dlss";
    const bool wantDlss = a.dlss != "off";
    const bool early = wantDlss && a.generation >= 2;
    bool dlss = false;
    struct Attach {
        host::Dlss* dlss;
        bool ok;
        std::string why;
    } attach{&dlss_, false, "the device was not made"};
    dlss_.setSigns(a.jitterInverted ? -1.0f : 1.0f, a.motionInverted ? -1.0f : 1.0f);
    dlss_.setOwn(a.dlssScale, a.dlssWidth, a.dlssHeight, a.dlssModel);  // 2.4.2
    dlss_.setReflex(a.reflex);                                          // 2.5.26
    if (early) {
        startProgress(this, start::Progress{start::Stage::Dlss, 0, 0});  // 0.40
        std::string why;
        dlss = dlss_.init(folder, a.dir, a.dlss, a.generation, false, why);
        if (dlss) {
            renderer_.setApi(dlss_.module());
            renderer_.setOnDevice(
                [](void* context, ID3D12Device* device) {
                    auto* at = static_cast<Attach*>(context);
                    at->ok = at->dlss->attach(device, at->why);
                },
                &attach);
        }
        if (!dlss) LOG_ERROR("DLSS: %s; drawing without it", why.c_str());
    }
    out_.clear();
    WireWriter hello(out_);
    // 0.39.5; 2.8: uaro-graphics\cache; 3.0.24-beta.36: and the game's process's (the same source); 3.0.27-beta.77:
    // before both the update's own
    renderer_.setShaderCache(win::ourFile(a.dir, layout::File::Shaders64),
                             win::ourFile(a.dir, layout::File::Shaders32), layout::join(a.dir, layout::kReadyShaders));
    renderer_.setShaderVariants(a.variants);  // 3.0.5-beta.3
    if (!a.variants)
        LOG_INFO("Direct3D 12: every draw with the one shader for every state ([debug] shader_variants = 0)");
    renderer_.setStartSink(&Host::startProgress, this);                         // 0.40
    if (!renderer_.create(error)) {
        LOG_ERROR("Direct3D 12: %s", error.c_str());
        hello.u8(0);
        hello.str(error);
        channel_.send(Msg::Hello, out_);
        return 3;
    }
    // 3.0.3-beta.9: the game's wake - the window switched to draws its whole picture at once
    if (HANDLE wake = OpenEventA(SYNCHRONIZE, FALSE, gamewindows::wakeName(a.parent).c_str())) renderer_.setWake(wake);
    LOG_INFO("uaro-render64 %s (64-bit) draws on %s", kVersion, renderer_.adapterName().c_str());
    renderer_.setIconSink(&Host::iconDone, this);
    renderer_.setLeftOutSink(&Host::leftOut, this);  // 3.0.24-beta.159
    renderer_.setUnknownModelsSink(&Host::unknownModels, this);  // 3.0.25-beta.29
    if (a.ai.on()) {
        startProgress(this, start::Progress{start::Stage::AiTextures, 0, 0});  // 0.40
        renderer_.startAiTextures(a.dir, a.ai);  // its own log line, on or why not
    }
    renderer_.setGameDir(a.dir);  // 0.25: the maps' files and the axes file
    bool upscales = false;
    if (dlss) {  // Streamline got the device the moment it was made (setOnDevice)
        if (attach.ok) {
            renderer_.setUpscaler(&dlss_);
            upscales = true;
            LOG_INFO("%s ready (NVIDIA DLSS through Streamline)", dlss_.name());
        } else {
            LOG_ERROR("DLSS: %s; drawing without it", attach.why.c_str());
        }
    }
    hello.u8(1);
    hello.str(renderer_.adapterName());
    hello.u8(upscales ? 1 : 0);  // the driver keeps MSAA and render_scale when DLSS is not there (0.8 review M4)
    channel_.send(Msg::Hello, out_);
    if (wantDlss && !early) {
        late_.dlss = &dlss_;
        late_.device = renderer_.device();
        late_.folder = folder;
        late_.logs = a.dir;
        late_.mode = a.dlss;
        mapWaits_ = a.dlssWait;
        late_.started = GetTickCount64();
        late_.thread = win::startThread("DLSS start", startDlssLate, &late_);
        if (!late_.thread)
            LOG_ERROR("DLSS: its start could not be run (error %lu); drawing without it", GetLastError());
    }
    host::hangwatch::start();  // 3.0.20-beta.76: a message this thread stays in for seconds told with its place
    g_placeChannel = &channel_;  // 3.0.20-beta.83: where this thread stands, for the driver if it dies
    renderplace::setStepSink(&placeStep);
    DWORD pause = 0;
    for (;;) {
        Msg type;
        const uint8_t* data = nullptr;
        uint32_t size = 0;
        // The background start is looked at between frames: after a present, or while nothing comes.
        // 3.0.27-beta.70 (F173): a map loading - the new world goes up onto the card while nothing comes
        const bool more = renderer_.idleWork();
        const DWORD wait = more ? pause : late_.thread && !late_.done ? 100 : INFINITE;
        LARGE_INTEGER asked, told;
        QueryPerformanceCounter(&asked);
        const bool come = channel_.receive(type, data, size, wait);
        QueryPerformanceCounter(&told);
        renderer_.idled(told.QuadPart - asked.QuadPart);  // 3.0.28-beta.47
        renderer_.loadStep(loadparts::Part::Waiting);  // 3.0.27-beta.72 (F176): a map's load by what it went to
        if (!come) {
            if (wait == INFINITE || channel_.peerGone()) break;  // the game has gone
            host::hangwatch::busy(0);
            if (more) {  // (a frame may be half drawn: DLSS not begun in it)
                renderer_.handling();
                pause = DWORD(renderer_.idle());
                renderer_.handled("the new world going up", told.QuadPart);  // 3.0.29-beta.1
            } else
                checkLateDlss();
            renderer_.loadStep(more ? loadparts::Part::World : loadparts::Part::Rest);
            host::hangwatch::idle();
            continue;
        }
        pause = 0;
        if (type == Msg::Quit) break;
        int width = 0, height = 0, levels = 0;
        if (type == Msg::CreateTexture) {  // 3.0.22-beta.8 (R-JW5W4N): its size for the watch's line
            WireReader rd(data, size);
            rd.u32();
            width = rd.i32(), height = rd.i32(), levels = rd.i32();
            if (!rd.ok()) width = height = levels = 0;
        }
        if (type == Msg::SetProfile) {
            host::drawlooks::set(size && data[0]);             // 3.0.27-beta.73 (F179)
            host::framethreads::set(size && data[0], parent);  // 3.0.28-beta.48
        }
        host::hangwatch::busy(uint32_t(type), width, height, levels);
        channel_.placeTaken(uint32_t(type), GetTickCount());
        const bool ofLoad = renderer_.loading();  // 3.0.27-beta.75 (F180): with [debug] profile the longest looked into
        if (ofLoad) host::drawlooks::message(true);
        host::drawlooks::busy(true);
        renderer_.handling();
        dispatch(type, data, size);
        renderer_.handled(renderplace::messageName(uint32_t(type)), told.QuadPart);  // 3.0.29-beta.1
        host::drawlooks::busy(false);
        renderer_.loadStep(partOf(type));
        if (ofLoad) host::drawlooks::message(false);
        if (ofLoad && !renderer_.loading()) host::drawlooks::loaded();
        if (type == Msg::Present) {
            checkLateDlss();
            host::framethreads::frame();
        }
        server_.sendLost();
        channel_.placeDone();
        host::hangwatch::idle();
    }
    host::drawlooks::set(false);
    host::framethreads::set(false, nullptr);
    renderplace::setStepSink(nullptr);
    g_placeChannel = nullptr;
    host::hangwatch::stop();
    if (late_.thread) {  // a start still running when the game closes: nothing is taken down under it
        if (WaitForSingleObject(late_.thread, 10000) != WAIT_OBJECT_0) ExitProcess(0);
        CloseHandle(late_.thread);
    }
    renderer_.finish();  // nothing of DLSS's still on the GPU when Streamline shuts down
    wlog::setSink(nullptr);
    g_channel = nullptr;
    if (parent) CloseHandle(parent);
    return 0;
}

void Host::checkLateDlss(bool atOnce) {
    if (!late_.thread || late_.done) return;
    const int state = late_.state.load(std::memory_order_acquire);
    if (state == 0) return;
    if (state == 2) {
        late_.done = true;
        LOG_ERROR("DLSS: %s; drawing without it", late_.why.c_str());
        return;
    }
    // 3.0.20-beta.76 (core/late_start.hpp): the picture's handing over to Streamline - the card waited for, the swap
    // chain let go - not in a map's first seconds: after them
    const uint64_t now = GetTickCount64();
    if (!late_.switchAsked) late_.switchAsked = now;
    if (!atOnce && !latestart::quiet(now, late_.mapAt, late_.switchAsked)) {
        if (!lateHeldTold_) {
            lateHeldTold_ = true;
            LOG_INFO("DLSS: its start is done, a map has just begun - the picture goes over to Streamline after the "
                     "map's first %u s", unsigned(latestart::kMapQuietMs / 1000));
        }
        return;
    }
    late_.done = true;
    // told before the step: the owner's renderer went silent about here (16.11 22:40:54) and was gone five seconds
    // later - with the hang watch's line the log tells where
    LOG_INFO("DLSS: its start in the background is done (%.1f s) - the picture goes over to Streamline%s",
             double(now - late_.started) / 1000.0, atOnce ? " before the map's pictures" : "");
    if (!renderer_.upgradeFactory(&host::Dlss::upgrade)) {
        LOG_ERROR("DLSS: Streamline could not take over the DXGI factory; drawing without it");
        return;
    }
    renderer_.setUpscaler(&dlss_);
    channel_.send(Msg::UpscalerReady);  // the driver turns it on at its next present
    LOG_INFO("%s ready (NVIDIA DLSS through Streamline, started alongside the game in %.1f s; the picture stood %u ms "
             "for it)", dlss_.name(), double(GetTickCount64() - late_.started) / 1000.0,
             unsigned(GetTickCount64() - now));
}

// 3.0.25-beta.20 (option 1 of 10.12, core/late_start holdsMap): a map that begins while DLSS's start runs in the
// background waits for its end - this thread makes none of the map's pictures while Streamline takes the device on
// the other (every renderer death so far came so) - kHoldMostMs at most; then the picture goes over to Streamline at
// once. The game meanwhile fills the bridge's ring and waits on it, as at a long load; the hang watch tells no stand
void Host::holdMapForDlss() {
    const bool starting = late_.thread && !late_.done && late_.state.load(std::memory_order_acquire) == 0;
    if (!latestart::holdsMap(mapWaits_, starting, true, late_.mapHeld)) {
        if (starting && !mapFreeTold_) {  // 3.0.27-beta.95 (F174)
            mapFreeTold_ = true;
            LOG_INFO("DLSS: a map begins while its start runs in the background (%.1f s so far) - the map comes "
                     "without it, the picture goes over to it later ([quality] dlss_wait = 0)",
                     double(GetTickCount64() - late_.started) / 1000.0);
        }
        return;
    }
    late_.mapHeld = true;
    const uint64_t from = GetTickCount64();
    LOG_INFO("DLSS: a map begins while its start runs in the background (%.1f s so far) - the map waits for it, "
             "%u s at most", double(from - late_.started) / 1000.0, unsigned(latestart::kHoldMostMs / 1000));
    host::hangwatch::idle();  // a known wait: no stand told
    renderplace::step(renderplace::kDlssStart);  // the driver's words if the renderer dies meanwhile
    WaitForSingleObject(late_.thread, DWORD(latestart::holdLeft(GetTickCount64(), from)));
    renderplace::step(renderplace::kNone);
    host::hangwatch::busy(uint32_t(Msg::Map));
    const double waited = double(GetTickCount64() - from) / 1000.0;
    if (late_.state.load(std::memory_order_acquire) == 0) {
        LOG_ERROR("DLSS: its start still runs after the map waited %.1f s - the map goes on", waited);
        return;
    }
    LOG_INFO("DLSS: the map waited %.1f s for its start", waited);
    checkLateDlss(true);
}

void Host::dispatch(Msg type, const uint8_t* data, uint32_t size) {
    if (type == Msg::Present) return present(data, size);
    // 3.0.20-beta.76 (core/late_start.hpp): a map's name (not "": the name's bytes after their count) - the picture's
    // handing over to Streamline keeps out of its first seconds; 3.0.25-beta.20: a map while DLSS's start runs waits
    if (type == Msg::Map && size > 4) {
        holdMapForDlss();
        late_.mapAt = GetTickCount64();  // after a wait: the map's own first seconds begin now
    }
    if (type == Msg::SetSurface) {
        WireReader rd(data, size);
        const uint64_t handle = rd.u64();
        if (!rd.ok()) return;
        renderer_.setPresentSurface(HANDLE(uintptr_t(handle)));
        surface_ = true;
        LOG_INFO("bridge: drawing into the game window's composition surface");
        return;
    }
    server_.dispatch(type, data, size);  // 2.5.12: the rest, as Direct3D 11's own thread has them too
}

void Host::present(const uint8_t* data, uint32_t size) {
    win::bridge::Server::Present p;
    if (win::bridge::Server::readPresent(data, size, p) && (surface_ || presentMode_ != "composition")) {
        host::gpuprio::frame(p.options.gpuPriority, p.options.foreground);  // 3.0.27-beta.9 (#290): this process
        renderer_.present(p.window, p.width, p.height, p.source, p.options);
        server_.sendTiming();
        if (!surface_ && renderer_.presentRefused() && !surfaceAsked_ && presentMode_ != "window") {
            surfaceAsked_ = true;
            LOG_INFO("bridge: the game's window takes no swap chain from this process; "
                     "asking for a composition surface");
            channel_.send(Msg::NeedSurface);
        }
    } else {
        Sleep(1);  // no way to show it yet: the surface is on its way
    }
    channel_.noteOwnGround(renderer_.ownGroundShown());  // 3.0.19-beta.42: the driver thins the game's far ground
    channel_.noteGameModels(renderer_.gameModelsShown());  // 3.0.20-beta.4: the driver leaves them out of the game's
    channel_.notifyPresented();
}

}  // namespace

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    Args a = parseArgs();
    if (!a.makeShaders.empty()) return host::makeShaders(a.makeShaders);
    gpu::setChosenAdapter(a.gpu);  // 0.50.2: the game's card, and the texture pack's
    const LogLevel level = LogLevel(a.log < 0 ? 0 : a.log > 2 ? 2 : a.log);
    // 2.8: the logs, the shader cache and the texture pack in uaro-graphics\ (core/layout) - the settings app may start
    // the pack's builder before a game of 2.8 made their folders
    for (const char* folder : layout::kMadeAtStart) win::makeFolders(layout::join(a.dir, folder));
    if (!a.pack.mode.empty()) {  // 0.43: the texture pack, with a log of its own
        wlog::open(layout::join(a.dir, layout::now(layout::File::PackLog)), level);
        a.pack.dir = a.dir;
        a.pack.ai = a.ai;
        a.pack.choice.minSide = std::min(a.ai.minSize, a.ai.maxSize);
        a.pack.choice.maxSide = std::max(a.ai.minSize, a.ai.maxSize);
        return host::runPack(a.pack);
    }
    if (!a.studio.empty()) {  // 2.3: uaRO Studio's engine, a log of its own
        wlog::open(layout::join(a.dir, layout::now(layout::File::StudioEngineLog)), level);
        return host::runStudio(a.dir, a.studio);
    }
    wlog::open(layout::join(a.dir, layout::now(layout::File::Render64Log)), level, a.logSlot);
    win::installCrashHandler(a.dir, "crash-render64.dmp");  // 3.0.20-beta.83 (R-EGT98G)
    host::faults::install();
    if (a.channel.empty() || !a.parent) {
        LOG_ERROR("uaro-render64.exe is started by the uaRO Graphics driver in the game, not by hand");
        return 1;
    }
    Host host;
    return host.run(a);
}
