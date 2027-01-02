#include "core/ui_theme.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace uagfx::uitheme {
namespace {

struct Rgb {
    float r, g, b;
};

Rgb of(uint32_t c) { return {float((c >> 16) & 0xFF) / 255, float((c >> 8) & 0xFF) / 255, float(c & 0xFF) / 255}; }
uint32_t to(Rgb c) {
    const auto ch = [](float v) { return uint32_t(std::lround(std::clamp(v, 0.0f, 1.0f) * 255)); };
    return ch(c.r) << 16 | ch(c.g) << 8 | ch(c.b);
}
float lum(Rgb c) { return 0.2126f * c.r + 0.7152f * c.g + 0.0722f * c.b; }
float chroma(Rgb c) { return std::max({c.r, c.g, c.b}) - std::min({c.r, c.g, c.b}); }

std::string trimmed(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

bool hex(const std::string& s, uint32_t& out) {  // "#RRGGBB" exactly
    if (s.size() != 7 || s[0] != '#') return false;
    for (size_t i = 1; i < 7; ++i)
        if (!std::isxdigit(static_cast<unsigned char>(s[i]))) return false;
    out = uint32_t(std::strtoul(s.c_str() + 1, nullptr, 16));
    return true;
}

constexpr uint32_t kGold = 0xE6CB8A, kBlue = 0x2F5FD0, kInk = 0x181C26;
constexpr uint32_t kNoWord = 0xFFFFFFFFu;
// the light ground's colours: no lighter than this, to be read on it (3.0.24-beta.33, R-8BCJAH: 0.38, was 0.45 - the
// chat's yellow and green faint on the light glass)
constexpr float kReadable = 0.38f;
constexpr float kQuietWord = 0.42f;  // 3.0.24-beta.36: a grey word in the light theme no lighter

uint32_t drawn(const Theme& t, uint32_t rgb);  // the theme's colour for `rgb`, no own colour

// 3.0.27-beta.14 (RO Classic+ idea 13): the own colour of `role` (0: none)
uint32_t ownOf(const Theme& t, themecolours::Role role) {
    return size_t(role) < themecolours::kRoles ? t.own[size_t(role)] : 0;
}

bool anyOwn(const Theme& t) {
    for (const uint32_t c : t.own)
        if (c) return true;
    return false;
}

// The style property the colour at `pos` stands in («border-left», «color»...): the declaration's name before its «:»
std::string propertyAt(const std::string& text, size_t pos) {
    const size_t from = text.find_last_of(";{}", pos);
    const size_t start = from == std::string::npos ? 0 : from + 1, colon = text.find(':', start);
    if (colon == std::string::npos || colon > pos) return "";
    return trimmed(text.substr(start, colon - start));
}

float hue(Rgb c) {  // degrees
    const float mx = std::max({c.r, c.g, c.b}), d = mx - std::min({c.r, c.g, c.b});
    if (d <= 0) return 0;
    float h = mx == c.r ? (c.g - c.b) / d : mx == c.g ? 2 + (c.b - c.r) / d : 4 + (c.r - c.g) / d;
    h *= 60;
    return h < 0 ? h + 360 : h;
}

// The gold the windows are drawn with (#e6cb8a, #c9a55b, #f3c653...): not the oranges (warnings), not the browns
bool gold(Rgb c) {
    const float mx = std::max({c.r, c.g, c.b});
    if (mx < 0.3f || chroma(c) / mx <= 0.25f) return false;
    const float h = hue(c);
    return h >= 36 && h <= 50;
}

// A gold in the accent: as much lighter or darker than the accent as it is than the windows' gold
uint32_t accented(Rgb c, uint32_t accent) {
    const Rgb a = of(accent);
    const float la = lum(a), k = lum(c) / lum(of(kGold)), want = la * k;
    if (want <= la || la >= 1) return to({a.r * k, a.g * k, a.b * k});
    const float w = std::clamp((want - la) / (1 - la), 0.0f, 1.0f);  // lighter: toward white
    return to({a.r + (1 - a.r) * w, a.g + (1 - a.g) * w, a.b + (1 - a.b) * w});
}

// The spec's light: the windows' and cards' ground #f6f8fc, the cells white (and the dark insets), the words #181c26
const std::unordered_map<uint32_t, uint32_t>& lightAnchors() {
    static const std::unordered_map<uint32_t, uint32_t> m = {
        {0x10141C, 0xF6F8FC}, {0x161B22, 0xF6F8FC}, {0x1B1D24, 0xFFFFFF}, {0x000000, 0xFFFFFF},
        {0xFFFFFF, kInk},     {0xEEF2F8, kInk},     {0xECEFF5, kInk},
        // 3.0.24-beta.55 (the audit 28.11, H8): the cells' own near-whites - a white ground, an ink line (lightAlphas)
        {0xFFFFFE, 0xFFFFFF}, {0xFFFFFD, kInk},
        // 3.0.24-beta.55 (the audit 28.11, C9: «Емоції»'s white emotes faint on white cells): a picture cell's mid grey
        {0xFFFFFC, 0x5B6170}};
    return m;
}

const std::unordered_map<uint32_t, float>& lightAlphas() {  // 3.0.24-beta.55
    static const std::unordered_map<uint32_t, float> m = {{0xFFFFFE, 0.6f}, {0xFFFFFD, 0.25f}, {0xFFFFFC, 0.4f}};
    return m;
}

// 3.0.29-beta.44 (the audit, task 19): a colour in a style's text, found by hand - 5 MB of the interface's texts took
// std::regex 139 ms, 3 ms so
struct Colour {
    size_t at = std::string::npos;  // its «#», npos none
    int digits = 0;                 // 6, or 8 with its alpha
};

// The colour that begins at `at` (its «#»), a word's end after its digits
int colourDigits(const std::string& text, size_t at) {
    size_t n = 0, hex = 0;
    for (size_t i = at + 1; i < text.size(); ++i, ++n) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (c >= 0x80 || (!std::isalnum(c) && c != '_')) break;
        if (n == hex && std::isxdigit(c)) ++hex;
        if (n > 8) return 0;
    }
    return n == hex && (n == 6 || n == 8) ? int(n) : 0;
}

Colour nextColour(const std::string& text, size_t from) {
    for (size_t at = text.find('#', from); at != std::string::npos; at = text.find('#', at + 1))
        if (const int digits = colourDigits(text, at)) return {at, digits};
    return {};
}

bool space(char c) { return c == ' ' || (c >= '\t' && c <= '\r'); }

// Each number right after `key` («border-radius:», spaces between them) `k` times as big
std::string scaled(const std::string& text, const std::string& key, float k) {
    if (k == 1) return text;
    std::string out;
    size_t from = 0;
    for (size_t at = text.find(key); at != std::string::npos; at = text.find(key, at + 1)) {
        size_t a = at + key.size();
        while (a < text.size() && space(text[a])) ++a;
        size_t b = a;
        while (b < text.size() && ((text[b] >= '0' && text[b] <= '9') || text[b] == '.')) ++b;
        if (a == b) continue;
        char number[24];
        std::snprintf(number, sizeof number, "%g", double(std::strtof(text.substr(a, b - a).c_str(), nullptr) * k));
        out.append(text, from, a - from);
        out += number;
        from = b;
    }
    out.append(text, from, std::string::npos);
    return out;
}

// The text's colours through the theme; `word` (not kNoWord): the grey words' («color:») colour
std::string recoloured(const Theme& t, const std::string& text, uint32_t word) {
    std::string out;
    out.reserve(text.size());
    size_t from = 0;
    for (Colour m = nextColour(text, 0); m.at != std::string::npos; m = nextColour(text, from)) {
        const size_t pos = m.at, past = m.at + 1 + size_t(m.digits);
        out.append(text, from, pos - from);
        from = past;
        // 3.0.24-beta.30: a shadow's colour stays (ua-shadow(...)'s black would come out white in the light theme)
        const size_t shadow = text.rfind("ua-shadow(", pos);
        if (shadow != std::string::npos && text.find(')', shadow) > pos) {
            out.append(text, pos, past - pos);
            continue;
        }
        const uint32_t rgb = uint32_t(std::strtoul(text.substr(pos + 1, 6).c_str(), nullptr, 16));
        // 3.0.27-beta.14: the own colour of the role it plays where it stands (an edge's white, a hover's white)
        const uint32_t own = ownOf(t, themecolours::roleOf(propertyAt(text, pos), rgb));
        uint32_t c = own ? own & 0xFFFFFF : drawn(t, rgb);
        if (!own && word != kNoWord && chroma(of(rgb)) <= 0.18f) {
            size_t k = pos;  // the property before: «color:» alone (not «background-color:»)
            while (k > 0 && (text[k - 1] == ' ' || text[k - 1] == '\t')) --k;
            if (k > 0 && text[k - 1] == ':') {
                size_t e = k - 1;
                while (e > 0 && text[e - 1] == ' ') --e;
                size_t s = e;
                while (s > 0 && (std::isalnum(static_cast<unsigned char>(text[s - 1])) || text[s - 1] == '-')) --s;
                if (text.compare(s, e - s, "color") == 0) c = word;
            }
        }
        char b[16];
        std::snprintf(b, sizeof b, "#%06x", unsigned(c));
        out += b;
        // 3.0.24-beta.33: a light ground less see-through (groundAlpha)
        std::string alpha = text.substr(pos + 7, size_t(m.digits - 6));
        if (own) {  // an own colour: its alpha as drawn
        } else if (const auto anchor = t.alphas.find(rgb & 0xFFFFFF); anchor != t.alphas.end() && !alpha.empty()) {
            char ab[4];  // 3.0.24-beta.55: the anchor's own alpha in this look
            std::snprintf(ab, sizeof ab, "%02x", int(std::lround(anchor->second * 255)) & 0xFF);
            alpha = ab;
        } else if (!alpha.empty()) {
            const float a = float(std::strtoul(alpha.c_str(), nullptr, 16)) / 255.0f, lifted = groundAlpha(t, rgb, a);
            if (lifted != a) {
                char ab[4];
                std::snprintf(ab, sizeof ab, "%02x", int(std::lround(lifted * 255)) & 0xFF);
                alpha = ab;
            }
        }
        out += alpha;
    }
    out.append(text, from, std::string::npos);
    return out;
}

// A rule's body on a solid ground (its «background-color:» 60 % or more; a faint one is a tint of the window's
// ground): the accent's gold, or (3.0.24-beta.30) in the light theme a colour that means something - a red or green
// button: its grey words light or dark by that ground as the theme draws it; otherwise kNoWord
uint32_t wordOnGround(const Theme& t, const std::string& body) {
    if (t.greys == Greys::Keep && !t.accent) return kNoWord;
    static const std::string kGround = "background-color:";
    size_t at = std::string::npos;
    int digits = 0;
    for (size_t p = body.find(kGround); p != std::string::npos && !digits; p = body.find(kGround, p + 1)) {
        const char before = p ? body[p - 1] : ' ';
        if (before == '-' || (before >= 'a' && before <= 'z')) continue;  // another property's end
        at = p + kGround.size();
        while (at < body.size() && space(body[at])) ++at;
        if (at < body.size() && body[at] == '#') digits = colourDigits(body, at);
    }
    if (!digits) return kNoWord;
    if (digits == 8 && std::strtoul(body.substr(at + 7, 2).c_str(), nullptr, 16) < 0x99) return kNoWord;
    const uint32_t rgb = uint32_t(std::strtoul(body.substr(at + 1, 6).c_str(), nullptr, 16));
    const Rgb c = of(rgb);
    if (t.accent && gold(c)) return lum(of(accented(c, t.accent))) > 0.55f ? kInk : 0xFFFFFF;
    if (t.greys == Greys::Keep || chroma(c) <= 0.18f) return kNoWord;  // dark: as drawn; a grey ground: the greys'
    return lum(of(drawn(t, rgb))) > 0.55f ? kInk : 0xFFFFFF;
}

uint32_t drawn(const Theme& t, uint32_t rgb) {
    rgb &= 0xFFFFFF;
    const auto it = t.exact.find(rgb);
    if (it != t.exact.end()) return it->second;
    const Rgb c = of(rgb);
    if (t.accent && gold(c)) return accented(c, t.accent);
    if (t.greys == Greys::Keep) return rgb;
    const float l = lum(c);
    if (chroma(c) > 0.18f) {  // a colour that means something (HP, SP, warnings) stays, dark enough to read
        if (l <= kReadable) return rgb;
        const float k = kReadable / l;
        return to({c.r * k, c.g * k, c.b * k});
    }
    // Light: the greys turned over (the dark grounds light, the light words dark), their tint kept; 3.0.24-beta.36
    // (the laptop's run: «Речі»'s quiet tabs 2.7:1 on the light): a grey word (0.4 and lighter) no lighter than 0.42
    float m = std::clamp(0.976f - 1.097f * (l - 0.13f), 0.06f, 0.985f);
    if (l >= 0.4f) m = std::min(m, kQuietWord);
    return to({m + (c.r - l) * 0.8f, m + (c.g - l) * 0.8f, m + (c.b - l) * 0.8f});
}

}  // namespace

