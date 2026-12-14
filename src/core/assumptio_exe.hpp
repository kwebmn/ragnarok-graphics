#pragma once
#include <cstddef>
#include <cstdint>

namespace uagfx::assumptio_exe {

// 3.0.26-beta.24 (the owner 14.12: «когда делаю обкаст в пронтере через блесинг мастера то асумтио не видно»; the
// MCP check 14.12 19:05 on prontera 191,180: the Blessing Master's Assumptio - its icon in the column, no glow; the
// GM's cast on the same spot a moment later - the glow). uaRO.exe draws Assumptio's glow (the actor's body and head
// again, larger, added as light - FUN_00545b40) while the actor carries the effect kGlow. The skill's cast (0x011A,
// FUN_0058ba60 case 0x169) puts that effect on its target with no look at one there before (kCastCall); the status
// (0x0196 type 110 -> the actor's message 0x6E, its state block at kStateBlock) takes every kGlow off the actor - as
// it comes on and as it goes off. uAthena's own cast sends the status first (skill.c clif_skill_nodamage(...,
// sc_start(...))): the cast's glow comes after and stays. The Blessing Master (npc/custom/plague/buffer.txt:
// skilleffect 361, then sc_start SC_ASSUMPTIO) sends the cast first: the status coming on takes its glow at once,
// the icon alone left. [effects] fix_assumptio_glow: the cast puts the glow on only where none is, the status coming
// on keeps it; going off takes it as the game does.
constexpr uint32_t kGlow = 0x177;           // the effect: Assumptio's glow on its actor
constexpr uint32_t kHasEffect = 0x549AE0;   // thiscall (actor, effect) -> whether it carries one; ret 4
constexpr uint32_t kPutEffect = 0x549180;   // thiscall (actor, effect, 3 floats, int) -> puts one on; ret 0x14
constexpr uint32_t kCastCall = 0x58DC79;    // FUN_0058ba60 (0x011A), skill 361: call kPutEffect with kGlow
constexpr uint32_t kRelaunchCall = 0x5B93C0;  // FUN_005b8e70 (the own character's statuses' looks again at a map's
                                              // start): call kPutEffect with kGlow for the status 110
constexpr uint32_t kStateBlock = 0x55050E;  // the actor's message 0x6E, state 110: push kGlow, the removal's start
constexpr uint32_t kStateLoop = 0x550513;   // its next instruction (mov ecx, esi)
constexpr uint32_t kStateDone = 0x550546;   // the message's end: fs:[0] back, its registers, ret 0x14
constexpr uint8_t kStateOnAt = 0x14;        // [ebp+0x14]: the state on (not 0) or off (0)

extern const uint8_t kCastOriginal[5];        // this build's bytes at kCastCall
extern const uint8_t kRelaunchOriginal[5];    // at kRelaunchCall
extern const uint8_t kStateOriginal[20];      // at kStateBlock: push, mov, call kHasEffect, test, je
extern const uint8_t kStateDoneOriginal[19];  // at kStateDone

constexpr size_t kCastGuardSize = 42;
constexpr size_t kStateGuardSize = 54;
struct CastGuard {
    uint8_t code[kCastGuardSize];
};
struct StateGuard {
    uint8_t code[kStateGuardSize];
};

// The cast's guard where it lands (`at`), called in place of kPutEffect with its arguments: the byte at `on` 0, or
// no actor (ecx 0) - the game's own (jmp kPutEffect); else the actor carrying the effect already - the dword at `skipped` counted up
// and nothing put on (ret 0x14, as kPutEffect leaves the stack); none - jmp kPutEffect.
CastGuard castGuard(uint32_t at, uint32_t on, uint32_t skipped);
// The state block's guard where it lands, jumped to from kStateBlock (esi the actor, ebp the message's frame): the
// byte at `on` 0, or the state going off - the game's own (push kGlow, jmp kStateLoop); coming on - nothing taken
// off (the dword at `kept` counted up when a glow is there), eax 0 as the game's leaves it, jmp kStateDone.
StateGuard stateGuard(uint32_t at, uint32_t on, uint32_t kept);
// E8 (call) and E9 (jmp) from `site` to `target`
void callTo(uint32_t site, uint32_t target, uint8_t out[5]);
void jumpTo(uint32_t site, uint32_t target, uint8_t out[5]);

// What the actor's glows come to after the server's packets in order (the game's way, or with the fix) - the guards'
// rule in words, for the tests.
enum class Packet { Cast, StateOn, StateOff };
int glowsAfter(const Packet* packets, size_t count, bool fix);

}  // namespace uagfx::assumptio_exe
