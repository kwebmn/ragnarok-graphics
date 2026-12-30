#include "core/bridge_wire.hpp"

#include "core/config.hpp"
#include "core/settings/schema.hpp"

#include <cstring>

namespace uagfx::bridge {

void WireWriter::str(const std::string& s) {
    u32(uint32_t(s.size()));
    bytes(s.data(), s.size());
}

const uint8_t* WireReader::take(size_t n) {
    if (!ok_ || size_t(end_ - p_) < n) {
        ok_ = false;
        return nullptr;
    }
    const uint8_t* at = p_;
    p_ += n;
    return at;
}

uint8_t WireReader::u8() {
    const uint8_t* b = take(1);
    return b ? *b : 0;
}

uint32_t WireReader::u32() {
    uint32_t v = 0;
    if (const uint8_t* b = take(4)) std::memcpy(&v, b, 4);
    return v;
}

uint64_t WireReader::u64() {
    uint64_t v = 0;
    if (const uint8_t* b = take(8)) std::memcpy(&v, b, 8);
    return v;
}

float WireReader::f32() {
    float v = 0;
    if (const uint8_t* b = take(4)) std::memcpy(&v, b, 4);
    return v;
}

double WireReader::f64() {
    double v = 0;
    if (const uint8_t* b = take(8)) std::memcpy(&v, b, 8);
    return v;
}

std::string WireReader::str() {
    const uint32_t n = u32();
    const uint8_t* b = take(n);
    return b ? std::string(reinterpret_cast<const char*>(b), n) : std::string();
}

Rect WireReader::rect() {
    Rect r;
    r.left = i32();
    r.top = i32();
    r.right = i32();
    r.bottom = i32();
    return r;
}

namespace {

// 3.0.6-beta.3: a value into its place and the place after it - as WireWriter writes it (little-endian as it is)
template <typename T>
uint8_t* put(uint8_t* p, T v) {
    std::memcpy(p, &v, sizeof v);
    return p + sizeof v;
}

uint8_t* putRect(uint8_t* p, const Rect& r) {
    p = put(p, int32_t(r.left));
    p = put(p, int32_t(r.top));
    p = put(p, int32_t(r.right));
    return put(p, int32_t(r.bottom));
}

// The bytes of each kind's item, as written: the reader counts with them too
constexpr size_t kCommandBytes = 5, kClearBytes = 28, kViewportBytes = 24, kDrawBytes = 68, kUploadBytes = 38,
                 kSlotBytes = 22, kWriteBytes = 20, kStageBytes = 16, kSetupBytes = 17 + 2 * kStageBytes;

uint8_t* putStage(uint8_t* p, const StageSetup& s) {
    const uint8_t b[12] = {s.colorOp,   s.colorArg1, s.colorArg2, s.alphaOp,   s.alphaArg1, s.alphaArg2,
                           s.texCoord,  s.addressU,  s.addressV,  s.magFilter, s.minFilter, s.mipFilter};
    std::memcpy(p, b, sizeof b);
    return put(p + sizeof b, s.borderColor);
}

const uint8_t* getRect(const uint8_t* p, Rect& r) {
    int32_t v[4];
    std::memcpy(v, p, sizeof v);
    r.left = v[0];
    r.top = v[1];
    r.right = v[2];
    r.bottom = v[3];
    return p + sizeof v;
}

template <typename T>
const uint8_t* get(const uint8_t* p, T& v) {
    std::memcpy(&v, p, sizeof v);
    return p + sizeof v;
}

const uint8_t* getStage(const uint8_t* p, StageSetup& s) {
    s.colorOp = p[0];
    s.colorArg1 = p[1];
    s.colorArg2 = p[2];
    s.alphaOp = p[3];
    s.alphaArg1 = p[4];
    s.alphaArg2 = p[5];
    s.texCoord = p[6];
    s.addressU = p[7];
    s.addressV = p[8];
    s.magFilter = p[9];
    s.minFilter = p[10];
    s.mipFilter = p[11];
    return get(p + 12, s.borderColor);
}

const uint8_t* getSetup(const uint8_t* p, DrawSetup& s) {
    s.zEnable = p[0] != 0;
    s.zWrite = p[1] != 0;
    s.zFunc = p[2];
    s.cull = p[3];
    s.blend = p[4] != 0;
    s.srcBlend = p[5];
    s.dstBlend = p[6];
    s.alphaTest = p[7] != 0;
    s.alphaFunc = p[8];
    s.alphaRef = p[9];
    s.fog = p[10] != 0;
    s.colorKey = p[11] != 0;
    s.ui = p[12] != 0;
    p = get(p + 13, s.fogColor);
    p = getStage(p, s.stage[0]);
    return getStage(p, s.stage[1]);
}

// A count before its items: never more items than the bytes left could hold (`least` bytes each).
bool count(WireReader& rd, size_t least, uint32_t& n) {
    n = rd.u32();
    return rd.ok() && size_t(n) <= rd.left() / least;
}

}  // namespace

// 3.0.6-beta.3 (R-ZSDWYU: WireWriter::bytes the driver's busiest place in a FirePro laptop's game thread): each kind's
// items into their room at once - the same bytes as written field by field before
void WireWriter::block(const void* p, size_t n) {
    const auto* b = static_cast<const uint8_t*>(p);
    out_.insert(out_.end(), b, b + n);
}

uint8_t* putRecord(uint8_t* p, const FrameRecord& r) {
    p = put(p, uint32_t(r.commands().size()));
    for (const Command& c : r.commands()) {
        *p++ = uint8_t(c.type);
        p = put(p, c.index);
    }
    p = put(p, uint32_t(r.clears().size()));
    for (const ClearCmd& c : r.clears()) {
        p = put(p, c.flags);
        p = put(p, c.argb);
        p = put(p, c.z);
        p = putRect(p, c.rect);
    }
    p = put(p, uint32_t(r.viewports().size()));
    for (const ViewportCmd& v : r.viewports()) {
        p = putRect(p, v.rect);
        p = put(p, v.minZ);
        p = put(p, v.maxZ);
    }
    p = put(p, uint32_t(r.draws().size()));
    for (const DrawCmd& d : r.draws()) {
        p = put(p, d.state);
        p = put(p, d.texture[0]);
        p = put(p, d.texture[1]);
        *p++ = uint8_t(d.keyed[0]);
        *p++ = uint8_t(d.keyed[1]);
        *p++ = d.effect;
        *p++ = d.effectSeed;
        p = put(p, d.effectId);  // 2.7.21
        p = put(p, d.primitive);
        p = put(p, d.fvf);
        p = put(p, d.vertexOffset);
        p = put(p, d.vertexCount);
        p = put(p, d.firstIndex);
        p = put(p, d.indexCount);
        p = put(p, d.twin);
        p = put(p, int32_t(d.twinTile[0]));
        p = put(p, int32_t(d.twinTile[1]));
        p = put(p, d.twinScale);
        *p++ = d.sharpCopy ? 1 : 0;  // 3.0.18-beta.178
        p = put(p, d.sharpArt);      // 3.0.20-beta.68
        *p++ = d.overAll ? 1 : 0;    // 3.0.20-beta.78
    }
    p = put(p, uint32_t(r.uploads().size()));
    for (const UploadCmd& u : r.uploads()) {
        p = put(p, u.texture);
        p = put(p, u.level);
        p = putRect(p, u.rect);
        p = put(p, u.pixels);
        p = put(p, u.firstSlot);
        p = put(p, u.slotCount);
        *p++ = u.fullFrom;
        *p++ = u.own;  // 3.0.18-beta.178
    }
    p = put(p, uint32_t(r.slots().size()));
    for (const SpriteCell& s : r.slots()) {
        p = putRect(p, s.rect);
        *p++ = s.source;
        p = put(p, s.own);  // 2.5.23
        *p++ = s.gait;      // 3.0.25-beta.42
    }
    p = put(p, uint32_t(r.writes().size()));
    for (const WriteTargetCmd& t : r.writes()) {
        p = putRect(p, t.rect);
        p = put(p, t.pixels);
    }
    p = put(p, uint32_t(r.states().size()));
    for (const DrawSetup& s : r.states()) {  // as writeSetup
        const uint8_t b[13] = {uint8_t(s.zEnable), uint8_t(s.zWrite), s.zFunc,      s.cull,         uint8_t(s.blend),
                               s.srcBlend,         s.dstBlend,        uint8_t(s.alphaTest), s.alphaFunc, s.alphaRef,
                               uint8_t(s.fog),     uint8_t(s.colorKey), uint8_t(s.ui)};
        std::memcpy(p, b, sizeof b);
        p = put(p + sizeof b, s.fogColor);
        p = putStage(p, s.stage[0]);
        p = putStage(p, s.stage[1]);
    }
    const auto block = [&p](const void* from, size_t count, size_t bytes) {
        p = put(p, uint32_t(count));
        if (bytes) std::memcpy(p, from, bytes);
        p += bytes;
    };
    block(r.vertexBytes().data(), r.vertexBytes().size(), r.vertexBytes().size());
    block(r.indices().data(), r.indices().size(), r.indices().size() * sizeof(uint16_t));
    block(r.pixels().data(), r.pixels().size(), r.pixels().size() * sizeof(uint32_t));
    return p;
}

size_t recordBytes(const FrameRecord& r) {
    return 11 * sizeof(uint32_t) + r.commands().size() * kCommandBytes + r.clears().size() * kClearBytes +
           r.viewports().size() * kViewportBytes + r.draws().size() * kDrawBytes + r.uploads().size() * kUploadBytes +
           r.slots().size() * kSlotBytes + r.writes().size() * kWriteBytes + r.states().size() * kSetupBytes +
           r.vertexBytes().size() + r.indices().size() * sizeof(uint16_t) + r.pixels().size() * sizeof(uint32_t);
}

void writeRecord(WireWriter& w, const FrameRecord& r) { putRecord(w.grow(recordBytes(r)), r); }


bool readRecord(WireReader& rd, FrameRecord& r) {
    r.reset();
    uint32_t n = 0;
    const auto fail = [&r]() {
        r.reset();
        return false;
    };
    // 3.0.6-beta.3: each kind's items taken at once (count() made sure the bytes are there), read from their place
    const uint8_t* p = nullptr;
    const auto items = [&](size_t bytes) {
        if (!count(rd, bytes, n)) return false;
        p = rd.take(size_t(n) * bytes);
        return p != nullptr || n == 0;
    };
    if (!items(kCommandBytes)) return fail();
    r.commands_.resize(n);
    for (Command& c : r.commands_) {
        if (p[0] > uint8_t(Cmd::WriteTarget)) return fail();
        c.type = Cmd(p[0]);
        p = get(p + 1, c.index);
    }
    if (!items(kClearBytes)) return fail();
    r.clears_.resize(n);
    for (ClearCmd& c : r.clears_) {
        p = get(p, c.flags);
        p = get(p, c.argb);
        p = get(p, c.z);
        p = getRect(p, c.rect);
    }
    if (!items(kViewportBytes)) return fail();
    r.viewports_.resize(n);
    for (ViewportCmd& v : r.viewports_) {
        p = getRect(p, v.rect);
        p = get(p, v.minZ);
        p = get(p, v.maxZ);
    }
    if (!items(kDrawBytes)) return fail();
    r.draws_.resize(n);
    for (DrawCmd& d : r.draws_) {
        p = get(p, d.state);
        p = get(p, d.texture[0]);
        p = get(p, d.texture[1]);
        d.keyed[0] = p[0] != 0;
        d.keyed[1] = p[1] != 0;
        d.effect = p[2];
        d.effectSeed = p[3];
        p = get(p + 4, d.effectId);  // 2.7.21
        p = get(p, d.primitive);
        p = get(p, d.fvf);
        p = get(p, d.vertexOffset);
        p = get(p, d.vertexCount);
        p = get(p, d.firstIndex);
        p = get(p, d.indexCount);
        p = get(p, d.twin);
        p = get(p, d.twinTile[0]);
        p = get(p, d.twinTile[1]);
        p = get(p, d.twinScale);
        d.sharpCopy = *p++ != 0;
        p = get(p, d.sharpArt);
        d.overAll = *p++ != 0;
    }
    if (!items(kUploadBytes)) return fail();
    r.uploads_.resize(n);
    for (UploadCmd& u : r.uploads_) {
        p = get(p, u.texture);
        p = get(p, u.level);
        p = getRect(p, u.rect);
        p = get(p, u.pixels);
        p = get(p, u.firstSlot);
        p = get(p, u.slotCount);
        u.fullFrom = *p++;
        u.own = *p++;
    }
    if (!items(kSlotBytes)) return fail();
    r.slots_.resize(n);
    for (SpriteCell& s : r.slots_) {
        p = getRect(p, s.rect);
        s.source = *p++;
        p = get(p, s.own);
        s.gait = *p++;
    }
    if (!items(kWriteBytes)) return fail();
    r.writes_.resize(n);
    for (WriteTargetCmd& t : r.writes_) {
        p = getRect(p, t.rect);
        p = get(p, t.pixels);
    }
    if (!items(kSetupBytes)) return fail();
    r.states_.resize(n);
    for (DrawSetup& s : r.states_) p = getSetup(p, s);
    if (!count(rd, 1, n)) return fail();
    if (const uint8_t* b = rd.take(n)) r.vertices_.assign(b, b + n);
    if (!count(rd, 2, n)) return fail();
    r.indices_.resize(n);
    if (const uint8_t* b = rd.take(size_t(n) * 2); b && n) std::memcpy(r.indices_.data(), b, size_t(n) * 2);
    if (!count(rd, 4, n)) return fail();
    r.pixels_.resize(n);
    if (const uint8_t* b = rd.take(size_t(n) * 4); b && n) std::memcpy(r.pixels_.data(), b, size_t(n) * 4);
    if (!rd.ok()) return fail();

    // Consistency: every command names an item that exists, every item stays inside the data it points into.
    for (const Command& c : r.commands_) {
        const size_t size = c.type == Cmd::Clear      ? r.clears_.size()
                            : c.type == Cmd::Viewport ? r.viewports_.size()
                            : c.type == Cmd::Draw     ? r.draws_.size()
                            : c.type == Cmd::Upload   ? r.uploads_.size()
                                                      : r.writes_.size();
        if (c.index >= size) return fail();
    }
    for (const DrawCmd& d : r.draws_) {
        const uint64_t end = uint64_t(d.vertexOffset) + uint64_t(d.vertexCount) * FrameRecord::stride(d.fvf);
        if (d.state >= r.states_.size() || end > r.vertices_.size() ||
            uint64_t(d.firstIndex) + d.indexCount > r.indices_.size())
            return fail();
    }
    for (Command& c : r.commands_)  // 3.0.19-beta.29: the interface's draws, as the driver's record has them
        c.ui = c.type == Cmd::Draw && r.states_[r.draws_[c.index].state].ui;
    const auto pixelsFit = [&r](const Rect& rect, uint32_t at) {
        if (rect.empty()) return true;
        return uint64_t(at) + uint64_t(rect.width()) * uint64_t(rect.height()) <= r.pixels_.size();
    };
    for (const UploadCmd& u : r.uploads_)
        if (!pixelsFit(u.rect, u.pixels) || uint64_t(u.firstSlot) + u.slotCount > r.slots_.size()) return fail();
    for (const SpriteCell& s : r.slots_)  // 2.5.23: a dyed frame's own colours within the pixels
        if (s.own && !pixelsFit(s.rect, s.own - 1)) return fail();
    for (const WriteTargetCmd& t : r.writes_)
        if (!pixelsFit(t.rect, t.pixels)) return fail();
    return true;
}

void writeStudioKeys(WireWriter& w, const StudioKeys& k) {
    w.u8(k.flags);
    w.i32(k.x);
    w.i32(k.y);
}

bool readStudioKeys(WireReader& rd, StudioKeys& k) {
    StudioKeys got;
    got.flags = rd.u8();
    got.x = rd.i32();
    got.y = rd.i32();
    if (!rd.ok()) return false;
    k = got;
    return true;
}

void writeEffects(WireWriter& w, const EffectSettings& e) {
    w.u8(e.glow ? 1 : 0);
    w.i32(e.glowStrength);
    w.i32(e.glowSize);
    w.i32(e.glowLight);
    w.u8(e.ao ? 1 : 0);
    w.i32(e.aoStrength);
    w.i32(e.aoSize);
    w.u8(e.water ? 1 : 0);
    w.i32(e.waterWaves);
    w.i32(e.waterReflections);
    w.i32(e.waterClarity);
    w.u8(e.grade ? 1 : 0);
    w.i32(e.gradeSaturation);
    w.i32(e.gradeContrast);
    w.i32(e.gradeBrightness);
    w.i32(e.gradeWarmth);
    w.i32(e.gradeVignette);
    w.u8(e.smoothLight ? 1 : 0);
    w.u8(e.torch ? 1 : 0);
    w.i32(e.torchGlow);
    w.i32(e.torchLight);
    w.i32(e.torchFlicker);
    w.u8(e.torchFlame ? 1 : 0);
    w.i32(e.torchBrightness);
    w.u8(e.smoke ? 1 : 0);
    w.i32(e.smokeDensity);
    w.u8(e.lamps ? 1 : 0);
    w.i32(e.lampsLight);
    w.u8(e.fireLight ? 1 : 0);
    w.i32(e.fireLightStrength);
    w.u8(e.fireflies ? 1 : 0);
    w.i32(e.firefliesBrightness);
    w.u8(e.mapGlows ? 1 : 0);
    w.i32(e.mapGlowsBrightness);
    w.u8(e.rays ? 1 : 0);
    w.i32(e.raysBrightness);
    w.u8(e.lava ? 1 : 0);
    w.i32(e.lavaBrightness);
    w.u8(e.actorShadows ? 1 : 0);
    w.i32(e.actorShadowsStrength);
    w.u8(e.actorShadowsSpot ? 1 : 0);  // 2.6.15
    w.u8(e.heat ? 1 : 0);
    w.i32(e.heatStrength);
    w.u8(e.skillColours ? 1 : 0);
    w.u8(e.portals ? 1 : 0);
    w.i32(e.portalsStrength);
    w.u8(e.weather ? 1 : 0);
    w.i32(e.weatherAmount);
    w.i32(e.nightStrength);  // 0.63; 2.6.19: the night's switches gone
    w.i32(e.nightNow);
    w.u8(e.foliage ? 1 : 0);  // 0.64
    w.i32(e.foliageStrength);
    w.u8(e.softParticles ? 1 : 0);  // 0.67
    w.u8(e.rimLight ? 1 : 0);  // 0.68
    w.i32(e.rimStrength);
    w.u8(e.motes ? 1 : 0);  // 0.70
    w.i32(e.motesAmount);
    w.u8(e.relief ? 1 : 0);  // 0.71
    w.i32(e.reliefStrength);
    w.u8(e.floorReflections ? 1 : 0);  // 0.72
    w.i32(e.floorReflectStrength);
    w.u8(e.shafts ? 1 : 0);  // 0.73
    w.i32(e.shaftsStrength);
    w.u8(e.dayCycle ? 1 : 0);  // 0.74
    w.i32(e.dayNow);
    w.u8(e.bloom ? 1 : 0);  // 0.78
    w.i32(e.bloomStrength);
    w.u8(e.regionLooks ? 1 : 0);  // 0.79
    w.i32(e.regionLooksStrength);
    w.u8(e.footprints ? 1 : 0);  // 0.80
    w.u8(e.storms ? 1 : 0);
    w.u8(e.grass ? 1 : 0);  // 0.81
    w.i32(e.grassAmount);
    w.u8(e.skillSparks ? 1 : 0);  // 0.82
    w.i32(e.skillSparksAmount);
    w.u8(e.mapFade ? 1 : 0);
    w.u8(e.noGameFog ? 1 : 0);  // 2.6.10
    w.u8(e.roundLight ? 1 : 0);  // 0.84
    w.u8(e.ripples ? 1 : 0);  // 0.94
    w.u8(e.glint ? 1 : 0);  // 0.95
    w.u8(e.hitFlash ? 1 : 0);  // 0.96
    w.u8(e.wetGround ? 1 : 0);  // 0.97
    w.u8(e.treeVolume ? 1 : 0);  // 1.7
    w.u8(e.leafLight ? 1 : 0);
    w.u8(e.treeTints ? 1 : 0);
    w.u8(e.flowers ? 1 : 0);  // 1.7.1
    w.u8(e.dew ? 1 : 0);
    w.u8(e.morningFog ? 1 : 0);
    w.u8(e.sandDrift ? 1 : 0);
    w.u8(e.wetWalls ? 1 : 0);
    w.u8(e.swamp ? 1 : 0);
    w.u8(e.butterflies ? 1 : 0);  // 1.7.3
    w.u8(e.leafFall ? 1 : 0);
    w.u8(e.embers ? 1 : 0);
    w.u8(e.splashes ? 1 : 0);
    w.u8(e.caveDrips ? 1 : 0);
    w.u8(e.underwater ? 1 : 0);
    w.u8(e.materials ? 1 : 0);  // 1.8
    w.i32(e.materialsStrength);
    w.i32(e.tier);
    w.u8(e.groundSeams ? 1 : 0);  // 1.9
    w.u8(e.smoothHills ? 1 : 0);  // 1.15
    w.i32(e.smoothHillsStrength);
    w.u8(e.worldReflections ? 1 : 0);  // 1.16
    w.u8(e.spriteLight ? 1 : 0);  // 1.17
    w.i32(e.spriteLightStrength);
    w.u8(e.seasons ? 1 : 0);  // 1.20
    w.u8(e.rainWet ? 1 : 0);
    w.u8(e.nightWindows ? 1 : 0);  // 1.21
    w.u8(e.sharedWind ? 1 : 0);  // 1.22
    w.u8(e.litDust ? 1 : 0);  // 1.23
    // 2.4: the parts of the effects (1.9.8's pebbles no longer sent); the host reads them in this order
    w.u8(e.waterFoam ? 1 : 0);
    w.u8(e.waterGlints ? 1 : 0);
    w.u8(e.caustics ? 1 : 0);
    w.u8(e.waterfalls ? 1 : 0);
    w.u8(e.stepDust ? 1 : 0);
    w.u8(e.seasonSnow ? 1 : 0);
    w.u8(e.seasonGrass ? 1 : 0);
    w.u8(e.pollen ? 1 : 0);
    w.u8(e.indoorDust ? 1 : 0);
    w.u8(e.rainSplashes ? 1 : 0);
    w.u8(e.overcast ? 1 : 0);  // 3.0.29-beta.18
    w.u8(e.thinDungeonFog ? 1 : 0);
    w.u8(e.desertHeat ? 1 : 0);
    w.u8(e.skyRays ? 1 : 0);
    w.u8(e.treeSeasons ? 1 : 0);
    w.u8(e.dragonflies ? 1 : 0);
    w.u8(e.nightFireflies ? 1 : 0);  // 2.6.11
    w.u8(uint8_t(e.season));      // 2.6.22
    w.u8(uint8_t(e.weatherKind));  // 2.6.22
    w.u8(e.moonLight ? 1 : 0);  // 2.7.18
    w.i32(e.moonStrength);
    w.u8(e.firefliesLight ? 1 : 0);
    w.u8(e.moonBeams ? 1 : 0);  // 2.7.20
    w.u8(e.lightOrbs ? 1 : 0);  // 2.7.25
    w.u8(e.portalNew ? 1 : 0);  // 2.7.48
    w.u8(e.ownGround ? 1 : 0);  // 3.0.4-beta.10
    w.u8(e.ownFarModels ? 1 : 0);  // 3.0.4-beta.14
    w.u8(e.grassThin ? 1 : 0);  // 3.0.4-beta.35
    w.u8(e.mapGlowOrbs ? 1 : 0);  // 3.0.7-beta.1
    w.u8(e.fireflyDots ? 1 : 0);  // 3.0.7-beta.3
    w.u8(e.shaftsLamps ? 1 : 0);  // 3.0.7-beta.5
    w.u8(e.torchShadows ? 1 : 0);  // 3.0.16-beta.16
    w.i32(e.torchShadowsStrength);
    w.u8(e.bodyStamp ? 1 : 0);  // 3.0.16-beta.25
    w.u8(e.sharpSprites ? 1 : 0);  // 3.0.16-beta.29
    w.u8(e.hallucinationWave ? 1 : 0);  // 3.0.16-beta.37
    w.u8(e.hallucinatingNow ? 1 : 0);
    w.u8(e.torchLeafLight ? 1 : 0);  // 3.0.16-beta.30
    w.u8(e.caveVault ? 1 : 0);       // 3.0.19-beta.32
    w.u8(e.grass3d ? 1 : 0);         // 3.0.19-beta.33
    w.u8(e.weather3d ? 1 : 0);       // 3.0.19-beta.40
    w.u8(e.ownGroundCard ? 1 : 0);   // 3.0.20-beta.23
    w.u8(e.leavesCard ? 1 : 0);      // 3.0.20-beta.34
    w.u8(e.skyStars ? 1 : 0);        // 3.0.20-beta.49
    w.u8(e.skyMoon ? 1 : 0);
    w.u8(e.skyDawn ? 1 : 0);
    w.u8(e.sunShadows3d ? 1 : 0);    // 3.0.20-beta.50
    w.u8(e.denseCrowns ? 1 : 0);     // 3.0.20-beta.51
    w.u8(e.ceiling3d ? 1 : 0);       // 3.0.20-beta.52
    w.u8(e.vaultRock ? 1 : 0);       // 3.0.20-beta.54
    w.u8(e.closeGaps ? 1 : 0);       // 3.0.20-beta.56
    w.u8(e.oneRoom3d ? 1 : 0);       // 3.0.20-beta.57
    w.u8(e.nearFade3d ? 1 : 0);      // 3.0.20-beta.70
    w.u8(e.roomWalls3d ? 1 : 0);     // 3.0.20-beta.71
    w.u8(e.skyRanges ? 1 : 0);       // 3.0.20-beta.72
    w.u8(e.crownVolume ? 1 : 0);     // 3.0.20-beta.73
    w.u8(e.skyPanorama ? 1 : 0);     // 3.0.22-beta.11
    w.u8(e.sandstorm ? 1 : 0);       // 3.0.22-beta.23
    w.i32(e.seasonFade);             // 3.0.22-beta.24
    w.u8(e.held ? 1 : 0);            // 3.0.22-beta.30: Pause's
    w.u8(e.caveRift ? 1 : 0);        // 3.0.24-beta.11
    w.u8(e.caveCrystals ? 1 : 0);
    w.u8(e.caveGrotto ? 1 : 0);
    w.u8(e.lean ? 1 : 0);  // 3.0.24-beta.43
    w.i32(e.farLandmarks);  // 3.0.24-beta.58: [view3d] far_landmarks
    w.u8(e.nearMaps ? 1 : 0);  // 3.0.24-beta.62: [view3d] near_maps
    // 3.0.24-beta.96: then every switch and number the settings' schema binds, in its order - none left behind again
    for (const settings::IniSetting& s : settings::iniSettings()) {
        if (s.flag) w.u8(e.*s.flag ? 1 : 0);
        if (s.number) w.i32(e.*s.number);
    }
    // 3.0.25-beta.9 (the desktop check 9.12: «Holiday» → «Always» showed no garlands, no fireworks under Direct3D
    // 12 - the 64-bit renderer kept the calendar's): the holiday's choice, after all the rest
    w.u8(uint8_t(e.holiday));
    // 3.0.25-beta.37 (the drifts' check over the MCP 11.12: «sunk» and «banks» never told under Direct3D 12 - a choice
    // the schema binds to no switch or number): the roads' snow's kind
    w.u8(uint8_t(e.seasonRoadSnow));
    w.i32(e.sleighShift);  // 3.0.25-beta.48: Ctrl+Shift+S's shift of the sleigh's clock (ms)
}

bool readEffects(WireReader& rd, EffectSettings& e) {
    e.glow = rd.u8() != 0;
    e.glowStrength = rd.i32();
    e.glowSize = rd.i32();
    e.glowLight = rd.i32();
    e.ao = rd.u8() != 0;
    e.aoStrength = rd.i32();
    e.aoSize = rd.i32();
    e.water = rd.u8() != 0;
    e.waterWaves = rd.i32();
    e.waterReflections = rd.i32();
    e.waterClarity = rd.i32();
    e.grade = rd.u8() != 0;
    e.gradeSaturation = rd.i32();
    e.gradeContrast = rd.i32();
    e.gradeBrightness = rd.i32();
    e.gradeWarmth = rd.i32();
    e.gradeVignette = rd.i32();
    e.smoothLight = rd.u8() != 0;
    e.torch = rd.u8() != 0;
    e.torchGlow = rd.i32();
    e.torchLight = rd.i32();
    e.torchFlicker = rd.i32();
    e.torchFlame = rd.u8() != 0;
    e.torchBrightness = rd.i32();
    e.smoke = rd.u8() != 0;
    e.smokeDensity = rd.i32();
    e.lamps = rd.u8() != 0;
    e.lampsLight = rd.i32();
    e.fireLight = rd.u8() != 0;
    e.fireLightStrength = rd.i32();
    e.fireflies = rd.u8() != 0;
    e.firefliesBrightness = rd.i32();
    e.mapGlows = rd.u8() != 0;
    e.mapGlowsBrightness = rd.i32();
    e.rays = rd.u8() != 0;
    e.raysBrightness = rd.i32();
    e.lava = rd.u8() != 0;
    e.lavaBrightness = rd.i32();
    e.actorShadows = rd.u8() != 0;
    e.actorShadowsStrength = rd.i32();
    e.actorShadowsSpot = rd.u8() != 0;  // 2.6.15
    e.heat = rd.u8() != 0;
    e.heatStrength = rd.i32();
    e.skillColours = rd.u8() != 0;
    e.portals = rd.u8() != 0;
    e.portalsStrength = rd.i32();
    e.weather = rd.u8() != 0;
    e.weatherAmount = rd.i32();
    e.nightStrength = rd.i32();  // 0.63; 2.6.19: the night's switches gone
    e.nightNow = rd.i32();
    e.foliage = rd.u8() != 0;  // 0.64
    e.foliageStrength = rd.i32();
    e.softParticles = rd.u8() != 0;  // 0.67
    e.rimLight = rd.u8() != 0;  // 0.68
    e.rimStrength = rd.i32();
    e.motes = rd.u8() != 0;  // 0.70
    e.motesAmount = rd.i32();
    e.relief = rd.u8() != 0;  // 0.71
    e.reliefStrength = rd.i32();
    e.floorReflections = rd.u8() != 0;  // 0.72
    e.floorReflectStrength = rd.i32();
    e.shafts = rd.u8() != 0;  // 0.73
    e.shaftsStrength = rd.i32();
    e.dayCycle = rd.u8() != 0;  // 0.74
    e.dayNow = rd.i32();
    e.bloom = rd.u8() != 0;  // 0.78
    e.bloomStrength = rd.i32();
    e.regionLooks = rd.u8() != 0;  // 0.79
    e.regionLooksStrength = rd.i32();
    e.footprints = rd.u8() != 0;  // 0.80
    e.storms = rd.u8() != 0;
    e.grass = rd.u8() != 0;  // 0.81
    e.grassAmount = rd.i32();
    e.skillSparks = rd.u8() != 0;  // 0.82
    e.skillSparksAmount = rd.i32();
    e.mapFade = rd.u8() != 0;
    e.noGameFog = rd.u8() != 0;  // 2.6.10
    e.roundLight = rd.u8() != 0;  // 0.84
    e.ripples = rd.u8() != 0;  // 0.94
    e.glint = rd.u8() != 0;  // 0.95
    e.hitFlash = rd.u8() != 0;  // 0.96
    e.wetGround = rd.u8() != 0;  // 0.97
    e.treeVolume = rd.u8() != 0;  // 1.7
    e.leafLight = rd.u8() != 0;
    e.treeTints = rd.u8() != 0;
    e.flowers = rd.u8() != 0;  // 1.7.1
    e.dew = rd.u8() != 0;
    e.morningFog = rd.u8() != 0;
    e.sandDrift = rd.u8() != 0;
    e.wetWalls = rd.u8() != 0;
    e.swamp = rd.u8() != 0;
    e.butterflies = rd.u8() != 0;  // 1.7.3
    e.leafFall = rd.u8() != 0;
    e.embers = rd.u8() != 0;
    e.splashes = rd.u8() != 0;
    e.caveDrips = rd.u8() != 0;
    e.underwater = rd.u8() != 0;
    e.materials = rd.u8() != 0;  // 1.8
    e.materialsStrength = rd.i32();
    e.tier = rd.i32();
    e.groundSeams = rd.u8() != 0;  // 1.9
    e.smoothHills = rd.u8() != 0;  // 1.15
    e.smoothHillsStrength = rd.i32();
    e.worldReflections = rd.u8() != 0;  // 1.16
    e.spriteLight = rd.u8() != 0;  // 1.17
    e.spriteLightStrength = rd.i32();
    e.seasons = rd.u8() != 0;  // 1.20
    e.rainWet = rd.u8() != 0;
    e.nightWindows = rd.u8() != 0;  // 1.21
    e.sharedWind = rd.u8() != 0;  // 1.22
    e.litDust = rd.u8() != 0;  // 1.23
    // 2.4: the parts of the effects, in Remote::setEffects's order
    e.waterFoam = rd.u8() != 0;
    e.waterGlints = rd.u8() != 0;
    e.caustics = rd.u8() != 0;
    e.waterfalls = rd.u8() != 0;
    e.stepDust = rd.u8() != 0;
    e.seasonSnow = rd.u8() != 0;
    e.seasonGrass = rd.u8() != 0;
    e.pollen = rd.u8() != 0;
    e.indoorDust = rd.u8() != 0;
    e.rainSplashes = rd.u8() != 0;
    e.overcast = rd.u8() != 0;  // 3.0.29-beta.18
    e.thinDungeonFog = rd.u8() != 0;
    e.desertHeat = rd.u8() != 0;
    e.skyRays = rd.u8() != 0;
    e.treeSeasons = rd.u8() != 0;
    e.dragonflies = rd.u8() != 0;
    e.nightFireflies = rd.u8() != 0;  // 2.6.11
    e.season = rd.u8();               // 2.6.22
    e.weatherKind = rd.u8();          // 2.6.22
    e.moonLight = rd.u8() != 0;       // 2.7.18
    e.moonStrength = rd.i32();
    e.firefliesLight = rd.u8() != 0;
    e.moonBeams = rd.u8() != 0;  // 2.7.20
    e.lightOrbs = rd.u8() != 0;  // 2.7.25
    e.portalNew = rd.u8() != 0;  // 2.7.48
    e.ownGround = rd.u8() != 0;  // 3.0.4-beta.10
    e.ownFarModels = rd.u8() != 0;  // 3.0.4-beta.14
    e.grassThin = rd.u8() != 0;  // 3.0.4-beta.35
    e.mapGlowOrbs = rd.u8() != 0;  // 3.0.7-beta.1
    e.fireflyDots = rd.u8() != 0;  // 3.0.7-beta.3
    e.shaftsLamps = rd.u8() != 0;  // 3.0.7-beta.5
    e.torchShadows = rd.u8() != 0;  // 3.0.16-beta.16
    e.torchShadowsStrength = rd.i32();
    e.bodyStamp = rd.u8() != 0;  // 3.0.16-beta.25
    e.sharpSprites = rd.u8() != 0;  // 3.0.16-beta.29
    e.hallucinationWave = rd.u8() != 0;  // 3.0.16-beta.37
    e.hallucinatingNow = rd.u8() != 0;
    e.torchLeafLight = rd.u8() != 0;  // 3.0.16-beta.30
    e.caveVault = rd.u8() != 0;       // 3.0.19-beta.32
    e.grass3d = rd.u8() != 0;         // 3.0.19-beta.33
    e.weather3d = rd.u8() != 0;       // 3.0.19-beta.40
    e.ownGroundCard = rd.u8() != 0;   // 3.0.20-beta.23
    e.leavesCard = rd.u8() != 0;      // 3.0.20-beta.34
    e.skyStars = rd.u8() != 0;        // 3.0.20-beta.49
    e.skyMoon = rd.u8() != 0;
    e.skyDawn = rd.u8() != 0;
    e.sunShadows3d = rd.u8() != 0;    // 3.0.20-beta.50
    e.denseCrowns = rd.u8() != 0;     // 3.0.20-beta.51
    e.ceiling3d = rd.u8() != 0;       // 3.0.20-beta.52
    e.vaultRock = rd.u8() != 0;       // 3.0.20-beta.54
    e.closeGaps = rd.u8() != 0;       // 3.0.20-beta.56
    e.oneRoom3d = rd.u8() != 0;       // 3.0.20-beta.57
    e.nearFade3d = rd.u8() != 0;      // 3.0.20-beta.70
    e.roomWalls3d = rd.u8() != 0;     // 3.0.20-beta.71
    e.skyRanges = rd.u8() != 0;       // 3.0.20-beta.72
    e.crownVolume = rd.u8() != 0;     // 3.0.20-beta.73
    e.skyPanorama = rd.u8() != 0;     // 3.0.22-beta.11
    e.sandstorm = rd.u8() != 0;       // 3.0.22-beta.23
    e.seasonFade = rd.i32();          // 3.0.22-beta.24
    e.held = rd.left() >= 1 && rd.u8() != 0;  // 3.0.22-beta.30: Pause's
    if (rd.left() >= 3) {  // 3.0.24-beta.11
        e.caveRift = rd.u8() != 0;
        e.caveCrystals = rd.u8() != 0;
        e.caveGrotto = rd.u8() != 0;
    }
    if (rd.left() >= 1) e.lean = rd.u8() != 0;  // 3.0.24-beta.43
    if (rd.left() >= 4) e.farLandmarks = rd.i32();  // 3.0.24-beta.58: [view3d] far_landmarks
    if (rd.left() >= 1) e.nearMaps = rd.u8() != 0;  // 3.0.24-beta.62: [view3d] near_maps
    // 3.0.24-beta.96: every switch and number of the schema, in its order (writeEffects'); a driver without them sent
    // none - the rest as it was
    size_t tail = 0;
    for (const settings::IniSetting& s : settings::iniSettings()) tail += (s.flag ? 1u : 0u) + (s.number ? 4u : 0u);
    if (rd.ok() && rd.left() >= tail)
        for (const settings::IniSetting& s : settings::iniSettings()) {
            if (s.flag) e.*s.flag = rd.u8() != 0;
            if (s.number) e.*s.number = rd.i32();
        }
    if (rd.ok() && rd.left() >= 1) e.holiday = rd.u8();  // 3.0.25-beta.9: the holiday's choice
    if (rd.ok() && rd.left() >= 1) e.seasonRoadSnow = rd.u8();  // 3.0.25-beta.37: the roads' snow's kind
    if (rd.ok() && rd.left() >= 4) e.sleighShift = rd.i32();    // 3.0.25-beta.48: Ctrl+Shift+S's
    return rd.ok();
}

void writeMapWarps(WireWriter& w, const std::string& map, const std::vector<std::pair<int, int>>& warps) {
    w.str(map);
    w.u32(uint32_t(warps.size()));
    for (const std::pair<int, int>& c : warps) {
        w.i32(c.first);
        w.i32(c.second);
    }
}

bool readMapWarps(WireReader& rd, std::string& map, std::vector<std::pair<int, int>>& warps) {
    warps.clear();
    map = rd.str();
    const uint32_t count = rd.u32();
    for (uint32_t i = 0; i < count && rd.ok(); ++i) {
        const int x = rd.i32(), y = rd.i32();
        if (rd.ok() && int(warps.size()) < kMostWarps) warps.emplace_back(x, y);
    }
    return rd.ok();
}

}  // namespace uagfx::bridge
