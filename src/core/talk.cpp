#include "core/talk.hpp"

#include <algorithm>

#include "core/chat_line.hpp"
#include "core/chat_panel.hpp"

namespace uagfx::talk {
namespace {

constexpr size_t kLongestName = 24;     // the game's names, in letters
constexpr uint32_t kLongestRow = 255;  // bytes; the limit is 35, a string being changed may say anything
const char* const kSays = " : ";

bool beginsWithSpeaker(const std::string& text, const std::vector<std::string>& names) {
    const size_t says = text.find(kSays);
    if (says == std::string::npos || says == 0) return false;
    const std::string who = text.substr(0, says);
    bool known = false;
    for (const std::string& name : names) {
        if (name == who) return true;
        known = known || !name.empty();
    }
    return !known && chatline::lettersOf(who) <= kLongestName;
}

bool endsWith(const std::string& text, const std::string& end) {
    return text.size() >= end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0;
}

}  // namespace

std::vector<Line> joined(const std::vector<Line>& rows, size_t limit, const std::vector<std::string>& names) {
    std::vector<Line> out;
    bool goesOn = false;  // the row before was cut
    for (const Line& row : rows) {
        if (goesOn && row.rgb == out.back().rgb && !beginsWithSpeaker(row.text, names)) out.back().text += row.text;
        else out.push_back(row);
        goesOn = !row.text.empty() &&
                 (row.text.back() == ' ' || (limit > 0 && chatline::lettersOf(row.text) >= limit));
    }
    return out;
}

size_t added(const std::vector<Line>& was, const std::vector<Line>& now) {
    for (size_t gone = 0; gone < was.size(); ++gone) {  // so many of its first lines the game has let go
        const size_t kept = was.size() - gone;
        if (kept > now.size()) continue;
        const Line &old = was[gone], &first = now.front();
        if (old.rgb != first.rgb || first.text.empty() != old.text.empty() || !endsWith(old.text, first.text)) continue;
        if (std::equal(was.begin() + long(gone) + 1, was.end(), now.begin() + 1)) return now.size() - kept;
    }
    return now.size();
}

const std::vector<Line>& Reader::lines(std::vector<uint32_t> strings, std::vector<uint32_t> colours, size_t limit,
                                       const std::vector<std::string>& names, unsigned codePage, const Game& game) {
    const size_t all = strings.size() / 4, from = all > kMostRows ? all - kMostRows : 0;
    const auto letters = [&](size_t i) {
        const std::string s = game.letters(strings[i * 4 + 1], std::min(strings[i * 4 + 2], kLongestRow));
        return s.substr(0, s.find('\0'));
    };
    std::string first = all ? letters(from) : std::string(), last = all ? letters(all - 1) : std::string();
    bool same = strings == strings_ && colours == colours_ && first == first_ && last == last_ && limit == limit_ &&
                codePage == codePage_;
    for (const std::string& name : names)
        if (std::find(names_.begin(), names_.end(), name) == names_.end())
            names_.push_back(name), same = false;
    if (same) return lines_;
    std::vector<Line> rows;
    for (size_t i = from; i < all; ++i)
        rows.push_back(Line{game.utf8(letters(i)), i < colours.size() ? chatpanel::gameRgb(colours[i]) : 0});
    lines_ = joined(rows, limit, names_);
    strings_ = std::move(strings), colours_ = std::move(colours);
    first_ = std::move(first), last_ = std::move(last);
    limit_ = limit, codePage_ = codePage;
    return lines_;
}

}  // namespace uagfx::talk
