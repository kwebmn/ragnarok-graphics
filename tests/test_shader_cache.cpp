#include <cstdint>
#include <string>
#include <vector>

#include "core/shader_cache.hpp"
#include "core/shader_variants.hpp"
#include "test.hpp"

using namespace uagfx;
using shader_cache::Shader;

namespace {

std::vector<Shader> twoShaders(uint64_t key = 7) {
    return {{"draw_ps", "ps_5_0", {0x44, 0x58, 0x42, 0x43, 1, 2, 3, 4, 5}, key},
            {"present_vs", "vs_5_0", {9, 8, 7}, key}};
}

bool same(const std::vector<Shader>& a, const std::vector<Shader>& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (a[i].entry != b[i].entry || a[i].profile != b[i].profile || a[i].code != b[i].code || a[i].key != b[i].key)
            return false;
    return true;
}

}  // namespace

TEST(shader_cache_gives_back_the_code_it_kept) {
    // 0.39.5: the code of each entry point and profile, as it was kept; 3.0.27-beta.77: and what it was made from
    std::vector<Shader> all = twoShaders(shader_cache::keyOf("float4 main() : SV_Target { return 1; }"));
    all[1].key = 0x0123456789abcdefull;  // its own
    const std::vector<uint8_t> file = shader_cache::pack(all);
    CHECK(!file.empty());
    CHECK(same(shader_cache::unpack(file), all));
    CHECK(shader_cache::unpack(shader_cache::pack({})).empty());  // nothing kept: nothing given
}

TEST(shader_cache_knows_the_source_it_was_made_for) {
    // Another version's shaders (another source) are compiled anew: those of this one's key only.
    const uint64_t a = shader_cache::keyOf("float4 main() : SV_Target { return 1; }");
    const uint64_t b = shader_cache::keyOf("float4 main() : SV_Target { return 0; }");
    CHECK(a != b);
    CHECK(a == shader_cache::keyOf("float4 main() : SV_Target { return 1; }"));
    std::vector<Shader> all = twoShaders(a);
    all.push_back({"clear_ps", "ps_5_0", {5}, b});
    CHECK(shader_cache::ofKey(twoShaders(a), b).empty());
    CHECK(same(shader_cache::ofKey(all, a), twoShaders(a)));
    const std::vector<Shader> other = shader_cache::ofKey(all, b);
    CHECK_EQ(other.size(), size_t(1));
    if (other.size() == 1) CHECK(other[0].entry == "clear_ps");
}

TEST(shader_cache_uses_nothing_of_a_damaged_file) {
    // A file cut short (the game closed while it was written) or with a byte changed gives nothing - never a part.
    const std::vector<uint8_t> file = shader_cache::pack(twoShaders());
    for (size_t n = 0; n < file.size(); ++n) {
        const std::vector<uint8_t> cut(file.begin(), file.begin() + long(n));
        CHECK(shader_cache::unpack(cut).empty());
    }
    for (size_t i = 0; i < file.size(); ++i) {
        std::vector<uint8_t> changed = file;
        changed[i] ^= 0x20;
        CHECK(shader_cache::unpack(changed).empty());
    }
    std::vector<uint8_t> longer = file;
    longer.push_back(0);  // something after the end: not this file
    CHECK(shader_cache::unpack(longer).empty());
    CHECK(shader_cache::unpack({}).empty());
}

TEST(shader_cache_believes_no_count_its_shaders_do_not_bear_out) {
    // a whole file whose count tells more shaders than there is room for, or fewer than there are: nothing of it
    const auto summed = [](std::vector<uint8_t> f) {
        uint64_t h = 0xcbf29ce484222325ull;  // the file's own sum at its end
        for (size_t i = 0; i + 8 < f.size(); ++i) h = (h ^ f[i]) * 0x100000001b3ull;
        for (int i = 0; i < 8; ++i) f[f.size() - 8 + size_t(i)] = uint8_t(h >> (8 * i));
        return f;
    };
    const auto sealed = [&](std::vector<uint8_t> f, uint8_t count, uint8_t high) {
        f[8] = count;
        f[11] = high;
        return summed(std::move(f));
    };
    const std::vector<uint8_t> file = shader_cache::pack(twoShaders());
    CHECK(same(shader_cache::unpack(sealed(file, 2, 0)), twoShaders()));
    CHECK(shader_cache::unpack(sealed(file, 1, 0)).empty());
    CHECK(shader_cache::unpack(sealed(file, 3, 0)).empty());
    CHECK(shader_cache::unpack(sealed(file, 2, 0xff)).empty());  // no memory asked for four thousand million
    // whole in itself, but the versions' before .77: their files have no keys of the shaders
    std::vector<uint8_t> older = file;
    older[4] = 1;
    CHECK(shader_cache::unpack(summed(older)).empty());
    // whole in itself, and its last shader's code goes on past the file's end
    std::vector<uint8_t> endless = file;
    const size_t length = endless.size() - 8 - twoShaders()[1].code.size() - 4;
    CHECK_EQ(int(endless[length]), 3);
    endless[length + 1] = 0x40;
    CHECK(shader_cache::unpack(summed(endless)).empty());
}

