#include "win/tip_window.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "core/settings/strings.hpp"
#include "core/tip_card.hpp"
#include "core/tip_texts.hpp"
#include "pad/core/config/bindings.hpp"
#include "pad/win/runtime.hpp"
#include "win/chat_window.hpp"
#include "win/code_page.hpp"
#include "win/game_camera.hpp"
#include "win/game_memory.hpp"
#include "win/game_wnd.hpp"
#include "win/live_card.hpp"
#include "win/log.hpp"
#include "win/real_ddraw.hpp"
#include "win/words.hpp"

namespace uagfx::win::tipwin {
namespace {

namespace tc = uagfx::tipcard;
using settings::Text;

// uaRO.exe's: the tip window (the tip's number, the start box's state) and the tips' list (its loaded flag; + 8 the
// first tip, + 0xC past the last - 16 bytes each: + 4 its first line, + 8 past the last; a line 16 bytes: + 4 its
// words, + 8 their length)
constexpr gamewnd::Known kTip{gamewnd::kManager + 0x13C, 0x699540, 0x47FA80};
constexpr const char* kTipWindow = "tips: the game's tip of the day";
constexpr uint32_t kNumber = 0x64, kStartup = 0x68, kTips = 0x74B9F8;
constexpr int kMostTips = 5000, kMostLines = 40;

// 3.0.18-beta.81 (the big six round 2, item 4): the tip a live window - its paragraphs wrapped by RmlUi, its
// buttons a flex row
const char* kLive = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lw tw" data-style-background-color="ground">
<div class="head"><span class="title">{{title}}</span><span class="count">{{counter}}</span></div>
<span class="x ctl" data-event-click="tip_press(3)"><span class="cxa"></span><span class="cxb"></span></span>
<div class="msg"><p data-for="p : paragraphs">{{p}}</p></div>
<div class="foot"><span class="tick ctl" data-class-on="startup" data-event-click="tip_press(4)"><span class="box"></span>{{startup_word}}</span>
<div class="btns"><div class="btn ctl" data-event-click="tip_press(1)">{{back}}<span class="key">{{back_key}}</span></div>
<div class="btn main ctl" data-event-click="tip_press(2)">{{next}}<span class="key">{{next_key}}</span></div></div></div>
<div id="ring" class="ring"></div>
</body></rml>)RML";

struct State : LiveCard {
    State() : LiveCard(winstack::Win::Tip) {}
    gamewnd::Hidden game;
    std::vector<Rml::String> paragraphs;
    Rml::String title, counter, back, next, startupWord, backKey, nextKey;
    bool startup = false;  // the game shows its tips at the start (its box)
    uint32_t window = 0;
    int number = -1;    // the tip read last (the game's, from 0)
    int oursTold = 0;  // 3.0.11-beta.219
    int told = 0;
};

State& state() {
    static State s;
    return s;
}

// The game's tip `number` (from 0) - its lines as the game keeps them (its code page); `count` the tips'
std::vector<std::string> tipLines(uint32_t number, int& count) {
    count = 0;
    uint8_t loaded = 0;
    if (!readGame(kTips, &loaded, 1) || !loaded) return {};
    const uint32_t first = read32(kTips + 8), last = read32(kTips + 0xC);
    if (!first || last <= first || (last - first) / 16 > uint32_t(kMostTips)) return {};
    count = int((last - first) / 16);
    if (number >= uint32_t(count)) return {};
    const uint32_t tip = first + 16 * number, from = read32(tip + 4), to = read32(tip + 8);
    std::vector<std::string> out;
    for (uint32_t line = from; line && line < to && out.size() < size_t(kMostLines); line += 16) {
        const uint32_t words = read32(line + 4), length = std::min<uint32_t>(read32(line + 8), 1000);
        std::string t(length, '\0');
        if (words && length && !readGame(words, t.data(), t.size())) t.clear();
        while (!t.empty() && (t.back() == '\r' || t.back() == '\0')) t.pop_back();  // 3.0.17-beta.26: \r\n files
        out.push_back(t);
    }
    return out;
}

void press(State& s, tc::Part p, const char* why) {
    const uint32_t w = kTip.now();
    const int id = tc::gameButton(p);
    if (!w || !id) return;
    const bool box = p == tc::Part::Startup, set = box && !read32(w + kStartup);
    if (s.told++ < 30)
        LOG_INFO("tips: the window's 0x%X%s (%s)", unsigned(id),
                 !box ? "" : set ? " - shown at the start" : " - not shown at the start", why);
    gamewnd::press(w, id, set);
}

// The tip `number` of the game's as the card shows it
void readTip(State& s, int number, unsigned codePage) {
    int count = 0;
    std::vector<std::string> lines = tipLines(uint32_t(number), count);
    for (std::string& l : lines) l = utf8Of(widened(l, codePage));
    // 3.0.11-beta.219 (core/tip_texts): uaRO's tips in the interface's language
    int all = 0;
    const std::vector<std::string> first = tipLines(0, all);
    if (const std::string ours = tiptexts::tip(number, language());
        !first.empty() && tiptexts::isUaroList(all, first.front()) && !ours.empty()) {
        lines.clear();
        for (size_t at = 0;;) {
            const size_t end = ours.find('\n', at);
            lines.push_back(ours.substr(at, end == std::string::npos ? std::string::npos : end - at));
            if (end == std::string::npos) break;
            at = end + 1;
        }
        if (s.oursTold++ == 0) LOG_INFO("tips: uaRO's tips in the interface's language (the driver's words)");
        count = std::min(count, tiptexts::kCount);  // 3.0.17-beta.26: not the \r\n file's empty one
    }
    if (s.fresh) LOG_INFO("tips: the game's tip of the day - the new card shows it (%d of %d)", number + 1, count);
    uikit::put(s.live.doc, "paragraphs", s.paragraphs, tc::paragraphs(lines));
    uikit::put(s.live.doc, "counter", s.counter, tc::counter(number + 1, count));
}

}  // namespace

