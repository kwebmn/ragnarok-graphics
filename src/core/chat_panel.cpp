#include "core/chat_panel.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cmath>

#include "core/settings/search.hpp"
#include "core/ui_icons.hpp"
#include "core/ui_style.hpp"

namespace uagfx::chatpanel {

bool engagedAfter(bool engaged, EngageEvent e, bool lineEmpty) {
    switch (e) {
        case EngageEvent::ClickOnChat:
        case EngageEvent::Letter: return true;
        case EngageEvent::Enter: return lineEmpty && !engaged;
        case EngageEvent::Escape:
        case EngageEvent::ClickAway: return false;
        case EngageEvent::NewMap: return engaged && !lineEmpty;  // 3.0.26-beta.7
    }
    return engaged;
}

bool arrowsToChat(bool engaged, bool fieldHasKeys) { return engaged && fieldHasKeys; }

int nextChannel(int mode, bool party, bool guild) {
    if (mode < 1 && party) return 1;
    if (mode < 2 && guild) return 2;
    return 3;
}

bool canSend(int mode, bool party, bool guild) { return (mode != 1 || party) && (mode != 2 || guild); }

int tabChannel(Tab tab, bool party, bool guild) {
    if (tab == Tab::Party && party) return 1;
    if (tab == Tab::Guild && guild) return 2;
    return -1;
}

void LineHistory::sent(const std::string& line) {
    at_ = -1;
    draft_.clear();
    if (line.empty() || (!lines_.empty() && lines_.back() == line)) return;
    lines_.push_back(line);
    if (lines_.size() > kHistoryLines) lines_.erase(lines_.begin());
}

bool LineHistory::step(bool older, const std::string& now, std::string& out) {
    if (lines_.empty()) return false;
    const int last = int(lines_.size()) - 1;
    if (older) {
        if (at_ == 0) return false;
        if (at_ < 0) draft_ = now;
        at_ = at_ < 0 ? last : at_ - 1;
        out = lines_[size_t(at_)];
        return true;
    }
    if (at_ < 0) return false;
    if (at_ == last) {
        at_ = -1;
        out = draft_;
        return true;
    }
    out = lines_[size_t(++at_)];
    return true;
}

void LineHistory::typed() { at_ = -1; }

int scrollBy(int scroll, int most, int rows, ScrollKey key) {
    const int page = std::max(1, rows - 1);
    int to = scroll;
    switch (key) {
        case ScrollKey::Up: to += 1; break;
        case ScrollKey::Down: to -= 1; break;
        case ScrollKey::PageUp: to += page; break;
        case ScrollKey::PageDown: to -= page; break;
        case ScrollKey::End: to = 0; break;
    }
    return std::clamp(to, 0, std::max(0, most));
}
namespace {

// The concept's sizes at scale 1 (v23 chat): 520 wide, the tabs' row 30, a line's row 18 (its words 12.5), the
// input's row 28; the glass 86 % (the concept: chat and windows not under 80 %), idle 55 %
constexpr float kTabsH = 30, kRowH = 18, kInputH = 28, kPad = 12;
constexpr uint32_t kCard = 0x10141C, kWhite = 0xFFFFFF, kBlack = 0x000000, kGold = 0xF3C653, kAccent = 0x5DB2FF;
constexpr uint32_t kOnBadge = 0x08111F, kHoverTab = 0xC9D1DE;

size_t utf8Next(const std::string& s, size_t i) {
    const unsigned char c = static_cast<unsigned char>(s[i]);
    const size_t n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
    return std::min(s.size(), i + n);
}

// Small letters of the Latin and Cyrillic ones (UTF-8): what tradeLike looks for
std::string lowerUtf8(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) {
            out += char(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
            ++i;
            continue;
        }
        const size_t n = utf8Next(s, i) - i;
        if (n == 2) {
            const unsigned char d = static_cast<unsigned char>(s[i + 1]);
            if (c == 0xD0 && d >= 0x90 && d <= 0x9F) {  // А-П -> а-п
                out += char(0xD0);
                out += char(d + 0x20);
            } else if (c == 0xD0 && d >= 0xA0 && d <= 0xAF) {  // Р-Я -> р-я
                out += char(0xD1);
                out += char(d - 0x20);
            } else if (c == 0xD0 && d >= 0x80 && d <= 0x8F) {  // Ѐ-Џ (Є, І, Ї) -> ѐ-џ
                out += char(0xD1);
                out += char(d + 0x10);
            } else if (c == 0xD2 && d == 0x90) {  // Ґ
                out += char(0xD2);
                out += char(0x91);
            } else {
                out.append(s, i, n);
            }
        } else {
            out.append(s, i, n);
        }
        i += n;
    }
    return out;
}

std::string named(const std::string& form, const std::string& name, std::string& before, std::string& after) {
    const size_t at = form.find("{1}");
    if (at == std::string::npos) {
        before = form + " ";
        after.clear();
    } else {
        before = form.substr(0, at);
        after = form.substr(at + 3);
    }
    return before + name + after;
}

// «Name : words», the server's way: its name and words; false - not such
bool said(const std::string& text, std::string& who, std::string& rest) {
    const size_t at = text.find(" : ");
    if (at == std::string::npos || at == 0 || at > 48) return false;
    who = text.substr(0, at);
    rest = text.substr(at + 3);
    return true;
}

// 3.0.26-beta.27: the name the server whispers by (uAthena's conf/char_athena.conf wisp_server_name; no character has
// it - the game's DB 15.12)
constexpr const char* kServerWhisper = "Server";

// A whisper's «( From NAME ) : words» or «( To NAME ) : words»
bool whispered(const std::string& text, const char* head, std::string& who, std::string& rest) {
    const std::string h = head;
    if (text.compare(0, h.size(), h) != 0) return false;
    const size_t end = text.find(" ) : ", h.size());
    if (end == std::string::npos) return false;
    who = text.substr(h.size(), end - h.size());
    rest = text.substr(end + 5);
    return !who.empty();
}

uint32_t chipRgb(const Input& in) {
    if (in.searching) return kSystem;  // 3.0.11-beta.284
    if (!in.whisper.empty() || in.whisperFocus) return kWhisper;
    return in.mode == 1 ? kParty : in.mode == 2 ? kGuild : kText;
}

// A channel's name in the line: 3.0.26-beta.5 (the owner 13.12: «ок») «Поруч» for the near one
std::string channelName(int mode, const Texts& t) {
    if (mode == 1 || mode == 2) return t.tabs[mode];
    return t.nearby.empty() ? t.tabs[0] : t.nearby;
}

std::string chipText(const Input& in, const Texts& t) {
    if (in.searching) return t.search;  // 3.0.11-beta.284
    if (!in.whisper.empty() || in.whisperFocus) return "\xE2\x86\x92 " + in.whisper;  // → Name
    return channelName(in.mode, t);
}

// 3.0.26-beta.5 (stage 4, «Класичний»): the chip - the channel, «Шепіт» while a name is in the whisper's field (the
// words go to them, as the original's); its dot in the colour the game writes one's own line in (the party's own
// amber, the guild's green, the whisper's yellow - reference-uaro-client-chat)
std::string classicChip(const Input& in, const Texts& t) {
    if (in.searching) return t.search;
    if (!in.whisper.empty() || in.whisperFocus) return t.tabs[3];
    return channelName(in.mode, t);
}
uint32_t classicDot(int mode, bool whisper, bool searching) {
    if (searching) return kSystem;
    if (whisper) return 0xF2D200;
    return mode == 1 ? 0xFFB800 : mode == 2 ? 0x6FD46F : 0x21C24A;
}
bool isClassic(const Layout& L) { return L.look == Look::Classic; }
std::string chipFor(const Layout& L, const Input& in, const Texts& t) {
    return isClassic(L) ? classicChip(in, t) : chipText(in, t);
}

// 3.0.26-beta.6: a tab's name - a fixed one's, a person's, an own tab's
std::string tabLabel(const Layout& L, const Texts& t, size_t i) {
    if (i < L.tabRefs.size()) {
        const TabRef& r = L.tabRefs[i];
        if (r.own >= 0 && r.own < 3) return t.ownTabs[r.own];
        if (!r.person.empty()) return r.person;
        return t.tabs[int(r.tab)];
    }
    return i < size_t(kTabs) ? t.tabs[i] : std::string();
}
// a tab's count of new lines: a fixed one's, a person's whispers' (Show::peopleUnread)
int tabUnread(const Layout& L, const Show& sh, size_t i) {
    if (i < L.tabRefs.size() && !L.tabRefs[i].person.empty()) {
        for (size_t j = 0; j < sh.people.size(); ++j)
            if (sh.people[j] == L.tabRefs[i].person) return j < sh.peopleUnread.size() ? sh.peopleUnread[j] : 0;
        return 0;
    }
    if (i < L.tabRefs.size() && L.tabRefs[i].own >= 0) return 0;
    return i < size_t(kTabs) ? sh.unread[i] : 0;
}

// A tab's count of new lines: its pill right of its name; w 0 none
panel::Box badgeBox(const Layout& L, int i, const Show& sh, const Texts& t, const Measure& m) {
    if (i < 0 || i >= int(L.tabs.size())) return panel::Box{};
    const int unread = tabUnread(L, sh, size_t(i));
    if (unread <= 0 || tabOn(L, sh, size_t(i))) return panel::Box{};
    const float s = L.s;
    const panel::Box& b = L.tabs[size_t(i)];
    const float lw = std::ceil(m(tabLabel(L, t, size_t(i)), 12 * s, true)) + 2;
    const float bw = m(std::to_string(std::min(unread, 99)), 10 * s, true) + 10 * s;
    return panel::Box{b.x + L.tabPad / 2 + lw + 4 * s, b.y + (b.h - 3 * s - 15 * s) / 2, bw, 15 * s};
}

}  // namespace

uint32_t gameRgb(uint32_t c) { return (c & 0xFF) << 16 | (c & 0xFF00) | (c >> 16 & 0xFF); }

namespace {
double linearOf(uint32_t channel) {
    const double v = double(channel & 255) / 255.0;
    return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
}
double luminanceOf(uint32_t rgb) {
    return 0.2126 * linearOf(rgb >> 16) + 0.7152 * linearOf(rgb >> 8) + 0.0722 * linearOf(rgb);
}
}  // namespace

double contrastOn(uint32_t rgb, uint32_t ground) {
    const double a = luminanceOf(rgb), b = luminanceOf(ground);
    return (std::max(a, b) + 0.05) / (std::min(a, b) + 0.05);
}

double contrastOnGround(uint32_t rgb) { return contrastOn(rgb, kGround); }

Fill roundButton(bool hover, bool open) { return Fill{open ? 0x2C6BD3u : hover ? 0x2F7DEBu : 0x3D8BFDu, 1.0f}; }

uint32_t pillGround() {
    const auto mix = [](uint32_t under, uint32_t over, float alpha, int shift) {
        const float u = float((under >> shift) & 255), o = float((over >> shift) & 255);
        return uint32_t(std::lround(u + (o - u) * alpha)) << shift;
    };
    return mix(kGround, kPillRgb, kPillAlpha, 16) | mix(kGround, kPillRgb, kPillAlpha, 8) |
           mix(kGround, kPillRgb, kPillAlpha, 0);
}

uint32_t readable(uint32_t rgb) {
    constexpr double kLeast = 3.8;  // the chat's own red (kRed) on its ground
    if (contrastOnGround(rgb) >= kLeast) return rgb;
    for (int step = 1; step <= 64; ++step) {
        const double t = double(step) / 64.0;
        const auto toWhite = [t](uint32_t c) {
            return uint32_t(std::lround(double(c & 255) + (255.0 - double(c & 255)) * t));
        };
        const uint32_t out = toWhite(rgb >> 16) << 16 | toWhite(rgb >> 8) << 8 | toWhite(rgb);
        if (contrastOnGround(out) >= kLeast) return out;
    }
    return 0xFFFFFF;
}