// 3.0.27-beta.77 (F182): the draw shaders made for one state of the game's draws were lost at every update that
// changed any shader at all (a player has 1-147 of them), though the draw shaders they are made from had not changed
// once from 3.0.26 to .76 - each kept as long as its own draw shader comes out the same
TEST(shader_cache_a_states_key_follows_its_draw_shader_not_the_whole_text) {
    const std::string fixed = "#ifdef UAGFX_FIXED\nstatic const uint fixedFog = UAGFX_FOG;\n#endif\n";
    const std::string source = fixed +
                               "float4 draw_ps() : SV_Target { return 1; }\n"
                               "float4 sky_ps() : SV_Target { return 0; }\n#ifdef OTHER\n#endif\n";
    const std::vector<uint8_t> base = {1, 2, 3, 4};
    const uint64_t key = shader_cache::keyOfState(base, source);
    CHECK(key != 0);
    // the sky's shader changed: the draw shader's code is the same, so is the state's
    std::string sky = source;
    sky.replace(sky.find("return 0"), 8, "return 5");
    CHECK(shader_cache::keyOf(sky) != shader_cache::keyOf(source));
    CHECK_EQ(shader_cache::keyOfState(base, sky), key);
    // its draw shader's code another: another
    CHECK(shader_cache::keyOfState({1, 2, 3, 5}, source) != key);
    // the part of the text only a state's shader has (its values put in): another
    std::string put = source;
    put.replace(put.find("UAGFX_FOG"), 9, "UAGFX_KEY");
    CHECK(shader_cache::keyOfState(base, put) != key);
    // and wherever else the text asks for it, not only at its first place
    const std::string more = source + "#ifndef UAGFX_FIXED\nfloat4 a() { return 1; }\n#endif\n";
    std::string moreOther = more;
    moreOther.replace(moreOther.find("a() { return 1"), 14, "a() { return 2");
    CHECK(shader_cache::keyOfState(base, more) != key);
    CHECK(shader_cache::keyOfState(base, moreOther) != shader_cache::keyOfState(base, more));
    std::string morePut = more;  // its first place changed, the second as it was
    morePut.replace(morePut.find("UAGFX_FOG"), 9, "UAGFX_KEY");
    CHECK(shader_cache::keyOfState(base, morePut) != shader_cache::keyOfState(base, more));
    CHECK(shader_cache::keyOfState(base, "#ifdef UAGFX_FIXED with no end") != 0);
    CHECK_EQ(shader_cache::keyOfState({}, source), uint64_t(0));  // its draw shader did not compile: none
}

TEST(shader_cache_keeps_the_states_whose_draw_shader_is_the_same) {
    using namespace shader_variants;
    const uint32_t s0[2] = {4, 2}, s1[2] = {1, 0};
    const Key lean = keyOf(Base::Lean, s0, s1, 7, 1, 0, 0), glow = keyOf(Base::Glow, s0, s1, 7, 1, 0, 0),
              full = keyOf(Base::Full, s0, s1, 7, 1, 0, 0);
    BaseKeys now;
    now.of[int(Base::Full)] = 11;
    now.of[int(Base::Lean)] = 12;
    now.of[int(Base::Glow)] = 13;  // the glowing lean one did not compile: 0
    const std::vector<Shader> kept = {{"draw_ps", "ps_5_0", {9}, 11},         // no state's
                                      {nameOf(lean), "ps_5_0", {1}, 12},      // good
                                      {nameOf(glow), "ps_5_0", {2}, 12},      // another draw shader's key
                                      {nameOf(full), "ps_4_0", {3}, 11},      // another shader model's
                                      {nameOf(full), "ps_5_0", {4}, 11},      // good
                                      {nameOf(full), "ps_5_0", {5}, 11}};     // twice: the first
    const std::vector<State> good = stillGood(kept, "ps_5_0", now);
    CHECK_EQ(good.size(), size_t(2));
    if (good.size() == 2) {
        CHECK(good[0].key == lean && good[0].shader.code == std::vector<uint8_t>{1});
        CHECK(good[1].key == full && good[1].shader.code == std::vector<uint8_t>{4});
    }
    const Key dark = keyOf(Base::GlowLean, s0, s1, 7, 1, 0, 0);
    CHECK(stillGood({{nameOf(dark), "ps_5_0", {6}, 0}}, "ps_5_0", now).empty());  // 0 is no key
}

