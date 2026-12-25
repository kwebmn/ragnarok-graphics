#include "core/shadow_exe.hpp"

#include <cstdio>
#include <cstring>

namespace uagfx::shadow_exe {

const uint8_t kOriginal[kOriginalSize] = {
    0xB9, 0x78, 0xB5, 0x74, 0x00,  // mov ecx, 0x74b578
    0xE8, 0x05, 0xEF, 0xFA, 0xFF,  // call 0x4f6ad0
};

const uint8_t kWayOutCode[kWayOutSize] = {0x5F, 0x5E, 0x5B, 0x8B, 0xE5, 0x5D, 0xC2, 0x08, 0x00};

Guard guard(uint32_t) { return guardFor(kWayOut); }

Guard guardFor(uint32_t wayOut) {
    Guard g{};
    uint8_t* c = g.code;
    c[0] = 0xB8;  // mov eax, GetGameMode
    std::memcpy(c + 1, &kGetGameMode, 4);
    c[5] = 0xFF, c[6] = 0xD0;   // call eax
    c[7] = 0x85, c[8] = 0xC0;   // test eax, eax
    c[9] = 0x75, c[10] = 0x07;  // jnz the ret
    c[11] = 0xC7, c[12] = 0x04, c[13] = 0x24;  // mov dword [esp], the way on
    std::memcpy(c + 14, &wayOut, 4);
    c[18] = 0xC3;  // ret
    return g;
}

void callTo(uint32_t at, uint8_t out[5]) { callFrom(kCall, at, out); }

void callFrom(uint32_t call, uint32_t to, uint8_t out[5]) {
    out[0] = 0xE8;
    const int32_t rel = int32_t(to - (call + 5));
    std::memcpy(out + 1, &rel, 4);
}

const Site kSites[kSiteCount] = {
    {0x547BC1, 0x547E0E, 0x547E0E, {0x5F, 0x5E, 0x5B, 0x8B, 0xE5, 0x5D, 0xC2, 0x08, 0x00}, 9,
     "a character's shadow drawn while a map loads"},  // 3.0.4-beta.9, R-VBDSCP
    {0x546DDB, 0x546E2E, 0x546DD9, {0x74, 0x53}, 2,
     "a character's light read off the ground while the map changes"},  // R-MD8VTF: FUN_00546c50 (the light at
                                                                          // its cell); its je 0x546e2e the way on
    {0x4DFFFB, 0x4E005B, 0x4E005B, {0x5F, 0x5E, 0x5B, 0x8B, 0xE5, 0x5D, 0xC2, 0x14, 0x00}, 9,
     "a model's light worked out while the map changes"},  // R-VWW92M: FUN_004df930, its function's end (ret 0x14)
    {0x545AA4, 0x545AF6, 0x545AA2, {0x74, 0x52}, 2,
     "a character's light taken from the map's lightmap"},  // 3.0.24-beta.152, R-SF57VE: FUN_00545a90; its je
                                                             // 0x545af6 (the lightmaps off) the way on
};

NotingGuard guardNoting(uint32_t wayOut, uint8_t place, uint32_t note) {
    NotingGuard g{};
    uint8_t* c = g.code;
    c[0] = 0xB8;  // mov eax, GetGameMode
    std::memcpy(c + 1, &kGetGameMode, 4);
    c[5] = 0xFF, c[6] = 0xD0;   // call eax
    c[7] = 0x85, c[8] = 0xC0;   // test eax, eax
    c[9] = 0x75, c[10] = 0x12;  // jnz the ret
    c[11] = 0x60;               // pushad
    c[12] = 0x6A, c[13] = place;  // push the place
    c[14] = 0xB8;               // mov eax, the note
    std::memcpy(c + 15, &note, 4);
    c[19] = 0xFF, c[20] = 0xD0;  // call eax (stdcall: the place taken off by the note)
    c[21] = 0x61;                // popad
    c[22] = 0xC7, c[23] = 0x04, c[24] = 0x24;  // mov dword [esp], the way on
    std::memcpy(c + 25, &wayOut, 4);
    c[29] = 0xC3;  // ret
    return g;
}

const uint8_t kFramesCode[kFramesProofSize] = {
    0x8B, 0x84, 0x1A, 0x14, 0x05, 0x00, 0x00,  // mov eax, [edx+ebx+0x514]
    0xD9, 0x55, 0xF0,                          // fst dword [ebp-0x10]
    0x8B, 0x10,                                // mov edx, [eax]
};

FramesGuard framesGuard(uint32_t note) {
    FramesGuard g{};
    uint8_t* c = g.code;
    std::memcpy(c, kFramesCode, kFramesSize);  // mov eax, [edx+ebx+0x514]: their beginning
    std::memcpy(c + 7, kFramesCode, kFramesSize);
    c[7] = 0x3B, c[10] = 0x18;                 // cmp eax, [edx+ebx+0x518]: their end
    c[14] = 0x74, c[15] = 0x01, c[16] = 0xC3;  // je past the ret; ret
    c[17] = 0xDD, c[18] = 0xD8;                // fstp st(0)
    c[19] = 0x60, c[20] = 0x53;                // pushad; push ebx
    c[21] = 0xB8;                              // mov eax, the note
    std::memcpy(c + 22, &note, 4);
    c[26] = 0xFF, c[27] = 0xD0;                // call eax (stdcall: the sprite taken off by the note)
    c[28] = 0x61;                              // popad
    c[29] = 0xC7, c[30] = 0x04, c[31] = 0x24;  // mov dword [esp], the way out
    std::memcpy(c + 32, &kWayOut, 4);
    c[36] = 0xC3;  // ret
    return g;
}

void callOfFrames(uint32_t to, uint8_t out[kFramesSize]) {
    callFrom(kFramesAt, to, out);
    out[5] = 0x66, out[6] = 0x90;
}

bool tellNoMode(uint32_t n) {
    if (n == 0) return false;
    if (n <= 3) return true;
    while (n % 10 == 0) n /= 10;
    return n == 1;
}

namespace {

std::string nameOf(const uint8_t* at) {  // 40 bytes
    static const char kHex[] = "0123456789ABCDEF";
    std::string out = "\xC2\xAB";
    size_t i = 0;
    for (; i < 40 && at[i]; ++i) {
        const uint8_t b = at[i];
        if (b >= 0x20 && b < 0x7F && b != '\\') {
            out += char(b);
        } else {
            out += "\\x";
            out += kHex[b >> 4];
            out += kHex[b & 15];
        }
    }
    if (i == 40) out += "\xE2\x80\xA6";  // no end in its 40 bytes
    return out + "\xC2\xBB";
}

uint32_t u32(const uint8_t* at) {
    uint32_t v = 0;
    std::memcpy(&v, at, 4);
    return v;
}

}  // namespace

std::string managerState(const uint8_t* m) {
    char head[128];
    std::snprintf(head, sizeof head, "loop %u, mode 0x%08X, kind %d (0x%08X), next %d, ", unsigned(u32(m)),
                  unsigned(u32(m + 4)), int32_t(u32(m + 0x58)), unsigned(u32(m + 0x58)), int32_t(u32(m + 0x5C)));
    return head + nameOf(m + 8) + " -> " + nameOf(m + 0x30);
}

std::array<uint8_t, 10> originalAt(uint32_t at) {
    std::array<uint8_t, 10> o{0xB9, 0x78, 0xB5, 0x74, 0x00, 0xE8};
    const int32_t rel = int32_t(kGetGameMode - (at + 10));
    std::memcpy(o.data() + 6, &rel, 4);
    return o;
}

}  // namespace uagfx::shadow_exe