bool tradeLike(const std::string& utf8) {
    const std::string s = lowerUtf8(utf8);
    static const char* const kWords[] = {
        "s>", "b>", "wts", "wtb", "wtt", "sell", "buy",
        "\xD0\xBF\xD1\x80\xD0\xBE\xD0\xB4\xD0\xB0\xD0\xBC",              // продам
        "\xD0\xBF\xD1\x80\xD0\xBE\xD0\xB4\xD0\xB0\xD1\x8E",              // продаю
        "\xD0\xBF\xD1\x80\xD0\xBE\xD0\xB4\xD0\xB0\xD0\xB6",              // продаж
        "\xD0\xBA\xD1\x83\xD0\xBF\xD0\xBB\xD1\x8E",                      // куплю
        "\xD0\xBA\xD1\x83\xD0\xBF\xD1\x83\xD1\x8E",                      // купую
        "\xD0\xBE\xD0\xB1\xD0\xBC\xD1\x96\xD0\xBD",                      // обмін
        "\xD0\xBE\xD0\xB1\xD0\xBC\xD0\xB5\xD0\xBD",                      // обмен
        "\xD0\xBC\xD1\x96\xD0\xBD\xD1\x8F\xD1\x8E",                      // міняю
        "\xD0\xBC\xD0\xB5\xD0\xBD\xD1\x8F\xD1\x8E"};                     // меняю
    for (const char* w : kWords)
        if (s.find(w) != std::string::npos) return true;
    return false;
}

namespace {
// 3.0.12-beta.3 (players' screenshots): the server's MVP lines glued - «are29587acquired», «isBlue Potion» - spaced;
// the client's «Not Enough SP» in the player's language
std::string tidied(const std::string& text, const Texts& t) {
    if (text == "Not Enough SP" && !t.noSp.empty()) return t.noSp;
    std::string out = text;
    const auto spaceAfter = [&](const std::string& lead) {
        const size_t at = out.find(lead);
        if (at == std::string::npos) return;
        const size_t end = at + lead.size();
        if (end < out.size() && out[end] != ' ') out.insert(end, " ");
    };
    spaceAfter("Your reward EXP Points are");
    spaceAfter("Your reward item is");
    const size_t are = out.find("Your reward EXP Points are ");
    if (are != std::string::npos) {
        size_t d = are + 27;
        while (d < out.size() && out[d] >= '0' && out[d] <= '9') ++d;
        if (d > are + 27 && d < out.size() && out[d] != ' ' && out[d] != '!') out.insert(d, " ");
    }
    return out;
}
}  // namespace

std::string logLine(const Line& l, int hour, int minute, int second) {
    if (l.kind == Kind::Battle) return "";
    std::string words;
    for (const Span& s : l.spans) words += s.text;
    if (words.empty()) return "";
    for (char& c : words)
        if (c == '\r' || c == '\n') c = ' ';
    char at[16];
    std::snprintf(at, sizeof at, "[%02d:%02d:%02d] ", hour, minute, second);
    return at + words + "\r\n";
}

std::vector<std::string> pieces(const std::string& text, size_t most) {
    std::vector<std::string> out;
    if (most == 0) return out;
    size_t at = 0;
    while (at < text.size()) {
        while (at < text.size() && text[at] == ' ') ++at;  // no piece starts with a space
        if (at >= text.size()) break;
        if (text.size() - at <= most) {
            std::string last = text.substr(at);
            while (!last.empty() && last.back() == ' ') last.pop_back();
            out.push_back(last);
            break;
        }
        size_t cut = text.rfind(' ', at + most);
        if (cut == std::string::npos || cut <= at) cut = at + most;  // one long word: cut where it must
        std::string piece = text.substr(at, cut - at);
        while (!piece.empty() && piece.back() == ' ') piece.pop_back();
        out.push_back(piece);
        at = cut;
    }
    return out;
}

uint32_t chatColour(const std::string& token, uint32_t fallback) {
    if (token == "blue") return 0x7FD3FF;
    if (token == "green") return 0x9FE07C;
    if (token == "yellow") return 0xF3E27A;
    if (token == "orange") return 0xFFB067;
    if (token == "pink") return 0xFFAEE0;
    if (token == "violet") return 0xC3A6FF;
    if (token == "white") return 0xFFFFFF;
    return fallback;
}

// The callers by where they return to: the chat near 0x008d FUN_0057e730; the character's own 0x008e in the packets'
// loop (FUN_00579900, colour 0xFF00); whispers 0x0097 FUN_0057fc00, their answers 0x0098 FUN_005803d0 - «( To NAME )
// : » among them; announcements 0x009a FUN_0057f430 and 0x01c3 FUN_00596720; the party's 0x0109 FUN_00588cf0; the
// guild's 0x017f in the packets' loop too (its case 0x17f, colour 0xB4FFB4 - 3.0.26-beta.2: it was FUN_00596640's
// range, 0x01c2 a voucher's time left, and the guild's words came as the game's own: never in «Гільдія»)
Source sourceOf(uint32_t returnAddress) {
    struct Caller {
        uint32_t from, to;
        Source source;
    };
    static const Caller kCallers[] = {
        {0x57E730, 0x57E8A0, Source::Public},   {0x579C7C, 0x579C7D, Source::PublicOwn},
        {0x57FC00, 0x5803D0, Source::Whisper},  {0x5803D0, 0x580CA0, Source::WhisperResult},
        {0x57F430, 0x57FC00, Source::Announce}, {0x596720, 0x596AA0, Source::Announce},
        {0x588CF0, 0x588DE0, Source::Party},    {0x57BD08, 0x57BD09, Source::Guild}};
    for (const Caller& c : kCallers)
        if (returnAddress >= c.from && returnAddress < c.to) return c.source;
    return Source::Other;
}

Line fromGame(Source asked, const std::string& gameText, uint32_t colorRef, const Texts& t, uint64_t ms) {
    // 3.0.26-beta.4 (a regression of 3.0.26-beta.2): the server's own lines to the character come by the guild's
    // packet too (uAthena's clif_disp_onlyself: the experience, the welcome, the scripts' dispbottom) - the guild's
    // words alone are «Name : words»
    std::string guildWho, guildRest;
    const Source source =
        asked == Source::Guild && !(said(gameText, guildWho, guildRest) && guildWho.size() <= 23) ? Source::Other
                                                                                                  : asked;
    const std::string text = source == Source::Public || source == Source::Party || source == Source::Guild ||
                                     source == Source::Whisper
                                 ? gameText
                                 : tidied(gameText, t);  // 3.0.12-beta.3: never a player's words
    Line l;
    l.ms = ms;
    // 3.0.24-beta.67: the game's colour as readable on the chat's ground as the chat's own red
    const uint32_t own = colorRef == 0 || colorRef == 0xFFFFFF ? kText : readable(gameRgb(colorRef));
    // 3.0.26-beta.5 (stage 4, «Класичний»): as the game wrote it, in its colour (0 white) - the player's own colour
    // for a channel (3.0.13-beta.3) kept, a GM's never replaced
    const uint32_t game = colorRef == 0 ? 0xFFFFFF : gameRgb(colorRef);
    const bool plain = colorRef == 0 || colorRef == 0xFFFFFF;
    const auto written = [&](const std::string& name, size_t at, uint32_t rgb) {
        std::vector<Span> out;
        if (name.empty() || at > text.size() || text.compare(at, name.size(), name) != 0) {
            out.push_back(Span{text, rgb, false, false});
            return out;
        }
        if (at > 0) out.push_back(Span{text.substr(0, at), rgb, false, false});
        out.push_back(Span{name, rgb, false, true});
        if (at + name.size() < text.size()) out.push_back(Span{text.substr(at + name.size()), rgb, false, false});
        return out;
    };
    std::string who, rest, before, after;
    switch (source) {
        case Source::Public:
        case Source::PublicOwn:
            l.kind = Kind::Public;
            if (said(text, who, rest)) {  // a GM's in the game's colour, the rest as the words
                l.who = who;
                l.sent = source == Source::PublicOwn;  // 3.0.26-beta.30
                l.trade = tradeLike(rest);
                uint32_t c = own;  // 3.0.13-beta.3: one's own or the others' colour - a GM's kept
                if (own == kText && (source == Source::PublicOwn ? t.own : t.others))
                    c = source == Source::PublicOwn ? t.own : t.others;
                l.spans = {Span{who, c, true, true}, Span{": " + rest, c, false, false}};
                const uint32_t mine = source == Source::PublicOwn ? t.own : t.others;
                l.classic = written(who, 0, plain && mine ? mine : game);
                return l;
            }
            // 3.0.11-beta.245 (R-YCYYXU: «Autolooting items…» as it came): the server's own lines come as the
            // character's (0x008e, no «name :») - short where known, the system's (its filter) either way
            if (source == Source::PublicOwn) {
                if (shortSystem(text, t, l)) return l;
                l.kind = Kind::System;
                l.spans = {Span{text, own, false, false}};
                return l;
            }
            break;
        case Source::Party:
        case Source::Guild: {
            const bool party = source == Source::Party;
            const uint32_t c = party ? t.party : t.guild;  // 3.0.13-beta.3: the player's colours
            l.kind = party ? Kind::Party : Kind::Guild;
            const std::string tag = "[" + t.tabs[party ? 1 : 2] + "] ";
            const uint32_t classic = c != (party ? kParty : kGuild) ? c : game;
            if (said(text, who, rest)) {
                l.who = who;
                l.spans = {Span{tag, c, true, false}, Span{who, c, true, true}, Span{": " + rest, kText, false, false}};
                l.classic = written(who, 0, classic);
            } else {
                l.spans = {Span{tag, c, true, false}, Span{text, kText, false, false}};
                l.classic = written("", 0, classic);
            }
            return l;
        }
        case Source::Whisper:
        case Source::WhisperResult: {
            l.kind = Kind::Whisper;
            const bool in = whispered(text, "( From ", who, rest);
            // 3.0.26-beta.27 (the MCP check 15.12): the server's own whispers (uAthena's wisp_server_name «Server» - the
            // night at each login, the account's time) are the system's words: no person's tab, no /r, no «Шепіт» number
            if (in && who == kServerWhisper) {
                l.kind = Kind::System;
                l.spans = {Span{text, kWhisper, false, false}};
                // 3.0.26-beta.36 (the night login's MCP check 15.12 05:04): the server's notice - an event, in «Події»
                // and in «Усі» with the login's short lines; its head made it 46 letters, over the short lines' 40
                l.event = true;
                l.classic = written("", 0, game);
                return l;
            }
            if (in || whispered(text, "( To ", who, rest)) {
                l.who = who;
                l.sent = !in;  // 3.0.26-beta.30: one's own sent whisper - no «Шепіт» number
                named(in ? t.from : t.to, who, before, after);
                l.spans = {Span{"[" + before, kWhisper, true, false}, Span{who, kWhisper, true, true},
                           Span{after + "] ", kWhisper, true, false}, Span{rest, kWhisper, false, false}};
                l.classic = written(who, in ? 7 : 5, game);  // «( From » / «( To »
                return l;
            }
            l.spans = {Span{text, own == kText ? kWhisper : own, false, false}};
            l.classic = written("", 0, game);
            return l;
        }
        case Source::Announce:
            l.kind = Kind::Announce;
            l.spans = {Span{text, own == kText ? kSystem : own, true, false}};
            l.classic = written("", 0, game);
            return l;
        case Source::Other:
            if (shortSystem(text, t, l)) return l;  // 3.0.11-beta.243
            break;
    }
    if (l.spans.empty()) {
        if (source != Source::Public && source != Source::PublicOwn) l.kind = Kind::System;
        l.spans = {Span{text, own, false, false}};
    }
    return l;
}

