#include "win/game_wnd.hpp"

#include "win/game_camera.hpp"
#include "win/game_memory.hpp"
#include "win/log.hpp"

namespace uagfx::win::gamewnd {
namespace {

constexpr uint32_t kSendMsg = 0x94, kDrop = 0x2C;  // in a window's table
constexpr uint32_t kFind = 0x4D1CB0, kMake = 0x4D42D0, kDelete = 0x4D1E60, kSetFocus = 0x4CE510;  // the manager's
constexpr uint32_t kFocused = kManager + 0x6C;  // the field the keys go to
constexpr int32_t kOff = -4000;                 // an x off any screen

using MakeFn = uint32_t(__attribute__((thiscall)) *)(uint32_t manager, int id);
using DeleteFn = char(__attribute__((thiscall)) *)(uint32_t manager, int id);
using DropFn = void(__attribute__((thiscall)) *)(uint32_t window, int x, int y, uint32_t drag);
using SetFocusFn = void(__attribute__((thiscall)) *)(uint32_t manager, uint32_t control);

}  // namespace

uint32_t Known::now() const {
    const uint32_t w = read32(at);
    if (!w || read32(w) != cls) return 0;
    return (!send || read32(cls + kSendMsg) == send) && (!drop || read32(cls + kDrop) == drop) ? w : 0;
}

bool Known::take(uint32_t drag, int x, int y) const {
    const uint32_t w = drop ? now() : 0;
    if (w) reinterpret_cast<DropFn>(uintptr_t(drop))(w, x, y, drag);
    return w != 0;
}

int tell(uint32_t window, int msg, int a, int b, int c, uint32_t sender) {
    const uint32_t table = window ? read32(window) : 0, send = table ? read32(table + kSendMsg) : 0;
    return send ? reinterpret_cast<SendMsgFn>(uintptr_t(send))(window, sender, msg, a, b, c) : 0;
}

uint32_t find(int id) { return reinterpret_cast<MakeFn>(uintptr_t(kFind))(kManager, id); }

uint32_t make(int id) { return reinterpret_cast<MakeFn>(uintptr_t(kMake))(kManager, id); }

bool remove(int id) { return reinterpret_cast<DeleteFn>(uintptr_t(kDelete))(kManager, id) != 0; }

uint32_t focused() { return read32(kFocused); }

void focus(uint32_t edit) {
    if (edit) reinterpret_cast<SetFocusFn>(uintptr_t(kSetFocus))(kManager, edit);
}

void unfocus() { reinterpret_cast<SetFocusFn>(uintptr_t(kSetFocus))(kManager, 0); }

void Hidden::hold(uint32_t window, bool ours, const char* what) {
    if (!window) {
        window_ = 0;
    } else if (ours) {
        if (!read32(window + kShown) || !write32(window + kShown, 0) || window_ == window) return;
        window_ = window;
        if (what) LOG_INFO("%s hidden for ours (its shown flag 0)", what);
    } else if (window_ == window) {
        write32(window + kShown, 1);
        window_ = 0;
        if (what) LOG_INFO("%s back", what);
    }
}

uint32_t Behind::hold(bool ours) {
    if (!inGameWorld()) return 0;
    const uint32_t window = known_.now();
    hidden_.hold(window, ours, what_);
    return window;
}

void Away::hold(uint32_t window, bool ours, const char* what) {
    if (!window) {
        away_ = false;
        return;
    }
    const int32_t x = int32_t(read32(window + kRect));
    if (ours && x != kOff) {
        x_ = x;
        write32(window + kRect, uint32_t(kOff));
        if (!away_ && what) LOG_INFO("%s off the screen for ours (its fields keep the keys)", what);
        away_ = true;
    } else if (!ours && away_) {
        write32(window + kRect, uint32_t(x_));
        away_ = false;
    }
}

}  // namespace uagfx::win::gamewnd
