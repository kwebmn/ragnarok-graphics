#include "app/update.hpp"

#include <windows.h>

#include "app/check_notify.hpp"
#include "app/files.hpp"
#include "app/text.hpp"
#include "app/update_run.hpp"
#include "core/recheck.hpp"
#include "win/threads.hpp"

namespace uagfx::app {
namespace {

SRWLOCK g_lock = SRWLOCK_INIT;
recheck::Asked<UpdateState> g_asked;  // 3.0.28-beta.35: asked again while open

// The answer kept; false: asked again meanwhile (the channel changed)
bool finish(const UpdateState& s) {
    AcquireSRWLockExclusive(&g_lock);
    const bool done = g_asked.finish(s, s.kind == UpdateState::Failed && g_asked.state.kind == UpdateState::Done);
    ReleaseSRWLockExclusive(&g_lock);
    return done;
}

UpdateState askNow() {
    CheckResult c;
    // 3.0.29-beta.47: no memory for it - a check that failed, not one without end
    if (!win::attempt("update check", [&] { c = checkNow(exeFolder()); })) c.error = "out of memory";
    UpdateState s;
    s.kind = c.ok ? UpdateState::Done : UpdateState::Failed;
    s.latest = c.branch.package.version;
    s.offer = c.offer;
    s.back = c.back;
    s.channel = c.channel;
    s.branch = c.branch;
    s.error = c.error;
    return s;
}

DWORD WINAPI check(void*) {
    while (!finish(askNow())) {
    }
    checkDone();
    return 0;
}

}  // namespace

void startUpdateCheck(bool quiet) {
    UpdateState s;
    s.kind = UpdateState::Checking;
    AcquireSRWLockExclusive(&g_lock);
    const bool start = g_asked.begin(quiet, s);
    ReleaseSRWLockExclusive(&g_lock);
    if (!start) return;
    HANDLE t = win::startThread("update check", check);
    if (t) {
        CloseHandle(t);
        return;
    }
    s.kind = UpdateState::Failed;
    s.error = "no thread for it";
    finish(s);
}

UpdateState updateState() {
    AcquireSRWLockShared(&g_lock);
    const UpdateState s = g_asked.state;
    ReleaseSRWLockShared(&g_lock);
    return s;
}

}  // namespace uagfx::app
