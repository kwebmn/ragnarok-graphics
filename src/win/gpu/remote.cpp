#include "win/gpu/remote.hpp"

#include <algorithm>
#include <cstring>

#include "core/bridge_wire.hpp"
#include "core/game_camera.hpp"
#include "core/layout.hpp"
#include "core/render_place.hpp"
#include "core/start_wait.hpp"
#include "win/log.hpp"

namespace uagfx::gpu {

using bridge::Msg;
using bridge::WireReader;
using bridge::WireWriter;

namespace {

// Each ring's header comes off its area, and a ring's room is a power of two (0.8 review M3).
constexpr uint32_t kRingHeader = uint32_t(sizeof(bridge::RingHeader));
constexpr uint32_t kToHostBytes = (32u << 20) + kRingHeader;   // frame records; larger ones go in chunks
constexpr uint32_t kToClientBytes = (8u << 20) + kRingHeader;  // log lines and the frame read back, in chunks
constexpr DWORD kAnswerMs = 10000;            // a renderer that does not answer for this long is taken as hung
// 3.0.29-beta.16: before its first picture - the first start after an update makes every pipeline anew in the card's
// driver, over ten seconds on the owner's PC with 3.0.29-beta.15: the game gave up («the render target could not be
// created»). One that has gone is seen at once all the same
constexpr DWORD kStartAnswerMs = 120000;

}  // namespace

// 3.0.27-beta.50: one message, from its first byte to its last in the ring - the other threads' wait meanwhile, one
// begun in its own wait for room (drain() below) has another room. Before, every message was written into one buffer:
// at a map's first frame a model's node, captured in the game's own code, and a texture, made on the thread the game
// loads the map's models on, wrote into it at once. The renderer then refused the node («a node refused»: the logs of
// five games) or was asked for a texture of a node's numbers - and every renderer gone with 0xC0000409 stood in just
// that, a texture's making in a map's first seconds (R-EGT98G, R-JW5W4N, R-9KGWXS, R-QYF9Z9, R-5CCAWA)
class Remote::Message {
public:
    explicit Message(Remote& r) : hold_(r.channel_), remote_(r), bytes_(r.outbox_.open()) {}
    ~Message() { remote_.outbox_.close(); }
    Message(const Message&) = delete;
    Message& operator=(const Message&) = delete;
    std::vector<uint8_t>& bytes() { return bytes_; }
    bool send(Msg type) { return remote_.send(type, bytes_); }

private:
    struct Hold {
        explicit Hold(win::bridge::Channel& c) : channel(c) { channel.hold(); }
        ~Hold() { channel.release(); }
        Hold(const Hold&) = delete;
        Hold& operator=(const Hold&) = delete;
        win::bridge::Channel& channel;
    };
    Hold hold_;  // first in, last out
    Remote& remote_;
    std::vector<uint8_t>& bytes_;
};

Remote::~Remote() {
    if (process_.hProcess) {
        if (!lost_ && channel_.send(Msg::Quit, nullptr, 0, 2000) &&
            WaitForSingleObject(process_.hProcess, 3000) == WAIT_OBJECT_0) {
            // finished by itself
        } else if (WaitForSingleObject(process_.hProcess, 0) != WAIT_OBJECT_0) {
            TerminateProcess(process_.hProcess, 1);
        }
        CloseHandle(process_.hProcess);
        CloseHandle(process_.hThread);
    }
    composition_.release();
    channel_.close();
    if (recordFile_ != INVALID_HANDLE_VALUE) CloseHandle(recordFile_);  // 3.0.17-beta.7: the game closed first
}

bool Remote::start(const BridgeOptions& o, std::string& error) {
    options_ = o;
    nextTexture_ = bridge::kFirstClientTexture;
    const std::string name =
        "Local\\uaro-render-" + std::to_string(GetCurrentProcessId()) + "-" + std::to_string(GetTickCount64());
    if (!channel_.create(name, kToHostBytes, kToClientBytes, error)) return false;
    channel_.setWhileWaiting([](void* self) { static_cast<Remote*>(self)->drain(); }, this);
    if (!o.recordScene && !o.gameDir.empty()) {  // 3.0.17-beta.9: an old record (over 1 GB) goes when it is off
        const std::string old = o.gameDir + "\\" + layout::kSceneRecord;
        if (GetFileAttributesA(old.c_str()) != INVALID_FILE_ATTRIBUTES && DeleteFileA(old.c_str()))
            LOG_INFO("scene record: off - the old uaro-graphics\\scene-record.bin removed");
    }
    if (o.recordScene) {  // 3.0.17-beta.7: [debug] record_scene
        const std::string path = o.gameDir + "\\" + layout::kSceneRecord;
        recordFile_ = CreateFileA(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS,
                                  FILE_ATTRIBUTE_NORMAL, nullptr);
        DWORD wrote = 0;
        if (recordFile_ != INVALID_HANDLE_VALUE) WriteFile(recordFile_, scenerecord::kMagic, 8, &wrote, nullptr);
        LOG_INFO("scene record: %s", recordFile_ != INVALID_HANDLE_VALUE ? "on, to 15 s after the first map"
                                                                          : "the file could not be made");
    }
    std::string cmd = "\"" + o.hostExe + "\" --channel " + name + " --parent " +
                      std::to_string(GetCurrentProcessId()) + " --dir \"" + o.gameDir + "\" --log " +
                      std::to_string(o.logLevel) + " --log-slot " + std::to_string(o.logSlot) + " --present " +
                      o.present + " --dlss " + o.dlss +
                      " --dlss-scale " + std::to_string(o.dlssScale) + " --dlss-size " + std::to_string(o.dlssWidth) +
                      "x" + std::to_string(o.dlssHeight) + " --dlss-model " + o.dlssModel +  // 2.4.2
                      " --dlss-wait " + (o.dlssWait ? "1" : "0") +  // 3.0.27-beta.95
                      " --dlss-jitter " + (o.dlssJitterInverted ? "inverted" : "normal") + " --dlss-motion " +
                      (o.dlssMotionInverted ? "inverted" : "normal") + " --fg " + std::to_string(o.frameGeneration) +
                      " --reflex " + (o.reflex ? "1" : "0") +  // 2.5.26
                      " --variants " + (o.shaderVariants ? "1" : "0") +  // 3.0.5-beta.3: [debug] shader_variants
                      " --ai " + aiArgument(o.ai) + " --gpu \"" + (o.gpu.empty() ? "auto" : o.gpu) + "\"";
    STARTUPINFOA si{};
    si.cb = sizeof si;
    si.dwFlags = STARTF_FORCEOFFFEEDBACK;  // it never shows a window: no "app starting" cursor over the game
    std::vector<char> line(cmd.begin(), cmd.end());
    line.push_back('\0');
    if (!CreateProcessA(o.hostExe.c_str(), line.data(), nullptr, nullptr, FALSE, 0, nullptr, o.gameDir.c_str(), &si,
                        &process_)) {
        error = "cannot start " + o.hostExe + " (error " + std::to_string(GetLastError()) + ")";
        process_ = PROCESS_INFORMATION{};
        return false;
    }
    channel_.setPeer(process_.hProcess);
    std::vector<uint8_t> hello;
    // 1.8.1: up to 90 s - the first start after an update compiles its shaders, and a big texture pack's index is read
    // before the answer (1.8.0: 7 + 14 s ran past the 20 s it had, and the game drew in its own process).
    // 3.0.24-beta.36 (the laptop's run: its shaders past 90 s, each one told): 90 s of silence, 5 minutes in all
    const ULONGLONG waitFrom = GetTickCount64();
    if (!await(Msg::Hello, hello, startwait::kMostMs, true)) {
        error = lost_ ? "the 64-bit renderer exited at its start" : "the 64-bit renderer did not answer";
        error += " (in " + std::to_string((GetTickCount64() - waitFrom) / 1000) + " s)";
        DWORD code = 0;  // 2.2.2: why, when it says - its own log has the rest (uaro-render64.log)
        if (WaitForSingleObject(process_.hProcess, 0) == WAIT_OBJECT_0 && GetExitCodeProcess(process_.hProcess, &code))
            error += code == 2 ? " (exit code 2: it could not join the game - another version of uaro-render64.exe "
                                 "than this ddraw.dll? Reinstall uaRO Graphics)"
                               : " (exit code " + std::to_string(code) + ")";
        return false;
    }
    WireReader rd(hello.data(), hello.size());
    const bool ok = rd.u8() != 0;
    const std::string text = rd.str();
    if (!ok || !rd.ok()) {
        error = "the 64-bit renderer: " + text;
        return false;
    }
    adapter_ = text;
    upscales_ = rd.u8() != 0 && rd.ok();
    return true;
}

// 3.0.17-beta.7: a message into the scene's record while it lasts; at its end the file closed and its size logged
void Remote::recordMessage(Msg type, const std::vector<uint8_t>& payload) {
    if (recordFile_ == INVALID_HANDLE_VALUE) return;
    const bool map = type == Msg::Map && payload.size() > 4;  // a map's name, not "" (WireWriter::str: u32 + bytes)
    if (!record_.take(uint32_t(type), payload.size(), map, GetTickCount64())) {
        CloseHandle(recordFile_);
        recordFile_ = INVALID_HANDLE_VALUE;
        LOG_INFO("scene record: %.1f MB, %d messages, %d frames - uaro-graphics\\scene-record.bin (%s)",
                 double(record_.bytes()) / (1024.0 * 1024.0), record_.messages(), record_.frames(),
                 record_.mapSeen() ? "15 s after the first map" : "its ceiling reached before a map");
        const auto mb = [](uint64_t b) { return double(b) / (1024.0 * 1024.0); };
        const scenerecord::Recorder::Parts &a = record_.before(), &b = record_.after();
        LOG_INFO("scene record: before the map - textures %.1f MB, pixels written %.1f MB, vertices %.1f MB; after it "
                 "- textures %.1f MB, pixels written %.1f MB, vertices %.1f MB",
                 mb(a.uploads), mb(a.writes), mb(a.vertices), mb(b.uploads), mb(b.writes), mb(b.vertices));
        return;
    }
    uint8_t head[scenerecord::kEntryHead];
    scenerecord::entryHead(uint32_t(type), uint32_t(payload.size()), head);
    DWORD wrote = 0;
    WriteFile(recordFile_, head, sizeof head, &wrote, nullptr);
    if (!payload.empty()) WriteFile(recordFile_, payload.data(), DWORD(payload.size()), &wrote, nullptr);
}

bool Remote::send(Msg type, const std::vector<uint8_t>& payload) {
    if (lost_) return false;
    recordMessage(type, payload);
    if (!channel_.send(type, payload)) {
        setLost(who_ + " is gone");
        return false;
    }
    return true;
}

void Remote::setLost(const std::string& why) {
    if (lost_) return;
    lost_ = true;
    DWORD code = 0;
    if (process_.hProcess && WaitForSingleObject(process_.hProcess, 0) == WAIT_OBJECT_0)
        GetExitCodeProcess(process_.hProcess, &code);
    LOG_ERROR("%s (exit code 0x%08lx); the picture stops here, restart the game", why.c_str(),
              static_cast<unsigned long>(code));
    // 3.0.20-beta.83 (R-EGT98G, core/render_place.hpp): where its thread stood - kept in the bridge's block, which
    // is the driver's and outlives the renderer's process
    LOG_ERROR("the 64-bit renderer's thread stood %s", renderplace::describe(channel_.place(), GetTickCount()).c_str());
}

void Remote::handle(Msg type, const uint8_t* data, uint32_t size) {
    WireReader rd(data, size);
    switch (type) {
        case Msg::Log: {
            const uint8_t level = rd.u8();
            const std::string text = rd.str();
            if (rd.ok()) wlog::line(LogLevel(std::min<uint8_t>(level, 2)), "render64: %s", text.c_str());
            break;
        }
        case Msg::NeedSurface:
            needSurface_ = true;
            break;
        case Msg::UpscalerReady:  // the next present switches to it (Context::present asks every frame)
            upscales_ = true;
            break;
        case Msg::Lost: setLost("render64: " + rd.str()); break;
        case Msg::Timing: readTiming(rd, timing_); break;  // 2.2.1
        case Msg::IconDone: {  // AI icons (0.14): one made larger
            const uint64_t key = rd.u64();
            const int w = rd.i32(), h = rd.i32();
            if (rd.ok() && w == 0 && h == 0 && iconSink_) {  // 0.47.1: there is none - crisp text makes it by xBR
                iconSink_(iconContext_, key, 0, 0, nullptr);
                break;
            }
            if (!rd.ok() || w <= 0 || h <= 0 || w > 1024 || h > 1024 || !iconSink_) break;
            const uint8_t* bytes = rd.take(size_t(w) * size_t(h) * 4);
            if (!bytes) break;
            std::vector<uint32_t> argb(size_t(w) * size_t(h));
            std::memcpy(argb.data(), bytes, argb.size() * 4);
            iconSink_(iconContext_, key, w, h, argb.data());
            break;
        }
        case Msg::LeftOutModels: {  // 3.0.24-beta.159: the map's models a field's painted copy of a town
            const std::string map = rd.str();
            const uint32_t count = rd.u32();
            if (!rd.ok() || count > 65536 || !leftOutSink_) break;
            const uint8_t* bytes = count ? rd.take(size_t(count) * 9 * 4) : nullptr;
            if (count && !bytes) break;
            std::vector<float> places(size_t(count) * 9);
            if (count) std::memcpy(places.data(), bytes, places.size() * 4);
            leftOutSink_(leftOutContext_, map, places.data(), count);
            break;
        }
        case Msg::GameModelsUnknown: {  // 3.0.25-beta.29 (R-3GTWBA): given back to the game (win/model_census)
            std::vector<uint32_t> ids;
            if (gamemodels::readUnknown(rd, ids) && !ids.empty() && unknownSink_)
                unknownSink_(unknownContext_, ids.data(), ids.size());
            break;
        }
        case Msg::StartProgress: {  // 0.40: shown over the game's window while it waits for the Hello
            start::Progress p;
            const uint8_t stage = rd.u8();
            p.done = rd.i32();
            p.total = rd.i32();
            if (!rd.ok() || stage > uint8_t(start::Stage::AiTextures) || !startSink_) break;
            p.stage = start::Stage(stage);
            startSink_(startContext_, p);
            break;
        }
        default: break;  // an answer nobody waits for any more
    }
}

bool Remote::await(Msg want, std::vector<uint8_t>& reply, DWORD ms, bool whileHeard) {
    const ULONGLONG start = GetTickCount64();
    startwait::Wait wait(start);  // 3.0.24-beta.36: `whileHeard` - each word from it gives it core/start_wait's time
    for (;;) {
        Msg type;
        const uint8_t* data = nullptr;
        uint32_t size = 0;
        const ULONGLONG now = GetTickCount64();
        const ULONGLONG spent = now - start;
        const DWORD left = whileHeard ? DWORD(std::min<ULONGLONG>(wait.left(now), ms > spent ? ms - spent : 0))
                                      : spent >= ms ? 0 : DWORD(ms - spent);
        if (left == 0 || !channel_.receive(type, data, size, left)) {
            if (channel_.peerGone()) setLost(who_ + " exited");
            return false;
        }
        if (type == want) {
            reply.assign(data, data + size);
            return true;
        }
        wait.heard(GetTickCount64());
        handle(type, data, size);
    }
}

void Remote::drain() {
    Msg type;
    const uint8_t* data = nullptr;
    uint32_t size = 0;
    while (!lost_ && channel_.receive(type, data, size, 0)) handle(type, data, size);
    if (!lost_ && channel_.peerGone()) setLost(who_ + " exited");
}

void Remote::setUiSharp(bool sharp) { send(Msg::SetUiSharp, {uint8_t(sharp ? 1 : 0)}); }

void Remote::setWorldScale(double share) {
    if (share == worldScale_) return;
    worldScale_ = share;
    Message m(*this);
    WireWriter(m.bytes()).f64(share);
    m.send(Msg::SetWorldScale);
}

void Remote::setFiner(bool on) {
    if (on == finer_) return;
    finer_ = on;
    send(Msg::SetFiner, {uint8_t(on ? 1 : 0)});
}

void Remote::setLight(uint8_t flags) {
    if (flags == light_) return;
    light_ = flags;
    send(Msg::SetLight, {flags});
}

void Remote::setProfile(bool on) {
    if (on == profile_) return;
    profile_ = on;
    send(Msg::SetProfile, {uint8_t(on ? 1 : 0)});
}

void Remote::profileCut(const std::string& tag, bool byCuts) {
    Message m(*this);
    WireWriter w(m.bytes());
    w.str(tag);
    w.u8(byCuts ? 1 : 0);
    m.send(Msg::ProfileCut);
}

void Remote::preparePipelines(const std::string& file) {
    Message m(*this);
    WireWriter(m.bytes()).str(file);
    m.send(Msg::PreparePipelines);
}

bool Remote::setTarget(int width, int height) {
    {
        Message m(*this);
        WireWriter w(m.bytes());
        w.i32(width);
        w.i32(height);
        if (!m.send(Msg::SetTarget)) return false;
    }
    std::vector<uint8_t> reply;
    if (!await(Msg::TargetSet, reply, presentsSent_ ? kAnswerMs : kStartAnswerMs)) return false;
    samples_ = 1;
    return !reply.empty() && reply[0] != 0;
}

bool Remote::setScale(double k, int width, int height, int samples, bool upscale) {
    {
        Message m(*this);
        WireWriter w(m.bytes());
        w.f64(k);
        w.i32(width);
        w.i32(height);
        w.i32(samples);
        w.u8(upscale ? 1 : 0);
        if (!m.send(Msg::SetScale)) return false;
    }
    std::vector<uint8_t> reply;
    if (!await(Msg::ScaleSet, reply, presentsSent_ ? kAnswerMs : kStartAnswerMs)) return false;
    WireReader rd(reply.data(), reply.size());
    const bool ok = rd.u8() != 0;
    const int made = rd.i32();
    if (rd.ok()) samples_ = made;
    return ok && rd.ok();
}

void Remote::setCamera(bool valid, const float view[12], float targetZ) {
    Message m(*this);
    WireWriter w(m.bytes());
    w.u8(valid ? 1 : 0);
    for (int i = 0; i < 12; ++i) w.f32(valid ? view[i] : 0.0f);
    w.f32(valid ? targetZ : 0.0f);  // 1.4.2
    w.f32(camera::fovNow());       // 3.0.19-beta.6: the 3D view's field of view
    w.f32(camera::sightNow());     // 3.0.19-beta.24: its sight
    float factors[3];
    camera::groundFactors(factors);  // 3.0.20-beta.80: the factors the game draws its ground with
    for (float f : factors) w.f32(f);
    float gx = 0.0f, gz = 0.0f;  // 3.0.24-beta.127: where the 3D grass counts its rings from
    const bool grass = camera::grassCentre(gx, gz);
    w.u8(grass ? 1 : 0);
    w.f32(gx);
    w.f32(gz);
    float at[3] = {0.0f, 0.0f, 0.0f};  // 3.0.27-beta.45: where the character stands
    const bool stands = camera::character(at);
    w.u8(stands ? 1 : 0);
    for (float f : at) w.f32(f);
    m.send(Msg::Camera);
}

void Remote::setSeeThrough(const float hole[8], uint8_t flags) {
    Message m(*this);
    WireWriter w(m.bytes());
    for (int i = 0; i < 8; ++i) w.f32(hole[i]);
    w.u8(flags);  // .30
    m.send(Msg::SeeThrough);
}

// 3.0.20-beta.3 (stage 2a of «Модели нашим рендером»): a node the driver captured, whole
void Remote::sendGameModel(const gamemodels::Node& n) {
    Message m(*this);
    WireWriter w(m.bytes());
    gamemodels::write(w, n);
    m.send(Msg::GameModel);
}

// 3.0.20-beta.4 (stage 2b): the frame's nodes drawn by the renderer in place of the game's, its colour factors
void Remote::sendGameModelsFrame(const gamemodels::Frame& f) {
    Message m(*this);
    WireWriter w(m.bytes());
    gamemodels::write(w, f);
    m.send(Msg::GameModelsFrame);
}

void Remote::sendIcon(uint64_t key, int width, int height, const uint32_t* argb) {
    Message m(*this);
    WireWriter w(m.bytes());
    w.u64(key);
    w.i32(width);
    w.i32(height);
    w.bytes(argb, size_t(width) * size_t(height) * 4);
    m.send(Msg::IconWanted);
}

void Remote::setMap(const std::string& map) {
    Message m(*this);
    WireWriter w(m.bytes());
    w.str(map);
    m.send(Msg::Map);
}

void Remote::expectMap(const std::string& map) {  // 3.0.27-beta.69
    Message m(*this);
    WireWriter w(m.bytes());
    w.str(map);
    m.send(Msg::NextMap);
}

void Remote::setMapWarps(const std::string& map, const std::vector<std::pair<int, int>>& warps) {  // 3.0.25-beta.3
    Message m(*this);
    WireWriter w(m.bytes());
    bridge::writeMapWarps(w, map, warps);
    m.send(Msg::MapWarps);
}

void Remote::setDrawQuality(int anisotropy, bool alphaToCoverage, uint8_t aiKinds, uint8_t aiSprites) {
    Message m(*this);
    WireWriter w(m.bytes());
    w.i32(anisotropy);
    w.u8(alphaToCoverage ? 1 : 0);
    w.u8(aiKinds);  // 2.2.1: the kinds shown (was 0 or 1: all or none)
    w.u8(aiSprites);  // 2.2.2: the sprites' kinds shown
    m.send(Msg::SetDrawQuality);
}

void Remote::setStudio(uint8_t flags, int x, int y) {
    Message m(*this);
    WireWriter w(m.bytes());
    bridge::writeStudioKeys(w, bridge::StudioKeys{flags, x, y});
    m.send(Msg::SetStudio);
}

void Remote::setEffects(const EffectSettings& e) {
    if (effectsSent_ && e == effects_) return;
    Message m(*this);
    WireWriter w(m.bytes());
    writeEffects(w, e);  // 3.0.24-beta.96: core/bridge_wire (every schema-bound field too)
    if (m.send(Msg::SetEffects)) {
        effects_ = e;
        effectsSent_ = true;
    }
}

uint32_t Remote::createTexture(int width, int height, int levels) {
    if (lost_) return 0;
    const uint32_t id = nextTexture_++;
    Message m(*this);
    WireWriter w(m.bytes());
    w.u32(id);
    w.i32(width);
    w.i32(height);
    w.i32(levels);
    return m.send(Msg::CreateTexture) ? id : 0;
}

void Remote::releaseTexture(uint32_t id) {
    Message m(*this);
    WireWriter(m.bytes()).u32(id);
    m.send(Msg::ReleaseTexture);
}

void Remote::noteObjectTexture(uint32_t id, uint8_t kind) {
    Message m(*this);
    WireWriter w(m.bytes());
    w.u32(id);
    w.u8(kind);
    m.send(Msg::ObjectTexture);
}

void Remote::execute(const FrameRecord& record) {
    if (lost_ || record.empty()) return;
    LARGE_INTEGER a, b;
    QueryPerformanceCounter(&a);
    // 3.0.19-beta.29 (R-63EH75: in the 3D view the game's thread copied a frame's megabytes into a message, then into
    // the ring - its copies 14 %): written straight into the ring when it fits one chunk (core/bridge_wire putRecord,
    // the same bytes); a larger one, or a scene being recorded, as every message
    const size_t bytes = bridge::recordBytes(record);
    if (recordFile_ == INVALID_HANDLE_VALUE && bytes <= channel_.maxChunk()) {
        struct Fill {
            const FrameRecord* record;
            size_t bytes;
            bool exact;
        } f{&record, bytes, false};
        const auto put = [](uint8_t* room, void* context) {
            auto* f = static_cast<Fill*>(context);
            f->exact = bridge::putRecord(room, *f->record) == room + f->bytes;
        };
        if (!channel_.sendIn(Msg::Execute, uint32_t(bytes), put, &f))
            setLost(who_ + " is gone");
        else if (!f.exact)
            setLost("the bridge: a frame's record not of the size it was measured at");  // never: tests/test_bridge
        if (!directTold_) {
            directTold_ = true;
            LOG_INFO("bridge: the frames' records written straight into the shared memory (%.2f MB the first)",
                     double(bytes) / (1024.0 * 1024.0));
        }
    } else {
        Message m(*this);
        WireWriter w(m.bytes());
        bridge::writeRecord(w, record);
        if (recordFile_ != INVALID_HANDLE_VALUE) {  // 3.0.17-beta.8: what the recorded frame carries
            uint64_t uploads = 0, writes = 0;
            for (const UploadCmd& u : record.uploads())
                uploads += uint64_t(u.rect.width()) * uint64_t(u.rect.height()) * 4;
            for (const WriteTargetCmd& t : record.writes())
                writes += uint64_t(t.rect.width()) * uint64_t(t.rect.height()) * 4;
            record_.noteFrame(uploads, writes, record.vertexBytes().size());
        }
        m.send(Msg::Execute);
    }
    QueryPerformanceCounter(&b);
    sendTicks_ += b.QuadPart - a.QuadPart;  // 2.1.1
    sendTotal_ += b.QuadPart - a.QuadPart;
}

BridgeTimes Remote::bridgeTimes() const {
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    const double ms = 1000.0 / double(f.QuadPart);
    const win::bridge::Channel::Sent& s = channel_.sent();
    BridgeTimes t;
    t.sentMs = double(sendTotal_) * ms;
    t.shownMs = double(waitTotal_) * ms;
    t.roomMs = double(s.waitedTicks) * ms;
    t.megabytes = double(s.bytes) / 1048576.0;
    t.full = s.full;
    t.woken = s.woken;
    return t;
}

// 2.1.1: every 30 s, where the game's thread spent a frame in the bridge - writing and sending its draws, waiting for
// the 64-bit renderer to show its pictures (at most two wait) - to tell a slow renderer from a slow game.
void Remote::timeLog() {
    LARGE_INTEGER now, f;
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&f);
    ++frames_;
    if (!since_) since_ = now.QuadPart;
    if (now.QuadPart - since_ < 30 * f.QuadPart) return;
    const double ms = 1000.0 / double(f.QuadPart) / double(frames_);
    LOG_INFO("bridge: a frame of the game's thread - %.2f ms its draws written and sent, %.2f ms waiting for %s "
             "(%u frames in %.0f s)", double(sendTicks_) * ms, double(waitTicks_) * ms, who_.c_str(), frames_,
             double(now.QuadPart - since_) / double(f.QuadPart));
    sendTicks_ = waitTicks_ = 0;
    frames_ = 0;
    since_ = now.QuadPart;
    if (const uint32_t held = channel_.heldUp(); held != heldUpTold_) {  // 3.0.27-beta.50
        LOG_INFO("bridge: %u messages of one thread waited for another's to end since the start (written into one "
                 "buffer together before 3.0.27-beta.50)", held);
        heldUpTold_ = held;
    }
}

