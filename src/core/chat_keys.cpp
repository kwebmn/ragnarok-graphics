#include "core/chat_keys.hpp"

namespace uagfx::chatkeys {

Owner owner(const Facts& f) {
    if (f.otherField) return Owner::Window;
    if (f.searching) return Owner::Chat;
    if (f.battle) return f.battleTyping ? Owner::Chat : Owner::Game;  // the game's own switch decides
    if (f.walkMode) return f.walkTyping ? Owner::Chat : Owner::Game;
    return f.engaged ? Owner::Chat : Owner::Game;
}

namespace {

Do searching(Key k) {  // the search's words typed; Enter, Esc and Ctrl+F close it
    switch (k) {
        case Key::Letter:
        case Key::Space: return Do::Type;
        case Key::Enter:
        case Key::Escape:
        case Key::CtrlF: return Do::Search;
        case Key::Up:
        case Key::Down:
        case Key::PageUp:
        case Key::PageDown:
        case Key::End: return Do::Scroll;
        case Key::F10: return Do::Height;
        case Key::AltF10: return Do::Fold;
        case Key::Other:
        case Key::Tab:
        case Key::CtrlEnter:
        case Key::AltEnter: return Do::Pass;
        default: return Do::Edit;
    }
}

Do withCaret(Key k, const Facts& f) {
    switch (k) {
        case Key::Letter:
        case Key::Space: return Do::Type;
        // the battle mode's empty line: the game's Enter closes its typing
        case Key::Enter: return f.lineEmpty ? (f.battle ? Do::Pass : Do::LetGo) : Do::Send;
        case Key::CtrlEnter: return f.lineEmpty ? Do::Pass : Do::SendParty;
        case Key::AltEnter: return f.lineEmpty ? Do::Pass : Do::SendGuild;  // 3.0.26-beta.8: as the original's
        case Key::Escape: return Do::LetGo;
        case Key::Up:
        case Key::Down: return Do::History;
        case Key::End: return f.lineEmpty ? Do::Scroll : Do::Edit;
        case Key::PageUp:
        case Key::PageDown: return Do::Scroll;
        case Key::Tab: return Do::Channel;
        case Key::CtrlF: return Do::Search;
        case Key::F10: return Do::Height;
        case Key::AltF10: return Do::Fold;
        case Key::Other: return Do::Pass;
        default: return Do::Edit;  // Backspace, Delete, ← → Home, Ctrl+← →, Ctrl+A C V X Z
    }
}

Do withoutCaret(Key k, const Facts& f) {
    const bool own = !f.walkMode && !f.battle;  // the letters are the line's (as the original's: it always had them)
    switch (k) {
        case Key::Letter: return own ? Do::Type : Do::Pass;
        case Key::Space:
            if (!own) return Do::Pass;
            return f.spaceAction && f.lineEmpty ? Do::Act : Do::Type;
        case Key::Enter:
            // 3.0.26-beta.7 (R-B3F24Y): an empty line's Enter while an NPC talks (or just stopped), just after a
            // map's start or a teleport, a held one's repeat - kept: neither the chat taken up by it nor the battle
            // mode's typing switched on (the game turns it round at every Enter it gets)
            if (f.lineEmpty && (f.npcTalk || f.justArrived || f.held)) return Do::Hold;
            if (f.battle) return Do::Pass;  // its own typing switch
            return f.lineEmpty ? Do::Open : Do::Send;
        // 3.0.26-beta.8: the walk mode's typing ended by this very Enter (win/walk_mode is first) - its words go
        case Key::CtrlEnter: return f.lineEmpty || f.battle ? Do::Pass : Do::SendParty;
        case Key::AltEnter: return f.lineEmpty || f.battle ? Do::Pass : Do::SendGuild;
        case Key::Back:
        case Key::Delete: return own && !f.lineEmpty ? Do::Edit : Do::Pass;
        case Key::CtrlV: return own ? Do::Edit : Do::Pass;
        case Key::CtrlC: return f.linesSelected ? Do::Copy : Do::Pass;
        case Key::Left:
        case Key::Right:
        case Key::Up:
        case Key::Down: return f.arrowsWalk ? Do::Walk : Do::Pass;
        case Key::PageUp:
        case Key::PageDown:
        case Key::End: return f.pointerOver ? Do::Scroll : Do::Pass;
        case Key::Tab: return Do::Channel;
        case Key::F10: return Do::Height;
        case Key::AltF10: return Do::Fold;
        default: return Do::Pass;  // Esc (the windows'), Home, Ctrl+arrows (the camera), Ctrl+F («Довідник»)
    }
}

}  // namespace

Do route(Key k, const Facts& f) {
    if (!f.world || !f.shown) return Do::Pass;
    // 3.0.26-beta.8 (the owner 13.12: «коли батлмод включений пробіл чат активує»): the battle mode's Space with its
    // typing off - kept from the chat and the game: the game turns its typing on by it while its keys are in the
    // chat's words or whisper name field (FUN_004d96e0, case 0x20). Enter does that; Space's action is key_walk's
    if (k == Key::Space && f.battle && !f.battleTyping && !f.searching && (!f.otherField || f.nameField))
        return Do::Hold;
    // 3.0.26-beta.29 (the MCP check 15.12 on beta.28): Tab in the chat's whisper name field - the chat's channel step
    // (the words next, the walk mode's typing opened with a name typed), not the game's own Tab: that one moved the
    // caret with the walk mode's typing shut, and the words typed next walked
    if (k == Key::Tab && f.nameField && !f.searching) return Do::Channel;
    // 3.0.26-beta.31 (the owner 15.12: «ок, делай»): Enter there too with a name typed and no words - the words next;
    // words typed: the game's Enter sends them to the name; no name: it leaves the line as before
    if (k == Key::Enter && f.nameField && f.nameTyped && f.lineEmpty && !f.searching) return Do::Channel;
    switch (owner(f)) {
        case Owner::Window: return Do::Pass;
        case Owner::Chat: return f.searching ? searching(k) : withCaret(k, f);
        case Owner::Game: return withoutCaret(k, f);
    }
    return Do::Pass;
}

bool escForLine(const Facts& f) {
    return f.world && f.shown && !f.battle && !f.searching && owner(f) == Owner::Chat;
}

const char* name(Do d) {
    static const char* const names[] = {"pass", "type", "edit", "send", "send to the party", "open", "let go",
                                        "history", "scroll", "channel", "search", "height", "fold", "walk", "act",
                                        "copy", "hold", "send to the guild"};
    const unsigned i = unsigned(d);
    return i < sizeof names / sizeof *names ? names[i] : "?";
}

}  // namespace uagfx::chatkeys
