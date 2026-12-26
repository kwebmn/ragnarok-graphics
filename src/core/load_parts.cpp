#include "core/load_parts.hpp"

#include <algorithm>
#include <cstdio>

namespace uagfx::loadparts {
namespace {

const char* const kPartWords[] = {"waiting for the game", "its textures made", "its records played",
                                  "its pictures shown", "the new world put up", "the rest"};
const char* const kNoteWords[] = {"its pictures' texels written", "their looks taken", "the old map let go",
                                  "waiting for the card", "the new world taken over"};

std::string msOf(double ms) {
    char b[32];
    std::snprintf(b, sizeof b, ms < 9.95 ? "%.1f" : "%.0f", ms);
    return b;
}

}  // namespace

void Load::begin(const std::string& map, double nowMs) {
    map_ = map;
    from_ = last_ = nowMs;
    std::fill(parts_, parts_ + kParts, Sum{});
    std::fill(notes_, notes_ + kNotes, Sum{});
}

void Load::step(Part part, double nowMs) {
    if (!going()) return;
    Sum& s = parts_[int(part)];
    const double ms = nowMs - last_;
    last_ = nowMs;
    s.ms += ms;
    s.longest = std::max(s.longest, ms);
    ++s.count;
}

void Load::note(Note note, double ms, uint32_t count) {
    if (!going()) return;
    Sum& s = notes_[int(note)];
    s.ms += ms;
    s.count += count;
}

std::string Load::end(double nowMs) {
    if (!going()) return {};
    std::string parts, inside;
    const auto told = [](std::string& list, double ms, const char* words) {
        list += (list.empty() ? "" : ", ") + msOf(ms) + " ms " + words;
    };
    for (int k = 0; k < kParts; ++k) {
        const Sum& s = parts_[k];
        if (!s.count) continue;
        told(parts, s.ms, kPartWords[k]);
        if (k == int(Part::Waiting)) continue;  // as many as the messages
        parts += " (" + std::to_string(s.count) + (s.count > 1 ? ", at most " + msOf(s.longest) : "") + ")";
    }
    told(parts, nowMs - last_, "the map's first picture");
    for (int k = 0; k < kNotes; ++k) {
        if (!notes_[k].count) continue;
        told(inside, notes_[k].ms, kNoteWords[k]);
        inside += " (" + std::to_string(notes_[k].count) + ")";
    }
    std::string out = map_ + "'s load on the renderer's thread, " + msOf(nowMs - from_) + " ms: " + parts;
    if (!inside.empty()) out += "; inside of that " + inside;
    map_.clear();
    return out;
}

}  // namespace uagfx::loadparts
