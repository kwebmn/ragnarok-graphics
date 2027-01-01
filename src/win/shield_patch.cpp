#include "win/shield_patch.hpp"

#include <cstdint>
#include <set>
#include <utility>

#include "core/shield_look.hpp"
#include "win/code_detour.hpp"
#include "win/log.hpp"

namespace uagfx::win {
namespace {

// uaRO.exe's: an item's look in the left hand (FUN_0064be60) and whether a class has it drawn (FUN_00639a30), methods
// of the session; their calls as a character's shield changes (its method, the class in edi) and as it is made with all
// it wears (the class its first argument)
constexpr uint32_t kSession = 0x771148, kLookOf = 0x64BE60, kDrawn = 0x639A30;
constexpr uint32_t kWorn = 0x5AC544, kMade = 0x5ACA33;
constexpr uint8_t kLookOfCode[] = {0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x08, 0x05, 0xCB, 0xF7, 0xFF, 0xFF};
constexpr uint8_t kDrawnCode[] = {0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x0C, 0x56, 0x33, 0xF6, 0x3D, 0xD0, 0x07, 0x00, 0x00};
using LookOfFn = int(__attribute__((thiscall)) *)(uint32_t session, int item);
using DrawnFn = int(__attribute__((thiscall)) *)(uint32_t session, int job, int look);

bool g_on = false;
std::set<std::pair<int, int>> g_told;  // the items and the classes the log has
constexpr size_t kMostTold = 24;

}  // namespace
}  // namespace uagfx::win

extern "C" {
void uagfx_shield_worn() asm("uagfx_shield_worn");
void uagfx_shield_made() asm("uagfx_shield_made");

__attribute__((used, force_align_arg_pointer)) int uagfx_shield_look(int item, int job) asm("uagfx_shield_look");
int uagfx_shield_look(int item, int job) {
    using namespace uagfx;
    using namespace uagfx::win;
    const int own = reinterpret_cast<LookOfFn>(uintptr_t(kLookOf))(kSession, item);
    if (own || !g_on) return own;
    const int like = shieldlook::like(item);
    const int look = shieldlook::fitting(
        like, [job](int l) { return reinterpret_cast<DrawnFn>(uintptr_t(kDrawn))(kSession, job, l) != 0; });
    if (like && g_told.size() < kMostTold && g_told.insert({item, job}).second)
        LOG_INFO("shields: %d in the hand as %s (the class %d)", item, shieldlook::name(look), job);
    return look;
}
}

// In place of the game's calls: the item on the stack, taken off it as the game's own method does
asm(".text\n"
    ".globl uagfx_shield_worn\n"
    "uagfx_shield_worn:\n"
    "    pushl %edi\n"
    "    pushl 8(%esp)\n"
    "    call uagfx_shield_look\n"
    "    addl $8, %esp\n"
    "    ret $4\n"
    ".globl uagfx_shield_made\n"
    "uagfx_shield_made:\n"
    "    pushl 8(%ebp)\n"
    "    pushl 8(%esp)\n"
    "    call uagfx_shield_look\n"
    "    addl $8, %esp\n"
    "    ret $4\n");

namespace uagfx::win {

bool installShieldLooks() {
    static int done = -1;  // once: 1 in, 0 not
    if (done >= 0) return done == 1;
    done = codedetour::holds(kLookOf, kLookOfCode, sizeof kLookOfCode) &&
           codedetour::holds(kDrawn, kDrawnCode, sizeof kDrawnCode) &&
           codedetour::redirect(kWorn, kLookOf, reinterpret_cast<const void*>(&uagfx_shield_worn)) &&
           codedetour::redirect(kMade, kLookOf, reinterpret_cast<const void*>(&uagfx_shield_made));
    LOG_INFO("shields: %s", done ? "the ones the game has no look for shown as the most alike it has"
                                 : "the game's own, this build of uaRO.exe has other code");
    return done == 1;
}

void shieldLooksFrame(bool on) { g_on = on; }

}  // namespace uagfx::win