bool Remote::readTarget(std::vector<uint32_t>& argb) {
    std::vector<uint8_t> reply;
    if (!send(Msg::ReadTarget, {}) || !await(Msg::TargetPixels, reply, kAnswerMs)) return false;
    WireReader rd(reply.data(), reply.size());
    const bool ok = rd.u8() != 0;
    const int w = rd.i32();
    const int h = rd.i32();
    if (!ok || !rd.ok() || w <= 0 || h <= 0) return false;
    const size_t count = size_t(w) * size_t(h);
    const uint8_t* pixels = rd.take(count * 4);
    if (!pixels) return false;
    argb.resize(count);
    std::memcpy(argb.data(), pixels, count * 4);
    return true;
}

void Remote::showOn(HWND window, int outputWidth) {
    float scale = 1.0f;
    RECT logical{};
    if (options_.dpiScale && GetClientRect(window, &logical) && logical.right > 0 && outputWidth > 0)
        scale = float(logical.right) / float(outputWidth);  // a DPI-unaware window: its points per real pixel
    if (composition_.window() == window) {
        composition_.setScale(scale);
        return;
    }
    uint64_t handle = 0;
    std::string error;
    if (!composition_.attach(window, process_.hProcess, scale, handle, error)) {
        setLost("the game's window cannot show the 64-bit renderer's picture: " + error);
        return;
    }
    Message m(*this);
    WireWriter(m.bytes()).u64(handle);
    if (m.send(Msg::SetSurface))
        LOG_INFO("bridge: the picture comes through a composition surface (scale %.4f)", double(scale));
}

