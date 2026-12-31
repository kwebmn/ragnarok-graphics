#include "win/macro_card.hpp"

#include <cstdint>
#include <string>
#include <vector>

#include "core/macro_card.hpp"
#include "core/settings/strings.hpp"
#include "win/game_camera.hpp"
#include "win/game_edit.hpp"
#include "win/game_memory.hpp"
#include "win/game_wnd.hpp"
#include "win/live_card.hpp"
#include "win/log.hpp"
#include "win/words.hpp"

namespace uagfx::win::macrocardwin {
namespace {

namespace mc = uagfx::macrocard;
using settings::Text;

constexpr gamewnd::Known kMacros{gamewnd::kManager + 0x1A8, 0x69C288, 0x4534C0};
constexpr const char* kMacroWindow = "macros: the game's macro window";

// 3.0.18-beta.87 (live windows, group 2): the macros a live window - ten fields by flexbox, the game's own fields typed
const char* kLive = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lw macw" data-style-background-color="ground">
<div class="head"><span class="title">{{title}}</span></div>
<span class="x ctl" data-event-click="mac_close()"><span class="cxa"></span><span class="cxb"></span></span>
<div class="hint" data-if="hint != ''">{{hint}}</div>
<div class="mrow" data-for="r, i : rows"><span class="key">{{r.key}}</span><ua-field class="field ctl"
  data-class-typing="r.focus" data-attr-caret="caret_at" data-attr-anchor="caret_from"
  data-event-click="mac_field(i)">{{r.text}}<span class="caret" data-if="r.focus"
  data-class-off="!caret"></span></ua-field></div>
<div id="ring" class="ring"></div>
</body></rml>)RML";

struct MacroView {
    Rml::String key, text;
    bool focus = false;
    bool operator==(const MacroView& o) const { return key == o.key && text == o.text && focus == o.focus; }
};

struct State : LiveCard {
    State() : LiveCard(winstack::Win::Macros) {}
    gamewnd::Away game;
    std::vector<MacroView> rows;
    Rml::String title, hint;
    gamefield::Caret caret;  // 3.0.27-beta.84 (F202): of the field that has the keys, as the game has it
    int told = 0;
};

State& state() {
    static State s;
    return s;
}

uint32_t field(uint32_t window, int i) {
    return window && i >= 0 && i < mc::kFields ? read32(window + mc::kFirstField + 4 * uint32_t(i)) : 0;
}

// 3.0.24-beta.55 (the audit 28.11, C10: «Макроси чату» needed «Зберегти» - its words lost by a ✕): kept by themselves
// - the window's Enter (its message 0 writes them) before its close, whichever closes it (✕, Esc)
void saveAndClose(State& s, const char* by) {
    const uint32_t window = kMacros.now();
    if (!window) return;
    if (s.told++ < 15) LOG_INFO("macros: kept (the window's Enter writes them) and closed (its 0x87) by %s", by);
    gamewnd::tell(window, mc::kSaveMsg);
    gamewnd::press(kMacros.now(), mc::kCloseButton);
}

}  // namespace

void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight) {
    State& s = state();
    s.turn(on, "macros: [interface] macros");
    s.make("macro", kLive, [&s](Rml::DataModelConstructor& m) {
        uikit::rows<MacroView>(m, "key", &MacroView::key, "text", &MacroView::text, "focus", &MacroView::focus);
        m.Bind("rows", &s.rows);
        m.Bind("title", &s.title);
        m.Bind("hint", &s.hint);
        gameedit::bind(m, s.caret);
        uikit::on(m, "mac_field", [](int i) { gamewnd::focus(field(kMacros.now(), i)); });
        uikit::on(m, "mac_close", [&s] { saveAndClose(s, "its cross"); });
    });
    const bool world = inGameWorld();
    const uint32_t window = world ? kMacros.now() : 0;
    if (world) s.game.hold(window, on, kMacroWindow);
    if (!s.open(on && window, game, k, targetWidth, targetHeight)) return;
    if (s.fresh) LOG_INFO("macros: the game's macro window - the new card shows it");
    std::vector<MacroView> rows;
    gamefield::Field typed;
    bool typing = false;
    for (int i = 0; i < mc::kFields; ++i) {
        const uint32_t edit = field(window, i);
        const gamefield::Field f = gameedit::read(edit, codePage);
        const bool focus = edit && edit == gamewnd::focused();
        if (focus) typed = f, typing = true;
        rows.push_back(MacroView{mc::keyName(i), f.text, focus});
    }
    uikit::put(s.live.doc, "rows", s.rows, std::move(rows));
    uikit::Values(s.live.doc)(s.title, say(Text::MacroTitle))(s.hint, say(Text::MacroHint));
    if (s.caret.renew(typing ? &typed : nullptr, GetTickCount64())) gameedit::dirty(s.live.doc);
    s.put([&s](int w, int h) { return cardplace::middle(w, h, s.targetW, s.targetH); }, ".field, .btn, .x");
}

bool close() {
    State& s = state();
    if (!s.shown) return false;
    saveAndClose(s, "Esc");
    return true;
}

void beforeGameDraw() {
    State& s = state();
    if (s.on && inGameWorld()) s.game.hold(kMacros.now(), true, kMacroWindow);
}

LiveCard& card() { return state(); }

}  // namespace uagfx::win::macrocardwin