void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight) {
    State& s = state();
    s.turn(on, "tips: [interface] tips");
    s.live.anywhere = true;
    s.make("tip", kLive, [&s](Rml::DataModelConstructor& m) {
        m.RegisterArray<std::vector<Rml::String>>();
        m.Bind("paragraphs", &s.paragraphs);
        m.Bind("title", &s.title);
        m.Bind("counter", &s.counter);
        m.Bind("back", &s.back);
        m.Bind("next", &s.next);
        m.Bind("startup_word", &s.startupWord);
        m.Bind("back_key", &s.backKey);
        m.Bind("next_key", &s.nextKey);
        m.Bind("startup", &s.startup);
        uikit::on(m, "tip_press", [&s](int p) {
            press(s, p == 1 ? tc::Part::Back : p == 2 ? tc::Part::Next : p == 3 ? tc::Part::Close : tc::Part::Startup,
                  "a click");
        });
    });
    const uint32_t window = kTip.now();
    s.game.hold(window, on, kTipWindow);
    if (!s.open(on && window && inGameWorld(), game, k, targetWidth, targetHeight)) {
        s.window = 0;
        return;
    }
    const int number = int(read32(window + kNumber));
    if (std::exchange(s.window, window) != window || number != s.number) readTip(s, s.number = number, codePage);
    const bool pad = uapad::runtime::navLook().shown;
    uikit::Values(s.live.doc)(s.title, say(Text::TipTitle))(s.back, say(Text::TipBack))(s.next, say(Text::TipNext))(
        s.startupWord, say(Text::TipStartup))(s.backKey, pad ? uapad::buttonLabel(2) : "\xE2\x86\x90")(  // X, ←
        s.nextKey, pad ? uapad::buttonLabel(0) : "\xE2\x86\x92")(  // A, →
        s.startup, read32(window + kStartup) != 0);
    s.put([&s](int w, int h) { return cardplace::box(w, h, s.targetW, s.targetH); }, ".btn, .tick, .x");
}

bool key(UINT m, WPARAM wp, LPARAM) {
    State& s = state();
    if (!s.shown || m != WM_KEYDOWN || (wp != VK_LEFT && wp != VK_RIGHT) || !chatwin::inputEmpty()) return false;
    press(s, wp == VK_LEFT ? tc::Part::Back : tc::Part::Next, wp == VK_LEFT ? "\xE2\x86\x90" : "\xE2\x86\x92");
    return true;
}

bool close() {
    State& s = state();
    if (!s.shown) return false;
    press(s, tc::Part::Close, "Esc");
    return true;
}

void beforeGameDraw() {
    State& s = state();
    if (s.on) s.game.hold(kTip.now(), true, kTipWindow);
}

void padCommand(PadCommand c) {
    State& s = state();
    if (!s.shown) return;
    switch (c) {
        case PadCommand::Back: press(s, tc::Part::Back, "the controller"); break;
        case PadCommand::Next: press(s, tc::Part::Next, "the controller"); break;
        case PadCommand::Close: press(s, tc::Part::Close, "the controller"); break;
        case PadCommand::Startup: press(s, tc::Part::Startup, "the controller"); break;
    }
}

LiveCard& card() { return state(); }

}  // namespace uagfx::win::tipwin
