#include "win/whisper_setup.hpp"

#include <cstdint>
#include <vector>

#include "core/settings/strings.hpp"
#include "win/game_camera.hpp"
#include "win/game_memory.hpp"
#include "win/game_wnd.hpp"
#include "win/live_card.hpp"
#include "win/log.hpp"
#include "win/words.hpp"

namespace uagfx::win::whispersetupwin {
namespace {

using settings::Text;

// uaRO.exe's: the whisper settings window; its three checkboxes and the switches the game keeps for them (FUN_004dbe00
// reads them as a whisper comes: a window of its own for a stranger's, for a friend's, a sound)
constexpr gamewnd::Known kSetup{gamewnd::kManager + 0x18C, 0x69BC4C, 0x4C4010};
constexpr const char* kSetupWindow = "whisper setup: the game's whisper settings";
constexpr uint32_t kBoxes[3] = {0x64, 0x68, 0x6C}, kFlags[3] = {0x771950, 0x771958, 0x771954};
constexpr Text kWords[3] = {Text::WhisperStrangers, Text::WhisperFriends, Text::WhisperSound};
constexpr int kCheckMsg = 0x93, kCloseButton = 0x87;

// 3.0.18-beta.87 (live windows, group 2): the whisper setup's switches a live window
const char* kLive = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lw ow" data-style-background-color="ground">
<div class="head"><span class="title">{{title}}</span></div>
<span class="x ctl" data-event-click="sw_close()"><span class="cxa"></span><span class="cxb"></span></span>
<div class="hint" data-if="hint != ''">{{hint}}</div>
<div class="orow" data-for="r, i : rows"><span class="tick ctl" data-class-on="r.on" data-event-click="sw_flip(i)"><span
  class="box"></span>{{r.label}}</span></div>
<div id="ring" class="ring"></div>
</body></rml>)RML";

struct SwitchView {
    Rml::String label;
    bool on = false;
    bool operator==(const SwitchView& o) const { return label == o.label && on == o.on; }
};

struct State : LiveCard {
    State() : LiveCard(winstack::Win::WhisperSetup) {}
    gamewnd::Hidden game;
    std::vector<SwitchView> rows;
    Rml::String title, hint;
    int told = 0;
};

State& state() {
    static State s;
    return s;
}

void flip(State& s, int i) {
    const uint32_t window = kSetup.now();
    const uint32_t box = window && i >= 0 && i < 3 ? read32(window + kBoxes[i]) : 0;
    if (!box) return;
    const bool now = !read32(kFlags[i]);
    gamewnd::tell(window, gamewnd::kButton, kCheckMsg, now ? 1 : 0, 0, box);
    if (s.told++ < 30) LOG_INFO("whisper setup: switch %d %s (its checkbox's 0x93)", i, now ? "on" : "off");
}

void closeIt() { gamewnd::press(kSetup.now(), kCloseButton); }

}  // namespace

void frame(HWND game, bool on, unsigned, double k, int targetWidth, int targetHeight) {
    State& s = state();
    s.turn(on, "whisper setup: [interface] whisper_setup");
    s.make("whisper setup", kLive, [&s](Rml::DataModelConstructor& m) {
        uikit::rows<SwitchView>(m, "label", &SwitchView::label, "on", &SwitchView::on);
        m.Bind("rows", &s.rows);
        m.Bind("title", &s.title);
        m.Bind("hint", &s.hint);
        uikit::on(m, "sw_flip", [&s](int i) { flip(s, i); });
        uikit::on(m, "sw_close", [] { closeIt(); });
    });
    const bool world = inGameWorld();
    const uint32_t window = world ? kSetup.now() : 0;
    if (world) s.game.hold(window, on, kSetupWindow);
    if (!s.open(on && window, game, k, targetWidth, targetHeight)) return;
    if (s.fresh) LOG_INFO("whisper setup: the game's whisper settings - the new card shows them");
    std::vector<SwitchView> rows;
    for (int i = 0; i < 3; ++i) rows.push_back(SwitchView{say(kWords[i]), read32(kFlags[i]) != 0});
    uikit::Values(s.live.doc)(s.rows, std::move(rows))(s.title, say(Text::WhisperTitle))(s.hint,
                                                                                         say(Text::WhisperHint));
    s.put([&s](int w, int h) { return cardplace::middle(w, h, s.targetW, s.targetH); }, ".tick, .x");
}

bool close() {
    if (!state().shown) return false;
    closeIt();
    return true;
}

void beforeGameDraw() {
    State& s = state();
    if (s.on && inGameWorld()) s.game.hold(kSetup.now(), true, kSetupWindow);
}

LiveCard& card() { return state(); }

}  // namespace uagfx::win::whispersetupwin
