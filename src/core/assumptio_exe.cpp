#include "core/assumptio_exe.hpp"

#include <cstring>

namespace uagfx::assumptio_exe {

const uint8_t kCastOriginal[5] = {0xE8, 0x02, 0xB5, 0xFB, 0xFF};  // call 0x549180
const uint8_t kRelaunchOriginal[5] = {0xE8, 0xBB, 0xFD, 0xF8, 0xFF};  // call 0x549180
const uint8_t kStateOriginal[20] = {
    0x68, 0x77, 0x01, 0x00, 0x00,       // push 0x177
    0x8B, 0xCE,                         // mov ecx, esi
    0xE8, 0xC6, 0x95, 0xFF, 0xFF,       // call 0x549ae0
    0x85, 0xC0,                         // test eax, eax
    0x0F, 0x84, 0xC6, 0x0E, 0x00, 0x00  // je 0x5513e8 (the message's end: none there)
};
const uint8_t kStateDoneOriginal[19] = {
    0x8B, 0x4D, 0xF4,                          // mov ecx, [ebp-0xc]
    0x64, 0x89, 0x0D, 0x00, 0x00, 0x00, 0x00,  // mov fs:[0], ecx
    0x5F, 0x5E, 0x5B,                          // pop edi; pop esi; pop ebx
    0x8B, 0xE5, 0x5D,                          // mov esp, ebp; pop ebp
    0xC2, 0x14, 0x00                           // ret 0x14
};

namespace {

void put32(uint8_t* at, uint32_t v) { std::memcpy(at, &v, 4); }
void rel32(uint8_t* code, size_t i, uint32_t at, uint32_t target) {  // the E8/E9 at code[i], the code at `at`
    put32(code + i + 1, target - (at + uint32_t(i) + 5));
}

}  // namespace

CastGuard castGuard(uint32_t at, uint32_t on, uint32_t skipped) {
    CastGuard g{};
    uint8_t* c = g.code;
    c[0] = 0x80, c[1] = 0x3D, put32(c + 2, on), c[6] = 0x00;  // cmp byte [on], 0
    c[7] = 0x74, c[8] = 0x1C;                                 // je the game's own (37)
    c[9] = 0x85, c[10] = 0xC9;                                // test ecx, ecx
    c[11] = 0x74, c[12] = 0x18;                               // je the game's own: no actor
    c[13] = 0x51;                                             // push ecx
    c[14] = 0xFF, c[15] = 0x74, c[16] = 0x24, c[17] = 0x08;   // push dword [esp+8] (the effect)
    c[18] = 0xE8, rel32(c, 18, at, kHasEffect);               // call: the actor carries one?
    c[23] = 0x59;                                             // pop ecx
    c[24] = 0x85, c[25] = 0xC0;                               // test eax, eax
    c[26] = 0x74, c[27] = 0x09;                               // je the game's own (none there)
    c[28] = 0xFF, c[29] = 0x05, put32(c + 30, skipped);       // inc dword [skipped]
    c[34] = 0xC2, c[35] = 0x14, c[36] = 0x00;                 // ret 0x14
    c[37] = 0xE9, rel32(c, 37, at, kPutEffect);               // jmp the game's own
    return g;
}

StateGuard stateGuard(uint32_t at, uint32_t on, uint32_t kept) {
    StateGuard g{};
    uint8_t* c = g.code;
    c[0] = 0x80, c[1] = 0x3D, put32(c + 2, on), c[6] = 0x00;           // cmp byte [on], 0
    c[7] = 0x74, c[8] = 0x23;                                          // je the game's own (44)
    c[9] = 0x83, c[10] = 0x7D, c[11] = kStateOnAt, c[12] = 0x00;       // cmp dword [ebp+0x14], 0
    c[13] = 0x74, c[14] = 0x1D;                                        // je the game's own: going off
    c[15] = 0x68, put32(c + 16, kGlow);                                // push 0x177
    c[20] = 0x8B, c[21] = 0xCE;                                        // mov ecx, esi
    c[22] = 0xE8, rel32(c, 22, at, kHasEffect);                        // call: a glow there?
    c[27] = 0x85, c[28] = 0xC0;                                        // test eax, eax
    c[29] = 0x74, c[30] = 0x06;                                        // je past the count
    c[31] = 0xFF, c[32] = 0x05, put32(c + 33, kept);                   // inc dword [kept]
    c[37] = 0x31, c[38] = 0xC0;                                        // xor eax, eax
    c[39] = 0xE9, rel32(c, 39, at, kStateDone);                        // jmp the message's end
    c[44] = 0x68, put32(c + 45, kGlow);                                // the game's own: push 0x177
    c[49] = 0xE9, rel32(c, 49, at, kStateLoop);                        // jmp back into its removal
    return g;
}

void callTo(uint32_t site, uint32_t target, uint8_t out[5]) {
    out[0] = 0xE8;
    put32(out + 1, target - (site + 5));
}

void jumpTo(uint32_t site, uint32_t target, uint8_t out[5]) {
    out[0] = 0xE9;
    put32(out + 1, target - (site + 5));
}

int glowsAfter(const Packet* packets, size_t count, bool fix) {
    int glows = 0;
    for (size_t i = 0; i < count; ++i) switch (packets[i]) {
            case Packet::Cast:  // the game's: one more; the fix: one where none is
                if (!fix || glows == 0) ++glows;
                break;
            case Packet::StateOn:  // the game's: all taken off; the fix: kept
                if (!fix) glows = 0;
                break;
            case Packet::StateOff:
                glows = 0;
                break;
        }
    return glows;
}

}  // namespace uagfx::assumptio_exe
