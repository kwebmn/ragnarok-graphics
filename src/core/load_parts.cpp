#include "core/load_parts.hpp"

#include <algorithm>
#include <cstdio>

namespace uagfx::loadparts {
namespace {

const char* const kPartWords[] = {"waiting for the game", "its textures made", "its records played",
                                  "its pictures shown", "the new world put up", "the rest"};
const char* const kNoteWords[] = {"its pictures' texels written", "their looks taken", "the old map let go",
                                  "waiting for the card", "the new world taken over",
                                  "the room for uploads made larger", "its list begun", "the vertices written",
                                  "its draws", "given to the card", "the textures let go struck off"};
constexpr double kLongRecordMs = 20.0;

std::string msOf(double ms) {
    char b[32];
    std::snprintf(b, sizeof b, ms < 9.95 ? "%.1f" : "%.0f", ms);
    return b;
}

}  // namespace

void Load::begin(const std::string& map, double nowMs) {
    map_ = map;
    from_ = last_ = nowMs;
    longest_.clear();
    recordMs_ = recordAt_ = 0.0;
    std::fill(parts_, parts_ + kParts, Sum{});
    for (Sum* of : {notes_, own_}) std::fill(of, of + kNotes, Sum{});
}

void Load::step(Part part, double nowMs) {
    if (!going()) return;
    Sum& s = parts_[int(part)];
    const double ms = nowMs - last_;
    if (part == Part::Records && ms > recordMs_) {
        recordMs_ = ms, recordAt_ = last_ - from_;
        std::copy(own_, own_ + kNotes, record_);
    }
    std::fill(own_, own_ + kNotes, Sum{});
    last_ = nowMs;
    s.ms += ms;
    s.longest = std::max(s.longest, ms);
    ++s.count;
}

void Load::note(Note note, double ms, uint32_t count) {
    if (!going()) return;
    for (Sum* of : {notes_, own_}) {
        of[int(note)].ms += ms;
        of[int(note)].count += count;
    }
}

std::string Load::inside(const Sum* notes, int count) {
    std::string list;
    for (int k = 0; k < count; ++k)
        if (notes[k].count)
            list += (list.empty() ? "" : ", ") + msOf(notes[k].ms) + " ms " + kNoteWords[k] + " (" +
                    std::to_string(notes[k].count) + ")";
    return list;
}

std::string Load::end(double nowMs) {
    if (!going()) return {};
    std::string parts;
    const auto told = [&parts](double ms, const char* words) {
        parts += (parts.empty() ? "" : ", ") + msOf(ms) + " ms " + words;
    };
    for (int k = 0; k < kParts; ++k) {
        const Sum& s = parts_[k];
        if (!s.count) continue;
        told(s.ms, kPartWords[k]);
        if (k == int(Part::Waiting)) continue;  // as many as the messages
        parts += " (" + std::to_string(s.count) + (s.count > 1 ? ", at most " + msOf(s.longest) : "") + ")";
    }
    told(nowMs - last_, "the map's first picture");
    std::string out = map_ + "'s load on the renderer's thread, " + msOf(nowMs - from_) + " ms: " + parts;
    if (const std::string all = inside(notes_, kOfAll); !all.empty()) out += "; inside of that " + all;
    if (recordMs_ >= kLongRecordMs) {
        longest_ = map_ + "'s load: its longest record " + msOf(recordMs_) + " ms, begun " + msOf(recordAt_) +
                   " ms after the map's name";
        if (const std::string own = inside(record_, kNotes); !own.empty()) longest_ += " - in it " + own;
    }
    map_.clear();
    return out;
}

}  // namespace uagfx::loadparts
