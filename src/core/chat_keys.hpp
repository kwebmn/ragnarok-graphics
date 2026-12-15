#pragma once
#include <cstdint>

namespace uagfx::chatkeys {

// 3.0.26-beta.3 (the chat's way B, stage 1 - docs/superpowers/specs/2026-12-13-chat-b-design.md): one owner of the
// keys. Who has them - another field (a window's), the chat (the caret in its line) or the game - and what a key does
// there, as one table (the owner 13.12: «стрелки работают в чате когда там курсор», Tab the next channel). No Windows
// here: the glue (win/chat_window) reads the facts and does what the table says; the other hooks (the arrows' walk,
// Space's action, the NPC talk) ask it instead of each their own «the line empty and the field focused».
enum class Key : uint8_t {
    Letter, Space, Enter, CtrlEnter, Escape, Back, Delete, Left, Right, Up, Down, Home, End, PageUp, PageDown, Tab,
    CtrlA, CtrlC, CtrlV, CtrlX, CtrlZ, CtrlLeft, CtrlRight, CtrlF, F10, AltF10, AltEnter, Other
};

struct Facts {
    bool world = false;         // in a map
    bool shown = false;         // the new chat on and shown
    bool otherField = false;    // another field has the keys (a count's, a name's, the login's)
    bool nameField = false;     // 3.0.26-beta.8: that field the chat's whisper name (the game's +0x6C)
    bool nameTyped = false;     // 3.0.26-beta.31: a name in it (Enter there - the words next, as Tab)
    bool engaged = false;       // the caret in the chat's line
    bool lineEmpty = true;      // its line holds no words
    bool walkMode = false;      // the walk mode on ([interface] walk_mode, its key)
    bool walkTyping = false;    // its line opened by Enter
    bool battle = false;        // the game's battle mode (/bm)
    bool battleTyping = false;  // its typing on (the game's own Enter switch)
    bool arrowsWalk = false;    // [interface] arrows_walk
    bool spaceAction = false;   // [interface] space_action
    bool pointerOver = false;   // the pointer over the chat
    bool searching = false;     // the chat's search open (Ctrl+F)
    bool linesSelected = false; // words chosen in its lines by the mouse
    // 3.0.26-beta.7 (players 13.12: «чат активується при вінгі або телепорті від нпц»): an NPC talks (its window
    // open) or just stopped; a map's start running or just over (the keys of its loading screen come after it)
    bool npcTalk = false;
    bool justArrived = false;
    bool held = false;  // 3.0.26-beta.7: the key's auto repeat (lParam bit 30) - a held Enter opens nothing
};

enum class Owner : uint8_t { Window, Chat, Game };
Owner owner(const Facts& f);

enum class Do : uint8_t {
    Pass,       // the game's (or the next hook's)
    Type,       // a letter into the line (the chat taken up)
    Edit,       // the line's editing key (the chat taken up)
    Send,       // the line sent (its channel or whisper)
    SendParty,  // the line sent to the party (Ctrl+Enter, as the original)
    Open,       // the line opened: the caret in it
    LetGo,      // the caret gone: the keys the game's
    History,    // ↑ ↓: the lines sent before
    Scroll,     // the history scrolled
    Channel,    // the next channel
    Search,     // the chat's search opened or closed
    Height,     // F10
    Fold,       // Alt+F10
    Walk,       // the arrows walk (win/key_walk)
    Act,        // Space's action (win/key_walk)
    Copy,       // the lines' chosen words copied
    Hold,       // 3.0.26-beta.7: kept from the chat and the game - an NPC's, a new map's or a held Enter (.8: the
                // battle mode's Space, its typing off)
    SendGuild   // 3.0.26-beta.8: the line sent to the guild (Alt+Enter, as the original)
};
Do route(Key k, const Facts& f);
// 3.0.26-beta.34 (the owner 15.12, «да» to «the first Esc only lets the line go, the game's menu with the second»): Esc
// is the line's while its caret is in it (the walk mode's typing too) - the windows, the NPC's picture and the game's
// menu get the next one. The battle mode's typing is the game's own switch and the search closes by its own Esc
bool escForLine(const Facts& f);

const char* name(Do d);  // for the log

}  // namespace uagfx::chatkeys
