#include <windows.h>

#include "app/check_notify.hpp"
#include "app/client_patch.hpp"
#include "core/recheck.hpp"
#include "win/threads.hpp"

namespace uagfx::app {
namespace {

SRWLOCK g_lock = SRWLOCK_INIT;
recheck::Asked<PatchState> g_asked;  // 3.0.28-beta.35: asked again while open
std::wstring g_dir;

// The answer kept; false: asked again meanwhile. The site silent: what was found before stays
bool finish(const PatchState& s) {
    AcquireSRWLockExclusive(&g_lock);
    const bool done = g_asked.finish(s, !s.check.asked && g_asked.state.kind == PatchState::Done);
    ReleaseSRWLockExclusive(&g_lock);
    return done;
}

std::wstring folder() {
    AcquireSRWLockShared(&g_lock);
    const std::wstring dir = g_dir;
    ReleaseSRWLockShared(&g_lock);
    return dir;
}

DWORD WINAPI ask(void*) {
    PatchState s;
    s.kind = PatchState::Done;
    do {
        s.check = PatchCheck{};
        if (!win::attempt("client files check", [&] { s.check = checkClientPatch(folder()); }))
            s.check.error = "out of memory";
    } while (!finish(s));
    checkDone();
    return 0;
}

}  // namespace

void startClientPatchCheck(const std::wstring& dir, bool quiet) {
    PatchState s;
    s.kind = PatchState::Asking;
    AcquireSRWLockExclusive(&g_lock);
    g_dir = dir;
    const bool start = g_asked.begin(quiet, s);
    ReleaseSRWLockExclusive(&g_lock);
    if (!start) return;
    HANDLE t = win::startThread("client files check", ask);
    if (t) {
        CloseHandle(t);
        return;
    }
    s.kind = PatchState::Done;  // no thread: no patch this time, «Грати» as always
    finish(s);
}

PatchState clientPatchState() {
    AcquireSRWLockShared(&g_lock);
    const PatchState s = g_asked.state;
    ReleaseSRWLockShared(&g_lock);
    return s;
}

}  // namespace uagfx::app
