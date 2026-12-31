#include "win/popup_window.hpp"

#include <cmath>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "core/popup_card.hpp"
#include "win/code_page.hpp"
#include "win/game_memory.hpp"
#include "win/game_mode.hpp"
#include "win/game_wnd.hpp"
#include "win/live_card.hpp"
#include "win/log.hpp"
#include "win/real_ddraw.hpp"

namespace uagfx::win::popupwin {
namespace {

namespace pc = uagfx::popupcard;

// uaRO.exe's: the popup (its owner's id, its items - their first, past the last, 16 bytes each), the separator's words
// (a pointer to them); the game mode's message of the world's player menu's pick
constexpr gamewnd::Known kPopup{gamewnd::kManager + 0xC0, 0x699C68};
constexpr uint32_t kOwner = 0x60, kItems = 0x70, kSeparator = 0x6B99B0;
constexpr int kPopupWindow = 0x12, kPickMsg = 0x30, kWorldOwner = 0x89, kWorldPick = 0x1A, kMostItems = 40;

// 3.0.18-beta.73 (the big six, F): the menu a live document - its rows one under another, RmlUi's clicks
const char* kLive = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lw popw" data-style-background-color="ground">
<div data-for="e, i : items"><div class="sep" data-if="e.sep"></div><div class="row ctl" data-if="!e.sep"
  data-event-click="pick_row(i)">{{e.text}}</div></div>
<div id="ring" class="ring"></div>
</body></rml>)RML";

struct State : LiveCard {
    State() : LiveCard(winstack::Win::Popup) {}
    gamewnd::Hidden game;
    std::vector<pc::Item> items;
    int atX = 0, atY = 0;  // 3.0.27-beta.82: the game's corner for the menu, the target's pixels
    int told = 0;
};

State& state() {
    static State s;
    return s;
}

std::string raw(uint32_t at) {
    char buf[96] = {};
    if (!at || !readGame(at, buf, sizeof buf - 1)) return "";
    buf[sizeof buf - 1] = 0;
    return buf;
}

std::vector<pc::Item> readItems(uint32_t window, unsigned codePage) {
    std::vector<std::string> words;
    const uint32_t from = read32(window + kItems), past = read32(window + kItems + 4);
    if (from && past > from && (past - from) / 16 <= uint32_t(2 * kMostItems))
        for (uint32_t at = from; at < past; at += 16) words.push_back(raw(read32(at + 4)));
    std::vector<pc::Item> items = pc::items(words, raw(read32(kSeparator)));
    for (pc::Item& it : items) it.text = pc::translated(utf8Of(widened(it.text, codePage)), language());
    return items;
}

// The row picked: what the game's own click does with it, then the menu closed
void pick(State& s, int row) {
    const uint32_t w = kPopup.now();
    const int number = pc::pickNumber(s.items, row);
    if (!w || number < 0) return;
    const int owner = int(read32(w + kOwner));
    if (s.told++ < 30) LOG_INFO("popups: «%s» picked (item %d, its owner 0x%X)", s.items[size_t(row)].text.c_str(),
                                number, unsigned(owner));
    if (const uint32_t of = gamewnd::find(owner)) {
        gamewnd::tell(of, kPickMsg, number);
    } else if (owner == kWorldOwner) {
        if (const uint32_t mode = gamemode::standing()) gamemode::send(mode, kWorldPick, number);
    }
    if (kPopup.now()) gamewnd::remove(kPopupWindow);
}

}  // namespace

void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight) {
    State& s = state();
    s.turn(on, "popups: [interface] popups");
    s.make("popup", kLive, [&s](Rml::DataModelConstructor& m) {
        uikit::rows<pc::Item>(m, "text", &pc::Item::text, "sep", &pc::Item::separator);
        m.Bind("items", &s.items);
        uikit::on(m, "pick_row", [&s](int row) { pick(s, row); });
    });
    const uint32_t window = kPopup.now();
    s.game.hold(window, on, nullptr);
    if (!s.open(on && window, game, k, targetWidth, targetHeight)) return;
    uikit::put(s.live.doc, "items", s.items, readItems(window, codePage));
    if (s.fresh) LOG_INFO("popups: the game's popup menu (%zu items) - the new card shows it", s.items.size());
    s.atX = int(std::lround(float(int32_t(read32(window + gamewnd::kRect))) * s.k));
    s.atY = int(std::lround(float(int32_t(read32(window + gamewnd::kRect + 4))) * s.k));
    s.put([&s](int w, int h) { return cardplace::inside(s.atX, s.atY, w, h, s.targetW, s.targetH); }, ".row");
}

bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result) {
    State& s = state();
    if (s.mouse(game, m, wp, lp, result)) return true;
    // elsewhere: a press there closes the menu, and goes on
    if (s.live.shown && (m == WM_LBUTTONDOWN || m == WM_RBUTTONDOWN || m == WM_MBUTTONDOWN)) close();
    return false;
}

bool close() {
    return state().shown && kPopup.now() && gamewnd::remove(kPopupWindow);
}

void beforeGameDraw() {
    State& s = state();
    if (s.on) s.game.hold(kPopup.now(), true, nullptr);
}

LiveCard& card() { return state(); }

}  // namespace uagfx::win::popupwin
