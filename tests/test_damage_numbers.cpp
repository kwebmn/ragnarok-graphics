// 3.0.27-beta.12 (RO Classic+ idea 15; the owner 16.12 «идеи хорошие, можно сделать все»): the damage numbers' own
// ways, each its own switch and the game's by default - big numbers short with a K drawn in the game's own digits'
// style ([interface] short_numbers), the game's own /miss ([interface] miss_hidden), their opacity ([interface]
// number_opacity) and their way ([interface] number_motion: up, side, scatter).
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#include "core/config.hpp"
#include "core/damage_numbers.hpp"
#include "core/live_config.hpp"
#include "core/settings/schema.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

void put16(std::vector<uint8_t>& b, uint32_t v) {
    b.push_back(uint8_t(v));
    b.push_back(uint8_t(v >> 8));
}
void put32(std::vector<uint8_t>& b, uint32_t v) {
    put16(b, v & 0xFFFF);
    put16(b, v >> 16);
}
uint16_t get16(const std::vector<uint8_t>& b, size_t at) { return uint16_t(b[at] | (b[at + 1] << 8)); }
uint32_t get32(const std::vector<uint8_t>& b, size_t at) { return get16(b, at) | (uint32_t(get16(b, at + 2)) << 16); }

constexpr uint8_t kOut = 252;
// The digits' fill by row, as uaRO's 숫자.spr has it (frame 4): darker at the strokes' top and bottom
uint8_t rowFill(int row) { return row == 2 || row == 10 ? 41 : (row >= 5 && row <= 7) ? 1 : 40; }

// A 10 x 13 digit-like frame: a 2-pixel stroke (columns 3-4 + the frame's number) rows 2-10, outlined
std::vector<uint8_t> digitFrame(int which) {
    std::vector<uint8_t> px(10 * 13, 0);
    const int c0 = 3 + which % 3;
    for (int r = 2; r <= 10; ++r) {
        px[size_t(r * 10 + c0)] = px[size_t(r * 10 + c0 + 1)] = rowFill(r);
        px[size_t(r * 10 + c0 - 1)] = px[size_t(r * 10 + c0 + 2)] = kOut;
    }
    for (int c = c0; c <= c0 + 1; ++c) px[size_t(10 + c)] = px[size_t(110 + c)] = kOut;
    return px;
}

std::vector<uint8_t> rle(const std::vector<uint8_t>& px) {
    std::vector<uint8_t> out;
    for (size_t i = 0; i < px.size();) {
        if (px[i]) {
            out.push_back(px[i++]);
            continue;
        }
        size_t n = 0;
        while (i < px.size() && !px[i] && n < 255) ++i, ++n;
        out.push_back(0);
        out.push_back(uint8_t(n));
    }
    return out;
}

std::vector<uint8_t> unrle(const uint8_t* p, size_t size) {
    std::vector<uint8_t> out;
    for (size_t i = 0; i < size; ++i) {
        if (p[i] == 0 && i + 1 < size) {
            out.insert(out.end(), p[i + 1], 0);
            ++i;
        } else {
            out.push_back(p[i]);
        }
    }
    return out;
}

// 숫자.spr as uaRO has it: SP 2.1, ten palette frames run-length coded, no RGBA frames, a 1024-byte palette last
std::vector<uint8_t> digitSprite(int frames = 10) {
    std::vector<uint8_t> b{'S', 'P', 0x01, 0x02};
    put16(b, uint32_t(frames));
    put16(b, 0);
    for (int i = 0; i < frames; ++i) {
        const std::vector<uint8_t> coded = rle(digitFrame(i));
        put16(b, 10);
        put16(b, 13);
        put16(b, uint32_t(coded.size()));
        b.insert(b.end(), coded.begin(), coded.end());
    }
    for (int i = 0; i < 256; ++i) put32(b, uint32_t(i * 0x010101));
    return b;
}

