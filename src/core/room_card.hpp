#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/card_place.hpp"

namespace uagfx::roomcard {

// 3.0.11-beta.208 (the tester's third list: «alt c - вже створений чат - в старому стилі»): the game's chat room
// window (UI window 0x1C) in our look at the picture's left - open or with a password, its title and count, its talk,
// its members (the owner ★), the game's own line to type into (a click gives it the keys, Enter sends as before),
// «Вийти»; the owner's «Налаштування» and, a member chosen, «Вигнати» and «Зробити власником»; «У друзі» for anyone
// chosen. The parts that need no Windows (drawn by win/room_window)
struct Member {
    std::string name;  // UTF-8
    bool owner = false;
};
struct Card {
    std::string title;  // UTF-8
    bool open = true;
    int count = 0, limit = 0;
    std::vector<Member> members;
    std::string input;  // the game's line, UTF-8
    bool focus = false;
    bool mine = false;  // the room is one's own
    int chosen = -1;    // a member chosen: its actions shown
};
struct Texts {
    std::string open, locked, members, setup, leave, kick, owner, friendAdd;
};
enum class Part : uint8_t { None, Member, Input, Setup, Leave, Kick, Owner, Friend, Close };
struct Hit {
    Part part = Part::None;
    int index = -1;  // a member's
};
// Where a window of w x h stands: at the picture's left, a sixth down, the whole of it inside. 3.0.24-beta.67 (the full
// check 29.11: the room's window over the character's block; the owner: «реши»): not over the block (bx, by, bw, bh;
// 0 - not shown) - right of it when it fits before the picture's edge, else under it
cardplace::At place(int w, int h, int bx, int by, int bw, int bh, int targetW, int targetH, float scale);

}  // namespace uagfx::roomcard
