#include "core/pick_card.hpp"

#include <algorithm>
#include <cctype>

#include "core/settings/search.hpp"

namespace uagfx::pickcard {

std::vector<int> shownOf(const std::vector<Entry>& entries, const std::string& search) {
    std::vector<int> out;
    const std::string want = settings::foldCase(search);
    for (size_t i = 0; i < entries.size(); ++i)
        if (want.empty() || settings::foldCase(entries[i].name).find(want) != std::string::npos) out.push_back(int(i));
    return out;
}

int stepShown(const std::vector<int>& shown, int selected, int dir) {
    if (shown.empty()) return -1;
    if (selected < 0) return shown.front();
    if (dir > 0) {
        for (const int at : shown)
            if (at > selected) return at;
        return std::find(shown.begin(), shown.end(), selected) != shown.end() ? selected : shown.back();
    }
    for (auto it = shown.rbegin(); it != shown.rend(); ++it)
        if (*it < selected) return *it;
    return std::find(shown.begin(), shown.end(), selected) != shown.end() ? selected : shown.front();
}

int autoChoice(size_t entries, int chosen) {
    (void)chosen;  // one row: whatever the list says, it is that one
    return entries == 1 ? 0 : -1;
}

Place placeOf(const std::map<std::string, std::string>& names, const std::string& row) {
    std::string code;
    for (const char c : row) code += char(std::tolower(static_cast<unsigned char>(c)));
    for (const char* end : {".gat", ".rsw"})
        if (code.size() > 4 && code.compare(code.size() - 4, 4, end) == 0) code.resize(code.size() - 4);
    const auto named = names.find(code);
    if (named == names.end() || named->second.empty()) return Place{row, ""};
    std::string name;
    for (size_t i = 0; i < named->second.size(); ++i) {
        name += named->second[i];
        if (named->second[i] == ',' && i + 1 < named->second.size() && named->second[i + 1] != ' ') name += ' ';
    }
    return Place{name, code};
}

}  // namespace uagfx::pickcard
