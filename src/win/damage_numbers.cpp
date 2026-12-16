#include "win/damage_numbers.hpp"

#include <windows.h>

#include <atomic>
#include <cstring>
#include <vector>

#include "core/damage_numbers.hpp"
#include "win/code_detour.hpp"
#include "win/log.hpp"

namespace uagfx::win::dmgnumwin {

namespace {

// FUN_00557EB0 (thiscall actor, ?, value, ARGB, kind; ret 0x10): push ebp; mov ebp, esp; push -1; push 0x68F95B
constexpr uint32_t kShowNumber = 0x557EB0;
constexpr uint8_t kShowNumberCode[] = {0x55, 0x8B, 0xEC, 0x6A, 0xFF, 0x68, 0x5B, 0xF9, 0x68, 0x00};
// FUN_006510B0 (thiscall object; al: still alive): push ebp; mov ebp, esp; sub esp, 0xC
constexpr uint32_t kNumberFrame = 0x6510B0;
constexpr uint8_t kNumberFrameCode[] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x0C};
constexpr uint32_t kNumberClass = 0x69FD90;  // its vtable
constexpr uint32_t kMissFlag = 0x772D40;     // the game's /miss: MISS shown while not 0 (0x54D18D), saved by it
// An actor's number objects: a list at +0x338 - its head node +0x33C, its size +0x340; a node: next, prev, object
constexpr uint32_t kListHead = 0x33C;
// A number object's fields: its frame of the act's action, its start (timeGetTime), its place (x, y up smaller, z),
// its way to the side (the game picks it by the actor's facing while both are 0), the actor's place this frame (the
// game's FUN_00650A10), its start y, its kind
constexpr uint32_t kFrameAt = 0x28, kStartMs = 0x78, kX = 0x04, kY = 0x08, kZ = 0x0C, kWayX = 0x118, kWayZ = 0x120,
                   kOriginX = 0x130, kOriginZ = 0x138, kStartY = 0x148, kKind = 0x160;

using ShowFn = void(__attribute__((thiscall)) *)(void* actor, int first, int value, uint32_t argb, int kind);
using FrameFn = bool(__attribute__((thiscall)) *)(void* object);
using TimeFn = DWORD(WINAPI*)();

uintptr_t g_show = 0, g_frame = 0;
std::atomic<bool> g_short{false};
std::atomic<uint8_t> g_motion{uint8_t(NumberMotion::Game)};
std::atomic<bool> g_spriteLetter{false}, g_actLetter{false};
uint32_t g_scattered = 0;  // the numbers scattered: each the golden angle on from the last
bool g_missWas = false, g_toldShort = false, g_toldScatter = false, g_toldOdd = false, g_toldMotion = false;

template <class T>
T& field(void* object, uint32_t at) {
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(object) + at);
}

// The game's clock of the numbers' starts (its own winmm, already loaded)
DWORD gameTime() {
    static const TimeFn fn = [] {
        const HMODULE winmm = GetModuleHandleA("winmm.dll");
        return winmm ? reinterpret_cast<TimeFn>(reinterpret_cast<void*>(GetProcAddress(winmm, "timeGetTime")))
                     : nullptr;
    }();
    return fn ? fn() : GetTickCount();
}

void __attribute__((thiscall)) showNumber(void* actor, int first, int value, uint32_t argb, int kind) {
    const auto original = reinterpret_cast<ShowFn>(g_show);
    const bool letterReady = g_short.load() && g_spriteLetter.load() && g_actLetter.load();
    const dmgnum::Short s = letterReady ? dmgnum::shorten(value) : dmgnum::Short{};
    const bool letter = letterReady && s.letter;
    const bool scatter = NumberMotion(g_motion.load()) == NumberMotion::Scatter && dmgnum::moves(kind);
    if (!actor || (!letter && !scatter)) {
        original(actor, first, value, argb, kind);
        return;
    }
    const int shown = letter ? int(dmgnum::gameValue(s)) : value;
    original(actor, first, shown, argb, kind);
    // Its digits: the newest nodes of the actor's list (each pushed at its back), the last one the leftmost digit,
    // the made-th back the first made - the ones' place, the K's. A critical's star clears the older ones first.
    const int made = dmgnum::digitCount(shown);
    void* digits[6] = {};
    uint8_t* const head = field<uint8_t*>(actor, kListHead);
    uint8_t* node = head;
    for (int i = 0; i < made; ++i) {
        node = node ? *reinterpret_cast<uint8_t**>(node + 4) : nullptr;
        void* const object = node && node != head ? *reinterpret_cast<void**>(node + 8) : nullptr;
        if (!object || field<uint32_t>(object, 0) != kNumberClass || field<int32_t>(object, kKind) != kind) {
            if (!g_toldOdd) {
                g_toldOdd = true;
                LOG_INFO("damage numbers: a number's digits not found as made (%d of %d, kind 0x%X) - shown as the "
                         "game's",
                         i, made, unsigned(kind));
            }
            return;
        }
        digits[i] = object;
    }
    if (letter && field<int32_t>(digits[made - 1], kFrameAt) == 0) {
        field<int32_t>(digits[made - 1], kFrameAt) = dmgnum::kLetterMotion;
        if (!g_toldShort) {
            g_toldShort = true;
            LOG_INFO("damage numbers: %d shown as %uK - the game's own digits, its K the frame added to its "
                     "digits' sprite ([interface] short_numbers)",
                     value, unsigned(s.shown));
        }
    }
    if (scatter) {
        const dmgnum::Way way = dmgnum::scatterWay(g_scattered++, kind);
        for (int i = 0; i < made; ++i) {
            field<float>(digits[i], kWayX) = way.x;
            field<float>(digits[i], kWayZ) = way.z;
        }
        if (!g_toldScatter) {
            g_toldScatter = true;
            LOG_INFO("damage numbers: a number scattered - its %d digits' way %.2f, %.2f set as the game made them "
                     "([interface] number_motion = scatter)",
                     made, double(way.x), double(way.z));
        }
    }
}

