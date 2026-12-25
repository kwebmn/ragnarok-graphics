#include <array>
#include <cstdint>
#include <cstring>

#include "core/shadow_exe.hpp"
#include "test.hpp"

using namespace uagfx;

// 3.0.4-beta.9 (R-VBDSCP: uaRO.exe+0x147bce on the way into moscovia): a character's shadow drawn while a map loads -
// the game mode asked for is none yet; the guard takes the shadow function's own way out
TEST(shadow_exe_the_guard_s_code) {
    const uint32_t at = 0x10000000;  // where the guard lands
    const shadow_exe::Guard g = shadow_exe::guard(at);
    // mov eax, GetGameMode; call eax
    CHECK(g.code[0] == 0xB8);
    uint32_t target = 0;
    std::memcpy(&target, g.code + 1, 4);
    CHECK_EQ(target, shadow_exe::kGetGameMode);
    CHECK(g.code[5] == 0xFF && g.code[6] == 0xD0);
    CHECK(g.code[7] == 0x85 && g.code[8] == 0xC0);  // test eax, eax
    CHECK(g.code[9] == 0x75 && size_t(11 + g.code[10]) == shadow_exe::kGuardSize - 1);  // jnz to the ret
    uint32_t out = 0;
    std::memcpy(&out, g.code + 14, 4);  // mov dword [esp], the function's way out
    CHECK(g.code[11] == 0xC7 && g.code[12] == 0x04 && g.code[13] == 0x24 && out == shadow_exe::kWayOut);
    CHECK(g.code[shadow_exe::kGuardSize - 1] == 0xC3);  // ret
    // the game's call there, now to the guard: E8 with the distance from its next instruction
    uint8_t call[5];
    shadow_exe::callTo(at, call);
    int32_t rel = 0;
    std::memcpy(&rel, call + 1, 4);
    CHECK(call[0] == 0xE8 && uint32_t(int32_t(shadow_exe::kCall + 5) + rel) == at);
    // the game's own bytes the change is made over: mov ecx, 0x74b578; call 0x4f6ad0
    CHECK(shadow_exe::kOriginal[0] == 0xB9 && shadow_exe::kOriginal[5] == 0xE8);
}

// 3.0.24-beta.31 (R-MD8VTF: uaRO.exe+0x146de5 on malangdo, beta.25; R-VWW92M: uaRO.exe+0xe0005 on malangdo, beta.9 -
// each a read of +0xc4 of no game mode while a map changes, the shadow's kind of fault): three places guarded the
// same way - the mode as before, none: the place's own way on (a skip the game takes itself, or its function's end)
TEST(shadow_exe_mode_guards_four_places) {
    CHECK_EQ(shadow_exe::kSiteCount, size_t(4));
    const shadow_exe::Site& shadow = shadow_exe::kSites[0];
    CHECK(shadow.at == 0x547BC1 && shadow.wayOut == 0x547E0E);  // the 3.0.4-beta.9 shadow
    const shadow_exe::Site& part = shadow_exe::kSites[1];
    CHECK(part.at == 0x546DDB && part.wayOut == 0x546E2E && part.checkAt == 0x546DD9);
    CHECK(part.checkSize == 2 && part.check[0] == 0x74 && part.check[1] == 0x53);  // je 0x546e2e - the game's own skip
    const shadow_exe::Site& loader = shadow_exe::kSites[2];
    CHECK(loader.at == 0x4DFFFB && loader.wayOut == 0x4E005B && loader.checkAt == 0x4E005B && loader.checkSize == 9);
    CHECK(loader.check[0] == 0x5F && loader.check[6] == 0xC2 && loader.check[7] == 0x14);  // ... ret 0x14
    // 3.0.24-beta.152 (R-SF57VE: uaRO.exe+0x145ab0 on malangdo, the owner's game): FUN_00545a90, a character's light
    // from the map's lightmap; its je 0x545af6 (the lightmaps off) the way on - its function's end, ret 0xc
    const shadow_exe::Site& light = shadow_exe::kSites[3];
    CHECK(light.at == 0x545AA4 && light.wayOut == 0x545AF6 && light.checkAt == 0x545AA2);
    CHECK(light.checkSize == 2 && light.check[0] == 0x74 && light.check[1] == 0x52);
    for (size_t i = 0; i < shadow_exe::kSiteCount; ++i) {
        const shadow_exe::Site& s = shadow_exe::kSites[i];
        const std::array<uint8_t, 10> o = shadow_exe::originalAt(s.at);  // mov ecx, 0x74b578; call 0x4f6ad0
        CHECK(o[0] == 0xB9 && o[1] == 0x78 && o[2] == 0xB5 && o[3] == 0x74 && o[4] == 0x00 && o[5] == 0xE8);
        int32_t rel = 0;
        std::memcpy(&rel, o.data() + 6, 4);
        CHECK(uint32_t(int32_t(s.at + 10) + rel) == shadow_exe::kGetGameMode);
        const shadow_exe::Guard g = shadow_exe::guardFor(s.wayOut);
        uint32_t way = 0;
        std::memcpy(&way, g.code + 14, 4);
        CHECK(g.code[0] == 0xB8 && g.code[11] == 0xC7 && way == s.wayOut && g.code[18] == 0xC3);
        uint8_t call[5];
        shadow_exe::callFrom(s.at + 5, 0x10000000 + uint32_t(i) * 32, call);
        std::memcpy(&rel, call + 1, 4);
        CHECK(call[0] == 0xE8 && uint32_t(int32_t(s.at + 10) + rel) == 0x10000000 + uint32_t(i) * 32);
    }
    // the bytes of the game's build the guards were read from: the part's call E8 EB FC FA FF, the loader's E8 CB 6A 01
    // 00
    const std::array<uint8_t, 10> p = shadow_exe::originalAt(0x546DDB), l = shadow_exe::originalAt(0x4DFFFB);
    CHECK(p[6] == 0xEB && p[7] == 0xFC && p[8] == 0xFA && p[9] == 0xFF);
    CHECK(l[6] == 0xCB && l[7] == 0x6A && l[8] == 0x01 && l[9] == 0x00);
    const std::array<uint8_t, 10> c = shadow_exe::originalAt(0x545AA4);  // the character light's E8 22 10 FB FF
    CHECK(c[6] == 0x22 && c[7] == 0x10 && c[8] == 0xFB && c[9] == 0xFF);
}