struct SprFrame {
    int w = 0, h = 0;
    std::vector<uint8_t> px;
};
// An independent reader of an SP 2.1 file's palette frames
std::vector<SprFrame> framesOf(const std::vector<uint8_t>& b) {
    std::vector<SprFrame> out;
    const int n = get16(b, 4);
    size_t p = 8;
    for (int i = 0; i < n; ++i) {
        SprFrame f;
        f.w = get16(b, p);
        f.h = get16(b, p + 2);
        const size_t size = get16(b, p + 4);
        f.px = unrle(b.data() + p + 6, size);
        p += 6 + size;
        out.push_back(f);
    }
    return out;
}

// 숫자.act as uaRO has it: AC 2.1, one action of ten motions - motion i one layer of frame i - and no events
std::vector<uint8_t> digitAct(uint16_t version = 0x201, int motions = 10) {
    std::vector<uint8_t> b{'A', 'C', uint8_t(version), uint8_t(version >> 8)};
    put16(b, 1);
    b.insert(b.end(), 10, 0);
    put32(b, uint32_t(motions));
    for (int m = 0; m < motions; ++m) {
        for (int i = 0; i < 8; ++i) put32(b, uint32_t(m * 100 + i));  // the two ranges
        put32(b, 1);
        put32(b, uint32_t(-2));  // x
        put32(b, 1);  // y
        put32(b, uint32_t(m));  // the frame
        put32(b, 0);  // mirror
        put32(b, 0xFFFFFFFFu);  // colour
        float one = 1.0f;
        uint32_t bits = 0;
        std::memcpy(&bits, &one, 4);
        put32(b, bits);  // x scale
        if (version >= 0x204) put32(b, bits);  // y scale
        put32(b, 0);  // angle
        put32(b, 0);  // kind
        if (version >= 0x205) put32(b, 10), put32(b, 13);  // width, height
        put32(b, uint32_t(-1));  // event
        if (version >= 0x203) put32(b, 0);  // attach points
    }
    put32(b, 1);  // events
    const char name[40] = "atk";
    b.insert(b.end(), name, name + 40);
    if (version >= 0x202) put32(b, 0x40800000);  // the action's delay, 4.0
    return b;
}

struct ActMotion {
    int frame = -1, x = 0, y = 0;
    uint32_t range0 = 0;
};
// An independent reader of an act's first action
std::vector<ActMotion> motionsOf(const std::vector<uint8_t>& b, size_t* end = nullptr) {
    const uint16_t version = get16(b, 2);
    size_t p = 16;
    const uint32_t n = get32(b, p);
    p += 4;
    std::vector<ActMotion> out;
    for (uint32_t m = 0; m < n; ++m) {
        ActMotion a;
        a.range0 = get32(b, p);
        p += 32;
        const uint32_t layers = get32(b, p);
        p += 4;
        for (uint32_t l = 0; l < layers; ++l) {
            if (l == 0) a.x = int(get32(b, p)), a.y = int(get32(b, p + 4)), a.frame = int(get32(b, p + 8));
            p += 16 + 16 + (version >= 0x204 ? 4 : 0) + (version >= 0x205 ? 8 : 0);
        }
        p += 4;
        if (version >= 0x203) p += 4 + 16 * get32(b, p);
        out.push_back(a);
    }
    if (end) *end = p;
    return out;
}

bool near(float a, float b, float e = 1e-3f) { return std::fabs(a - b) <= e; }
constexpr double kPi = 3.14159265358979323846;

}  // namespace

TEST(damage_numbers_short_from_ten_thousand_with_a_k) {
    using dmgnum::shorten;
    CHECK(!shorten(0).letter && shorten(0).shown == 0);
    CHECK(!shorten(9999).letter && shorten(9999).shown == 9999);
    CHECK(shorten(10000).letter && shorten(10000).shown == 10);
    CHECK(shorten(123456).letter && shorten(123456).shown == 123);
    CHECK(shorten(1234567).letter && shorten(1234567).shown == 1234);  // past the game's 999999
    CHECK(shorten(99999999999LL).shown == dmgnum::kMostShown);
    CHECK(!shorten(-5).letter && shorten(-5).shown == 0);
    CHECK_EQ(dmgnum::gameValue(dmgnum::Short{123, true}), 1230u);  // the ones' place the K's
    CHECK_EQ(dmgnum::gameValue(dmgnum::Short{9999, false}), 9999u);
    CHECK_EQ(dmgnum::digitCount(0), 1);
    CHECK_EQ(dmgnum::digitCount(9), 1);
    CHECK_EQ(dmgnum::digitCount(10), 2);
    CHECK_EQ(dmgnum::digitCount(99999), 5);
    CHECK_EQ(dmgnum::digitCount(100000), 6);
    CHECK_EQ(dmgnum::digitCount(5000000), 6);  // the game's 999999
    CHECK_EQ(dmgnum::digitCount(-1), 1);
    CHECK_EQ(dmgnum::digitCount(dmgnum::gameValue(shorten(99999999999LL))), 6);  // within the game's six
}