bool __attribute__((thiscall)) numberFrame(void* object) {
    const bool alive = reinterpret_cast<FrameFn>(g_frame)(object);
    const NumberMotion m = NumberMotion(g_motion.load(std::memory_order_relaxed));
    if (!alive || !object || (m != NumberMotion::Up && m != NumberMotion::Side) ||
        !dmgnum::moves(field<int32_t>(object, kKind)))
        return alive;
    // the game's own frames since its start: one each 24 ms
    const float frames = float(int32_t(gameTime() - field<DWORD>(object, kStartMs))) * (1.0f / 24.0f);
    float& y = field<float>(object, kY);
    y = dmgnum::heightAt(m, field<float>(object, kStartY), frames, y);
    if (m == NumberMotion::Up) {  // over the actor as it walks, no way to the side
        field<float>(object, kX) = field<float>(object, kOriginX);
        field<float>(object, kZ) = field<float>(object, kOriginZ);
    }
    if (!g_toldMotion) {
        g_toldMotion = true;
        LOG_INFO("damage numbers: the numbers' way %s - their height ours after the game's frame "
                 "([interface] number_motion)",
                 numberMotionToken(m));
    }
    return alive;
}

}  // namespace

void install() {
    static bool done = false;
    if (done) return;
    done = true;
    g_show = codedetour::detour(kShowNumber, kShowNumberCode, sizeof kShowNumberCode,
                                reinterpret_cast<const void*>(&showNumber));
    g_frame = codedetour::detour(kNumberFrame, kNumberFrameCode, sizeof kNumberFrameCode,
                                 reinterpret_cast<const void*>(&numberFrame));
    LOG_INFO("damage numbers: the game's number %s, its objects' frame %s (RO Classic+ idea 15)",
             g_show ? "detoured" : "left as it is (another build)", g_frame ? "detoured" : "left as it is");
}

void frame(bool shortNumbers, bool missHidden, NumberMotion motion) {
    g_short.store(shortNumbers);
    g_motion.store(uint8_t(motion));
    if (!g_show) return;  // another build: its /miss flag elsewhere
    auto* const flag = reinterpret_cast<volatile int32_t*>(uintptr_t(kMissFlag));
    if (missHidden && *flag != 0) {
        *flag = 0;
        if (!g_missWas)
            LOG_INFO("damage numbers: MISS hidden - the game's own /miss off ([interface] miss_hidden)");
    } else if (!missHidden && g_missWas) {
        *flag = 1;
        LOG_INFO("damage numbers: MISS shown again - the game's own /miss on ([interface] miss_hidden off)");
    }
    g_missWas = missHidden;
}

void* withLetter(const char* name, void* data, uint32_t* size) {
    const dmgnum::DigitsFile which = dmgnum::digitsFileOf(name);
    if (which == dmgnum::DigitsFile::None || !data || !size) return data;
    std::vector<uint8_t> out;
    try {
        const auto* bytes = static_cast<const uint8_t*>(data);
        out = which == dmgnum::DigitsFile::Sprite ? dmgnum::spriteWithLetter(bytes, *size)
                                                   : dmgnum::actWithLetter(bytes, *size);
    } catch (const std::bad_alloc&) {
        return data;
    }
    const char* const what = which == dmgnum::DigitsFile::Sprite ? "sprite" : "act";
    if (out.empty()) {
        LOG_INFO("damage numbers: the digits' %s %s is not the one known (%u bytes) - as it is, numbers in full",
                 what, name, unsigned(*size));
        return data;
    }
    void* const copy = VirtualAlloc(nullptr, out.size() + 8, MEM_COMMIT, PAGE_READWRITE);
    if (!copy) return data;
    std::memcpy(copy, out.data(), out.size());
    VirtualFree(data, 0, MEM_RELEASE);  // as the game's own FUN_0050D080
    LOG_INFO("damage numbers: the digits' %s with the K after its 0-9 (%u bytes, %zu now)", what, unsigned(*size),
             out.size());
    *size = uint32_t(out.size());
    (which == dmgnum::DigitsFile::Sprite ? g_spriteLetter : g_actLetter).store(true);
    return copy;
}

}  // namespace uagfx::win::dmgnumwin
