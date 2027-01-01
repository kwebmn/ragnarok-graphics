#pragma once
#include <string>
#include <vector>

#include "core/ask_card.hpp"
#include "core/pad_glyphs.hpp"
#include "core/settings/strings.hpp"
#include "pad/core/config/bindings.hpp"
#include "win/words.hpp"

namespace uagfx::win {

// 3.0.29-beta.51: the row of buttons of the two cards that ask something (win/ask_card, win/msg_box) in their
// markups' words - «buttons», each with what presses it besides the mouse
struct AskButton {
    std::string label, key;
    bool main = false;
    bool operator==(const AskButton& o) const { return label == o.label && key == o.key && main == o.main; }
};

// What presses the controller's button: its own name - or, while the arrows drive the window (win/key_nav), the key
// that stands for it
inline std::string pressedBy(padglyph::Button b) {
    return padglyph::keyCaps() ? padglyph::keyName(b) : uapad::buttonLabel(size_t(b));
}

inline settings::Text askWord(askcard::Button b) {
    switch (b) {
        case askcard::Button::Accept: return settings::Text::AskAccept;
        case askcard::Button::Decline: return settings::Text::AskDecline;
        case askcard::Button::Yes: return settings::Text::MsgYes;
        case askcard::Button::No: return settings::Text::MsgNo;
        case askcard::Button::Cancel: return settings::Text::MsgCancel;
        case askcard::Button::Ok: break;
    }
    return settings::Text::AskOk;
}

// "" - nothing: Enter accepts no request, and an NPC's number or words are typed on the controller's own keyboard
inline std::string askKey(askcard::Kind kind, askcard::Button b, bool pad) {
    if (askcard::refuses(b)) return pad ? pressedBy(padglyph::Button::B) : "Esc";
    if (!pad) return b == askcard::Button::Accept ? "" : "Enter";
    return kind == askcard::Kind::Number || kind == askcard::Kind::Text ? "" : pressedBy(padglyph::Button::A);
}

inline std::vector<AskButton> askButtons(askcard::Kind kind, bool pad) {
    std::vector<AskButton> out;
    for (const askcard::Button b : askcard::buttons(kind))
        out.push_back({say(askWord(b)), askKey(kind, b, pad), !askcard::refuses(b)});
    return out;
}

// 3.0.29-beta.59: the game's message box - gold is what Enter presses, the arrows move it (core askcard keyOn); with
// the controller its A and B as on every card
inline std::vector<AskButton> askButtons(askcard::Kind kind, bool pad, size_t chosen) {
    std::vector<AskButton> out = askButtons(kind, pad);
    for (size_t i = 0; !pad && i < out.size(); ++i)
        out[i].key = askcard::keyOn(kind, i, chosen), out[i].main = i == chosen;
    return out;
}

}  // namespace uagfx::win
