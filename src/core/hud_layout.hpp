#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace uagfx::hudlayout {

// 3.0.11-beta.75 (the owner: «некоторые интерфейсы хотелось бы чтобы можно было бы двигать и настраивать»): the new
// interface's parts placed by the player in «Розміщення інтерфейсу» (win/hud_edit) - each moved to a place of its own,
// kept to the screen's nearest corner, edge's middle or centre (a new resolution or size keeps it there), and sized
// 60-160 %; a part not moved stands where it always does (some by others: the buffs under the minimap). The file:
// uaro-graphics\hud-layout.txt, a line a part.
// .278 Hunt, .280 Mvp
// 3.0.27-beta.15 (RO Classic+ idea 12): Hotbar2, Hotbar3, HotbarOwn - the more bars (win/hotbar)
enum class Part : uint8_t {
    Character, Minimap, Buffs, Tracker, Hotbar, Target, Party, Chat, Hunt, Mvp, Hotbar2, Hotbar3, HotbarOwn,
    NextStep,  // 3.0.27-beta.89: «Что дальше»
    kCount
};
constexpr int kParts = int(Part::kCount);
const char* keyOf(Part p);  // its word in the file: "character", "minimap", ...

constexpr float kLeastSize = 0.6f, kMostSize = 1.6f, kSizeStep = 0.05f;

struct Place {
    bool moved = false;
    int anchor = 0;        // the screen's point it keeps to: its column (0 left, 1 middle, 2 right) + 3 x its row
    // 3.0.11-beta.261 (the tester: «бафи все ще ростуть від центра вверх та вниз і залазять на мапу»): 9-11 - the
    // screen's middle row, the part's TOP kept to it (it grows down only); placeOf gives these for the middle row
    float dx = 0, dy = 0;  // the part's own matching point from it, in the game's pixels
    float size = 1;        // kLeastSize..kMostSize
};
using Layout = std::array<Place, kParts>;

// "minimap 2 -12.5 8.0 1.10" - a part's word, its anchor (-1 not moved), dx, dy, size; any other line skipped
Layout parse(const std::string& text);
std::string text(const Layout& layout);  // the parts moved or sized alone
// 3.0.27-beta.14 (RO Classic+ idea 11: «сохранить и передать раскладку файлом»): the layout as a file of its own -
// what it is in its first line («#», skipped by parse), then text()
std::string fileText(const Layout& layout);

