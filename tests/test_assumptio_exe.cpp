#include <cstdint>
#include <cstring>

#include "core/assumptio_exe.hpp"
#include "core/config.hpp"
#include "test.hpp"

using namespace uagfx;
using P = assumptio_exe::Packet;

namespace {

uint32_t target(uint32_t at, size_t i, const uint8_t* code) {  // where the E8/E9 at code[i] goes, the code at `at`
    int32_t rel = 0;
    std::memcpy(&rel, code + i + 1, 4);
    return uint32_t(int32_t(at + uint32_t(i) + 5) + rel);
}
uint32_t abs32(const uint8_t* code, size_t i) {
    uint32_t v = 0;
    std::memcpy(&v, code + i, 4);
    return v;
}
size_t shortJump(size_t i, const uint8_t* code) { return i + 2 + size_t(int8_t(code[i + 1])); }

}  // namespace

// 3.0.26-beta.24 (the owner 14.12: «когда делаю обкаст в пронтере через блесинг мастера то асумтио не видно»; the MCP
// check 14.12 19:05, prontera 191,180: the Blessing Master's Assumptio - the icon, no glow; the GM's cast there - the
// glow): the game takes Assumptio's glow off as its status comes ON too, and the Blessing Master's cast comes before
// its status - the glow is gone at once. With the fix it stays; uAthena's own cast (status first) as before.
TEST(assumptio_glow_stays_after_a_buffer_npcs_order) {
    const P npc[] = {P::Cast, P::StateOn};  // skilleffect 361, then sc_start SC_ASSUMPTIO
    CHECK_EQ(assumptio_exe::glowsAfter(npc, 2, false), 0);  // the bug: the icon, no glow
    CHECK_EQ(assumptio_exe::glowsAfter(npc, 2, true), 1);
    const P cast[] = {P::StateOn, P::Cast};  // a priest's cast: clif_skill_nodamage(..., sc_start(...))
    CHECK_EQ(assumptio_exe::glowsAfter(cast, 2, false), 1);
    CHECK_EQ(assumptio_exe::glowsAfter(cast, 2, true), 1);
}

// one glow at most however the casts and the statuses come, none once the status goes off
TEST(assumptio_glow_one_at_most_and_gone_with_the_status) {
    const P recast[] = {P::StateOn, P::Cast, P::StateOn, P::Cast};  // cast again while it lasts
    CHECK_EQ(assumptio_exe::glowsAfter(recast, 4, false), 1);
    CHECK_EQ(assumptio_exe::glowsAfter(recast, 4, true), 1);
    const P rebuff[] = {P::Cast, P::StateOn, P::Cast, P::StateOn};  // the NPC again while it lasts
    CHECK_EQ(assumptio_exe::glowsAfter(rebuff, 4, true), 1);
    const P ends[] = {P::Cast, P::StateOn, P::StateOff};
    CHECK_EQ(assumptio_exe::glowsAfter(ends, 3, true), 0);
    const P castEnds[] = {P::StateOn, P::Cast, P::StateOff};
    CHECK_EQ(assumptio_exe::glowsAfter(castEnds, 3, true), 0);
    CHECK_EQ(assumptio_exe::glowsAfter(castEnds, 3, false), 0);
    const P castOnly[] = {P::Cast, P::Cast};  // a skilleffect alone, twice: the game's two, one with the fix
    CHECK_EQ(assumptio_exe::glowsAfter(castOnly, 2, false), 2);
    CHECK_EQ(assumptio_exe::glowsAfter(castOnly, 2, true), 1);
}

// the cast's guard, called in place of the game's putting on of an effect: the switch off - the game's; on - the
// actor's own glow looked for first, a second one not put on
TEST(assumptio_exe_the_cast_guard_puts_the_glow_only_where_none_is) {
    const uint32_t at = 0x10000000, on = 0x20000000, skipped = 0x20000010;
    const assumptio_exe::CastGuard g = assumptio_exe::castGuard(at, on, skipped);
    const uint8_t* c = g.code;
    CHECK(c[0] == 0x80 && c[1] == 0x3D && abs32(c, 2) == on && c[6] == 0x00);  // cmp byte [on], 0
    const size_t put = assumptio_exe::kCastGuardSize - 5;
    CHECK(c[7] == 0x74 && shortJump(7, c) == put);                          // je the game's own
    // no actor (ecx 0): the game's own as well - the guard never reads where the game would not
    CHECK(c[9] == 0x85 && c[10] == 0xC9 && c[11] == 0x74 && shortJump(11, c) == put);
    CHECK(c[13] == 0x51);                                                    // push ecx (the actor)
    CHECK(c[14] == 0xFF && c[15] == 0x74 && c[16] == 0x24 && c[17] == 0x08);  // push [esp+8] (the effect)
    CHECK(c[18] == 0xE8 && target(at, 18, c) == assumptio_exe::kHasEffect);  // call: carries one?
    CHECK(c[23] == 0x59 && c[24] == 0x85 && c[25] == 0xC0);                 // pop ecx; test eax, eax
    CHECK(c[26] == 0x74 && shortJump(26, c) == put);                         // none - the game's own
    CHECK(c[28] == 0xFF && c[29] == 0x05 && abs32(c, 30) == skipped);       // inc dword [skipped]
    CHECK(c[34] == 0xC2 && c[35] == 0x14 && c[36] == 0x00);                  // ret 0x14, as the game's callee
    CHECK(c[put] == 0xE9 && target(at, put, c) == assumptio_exe::kPutEffect);
    // the game's call there, now to the guard; the bytes it is made over call the game's own
    uint8_t call[5];
    assumptio_exe::callTo(assumptio_exe::kCastCall, at, call);
    CHECK(call[0] == 0xE8 && target(assumptio_exe::kCastCall, 0, call) == at);
    CHECK(assumptio_exe::kCastOriginal[0] == 0xE8 &&
          target(assumptio_exe::kCastCall, 0, assumptio_exe::kCastOriginal) == assumptio_exe::kPutEffect);
    // the same guard at the own character's relaunch of its statuses' looks (FUN_005b8e70, a map's start): it puts the
    // glow on with no look either
    CHECK(assumptio_exe::kRelaunchOriginal[0] == 0xE8 &&
          target(assumptio_exe::kRelaunchCall, 0, assumptio_exe::kRelaunchOriginal) == assumptio_exe::kPutEffect);
    CHECK(assumptio_exe::kRelaunchCall != assumptio_exe::kCastCall);
}

