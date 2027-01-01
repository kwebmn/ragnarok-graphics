#include "win/emote_window.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "core/settings/strings.hpp"
#include "core/sprite_file.hpp"
#include "pad/win/runtime.hpp"
#include "win/ask_buttons.hpp"
#include "win/chat_wheel.hpp"
#include "win/chat_window.hpp"
#include "win/code_page.hpp"
#include "win/game_memory.hpp"
#include "win/game_wnd.hpp"
#include "win/head_picture.hpp"
#include "win/live_card.hpp"
#include "win/log.hpp"
#include "win/picture_draw.hpp"
#include "win/words.hpp"

namespace uagfx::win::emotewin {
namespace {

using settings::Text;

constexpr int kEmotions = 49;      // the game's list, as its window has them
constexpr float kIconSide = 40;    // the pictures' room at scale 1 (.ew .cell img)

// uaRO.exe's: the emotion list (the emotion it uses, its list of commands - the first, past the last) and its use
// (thiscall: x, y - a y past its title uses + 0x60's); where the macros' window is kept
constexpr gamewnd::Known kEmotes{gamewnd::kManager + 0x1AC, 0x69C320, 0x4521D0};
constexpr const char* kEmotesWindow = "emotions: the game's emotion list";
constexpr uint32_t kEmoteUse = 0x452540, kUseSlot = 0x68, kChosen = 0x60, kFirst = 0x6C, kPast = 0x70;
constexpr uint32_t kMacrosAt = gamewnd::kManager + 0x1A8;
constexpr int kPastTitle = 0xD9;
// The pictures: 이팩트\emotion.spr by 이팩트\emotion_index3.act (CP949), an action each in the list's order
const std::string kEffects = "data\\sprite\\\xC0\xCC\xC6\xD1\xC6\xAE\\";
using UseFn = void(__attribute__((thiscall)) *)(uint32_t self, int x, int y);

// 3.0.18-beta.73 (the big six, F: input through the library): the window a live document - its cells laid out by
// flexbox, pointed at by RCSS, clicked and double clicked by RmlUi's events; the part keeps the drag and the stack
const char* kLive = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lw ew" data-style-background-color="ground">
<div class="head"><span class="title">{{title}}</span></div>
<span class="x ctl" data-event-click="shut()"><span class="cxa"></span><span class="cxb"></span></span>
<div class="grid"><div class="cell ctl" data-for="e, i : emotes"
  data-event-mousedown="down()" data-event-click="pick(i)"
  data-event-dblclick="send(i)"><img data-if="e.icon != ''" data-attr-src="e.icon"/><span>{{e.cmd}}</span></div></div>
<div class="hint">{{hint}}</div>
<div id="ring" class="ring"></div>
</body></rml>)RML";

struct EmoteView {
    Rml::String icon, cmd;
    bool operator==(const EmoteView& o) const { return icon == o.icon && cmd == o.cmd; }
};

struct State : LiveCard {
    State() : LiveCard(winstack::Win::Emotes) {}
    gamewnd::Hidden game;
    uaui::Pictures pictures;
    std::vector<EmoteView> views;
    Rml::String title, hint;
    std::vector<std::string> commands;
    unsigned codePage = 0;
    enum class Press : uint8_t { None, Down, Sent } press = Press::None;  // 3.0.29-beta.59: the mouse's on a cell
    int told = 0;
};

State& state() {
    static State s;
    return s;
}

uint32_t gameEmotes() {
    const uint32_t w = kEmotes.now();
    return w && read32(kEmotes.cls + kUseSlot) == kEmoteUse ? w : 0;
}

// The list's pictures at `side`, read once a size (the card's and the chat wheel's)
const std::vector<panel::Picture>& picturesAt(int side) {
    static std::map<int, std::vector<panel::Picture>> made;
    const auto it = made.find(side);
    if (it != made.end()) return it->second;
    std::vector<panel::Picture>& out = made[side];
    out.assign(size_t(kEmotions), panel::Picture{});
    std::string spr, act;
    spritefile::Sprite sp;
    spritefile::Act ac;
    if (!headpicture::readFile(kEffects + "emotion.spr", spr) ||
        !headpicture::readFile(kEffects + "emotion_index3.act", act) ||
        !spritefile::readSpr(spr, sp) || !spritefile::readAct(act, ac)) {
        LOG_INFO("emotions: the list's pictures not read (emotion.spr, emotion_index3.act) - the commands alone");
        return out;
    }
    int count = 0;
    for (int i = 0; i < kEmotions; ++i) {
        spritefile::Image im;
        if (!spritefile::frameImage(sp, ac, size_t(i), 0, im)) continue;
        const spritefile::Image fit = spritefile::fitted(im, side, side);
        panel::Picture& p = out[size_t(i)];
        p.width = fit.w;
        p.height = fit.h;
        p.px = fit.argb;
        ++count;
    }
    LOG_INFO("emotions: %d of the list's %d pictures at %d px (emotion.spr by emotion_index3.act)", count,
             kEmotions, side);
    return out;
}

void readCommands(State& s, uint32_t window, unsigned codePage) {
    s.commands.clear();
    const uint32_t first = read32(window + kFirst), past = read32(window + kPast);
    if (!first || past <= first || (past - first) / 4 > 64) return;
    for (uint32_t at = first; at < past; at += 4) {
        char buf[33] = {};
        const uint32_t words = read32(at);
        if (!words || !readGame(words, buf, 32)) buf[0] = 0;
        s.commands.push_back(utf8Of(widened(buf, codePage)));
    }
}

// 3.0.29-beta.59: the emotion with the chat's own line on - its command the line's words, the caret after it; `send`:
// past the line, which is as it was before the double click's first press. (The game's list wrote it into the game's
// field: it came to the own line without the caret - in the walk mode the next letters walked -, and the double click
// left its command there.)
bool useByOwnLine(State& s, const std::string& command, bool send) {
    if (read32(kMacrosAt) || !chatwin::ownLineOn()) return false;
    if (send) {
        chatwin::takeCommandBack();
        const bool sent = chatwheelwin::sendCommand(narrowed(utf8Wide(command), s.codePage));
        if (s.told++ < 30)
            LOG_INFO("emotions: %s %s", command.c_str(), sent ? "sent at once" : "not sent - no chat line");
    } else if (chatwin::commandIntoLine(command) && s.told++ < 30) {
        LOG_INFO("emotions: %s into the chat's own line (a click)", command.c_str());
    }
    return true;
}

// The emotion `i` as the game's list uses it; `send`: the chat's line sent after it, as Enter does
void use(State& s, int i, bool send) {
    const uint32_t w = gameEmotes();
    if (!w || i < 0 || i >= int(s.commands.size())) return;
    if (useByOwnLine(s, s.commands[size_t(i)], send)) return;
    write32(w + kChosen, uint32_t(i));
    reinterpret_cast<UseFn>(uintptr_t(kEmoteUse))(w, 0, kPastTitle);
    const char* what = s.commands[size_t(i)].c_str();
    if (!send) {
        if (s.told++ < 30) LOG_INFO("emotions: %s into the chat's line (a click, as the game's list)", what);
        return;
    }
    if (read32(kMacrosAt)) {  // the game's list gave it to the macros' field - no chat line to send
        if (s.told++ < 30) LOG_INFO("emotions: %s into the macros' field (that window open) - not sent", what);
        return;
    }
    const uint32_t chat = gamewnd::kChat.now();
    if (!chat) {
        if (s.told++ < 30) LOG_INFO("emotions: %s - no chat window to send it from", what);
        return;
    }
    gamewnd::press(chat, gamewnd::kOk);
    if (s.told++ < 30) LOG_INFO("emotions: %s sent at once (a double click: the chat's Enter after it)", what);
}

}  // namespace