struct Box {
    int x = 0, y = 0, w = 0, h = 0;
};
// A part's top left in the picture (k its pixels a game pixel): its own (x, y) unless moved; kept on the screen.
// 3.0.29-beta.78: and over what stands along the screen's bottom edge, `foot` pixels high (the experience's strip)
void apply(const Place& p, float k, int targetW, int targetH, int w, int h, int& x, int& y, int foot = 0);
// The place of a part at `b` now: kept to the screen's ninth its middle is in
Place placeOf(const Box& b, float k, int targetW, int targetH, float size);
// A box being dragged snapped - its edges or middle to the screen's edges or middle, or its edges to the others'
// edges, nearer than `within` pixels; the lines it snapped to (-1 none) for guides
struct Snapped {
    int x = 0, y = 0;
    int guideX = -1, guideY = -1;
};
// 3.0.29-beta.58: what of a part takes the pointer, known by the place the game's mouse is kept from - whole pixels of
// the game's, k of the picture's each, so up to two off the part's own edge: an edge within one of them of the
// picture's is that edge. Dragged to the top of the screen the hotbar stood two pixels under it
Box solidIn(const Box& blocked, const Box& picture, float k);
Snapped snap(const Box& moving, const std::vector<Box>& others, int targetW, int targetH, int within, int foot = 0);
// 3.0.27-beta.14 (RO Classic+ idea 11: «сетка и прилипание»): [interface] layout_grid - the box's top left on the
// grid's nearest lines `step` pixels apart (0: none) where it snapped to no edge; those lines its guides
Snapped onGrid(const Snapped& at, float step);
// 3.0.27-beta.14 (idea 11: «заглушки для частей, которых сейчас нет»): a part never on the screen yet - its frame at
// its usual place and size (the concept's at 1920 x 1080, `scale` the parts' pixels a concept pixel), to be put
Box placeholderOf(Part p, float scale, int targetW, int targetH);
float stepped(float size, int steps);  // the wheel's: by kSizeStep, kept within
// 3.0.29-beta.86: the room by a panel (`top`, `tall`) for what stands under it by default, `gap` apart - the party's
// under the character block, the buffs under the minimap. Under it, down to `floor`; or over it, up to `edge`, when
// there is less than `need` under it and more over it: put at the screen's foot, the panel sent them out of the picture
struct Room {
    int top = 0, bottom = 0;
    bool over = false;
    int at(int height) const;  // the top of what is that high in it: beside the panel
};
Room roomBy(int top, int tall, int need, int gap, int edge, int floor);
// 3.0.11-beta.77 (the owner: «некоторые окна налазят одно на другое и мешают»): a part let go over others - moved the
// least way out of them all (`gap` apart), kept on the screen; as it is when clear, or when no place is free
Box clearOf(const Box& moving, const std::vector<Box>& others, int targetW, int targetH, int gap);
// 3.0.29-beta.78 (seen live: the hunt's panel over the minimap's list of monsters): where a part the player has not
// moved stands while others take its usual place - beside them, the nearest clear place. It stays there as long as that
// is clear, and goes back once the usual one has been clear for a while: the minimap's list grows and shrinks
class Aside {
public:
    Box at(const Box& usual, const std::vector<Box>& others, int targetW, int targetH, int gap, uint64_t ms);
    // The panel it stands by, each time before `at`: that one moved, folded or grown, the part goes along at once - the
    // place beside the others was for where it stood (3.0.29-beta.89: it was kept for those ten seconds)
    void standsBy(const Box& panel);

private:
    bool aside_ = false;
    int x_ = 0, y_ = 0;
    Box by_;
    uint64_t busyAt_ = 0;   // the usual place last taken
    uint64_t againAt_ = 0;  // no clear place was found: looked for anew then
};
// The corner mark a part is sized by (`mark`, `side` pixels square), most of it off the part's `box`: at its bottom
// right corner; at the left one where the screen ends by the right (3.0.29-beta.88: a part against the screen's edge
// had its mark past it - not to be seen, nor pulled any further out). `held`: the corner it is pulled by now, kept
struct Corner {
    int part = -1;
    Box box, mark;
    bool left = false;
};
Corner cornerOf(int part, const Box& box, int side, int targetW, int targetH, std::optional<bool> held = std::nullopt);
// A part pulled by its mark: its picture and size as the press found them, `reach` the pointer's way from the top
// corner across the mark's - that corner stays, the size goes by the way
struct Pull {
    Box box;
    bool left = false;
    float size = 1, reach = 1;
};
Pull pullOf(const Box& picture, bool left, float size, int x, int y);
Place pulled(const Pull& p, int x, int y, float k, int targetW, int targetH);
// Whose mark is seen: of the first of `parts`, the topmost first, the pointer is over - the part or its mark alone; -1
// none. Nor one whose own place something lies over (`covered`, by its middle): 3.0.29-beta.87, the character block's
// stood in the middle of «Skills». `now`: the one seen now, kept while the pointer is on the mark itself, whatever part
// lies there (3.0.29-beta.89: over the skill bar it was seen, and a pull of it dragged the bar)
int markShown(const std::vector<Corner>& parts, int x, int y, const std::function<bool(int x, int y)>& covered,
              int now = -1);
// 3.0.11-beta.147 (the owner: «иногда панель сама двигается»; R-VYV3AG 10:01:13 - a click on the hotbar whose pointer
// slipped 6 game pixels in 148 ms dragged the whole bar away): a press held on a part drags it only once held kHoldMs
// and moved kMoveGame game pixels (`movedPx` the target's, k of them a game pixel); a quicker one stays the part's
// click
constexpr float kMoveGame = 6;
constexpr uint64_t kHoldMs = 300;
bool dragStarts(float movedPx, float k, uint64_t heldMs);

}  // namespace uagfx::hudlayout