bool shows(Tab tab, const Line& line) {
    switch (tab) {
        case Tab::All: return line.kind != Kind::Battle;
        case Tab::Party: return line.kind == Kind::Party;
        case Tab::Guild: return line.kind == Kind::Guild;
        case Tab::Whisper: return line.kind == Kind::Whisper;
        case Tab::Trade: return line.kind == Kind::Public && line.trade;
        case Tab::Battle: return line.kind == Kind::Battle || line.kind == Kind::Loot || line.event;  // «Події»
    }
    return false;
}

bool showsWith(Tab tab, const std::string& person, const Line& line, int hide) {
    if (!shows(tab, line)) return false;
    if (tab == Tab::All && hide) {  // 3.0.11-beta.243: «Усі»'s filters
        if ((hide & kHideSystem) && line.kind == Kind::System) return false;
        if ((hide & kHideLoot) && line.kind == Kind::Loot) return false;
        if ((hide & kHideAnnounce) && line.kind == Kind::Announce) return false;
        if ((hide & kHideTrade) && line.kind == Kind::Public && line.trade) return false;
    }
    return tab != Tab::Whisper || person.empty() || line.who == person;
}

bool matches(const Line& line, const std::string& foldedWords) {
    if (foldedWords.empty()) return true;
    std::string all = line.who;
    for (const Span& sp : line.spans) all += ' ' + sp.text;
    return settings::foldCase(all).find(foldedWords) != std::string::npos;
}

int unreadOn(const Line& line) {
    if (line.sent) return -1;  // 3.0.26-beta.30: one's own words are never new
    return line.kind == Kind::Party ? 1 : line.kind == Kind::Guild ? 2 : line.kind == Kind::Whisper ? 3 : -1;
}

void markOwn(Line& line, const std::string& ownName) {
    if (!ownName.empty() && (line.kind == Kind::Party || line.kind == Kind::Guild) && line.who == ownName)
        line.sent = true;
}

std::vector<Row> wrap(const std::vector<const Line*>& lines, float width, float px, const Measure& m, bool classic,
                      bool times) {
    std::vector<Row> rows;
    const auto box = [&](const std::string& s, bool bold) { return std::ceil(m(s, px, bold)) + 1; };
    for (size_t li = 0; li < lines.size(); ++li) {
        Row row;
        float x = 0;
        const auto put = [&](const std::string& unit, const Span& sp) {
            if (!row.empty() && !sp.pill && !row.back().pill && row.back().rgb == sp.rgb &&
                row.back().bold == sp.bold && row.back().name == sp.name && row.back().item == sp.item &&
                row.back().mob == sp.mob)
                row.back().text += unit;
            else
                row.push_back(Piece{unit, sp.rgb, sp.bold, sp.name, 0, 0, int(li), sp.item, sp.mob, sp.pill,
                                    lines[li]->mention});
        };
        const auto next = [&]() {
            rows.push_back(row);
            row.clear();
            x = 0;
        };
        // 3.0.26-beta.5: the classic look's - the line as the game wrote it, where it has that
        std::vector<Span> spans = classic && !lines[li]->classic.empty() ? lines[li]->classic : lines[li]->spans;
        if (times && !lines[li]->time.empty())  // 3.0.26-beta.6: «14:32» dim before it
            spans.insert(spans.begin(), Span{lines[li]->time + " ", kFaint, false, false});
        if (lines[li]->repeat > 1) {  // 3.0.24-beta.55: a pill of its own («90×2» glued before)
            Span pill{"\xC3\x97" + std::to_string(lines[li]->repeat), kMuted, true, false};
            pill.pill = true;
            spans.push_back(pill);
        }
        for (const Span& sp : spans) {
            size_t i = 0;
            while (i < sp.text.size()) {  // a word with its space after it
                const size_t sp1 = sp.text.find(' ', i);
                const size_t j = sp1 == std::string::npos ? sp.text.size() : sp1 + 1;
                std::string unit = sp.text.substr(i, j - i);
                i = j;
                const float uw = m(unit, px, sp.bold);
                std::string bare = unit;
                while (!bare.empty() && bare.back() == ' ') bare.pop_back();
                if (x > 0 && x + m(bare, px, sp.bold) > width) {
                    next();
                    if (unit == " ") continue;
                }
                if (uw > width) {  // longer than a row: by its letters
                    for (size_t k = 0; k < unit.size();) {
                        const size_t e = utf8Next(unit, k);
                        const std::string ch = unit.substr(k, e - k);
                        const float cw = m(ch, px, sp.bold);
                        if (x > 0 && x + cw > width) next();
                        put(ch, sp);
                        x += cw;
                        k = e;
                    }
                    continue;
                }
                put(unit, sp);
                x += uw;
            }
        }
        next();
    }
    for (Row& r : rows) {  // their places from their own words' widths: the boxes meet, never overlap
        float x = 0;
        for (Piece& p : r) {
            if (p.pill && x > 0) x += kPillGap * px;  // 3.0.24-beta.55: a pill apart, padded
            p.x = x;
            p.w = box(p.text, p.bold) + (p.pill ? 2 * kPillPad * px : 0.0f);
            x += p.w;
        }
    }
    return rows;
}

std::vector<Row> WrapCache::wrap(const std::vector<const Line*>& lines, float width, float px, const Measure& m,
                                 int generation, bool classic, bool times) {
    if (width != width_ || px != px_ || generation != generation_ || classic != classic_ || times != times_) {
        kept_.clear();
        width_ = width;
        px_ = px;
        generation_ = generation;
        classic_ = classic;
        times_ = times;
    }
    std::vector<Row> rows;
    std::unordered_map<uint32_t, Kept> next;
    next.reserve(lines.size());
    for (size_t li = 0; li < lines.size(); ++li) {
        const Line& l = *lines[li];
        Kept own;
        const auto it = l.serial ? kept_.find(l.serial) : kept_.end();
        if (it != kept_.end() && it->second.spans == l.spans.size() && it->second.repeat == l.repeat)
            own = std::move(it->second);
        else
            own = Kept{l.spans.size(), l.repeat,
                       chatpanel::wrap(std::vector<const Line*>{&l}, width, px, m, classic, times)};
        for (const Row& r : own.rows) {  // its pieces on its place in this list
            rows.push_back(r);
            for (Piece& p : rows.back()) p.line = int(li);
        }
        if (l.serial) next[l.serial] = std::move(own);
    }
    kept_ = std::move(next);
    return rows;
}

bool eventLine(const Line& l) { return l.kind == Kind::Loot || l.kind == Kind::Battle || l.event; }

std::vector<Row> eventsOneRow(std::vector<Row> rows, const std::vector<const Line*>& lines, float width, float px,
                              const Measure& m) {
    static const std::string kDots = "\xE2\x80\xA6";  // …
    const auto box = [&](const std::string& s, bool bold) { return std::ceil(m(s, px, bold)) + 1; };
    std::vector<Row> out;
    out.reserve(rows.size());
    for (size_t i = 0; i < rows.size(); ++i) {
        Row& r = rows[i];
        const int li = r.empty() ? -1 : r.front().line;
        if (li < 0 || size_t(li) >= lines.size() || !eventLine(*lines[size_t(li)])) {
            out.push_back(std::move(r));
            continue;
        }
        if (!out.empty() && !out.back().empty() && out.back().front().line == li) continue;  // its further rows cut
        const bool more = i + 1 < rows.size() && !rows[i + 1].empty() && rows[i + 1].front().line == li;
        for (Piece& p : r) p.rgb = kFaint;
        if (more) {  // «…» after the words that still fit
            const float dots = box(kDots, false);
            while (!r.empty()) {
                Piece& last = r.back();
                while (!last.text.empty() && last.text.back() == ' ') last.text.pop_back();
                last.w = last.text.empty() ? 0.0f : box(last.text, last.bold);
                if (!last.text.empty() && last.x + box(last.text + kDots, last.bold) <= width + 0.5f) break;
                if (last.text.empty()) {
                    r.pop_back();
                    continue;
                }
                size_t cut = last.text.size() - 1;
                while (cut > 0 && (static_cast<unsigned char>(last.text[cut]) & 0xC0) == 0x80) --cut;
                last.text.resize(cut);
            }
            if (r.empty()) {
                Piece p;
                p.text = kDots;
                p.rgb = kFaint;
                p.line = li;
                p.w = dots;
                r.push_back(p);
            } else {
                r.back().text += kDots;
                r.back().w = box(r.back().text, r.back().bold);
            }
        }
        out.push_back(std::move(r));
    }
    return out;
}

