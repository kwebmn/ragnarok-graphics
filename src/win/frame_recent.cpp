#include "win/frame_recent.hpp"

#include <cmath>

#include "core/jerk_log.hpp"
#include "win/log.hpp"
#include "win/profiler.hpp"

namespace uagfx::win::framerecent {
namespace {

framepace::Recent& ring() {
    static framepace::Recent r;
    return r;
}

jerklog::Log& jerks() {
    static jerklog::Log l;
    return l;
}
int g_told = 0;

}  // namespace

void add(const framepace::GameFrame& f) {
    const double now = double(GetTickCount64());
    ring().add(f, now);
    jerklog::Log& l = jerks();
    if (f.ms() >= jerklog::jerkFrom(l.usual()) && g_told < jerklog::kMostLines) {
        LOG_INFO("%s", l.line(f, now).c_str());
        if (++g_told == jerklog::kMostLines) LOG_INFO("jerks: %d told - the rest not", g_told);
    }
    l.frame(f.ms());
    Profiler::get().slowFrom(LONG(std::lround(jerklog::sampleFrom(l.usual()))),
                             LONG(std::lround(jerklog::jerkFrom(l.usual()))));
}

void packet(uint16_t id, const uint8_t* p, size_t size) {
    jerklog::Moment m;
    if (jerklog::momentOf(id, p, size, m)) jerks().note(m, double(GetTickCount64()));
}

std::string around(ULONGLONG atMs, ULONGLONG halfMs) {
    framepace::GameFrame longest;
    uint32_t frames = 0, reads = 0;
    double readMs = 0.0;
    const double at = double(atMs), half = double(halfMs);
    if (!ring().longestBetween(at - half, at + half, longest, frames, reads, readMs)) return {};
    return framepace::eventWords(longest, frames, reads, readMs, 2.0 * half / 1000.0);
}

}  // namespace uagfx::win::framerecent
