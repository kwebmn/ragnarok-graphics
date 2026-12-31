#include "core/jerk_log.hpp"

#include <algorithm>
#include <cstdarg>
#include <cstdio>

namespace uagfx::jerklog {

namespace {

std::string format(const char* pattern, ...) __attribute__((format(printf, 1, 2)));

std::string format(const char* pattern, ...) {
    char text[256];
    va_list args;
    va_start(args, pattern);
    std::vsnprintf(text, sizeof text, pattern, args);
    va_end(args);
    return text;
}

std::string nameOf(const Moment& m) {
    switch (m.kind) {
        case Kind::Cast: return format("the skill %d begun", m.id);
        case Kind::Skill: return format("the skill %d", m.id);
        case Kind::Unit: return format("a unit of the class %d", m.id);
        case Kind::GroundUnit: return format("a ground unit 0x%02X", unsigned(m.id));
        case Kind::Effect: return format("the effect %d", m.id);
        case Kind::Map: return "the map changed";
    }
    return "";
}

constexpr size_t kMostTold = 8;

}  // namespace

bool momentOf(uint16_t packet, const uint8_t* p, size_t size, Moment& out) {
    size_t at = 0;
    switch (packet) {
        case 0x013e: out.kind = Kind::Cast, at = 14; break;
        case 0x01de:
        case 0x0114:
        case 0x011a:
        case 0x0117: out.kind = Kind::Skill, at = 2; break;
        case 0x007c: out.kind = Kind::Unit, at = 20; break;
        case 0x0078:
        case 0x007b: out.kind = Kind::Unit, at = 14; break;
        case 0x022a:
        case 0x022b:
        case 0x022c: out.kind = Kind::Unit, at = 16; break;
        case 0x01f3: out.kind = Kind::Effect, at = 6; break;
        case 0x011f:
        case 0x01c9: out.kind = Kind::GroundUnit, at = 14; break;
        case 0x0091: out = {Kind::Map, 0}; return p != nullptr;
        default: return false;
    }
    const size_t bytes = out.kind == Kind::GroundUnit ? 1 : 2;
    if (!p || size < at + bytes) return false;
    out.id = bytes == 1 ? p[at] : p[at] | p[at + 1] << 8;
    return true;
}

void Log::note(Moment m, double atMs) {
    const Seen s{m, atMs, known_.insert({m.kind, m.id}).second};
    if (ring_.size() < kKept) {
        ring_.push_back(s);
        return;
    }
    ring_[next_] = s;
    next_ = (next_ + 1) % kKept;
}

void Log::frame(double ms) { usual_ += (std::min(ms, 100.0) - usual_) * 0.02; }

std::string Log::line(const framepace::GameFrame& f, double endMs) const {
    std::string line = format("a jerk: %.1f ms (%.1f usual) - the game's own %.1f", f.ms(), usual_, f.made);
    if (f.ran >= 0.0) line += format(" (ran %.1f)", f.ran);
    line += format(", ours %.1f, the renderer's %.1f; %u draws", f.own, f.renderer, f.draws);
    if (f.sentMb >= 0.05) line += format("; %.1f MB sent", f.sentMb);
    if (f.full) line += format(" (no room for %u messages, %.1f ms)", f.full, f.roomMs);
    if (f.reads)
        line += format("; %u archive reads %.1f ms, the slowest %.120s %.1f", f.reads, f.readMs, f.slowest.c_str(),
                       f.slowestMs);
    // the same things together, by the newest of each
    struct Told {
        Seen seen;
        int times = 0;
    };
    std::vector<Told> told;
    for (const Seen& s : ring_) {
        if (s.at < endMs - kBeforeMs || s.at > endMs) continue;
        const auto it = std::find_if(told.begin(), told.end(), [&s](const Told& t) {
            return t.seen.what.kind == s.what.kind && t.seen.what.id == s.what.id;
        });
        if (it == told.end()) {
            told.push_back({s, 1});
            continue;
        }
        ++it->times;
        it->seen.at = std::max(it->seen.at, s.at);
        it->seen.first = it->seen.first || s.first;
    }
    if (told.empty()) return line + format("; nothing of the server's in the %.1f s before", kBeforeMs / 1000.0);
    std::stable_sort(told.begin(), told.end(), [](const Told& a, const Told& b) { return a.seen.at > b.seen.at; });
    for (size_t i = 0; i < told.size() && i < kMostTold; ++i) {
        const Told& t = told[i];
        line += (i ? ", " : "; ") + nameOf(t.seen.what);
        if (t.times > 1) line += format(" x%d", t.times);
        line += format(" (%.2f s before%s)", (endMs - t.seen.at) / 1000.0,
                       t.seen.first ? ", the first of this game" : "");
    }
    if (told.size() > kMostTold) line += format(" and %u more", unsigned(told.size() - kMostTold));
    return line;
}

double jerkFrom(double usualMs) { return std::max(30.0, usualMs * 1.8); }
double sampleFrom(double usualMs) { return std::max(22.0, usualMs * 1.4); }

}  // namespace uagfx::jerklog