Layout layout(int left, int bottom, float scale, int rows, bool quiet, const Show& sh, const Input& in, const Texts& t,
              const Measure& m, int width) {
    Layout L;
    const float s = scale > 0 ? scale : 1.0f;
    L.s = s;
    // 3.0.11-beta.240 (the chat concept, stage 1: «затухание без исчезновения»): idle, only its ground fades - its
    // tabs, its rows and its input stay where they were (the chat no longer jumps under the pointer)
    L.quiet = quiet;
    L.px = 12.5f * s;
    L.rowH = kRowH * s;
    L.rows = std::max(1, rows);
    // 3.0.26-beta.3: under the corner's least when the screen asks (fitWidth)
    const int asked = width > 0 ? width : kWidth;
    // 3.0.26-beta.5 (the chat's way B, stage 4): «Класичний» - the original's strip
    const bool classic = sh.look == Look::Classic;
    L.look = sh.look;
    const float w = float(std::clamp(asked, std::min(asked, kLeastWidth), kMostWidth)) * s,
                pad = (classic ? 8 : kPad) * s;
    const float tabsH = kTabsH * s, inputH = kInputH * s;
    const float top = tabsH + 4 * s;
    const float linesH = float(L.rows) * L.rowH;
    // the classic's line at its bottom edge, across it
    const float h = classic ? top + linesH + 4 * s + inputH : top + linesH + 6 * s + inputH + 8 * s;
    L.glass = panel::Box{0, 0, w, h};
    if (classic) {  // ▲ ▼ right of the rows, the scroll's track between them
        const float aw = std::min(14 * s, std::max(6 * s, (linesH - 6 * s) / 2));
        const float ax = w - 5 * s - aw;
        L.up = panel::Box{ax, top + 1 * s, aw, aw};
        L.down = panel::Box{ax, top + linesH - 1 * s - aw, aw, aw};
        L.lines = panel::Box{pad, top, ax - 6 * s - pad, linesH};
        const float ty = L.up.y + L.up.h + 2 * s, by = L.down.y - 2 * s;
        L.bar = panel::Box{ax + (aw - 4 * s) / 2, ty, 4 * s, std::max(0.0f, by - ty)};
    } else {
        L.lines = panel::Box{pad, top, w - 2 * pad - 10 * s, linesH};  // 3.0.11-beta.245: room for the scroll bar
        L.bar = panel::Box{w - pad - 5 * s, top + 2 * s, 5 * s, linesH - 4 * s};
    }
    if (sh.menuLine >= 0) {  // a name's menu where it was asked for, inside the chat (3.0.11-beta.244: a line's too)
        const int n = menuCount(sh);  // 3.0.26-beta.7: a name's six
        float mw = 0;
        for (int i = 0; i < n; ++i) mw = std::max(mw, m(t.menu[menuAction(sh, i)], 12 * s, false));
        mw += 24 * s;
        const float mh = (float(n) * 22 + 8) * s;
        const float mx = std::clamp(sh.menuX, 4 * s, w - mw - 4 * s);
        const float my = std::clamp(sh.menuY - mh, 4 * s, h - mh - 4 * s);
        L.menu = panel::Box{mx, my, mw, mh};
        for (int i = 0; i < n; ++i)
            L.items.push_back(panel::Box{mx + 4 * s, my + (4 + 22 * float(i)) * s, mw - 8 * s, 22 * s});
    }
    L.grip = panel::Box{w - 18 * s, 0, 18 * s, 18 * s};  // 3.0.11-beta.241
    // 3.0.18-beta.105: the search's magnifier, left of «Усі»'s gear (where the gear stands on the other tabs)
    L.searchButton = panel::Box{w - (sh.tab == Tab::All ? 72 : 46) * s, 5 * s, 22 * s, 22 * s};
    if (sh.tab == Tab::All) {  // 3.0.11-beta.243: «Усі»'s filters - a gear left of the grip, its menu under it
        L.filtersButton = panel::Box{w - 46 * s, 5 * s, 22 * s, 22 * s};
        if (sh.filtersOpen) {  // (3.0.26-beta.7: its fifth row - the blocked list)
            float fw = 0;
            for (const std::string& f : t.filters) fw = std::max(fw, m(f, 12 * s, false));
            fw = std::max(fw, m(t.blocked, 12 * s, false)) + 40 * s;
            const float fh = (5 * 22 + 8) * s;  // 3.0.26-beta.7: «Заблоковані…» under the four
            L.filtersMenu = panel::Box{w - fw - 8 * s, 30 * s, fw, fh};
            for (int i = 0; i < 4; ++i)
                L.filters.push_back(panel::Box{L.filtersMenu.x + 4 * s, L.filtersMenu.y + (4 + 22 * float(i)) * s,
                                               fw - 8 * s, 22 * s});
            L.blockedItem = panel::Box{L.filtersMenu.x + 4 * s, L.filtersMenu.y + (4 + 22 * 4) * s, fw - 8 * s, 22 * s};
        }
    }
    {
        L.tabsRow = panel::Box{0, 0, w, tabsH};
        // a tab's words with its badge (the room round them, L.tabPad, apart)
        const auto wordsOf = [&](const std::string& label, int unread, bool on) {
            float tw = m(label, 12 * s, true);
            if (unread > 0 && !on) tw += m(std::to_string(std::min(unread, 99)), 10 * s, true) + 14 * s;
            return tw;
        };
        float fixedWords[kTabs] = {};
        float x = 8 * s;  // at the full room (20 px a tab): where the buttons go, as before
        for (int i = 0; i < kTabs; ++i) {
            const bool on = sh.ownTab < 0 && i == int(sh.tab) && (i != int(Tab::Whisper) || sh.person.empty());
            fixedWords[i] = wordsOf(t.tabs[i], sh.unread[i], on);
            x += fixedWords[i] + 20 * s + 2 * s;
        }
        // 3.0.18-beta.105: a chat too narrow for the tabs and the magnifier - none (Ctrl+F in the field still opens it)
        if (x > L.searchButton.x) L.searchButton = panel::Box{};
        // 3.0.22-beta.48 (the owner: «его нельзя спрятать»): «—» left of the magnifier, while the tabs leave room
        if (L.searchButton.w > 0 && x <= L.searchButton.x - 24 * s)
            L.foldButton = panel::Box{L.searchButton.x - 24 * s, 5 * s, 22 * s, 22 * s};
        // 3.0.26-beta.6 (stage 5a): the own tabs and the people whispered with (the latest first, at most four), as
        // many as fit before the buttons; «+» after them while a kind is left. 3.0.26-beta.28 (the owner 15.12, «ок»:
        // at the default width a whisper's tab pushed the own tab and «+» out of the row): the own tabs first, the
        // people's in the room left before «+» - their whispers stay counted on «Шепіт»
        float limit = L.grip.x;
        for (const panel::Box* b : {&L.foldButton, &L.searchButton, &L.filtersButton})
            if (b->w > 0) limit = std::min(limit, b->x);
        limit -= 4 * s;
        // 3.0.26-beta.29 (the MCP check 15.12 on beta.28: the own tab went at a whisper - «Шепіт»'s badge made the
        // fixed tabs wider): a crowded row draws its tabs closer - less room round the words, 8 px at the least -
        // before an own tab or «+» goes
        const bool plus = !addable(sh).empty();
        float words = 0;
        int count = kTabs;
        for (int i = 0; i < kTabs; ++i) words += fixedWords[i];
        for (const int k : sh.ownTabs)
            if (k >= 0 && k < 3) words += m(t.ownTabs[k], 12 * s, true), ++count;
        const float spare = limit - 8 * s - words - float(count) * 2 * s - (plus ? 22 * s : 0);
        L.tabPad = std::clamp(std::floor(spare / float(count) * 4) / 4, 8 * s, 20 * s);
        x = 8 * s;
        for (int i = 0; i < kTabs; ++i) {
            const float tw = fixedWords[i] + L.tabPad;
            L.tabs.push_back(panel::Box{x, 4 * s, tw, tabsH - 4 * s});
            L.tabRefs.push_back(TabRef{Tab(i), std::string(), -1});
            x += tw + 2 * s;
        }
        const auto extra = [&](const std::string& label, int unread, bool on, TabRef ref, float keep) {
            const float tw = wordsOf(label, unread, on) + L.tabPad;
            if (x + tw + keep > limit) return false;
            L.tabs.push_back(panel::Box{x, 4 * s, tw, tabsH - 4 * s});
            L.tabRefs.push_back(std::move(ref));
            x += tw + 2 * s;
            return true;
        };
        bool room = true;
        for (size_t i = 0; room && i < sh.ownTabs.size(); ++i)
            if (sh.ownTabs[i] >= 0 && sh.ownTabs[i] < 3)
                room = extra(t.ownTabs[sh.ownTabs[i]], 0, false, TabRef{Tab::All, std::string(), sh.ownTabs[i]}, 0);
        const float keep = plus ? 24 * s : 0;  // «+» and its gap
        bool people = room;
        for (size_t i = 0; people && i < sh.personTabs.size() && i < kPersonTabs; ++i) {
            const std::string& who = sh.personTabs[i];
            const bool on = sh.ownTab < 0 && sh.tab == Tab::Whisper && sh.person == who;
            int unread = 0;
            for (size_t j = 0; j < sh.people.size() && j < sh.peopleUnread.size(); ++j)
                if (sh.people[j] == who) unread = sh.peopleUnread[j];
            people = extra(who, unread, on, TabRef{Tab::Whisper, who, -1}, keep);
        }
        if (room && plus && x + 22 * s <= limit) L.addTab = panel::Box{x, 5 * s, 22 * s, 22 * s};
        if (classic) {  // the whisper's name, the channel's chip, the words, the counter, two round buttons
            L.input = panel::Box{0, h - inputH, w, inputH};
            const float d = inputH - 8 * s;
            L.channelsButton = panel::Box{w - 4 * s - d, L.input.y + 4 * s, d, d};
            L.whispersButton = panel::Box{L.channelsButton.x - 4 * s - d, L.input.y + 4 * s, d, d};
            if (in.voice) L.voiceButton = panel::Box{L.whispersButton.x - 4 * s - d, L.input.y + 4 * s, d, d};
            const float right = in.voice ? L.voiceButton.x : L.whispersButton.x;  // 3.0.26-beta.14: the microphone
            L.name = panel::Box{4 * s, L.input.y + 3 * s, std::clamp(w * 0.2f, 70 * s, 120 * s), inputH - 6 * s};
            if (!in.whisper.empty()) L.clear = panel::Box{L.name.x + L.name.w - L.name.h, L.name.y, L.name.h, L.name.h};
            const float chipW = m(classicChip(in, t), 12 * s, false) + 30 * s;
            L.mode = panel::Box{L.name.x + L.name.w + 8 * s, L.input.y + 4 * s, chipW, inputH - 8 * s};
            const float fieldX = L.mode.x + L.mode.w + 8 * s;
            L.field = panel::Box{fieldX, L.input.y, std::max(0.0f, right - 6 * s - fieldX), inputH};
        } else {
            L.input = panel::Box{8 * s, h - 8 * s - inputH, w - 16 * s, inputH};
            const bool whisper = !in.whisper.empty() || in.whisperFocus;
            const float chipW = m(chipText(in, t), 12 * s, true) + (whisper ? 18 : 30) * s;
            L.mode = panel::Box{L.input.x + 4 * s, L.input.y + 4 * s, chipW, inputH - 8 * s};
            float fieldX = L.mode.x + L.mode.w + 8 * s;
            if (!in.whisper.empty()) {
                L.clear = panel::Box{L.mode.x + L.mode.w + 2 * s, L.mode.y, L.mode.h, L.mode.h};
                fieldX = L.clear.x + L.clear.w + 6 * s;
            }
            float right = L.input.x + L.input.w - 8 * s;
            if (in.voice) {  // 3.0.26-beta.14: the microphone at the line's right
                const float d = inputH - 8 * s;
                L.voiceButton = panel::Box{L.input.x + L.input.w - 4 * s - d, L.input.y + 4 * s, d, d};
                right = L.voiceButton.x - 6 * s;
            }
            L.field = panel::Box{fieldX, L.input.y, std::max(0.0f, right - fieldX), inputH};
        }
        if (!in.counter.empty()) {  // 3.0.26-beta.3: «9 / 70» at the field's right
            const float cw = std::ceil(m(in.counter, 11 * s, false)) + 4 * s;
            L.counter = panel::Box{L.field.x + L.field.w - cw, L.input.y, cw, inputH};
            L.field.w = std::max(0.0f, L.field.w - cw - 6 * s);
        }
        if (sh.scroll > 0) {  // 3.0.26-beta.6: «N нових ↓» - as wide as its words
            const float nw = std::max(30 * s, std::ceil(m(newerText(sh.newer, t), 11 * s, true)) + 16 * s);
            L.newer = panel::Box{L.lines.x + L.lines.w - nw, L.lines.y + L.lines.h - 19 * s, nw, 18 * s};
        }
        if (commandHints(in.text)) {  // 3.0.11-beta.240: over the rows' bottom, under the newest
            float hw = 0;
            for (const std::string& c : t.commands) hw = std::max(hw, m(c, 12 * s, false));
            const float hh = (4 * 18 + 8) * s;
            L.hints = panel::Box{L.lines.x, L.lines.y + L.lines.h - hh, std::min(L.lines.w, hw + 20 * s), hh};
        }
        if (!in.voiceBar.empty()) {  // 3.0.26-beta.14: the microphone's bar over the rows' bottom left (over the
            // commands' hints when they show; clear of «N нових ↓»)
            float vw = std::min(L.lines.w, std::ceil(m(in.voiceBar, 11.5f * s, false)) + 22 * s);
            if (L.newer.w > 0) vw = std::min(vw, L.newer.x - L.lines.x - 4 * s);
            const float bottom = L.hints.w > 0 ? L.hints.y - 2 * s : L.lines.y + L.lines.h;
            L.voiceBar = panel::Box{L.lines.x, bottom - 20 * s, std::max(0.0f, vw), 20 * s};
        }
    }
    {  // a list: the classic look's round buttons' over the line at its right; «+»'s and a tab's under them
        panel::Box by;
        bool below = false;
        std::vector<std::string> items;
        if (classic && sh.popup == kPopupWhispers) {
            by = L.whispersButton;
            for (size_t i = 0; i < sh.people.size() && i < kPopupMost; ++i) items.push_back(sh.people[i]);
        } else if (classic && sh.popup == kPopupChannels) {
            by = L.channelsButton;
            for (int i = 0; i < 3; ++i) items.push_back(channelName(i, t));
        } else if (sh.popup == kPopupAddTab && L.addTab.w > 0) {  // 3.0.26-beta.6
            by = L.addTab, below = true;
            for (const int k : addable(sh)) items.push_back(t.ownTabs[k]);
        } else if (sh.popup == kPopupBlocked && L.filtersButton.w > 0) {  // 3.0.26-beta.7: under the gear
            by = L.filtersButton, below = true;
            for (size_t i = 0; i < sh.blocked.size() && i < kPopupMost; ++i) items.push_back(sh.blocked[i]);
        } else if (sh.popup == kPopupTab && sh.popupTab >= kTabs && size_t(sh.popupTab) < L.tabs.size()) {
            by = L.tabs[size_t(sh.popupTab)], below = true;
            items.push_back(t.closeTab);
        }
        const std::string noneText = sh.popup == kPopupWhispers   ? t.noWhispers
                                     : sh.popup == kPopupBlocked ? (sh.blockedWaiting ? t.waiting : t.noBlocked)
                                                                 : std::string();
        const bool none = items.empty() && (sh.popup == kPopupWhispers || sh.popup == kPopupBlocked);
        const float side = sh.popup == kPopupBlocked ? m(t.unblock, 12 * s, false) + 16 * s : 0.0f;
        if (by.w > 0 && (!items.empty() || none)) {
            float pw = none ? m(noneText, 12 * s, false) : 0.0f;
            for (const std::string& x : items) pw = std::max(pw, m(x, 12 * s, false));
            pw += 28 * s + (items.empty() ? 0.0f : side + 8 * s);
            const float ph = (float(none ? 1 : items.size()) * 22 + 8) * s;
            const float most = std::max(4 * s, w - pw - 4 * s);
            const float px = std::clamp(below ? by.x : by.x + by.w - pw, 4 * s, most);
            const float py = below ? std::min(by.y + by.h + 2 * s, std::max(4 * s, h - ph - 4 * s))
                                   : std::max(4 * s, L.input.y - 4 * s - ph);
            L.popup = panel::Box{px, py, pw, ph};
            for (size_t i = 0; i < items.size(); ++i)
                L.popupItems.push_back(panel::Box{px + 4 * s, py + (4 + 22 * float(i)) * s, pw - 8 * s, 22 * s});
            if (side > 0)  // 3.0.26-beta.7: each name's «Розблокувати» at its right
                for (const panel::Box& b : L.popupItems)
                    L.popupSide.push_back(panel::Box{b.x + b.w - side, b.y + 2 * s, side, b.h - 4 * s});
        }
    }
    L.w = int(std::ceil(w));
    L.h = int(std::ceil(h));
    L.x = left;
    L.y = bottom - L.h;
    return L;
}