TEST(shader_cache_keeps_no_more_states_than_a_few_hundred_the_newest_first) {
    // They outlive the updates now: a value that changes with every draw must not fill the file for good
    using namespace shader_variants;
    const uint32_t s0[2] = {4, 2}, s1[2] = {1, 0};
    BaseKeys now;
    now.of[int(Base::Lean)] = 12;
    std::vector<Shader> kept;
    for (uint32_t ref = 0; ref < kMostKept + 5; ++ref)
        kept.push_back({nameOf(keyOf(Base::Lean, s0, s1, ref, 1, 0, 0)), "ps_5_0", {1}, 12});
    const std::vector<State> good = stillGood(kept, "ps_5_0", now);
    CHECK_EQ(good.size(), kMostKept);
    if (good.size() == kMostKept) {  // the last made, in the file's order
        CHECK_EQ(good.front().key.alphaTest, 5u);
        CHECK_EQ(good.back().key.alphaTest, uint32_t(kMostKept + 4));
    }
}

TEST(shader_cache_writes_its_file_only_when_it_is_another) {
    const std::vector<uint8_t> file = shader_cache::pack(twoShaders());
    CHECK(shader_cache::toWrite(file, twoShaders()).empty());                   // as it is
    CHECK(shader_cache::toWrite(file, twoShaders(8)) == shader_cache::pack(twoShaders(8)));  // another source's
    CHECK(shader_cache::toWrite({}, twoShaders()) == file);                     // none yet
    CHECK(shader_cache::toWrite({}, {}).empty());                               // none, and nothing to keep
    CHECK(shader_cache::toWrite(file, {}) == shader_cache::pack({}));           // an old file, all of it out of date
}

TEST(shader_cache_keeps_whether_a_shader_lost_its_newest_features) {
    // 2.2.2: a shader compiled with UAGFX_SAFE is kept so - the next starts know it too (the statistics count them)
    const uagfx::shader_cache::Shader plain{"draw_ps", uagfx::shader_cache::profileOf("ps_5_0", false), {1}};
    const uagfx::shader_cache::Shader safe{"draw_ps", uagfx::shader_cache::profileOf("ps_5_0", true), {2}};
    bool lost = true;
    CHECK(uagfx::shader_cache::matches(plain, "draw_ps", "ps_5_0", lost) && !lost);
    CHECK(uagfx::shader_cache::matches(safe, "draw_ps", "ps_5_0", lost) && lost);
    CHECK(!uagfx::shader_cache::matches(safe, "draw_ps", "vs_5_0", lost));
    CHECK(!uagfx::shader_cache::matches(plain, "glow_ps", "ps_5_0", lost));
}

// 3.0.24-beta.36 (the laptop's run, AMD Radeon 610M): the 64-bit renderer compiled its 84 shaders past the 90 s the
// game waits for it, was ended, kept nothing and began again at each start - the code of the other renderer's file
// (the game's own process: shaders-32.bin; the same source and key) taken too, its own first; and a start cut short
// keeps what it made (this start's first, then the last file's that it did not reach)
TEST(shader_cache_merged_takes_the_first_then_the_rest) {
    const std::vector<Shader> own = {{"draw_ps", "ps_5_0", {1}}, {"ray_glow_ps", "ps_5_0+safe", {2}}};
    const std::vector<Shader> other = {
        {"draw_ps", "ps_5_0", {9}}, {"ray_glow_ps", "ps_5_0", {8}}, {"taa_ps", "ps_5_0", {3}},
        {"draw_vs", "vs_5_0", {4}}};
    const std::vector<Shader> m = shader_cache::merged(own, other);
    CHECK_EQ(m.size(), size_t(4));
    if (m.size() == 4) {
        CHECK(m[0].entry == "draw_ps" && m[0].code == std::vector<uint8_t>{1});
        CHECK(m[1].entry == "ray_glow_ps" && m[1].code == std::vector<uint8_t>{2});  // its own, though "+safe"
        CHECK(m[2].entry == "taa_ps" && m[3].entry == "draw_vs");                   // the rest in their order
    }
    CHECK_EQ(shader_cache::merged({}, other).size(), size_t(4));
    CHECK_EQ(shader_cache::merged(own, {}).size(), size_t(2));
    // an entry kept for two profiles is two shaders
    const std::vector<Shader> two = shader_cache::merged({{"x", "vs_5_0", {1}}}, {{"x", "ps_5_0", {2}}});
    CHECK_EQ(two.size(), size_t(2));
    // written and read back whole
    CHECK_EQ(shader_cache::unpack(shader_cache::pack(m)).size(), size_t(4));
}
