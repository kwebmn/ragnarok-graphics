#include "win/bridge/serve.hpp"

#include <algorithm>
#include <cstring>
#include <string>

#include "core/bridge_outbox.hpp"
#include "core/bridge_wire.hpp"
#include "core/game_camera.hpp"
#include "core/gpu_timing.hpp"
#include "win/log.hpp"

namespace uagfx::win::bridge {

using uagfx::bridge::WireReader;
using uagfx::bridge::WireWriter;

bool Server::dispatch(Msg type, const uint8_t* data, uint32_t size) {
    WireReader rd(data, size);
    out_.clear();
    WireWriter w(out_);
    switch (type) {
        case Msg::SetUiSharp: renderer_.setUiSharp(rd.u8() != 0); break;
        case Msg::PreparePipelines: renderer_.preparePipelines(rd.str()); break;
        case Msg::SetTarget: {
            gameWidth_ = rd.i32();
            gameHeight_ = rd.i32();
            w.u8(rd.ok() && renderer_.setTarget(gameWidth_, gameHeight_) ? 1 : 0);
            channel_.send(Msg::TargetSet, out_);
            break;
        }
        case Msg::SetScale: {
            const double k = rd.f64();
            const int width = rd.i32();
            const int height = rd.i32();
            const int samples = rd.i32();
            const bool upscale = rd.u8() != 0;
            w.u8(rd.ok() && renderer_.setScale(k, width, height, samples, upscale) ? 1 : 0);
            w.i32(renderer_.samples());
            channel_.send(Msg::ScaleSet, out_);
            break;
        }
        case Msg::SetStudio: {  // 2.3
            uagfx::bridge::StudioKeys k;
            if (uagfx::bridge::readStudioKeys(rd, k)) renderer_.setStudio(k.flags, k.x, k.y);
            break;
        }
        case Msg::SetDrawQuality: {
            const int aniso = rd.i32();
            const bool coverage = rd.u8() != 0;
            const uint8_t aiKinds = rd.u8();  // 2.2.1: the kinds shown
            const uint8_t aiSprites = rd.u8();  // 2.2.2: the sprites' kinds shown
            renderer_.setDrawQuality(aniso, coverage, aiKinds, aiSprites);
            break;
        }
        case Msg::SetEffects: {
            EffectSettings e;
            if (uagfx::bridge::readEffects(rd, e)) renderer_.setEffects(e);  // 3.0.24-beta.96
            break;
        }
        case Msg::CreateTexture: {
            const uint32_t id = rd.u32();
            const int width = rd.i32();
            const int height = rd.i32();
            const int levels = rd.i32();
            if (rd.ok() && !uagfx::bridge::textureMakes(width, height, levels)) {  // 3.0.27-beta.50: a damaged message
                if (refusedTextures_++ < 8)
                    LOG_ERROR("texture %u: %dx%d, %d levels - no card makes one, refused", id, width, height, levels);
            } else if (rd.ok() && !renderer_.createTextureAs(id, width, height, levels)) {
                LOG_ERROR("texture %u (%dx%d, %d levels) not made", id, width, height, levels);
            }
            break;
        }
        case Msg::ReleaseTexture: renderer_.releaseTexture(rd.u32()); break;
        case Msg::ObjectTexture: {
            const uint32_t id = rd.u32();
            const uint8_t kind = rd.u8();
            if (rd.ok()) renderer_.noteObjectTexture(id, kind);
            break;
        }
        case Msg::Execute: {
            if (uagfx::bridge::readRecord(rd, record_)) {
                renderer_.execute(record_);
            } else {
                static bool logged = false;
                if (!logged) LOG_ERROR("bridge: a damaged frame record was skipped");
                logged = true;
            }
            break;
        }
        case Msg::ReadTarget: {
            const bool ok = renderer_.readTarget(pixels_) && pixels_.size() == size_t(gameWidth_) * gameHeight_;
            w.u8(ok ? 1 : 0);
            w.i32(gameWidth_);
            w.i32(gameHeight_);
            if (ok) w.bytes(pixels_.data(), pixels_.size() * 4);
            channel_.send(Msg::TargetPixels, out_);
            break;
        }
        case Msg::Camera: {
            const bool valid = rd.u8() != 0;
            float view[12];
            for (float& v : view) v = rd.f32();
            const float targetZ = rd.left() >= 4 ? rd.f32() : 0.0f;  // 1.4.2: the character's depth
            // 3.0.19-beta.6: the field of view the game draws with (the 3D view widens it) - every projection here
            const float fov = rd.left() >= 4 ? rd.f32() : camera::kFov;
            const float sight = rd.left() >= 4 ? rd.f32() : camera::kFar;  // 3.0.19-beta.24
            float factors[3] = {1.0f, 1.0f, 1.0f};  // 3.0.20-beta.80: the game's ground factors
            if (rd.left() >= 12)
                for (float& f : factors) f = rd.f32();
            bool grass = false;  // 3.0.24-beta.127: where the 3D grass counts its rings from
            float gx = 0.0f, gz = 0.0f;
            if (rd.left() >= 9) {
                grass = rd.u8() != 0;
                gx = rd.f32();
                gz = rd.f32();
            }
            bool stands = false;  // 3.0.27-beta.45: where the character stands
            float at[3] = {0.0f, 0.0f, 0.0f};
            if (rd.left() >= 13) {
                stands = rd.u8() != 0;
                for (float& f : at) f = rd.f32();
            }
            if (rd.ok()) {
                camera::setFov(fov);
                camera::setSight(sight);
                camera::setGroundFactors(factors);
                camera::setGrassCentre(grass, gx, gz);
                camera::setCharacter(stands, at);
                renderer_.setCamera(valid, view, targetZ);
            }
            break;
        }
        case Msg::GameModelsFrame: {  // 3.0.20-beta.4
            gamemodels::Frame f;
            if (gamemodels::read(rd, f)) renderer_.gameModelsFrame(f);
            break;
        }
        case Msg::GameModel: {  // 3.0.20-beta.3
            gamemodels::Node n;
            const char* why = "?";
            if (gamemodels::read(rd, n, &why)) {
                renderer_.addGameModel(n);
            } else if (refusedNodes_ < 8) {  // 3.0.25-beta.29 (R-3GTWBA): it went silently before
                ++refusedNodes_;
                LOG_ERROR("game models: a node refused - %s (its id %08X, %u bytes) - not kept; the frame's nodes not "
                          "here go back to the game", why, n.id, size);
            }
            break;
        }
        case Msg::SeeThrough: {  // 3.0.13-beta.26
            float hole[8];
            for (float& v : hole) v = rd.f32();
            const uint8_t flags = rd.left() >= 1 ? rd.u8() : uint8_t(1);  // .30
            if (rd.ok()) renderer_.setSeeThrough(hole, flags);
            break;
        }
        case Msg::IconWanted: {
            const uint64_t key = rd.u64();
            const int w = rd.i32(), h = rd.i32();
            if (!rd.ok() || w <= 0 || h <= 0 || w > 512 || h > 512) break;
            const uint8_t* bytes = rd.take(size_t(w) * size_t(h) * 4);
            if (!bytes) break;
            std::vector<uint32_t> argb(size_t(w) * size_t(h));
            std::memcpy(argb.data(), bytes, argb.size() * 4);
            renderer_.requestIcon(key, w, h, argb.data());
            break;
        }
        case Msg::SetWorldScale: {  // 2.5.16
            const double share = rd.f64();
            if (rd.ok()) renderer_.setWorldScale(share);
            break;
        }
        case Msg::SetFiner: {  // 3.0.28-beta.3
            const bool on = rd.u8() != 0;
            if (rd.ok()) renderer_.setFiner(on);
            break;
        }
        case Msg::SetLight: {  // 2.5.20
            const uint8_t flags = rd.u8();
            if (rd.ok()) renderer_.setLight(flags);
            break;
        }
        case Msg::SetProfile: {  // 3.0.5-beta.2
            const uint8_t on = rd.u8();
            if (rd.ok()) renderer_.setProfile(on != 0);
            break;
        }
        case Msg::ProfileCut: {  // 3.0.5-beta.6
            const std::string tag = rd.str();
            const uint8_t byCuts = rd.u8();
            if (rd.ok()) renderer_.profileCut(tag, byCuts != 0);
            break;
        }
        case Msg::Map: {
            const std::string map = rd.str();
            if (rd.ok()) renderer_.setMap(map);
            break;
        }
        case Msg::NextMap: {  // 3.0.27-beta.69: read before the player comes there
            const std::string map = rd.str();
            if (rd.ok()) renderer_.expectMap(map);
            break;
        }
        case Msg::MapWarps: {  // 3.0.25-beta.3: the trodden paths' ends
            std::string map;
            std::vector<std::pair<int, int>> warps;
            if (uagfx::bridge::readMapWarps(rd, map, warps)) renderer_.setMapWarps(map, warps);
            break;
        }
        default: return false;
    }
    return true;
}

bool Server::readPresent(const uint8_t* data, uint32_t size, Present& out) {
    WireReader rd(data, size);
    out.window = HWND(uintptr_t(rd.u64()));
    out.width = rd.i32();
    out.height = rd.i32();
    out.source = rd.rect();
    out.options.vsync = rd.u8() != 0;
    out.options.allowTearing = rd.u8() != 0;
    out.options.fpsLimit = rd.i32();
    out.options.sharpen = rd.f32();
    out.options.foreground = rd.u8() != 0;
    out.options.screenshot = rd.str();  // 0.54
    out.options.hdr = rd.u8() != 0;     // 0.65
    out.options.pacerSleeps = rd.u8() != 0;  // 2.5.20
    out.options.screenshotWhole = rd.u8() != 0;  // 3.0.13-beta.16
    out.options.crossPresent = rd.left() >= 1 && rd.u8() != 0;  // 3.0.19-beta.9
    out.options.loading = rd.left() >= 1 && rd.u8() != 0;       // 3.0.19-beta.51
    out.options.hdrHighlights = rd.left() >= 1 ? std::min<int>(rd.u8(), 100) : 100;  // 3.0.26-beta.20
    out.options.gpuPriority = rd.left() >= 1 && rd.u8() != 0;                         // 3.0.27-beta.9 (#290)
    out.options.thirdList = rd.left() >= 1 && rd.u8() != 0;                           // 3.0.28-beta.23
    return rd.ok();
}

void Server::sendTiming() {
    GpuTiming t;  // 2.2.1: the card's work, each new half second's to the game (its frame counter, the console)
    if (!renderer_.gpuTiming(t) || t.serial == timingSent_) return;
    timingSent_ = t.serial;
    timingOut_.clear();
    WireWriter w(timingOut_);
    writeTiming(w, t);
    channel_.trySend(Msg::Timing, timingOut_);
}

void Server::sendLost() {
    if (lostSent_ || !renderer_.lost()) return;
    lostSent_ = true;
    out_.clear();
    WireWriter(out_).str("the GPU device was removed");
    channel_.send(Msg::Lost, out_);
}

}  // namespace uagfx::win::bridge