Theme named(const std::string& name) {
    if (name != "light") return Theme{};
    Look look;
    look.tone = Tone::Light;
    return themeFor(look, Group::Windows);
}

Theme themeFor(const Look& look, Group g) {
    const GroupTone own = look.groups[size_t(g)];
    // 3.0.24-beta.47: the light tone's chat (its own «same») as the original's - the strip dark, the line white
    const bool original = g == Group::Chat && own == GroupTone::Same && look.tone == Tone::Light;
    const Tone tone = original              ? Tone::Dark
                      : own == GroupTone::Same ? look.tone
                      : own == GroupTone::Light ? Tone::Light
                                                : Tone::Dark;
    Theme t;
    t.whiteLine = original;
    if (tone == Tone::Light) {
        t.name = "light";
        t.greys = Greys::Light;
        t.exact = lightAnchors();
        t.alphas = lightAlphas();  // 3.0.24-beta.55
    }
    const uint32_t accent = look.accent ? look.accent & 0xFFFFFF : tone == Tone::Light ? kBlue : 0;
    t.accent = accent == kGold ? 0 : accent;
    t.own = look.own;  // 3.0.27-beta.14
    return t;
}

uint32_t colour(const Theme& t, uint32_t rgb) {
    rgb &= 0xFFFFFF;
    if (const uint32_t own = ownOf(t, themecolours::roleOf("", rgb))) return own & 0xFFFFFF;
    return drawn(t, rgb);
}

