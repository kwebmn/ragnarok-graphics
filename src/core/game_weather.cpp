#include "core/game_weather.hpp"

#include <algorithm>

#include "core/climate.hpp"
#include "core/trees.hpp"

namespace uagfx::game_weather {
namespace {

std::string lowerAscii(std::string_view s) {
    std::string out(s);
    for (char& c : out)
        if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
    return out;
}

// the map's name as the driver knows it ("prontera"): small letters, no «.rsw»
std::string mapKey(std::string_view name) {
    std::string m = lowerAscii(name);
    if (m.size() > 4 && m.compare(m.size() - 4, 4, ".rsw") == 0) m.resize(m.size() - 4);
    return m;
}

// The game's own split (uaRO.exe FUN_004fe760, as tests/test_server_item_names' gameTokens): a '#' ends a token unless
// the token starts with «//» (a note to the line's end); '\r' ends a line, its unended rest left; '\n' starts the next
std::vector<std::string_view> tokensOf(std::string_view text) {
    std::vector<std::string_view> out;
    size_t start = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (c == '\n' || c == '\r') {
            start = i + 1;
        } else if (c == '#' && text.substr(start, 2) != "//") {
            out.push_back(text.substr(start, i - start));
            start = i + 1;
        }
    }
    return out;
}

}  // namespace

std::vector<std::string> mapsWith(std::string_view etcinfo, std::string_view kind) {
    // FUN_004f3330: «weather» takes the two words after it (the map's file, the weather's word), byte by byte as the
    // game compares them; the other keys («loadingscreen», «event») read the word after them and go on from it
    const std::vector<std::string_view> t = tokensOf(etcinfo);
    std::vector<std::string> out;
    for (size_t i = 0; i < t.size(); ++i) {
        if (t[i] != "weather" || i + 2 >= t.size()) continue;
        const std::string map = mapKey(t[i + 1]);
        if (t[i + 2] == kind && !map.empty() && std::find(out.begin(), out.end(), map) == out.end())
            out.push_back(map);
        i += 2;
    }
    return out;
}

bool sakuraHidden(const std::string& map, int month, bool on, const std::vector<std::string>& clientMaps) {
    if (!on || map.empty()) return false;
    const std::string m = mapKey(map);
    if (std::find(clientMaps.begin(), clientMaps.end(), m) == clientMaps.end()) return false;
    if (climate::of(m) == climate::Winter::None) return false;  // a land with no seasons: as the game shows it
    return trees::seasonOf(m, month) != trees::Season::Blossom;
}

}  // namespace uagfx::game_weather