// 3.0.28-beta.18: [frames] reflex_yield - a window a second long, only while the game plays in front with Reflex alone
// (frame generation needs the wait: its queued frames sleep Reflex's sleep)
void Remote::judgePace(const PresentOptions& o, bool waits) {
    LARGE_INTEGER now, f;
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&f);
    if (!o.reflexYield || !waits || timing_.shown > 1.05) pace_ = reflexpace::State{};
    if (!o.reflexYield || !waits || timing_.shown > 1.05 || o.loading || !o.foreground || !paceSince_) {
        paceSince_ = now.QuadPart, paceWaited_ = waitTotal_, paceFrames_ = 0;
        return;
    }
    ++paceFrames_;
    const LONGLONG ticks = now.QuadPart - paceSince_;
    if (ticks < f.QuadPart) return;
    const double ms = 1000.0 / double(f.QuadPart) / double(paceFrames_);
    reflexpace::Window w;
    w.target = reflexpace::target(o.fpsLimit, o.screenHz, o.vsyncSetting);
    w.frameMs = double(ticks) * ms;
    w.waitMs = double(waitTotal_ - paceWaited_) * ms;
    w.workMs = w.frameMs - w.waitMs;
    w.cpuMs = timing_.cpuMs, w.gpuMs = timing_.gpuMs;
    w.nowMs = GetTickCount64();
    paceSince_ = now.QuadPart, paceWaited_ = waitTotal_, paceFrames_ = 0;
    if (const int moved = reflexpace::judge(pace_, w))
        LOG_INFO("Reflex: the game %s - %.1f ms a frame of %.1f asked for (its own work %.1f, waiting %.1f; the "
                 "renderer %.1f, the card %.1f)",
                 moved > 0 ? "works a frame ahead, the frames fall short" : "waits for each frame shown again",
                 w.frameMs, 1000.0 / w.target, w.workMs, w.waitMs, w.cpuMs, w.gpuMs);
}