TEST(damage_numbers_the_k_joins_the_digits_sprite) {
    const std::vector<uint8_t> in = digitSprite();
    const std::vector<uint8_t> out = dmgnum::spriteWithLetter(in.data(), in.size());
    CHECK(!out.empty());
    if (out.empty()) return;
    CHECK_EQ(get16(out, 4), 11);  // a frame more
    CHECK_EQ(get16(out, 6), 0);
    const std::vector<SprFrame> before = framesOf(in), after = framesOf(out);
    CHECK_EQ(after.size(), size_t(11));
    for (size_t i = 0; i < 10 && i < after.size(); ++i) CHECK(after[i].px == before[i].px);
    CHECK(std::equal(in.end() - 1024, in.end(), out.end() - 1024));  // the palette as it was
    if (after.size() < 11) return;
    const SprFrame& k = after[10];
    CHECK(k.w == 10 && k.h == 13 && k.px.size() == size_t(130));
    if (k.px.size() != 130) return;
    // The K's fill: two pixels wide, the stem in columns 2-3, an arm to the top right and one to the bottom right;
    // its colours the digits' own by row, its outline theirs
    const char* const shape[13] = {"..........", "..OO..OO..", ".OFFOOFFO.", ".OFFOOFFO.", ".OFFOFFO..",
                                   ".OFFOFFO..", ".OFFFFO...", ".OFFOFFO..", ".OFFOFFO..", ".OFFOOFFO.",
                                   ".OFFOOFFO.", "..OO..OO..", ".........."};
    for (int r = 0; r < 13; ++r)
        for (int c = 0; c < 10; ++c) {
            const uint8_t want = shape[r][c] == 'F' ? rowFill(r) : shape[r][c] == 'O' ? kOut : 0;
            CHECK_EQ(int(k.px[size_t(r * 10 + c)]), int(want));
        }
}

TEST(damage_numbers_the_k_left_out_of_another_sprite) {
    std::vector<uint8_t> nine = digitSprite(9);  // not the digits' file
    CHECK(dmgnum::spriteWithLetter(nine.data(), nine.size()).empty());
    std::vector<uint8_t> raw = digitSprite();
    raw[2] = 0x00;  // SP 2.0: no run-length coding
    CHECK(dmgnum::spriteWithLetter(raw.data(), raw.size()).empty());
    std::vector<uint8_t> cut = digitSprite();
    cut.resize(cut.size() - 1100);  // ends before its palette
    CHECK(dmgnum::spriteWithLetter(cut.data(), cut.size()).empty());
    CHECK(dmgnum::spriteWithLetter(nullptr, 0).empty());
}

TEST(damage_numbers_the_k_joins_the_digits_act) {
    for (uint16_t version : {uint16_t(0x201), uint16_t(0x205)}) {
        const std::vector<uint8_t> in = digitAct(version);
        const std::vector<uint8_t> out = dmgnum::actWithLetter(in.data(), in.size());
        CHECK(!out.empty());
        if (out.empty()) continue;
        size_t inEnd = 0, outEnd = 0;
        const std::vector<ActMotion> before = motionsOf(in, &inEnd), after = motionsOf(out, &outEnd);
        CHECK_EQ(after.size(), size_t(dmgnum::kLetterMotion + 1));
        if (after.size() != size_t(dmgnum::kLetterMotion + 1)) continue;
        for (size_t m = 0; m < 10; ++m) CHECK(after[m].frame == int(m) && after[m].range0 == before[m].range0);
        const ActMotion& k = after[size_t(dmgnum::kLetterMotion)];
        CHECK_EQ(k.frame, dmgnum::kLetterMotion);  // the sprite's new frame
        CHECK(k.x == before[9].x && k.y == before[9].y && k.range0 == before[9].range0);  // placed as a digit
        CHECK(std::equal(in.begin() + long(inEnd), in.end(), out.begin() + long(outEnd), out.end()));  // events
        CHECK_EQ(out.size(), in.size() + (outEnd - inEnd));
    }
}