float groundAlpha(const Theme& t, uint32_t rgb, float a) {
    if (t.greys == Greys::Keep || a <= 0 || a >= 1) return a;
    const Rgb c = of(rgb & 0xFFFFFF);
    if (chroma(c) > 0.18f || lum(c) > 0.3f) return a;
    return 1 - (1 - a) / 3;
}

void read(const std::string& text, Theme& t, std::string& bad) {
    bad.clear();
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        line = trimmed(line);
        if (line.empty() || (line[0] == '#' && line.find('=') == std::string::npos)) continue;
        const size_t eq = line.find('=');
        if (eq == std::string::npos) {
            if (bad.empty()) bad = line;
            continue;
        }
        const std::string key = trimmed(line.substr(0, eq)), value = trimmed(line.substr(eq + 1));
        uint32_t from = 0, to = 0;
        if (hex(key, from) && hex(value, to)) {
            t.exact[from] = to;
        } else if (key == "radius" || key == "edge") {
            char* end = nullptr;
            const float v = std::strtof(value.c_str(), &end);
            if (end && *end == 0 && v >= 0 && v <= 4) (key == "radius" ? t.radius : t.edge) = v;
            else if (bad.empty()) bad = line;
        } else if (bad.empty()) {
            bad = line;
        }
    }
}