// 3.0.24-beta.152: why none - uaRO.exe's mode manager leaves its game mode (+4) and kind (+0x58) as they are while the
// game mode runs, yet four places met none. Each guard, with none, tells the driver its place first (pushad, push
// the place, the note - stdcall, it takes its argument off - popad), then goes its way on as before
TEST(shadow_exe_the_noting_guard_s_code) {
    const uint32_t note = 0x20001000;
    const shadow_exe::NotingGuard g = shadow_exe::guardNoting(0x545AF6, 3, note);
    static_assert(shadow_exe::kNotingGuardSize <= 32, "a guard's room on the guards' page");
    uint32_t v = 0;
    std::memcpy(&v, g.code + 1, 4);
    CHECK(g.code[0] == 0xB8 && v == shadow_exe::kGetGameMode);  // mov eax, GetGameMode
    CHECK(g.code[5] == 0xFF && g.code[6] == 0xD0 && g.code[7] == 0x85 && g.code[8] == 0xC0);  // call eax; test
    CHECK(g.code[9] == 0x75 && size_t(11 + g.code[10]) == shadow_exe::kNotingGuardSize - 1);  // jnz to the ret
    CHECK(g.code[11] == 0x60);                     // pushad: the game's registers kept for its way on
    CHECK(g.code[12] == 0x6A && g.code[13] == 3);  // push the place
    std::memcpy(&v, g.code + 15, 4);
    CHECK(g.code[14] == 0xB8 && v == note);              // mov eax, the note
    CHECK(g.code[19] == 0xFF && g.code[20] == 0xD0);     // call eax
    CHECK(g.code[21] == 0x61);                           // popad
    std::memcpy(&v, g.code + 25, 4);
    CHECK(g.code[22] == 0xC7 && g.code[23] == 0x04 && g.code[24] == 0x24 && v == 0x545AF6);  // mov [esp], way on
    CHECK(g.code[shadow_exe::kNotingGuardSize - 1] == 0xC3);  // ret
}