TEST(damage_numbers_the_k_left_out_of_another_act) {
    std::vector<uint8_t> eleven = digitAct(0x201, 11);
    CHECK(dmgnum::actWithLetter(eleven.data(), eleven.size()).empty());
    std::vector<uint8_t> old = digitAct(0x201);
    old[2] = 0x01;
    old[3] = 0x01;  // AC 1.1
    CHECK(dmgnum::actWithLetter(old.data(), old.size()).empty());
    std::vector<uint8_t> cut = digitAct(0x201);
    cut.resize(200);
    CHECK(dmgnum::actWithLetter(cut.data(), cut.size()).empty());
    std::vector<uint8_t> other = digitAct(0x201);
    {  // its last motion shows frame 3, not the 9: another act
        size_t p = 16 + 4;
        for (int m = 0; m < 9; ++m) p += 36 + 32 + 4;
        other[p + 36 + 8] = 3;
    }
    CHECK(dmgnum::actWithLetter(other.data(), other.size()).empty());
    std::vector<uint8_t> magic = digitAct(0x201);
    magic[0] = 'S';
    CHECK(dmgnum::actWithLetter(magic.data(), magic.size()).empty());
}

TEST(damage_numbers_the_digits_files_by_their_paths) {
    using dmgnum::DigitsFile;
    CHECK(dmgnum::digitsFileOf("data\\sprite\\\xC0\xCC\xC6\xD1\xC6\xAE\\\xBC\xFD\xC0\xDA.spr") == DigitsFile::Sprite);
    CHECK(dmgnum::digitsFileOf("DATA/SPRITE/\xC0\xCC\xC6\xD1\xC6\xAE/\xBC\xFD\xC0\xDA.ACT") == DigitsFile::Act);
    CHECK(dmgnum::digitsFileOf("data\\sprite\\\xC0\xCC\xC6\xD1\xC6\xAE\\msg.spr") == DigitsFile::None);
    CHECK(dmgnum::digitsFileOf("data\\sprite\\x\\\xBC\xFD\xC0\xDA.spr") == DigitsFile::None);  // not the effects'
    CHECK(dmgnum::digitsFileOf("data\\sprite\\\xC0\xCC\xC6\xD1\xC6\xAE\\a\xBC\xFD\xC0\xDA.spr") == DigitsFile::None);
    CHECK(dmgnum::digitsFileOf(nullptr) == DigitsFile::None);
}

TEST(damage_numbers_up_and_side_rise_without_the_fall) {
    const float y0 = -20.0f, game = 123.0f;
    using dmgnum::heightAt;
    CHECK(near(heightAt(NumberMotion::Up, y0, 0, game), y0 + 8));  // starts where the game's starts
    CHECK(near(heightAt(NumberMotion::Up, y0, dmgnum::kRiseFrames, game), y0 + 8 - dmgnum::kUpRise));
    CHECK(near(heightAt(NumberMotion::Up, y0, 200, game), y0 + 8 - dmgnum::kUpRise));  // stays at the top
    float last = heightAt(NumberMotion::Up, y0, 0, game);
    for (int f = 1; f <= 48; ++f) {  // up all the way, slowing
        const float y = heightAt(NumberMotion::Up, y0, float(f), game);
        CHECK(y < last);
        last = y;
    }
    // slowing: more than half the way up in the first half of the time
    CHECK(heightAt(NumberMotion::Up, y0, dmgnum::kRiseFrames / 2, game) < y0 + 8 - dmgnum::kUpRise / 2 - 4);
    CHECK(near(heightAt(NumberMotion::Side, y0, dmgnum::kRiseFrames, game), y0 + 8 - dmgnum::kSideRise));
    CHECK(dmgnum::kSideRise < dmgnum::kUpRise);
    CHECK(near(heightAt(NumberMotion::Game, y0, 30, game), game));  // the game's own
    CHECK(near(heightAt(NumberMotion::Scatter, y0, 30, game), game));
}