std::string winterCss(const Theme& t) {
    const std::string ink = t.greys == Greys::Light ? "#5b80b380" : "#dcebff73";
    const std::string shadow = themedCss(t, "ua-shadow(16dp #00000059)");  // as the theme's own rule
    return "\n/* 3.0.25-beta.7 (the seasons page's 26): winter - frost in the windows' corners */\n"
           ".lw, .ua-window, .sh .glass, .ig .glass { decorator: ua-frost(" +
           ink + "); }\n.fx.sh .glass, .fx.ig .glass, .fx .ua-window { decorator: " + shadow + ", ua-frost(" + ink +
           "); }\n";
}

bool frosted(Group g) {
    return g == Group::Items || g == Group::Trade || g == Group::Windows || g == Group::Settings;
}

std::string themedCss(const Theme& t, const std::string& css) {
    if (t.greys == Greys::Keep && t.exact.empty() && !t.accent && t.radius == 1 && t.edge == 1 && !anyOwn(t))
        return css;
    std::string out;
    out.reserve(css.size());
    size_t i = 0;  // each innermost rule's body on its own (a word on the accent's ground), the rest as it comes
    while (i < css.size()) {
        const size_t open = css.find('{', i);
        const size_t close = open == std::string::npos ? std::string::npos : css.find('}', open);
        if (close == std::string::npos) {
            out += recoloured(t, css.substr(i), kNoWord);
            break;
        }
        const size_t inner = css.find('{', open + 1);
        if (inner != std::string::npos && inner < close) {  // @media, @keyframes: their rules inside
            out += recoloured(t, css.substr(i, inner - i), kNoWord);
            i = inner;
            continue;
        }
        const std::string body = css.substr(open + 1, close - open - 1);
        out += recoloured(t, css.substr(i, open + 1 - i), kNoWord);
        out += recoloured(t, body, wordOnGround(t, body));
        out += '}';
        i = close + 1;
    }
    out = scaled(out, "border-radius:", t.radius);
    out = scaled(out, "border:", t.edge);
    out = scaled(out, "border-width:", t.edge);
    return out;
}

