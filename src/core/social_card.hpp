#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace uagfx::socialcard {

// 3.0.11-beta.163 (tasks 5 and 6 of the remaining windows: the friends and the party): the game's friends and party
// window (UI window 0x22, FUN_004c2250 - its two tabs) as a card in style A: its tabs, a header (the party's name, the
// friends' count), a row a person (a dot online or not, the party's leader, where they are), what may be done to them
// the window's own buttons (6 / 0xa6 whisper, 0xa9 delete or expel - the game asks first, 0xaa leave - with one's own
// row chosen, 0xa8 settings, 0x87 close). The parts that need no Windows; the window win/social_card.
enum class Tab : uint8_t { Friends, Party };
constexpr int kTabMsg = 0x95;
int tabParam(Tab t);  // the window's 0x95 with 1 (the friends) or 2 (the party)
enum class Action : uint8_t { Whisper, Remove, Leave, Settings, Close };
int gameButton(Action a);

struct Entry {
    std::string name, map;  // UTF-8
    bool online = false, leader = false, self = false;
};

// 3.0.18-beta.141 (the owner: «все» - the card handier): the rows' order - the friends online first (each kind in
// the game's order), the party as the game lists it - as indices into `entries`; how many of those are online
// 3.0.29-beta.58: the character's own row, the first of the game's friends, is not a friend («1 / 1 у мережі» with
// none): left out there
std::vector<int> order(const std::vector<Entry>& entries, Tab t);
int onlineCount(const std::vector<Entry>& entries, Tab t);
// A person's menu (a right click, the controller's A): what may be done to them - `leader` the character leads the
// party, `elsewhere` they are on another map (a way there); 3.0.24-beta.27: `invite` a friend may be asked into the
// party (friendids::canInvite, [interface] party_invite) - «Запросити в групу» after the whisper
// 3.0.27-beta.10 (#292): `marks` 1 - [interface] party_marks on, the member's marks shown: «Не показувати мітки цього
// гравця» on the party's tab; 2 - hidden: «Показувати мітки цього гравця»; 0 neither
enum class Item : uint8_t {
    Whisper, Expel, Leave, RemoveFriend, AddFriend, Route, CopyName, Invite, HideMarks, ShowMarks
};
std::vector<Item> menu(Tab t, const Entry& e, bool leader, bool elsewhere, bool invite = false, int marks = 0);
// 3.0.24-beta.32 (the server's 0x02c4 of 27.11): «Група»'s field to ask a player in by name - on the party's tab, the
// character in a party (its switch [interface] party_invite built in 3.0.26-beta.31)
bool nameInvite(Tab t, bool inParty);
// 3.0.27-beta.85 (F206): «Налаштування» in the card's head - the party's own, on the friends' tab the whispers' (since
// 3.0.18-beta.141 it stood on the party's alone: the game's whisper windows could not be set from the game)
bool settingsHere(Tab t, bool inParty);
// 3.0.24-beta.51 (the audit 28.11, C6: no party - only «створіть: /organize Назва»): «Група» with no party has a name
// field and «Створити групу»; the game's own line sent for it - «/organize <name>» (the name 1-23 bytes in the game's
// code page, the spaces round it gone; "" none to send)
bool nameCreate(Tab t, bool inParty);
// 3.0.24-beta.55 (the audit 28.11, C6: a second Alt+H did not close it): the card keeps the game's window hidden (its
// shown flag 0); the game's key took that for shut and showed it again - shown again on the tab it was hidden on: the
// key again, the window to close; on another tab: a switch of tabs
bool keyAgain(bool hiddenByUs, bool shownAgain, int tabNow, int tabHidden);
std::string organizeLine(const std::string& name);

}  // namespace uagfx::socialcard
