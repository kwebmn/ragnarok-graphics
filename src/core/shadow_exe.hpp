#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace uagfx::shadow_exe {

// 3.0.4-beta.9 (R-VBDSCP: an access violation at uaRO.exe+0x147bce two seconds into moscovia): FUN_00547b80 draws a
// character's shadow (shadow.spr under its feet) and asks for the game mode first - GetGameMode 0x4f6ad0 on the
// mode manager 0x74b578, its world at +0xc4 - but while a map loads there is no game mode yet: 0, and +0xc4 of it
// faults. Its call at kCall goes to a guard instead: the mode as before, and none - the function's own way out
// (kWayOut: pop edi, esi, ebx, its frame, ret 8), the same its checks of a zero size take; that frame has no shadow.
constexpr uint32_t kAt = 0x547BC1;    // mov ecx, 0x74b578
constexpr uint32_t kCall = 0x547BC6;  // call 0x4f6ad0
constexpr uint32_t kGetGameMode = 0x4F6AD0;
constexpr uint32_t kWayOut = 0x547E0E;
constexpr size_t kOriginalSize = 10;
extern const uint8_t kOriginal[kOriginalSize];  // mov ecx, 0x74b578; call 0x4f6ad0 - this build's bytes at kAt
constexpr size_t kWayOutSize = 9;
extern const uint8_t kWayOutCode[kWayOutSize];  // pop edi; pop esi; pop ebx; mov esp, ebp; pop ebp; ret 8

constexpr size_t kGuardSize = 19;
struct Guard {
    uint8_t code[kGuardSize];
};
// The guard's code where it lands (`at`): mov eax, GetGameMode; call eax; test eax, eax; jnz ret; mov dword [esp],
// kWayOut; ret - ECX is the caller's
Guard guard(uint32_t at);
// The game's call at kCall, to the guard at `at`
void callTo(uint32_t at, uint8_t out[5]);

// 3.0.24-beta.31 (R-MD8VTF: uaRO.exe+0x146de5 on malangdo; R-VWW92M: uaRO.exe+0xe0005 on malangdo - each a read of
// +0xc4 of no game mode while a map changes, the shadow's kind of fault): the game's places that ask the mode manager
// for the game mode and use it at once, each guarded as the shadow is - the mode as before, none: the place's own way
// on. `check` - the game's own bytes at checkAt that prove the way on (the function's end, or the skip it jumps to)
struct Site {
    uint32_t at;       // mov ecx, 0x74b578 (its call 0x4f6ad0 at at + 5)
    uint32_t wayOut;   // where the game goes on with no game mode
    uint32_t checkAt;  // where the proof stands
    uint8_t check[9];
    uint8_t checkSize;
    const char* what;  // the log's words
};
constexpr size_t kSiteCount = 4;
extern const Site kSites[kSiteCount];
std::array<uint8_t, 10> originalAt(uint32_t at);  // mov ecx, 0x74b578; call 0x4f6ad0 - as this build has it at `at`
Guard guardFor(uint32_t wayOut);                   // the guard with that way on (guard(): the shadow's)
void callFrom(uint32_t call, uint32_t to, uint8_t out[5]);  // a call at `call` to `to`

// 3.0.24-beta.152 (R-SF57VE: uaRO.exe+0x145ab0 on malangdo, the fourth place): why none is not known - the mode manager
// sets its game mode (+4) and kind (+0x58) only around a mode's run (FUN_004f6ae0), yet the places met none inside
// CGameMode's own frame. Each guard, with none, first tells the driver its place: `note` - void __stdcall (uint32_t
// place) - gets it with the game's registers kept (pushad/popad), then the guard goes the place's way on as before
constexpr size_t kNotingGuardSize = 30;
struct NotingGuard {
    uint8_t code[kNotingGuardSize];
};
NotingGuard guardNoting(uint32_t wayOut, uint8_t place, uint32_t note);
// 3.0.27-beta.65 (R-3CEZMV: uaRO.exe+0x147c95 in the first frame on a map; a client with GRFs of its own): the same
// function takes the first picture of shadow.spr with no look whether it has one - «mov eax, [edx+ebx+0x514]» (EBX the
// sprite, EDX sixteen times the clip's kind), then «mov edx, [eax]». Its seven bytes go to a guard instead: the
// pictures as before; none - the one value on the FPU taken off, `note` (void __stdcall (uint32_t sprite)) told, and
// the function's own way out: that character has no shadow
constexpr uint32_t kFramesAt = 0x547C8B;
constexpr size_t kFramesSize = 7;
constexpr size_t kFramesProofSize = 12;
extern const uint8_t kFramesCode[kFramesProofSize];  // this build's bytes there, as far as «mov edx, [eax]»
constexpr size_t kFramesGuardSize = 37;
struct FramesGuard {
    uint8_t code[kFramesGuardSize];
};
FramesGuard framesGuard(uint32_t note);
void callOfFrames(uint32_t to, uint8_t out[kFramesSize]);  // the call of the guard at `to`, and a nop of two
// Whether the n-th none of a place (from 1) goes to the log: the first three, then the tenth, the hundredth, ...
bool tellNoMode(uint32_t n);
// The mode manager (CModeMgr) and its bytes: +0 its loop's flag, +4 the mode, +8 the map's name now (40 bytes), +0x30
// the next one's, +0x58 the kind (1: the game), +0x5C the next kind
constexpr uint32_t kManager = 0x74B578;
constexpr size_t kManagerSize = 0x60;
// Those bytes in the log's words: «loop 1, mode 0x..., kind 1 (0x00000001), next 1, «a.rsw» -> «b.rsw»» - a byte of a
// name that is no letter as \xNN, a name with no end in its 40 bytes cut there with «…»
std::string managerState(const uint8_t* bytes);

}  // namespace uagfx::shadow_exe