Group groupOf(const std::string& docName) {
    // the names uaUI's documents are made with (uaui::Doc::make, uisheet::Sheet::frame, itemgridui::Ui::frame)
    static const std::unordered_map<std::string, Group> groups = [] {
        std::unordered_map<std::string, Group> m;
        for (const char* n : {"buffs", "charblock", "herocircle", "exp bars", "exp gain", "exp digits",
                              "exp digits flying", "hotbar", "hud tip", "hunt",
                              "item toast", "low hp edge", "minimap", "mvp", "recap", "target", "threat", "tracker",
                              "cursor",
                              "big map", "big map cross", "skill wheel", "pad panel ring", "window size grip", "cast",
                              "ground items", "hud edit", "key hint", "loading bar", "mob card", "mob hp", "npc dots",
                              "npc tag", "pad carry", "pad hint", "pad tiles", "signs", "merc block", "enter veil",
                              "showcase", "party", "nextstep", "hp bars", "map title"})
            m[n] = Group::Hud;
        for (const char* n : {"chat", "chat wheel", "emote", "emotes", "commands", "whisper setup", "chat room setup",
                              "room", "answer", "macro", "whisper"})
            m[n] = Group::Chat;
        for (const char* n : {"items", "equip", "storage", "cart", "ask", "pick"}) m[n] = Group::Items;
        for (const char* n : {"shop", "vend shop", "vend setup", "my shop", "trade"}) m[n] = Group::Trade;
        m["options"] = Group::Settings;
        return m;
    }();
    const auto it = groups.find(docName);
    return it == groups.end() ? Group::Windows : it->second;
}

const char* groupWord(Group g) {
    switch (g) {
        case Group::Hud: return "hud";
        case Group::Chat: return "chat";
        case Group::Items: return "items";
        case Group::Trade: return "trade";
        case Group::Settings: return "settings";
        case Group::Windows: break;
    }
    return "windows";
}

uint32_t accentOf(const std::string& word, const std::string& colour) {
    if (word == "gold") return kGold;
    if (word == "blue") return kBlue;
    if (word == "green") return 0x2E8B57;
    if (word == "red") return 0xC0392B;
    uint32_t c = 0;
    return word == "own" && hex(trimmed(colour), c) ? c : 0;
}

uint32_t paletteColour(int row, int col) {  // HSL: the hue by the column, the lightness by the row
    static constexpr float kLight[3] = {0.35f, 0.55f, 0.75f};
    const float h = float(std::clamp(col, 0, 9)) * 36, l = kLight[std::clamp(row, 0, 2)], s = 0.75f;
    const float c = (1 - std::fabs(2 * l - 1)) * s, x = c * (1 - std::fabs(std::fmod(h / 60, 2.0f) - 1)), m = l - c / 2;
    Rgb v{0, 0, 0};
    if (h < 60) v = {c, x, 0};
    else if (h < 120) v = {x, c, 0};
    else if (h < 180) v = {0, c, x};
    else if (h < 240) v = {0, x, c};
    else if (h < 300) v = {x, 0, c};
    else v = {c, 0, x};
    return to({v.r + m, v.g + m, v.b + m});
}

std::string themedLink(const std::string& rml, Group g) {
    static const std::string from = "href=\"uaui:theme.rcss\"";
    const std::string to = std::string("href=\"uaui:theme-") + groupWord(g) + ".rcss\"";
    std::string out = rml;
    for (size_t at = out.find(from); at != std::string::npos; at = out.find(from, at + to.size()))
        out.replace(at, from.size(), to);
    return out;
}

bool styleGroup(const std::string& path, Group& g) {
    if (path == "uaui:theme.rcss") {
        g = Group::Windows;
        return true;
    }
    static const std::string head = "uaui:theme-", foot = ".rcss";
    if (path.size() <= head.size() + foot.size() || path.compare(0, head.size(), head) != 0 ||
        path.compare(path.size() - foot.size(), foot.size(), foot) != 0)
        return false;
    const std::string word = path.substr(head.size(), path.size() - head.size() - foot.size());
    for (int i = 0; i < kGroups; ++i)
        if (word == groupWord(Group(i))) {
            g = Group(i);
            return true;
        }
    return false;
}

namespace {
std::array<Theme, kGroups>& activeThemes() {
    static std::array<Theme, kGroups> themes;
    return themes;
}
}  // namespace

void setActive(const std::array<Theme, kGroups>& themes) { activeThemes() = themes; }
const Theme& active(Group g) { return activeThemes()[size_t(g)]; }
uint32_t paint(uint32_t rgb, Group g) { return colour(active(g), rgb); }

}  // namespace uagfx::uitheme