void shown(const Layout& L, const std::vector<Row>& rows, int scroll, size_t& first, size_t& count) {
    const size_t n = rows.size();
    const size_t up = std::min(n, size_t(std::max(0, scroll)));
    const size_t end = n - up;
    count = std::min(end, size_t(std::max(0, L.rows)));
    first = end - count;
}

bool pressIsChats(Part p) {
    return p == Part::Grip || p == Part::Bar || p == Part::Lines || p == Part::Name || p == Part::Link ||
           p == Part::Field;
}

Hit hitTest(const Layout& L, const std::vector<Row>& rows, const Show& sh, float x, float y) {
    if (!L.glass.contains(x, y)) return Hit{};
    for (size_t i = 0; i < L.popupSide.size(); ++i)  // 3.0.26-beta.7: a blocked name's «Розблокувати»
        if (L.popupSide[i].contains(x, y)) return Hit{Part::Unblock, int(i)};
    for (size_t i = 0; i < L.popupItems.size(); ++i)  // 3.0.26-beta.5: a round button's list over all
        if (L.popupItems[i].contains(x, y)) return Hit{Part::Popup, int(i)};
    if (L.popup.w > 0 && L.popup.contains(x, y)) return Hit{Part::Body, -1};
    for (size_t i = 0; i < L.items.size(); ++i)  // 3.0.11-beta.242: a name's menu over all
        if (L.items[i].contains(x, y)) return Hit{Part::Item, int(i)};
    for (size_t i = 0; i < L.filters.size(); ++i)  // 3.0.11-beta.243: the filters' menu
        if (L.filters[i].contains(x, y)) return Hit{Part::Filter, int(i)};
    if (L.blockedItem.w > 0 && L.blockedItem.contains(x, y)) return Hit{Part::Blocked, -1};  // 3.0.26-beta.7
    if (L.filtersMenu.w > 0 && L.filtersMenu.contains(x, y)) return Hit{Part::Body, -1};
    if (L.filtersButton.w > 0 && L.filtersButton.contains(x, y)) return Hit{Part::Filters, -1};
    if (L.voiceBar.w > 0 && L.voiceBar.contains(x, y)) return Hit{Part::VoiceBar, -1};  // 3.0.26-beta.14
    if (L.searchButton.w > 0 && L.searchButton.contains(x, y)) return Hit{Part::Search, -1};  // 3.0.18-beta.105
    if (L.foldButton.w > 0 && L.foldButton.contains(x, y)) return Hit{Part::Fold, -1};  // 3.0.22-beta.48
    if (L.menu.w > 0 && L.menu.contains(x, y)) return Hit{Part::Body, -1};
    if (L.grip.w > 0 && L.grip.contains(x, y)) return Hit{Part::Grip, -1};  // 3.0.11-beta.241
    if (L.addTab.w > 0 && L.addTab.contains(x, y)) return Hit{Part::AddTab, -1};  // 3.0.26-beta.6
    if (L.up.w > 0 && L.up.contains(x, y)) return Hit{Part::Up, -1};  // 3.0.26-beta.5
    if (L.down.w > 0 && L.down.contains(x, y)) return Hit{Part::Down, -1};
    {
        for (size_t i = 0; i < L.tabs.size(); ++i)
            if (L.tabs[i].contains(x, y)) return Hit{Part::Tab, int(i)};
        if (L.newer.w > 0 && L.newer.contains(x, y)) return Hit{Part::Newer, -1};
        if (L.clear.w > 0 && L.clear.contains(x, y)) return Hit{Part::Clear, -1};
        if (L.name.w > 0 && L.name.contains(x, y)) return Hit{Part::NameField, -1};  // 3.0.26-beta.5
        if (L.voiceButton.w > 0 && L.voiceButton.contains(x, y)) return Hit{Part::Voice, -1};  // 3.0.26-beta.14
        if (L.whispersButton.w > 0 && L.whispersButton.contains(x, y)) return Hit{Part::Whispers, -1};
        if (L.channelsButton.w > 0 && L.channelsButton.contains(x, y)) return Hit{Part::Channels, -1};
        if (L.mode.contains(x, y)) return Hit{Part::Mode, -1};
        if (L.input.contains(x, y)) return Hit{Part::Field, -1};
    }
    if (rows.size() > size_t(std::max(0, L.rows)) &&  // 3.0.11-beta.245: the scroll bar (a little wider to take)
        x >= L.bar.x - 4 * L.s && x <= L.bar.x + L.bar.w + 4 * L.s && y >= L.bar.y && y <= L.bar.y + L.bar.h)
        return Hit{Part::Bar, -1};
    if (L.lines.contains(x, y)) {
        size_t first = 0, count = 0;
        shown(L, rows, sh.scroll, first, count);
        const float top = L.lines.y + L.lines.h - float(count) * L.rowH;
        if (y >= top) {
            const size_t r = first + size_t((y - top) / L.rowH);
            if (r < first + count)
                for (const Piece& p : rows[r])
                    if (x >= L.lines.x + p.x && x < L.lines.x + p.x + p.w) {
                        if (p.name) return Hit{Part::Name, p.line};
                        if (p.item) return Hit{Part::Link, p.item};  // 3.0.11-beta.244
                        if (p.mob) return Hit{Part::Link, -p.mob};
                    }
            if (r < first + count && !rows[r].empty()) return Hit{Part::Lines, rows[r].front().line};  // .243
        }
        return Hit{Part::Lines, -1};
    }
    return Hit{Part::Body, -1};
}

int fitWidth(int width, float scale, int targetWidth) {
    const float s = scale > 0 ? scale : 1.0f;
    const int most = int(std::floor((float(targetWidth) - 20 * s) / s));
    return std::max(120, std::min(width, most));
}

// 3.0.26-beta.3: the field's words as drawn - a space after a space (or first) no-break, else RmlUi folds it away and
// the caret, measured with it, stands off
static std::string keptSpaces(const std::string& text) {
    std::string out;
    out.reserve(text.size() + 8);
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == ' ' && (i == 0 || text[i - 1] == ' '))
            out += "\xC2\xA0";
        else
            out += text[i];
    }
    return out;
}

namespace {

struct FieldView {
    size_t start = 0;
    std::string prefix;
};

FieldView fieldView(const Layout& L, const Input& in, const Measure& m) {
    const float px = 12 * L.s, room = L.field.w - 4 * L.s;
    const size_t caret = std::min(in.caret, in.text.size());
    FieldView f;
    const std::string dots = "\xE2\x80\xA6";
    while (f.start < in.text.size() &&
           m((f.start ? dots : "") + keptSpaces(in.text.substr(f.start)), px, false) > room) {
        if (f.start >= caret) break;  // the caret stays in sight
        f.start = utf8Next(in.text, f.start);
    }
    f.prefix = f.start ? dots : "";
    return f;
}

float fieldX(const FieldView& f, const Layout& L, const Input& in, const Measure& m, size_t byte) {
    byte = std::min(byte, in.text.size());
    if (byte <= f.start) return f.prefix.empty() ? 0.0f : m(f.prefix, 12 * L.s, false);
    return m(f.prefix + keptSpaces(in.text.substr(f.start, byte - f.start)), 12 * L.s, false);
}

}  // namespace

size_t fieldByteAt(const Layout& L, const Input& in, const Measure& m, float x) {
    const FieldView f = fieldView(L, in, m);
    const float want = x - L.field.x;
    size_t best = f.start;
    float bestGap = std::abs(want - fieldX(f, L, in, m, f.start));
    for (size_t at = f.start; at < in.text.size();) {
        at = utf8Next(in.text, at);
        const float gap = std::abs(want - fieldX(f, L, in, m, at));
        if (gap < bestGap) {
            bestGap = gap;
            best = at;
        }
    }
    return best;
}

std::string fieldText(const Layout& L, const Input& in, const Measure& m, float& caretX) {
    const FieldView f = fieldView(L, in, m);
    caretX = fieldX(f, L, in, m, std::min(in.caret, in.text.size()));
    return f.prefix + keptSpaces(in.text.substr(f.start));
}

