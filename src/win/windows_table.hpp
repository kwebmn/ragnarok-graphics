#pragma once
#include <windows.h>

#include <array>
#include <cstdint>

#include "core/window_sizes.hpp"
#include "core/window_stack.hpp"
#include "pad/win/game_window.hpp"

namespace uagfx {
class FrameRecord;
}
namespace uagfx::gpu {
class Renderer;
}

// 3.0.29-beta.50 (the audit, task 15): what the windows' stack (win/window_stack) and the game's draw of its windows
// (win/windows_draw) ask of each of the driver's windows - one row a window in place of eleven lists of all of them.
// A new window: its name in winstack::Win, its row here.
namespace uagfx::win::windowstable {

// What its bottom right corner pulls; Ctrl and the wheel scale any but `No`
enum class Corner { No, Scale, Cells, Rows };  // Cells: whole cells of its grid; Rows: whole rows of its list

struct Row {
    winstack::Win win;
    const char* name;  // in the log and for the MCP
    uapad::gamewindow::Blocker blocker;
    bool (*shown)();
    bool (*box)(int& x, int& y, int& w, int& h);  // the target's pixels; false: not laid out
    void (*draw)(FrameRecord& record, gpu::Renderer& renderer);
    bool (*mouse)(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result);
    void (*hide)() = nullptr;  // before the game draws: its own window this one stands for out of sight
    bool (*key)(UINT m, WPARAM wp, LPARAM lp) = nullptr;  // the keys of its own
    bool (*close)() = nullptr;  // Esc on the top one, as its ✕; none: an Esc of its own, or no closing it
    bool (*drop)(int x, int y, uint32_t drag) = nullptr;  // the game's drag let go at its x, y; false: not taken
    void (*moveTo)(int x, int y, bool keep) = nullptr;  // none: it stands where it opens
    bool (*moving)() = nullptr;                         // its title dragged now (those that dock to «Речі»)
    const char* size = nullptr;                         // its line in uaro-graphics\window-sizes.txt
    Corner corner = Corner::No;
    int rows = 0, least = 0;  // Corner::Rows: how many till it is pulled, the fewest

    constexpr Row hides(void (*h)()) const { return with([&](Row& r) { r.hide = h; }); }
    constexpr Row clicks(bool (*m)(HWND, UINT, WPARAM, LPARAM, LRESULT&)) const {
        return with([&](Row& r) { r.mouse = m; });
    }
    constexpr Row keys(bool (*k)(UINT, WPARAM, LPARAM)) const { return with([&](Row& r) { r.key = k; }); }
    constexpr Row closes(bool (*c)()) const { return with([&](Row& r) { r.close = c; }); }
    constexpr Row takes(bool (*d)(int, int, uint32_t)) const { return with([&](Row& r) { r.drop = d; }); }
    constexpr Row moves(void (*to)(int, int, bool), bool (*now)() = nullptr) const {
        return with([&](Row& r) { r.moveTo = to, r.moving = now; });
    }
    constexpr Row sized(const char* line, Corner c = Corner::Scale, int listRows = 0,
                        int fewest = windowsizes::kLeastListRows) const {
        return with([&](Row& r) { r.size = line, r.corner = c, r.rows = listRows, r.least = fewest; });
    }

private:
    template <class Change>
    constexpr Row with(const Change& change) const {
        Row r = *this;
        change(r);
        return r;
    }
};

const std::array<Row, size_t(winstack::kWins)>& all();  // in winstack::Win's order
inline const Row& of(winstack::Win w) { return all()[size_t(w)]; }
const Row* of(uapad::gamewindow::Blocker b);  // the window the game's mouse is kept from there; null: no window's

}  // namespace uagfx::win::windowstable
