#pragma once
#include <vector>

#include "core/window_panel.hpp"

namespace uagfx::padnav {

// 3.0.18-beta.60 (docs/superpowers/plans/2026-11-10-uaui-possibilities.md, stage 4: «геймпад во всех окнах»): a
// window's clickable boxes walked by the D-pad - the next one the way pressed; none ahead: stays.
// 3.0.27-beta.86 (F209): up and down the nearest by its distance along the way plus twice the gap across it, left and
// right what stands in the same line first. Till then the distance of the middles, not the gap: from a narrow tab the
// walk went past the wide rows under it to a button
enum class Dir { Up, Down, Left, Right };
int next(const std::vector<panel::Box>& targets, int from, Dir d);
// The one to start at: the top left (the first by rows, then columns); -1 none
int first(const std::vector<panel::Box>& targets);

// 3.0.27-beta.86 (F209): a box in a list that scrolls - which list (0 none; one that fits whole is a list too) and
// whether the box's middle is in the list's sight. One out of sight is reached only from inside its own list, which
// then scrolls to it (uikit/in_sight); from elsewhere it is not there - its place is another control's.
// 3.0.27-beta.87 (F213): up and down go over the list's own rows before they leave it, and pass no line of it by -
// «Settings»' switches at the right edge were skipped for a button of the window's foot that stood more nearly under
struct Target {
    panel::Box box;
    int list = 0;
    bool seen = true;
    const void* what = nullptr;  // the element it is (only told from others by it), null - a picture's box
    bool cross = false;          // the one that closes the window: the walk does not begin on it
};
int next(const std::vector<Target>& targets, int from, Dir d);
// The top left one in sight, the cross only when there is nothing else
int first(const std::vector<Target>& targets);
// The one the walk stands on after the window's content changed (a switch pressed: its row has a way back now): the
// same element wherever it stands, one gone - the nearest to its place; -1 none
int kept(const std::vector<Target>& was, int focus, const std::vector<Target>& now);

}  // namespace uagfx::padnav