std::vector<Words> words(const Layout& L, const std::vector<Row>& rows, const Input& in, const Show& sh,
                         const Texts& t, const Measure& m) {
    std::vector<Words> out;
    const float s = L.s;
    {
        for (size_t i = 0; i < L.tabs.size(); ++i) {
            const panel::Box& b = L.tabs[i];
            const bool on = tabOn(L, sh, i);  // 3.0.26-beta.6: the people's and the own tabs too
            const std::string label = tabLabel(L, t, i);
            const float lw = std::ceil(m(label, 12 * s, true)) + 2;
            // 3.0.24-beta.47 (the audit 28.11: the quiet tabs 2.24:1 over a town's light stones): muted, not faint
            out.push_back(Words{panel::Box{b.x + L.tabPad / 2, b.y, lw, b.h - 3 * s}, label,
                                on ? kText : int(i) == sh.hoverTab ? kHoverTab : kMuted, 12 * s, true, Align::Left});
            const panel::Box badge = badgeBox(L, int(i), sh, t, m);
            if (badge.w > 0)
                out.push_back(Words{badge, std::to_string(std::min(tabUnread(L, sh, i), 99)), kOnBadge, 10 * s, true,
                                    Align::Center});
        }
    }
    size_t first = 0, count = 0;
    shown(L, rows, sh.scroll, first, count);
    const float top = L.lines.y + L.lines.h - float(count) * L.rowH;
    for (size_t r = first; r < first + count; ++r)
        for (const Piece& p : rows[r]) {
            std::string text = p.text;
            while (!text.empty() && text.back() == ' ') text.pop_back();
            // 3.0.26-beta.3 (R4 of the chat page: «Tongue×1»): its leading spaces as room before its words
            size_t lead = 0;
            while (lead < text.size() && text[lead] == ' ') ++lead;
            if (lead >= text.size()) continue;
            const float dx = lead ? m(text.substr(0, lead), L.px, p.bold) : 0.0f;
            out.push_back(Words{panel::Box{L.lines.x + p.x + dx, top + float(r - first) * L.rowH, p.w - dx, L.rowH},
                                keptSpaces(text.substr(lead)), p.rgb, L.px, p.bold,
                                p.pill ? Align::Center : Align::Left});
        }
    const bool classic = isClassic(L);
    const std::string chip = chipFor(L, in, t);
    if (classic)  // 3.0.26-beta.5: dark on the white line, after its dot
        out.push_back(Words{panel::Box{L.mode.x + 19 * s, L.mode.y, std::ceil(m(chip, 12 * s, false)) + 2, L.mode.h},
                            chip, kInk, 12 * s, false, Align::Left});
    else
        out.push_back(Words{panel::Box{L.mode.x + 8 * s, L.mode.y, std::ceil(m(chip, 12 * s, true)) + 2, L.mode.h},
                            chip, chipRgb(in), 12 * s, true, Align::Left});
    if (L.clear.w > 0)  // ×
        out.push_back(Words{L.clear, "\xC3\x97",
                            classic ? (sh.hoverClear ? kInk : kInkQuiet) : sh.hoverClear ? kText : kMuted, 13 * s, true,
                            Align::Center});
    if (L.name.w > 0) {  // 3.0.26-beta.5: the whisper's name, or what its field is for
        const float right = L.clear.w > 0 ? L.clear.x : L.name.x + L.name.w;
        const panel::Box b{L.name.x + 6 * s, L.name.y, std::max(0.0f, right - L.name.x - 8 * s), L.name.h};
        if (!in.whisper.empty())
            out.push_back(Words{b, in.whisper, kInk, 12 * s, false, Align::Left});
        else if (!in.whisperFocus && !t.whisperName.empty())
            out.push_back(Words{b, t.whisperName, kInkQuiet, 11.5f * s, false, Align::Left});
    }
    if (L.newer.w > 0) out.push_back(Words{L.newer, newerText(sh.newer, t), kText, 11 * s, true, Align::Center});
    const size_t menusFrom = out.size();  // 3.0.26-beta.7: the menus' words over the rows' (marked below)
    for (size_t i = 0; i < L.items.size(); ++i)
        out.push_back(Words{panel::Box{L.items[i].x + 8 * s, L.items[i].y, L.items[i].w - 12 * s, L.items[i].h},
                            t.menu[menuAction(sh, int(i))], int(i) == sh.hoverItem ? kText : kMuted, 12 * s, false,
                            Align::Left});
    for (size_t i = 0; i < L.filters.size(); ++i)  // 3.0.11-beta.243
        out.push_back(Words{panel::Box{L.filters[i].x + 26 * s, L.filters[i].y, L.filters[i].w - 30 * s,
                                       L.filters[i].h},
                            t.filters[i], int(i) == sh.hoverFilter ? kText : kMuted, 12 * s, false, Align::Left});
    if (L.blockedItem.w > 0)  // 3.0.26-beta.7: «Заблоковані…»
        out.push_back(Words{panel::Box{L.blockedItem.x + 26 * s, L.blockedItem.y, L.blockedItem.w - 30 * s,
                                       L.blockedItem.h},
                            t.blocked, sh.hoverBlocked ? kText : kMuted, 12 * s, false, Align::Left});
    for (size_t i = menusFrom; i < out.size(); ++i) out[i].top = true;
    if (sh.hoverRowLine >= 0 && sh.clockSec >= 0) {  // 3.0.11-beta.243: the line pointed at - its time at its right
        size_t first = 0, count = 0;
        shown(L, rows, sh.scroll, first, count);
        const float top = L.lines.y + L.lines.h - float(count) * L.rowH;
        for (size_t r = first; r < first + count; ++r) {
            if (rows[r].empty() || rows[r].front().line != sh.hoverRowLine) continue;
            const uint64_t at =
                size_t(sh.hoverRowLine) < sh.lineTimes.size() ? sh.lineTimes[size_t(sh.hoverRowLine)] : 0;
            if (!at || at > sh.nowMs) break;
            const std::string when = clock(sh.nowMs - at, sh.clockSec);
            const float tw = std::ceil(m(when, 10.5f * s, false)) + 6;
            out.push_back(Words{panel::Box{L.lines.x + L.lines.w - tw, top + float(r - first) * L.rowH, tw, L.rowH},
                                when, kFaint, 10.5f * s, false, Align::Right});
            break;
        }
    }
    if (L.hints.w > 0) {  // 3.0.11-beta.240: the commands, the one being typed lit
        for (int i = 0; i < 4; ++i) {
            std::string line = t.commands[i];
            if (i == 3) {
                const size_t at = line.find("{1}");
                if (at != std::string::npos) line.replace(at, 3, in.replyTo.empty() ? "\xE2\x80\x94" : in.replyTo);
            }
            const bool typed = in.text.size() > 1 && line.rfind(in.text, 0) == 0;
            out.push_back(Words{panel::Box{L.hints.x + 10 * s, L.hints.y + (4 + 18 * float(i)) * s, L.hints.w - 14 * s,
                                           18 * s},
                                line, typed ? kText : kMuted, 12 * s, typed, Align::Left});
        }
    }
    if (L.counter.w > 0)  // 3.0.26-beta.3
        out.push_back(Words{L.counter, in.counter, classic ? kInkQuiet : kFaint, 11 * s, false, Align::Right});
    if (L.voiceBar.w > 0) {  // 3.0.26-beta.14: the microphone's bar, over the rows' words
        Words w{panel::Box{L.voiceBar.x + 10 * s, L.voiceBar.y, std::max(0.0f, L.voiceBar.w - 14 * s), L.voiceBar.h},
                in.voiceBar, in.voiceAlert ? kSystem : kText, 11.5f * s, false, Align::Left};
        w.top = true;
        out.push_back(std::move(w));
    }
    if (in.text.empty()) {
        const std::string& hint = in.searching                         ? t.searchHint
                                  : in.walk && !in.typing                ? t.walk  // 3.0.18-beta.208
                                  : (in.battle || in.own) && !in.typing ? t.type
                                                                        : t.send;
        const float dx = in.own && in.typing ? 4 * s : 0.0f;  // .26-beta.3: clear of the caret
        // 3.0.26-beta.15 (the owner 13.12): none while the whisper's name field has the keys - its caret is there
        if (in.searching || !in.whisperFocus)
            out.push_back(Words{panel::Box{L.field.x + dx, L.field.y, L.field.w - dx, L.field.h}, hint,
                                classic ? kInkQuiet : kFaint, 11.5f * s, false, Align::Left});
    } else {
        float caretX = 0;
        const std::string shownText = fieldText(L, in, m, caretX);
        out.push_back(Words{panel::Box{L.field.x, L.field.y, L.field.w, L.field.h}, shownText,
                            classic ? kInk : kText, 12 * s, false, Align::Left});
    }
    return out;
}

std::vector<Words> popupWords(const Layout& L, const Input& in, const Show& sh, const Texts& t) {
    std::vector<Words> out;
    if (L.popup.w <= 0) return out;
    const float s = L.s;
    if (L.popupItems.empty())
        out.push_back(Words{panel::Box{L.popup.x + 12 * s, L.popup.y + 4 * s, L.popup.w - 16 * s, 22 * s},
                            sh.popup == kPopupBlocked ? (sh.blockedWaiting ? t.waiting : t.noBlocked) : t.noWhispers,
                            kFaint, 12 * s, false, Align::Left});
    const bool whisper = !in.whisper.empty() || in.whisperFocus;
    for (size_t i = 0; i < L.popupItems.size(); ++i) {
        const panel::Box& b = L.popupItems[i];
        std::string text;
        bool here = false, lacks = false;
        if (sh.popup == kPopupChannels) {
            text = channelName(int(i), t);
            here = !whisper && in.mode == int(i);
            lacks = (i == 1 && !sh.hasParty) || (i == 2 && !sh.hasGuild);
        } else if (sh.popup == kPopupWhispers) {
            if (i < sh.people.size()) text = sh.people[i];
            here = !text.empty() && in.whisper == text;
        } else if (sh.popup == kPopupAddTab) {  // 3.0.26-beta.6
            const std::vector<int> kinds = addable(sh);
            if (i < kinds.size()) text = t.ownTabs[kinds[i]];
        } else if (sh.popup == kPopupBlocked) {  // 3.0.26-beta.7
            if (i < sh.blocked.size()) text = sh.blocked[i];
            if (i < L.popupSide.size())
                out.push_back(Words{L.popupSide[i], t.unblock, int(i) == sh.hoverUnblock ? kText : kParty, 12 * s,
                                    false, Align::Center});
        } else {
            text = t.closeTab;
        }
        const uint32_t rgb = lacks ? kFaint : here || int(i) == sh.hoverPopup ? kText : kMuted;
        const float dx = sh.popup == kPopupChannels || sh.popup == kPopupWhispers ? 18 * s : 8 * s;
        out.push_back(Words{panel::Box{b.x + dx, b.y, b.w - dx - 4 * s, b.h}, text, rgb, 12 * s, here, Align::Left});
    }
    return out;
}

// ---- 3.0.26-beta.6 (the chat's way B, stage 5a) ----

bool keysWalk(const Input& in) { return (in.walk || in.battle) && !in.typing && !in.whisperFocus; }

bool worldKeys(Focus f) { return f == Focus::None || f == Focus::Words; }  // 3.0.26-beta.27

bool typeAfterName(const Input& in) { return in.whisperFocus && !in.whisper.empty(); }  // 3.0.26-beta.27

bool tabOn(const Layout& L, const Show& sh, size_t i) {
    if (i >= L.tabRefs.size()) return false;
    const TabRef& r = L.tabRefs[i];
    if (r.own >= 0) return sh.ownTab == r.own;
    if (sh.ownTab >= 0) return false;
    if (!r.person.empty()) return sh.tab == Tab::Whisper && sh.person == r.person;
    if (r.tab != sh.tab) return false;
    if (r.tab != Tab::Whisper || sh.person.empty()) return true;
    for (const TabRef& o : L.tabRefs)  // their own tab lit instead, if they have one
        if (o.person == sh.person) return false;
    return true;
}

bool showsOwn(int kind, const Line& l) {
    switch (kind) {
        case 0: return l.kind == Kind::System;
        case 1: return l.kind == Kind::Loot;
        case 2: return l.kind == Kind::Announce;
        default: return false;
    }
}

void keepPersonTab(std::vector<std::string>& tabs, const std::vector<std::string>& people, const std::string& who,
                   const std::string& shown) {
    if (who.empty() || std::find(tabs.begin(), tabs.end(), who) != tabs.end()) return;
    while (tabs.size() >= kPersonTabs) {
        size_t drop = tabs.size(), at = 0;
        for (size_t i = 0; i < tabs.size(); ++i) {
            if (tabs[i] == shown) continue;
            const size_t k = size_t(std::find(people.begin(), people.end(), tabs[i]) - people.begin());
            if (drop == tabs.size() || k >= at) drop = i, at = k;
        }
        if (drop == tabs.size()) return;
        tabs.erase(tabs.begin() + std::ptrdiff_t(drop));
    }
    tabs.push_back(who);
}