// 3.0.27-beta.65 (R-3CEZMV: uaRO.exe+0x147c95 in the first frame on abbey02): the shadow's first picture taken with no
// look whether shadow.spr has one. The guard in place of «mov eax, [edx+ebx+0x514]»: the pictures as before; none
// (their beginning is their end) - its value off the FPU, the note told the sprite, and the function's own way out
TEST(shadow_exe_the_shadow_with_no_picture) {
    CHECK_EQ(shadow_exe::kFramesAt, 0x547C8Bu);
    const uint8_t was[] = {0x8B, 0x84, 0x1A, 0x14, 0x05, 0x00, 0x00, 0xD9, 0x55, 0xF0, 0x8B, 0x10};
    CHECK(sizeof was == shadow_exe::kFramesProofSize &&
          std::memcmp(was, shadow_exe::kFramesCode, sizeof was) == 0);
    const uint32_t note = 0x20002000;
    const shadow_exe::FramesGuard g = shadow_exe::framesGuard(note);
    const uint8_t* c = g.code;
    CHECK(std::memcmp(c, was, 7) == 0);  // mov eax, [edx+ebx+0x514]: the pictures' beginning
    const uint8_t cmp[] = {0x3B, 0x84, 0x1A, 0x18, 0x05, 0x00, 0x00};  // cmp eax, [edx+ebx+0x518]: their end
    CHECK(std::memcmp(c + 7, cmp, sizeof cmp) == 0);
    CHECK(c[14] == 0x74 && c[15] == 0x01 && c[16] == 0xC3);  // je past the ret; ret: back to the game
    CHECK(c[17] == 0xDD && c[18] == 0xD8);                   // fstp st(0): the one value it holds there
    CHECK(c[19] == 0x60 && c[20] == 0x53);                   // pushad; push ebx: the sprite
    uint32_t v = 0;
    std::memcpy(&v, c + 22, 4);
    CHECK(c[21] == 0xB8 && v == note && c[26] == 0xFF && c[27] == 0xD0);  // mov eax, the note; call eax
    CHECK(c[28] == 0x61);                                                // popad
    std::memcpy(&v, c + 32, 4);
    CHECK(c[29] == 0xC7 && c[30] == 0x04 && c[31] == 0x24 && v == shadow_exe::kWayOut);  // mov [esp], the way out
    CHECK(c[36] == 0xC3 && shadow_exe::kFramesGuardSize == 37);
    // the game's seven bytes there: a call of the guard and a nop of two
    uint8_t call[7];
    shadow_exe::callOfFrames(0x10000100, call);
    int32_t rel = 0;
    std::memcpy(&rel, call + 1, 4);
    CHECK(call[0] == 0xE8 && uint32_t(int32_t(shadow_exe::kFramesAt + 5) + rel) == 0x10000100u);
    CHECK(call[5] == 0x66 && call[6] == 0x90);
}

// Its log: the first three of a place, then the tenth, the hundredth, ... - none that lasts is not a line a frame
TEST(shadow_exe_no_mode_told_first_three_then_by_tens) {
    CHECK(!shadow_exe::tellNoMode(0));
    CHECK(shadow_exe::tellNoMode(1) && shadow_exe::tellNoMode(2) && shadow_exe::tellNoMode(3));
    CHECK(!shadow_exe::tellNoMode(4) && !shadow_exe::tellNoMode(9) && !shadow_exe::tellNoMode(11));
    CHECK(shadow_exe::tellNoMode(10) && shadow_exe::tellNoMode(100) && shadow_exe::tellNoMode(1000));
    CHECK(!shadow_exe::tellNoMode(999) && !shadow_exe::tellNoMode(1001) && !shadow_exe::tellNoMode(20000));
    CHECK(shadow_exe::tellNoMode(1000000000));
}

// The mode manager's 0x60 bytes in words: its loop's flag, its mode, its kind (+0x58; 1: the game), the next kind
// (+0x5C), the map's names (+8 now, +0x30 next; 40 bytes each) - a byte that is no letter as \xNN, a name with no end
// in its 40 bytes cut there with «…»: the kind's bytes show what was written over it
TEST(shadow_exe_the_mode_manager_s_state_in_words) {
    CHECK_EQ(shadow_exe::kManager, 0x74B578u);
    uint8_t m[shadow_exe::kManagerSize] = {};
    const uint32_t loop = 1, mode = 0x1A2B3C4D, kind = 1, next = 1;
    std::memcpy(m, &loop, 4);
    std::memcpy(m + 4, &mode, 4);
    std::memcpy(m + 8, "malangdo.rsw", 12);
    std::memcpy(m + 0x30, "prontera.rsw", 12);
    std::memcpy(m + 0x58, &kind, 4);
    std::memcpy(m + 0x5C, &next, 4);
    CHECK_EQ(shadow_exe::managerState(m),
             std::string("loop 1, mode 0x1A2B3C4D, kind 1 (0x00000001), next 1, \xC2\xABmalangdo.rsw\xC2\xBB -> "
                         "\xC2\xABprontera.rsw\xC2\xBB"));
    std::memset(m + 0x30, 'a', 40);  // the next name with no end in its 40
    const uint32_t over = 0x00777372;  // "rsw" over the kind
    std::memcpy(m + 0x58, &over, 4);
    m[8] = 0x01;
    const std::string s = shadow_exe::managerState(m);
    CHECK(s.find("kind 7828338 (0x00777372)") != std::string::npos);
    CHECK(s.find("\xC2\xAB\\x01alangdo.rsw\xC2\xBB") != std::string::npos);
    CHECK(s.find("\xC2\xAB" + std::string(40, 'a') + "\xE2\x80\xA6\xC2\xBB") != std::string::npos);
}
