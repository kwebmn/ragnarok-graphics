#include "host/gpu_priority.hpp"

#include <windows.h>

#include "core/gpu_priority.hpp"
#include "win/log.hpp"

namespace uagfx::host::gpuprio {
namespace {

namespace gp = uagfx::gpuprio;

// gdi32's D3DKMTSetProcessSchedulingPriorityClass (Windows Vista and later): an NTSTATUS, 0 done
using SetClassFn = LONG(WINAPI*)(HANDLE, int);

struct State {
    bool loaded = false, failed = false, highRefused = false;
    SetClassFn set = nullptr;
    gp::Class now = gp::Class::Normal;  // Windows' own at the start
    int told = 0;
};

State& state() {
    static State s;
    return s;
}

bool load(State& s) {
    if (s.loaded) return s.set != nullptr;
    s.loaded = true;
    HMODULE gdi = GetModuleHandleA("gdi32.dll");
    if (!gdi) gdi = LoadLibraryA("gdi32.dll");
    if (gdi)
        s.set = reinterpret_cast<SetClassFn>(
            reinterpret_cast<void*>(GetProcAddress(gdi, "D3DKMTSetProcessSchedulingPriorityClass")));
    if (!s.set) LOG_INFO("gpu priority: this Windows has no D3DKMTSetProcessSchedulingPriorityClass - "
                         "[renderer] gpu_priority does nothing here");
    return s.set != nullptr;
}

}  // namespace

void frame(bool on, bool foreground) {
    State& s = state();
    const gp::Class want = gp::wanted(on, foreground, s.highRefused);
    if (want == s.now || s.failed) return;
    if (!load(s)) {
        s.failed = true;
        return;
    }
    LONG status = s.set(GetCurrentProcess(), int(want));
    gp::Class got = want;
    if (status != 0 && want == gp::Class::High) {  // Windows' refusal of HIGH: ABOVE_NORMAL from now on
        s.highRefused = true;
        LOG_INFO("gpu priority: Windows refused HIGH for the renderer (status 0x%08lx) - ABOVE_NORMAL instead",
                 static_cast<unsigned long>(status));
        got = gp::wanted(on, foreground, true);
        status = s.set(GetCurrentProcess(), int(got));
    }
    if (status != 0) {
        s.failed = true;
        LOG_INFO("gpu priority: Windows refused %s for the renderer (status 0x%08lx) - left as Windows has it",
                 gp::nameOf(got), static_cast<unsigned long>(status));
        return;
    }
    s.now = got;
    if (s.told++ < 40)
        LOG_INFO("gpu priority: the renderer's process at the card %s ([renderer] gpu_priority = %d, the game %s)",
                 gp::nameOf(got), on ? 1 : 0, foreground ? "in front" : "behind other windows");
}

}  // namespace uagfx::host::gpuprio
