#pragma once
#include <windows.h>

#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "core/frame.hpp"
#include "core/game_packets.hpp"
#include "core/item_window.hpp"
#include "core/pad_carry.hpp"
#include "core/window_panel.hpp"

namespace uagfx::gpu {
class Renderer;
}

namespace uagfx::win::itemswin {

// 3.0.11-beta.42 (stage 8 of the new interface, its windows; the owner: «делай окна»): [interface] items - «Речі»
// (Alt+E) redrawn (core/item_window) while the game's own is open: the game's window (UI window 8, g_windowMgr +
// 0x8C, its class's vtable 0x69B8A0) stays made, its shown flag held at 0; Alt+E and the character block's button
// open and close it as before. The bag from the session (a list at +0xF1C: a node's ITEM_INFO at +8), the worn not
// in it; what its own window does, through the same game mode's messages (FUN_004b9a10, FUN_004b98b0): a double
// click uses (0x1D) or wears (0x14), a card into a slot (0x88), arrows (100); a press drags (0x11) as its own; a right
// click its item's card (window 0xC, its message 0x18). Drags let go over it are its window's (win/world_mouse). Its
// place and tab kept in uaro-graphics\items-state.txt. On the game's thread. 3.0.11-beta.186: `toast` - [interface]
// item_toast: «+N …» of a thing picked up, the game's own box at the top (UI window 0x3A) hidden for it while «Речі»
// is on; off: the game's box alone.
void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight, bool toast);
void draw(FrameRecord& record, gpu::Renderer& renderer);
bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result);
bool key(UINT m, WPARAM wp, LPARAM lp);  // its search's keys while it has them
// A drag let go at the game's (x, y) over it: given to the game's own window (its drop takes from the storage, the
// cart, the gear); false: not over it
bool drop(int x, int y, uint32_t drag);
bool shown();  // 3.0.11-beta.49: open on the screen now (the world dimmed under it)
// 3.0.27-beta.13 (RO Classic+ idea 18): [interface] gear_bonuses - the gear's tips tell its bonuses and its cards'
// against the worn one's (core/gear_compare bonusLines): the better green, the worse red
void setGearBonuses(bool on);
// 3.0.11-beta.53: just before the game draws its windows (win/windows_draw) - its own «Речі» hidden, never a frame
void beforeGameDraw();
// 3.0.11-beta.107 (the owner: «я сделал стрелы и они в инвентаре не появились»): an item come into the bag (0x00a0
// through win/packet_tap) told the log - which, how many, its place, the server's kind and the tab «Речі» shows it in
void packet(const packets::Event& e);
// 3.0.11-beta.112 (question 3 «да»): the words of a thing come into the bag («+500 Fire Arrow») for 2 s - over the bag,
// or the screen's lower middle with it closed (win/context, after the windows)
void drawToast(FrameRecord& record, gpu::Renderer& renderer);

// 3.0.11-beta.91 (the concept «Контроллер в интерфейсе uaRO», stage 6): played with the controller - the D-pad moves a
// gold frame over the cells (its tip at once, the controller's buttons in it), A uses (as a double click), Y its card,
// X «Призначити» (win/pad_assign), LB / RB the tabs, B closes the game's window
enum class PadCommand : uint8_t { Up, Down, Left, Right, Use, Card, Assign, TabBack, TabOn, Close };
void padCommand(PadCommand c);

// 3.0.11-beta.109 (the concept «Концепция окон и инвентаря», question 4): where it is on the target (win/window_stack:
// a window opening where another stands goes beside it); false not shown
bool box(int& x, int& y, int& w, int& h);
// 3.0.11-beta.109: a new place on the target, kept (3.0.11-beta.111: `keep` false - not yet: it follows a window
// being dragged)
void moveTo(int x, int y, bool keep = true);
bool moving();  // 3.0.11-beta.111: its title dragged now (docked with the other, it leads)

// 3.0.11-beta.115 (the windows plan's stage 6, «Склад»): this character's «★» things - «Склад» marks the same ones
const std::set<int>& starredIds();
void toggleStar(int id);
// The game's «Речі» window made (as the character block's button does) when it is not open: «Склад» opens it beside
// itself; false: not made
bool open();
// 3.0.18-beta.9: the bag as «Речі» last read it (while the game's items window was open) - uaUI's showcase (win/uaui)
const std::vector<uagfx::itemwin::Item>& lastBag();
// A drag of the game's (a storage thing's, type 6) given to the game's «Речі» window's drop, the window made first:
// the thing into the bag (the game's count window for a stack); false: no window
bool giveDrag(uint32_t drag);
// 3.0.11-beta.121 (the concept's stage 5: the controller carries a thing between the windows): the controller's frame's
// thing - its place, number, kind, where it is worn, count - its icon and its cell's middle on the target; false none
bool padThing(uagfx::padcarry::Thing& t, float& x, float& y, const panel::Picture*& icon, std::string& name);

int pickedCount();  // 3.0.21-beta.13: the things picked now (core/key_hints)
// 3.0.24-beta.51 (the audit 28.11, S1: «Покласти все з «Різне»»): the bag's things (places, counts) into the storage
// open, else the cart open - a batch one a step, as the picked ones; how many queued (0: no place to put them)
int putAll(const std::vector<std::pair<int, int>>& things, const char* how);

}  // namespace uagfx::win::itemswin