void Remote::present(HWND window, int outputWidth, int outputHeight, const Rect& source, const PresentOptions& o) {
    if (lost_) {
        Sleep(15);
        return;
    }
    drain();
    if (lost_) return;
    if (window && (needSurface_ || options_.present == "composition")) showOn(window, outputWidth);
    // At most two pictures wait to be shown: the game's loop keeps the pace of the renderer's presents (vsync).
    LARGE_INTEGER a, b;
    QueryPerformanceCounter(&a);
    const bool behind = presentsSent_ - channel_.presented() >= 2 && !channel_.waitPresented(presentsSent_ - 1, 1000);
    QueryPerformanceCounter(&b);
    waitTicks_ += b.QuadPart - a.QuadPart;  // 2.1.1
    waitTotal_ += b.QuadPart - a.QuadPart;
    timeLog();
    if (behind && channel_.peerGone()) {
        setLost(who_ + " exited");
        return;
    }
    {
        Message m(*this);
        WireWriter w(m.bytes());
        w.u64(uint64_t(uintptr_t(window)));
        w.i32(outputWidth);
        w.i32(outputHeight);
        w.rect(source);
        w.u8(o.vsync ? 1 : 0);
        w.u8(o.allowTearing ? 1 : 0);
        w.i32(o.fpsLimit);
        w.f32(o.sharpen);
        w.u8(o.foreground ? 1 : 0);
        w.str(o.screenshot);  // 0.54
        w.u8(o.hdr ? 1 : 0);  // 0.65
        w.u8(o.pacerSleeps ? 1 : 0);  // 2.5.20
        w.u8(o.screenshotWhole ? 1 : 0);  // 3.0.13-beta.16
        w.u8(o.crossPresent ? 1 : 0);     // 3.0.19-beta.9
        w.u8(o.loading ? 1 : 0);          // 3.0.19-beta.51: the renderer's long frames leave a loading picture out
        w.u8(uint8_t(std::clamp(o.hdrHighlights, 0, 100)));  // 3.0.26-beta.20
        w.u8(o.gpuPriority ? 1 : 0);                          // 3.0.27-beta.9 (#290)
        w.u8(o.thirdList ? 1 : 0);                            // 3.0.28-beta.23
        if (!m.send(Msg::Present)) return;
    }
    ++presentsSent_;
    // 2.5.25: with DLSS frame generation the renderer has Reflex on, and Reflex holds each frame back until the card
    // is about to be free: the game's next frame starts only after this one is shown and Reflex has slept, taking
    // its input as late as Reflex wants it. Two frames ahead (above), the frames drawn waited out Reflex's sleep in
    // the queue instead - the cursor some 100 ms behind the mouse at 4x (R-Q7RBYV: "it feels slow"). 2.5.26: Reflex
    // without frame generation too ([frames] reflex).
    // 3.0.19-beta.23 (R-8HBYXU): with Reflex alone not in the 3D view (core waitsForEachShown) - there the game's frame
    // and the renderer's one after the other made 40 fps; one frame ahead as without Reflex
    const bool waits = waitsForEachShown(timing_, camera::wideView());
    judgePace(o, waits);
    const bool each = !o.loading && waits && !pace_.ahead;  // 3.0.2-beta.13: a loading picture not waited
    QueryPerformanceCounter(&a);
    if (each) waitShown();
    else ease_ = reflexpace::Ease{};
    QueryPerformanceCounter(&b);
    waitTicks_ += b.QuadPart - a.QuadPart;
    waitTotal_ += b.QuadPart - a.QuadPart;
    if (frameEnd_ && ease_.left <= 0) {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        const double ms = std::min(double(b.QuadPart - frameEnd_) * 1000.0 / double(f.QuadPart), 100.0);
        usualMs_ = usualMs_ > 0.0 ? usualMs_ + (ms - usualMs_) * 0.05 : ms;
    }
    frameEnd_ = b.QuadPart;
    waited_ = each;
    loaded_ = o.loading;
}

// The picture just sent waited for till it is shown; 3.0.28-beta.47: the first after pictures not waited for - come up
// to a little a frame (reflexpace::Ease; not after a loading picture: the world is a new one)
void Remote::waitShown() {
    if (!waited_ && !loaded_ && frameEnd_ && usualMs_ > 0.0) {
        reflexpace::beginEase(ease_);
    } else if (!waited_) {
        ease_ = reflexpace::Ease{};
    }
    LARGE_INTEGER now, f;
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&f);
    const double soFar = double(now.QuadPart - frameEnd_) * 1000.0 / double(f.QuadPart);
    const double most = reflexpace::easeWait(ease_, soFar, usualMs_);
    const bool shown = channel_.waitPresented(presentsSent_, most < 0.0 ? 1000.0 : most);
    if (!shown && channel_.peerGone()) return setLost(who_ + " exited");
    if (most < 0.0 || !shown) return;
    LOG_INFO("Reflex: the game's frames came up to the shown ones in %d frames, %.1f ms a frame usual", ease_.frames,
             usualMs_);
    ease_ = reflexpace::Ease{};
}

}  // namespace uagfx::gpu