TEST(damage_numbers_scatter_each_number_its_own_way) {
    for (uint32_t n = 0; n < 1000; ++n) {
        const dmgnum::Way w = dmgnum::scatterWay(n, dmgnum::kHit);
        CHECK(near(std::hypot(w.x, w.z), 0.8f, 0.01f));  // the game's own speed to the side
        CHECK(std::fabs(w.x) >= 0.01f);  // never 0: the game takes that for a way not chosen
        const dmgnum::Way next = dmgnum::scatterWay(n + 1, dmgnum::kHit);
        const double turn = std::remainder(std::atan2(next.z, next.x) - std::atan2(w.z, w.x), 2 * kPi);
        CHECK(std::fabs(std::fabs(turn) - 2.39996) < 0.03);  // the golden angle on: never alike
    }
    const dmgnum::Way taken = dmgnum::scatterWay(3, dmgnum::kTaken);
    CHECK(near(std::hypot(taken.x, taken.z), 0.5f, 0.01f));  // as the game's for it
}

TEST(damage_numbers_which_kinds_move_and_their_opacity) {
    CHECK(dmgnum::moves(dmgnum::kHit) && dmgnum::moves(dmgnum::kTaken) && dmgnum::moves(dmgnum::kOther));
    CHECK(!dmgnum::moves(dmgnum::kCritical));  // rises straight with its star, as the game's
    CHECK(!dmgnum::moves(0x72) && !dmgnum::moves(0));
    CHECK_EQ(int(dmgnum::alphaAt(255, 100)), 255);
    CHECK_EQ(int(dmgnum::alphaAt(255, 50)), 128);
    CHECK_EQ(int(dmgnum::alphaAt(200, 30)), 60);
    CHECK_EQ(int(dmgnum::alphaAt(200, 150)), 200);
    CHECK_EQ(int(dmgnum::alphaAt(200, -5)), 0);
}

TEST(damage_numbers_switches_off_by_default_at_once) {
    const uagfx::Config d = uagfx::parseConfig("");
    CHECK(!d.shortNumbers && !d.missHidden && d.numberOpacity == 100 && d.numberMotion == NumberMotion::Game);
    const uagfx::Config on = uagfx::parseConfig(
        "[interface]\nshort_numbers = 1\nmiss_hidden = 1\nnumber_opacity = 60\nnumber_motion = scatter\n");
    CHECK(on.shortNumbers && on.missHidden && on.numberOpacity == 60 && on.numberMotion == NumberMotion::Scatter);
    CHECK(uagfx::parseConfig("[interface]\nnumber_opacity = 5\n").numberOpacity == 30);  // never unseen
    CHECK(uagfx::parseConfig("[interface]\nnumber_motion = up\n").numberMotion == NumberMotion::Up);
    CHECK(uagfx::parseConfig("[interface]\nnumber_motion = side\n").numberMotion == NumberMotion::Side);
    CHECK(uagfx::parseConfig("[interface]\nnumber_motion = sideways\n").numberMotion == NumberMotion::Game);
    const LiveUpdate u = liveUpdate(d, on);
    CHECK_EQ(u.applied.size(), size_t(4));
    for (const char* key : {"interface.short_numbers", "interface.miss_hidden", "interface.number_opacity",
                            "interface.number_motion"}) {
        CHECK(appliesNow(key));
        const settings::IniSetting* row = settings::findSetting(key);
        CHECK(row && row->page == settings::Page::Interface);
    }
    CHECK_EQ(std::string(numberMotionToken(NumberMotion::Scatter)), std::string("scatter"));
    const uagfx::Config classic = classicLook(on);
    CHECK(!classic.shortNumbers && !classic.missHidden && classic.numberOpacity == 100 &&
          classic.numberMotion == NumberMotion::Game);
}
