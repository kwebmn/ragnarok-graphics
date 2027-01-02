#include "pad/win/remote.hpp"

#include <windows.h>

#include <atomic>
#include <cstdlib>

#include "pad/core/logic/mouse_gate.hpp"

namespace uapad::remote {
namespace {

SRWLOCK g_lock = SRWLOCK_INIT;  // MinGW here has no std::mutex
Mouse g_mouse;
RemotePress g_press;
PadState g_pad;
std::atomic<uint8_t> g_mods{0};  // 1 Ctrl, 2 Shift, 4 Alt
std::atomic<int> g_key{0};
std::atomic<bool> g_padRead{false};
std::atomic<bool> g_polled{false};
std::atomic<int> g_wheel{0};
std::atomic<bool> g_wheelTaken{false};

}  // namespace

void setMouse(const Mouse& m) {
    AcquireSRWLockExclusive(&g_lock);
    g_mouse = m;
    ReleaseSRWLockExclusive(&g_lock);
}

void press() {
    AcquireSRWLockExclusive(&g_lock);
    g_press.begin();
    ReleaseSRWLockExclusive(&g_lock);
}

void claim(uint8_t buttons) {
    AcquireSRWLockExclusive(&g_lock);
    g_press.take(buttons);
    ReleaseSRWLockExclusive(&g_lock);
}

Mouse mouse() {
    AcquireSRWLockShared(&g_lock);
    Mouse m = g_mouse;
    m.buttons = g_press.shown(m.buttons);
    ReleaseSRWLockShared(&g_lock);
    return m;
}

void turnWheel(int notches) { g_wheel += notches; }

int takeWheel() {
    int left = g_wheel;
    while (left && !g_wheel.compare_exchange_weak(left, left > 0 ? left - 1 : left + 1)) {
    }
    return left > 0 ? 1 : left < 0 ? -1 : 0;
}

int dropWheel() { return std::abs(g_wheel.exchange(0)); }
void noteWheelTaken() { g_wheelTaken = true; }
bool wheelTaken() { return g_wheelTaken.exchange(false); }

void setMods(bool ctrl, bool shift, bool alt) {
    g_mods = uint8_t((ctrl ? 1 : 0) | (shift ? 2 : 0) | (alt ? 4 : 0));
}

void setKey(int vk) { g_key = vk; }
int key() { return g_key; }

bool down(int vk) {
    if (vk && vk == g_key) return true;
    const uint8_t m = g_mods;
    switch (vk) {
        case VK_CONTROL:
        case VK_LCONTROL:
        case VK_RCONTROL: return (m & 1) != 0;
        case VK_SHIFT:
        case VK_LSHIFT:
        case VK_RSHIFT: return (m & 2) != 0;
        case VK_MENU:
        case VK_LMENU:
        case VK_RMENU: return (m & 4) != 0;
        default: return false;
    }
}

void setPad(const PadState& p) {
    AcquireSRWLockExclusive(&g_lock);
    g_pad = p;
    ReleaseSRWLockExclusive(&g_lock);
}

PadState pad() {
    AcquireSRWLockShared(&g_lock);
    const PadState p = g_pad;
    ReleaseSRWLockShared(&g_lock);
    return p;
}

void notePadRead() { g_padRead = true; }
bool padRead() { return g_padRead.exchange(false); }

void notePolled() { g_polled = true; }
bool polled() { return g_polled; }

}  // namespace uapad::remote
