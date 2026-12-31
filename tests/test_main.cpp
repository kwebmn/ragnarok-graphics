#include <algorithm>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

#include "test.hpp"

namespace {

const char* g_running = nullptr;

// A crashing test would otherwise take the whole report with it: name it and fail the run.
void onCrash(int sig) {
    std::printf("CRASH %s (signal %d)\n", g_running ? g_running : "?", sig);
    std::fflush(stdout);
    _exit(3);
}

}  // namespace

namespace t {
std::vector<Case>& registry() {
    static std::vector<Case> cases;
    return cases;
}
int failures = 0;
}  // namespace t

namespace {

// 2026-12-31 (the owner: «что-то очень долго проходят проверки»): the tests over several processes, each taking the
// next one not taken yet. A process of its own, not a thread: the tests share statics and t::failures.
struct Shared {
    std::atomic<int> next{0};
    std::atomic<int> failures{0};
    std::atomic<int> ran{0};
};

// The windows' tests share RmlUi with its fonts and documents: one after another in one process, as they are written
using Unit = std::vector<const t::Case*>;
std::vector<Unit> unitsOf(const std::vector<const t::Case*>& cases) {
    std::vector<Unit> units(1);
    for (const t::Case* c : cases) {
        if (!std::strncmp(c->name, "uikit_", 6))
            units[0].push_back(c);
        else
            units.push_back({c});
    }
    return units;
}

void work(const std::vector<Unit>& units, Shared& s, bool times) {
    Unit now;
    for (size_t k = 0;; ++k) {
        while (k >= now.size()) {
            const int i = s.next.fetch_add(1);
            if (i >= int(units.size())) return;
            now = units[size_t(i)];
            k = 0;
        }
        const t::Case& c = *now[k];
        const int before = t::failures;
        g_running = c.name;
        const auto from = std::chrono::steady_clock::now();
        c.fn();
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count();
        s.ran.fetch_add(1);
        s.failures.fetch_add(t::failures - before);
        if (times) std::printf("%9.1f ms %s\n", ms, c.name);
        std::printf("%s %s\n", t::failures == before ? "PASS" : "FAIL", c.name);
        std::fflush(stdout);
    }
}

}  // namespace

// uagfx_tests [NAMEPART] [-jN] [--times]: -j1 = all in this process, as before (a debugger, an order that matters)
int main(int argc, char** argv) {
    std::signal(SIGSEGV, onCrash);
    std::signal(SIGABRT, onCrash);
    std::signal(SIGFPE, onCrash);
    const char* filter = "";
    bool times = false;
    int jobs = std::clamp(int(sysconf(_SC_NPROCESSORS_ONLN)) / 2, 1, 8);
    for (int i = 1; i < argc; ++i) {
        if (!std::strncmp(argv[i], "-j", 2))
            jobs = std::clamp(std::atoi(argv[i] + 2), 1, 64);
        else if (!std::strcmp(argv[i], "--times"))
            times = true;
        else
            filter = argv[i];
    }
    std::vector<const t::Case*> cases;
    for (const t::Case& c : t::registry())
        if (!*filter || std::strstr(c.name, filter)) cases.push_back(&c);
    if (cases.empty()) {
        std::printf("0 tests, 0 failed checks\nno tests match '%s'\n", filter);
        return 2;
    }
    void* at = mmap(nullptr, sizeof(Shared), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (at == MAP_FAILED) return 2;
    Shared& s = *new (at) Shared;
    jobs = std::min(jobs, int(cases.size()));
    std::vector<Unit> units = unitsOf(cases);
    if (jobs <= 1) units.assign(1, cases);  // all of them, in their order
    int broken = 0;
    if (jobs <= 1) {
        work(units, s, times);
    } else {
        std::fflush(stdout);
        std::vector<pid_t> kids;
        for (int i = 0; i < jobs; ++i) {
            const pid_t kid = fork();
            if (kid == 0) {
                work(units, s, times);
                std::fflush(stdout);
                _exit(0);
            }
            if (kid < 0) break;
            kids.push_back(kid);
        }
        if (kids.empty()) work(units, s, times);
        for (const pid_t kid : kids) {
            int status = 0;
            waitpid(kid, &status, 0);
            if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) ++broken;
        }
    }
    const int ran = s.ran, failures = s.failures;
    const int all = int(cases.size());
    if (ran != all) std::printf("CRASH: %d of %d tests did not end\n", all - ran, all);
    std::printf("%d tests, %d failed checks\n", ran, failures);
    return broken || failures || ran != all ? 1 : 0;
}
