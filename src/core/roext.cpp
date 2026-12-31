#include "core/roext.hpp"

#include <cctype>
#include <map>

namespace uagfx::roext {
namespace {

std::string lower(std::string s) {
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string trim(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

// [ROExt]'s keys (lower case) and values, the first of each, as Windows' profile functions find them
std::map<std::string, std::string> roextKeys(const std::string& text) {
    std::map<std::string, std::string> out;
    bool in = false;
    size_t at = 0;
    while (at <= text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        const std::string line = trim(text.substr(at, end - at));
        at = end + 1;
        if (!line.empty() && line[0] == '[') {
            const size_t close = line.find(']');
            in = close != std::string::npos && lower(trim(line.substr(1, close - 1))) == "roext";
            continue;
        }
        const size_t eq = line.find('=');
        if (!in || eq == std::string::npos) continue;
        out.emplace(lower(trim(line.substr(0, eq))), trim(line.substr(eq + 1)));
    }
    return out;
}

// GetPrivateProfileInt: the default for a key not there or empty, else the number it starts with (0 for none)
int profileInt(const std::map<std::string, std::string>& keys, const char* key, int fallback) {
    const auto it = keys.find(lower(key));
    if (it == keys.end() || it->second.empty()) return fallback;
    const std::string& v = it->second;
    size_t i = 0;
    const bool minus = v[0] == '-';
    if (v[0] == '-' || v[0] == '+') ++i;
    long long n = 0;
    for (; i < v.size() && std::isdigit(static_cast<unsigned char>(v[i])) && n < 0x7FFFFFFF; ++i)
        n = n * 10 + (v[i] - '0');
    return int(minus ? -n : n);
}

std::string num(int v) { return std::to_string(v); }
std::string flag(bool v) { return v ? "1" : "0"; }

}  // namespace

Settings fromDinput8Ini(const std::string& text) {
    const std::map<std::string, std::string> k = roextKeys(text);
    Settings s;
    s.minimizeKey = profileInt(k, "MinimizeKey", 0) != 0;
    s.mouseButtons = profileInt(k, "RemapMouseButtons", 1) != 0;
    s.altF4 = profileInt(k, "RemapAltF4", 0) != 0;
    const int cpu = profileInt(k, "AutoFreeCPU", 1);
    s.freeCpu = cpu == 0 ? 0 : cpu <= 1 ? 250 : cpu;
    s.codePage = profileInt(k, "CodePage", -1);
    return s;
}

gamewindow::Settings windowFromDinput8Ini(const std::string& text) {
    const std::map<std::string, std::string> k = roextKeys(text);
    gamewindow::Settings s;
    s.onTop = profileInt(k, "WindowOnTop", 0) != 0;
    s.lock = profileInt(k, "WindowLock", 1) != 0;
    s.x = profileInt(k, "WindowPosX", 0);
    s.y = profileInt(k, "WindowPosY", 0);
    s.width = (profileInt(k, "WindowWidth", 0) + 3) & ~3;
    s.height = profileInt(k, "WindowHeight", 0);
    return s;
}

std::vector<std::pair<std::string, std::string>> iniValues(const Settings& s) {
    return {{"mouse_buttons", flag(s.mouseButtons)}, {"alt_f4", flag(s.altF4)},
            {"minimize_key", flag(s.minimizeKey)},   {"free_cpu", num(s.freeCpu)},
            {"code_page", num(s.codePage)}};
}

bool transform(Message& m, const Settings& s, bool ctrlDown) {
    constexpr uint32_t kKeyDown = 0x100, kKeyUp = 0x101, kSysKeyDown = 0x104, kSysKeyUp = 0x105;
    constexpr uint32_t kF4 = 0x73, kScroll = 0x91, kSnapshot = 0x2C;
    switch (m.message) {
        case kKeyDown:
            if (s.minimizeKey && m.wParam == 'W' && ctrlDown) {
                m.message = 0x112;  // WM_SYSCOMMAND
                m.wParam = 0xF020;  // SC_MINIMIZE
                m.lParam = -1;
                return true;
            }
            return m.wParam != kScroll;
        case kKeyUp: return m.wParam != kScroll;
        case kSysKeyDown:
        case kSysKeyUp:
            if (!s.altF4) return true;
            if (m.wParam == kF4) {
                m.message ^= 4;  // Alt+F4 an F4 of the game's
            } else if (m.wParam == kSnapshot) {
                m.message = kSysKeyDown;  // Alt+Print Screen the Alt+F4 that closes it
                m.wParam = kF4;
            }
            return true;
        case 0x207:  // WM_MBUTTONDOWN, -UP, WM_XBUTTONDOWN, -UP
        case 0x208:
        case 0x20B:
        case 0x20C: {
            if (!s.mouseButtons) return true;
            const bool middle = m.message <= 0x208, down = (m.message & 1) != 0;
            m.wParam = middle ? 0x87u : (m.wParam >> 16) == 2 ? 0x85u : 0x86u;  // F24; X2 F22, X1 F23
            m.message = down ? kKeyDown : kKeyUp;
            return true;
        }
        default: return true;
    }
}

int freeCpuMs(int freeCpu, bool front, bool loading) { return front || loading ? 0 : freeCpu; }

}  // namespace uagfx::roext
