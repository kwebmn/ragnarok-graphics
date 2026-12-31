#include <windows.h>

#include "app/check_notify.hpp"
#include "app/launcher.hpp"
#include "core/recheck.hpp"
#include "win/threads.hpp"

namespace uagfx::app {
namespace {

SRWLOCK g_lock = SRWLOCK_INIT;
recheck::Asked<LauncherState> g_asked;  // 3.0.28-beta.35: asked again while open, the language changed meanwhile
settings::Lang g_lang = settings::Lang::En;

// The answer kept; false: asked again meanwhile. No answer: «server unreachable», the news read before stay
bool finish(LauncherState s) {
    AcquireSRWLockExclusive(&g_lock);
    if (s.kind == LauncherState::Failed) s.info.news = g_asked.state.info.news;
    const bool done = g_asked.finish(s, false);
    ReleaseSRWLockExclusive(&g_lock);
    return done;
}

settings::Lang language() {
    AcquireSRWLockShared(&g_lock);
    const settings::Lang l = g_lang;
    ReleaseSRWLockShared(&g_lock);
    return l;
}

LauncherState askNow() {
    LauncherState s;
    if (win::attempt("launcher news", [&] { s = launcherNow(language()); })) return s;
    s.kind = LauncherState::Failed;
    s.error = "out of memory";
    return s;
}

DWORD WINAPI ask(void*) {
    while (!finish(askNow())) {
    }
    checkDone();
    return 0;
}

}  // namespace

void startLauncherCheck(settings::Lang l, bool quiet) {
    LauncherState s;
    s.kind = LauncherState::Asking;
    AcquireSRWLockExclusive(&g_lock);
    g_lang = l;
    const bool start = g_asked.begin(quiet, s);
    ReleaseSRWLockExclusive(&g_lock);
    if (!start) return;
    HANDLE t = win::startThread("launcher news", ask);
    if (t) {
        CloseHandle(t);
        return;
    }
    s.kind = LauncherState::Failed;
    s.error = "no thread for it";
    finish(s);
}

LauncherState launcherState() {
    AcquireSRWLockShared(&g_lock);
    const LauncherState s = g_asked.state;
    ReleaseSRWLockShared(&g_lock);
    return s;
}

}  // namespace uagfx::app
