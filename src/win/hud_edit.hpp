#pragma once
#include <windows.h>

#include <cstdint>
#include <initializer_list>

#include "core/frame.hpp"
#include "core/hud_layout.hpp"

namespace uagfx::gpu {
class Renderer;
}

namespace uagfx::win::hudedit {

// 3.0.11-beta.75 (the owner: «некоторые интерфейсы хотелось бы чтобы можно было бы двигать и настраивать»): the new
// interface's parts placed and sized by the player, kept in uaro-graphics\hud-layout.txt (core/hud_layout).
// 3.0.11-beta.77 (the owner: «хотел чтобы без быстрых кнопок можно было двигать, чтобы сразу все мышкой», «некоторые
// окна налазят одно на другое и мешают»): straight with the mouse - a press on a part held till the pointer moves
// (then the part is dragged, snapping to the screen and the others, let go clear of them) or is let go (then it is the
// part's click after all); a grip at the corner of the part under the pointer sizes it 60-160 % (twice: as it was).
// [interface] lock_layout keeps them where they are. Ctrl+Shift+L (or the console's row) still shows them all framed.

// Each part, each frame: its size (multiplies its scale), then its picture's top left moved where the player put it
// (kept on the screen) - its box known here. k: the target's pixels a game pixel
float sizeOf(hudlayout::Part part);
void place(hudlayout::Part part, float k, int targetW, int targetH, int w, int h, int& x, int& y);
bool movedOf(hudlayout::Part part);  // 3.0.11-beta.79: put elsewhere by the player
// 3.0.29-beta.78: the experience's strip along the screen's bottom edge (win/exp_bars), its height in the target's
// pixels, each frame; 0 none that the parts keep off. They stand over it: one the player moved is kept over it, those
// at their usual places count from floorOf - the bottom edge left to them
void setFoot(int px);
int floorOf(int targetH);
// ... a part with no neighbour of its own to stand by (the hunt's panel, the MVP timers): not moved by the player it
// keeps clear of the parts shown now (hudlayout::Aside)
void placeClear(hudlayout::Part part, float k, int targetW, int targetH, int w, int h, int& x, int& y);
// The parts on the screen now, for a block that is none of them; not `but`, those it stands by
std::vector<hudlayout::Box> shownParts(std::initializer_list<hudlayout::Part> but);
// 3.0.29-beta.62 (win/map_title): the lowest edge of the parts shown now that stand at the screen's top between x0 and
// x1 (the target's pixels) - one reaching further down than `deepest` is no part of the top's; 0 none
int topEdge(int x0, int x1, int deepest);
void setLocked(bool locked);  // [interface] lock_layout, each frame

void open(HWND game, const char* by);
// 3.0.11-beta.288 (the owner's feature 20): [interface] layout_per_char - each character's own layout
// (uaro-graphics\\layouts), the common one until changed for it; called each frame
void setPerChar(bool on);
// 3.0.27-beta.14 (RO Classic+ idea 11: «Раскладки интерфейса. Сетка и прилипание в «Interface layout»; заглушки для
// частей, которых сейчас нет; сохранить и передать раскладку файлом; своя раскладка для геймпада, включается сама»),
// each frame: [interface] layout_grid (its step in game pixels) and layout_placeholders while arranging; the
// controller's side ([interface] pad_layout and core/pad_layout's side: its own layout, kept while arranging)
void setLayoutOptions(bool grid, int gridStep, bool placeholders);
void setPadSide(bool on);
// 3.0.27-beta.15 (RO Classic+ idea 12): a part switched off in the settings (a more skill bar) - framed as a
// placeholder never
void setPartOff(hudlayout::Part part, bool off);
bool arranging();  // framed, or a part dragged or sized: the side it began on is kept
// The layout in use into a file of uaro-graphics\ui\layouts and [interface] layout_file = its name: the name, ""
// when it could not be written; a file there (a friend's too) as the layout in use
std::string saveFile(const std::string& iniPath);
bool takeFile(const std::string& iniPath, const std::string& name);
void frame(HWND game, double k, int targetW, int targetH);  // after the parts' own
void draw(FrameRecord& record, gpu::Renderer& renderer);    // over them
bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result);  // all of the mouse's while framed
// 3.0.11-beta.77: before the parts' mouse - Take: the message is the drag's (held, moved, let go); PressFirst: the
// press held is the parts' after all - give them heldPress() first, then this message
enum class Gate : uint8_t { Pass, Take, PressFirst };
Gate gate(HWND game, UINT m, WPARAM wp, LPARAM lp);
void heldPress(UINT& m, WPARAM& wp, LPARAM& lp);
bool key(UINT m, WPARAM wp, LPARAM lp);  // Ctrl+Shift+L, Esc

}  // namespace uagfx::win::hudedit
