#pragma once
#include <windows.h>

#include <string>
#include <vector>

#include "core/heal_pick.hpp"
#include "core/party_panel.hpp"
#include "core/config_choices.hpp"
#include "core/frame.hpp"
#include "core/game_packets.hpp"
#include "core/window_panel.hpp"

namespace uagfx::gpu {
class Renderer;
}

namespace uagfx::win::partywin {

// 3.0.11-beta.39 (stage 7 of the new interface; the owner: «делай»): [interface] party - the party's panel at the
// top left under the character block (core/party_panel). Its members from the zone server's packets: the list
// (0x00fb: each seat's map, leader, online), one joining or changed (0x01e9), one gone (0x0105), their HP as the server
// sends it to those near (0x0106; the character's own never); a member seen dying (0x0080) at 0. On the game's thread.
void packet(const packets::Event& e);
// 3.0.11-beta.282 (the owner's feature 18): [interface] party_alarm - one of the party here falling under 30 % HP: a
// short chime and its row pulsing red 3 s (core/party_alarm)
void setAlarm(bool on);
void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight);
void draw(FrameRecord& record, gpu::Renderer& renderer);
bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result);

// 3.0.11-beta.83 (the owner's 3: «участники на миникарте и большой карте»): the party's members on the character's
// map at the cells the server told the party (0x0107, fresh), their faces at `faceSide` - for the minimap
struct OnMap {
    int x = 0, y = 0;
    std::string name;  // UTF-8
    const panel::Picture* face = nullptr;
    bool dead = false;
};
std::vector<OnMap> onMap(int faceSide);
// 3.0.11-beta.85: the members online on the character's map and not dead, in the panel's order - whom the pad's
// support skill may go on (uapad::Controller::setFriends)
std::vector<uint32_t> hereIds();
// 3.0.27-beta.10 (#291, [interface] heal_lowest): the members online on the character's map but the character
// itself - each one's HP per cent (0x0106; -1 not known, 0 dead) and its cell (0x0107 within 20 s; -1, -1 not known)
std::vector<healpick::Member> healMembers();
// 3.0.27-beta.12 (RO Classic+ idea 8, the bars over the heads): the same members' HP and its most as the server told
// the party (0x0106; hp -1 not known, 0 dead)
struct MemberHp {
    uint32_t id = 0;
    int hp = -1, most = 0;
};
std::vector<MemberHp> membersHp();
// 3.0.27-beta.13 (RO Classic+ idea 16, win/party_frames): a member as its row shows it this frame (its words, face,
// HP share, buffs and their times) with its HP and most as the server told the party (-1, 0 not known); false: not a
// member now, or the panel's parts not read this frame (its switch off, not in the world)
bool memberOf(uint32_t account, partypanel::Member& out, int& hp, int& most);
// As a press on its row: the skill waited for cast on it, else the way to it
void pick(uint32_t account);
// A skill waits for its target - a press on a member casts it there (the frames' gold edge)
bool targeting();
// The pointer over a member's row or cell (the key hint of the right click)
bool pointerOverRows();
// 3.0.29-beta.65 (an invitation waiting: «Друзі й група» named the asking party, its settings and the invite field
// over «Групи немає»): how many members the character's party has as the game keeps them, the character one of them
// (0 - in none), and the party's name in the game's code page, "" in none - the game writes the name at an invitation
// already, before the answer, its members with the party alone. Of the friends' window, the chat and the block
int membersKept();
std::string ownParty();
// 3.0.16-beta.38 (R-GF8Z5A): this account is in the character's party - the minimap shows a guild mate who is so
// only as the party's member (one mark, not a triangle and a face by turns)
bool inParty(uint32_t account);
// 3.0.11-beta.216: its box in the target while it shows (the mercenary's block stands under it); false: not shown
bool panelBox(int& x, int& y, int& w, int& h);
// 3.0.11-beta.235 (the character block's party line): the party's members in the game and all, the character with
// them, as the panel last read them; false none known
bool counts(int& online, int& total);
// 3.0.18-beta.141 (the friends and party card made richer): the others as the panel last read them - face, class and
// level, HP, dead, here (cells away) or elsewhere (the map's words); a way to one (as a click on their row); the
// experience share as the server told it (0x0101: -1 not told, 0 each, 1 even)
struct Person {
    std::string name, job, where;  // UTF-8; where "" here
    int percent = -1, cells = -1;
    bool dead = false, online = true;
    const panel::Picture* face = nullptr;
};
std::vector<Person> people();
bool routeTo(const std::string& name);
int expShare();
// 3.0.25-beta.24 (RO Classic+ 5, [interface] smart_cast): the member whose row the cursor is over (uaUI's rows and
// cells), its account; 0 none or the panel not shown. The skill the game waits a target for cast on the member as a
// click on its row casts it (a place skill on its cell); false: none waited or its cell not known
uint32_t hoveredMember();
bool castOnMember(uint32_t account, std::string& said);
// 3.0.25-beta.24 (RO Classic+ 6): [interface] party_buffs - all the members' buffs as the server tells them (as
// before), only the character's own with their seconds left, or none
void setBuffs(PartyBuffs look);

}  // namespace uagfx::win::partywin