std::vector<int> addable(const Show& sh) {
    std::vector<int> out;
    for (int k = 0; k < 3; ++k)
        if (std::find(sh.ownTabs.begin(), sh.ownTabs.end(), k) == sh.ownTabs.end()) out.push_back(k);
    return out;
}

namespace {
// UTF-8's code at `i` (`next` past it), the one before `i`; a letter or a digit (Latin, Greek, Cyrillic) - not a
// word's edge
uint32_t codeAt(const std::string& s, size_t i, size_t& next) {
    const unsigned char c = static_cast<unsigned char>(s[i]);
    const int n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
    uint32_t v = n == 1 ? c : n == 2 ? c & 0x1F : n == 3 ? c & 0x0F : c & 0x07;
    next = i + 1;
    for (int k = 1; k < n && next < s.size(); ++k, ++next) v = v << 6 | (static_cast<unsigned char>(s[next]) & 0x3F);
    return v;
}
uint32_t codeBefore(const std::string& s, size_t i) {
    size_t at = i;
    while (at > 0 && (static_cast<unsigned char>(s[at - 1]) & 0xC0) == 0x80) --at;
    if (at > 0) --at;
    size_t next = 0;
    return codeAt(s, at, next);
}
bool wordLetter(uint32_t c) {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' ||
           (c >= 0xC0 && c <= 0x24F && c != 0xD7 && c != 0xF7) || (c >= 0x370 && c <= 0x3FF) ||
           (c >= 0x400 && c <= 0x52F);
}
}  // namespace

bool mentioned(const Line& l, const std::string& ownName) {
    if (ownName.empty() || (l.kind != Kind::Public && l.kind != Kind::Party && l.kind != Kind::Guild)) return false;
    const std::string me = settings::foldCase(ownName);
    if (me.empty() || settings::foldCase(l.who) == me) return false;
    std::string said;
    for (const Span& sp : l.spans)
        if (!sp.name) said += sp.text;
    const std::string folded = settings::foldCase(said);
    for (size_t at = folded.find(me); at != std::string::npos; at = folded.find(me, at + 1)) {
        size_t next = 0;
        const bool start = at == 0 || !wordLetter(codeBefore(folded, at));
        const bool end = at + me.size() >= folded.size() || !wordLetter(codeAt(folded, at + me.size(), next));
        if (start && end) return true;
    }
    return false;
}

std::vector<uint32_t> serialsOf(const std::vector<const Line*>& lines) {
    std::vector<uint32_t> out;
    out.reserve(lines.size());
    for (const Line* l : lines) out.push_back(l ? l->serial : 0);
    return out;
}

Anchor anchorAt(const std::vector<Row>& rows, const std::vector<uint32_t>& serials, int row) {
    if (row < 0 || size_t(row) >= rows.size() || rows[size_t(row)].empty()) return Anchor{};
    const int li = rows[size_t(row)].front().line;
    if (li < 0 || size_t(li) >= serials.size() || serials[size_t(li)] == 0) return Anchor{};
    int k = 0;
    for (size_t r = size_t(row); r > 0 && !rows[r - 1].empty() && rows[r - 1].front().line == li; --r) ++k;
    return Anchor{serials[size_t(li)], k};
}

int rowOf(const Anchor& a, const std::vector<Row>& rows, const std::vector<uint32_t>& serials) {
    if (a.serial == 0) return -1;
    for (size_t r = rows.size(); r-- > 0;) {
        if (rows[r].empty()) continue;
        const int li = rows[r].front().line;
        if (li < 0 || size_t(li) >= serials.size() || serials[size_t(li)] != a.serial) continue;
        size_t first = r;  // r: its line's last row
        while (first > 0 && !rows[first - 1].empty() && rows[first - 1].front().line == li) --first;
        return int(std::min(first + size_t(std::max(0, a.k)), r));
    }
    return -1;
}

Anchor anchorOf(const std::vector<Row>& rows, const std::vector<uint32_t>& serials, int scroll) {
    if (scroll <= 0 || rows.empty()) return Anchor{};
    return anchorAt(rows, serials, int(rows.size() - 1 - std::min(rows.size() - 1, size_t(scroll))));
}

int scrollTo(const Anchor& a, const std::vector<Row>& rows, const std::vector<uint32_t>& serials, int fallback) {
    const int r = rowOf(a, rows, serials);
    return r < 0 ? fallback : int(rows.size()) - 1 - r;
}

std::string rowText(const Row& row) {
    std::string out;
    for (const Piece& p : row) out += p.text;
    return out;
}

namespace {
// Where a byte of a row's words stands (from the rows' left), its end past the last
float xAt(const Row& row, size_t at, float px, const Measure& m) {
    size_t off = 0;
    for (const Piece& p : row) {
        if (at <= off + p.text.size()) return p.x + (at > off ? m(p.text.substr(0, at - off), px, p.bold) : 0.0f);
        off += p.text.size();
    }
    return row.empty() ? 0.0f : row.back().x + row.back().w;
}
}  // namespace

Spot spotAt(const Layout& L, const std::vector<Row>& rows, int scroll, float x, float y, const Measure& m) {
    size_t first = 0, count = 0;
    shown(L, rows, scroll, first, count);
    if (count == 0) return Spot{};
    const float top = L.lines.y + L.lines.h - float(count) * L.rowH;
    if (y < top) return Spot{int(first), 0};
    const size_t r = std::min(first + count - 1, first + size_t((y - top) / L.rowH));
    const float rx = x - L.lines.x;
    size_t off = 0;
    for (const Piece& p : rows[r]) {
        if (rx < p.x) return Spot{int(r), off};
        if (rx <= p.x + p.w) {  // inside it: the nearest letters' edge
            size_t best = 0;
            float bestD = std::fabs(rx - p.x);
            for (size_t i = 0; i < p.text.size();) {
                size_t n = i + 1;
                while (n < p.text.size() && (static_cast<unsigned char>(p.text[n]) & 0xC0) == 0x80) ++n;
                const float d = std::fabs(rx - (p.x + m(p.text.substr(0, n), L.px, p.bold)));
                if (d < bestD) bestD = d, best = n;
                i = n;
            }
            return Spot{int(r), off + best};
        }
        off += p.text.size();
    }
    return Spot{int(r), off};
}

std::string selectedText(const std::vector<Row>& rows, Spot a, Spot b) {
    if (a.row < 0 || b.row < 0) return std::string();
    if (b.row < a.row || (b.row == a.row && b.at < a.at)) std::swap(a, b);
    std::string out;
    const auto trimEnd = [](std::string& s) {
        while (!s.empty() && s.back() == ' ') s.pop_back();
    };
    for (int r = a.row; r <= b.row && size_t(r) < rows.size(); ++r) {
        const std::string text = rowText(rows[size_t(r)]);
        const size_t from = r == a.row ? std::min(a.at, text.size()) : 0;
        const size_t to = r == b.row ? std::min(b.at, text.size()) : text.size();
        if (r > a.row) {  // a line's next row joins it; another line - on a line of its own
            const bool same = !rows[size_t(r)].empty() && !rows[size_t(r) - 1].empty() &&
                              rows[size_t(r)].front().line == rows[size_t(r) - 1].back().line;
            if (!same) {
                trimEnd(out);
                out += '\n';
            }
        }
        if (to > from) out += text.substr(from, to - from);
    }
    trimEnd(out);
    return out;
}

std::string newerText(int count, const Texts& t) {
    if (count <= 0) return t.newer;
    const int a = count % 10, b = count % 100;
    const std::string& form = a == 1 && b != 11                         ? t.newOne
                              : a >= 2 && a <= 4 && (b < 12 || b > 14) ? t.newFew
                                                                       : t.newMany;
    if (form.empty()) return t.newer;
    std::string out = form;
    const size_t at = out.find("{1}");
    if (at != std::string::npos) out.replace(at, 3, std::to_string(count));
    return out;
}

std::string grouped(long long n) {
    std::string digits = std::to_string(n < 0 ? -n : n), out;
    for (size_t i = 0; i < digits.size(); ++i) {
        if (i && (digits.size() - i) % 3 == 0) out += ' ';
        out += digits[i];
    }
    return n < 0 ? "-" + out : out;
}

bool commandHints(const std::string& utf8) {
    if (utf8.empty() || utf8[0] != '/' || utf8.find(' ') != std::string::npos || utf8.size() > 2) return false;
    return utf8.size() == 1 || std::string("pgwr").find(utf8[1]) != std::string::npos;
}

bool command(const std::string& utf8, const std::string& replyTo, Command& out) {
    if (utf8.size() < 3 || utf8[0] != '/' || utf8[2] != ' ') return false;
    const char c = utf8[1];
    std::string rest = utf8.substr(3);
    while (!rest.empty() && rest.front() == ' ') rest.erase(rest.begin());
    out = Command{};
    if (c == 'p' || c == 'g') {
        if (rest.empty()) return false;
        out.mode = c == 'p' ? 1 : 2;
        out.words = rest;
        return true;
    }
    if (c == 'r') {
        if (rest.empty() || replyTo.empty()) return false;
        out.whisper = replyTo;
        out.words = rest;
        return true;
    }
    if (c != 'w') return false;
    size_t end = 0;
    if (!rest.empty() && rest[0] == '"') {  // a name with spaces: in quotes
        end = rest.find('"', 1);
        if (end == std::string::npos) return false;
        out.whisper = rest.substr(1, end - 1);
        ++end;
    } else {
        end = rest.find(' ');
        if (end == std::string::npos) return false;
        out.whisper = rest.substr(0, end);
    }
    out.words = rest.substr(std::min(rest.size(), end));
    while (!out.words.empty() && out.words.front() == ' ') out.words.erase(out.words.begin());
    return !out.whisper.empty() && !out.words.empty();
}

void sizeTo(const Layout& L, float x, float y, int& width, int& rows) {
    const float s = L.s > 0 ? L.s : 1.0f;
    width = std::clamp(int(std::lround((x - float(L.x)) / s)), kLeastWidth, kMostWidth);
    const float fixed = float(L.h) - float(L.rows) * L.rowH;  // its tabs, input and edges
    const float linesH = float(L.y + L.h) - y - fixed;
    rows = std::clamp(int(std::lround(linesH / L.rowH)), kLeastRows, kMostRows);
}

namespace {
// «… of 12.50% and below» -> «12.50%»; a number after `key`, as text
bool after(const std::string& text, const std::string& key, std::string& value) {
    const size_t at = text.find(key);
    if (at == std::string::npos) return false;
    size_t i = at + key.size(), j = i;
    while (j < text.size() && (std::isdigit(static_cast<unsigned char>(text[j])) || text[j] == '.' || text[j] == '%'))
        ++j;
    value = text.substr(i, j - i);
    return !value.empty();
}

std::string put2(std::string form, const std::string& a, const std::string& b) {
    for (const auto& [k, v] : {std::pair<std::string, std::string>{"{1}", a}, {"{2}", b}})
        if (const size_t at = form.find(k); at != std::string::npos) form.replace(at, 2 + 1, v);
    return form;
}
}  // namespace

// «Character 'NAME' is not online.» (uAthena clif_parse_PartyInvite2): NAME; "" another line
static std::string notOnlineName(const std::string& text) {
    static const std::string head = "Character '", tail = "' is not online.";
    if (text.size() <= head.size() + tail.size() || text.compare(0, head.size(), head) != 0 ||
        text.compare(text.size() - tail.size(), tail.size(), tail) != 0)
        return "";
    return text.substr(head.size(), text.size() - head.size() - tail.size());
}

