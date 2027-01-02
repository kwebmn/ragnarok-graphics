#include "win/hud_edit.hpp"

#include <windowsx.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

#include "core/hud_layout_panel.hpp"
#include "core/layout.hpp"
#include "core/pad_layout.hpp"
#include "core/shared_files.hpp"
#include "core/settings/strings.hpp"
#include "core/ui_style.hpp"
#include "pad/win/game_window.hpp"
#include "win/chat_window.hpp"
#include "win/game_camera.hpp"
#include "win/game_press.hpp"
#include "win/held_button.hpp"
#include "win/hotbar.hpp"
#include "win/log.hpp"
#include "win/paths.hpp"
#include "win/picture_draw.hpp"
#include "win/real_ddraw.hpp"
#include "win/shared_files.hpp"
#include "win/uaui.hpp"
#include "win/ui_sheet.hpp"
#include "win/window_input.hpp"
#include "win/words.hpp"

namespace uagfx::win::hudedit {
namespace {

using hudlayout::Part;
using uapad::gamewindow::Blocker;
constexpr int kParts = hudlayout::kParts;
// The order the parts are drawn in (win/context): the last drawn is the one under the pointer first
constexpr Part kOnTop[] = {Part::Mvp,     Part::Hunt,    Part::Chat,   Part::HotbarOwn, Part::Hotbar3,
                           Part::Hotbar2, Part::Hotbar,  Part::Party,  Part::Target,    Part::Character,
                           Part::Buffs,   Part::NextStep,
                           Part::Tracker, Part::Minimap};  // 3.0.27-beta.15: the more bars
const settings::Text kNames[kParts] = {settings::Text::HudPartCharacter, settings::Text::HudPartMinimap,
                                       settings::Text::HudPartBuffs,     settings::Text::HudPartTracker,
                                       settings::Text::HudPartHotbar,    settings::Text::HudPartTarget,
                                       settings::Text::HudPartParty,     settings::Text::HudPartChat,
                                       settings::Text::HudPartHunt,      settings::Text::HudPartMvp,  // .278, .280
                                       settings::Text::HudPartHotbar2,   settings::Text::HudPartHotbar3,  // .27-beta.15
                                       settings::Text::HudPartHotbarCells, settings::Text::HudPartNextStep};
// 3.0.11-beta.77: each part's own blocked rectangle - its solid part, what takes its clicks
const Blocker kSolid[kParts] = {Blocker::Character, Blocker::Minimap, Blocker::Buffs, Blocker::Tracker,
                                Blocker::Hotbar,    Blocker::Target,  Blocker::Party, Blocker::Chat,
                                Blocker::Hunt,      Blocker::Mvp,     Blocker::Hotbar2, Blocker::Hotbar3,
                                Blocker::HotbarOwn, Blocker::NextStep};  // 3.0.27-beta.15 (idea 12)
constexpr float kGripGame = 14;  // the grip's side, off the part's bottom right corner

struct State {
    uisheet::Sheet sheet;  // 3.0.18-beta.35: the editor drawn by uaUI (said again each frame it shows)
    int sheetGen = 0;
    bool read = false;
    hudlayout::Layout layout;
    bool perChar = false;   // 3.0.11-beta.288: [interface] layout_per_char
    std::string perCharOf;  // the character whose own layout is read (the game's spelling); "" the common one
    std::array<int, kParts> stamps{};
    std::array<hudlayout::Box, kParts> boxes{};  // the parts' pictures
    std::array<hudlayout::Box, kParts> solid{};  // their solid parts (3.0.11-beta.77)
    std::array<bool, kParts> solidKnown{};
    std::array<int, kParts> seen{};  // the frame each part was last placed in
    int frameNo = 1;
    bool on = false, shown = false, locked = false, blocking = false;
    float k = 0;
    int targetW = 0, targetH = 0;
    // a drag (framed, or straight from a held press): the part, its solid's grab point and offset from its picture
    int drag = -1;
    bool straight = false;
    int grabX = 0, grabY = 0, solidDx = 0, solidDy = 0;
    int guideX = -1, guideY = -1;
    hudlayout::Box dropAt;  // the solid where it would be let go
    // a press held on a part (3.0.11-beta.77): the part's after all unless the pointer moves
    bool held = false;
    int heldPart = -1, pressX = 0, pressY = 0;
    ULONGLONG pressAt = 0;  // 3.0.11-beta.147: when (a part dragged only held 0.3 s)
    UINT heldM = 0;
    WPARAM heldWp = 0;
    LPARAM heldLp = 0;
    // sizing by the grip: the picture's top left kept, the size by the pointer's distance from it
    int sizing = -1, topX = 0, topY = 0, picW = 0, picH = 0;
    float sizeFrom = 1, reachFrom = 1;
    int gripPart = -1;
    bool gripHover = false;
    std::vector<hudlayout::Corner> corners;  // the shown parts' this frame, the topmost first (kept for its room)
    int hover = -1;
    hudlayout::BarPart barHover = hudlayout::BarPart::None;
    hudlayout::Bar bar;
    // 3.0.27-beta.14 (RO Classic+ idea 11): [interface] layout_grid's step in game pixels (0: no grid),
    // layout_placeholders; the controller's side now (its own layout); the parts framed at their usual places
    int gridStep = 0;
    bool placeholders = false, padSide = false;
    std::array<bool, kParts> placeholder{};
    std::array<bool, kParts> off{};  // 3.0.27-beta.15: switched off in the settings (no placeholder: the more bars)
    int foot = 0;  // 3.0.29-beta.78: the strip along the screen's bottom edge, its height
    std::array<hudlayout::Aside, kParts> aside;  // ... and the parts that keep clear of the others
};

State& state() {
    static State s;
    return s;
}

// 3.0.11-beta.288 (the owner's feature 20): [interface] layout_per_char - each character's own layout
// (uaro-graphics\layouts\<its name's bytes in hex>.txt), the common one until it is changed for it
// 3.0.27-beta.14 (RO Classic+ idea 11): the controller's own beside it («-pad» before «.txt»)
std::string pathOf(const std::string& perCharOf, bool pad) {
    std::string path = layout::join(gameDir(), layout::kHudLayout);
    if (!perCharOf.empty()) {
        static const char* digits = "0123456789abcdef";
        std::string hex;
        for (const char c : perCharOf) hex += std::string(1, digits[uint8_t(c) >> 4]) + digits[uint8_t(c) & 15];
        path = layout::join(layout::join(gameDir(), layout::kHudLayouts), hex + ".txt");
    }
    return pad ? padlayout::padPath(path) : path;
}
std::string layoutPath(const State& s) { return pathOf(s.perCharOf, s.padSide); }

void readLayout(State& s) {
    if (s.read) return;
    s.read = true;
    std::string text;
    s.layout = hudlayout::Layout{};
    // its own file; else (3.0.27-beta.14) the controller's the mouse's until changed, a character's the common one
    std::vector<std::string> tries{layoutPath(s)};
    if (s.padSide) tries.push_back(pathOf(s.perCharOf, false));
    if (!s.perCharOf.empty() && s.padSide) tries.push_back(pathOf("", true));
    if (!s.perCharOf.empty()) tries.push_back(pathOf("", false));
    for (const std::string& path : tries)
        if (readTextFile(path, text)) {
            s.layout = hudlayout::parse(text);
            break;
        }
    int moved = 0;
    for (const hudlayout::Place& p : s.layout) moved += p.moved || std::fabs(p.size - 1) > 1e-3f;
    if (moved) LOG_INFO("interface layout: %d parts placed or sized by the player (%s)", moved, layout::kHudLayout);
}

void save(State& s, Part part, const char* what) {
    if (!s.perCharOf.empty()) CreateDirectoryA(layout::join(gameDir(), layout::kHudLayouts).c_str(), nullptr);
    const bool ok = writeFileAtomic(layoutPath(s), hudlayout::text(s.layout));
    if (int(part) < kParts) {
        const hudlayout::Place& p = s.layout[size_t(part)];
        const std::string where = p.moved ? "at the screen's point " + std::to_string(p.anchor) + " " +
                                                std::to_string(int(p.dx)) + ", " + std::to_string(int(p.dy))
                                          : "its own place";
        LOG_INFO("interface layout: %s %s - %s, %d %%%s", hudlayout::keyOf(part), what, where.c_str(),
                 int(std::lround(p.size * 100)), ok ? "" : " - NOT saved");
    } else {
        LOG_INFO("interface layout: %s%s", what, ok ? "" : " - NOT saved");
    }
}

void touch(State& s, Part part) { ++s.stamps[size_t(part)]; }

bool shownNow(const State& s, int i) { return s.seen[size_t(i)] >= s.frameNo - 1; }
// Shown before, not now (a target's card without a target): its frame where it was, faint - still moved
// 3.0.27-beta.14 (idea 11): or never shown yet, framed at its usual place while arranging
bool known(const State& s, int i) { return s.seen[size_t(i)] > 0 || s.placeholder[size_t(i)]; }
// What of a part takes the pointer: its solid part while it shows (3.0.11-beta.77), else its picture
hudlayout::Box solidOf(const State& s, int i) {
    return s.solidKnown[size_t(i)] && shownNow(s, i) ? s.solid[size_t(i)] : s.boxes[size_t(i)];
}
bool inside(const hudlayout::Box& b, int x, int y) { return x >= b.x && y >= b.y && x < b.x + b.w && y < b.y + b.h; }

// 3.0.11-beta.79 (the owner: «когда тяну мышкой интерфейс то окошко скачет сильно»): a part standing by another by
// default (not moved by the player) goes with it - the one dragged is neither snapped to it nor kept clear of it (it
// moved with it each frame and pulled it on): the buffs under the minimap, the tracker by the buffs (else the minimap),
// the party under the character block, the hotbar past the chat
int leaderOf(const State& s, int part) {
    switch (Part(part)) {
        case Part::Buffs: return int(Part::Minimap);
        case Part::Tracker: return shownNow(s, int(Part::Buffs)) ? int(Part::Buffs) : int(Part::Minimap);
        case Part::NextStep: return shownNow(s, int(Part::Tracker)) ? int(Part::Tracker) : int(Part::Minimap);
        case Part::Party: return int(Part::Character);
        case Part::Hotbar: return int(Part::Chat);
        // 3.0.27-beta.15 (idea 12): a more skill bar by the bar before it shown
        case Part::Hotbar2: return int(Part::Hotbar);
        case Part::Hotbar3: return shownNow(s, int(Part::Hotbar2)) ? int(Part::Hotbar2) : int(Part::Hotbar);
        case Part::HotbarOwn:
            return shownNow(s, int(Part::Hotbar3))   ? int(Part::Hotbar3)
                   : shownNow(s, int(Part::Hotbar2)) ? int(Part::Hotbar2)
                                                     : int(Part::Hotbar);
        default: return -1;
    }
}

bool follows(const State& s, int part, int leader) {
    for (int p = part, steps = 0; p >= 0 && steps < 6; ++steps) {
        if (s.layout[size_t(p)].moved) return false;
        const int next = leaderOf(s, p);
        if (next == leader) return true;
        p = next;
    }
    return false;
}

int partAt(const State& s, int x, int y, bool liveOnly) {
    for (const bool live : {true, false})
        for (const Part p : kOnTop) {
            const int i = int(p);
            if ((!live && liveOnly) || !known(s, i) || shownNow(s, i) != live) continue;
            if (inside(solidOf(s, i), x, y)) return i;
        }
    return -1;
}

hudlayout::Box gripOf(const State& s, int i) {
    const hudlayout::Box b = solidOf(s, i);
    const int side = std::max(8, int(std::lround(kGripGame * s.k)));
    return hudlayout::Box{b.x + b.w - side / 3, b.y + b.h - side / 3, side, side};
}

bool cursor(const State& s, int& x, int& y) {
    int cx = 0, cy = 0;
    if (!readGameCursor(cx, cy) || s.k <= 0) return false;
    x = int(std::lround(float(cx) * s.k));
    y = int(std::lround(float(cy) * s.k));
    return true;
}

bool toTarget(const State& s, HWND game, LPARAM lp, int& x, int& y) {
    RECT client{};
    if (!game || !GetClientRect(game, &client) || client.right <= 0 || client.bottom <= 0 || s.targetW <= 0)
        return false;
    x = int(int64_t(GET_X_LPARAM(lp)) * s.targetW / client.right);
    y = int(int64_t(GET_Y_LPARAM(lp)) * s.targetH / client.bottom);
    return true;
}

// 3.0.27-beta.86 (F211): something of ours lies over the parts at the target's (x, y)
bool overPanels(const State& s, int x, int y) {
    return uapad::gamewindow::overPanels(x, y, s.targetW, s.targetH);
}

void block(State& s, HWND game, bool all) {  // the world takes no clicks while the parts are framed or dragged
    if (all) {
        RECT client{};
        if (game && GetClientRect(game, &client)) uapad::gamewindow::setBlocked(Blocker::HudEdit, game, &client, true);
    } else if (s.blocking) {
        freeMouse(Blocker::HudEdit);
    }
    s.blocking = all;
}

void close(State& s, const char* by) {
    if (!s.on) return;
    s.on = false;
    s.drag = -1;
    LOG_INFO("interface layout: closed (%s)", by);
}

// What a part must not lie on: the others shown now, but those that go with it
std::vector<hudlayout::Box> othersThan(const State& s, int i) {
    std::vector<hudlayout::Box> others;
    for (int j = 0; j < kParts; ++j)
        if (j != i && shownNow(s, j) && !follows(s, j, i)) others.push_back(solidOf(s, j));
    return others;
}

// A drag let go: clear of the other parts (3.0.11-beta.77: «налазят одно на другое и мешают»), then kept
void drop(State& s, const char* what) {
    const int i = s.drag;
    s.drag = -1;
    s.guideX = s.guideY = -1;
    if (i < 0) return;
    const hudlayout::Box clear = hudlayout::clearOf(s.dropAt, othersThan(s, i), s.targetW, s.targetH - s.foot,
                                                    int(std::lround(4 * s.k)));
    hudlayout::Place& p = s.layout[size_t(i)];
    if (clear.x != s.dropAt.x || clear.y != s.dropAt.y) {
        const hudlayout::Box& was = s.boxes[size_t(i)];
        p = hudlayout::placeOf(hudlayout::Box{clear.x - s.solidDx, clear.y - s.solidDy, was.w, was.h}, s.k, s.targetW,
                               s.targetH, p.size);
        touch(s, Part(i));
        LOG_INFO("interface layout: %s let go over another part - moved %d, %d clear of it", hudlayout::keyOf(Part(i)),
                 clear.x - s.dropAt.x, clear.y - s.dropAt.y);
    }
    save(s, Part(i), what);
}

void startDrag(State& s, int part, int x, int y, bool straight) {
    const hudlayout::Box solid = solidOf(s, part), picture = s.boxes[size_t(part)];
    s.drag = part;
    s.straight = straight;
    s.grabX = x - solid.x;
    s.grabY = y - solid.y;
    s.solidDx = solid.x - picture.x;
    s.solidDy = solid.y - picture.y;
    s.dropAt = solid;
}

// The dragged part follows the pointer, snapped to the screen and the other parts
void follow(State& s, int cx, int cy) {
    const hudlayout::Box was = solidOf(s, s.drag);
    std::vector<hudlayout::Box> others;
    for (int i = 0; i < kParts; ++i)
        if (i != s.drag && (shownNow(s, i) || s.on) && known(s, i) && !follows(s, i, s.drag))
            others.push_back(solidOf(s, i));
    // 3.0.11-beta.79: 6 of the game's pixels (it was 10 of the parts' scaled ones - 23 on a 4K screen, a jump)
    // 3.0.27-beta.14 (idea 11): on the grid's lines while arranging, where no edge took it
    hudlayout::Snapped at = hudlayout::onGrid(
        hudlayout::snap(hudlayout::Box{cx - s.grabX, cy - s.grabY, was.w, was.h}, others, s.targetW, s.targetH,
                        std::max(2, int(std::lround(6 * s.k))), s.foot),
        s.on ? float(s.gridStep) * s.k : 0.0f);
    if (s.foot) at.y = std::min(at.y, std::max(0, s.targetH - s.foot - was.h));  // never on the strip
    s.guideX = at.guideX;
    s.guideY = at.guideY;
    s.dropAt = hudlayout::Box{at.x, at.y, was.w, was.h};
    hudlayout::Place& p = s.layout[size_t(s.drag)];
    const hudlayout::Box& picture = s.boxes[size_t(s.drag)];
    const hudlayout::Place next = hudlayout::placeOf(
        hudlayout::Box{at.x - s.solidDx, at.y - s.solidDy, picture.w, picture.h}, s.k, s.targetW, s.targetH, p.size);
    if (!p.moved || std::fabs(next.dx - p.dx) > 0.01f || std::fabs(next.dy - p.dy) > 0.01f ||
        next.anchor != p.anchor) {
        p = next;
        touch(s, Part(s.drag));
        if (!shownNow(s, s.drag)) {  // not shown: no part places its box - the frame follows the pointer
            s.boxes[size_t(s.drag)] = hudlayout::Box{at.x - s.solidDx, at.y - s.solidDy, picture.w, picture.h};
            s.solid[size_t(s.drag)] = s.dropAt;
        }
    }
}

// Sizing: the pointer's distance from the picture's top left against the distance it began at
void resize(State& s, int cx, int cy) {
    const float reach = std::hypot(float(cx - s.topX), float(cy - s.topY));
    hudlayout::Place& p = s.layout[size_t(s.sizing)];
    const float size = hudlayout::stepped(s.sizeFrom * reach / std::max(1.0f, s.reachFrom), 0);
    if (std::fabs(size - p.size) < 1e-4f) return;
    const float grow = size / std::max(0.01f, s.sizeFrom);
    p = hudlayout::placeOf(hudlayout::Box{s.topX, s.topY, int(std::lround(float(s.picW) * grow)),
                                          int(std::lround(float(s.picH) * grow))},
                           s.k, s.targetW, s.targetH, size);
    touch(s, Part(s.sizing));
}

}  // namespace

float sizeOf(Part part) {
    State& s = state();
    readLayout(s);
    return int(part) < kParts ? s.layout[size_t(part)].size : 1.0f;
}

int topEdge(int x0, int x1, int deepest) {
    const State& s = state();
    int lowest = 0;
    for (int i = 0; i < kParts; ++i) {
        if (!shownNow(s, i)) continue;
        const hudlayout::Box b = solidOf(s, i);
        if (b.w > 0 && b.h > 0 && b.x < x1 && b.x + b.w > x0 && b.y + b.h <= deepest)
            lowest = std::max(lowest, b.y + b.h);
    }
    return lowest;
}

void place(Part part, float k, int targetW, int targetH, int w, int h, int& x, int& y) {
    State& s = state();
    readLayout(s);
    if (int(part) >= kParts) return;
    hudlayout::apply(s.layout[size_t(part)], k, targetW, targetH, w, h, x, y, s.foot);
    s.boxes[size_t(part)] = hudlayout::Box{x, y, w, h};
    s.seen[size_t(part)] = s.frameNo;
}

void placeClear(Part part, float k, int targetW, int targetH, int w, int h, int& x, int& y) {
    State& s = state();
    if (size_t(part) < size_t(kParts) && !movedOf(part)) {
        const hudlayout::Box at =
            s.aside[size_t(part)].at(hudlayout::Box{x, y, w, h}, othersThan(s, int(part)), targetW, floorOf(targetH),
                                     int(std::lround(4 * k)), GetTickCount64());
        x = at.x, y = at.y;
    }
    place(part, k, targetW, targetH, w, h, x, y);
}

void setFoot(int px) { state().foot = std::max(0, px); }
int floorOf(int targetH) { return std::max(0, targetH - state().foot); }

bool movedOf(Part part) {
    State& s = state();
    readLayout(s);
    return int(part) < kParts && s.layout[size_t(part)].moved;
}

void setLocked(bool locked) {
    State& s = state();
    if (locked == s.locked) return;
    s.locked = locked;
    LOG_INFO("interface layout: [interface] lock_layout = %d - the parts %s", locked ? 1 : 0,
             locked ? "stay where they are" : "move with the mouse");
}

void open(HWND, const char* by) {
    State& s = state();
    readLayout(s);
    if (s.on) return;
    s.on = true;
    s.drag = -1;
    s.hover = -1;
    LOG_INFO("interface layout: open (%s) - drag the parts, the wheel sizes them, a right click puts one back", by);
}

void setLayoutOptions(bool grid, int gridStep, bool placeholders) {  // 3.0.27-beta.14 (idea 11)
    State& s = state();
    const int step = grid ? std::clamp(gridStep, 8, 64) : 0;
    if (step != s.gridStep) LOG_INFO("interface layout: the grid %d game pixels apart (0: none)", step);
    if (placeholders != s.placeholders)
        LOG_INFO("interface layout: [interface] layout_placeholders = %d", placeholders ? 1 : 0);
    s.gridStep = step;
    s.placeholders = placeholders;
}

void setPartOff(Part part, bool off) {  // 3.0.27-beta.15 (idea 12)
    if (size_t(part) < size_t(kParts)) state().off[size_t(part)] = off;
}

bool arranging() {
    const State& s = state();
    return s.on || s.drag >= 0 || s.sizing >= 0;
}

void setPadSide(bool on) {  // 3.0.27-beta.14 (idea 11)
    State& s = state();
    if (on == s.padSide || arranging()) return;  // arranging: the side it began on
    s.padSide = on;
    s.read = false;  // read again: the controller's own (or the mouse's)
    LOG_INFO("interface layout: the %s's layout (%s)", on ? "controller" : "mouse", layoutPath(s).c_str());
}

std::string saveFile(const std::string& iniPath) {  // 3.0.27-beta.14 (idea 11)
    State& s = state();
    readLayout(s);
    SYSTEMTIME t{};
    GetLocalTime(&t);
    const std::string name = uagfx::sharedfiles::datedName("layout", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute);
    if (!sharedfiles::write(layout::kUiLayouts, name, hudlayout::fileText(s.layout))) {
        LOG_ERROR("interface layout: %s could not be written in %s", name.c_str(), layout::kUiLayouts);
        return "";
    }
    if (!editIniFile(iniPath, {{"interface", "layout_file", name}}))
        LOG_ERROR("settings: uaro-graphics.ini could not be written");
    LOG_INFO("interface layout: saved to %s\\%s", layout::kUiLayouts, name.c_str());
    return name;
}

bool takeFile(const std::string& iniPath, const std::string& name) {  // 3.0.27-beta.14 (idea 11)
    State& s = state();
    std::string text;
    if (!sharedfiles::read(layout::kUiLayouts, name, text)) {
        LOG_ERROR("interface layout: %s could not be read", name.c_str());
        return false;
    }
    readLayout(s);
    s.layout = hudlayout::parse(text);
    for (int i = 0; i < kParts; ++i) touch(s, Part(i));
    save(s, Part::kCount, ("taken from " + name).c_str());
    if (!editIniFile(iniPath, {{"interface", "layout_file", name}}))
        LOG_ERROR("settings: uaro-graphics.ini could not be written");
    return true;
}

void setPerChar(bool on) {  // 3.0.11-beta.288
    State& s = state();
    if (on != s.perChar) LOG_INFO("interface layout: [interface] layout_per_char = %d", on ? 1 : 0);
    s.perChar = on;
    const std::string name = on && inGameWorld() ? readOwnName() : std::string();
    if (name == s.perCharOf || (on && name.empty() && inGameWorld())) return;
    s.perCharOf = name;
    s.read = false;  // read again: the character's own (or the common one)
    if (!name.empty()) LOG_INFO("interface layout: a character's own layout (%s)", layoutPath(s).c_str());
}

static void frameInner(HWND game, double k, int targetW, int targetH) {
    State& s = state();
    s.k = float(k);
    s.targetW = targetW;
    s.targetH = targetH;
    ++s.frameNo;  // the parts placed from now on are the next frame's
    s.shown = false;
    if (!game || k <= 0 || targetW <= 0 || targetH <= 0 || !inGameWorld()) {  // the login, a map's loading
        close(s, "the game world left");
        s.held = false;
        s.drag = s.sizing = s.gripPart = -1;
        block(s, game, false);
        return;
    }
    // the parts' solid parts this frame (3.0.11-beta.77): their blocked rectangles in the picture's pixels
    RECT client{};
    GetClientRect(game, &client);
    for (int i = 0; i < kParts; ++i) {
        RECT r{};
        s.solidKnown[size_t(i)] = client.right > 0 && client.bottom > 0 && shownNow(s, i) &&
                                  uapad::gamewindow::blockerRect(kSolid[i], r);
        if (!s.solidKnown[size_t(i)]) continue;
        RECT lines{};  // the buffs' further columns with them
        if (kSolid[i] == Blocker::Buffs && uapad::gamewindow::blockerRect(Blocker::BuffsLines, lines)) {
            r.left = std::min(r.left, lines.left);
            r.top = std::min(r.top, lines.top);
            r.right = std::max(r.right, lines.right);
            r.bottom = std::max(r.bottom, lines.bottom);
        }
        const int x0 = int(int64_t(r.left) * targetW / client.right);
        const int y0 = int(int64_t(r.top) * targetH / client.bottom);
        const int x1 = int(int64_t(r.right) * targetW / client.right);
        const int y1 = int(int64_t(r.bottom) * targetH / client.bottom);
        s.solid[size_t(i)] = hudlayout::solidIn(hudlayout::Box{x0, y0, x1 - x0, y1 - y0}, s.boxes[size_t(i)], s.k);
    }
    const float scale = uistyle::partScale(k);
    // 3.0.27-beta.14 (idea 11: «заглушки для частей, которых сейчас нет»): a part never on the screen yet, framed at
    // its usual place (or where it was put) and size while arranging - the one dragged placed by follow()
    if (s.on && s.placeholders) readLayout(s);  // the side's layout (read anew when the side changed)
    for (int i = 0; i < kParts; ++i) {
        s.placeholder[size_t(i)] = s.on && s.placeholders && s.seen[size_t(i)] == 0 && !s.off[size_t(i)];
        if (!s.placeholder[size_t(i)] || s.drag == i) continue;
        const hudlayout::Box b =
            hudlayout::placeholderOf(Part(i), scale * s.layout[size_t(i)].size, targetW, floorOf(targetH));
        int x = b.x, y = b.y;
        hudlayout::apply(s.layout[size_t(i)], s.k, targetW, targetH, b.w, b.h, x, y, s.foot);
        s.boxes[size_t(i)] = hudlayout::Box{x, y, b.w, b.h};
    }
    int cx = 0, cy = 0;
    const bool pointer = cursor(s, cx, cy);
    const bool down = buttonHeld();
    // 3.0.11-beta.77: a held press that moved - its part dragged; one let go outside the window - forgotten.
    // 3.0.11-beta.234 (R-G4QKMZ: the buffs' button «то появляется то не появляется» - a quick click let go before this
    // frame while its WM_LBUTTONUP was still on its way lost its press: forgotten here, the release found none to give
    // the part): forgotten only a second after the press with the button up, its release never come
    if (s.held && !down && GetTickCount64() - s.pressAt > 1000) s.held = false;
    // 3.0.11-beta.147 (R-VYV3AG: a click on the hotbar slipped 6 game pixels in 148 ms - the whole bar dragged away):
    // held 0.3 s too; 3.0.11-beta.234: the button still down
    if (s.held && down && pointer && s.heldPart >= 0 &&
        hudlayout::dragStarts(std::hypot(float(cx - s.pressX), float(cy - s.pressY)), s.k,
                              GetTickCount64() - s.pressAt)) {
        s.held = false;
        startDrag(s, s.heldPart, s.pressX, s.pressY, true);
        LOG_INFO("interface layout: %s dragged with the mouse", hudlayout::keyOf(Part(s.drag)));
    }
    if (s.drag >= 0 && s.straight && !down) drop(s, "dragged");  // its release went elsewhere
    if (s.sizing >= 0 && !down) {
        save(s, Part(s.sizing), "sized");
        s.sizing = -1;
    }
    if (s.drag >= 0 && pointer) follow(s, cx, cy);
    if (s.sizing >= 0 && pointer) resize(s, cx, cy);
    // the grip at the corner of the part under the pointer - 3.0.22-beta.40 (the owner over the MCP: the character
    // block's grip over «Навички»): not where a window lies over the pointer, nor (3.0.29-beta.87) over the grip
    s.gripPart = -1;
    s.gripHover = false;
    if (!s.locked && !s.on && s.drag < 0 && s.sizing < 0 && !s.held && pointer && !overPanels(s, cx, cy)) {
        s.corners.clear();
        for (const Part p : kOnTop)
            if (const int i = int(p); shownNow(s, i)) s.corners.push_back({i, solidOf(s, i), gripOf(s, i)});
        s.gripPart = hudlayout::markShown(s.corners, cx, cy, [&](int x, int y) { return overPanels(s, x, y); });
        s.gripHover = s.gripPart >= 0 && inside(gripOf(s, s.gripPart), cx, cy);
    }
    if (s.sizing >= 0) s.gripPart = s.sizing, s.gripHover = true;
    block(s, game, s.on || s.drag >= 0 || s.sizing >= 0);
    if (s.on) {
        s.bar = hudlayout::barLayout(targetW, scale);
        s.barHover = pointer ? hudlayout::barHit(s.bar, float(cx - s.bar.x), float(cy - s.bar.y))
                             : hudlayout::BarPart::None;
        s.hover = s.drag >= 0                                                      ? s.drag
                  : s.barHover == hudlayout::BarPart::None && pointer ? partAt(s, cx, cy, false)
                                                                      : -1;
    } else {
        s.hover = s.drag >= 0 ? s.drag : s.sizing;
    }
    s.shown = true;
}

// 3.0.18-beta.35 (the plan 2026-11-09-uaui-migration, stage 5 - by hand): «Розміщення інтерфейсу»
// in RmlUi's markup, as core hudlayout paints it - each part's frame (gold, brighter pointed at or dragged; a part not
// on the screen now fainter) and its tag, the guides while dragging, the corner's grip and its dots, the bar with
// «Скинути» and «Готово»; the words where core hudlayout places them. The world's shade stays the driver's
static void fillSheet(State& s, uisheet::Content& c) {
    constexpr uint32_t kCard = 0x10141C, kWhite = 0xFFFFFF, kAccent = 0xC9A55B, kAccent2 = 0xE6CB8A;
    const float scale = uistyle::partScale(s.k);
    c.w = float(s.targetW), c.h = float(s.targetH);
    if (s.on && s.gridStep > 0) {  // 3.0.27-beta.14 (idea 11): the grid the parts stand on, under their frames
        const float step = float(s.gridStep) * s.k, thin = float(std::max(1, int(std::lround(s.k))));
        for (float x = step; step >= 4 && x < c.w; x += step)
            c.rect(c.under, panel::Box{std::round(x), 0, thin, c.h}, 0, kWhite, 0.07f);
        for (float y = step; step >= 4 && y < c.h; y += step)
            c.rect(c.under, panel::Box{0, std::round(y), c.w, thin}, 0, kWhite, 0.07f);
    }
    for (int i = 0; i < kParts; ++i) {
        if (!(s.on ? known(s, i) : i == s.hover)) continue;
        const hudlayout::Box b = solidOf(s, i);
        if (b.w <= 0 || b.h <= 0) continue;
        const hudlayout::Look look = i == s.drag    ? hudlayout::Look::Dragged
                                     : i == s.hover ? hudlayout::Look::Hover
                                                    : hudlayout::Look::Idle;
        const int percent = int(std::lround(s.layout[size_t(i)].size * 100));
        std::string name = say(kNames[i]);
        if (!shownNow(s, i)) name += " \xC2\xB7 " + say(settings::Text::HudEditUnseen);
        const std::vector<hudlayout::Words> words = hudlayout::frameWords(b.w, b.h, scale, name, percent);
        const float tag = words.empty() ? 0.0f : float(wordsWidth(utf8Wide(words[0].text), words[0].px, words[0].bold));
        const float sc = std::max(0.5f, scale), edge = std::max(2.0f, 2 * sc);
        const float fill = look == hudlayout::Look::Dragged ? 0.22f : look == hudlayout::Look::Hover ? 0.16f : 0.08f;
        const bool idle = look == hudlayout::Look::Idle;
        c.opacity = shownNow(s, i) ? 1.0f : 0.6f;
        const float x = float(b.x), y = float(b.y);
        c.rect(c.under, panel::Box{x, y, float(b.w), float(b.h)}, 8 * sc, kAccent, fill, idle ? kAccent : kAccent2,
               idle ? 0.75f : 1.0f, edge);
        if (tag > 0)
            c.rect(c.under, panel::Box{x + std::round(4 * sc), y + std::round(3 * sc),
                                       std::min(float(b.w) - std::round(8 * sc), tag + std::round(10 * sc)),
                                       std::min(std::round(22 * sc), float(b.h) - std::round(6 * sc))},
                   6 * sc, kCard, 0.92f);
        c.opacity = 1;
        c.say(words, x, y);
    }
    if (s.drag >= 0) {  // the guides
        const float thin = float(std::max(1, int(std::lround(s.k))));
        if (s.guideX >= 0) c.rect(c.over, panel::Box{float(s.guideX) - thin / 2, 0, thin, c.h}, 0, kAccent2, 0.8f);
        if (s.guideY >= 0) c.rect(c.over, panel::Box{0, float(s.guideY) - thin / 2, c.w, thin}, 0, kAccent2, 0.8f);
    }
    if (s.gripPart >= 0) {  // the corner's grip: ⋰
        const hudlayout::Box g = gripOf(s, s.gripPart);
        const float f = float(g.w), x = float(g.x), y = float(g.y), sc = std::max(0.5f, float(s.k));
        c.rect(c.over, panel::Box{x, y, f, f}, f / 4, kCard, s.gripHover ? 0.95f : 0.8f, kAccent2,
               s.gripHover ? 1.0f : 0.7f, std::max(1.0f, sc));
        const float r = std::max(0.8f, 1.1f * sc);
        for (int row = 0; row < 3; ++row)
            for (int col = 2 - row; col < 3; ++col) {
                const float cx = x + f * (0.3f + 0.2f * float(col)), cy = y + f * (0.3f + 0.2f * float(row));
                c.rect(c.over, panel::Box{cx - r, cy - r, 2 * r, 2 * r}, r, kAccent2, s.gripHover ? 1.0f : 0.8f);
            }
    }
    if (s.on) {  // the bar
        const hudlayout::Bar& b = s.bar;
        const float sc = b.s, edge = std::max(1.0f, sc), x = float(b.x), y = float(b.y);
        const auto moved = [&](const panel::Box& in) { return panel::Box{in.x + x, in.y + y, in.w, in.h}; };
        c.rect(c.over, panel::Box{x, y, float(b.w), float(b.h)}, 12 * sc, kCard, 0.94f, kAccent, 0.55f, edge);
        c.rect(c.over, moved(b.reset), 8 * sc, kWhite, s.barHover == hudlayout::BarPart::Reset ? 0.16f : 0.08f, kWhite,
               0.22f, edge);
        c.rect(c.over, moved(b.done), 8 * sc, s.barHover == hudlayout::BarPart::Done ? kAccent2 : kAccent, 1.0f);
        // 3.0.27-beta.14 (idea 11): the controller's own layout said in the title while it is the one arranged
        const hudlayout::BarTexts t{say(s.padSide ? settings::Text::HudEditTitlePad : settings::Text::HudEditTitle),
                                    say(settings::Text::HudEditHint),
                                    say(settings::Text::HudEditReset), say(settings::Text::HudEditDone)};
        c.say(hudlayout::barWords(b, t), x, y);
    }
}

void frame(HWND game, double k, int targetW, int targetH) {
    frameInner(game, k, targetW, targetH);
    State& s = state();
    const bool busy = s.on || s.hover >= 0 || s.gripPart >= 0 || s.drag >= 0 || s.sizing >= 0;  // .46: else none
    s.sheet.top = true;  // 3.0.18-beta.69: over the game's own windows, as its picture was
    s.sheet.frame("hud edit", s.shown && s.k > 0 && busy, true, 0, 0, ++s.sheetGen,
                  [&](uisheet::Content& c) { fillSheet(s, c); });
}

void draw(FrameRecord& record, gpu::Renderer& renderer) {
    (void)renderer;
    State& s = state();
    if (!s.shown || s.k <= 0) return;
    if (s.on) {  // the world dimmed under the interface
        const size_t world = record.firstInterface();
        const size_t before = record.commands().size();
        drawShade(record, 0, 0, s.targetW, s.targetH, s.k, 0.35f);
        const size_t added = record.commands().size() - before;
        if (added) record.moveLastBefore(added, world);
    }
    // the rest uaUI's (.158: the old edition's pictures - frames, guides, grip, bar - gone)
}

bool mouse(HWND, UINT m, WPARAM wp, LPARAM, LRESULT& result) {
    State& s = state();
    if (!s.on) return false;
    const bool button = mouseButton(m);
    if (!button && m != WM_MOUSEWHEEL) return false;
    result = 0;
    int cx = 0, cy = 0;
    if (!cursor(s, cx, cy)) return true;
    const hudlayout::BarPart bar = hudlayout::barHit(s.bar, float(cx - s.bar.x), float(cy - s.bar.y));
    const int part = bar == hudlayout::BarPart::None ? partAt(s, cx, cy, false) : -1;
    if (m == WM_LBUTTONDOWN || m == WM_LBUTTONDBLCLK) {
        if (bar == hudlayout::BarPart::Done) {
            close(s, "«Готово»");
        } else if (bar == hudlayout::BarPart::Reset) {
            for (int i = 0; i < kParts; ++i)
                if (s.layout[size_t(i)].moved || std::fabs(s.layout[size_t(i)].size - 1) > 1e-3f) {
                    s.layout[size_t(i)] = hudlayout::Place{};
                    touch(s, Part(i));
                }
            save(s, Part::kCount, "all the parts back in their own places");
        } else if (part >= 0) {
            startDrag(s, part, cx, cy, false);
        }
    } else if (m == WM_LBUTTONUP && s.drag >= 0) {
        drop(s, "moved");
    } else if (m == WM_RBUTTONDOWN && part >= 0) {
        s.layout[size_t(part)] = hudlayout::Place{};
        touch(s, Part(part));
        save(s, Part(part), "back");
    } else if (m == WM_MOUSEWHEEL && part >= 0) {
        hudlayout::Place& p = s.layout[size_t(part)];
        const float size = hudlayout::stepped(p.size, GET_WHEEL_DELTA_WPARAM(wp) > 0 ? 1 : -1);
        if (std::fabs(size - p.size) > 1e-4f) {
            p.size = size;
            touch(s, Part(part));
            save(s, Part(part), "sized");
        }
    }
    return true;
}

Gate gate(HWND game, UINT m, WPARAM wp, LPARAM lp) {
    State& s = state();
    if (s.on) return Gate::Pass;  // framed: mouse() has all of it
    if (m == WM_LBUTTONUP) {
        if (s.drag >= 0 && s.straight) {
            drop(s, "dragged");
            return Gate::Take;
        }
        if (s.sizing >= 0) {
            save(s, Part(s.sizing), "sized");
            s.sizing = -1;
            return Gate::Take;
        }
        if (s.held) {
            s.held = false;
            return Gate::PressFirst;
        }
        return Gate::Pass;
    }
    if ((m != WM_LBUTTONDOWN && m != WM_LBUTTONDBLCLK) || s.locked || s.k <= 0 || s.drag >= 0) return Gate::Pass;
    int x = 0, y = 0;
    if (!toTarget(s, game, lp, x, y)) return Gate::Pass;
    // 3.0.27-beta.86 (F211): what lies over the parts has the press - a window of ours (its head, its corner or its
    // scroll bar pulled over the chat pulled the chat: six windows were known here, of forty) or one of the game's own
    if (overPanels(s, x, y) || gamepress::pressOver(m)) return Gate::Pass;
    if (s.gripPart >= 0 && inside(gripOf(s, s.gripPart), x, y)) {  // the grip: the part's size
        const int i = s.gripPart;
        if (m == WM_LBUTTONDBLCLK) {  // twice: its own place and size
            s.layout[size_t(i)] = hudlayout::Place{};
            touch(s, Part(i));
            save(s, Part(i), "back (the grip twice)");
            return Gate::Take;
        }
        const hudlayout::Box& picture = s.boxes[size_t(i)];
        s.sizing = i;
        s.sizeFrom = s.layout[size_t(i)].size;
        s.topX = picture.x;
        s.topY = picture.y;
        s.picW = picture.w;
        s.picH = picture.h;
        s.reachFrom = std::hypot(float(x - s.topX), float(y - s.topY));
        return Gate::Take;
    }
    if (hotbarwin::ownsPress(game, lp)) return Gate::Pass;  // 3.0.11-beta.147: a cell's icon - lifted by the hotbar
    if (chatwin::ownsPress(game, lp)) return Gate::Pass;    // 3.0.11-beta.241: the chat's corner - its size
    const int part = partAt(s, x, y, true);
    if (part < 0) return Gate::Pass;
    s.held = true;
    s.pressAt = GetTickCount64();
    s.heldPart = part;
    s.heldM = m;
    s.heldWp = wp;
    s.heldLp = lp;
    s.pressX = x;
    s.pressY = y;
    return Gate::Take;
}

void heldPress(UINT& m, WPARAM& wp, LPARAM& lp) {
    const State& s = state();
    m = s.heldM;
    wp = s.heldWp;
    lp = s.heldLp;
}

bool key(UINT m, WPARAM wp, LPARAM lp) {
    State& s = state();
    if (m != WM_KEYDOWN || (lp & (LPARAM(1) << 30))) return s.on && m == WM_KEYUP && wp == VK_ESCAPE;
    if (wp == 'L' && GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_SHIFT) < 0) {
        if (s.on) close(s, "Ctrl+Shift+L");
        else open(nullptr, "Ctrl+Shift+L");
        return true;
    }
    if (s.on && wp == VK_ESCAPE) {
        close(s, "Esc");
        return true;
    }
    return false;
}

}  // namespace uagfx::win::hudedit
