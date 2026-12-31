#include "core/game_window.hpp"

#include <map>

#include "core/settings/ini_edit.hpp"

namespace uagfx::gamewindow {
namespace {

constexpr uint32_t kLocked = 0x860A0000u;    // WS_POPUP | WS_CLIPSIBLINGS | WS_CLIPCHILDREN | WS_SYSMENU | min box
constexpr uint32_t kCaptioned = 0x06CA0000u;  // WS_CLIPSIBLINGS | WS_CLIPCHILDREN | WS_CAPTION | WS_SYSMENU | min box

std::string flag(bool v) { return v ? "1" : "0"; }

std::string moved(const std::string& ini, bool back) {
    const std::map<std::string, std::string> keys = settings::readIni(ini);
    std::vector<settings::IniEdit> edits;
    for (const Key& k : kKeys) {
        const std::string from = back ? "display" : "roext", to = back ? "roext" : "display";
        const std::string was = back ? k.name : k.old, now = back ? k.old : k.name;
        const auto it = keys.find(from + "." + was);
        if (it == keys.end()) continue;
        if (back || !keys.count(to + "." + now)) edits.push_back({to, now, it->second});
        edits.push_back({from, was, "", true});
    }
    return edits.empty() ? ini : settings::applyIniEdits(ini, edits);
}

}  // namespace

std::vector<std::pair<std::string, std::string>> iniValues(const Settings& s) {
    return {{"window_lock", flag(s.lock)},          {"window_on_top", flag(s.onTop)},
            {"window_x", std::to_string(s.x)},      {"window_y", std::to_string(s.y)},
            {"game_width", std::to_string(s.width)}, {"game_height", std::to_string(s.height)}};
}

std::string keysMoved(const std::string& ini) { return moved(ini, false); }
std::string keysBack(const std::string& ini) { return moved(ini, true); }

bool isGameWindow(uint32_t exStyle, uint32_t style, bool parent, bool menu, bool param) {
    if (exStyle != 0 || parent || menu || param) return false;
    return (style & ~0x00080000u) == 0x02C20000u || style == 0x80020000u;  // the system menu or not; full screen
}

uint32_t styleOf(const Settings& s) { return s.lock ? kLocked : kCaptioned; }

Plan plan(const Settings& s, const int workArea[4], int frameWidth, int frameHeight) {
    Plan p;
    p.style = styleOf(s);
    p.exStyle = s.onTop ? 0x8u : 0u;  // WS_EX_TOPMOST
    if (s.sized()) {  // ROExt's DllMain: its size goes past the lock's work area
        p.place = true;
        p.x = s.x;
        p.y = s.y;
        p.width = ((s.width + 3) & ~3) + frameWidth;
        p.height = s.height + frameHeight;
    } else if (s.lock) {
        p.place = true;
        p.x = workArea[0];
        p.y = workArea[1];
        p.width = (workArea[2] - workArea[0] + 3) & ~3;
        p.height = workArea[3] - workArea[1];
    }
    return p;
}

}  // namespace uagfx::gamewindow
