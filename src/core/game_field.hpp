#pragma once
#include <cstdint>
#include <functional>
#include <string>

namespace uagfx::gamefield {

// 3.0.27-beta.84 (F202, seen live 26.12 in «Macros»: our card drew the caret at the words' end while the game's, moved
// by the arrows, stood in their middle): a field of the game's own window under a card of ours, as the card shows it.
// The game keeps the words, the caret and the other end of what is chosen in its code page's bytes; the card's are
// UTF-8's. A click on a field chooses its words whole - the next letter replaces them - and nothing told it.
struct Field {
    std::string text;
    int caret = -1;   // the byte of `text` it stands before; -1 - at the end
    int anchor = -1;  // what is chosen lies between it and the caret; -1 or the caret's own - nothing
    bool operator==(const Field& o) const { return text == o.text && caret == o.caret && anchor == o.anchor; }
    bool operator!=(const Field& o) const { return !(*this == o); }
};

Field shown(const std::string& words, uint32_t caret, uint32_t anchor,
            const std::function<std::string(const std::string&)>& utf8);
// The same with a star for each letter (a password's field: its length alone is known)
Field stars(size_t letters, uint32_t caret, uint32_t anchor, const std::string& star);

// The caret as a card's model holds it (uikit/typed_field draws it): its blink from its last move on - typed or moved,
// it is seen at once; until now all carets blinked by the computer's clock, one moved might be out of sight
struct Caret {
    bool on = false;
    int at = -1, anchor = -1;
    // The field typed in now, null - none; true - the card is to show it anew
    bool renew(const Field* field, uint64_t ms);

private:
    Field last_;
    uint64_t from_ = 0;
    bool typed_ = false;
};

}  // namespace uagfx::gamefield