void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight) {
    State& s = state();
    s.turn(on, "emotions: [interface] emotes");
    s.make("emotes", kLive, [&s](Rml::DataModelConstructor& m) {
        uikit::rows<EmoteView>(m, "icon", &EmoteView::icon, "cmd", &EmoteView::cmd);
        m.Bind("emotes", &s.views);
        m.Bind("title", &s.title);
        m.Bind("hint", &s.hint);
        // 3.0.29-beta.59: a double click's let-go is a click as well - sent already; a click without the mouse (the
        // controller's A, Enter by the arrows) has no double one - sent at once
        uikit::on(m, "down", [&s] { s.press = State::Press::Down; });
        uikit::on(m, "send", [&s](int i) { s.press = State::Press::Sent, use(s, i, true); });
        uikit::on(m, "pick", [&s](int i) {
            const State::Press was = std::exchange(s.press, State::Press::None);
            if (was != State::Press::Sent) use(s, i, was == State::Press::None);
        });
        uikit::on(m, "shut", [] { close(); });
    });
    const uint32_t window = gameEmotes();
    s.game.hold(window, on, kEmotesWindow);
    if (!s.open(on && window && inGameWorld(), game, k, targetWidth, targetHeight)) return;
    if (s.fresh) LOG_INFO("emotions: the game's emotion list (Alt+L) - the new card shows it");
    s.codePage = codePage;
    readCommands(s, window, codePage);
    const std::vector<panel::Picture>& pictures = picturesAt(int(std::lround(kIconSide * s.scale)));
    std::vector<EmoteView> views;
    for (size_t i = 0; i < s.commands.size(); ++i)
        views.push_back({s.pictures.of(i < pictures.size() ? &pictures[i] : nullptr), s.commands[i]});
    uikit::put(s.live.doc, "emotes", s.views, std::move(views));
    const bool pad = uapad::runtime::navLook().shown;
    uikit::Values(s.live.doc)(s.title, say(Text::EmoteTitle))(
        s.hint, pad ? settings::fmt(say(Text::EmotePadHint),
                                    {pressedBy(padglyph::Button::A), pressedBy(padglyph::Button::B)})
                    : say(Text::EmoteHint));
    s.put([&s](int w, int h) {
        return cardplace::inside((s.targetW - w) / 2, s.targetH * 3 / 10 - h / 2, w, h, s.targetW, s.targetH);
    }, ".cell, .x");
}

LiveCard& card() { return state(); }

bool close() {
    State& s = state();
    const uint32_t w = gameEmotes();
    if (!s.shown || !w) return false;
    if (s.told++ < 30) LOG_INFO("emotions: closed (the window's 0x87)");
    gamewnd::press(w, gamewnd::kClose);
    return true;
}

void beforeGameDraw() {
    State& s = state();
    if (s.on) s.game.hold(gameEmotes(), true, kEmotesWindow);
}

const std::vector<panel::Picture>& emotionPictures(int side) { return picturesAt(side); }

int emotionNumber(const std::string& command) {
    static std::vector<std::string> list;
    if (list.empty()) {
        const auto add = [](int from, int to) {
            for (int i = from; i <= to; ++i) {
                const char* t = gamewnd::message(i);
                list.push_back(t ? t : "");
            }
        };
        add(0x220, 0x23D);
        add(0x304, 0x30F);
        add(0x3B1, 0x3B7);
    }
    const auto it = std::find(list.begin(), list.end(), command);
    return it == list.end() ? -1 : int(it - list.begin());
}

}  // namespace uagfx::win::emotewin