// the state block's guard: going off, or the switch off - the game's removal as it was; coming on - nothing taken off
TEST(assumptio_exe_the_state_guard_keeps_the_glow_as_the_status_comes_on) {
    const uint32_t at = 0x10000040, on = 0x20000000, kept = 0x20000014;
    const assumptio_exe::StateGuard g = assumptio_exe::stateGuard(at, on, kept);
    const uint8_t* c = g.code;
    const size_t game = assumptio_exe::kStateGuardSize - 10;  // push kGlow; jmp kStateLoop
    CHECK(c[0] == 0x80 && c[1] == 0x3D && abs32(c, 2) == on && c[6] == 0x00);
    CHECK(c[7] == 0x74 && shortJump(7, c) == game);
    CHECK(c[9] == 0x83 && c[10] == 0x7D && c[11] == assumptio_exe::kStateOnAt && c[12] == 0x00);  // cmp [ebp+0x14], 0
    CHECK(c[13] == 0x74 && shortJump(13, c) == game);                                            // off: the game's
    CHECK(c[15] == 0x68 && abs32(c, 16) == assumptio_exe::kGlow && c[20] == 0x8B && c[21] == 0xCE);  // push; mov ecx, esi
    CHECK(c[22] == 0xE8 && target(at, 22, c) == assumptio_exe::kHasEffect);
    CHECK(c[27] == 0x85 && c[28] == 0xC0 && c[29] == 0x74 && shortJump(29, c) == 37);  // none there: not counted
    CHECK(c[31] == 0xFF && c[32] == 0x05 && abs32(c, 33) == kept);                    // inc dword [kept]
    CHECK(c[37] == 0x31 && c[38] == 0xC0);                                            // xor eax, eax
    CHECK(c[39] == 0xE9 && target(at, 39, c) == assumptio_exe::kStateDone);
    CHECK(c[game] == 0x68 && abs32(c, game + 1) == assumptio_exe::kGlow);
    CHECK(c[game + 5] == 0xE9 && target(at, game + 5, c) == assumptio_exe::kStateLoop);
    // the jump over the block's first instruction (its 5 bytes, push kGlow), and the game's bytes it is made over
    uint8_t jump[5];
    assumptio_exe::jumpTo(assumptio_exe::kStateBlock, at, jump);
    CHECK(jump[0] == 0xE9 && target(assumptio_exe::kStateBlock, 0, jump) == at);
    const uint8_t* s = assumptio_exe::kStateOriginal;
    CHECK(s[0] == 0x68 && abs32(s, 1) == assumptio_exe::kGlow && s[5] == 0x8B && s[6] == 0xCE);
    CHECK(s[7] == 0xE8 && target(assumptio_exe::kStateBlock, 7, s) == assumptio_exe::kHasEffect);
    CHECK(assumptio_exe::kStateBlock + 5 == assumptio_exe::kStateLoop);
    const uint8_t* d = assumptio_exe::kStateDoneOriginal;  // mov ecx, [ebp-0xc] ... ret 0x14
    CHECK(d[0] == 0x8B && d[1] == 0x4D && d[16] == 0xC2 && d[17] == 0x14 && d[18] == 0x00);
}

// [effects] fix_assumptio_glow: on by default - it brings the game's own glow back (as fix_glow_square); off in the
// game's own set and by the file's 0
TEST(assumptio_glow_fix_is_a_game_fix_on_by_default) {
    CHECK(parseConfig("").effects.fixAssumptioGlow);
    CHECK(!parseConfig("[effects]\nfix_assumptio_glow = 0\n").effects.fixAssumptioGlow);
    CHECK(!effectsOff().fixAssumptioGlow);
}