bool shortSystem(const std::string& text, const Texts& t, Line& out) {
    std::string v, w;
    std::string said;
    if (after(text, "Autolooting items with drop rates of ", v) && !t.autoloot.empty()) {
        said = put2(t.autoloot, v, "");
    } else if (text.rfind("Autoloot is now off", 0) == 0 && !t.autolootOff.empty()) {
        said = t.autolootOff;
    } else if (text.rfind("Gained exp is now shown", 0) == 0 && !t.expOn.empty()) {
        said = t.expOn;
    } else if (text.rfind("Gained exp will not be shown", 0) == 0 && !t.expOff.empty()) {
        said = t.expOff;
    } else if (text.rfind("Gained zeny is now shown", 0) == 0 && !t.zenyOn.empty()) {
        said = t.zenyOn;
    } else if (text.rfind("Gained zeny will not be shown", 0) == 0 && !t.zenyOff.empty()) {
        said = t.zenyOff;
    } else if (const std::string who = notOnlineName(text); !who.empty() && !t.notOnline.empty()) {
        said = put2(t.notOnline, who, "");  // 3.0.24-beta.32: the party's invite by name, no such player online
    } else if (playlimit::Notice n; !t.limit.reached.empty() && playlimit::read(text, n)) {
        said = playlimit::words(n, t.limit, false);  // 3.0.24-beta.31: the daily play-time limit
    } else if (after(text, "Experience Gained Base:", v) && after(text, "Job:", w) && !t.expGained.empty()) {
        out.kind = Kind::Loot;  // a kill's experience: the loot's filter, «Бій»
        out.spans = {Span{put2(t.expGained, grouped(std::atoll(v.c_str())), grouped(std::atoll(w.c_str()))),
                          kBaseExp, false, false}};
        return true;
    }
    if (said.empty()) return false;
    out.kind = Kind::System;
    out.spans = {Span{said, kSystem, false, false}};
    return true;
}

std::string clock(uint64_t ago, int nowSec) {
    long long sec = (long long)nowSec - (long long)(ago / 1000);
    sec %= 86400;
    if (sec < 0) sec += 86400;
    char buf[8];
    std::snprintf(buf, sizeof buf, "%02lld:%02lld", sec / 3600, (sec / 60) % 60);
    return buf;
}

int menuAction(const Show& sh, int index) {
    // 3.0.26-beta.7: a name's six - whisper, the party, a friend, its name, the line, block (the harsh one last); a
    // line's - the chosen words (while there are), the line
    static const int named[] = {0, 4, 5, 2, 3, 1};
    if (sh.menuNamed) return named[std::clamp(index, 0, 5)];
    return hasSelection(sh) && index == 0 ? 6 : 3;
}

int menuCount(const Show& sh) { return sh.menuNamed ? 6 : hasSelection(sh) ? 2 : 1; }

bool hasSelection(const Show& sh) {
    return sh.selA.row >= 0 && sh.selB.row >= 0 && (sh.selA.row != sh.selB.row || sh.selA.at != sh.selB.at);
}

panel::Box barThumb(const Layout& L, size_t total, int scroll) {
    const size_t shownRows = size_t(std::max(1, L.rows));
    if (total <= shownRows || L.bar.h <= 0) return panel::Box{};
    const float h = std::max(L.bar.h * float(shownRows) / float(total), 14 * L.s);
    const float most = float(total - shownRows);
    const float up = std::clamp(float(scroll), 0.0f, most) / most;  // 0 the newest (the bottom), 1 the oldest
    return panel::Box{L.bar.x, L.bar.y + (L.bar.h - h) * (1 - up), L.bar.w, h};
}

int scrollAt(const Layout& L, size_t total, float y) {
    const size_t shownRows = size_t(std::max(1, L.rows));
    if (total <= shownRows || L.bar.h <= 0) return 0;
    const float h = std::max(L.bar.h * float(shownRows) / float(total), 14 * L.s);
    const float room = std::max(1.0f, L.bar.h - h);
    const float top = std::clamp(y - h / 2 - L.bar.y, 0.0f, room);
    return int(std::lround((1 - top / room) * float(total - shownRows)));
}

View view(const Layout& L, const std::vector<Row>& rows, const Input& in, const Show& sh, const Texts& t,
          const Measure& m) {
    View v;
    const float s = L.s;
    for (size_t i = 0; i < L.tabs.size(); ++i) v.badges.push_back(badgeBox(L, int(i), sh, t, m));
    v.chipRgb = chipRgb(in);
    const bool classic = isClassic(L);
    if (classic) {  // 3.0.26-beta.5: the chip's dot; the channels' list's dots
        const float d = 8 * s;
        v.dot = panel::Box{L.mode.x + 7 * s, L.mode.y + (L.mode.h - d) / 2, d, d};
        v.dotRgb = classicDot(in.mode, !in.whisper.empty() || in.whisperFocus, in.searching);
        if (sh.popup == 2)
            for (size_t i = 0; i < L.popupItems.size(); ++i) {
                const panel::Box& b = L.popupItems[i];
                v.popupDots.push_back(
                    Underline{panel::Box{b.x + 6 * s, b.y + (b.h - d) / 2, d, d}, classicDot(int(i), false, false)});
            }
    } else if (in.whisper.empty() && !in.whisperFocus) {
        const float icon = 11 * s;
        v.chevron = panel::Box{L.mode.x + L.mode.w - icon - 6 * s, L.mode.y + (L.mode.h - icon) / 2, icon, icon};
    }
    if (in.caretOn && in.whisperFocus && classic) {  // 3.0.26-beta.5: in the whisper's name field
        const float x = std::min(L.name.x + 6 * s + m(in.whisper, 12 * s, false) + 1 * s, L.name.x + L.name.w - 2 * s);
        v.caret = panel::Box{x, L.name.y + 4 * s, 1.5f * s, L.name.h - 8 * s};
        v.caretRgb = kInk;
    } else if (in.caretOn && in.whisperFocus) {
        const float x = L.mode.x + 8 * s + m(chipText(in, t), 12 * s, true) + 1 * s;
        v.caret = panel::Box{x, L.mode.y + 4 * s, 1.5f * s, L.mode.h - 8 * s};
        v.caretRgb = kWhisper;
    } else if (in.caretOn && in.typing && (in.own || !in.text.empty())) {  // .26-beta.3: the own line's empty too
        float caretX = 0;
        fieldText(L, in, m, caretX);
        v.caret = panel::Box{L.field.x + caretX, L.field.y + 6 * s, 1.5f * s, L.field.h - 12 * s};
        v.caretRgb = classic ? kInk : kText;
    }
    if (in.own && in.typing && !in.whisperFocus && in.anchor != std::string::npos && in.anchor != in.caret) {
        const FieldView f = fieldView(L, in, m);
        const float a = fieldX(f, L, in, m, std::min(in.anchor, in.caret));
        const float b = fieldX(f, L, in, m, std::max(in.anchor, std::min(in.caret, in.text.size())));
        if (b > a) v.chosen = panel::Box{L.field.x + a, L.field.y + 5 * s, b - a, L.field.h - 10 * s};
    }
    v.thumb = barThumb(L, rows.size(), sh.scroll);
    if (hasSelection(sh)) {  // 3.0.26-beta.7: the rows' chosen words, a box a row shown
        Spot a = sh.selA, b = sh.selB;
        if (b.row < a.row || (b.row == a.row && b.at < a.at)) std::swap(a, b);
        size_t first = 0, count = 0;
        shown(L, rows, sh.scroll, first, count);
        const float top = L.lines.y + L.lines.h - float(count) * L.rowH;
        for (size_t r = first; r < first + count; ++r) {
            if (int(r) < a.row || int(r) > b.row) continue;
            const float x0 = int(r) == a.row ? xAt(rows[r], a.at, L.px, m) : 0.0f;
            const float x1 = int(r) == b.row ? xAt(rows[r], b.at, L.px, m) : xAt(rows[r], rowText(rows[r]).size(),
                                                                                    L.px, m);
            if (x1 > x0)
                v.selection.push_back(panel::Box{L.lines.x + x0, top + float(r - first) * L.rowH, x1 - x0, L.rowH});
        }
    }
    {  // 3.0.26-beta.6: a mention's rows - a gold mark at their left, a light ground
        size_t first = 0, count = 0;
        shown(L, rows, sh.scroll, first, count);
        const float top = L.lines.y + L.lines.h - float(count) * L.rowH;
        for (size_t r = first; r < first + count; ++r)
            if (!rows[r].empty() && rows[r].front().mention) {
                const float y = top + float(r - first) * L.rowH;
                v.mentions.push_back(panel::Box{L.lines.x - 5 * s, y + 2 * s, 2 * s, L.rowH - 4 * s});
                v.mentionTints.push_back(panel::Box{L.lines.x - 2 * s, y, L.lines.w + 2 * s, L.rowH});
            }
    }
    {  // 3.0.24-beta.55: the repeats' pills - a ground round their letters
        size_t first = 0, count = 0;
        shown(L, rows, sh.scroll, first, count);
        const float top = L.lines.y + L.lines.h - float(count) * L.rowH;
        for (size_t r = first; r < first + count; ++r)
            for (const Piece& p : rows[r])
                if (p.pill)
                    v.pills.push_back(panel::Box{L.lines.x + p.x, top + float(r - first) * L.rowH + L.rowH * 0.14f,
                                                 p.w, L.rowH * 0.72f});
    }
    if (sh.hoverLine >= 0 || sh.hoverLink != 0) {
        size_t first = 0, count = 0;
        shown(L, rows, sh.scroll, first, count);
        const float top = L.lines.y + L.lines.h - float(count) * L.rowH;
        for (size_t r = first; r < first + count; ++r)
            for (const Piece& p : rows[r])
                if ((p.name && p.line == sh.hoverLine) ||
                    (sh.hoverLink != 0 && (p.item == sh.hoverLink || (p.mob && -p.mob == sh.hoverLink))))
                    v.underlines.push_back(Underline{
                        panel::Box{L.lines.x + p.x, top + float(r - first + 1) * L.rowH - 3 * s, p.w - 1, 1 * s},
                        p.rgb});
    }
    return v;
}

std::vector<Span> bracketLinks(const std::vector<Span>& in,
                               const std::function<std::pair<int, int>(const std::string& name)>& resolve) {
    std::vector<Span> out;
    for (const Span& sp : in) {
        if (sp.name || sp.item || sp.mob || sp.text.find('[') == std::string::npos || !resolve) {
            out.push_back(sp);
            continue;
        }
        const std::string& s = sp.text;
        std::string plain;
        size_t i = 0;
        const auto flush = [&] {
            if (plain.empty()) return;
            Span p = sp;
            p.text = plain;
            out.push_back(std::move(p));
            plain.clear();
        };
        while (i < s.size()) {
            const size_t open = s.find('[', i);
            if (open == std::string::npos) break;
            const size_t close = s.find(']', open + 1);
            if (close == std::string::npos) break;
            const std::string name = s.substr(open + 1, close - open - 1);
            const std::pair<int, int> to =
                name.empty() || name.size() > 64 ? std::pair<int, int>{0, 0} : resolve(name);
            if (to.first > 0 || to.second > 0) {
                plain += s.substr(i, open - i);
                flush();
                Span link = sp;
                link.text = s.substr(open, close - open + 1);
                link.item = to.first;
                link.mob = to.second;
                out.push_back(std::move(link));
            } else {
                plain += s.substr(i, close + 1 - i);
            }
            i = close + 1;
        }
        plain += s.substr(i);
        flush();
    }
    return out;
}

}  // namespace uagfx::chatpanel
