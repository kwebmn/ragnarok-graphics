#include "core/window_stack.hpp"

#include <algorithm>
#include <cstdint>

namespace uagfx::winstack {

void Stack::see(Win w, bool shown) {
    const auto it = std::find(order_.begin(), order_.end(), w);
    if (shown && it == order_.end())
        order_.push_back(w);
    else if (!shown && it != order_.end())
        order_.erase(it);
}

void Stack::raise(Win w) {
    const auto it = std::find(order_.begin(), order_.end(), w);
    if (it == order_.end()) return;
    order_.erase(it);
    order_.push_back(w);
}

std::optional<Win> Stack::top() const {
    if (order_.empty()) return std::nullopt;
    return order_.back();
}

std::vector<Win> Stack::topDown() const { return std::vector<Win>(order_.rbegin(), order_.rend()); }

std::vector<Win> Stack::above(Win w) const {
    const std::vector<Win> all = topDown();
    const auto it = std::find(all.begin(), all.end(), w);
    return it == all.end() ? std::vector<Win>() : std::vector<Win>(all.begin(), it);
}

bool Stack::marked(Win w) const { return order_.size() >= 2 && order_.back() == w; }

namespace {

int64_t shared(const Box& a, const Box& b) {
    const int64_t w = std::min(a.x + a.w, b.x + b.w) - std::max(a.x, b.x);
    const int64_t h = std::min(a.y + a.h, b.y + b.h) - std::max(a.y, b.y);
    return w > 0 && h > 0 ? w * h : 0;
}

bool crowded(const Box& b, const std::vector<Box>& open) {
    for (const Box& o : open)
        if (shared(b, o) * 100 > int64_t(b.w) * int64_t(b.h) * 15) return true;
    return false;
}

Box inside(Box b, int screenW, int screenH) {
    b.x = std::clamp(b.x, 0, std::max(0, screenW - b.w));
    b.y = std::clamp(b.y, 0, std::max(0, screenH - b.h));
    return b;
}

}  // namespace

Box place(Box wanted, const std::vector<Box>& open, int screenW, int screenH, int gap, int step) {
    wanted = inside(wanted, screenW, screenH);
    if (!crowded(wanted, open)) return wanted;
    const Box* most = nullptr;
    for (const Box& o : open)
        if (!most || shared(wanted, o) > shared(wanted, *most)) most = &o;
    const Box o = *most;
    const int y = std::clamp(o.y, 0, std::max(0, screenH - wanted.h));
    const Box right{o.x + o.w + gap, y, wanted.w, wanted.h};
    if (right.x + right.w <= screenW && !crowded(right, open)) return right;
    const Box left{o.x - gap - wanted.w, y, wanted.w, wanted.h};
    if (left.x >= 0 && !crowded(left, open)) return left;
    return inside(Box{o.x + step, o.y + step, wanted.w, wanted.h}, screenW, screenH);
}

Side dockSide(Box bag, Box gear, int screenW) {
    const int left = gear.w - bag.x, right = bag.x + bag.w + gear.w - screenW;  // how far the bag has to give way
    if (left <= 0) return Side::Left;
    if (right <= 0) return Side::Right;
    return left <= right || bag.w + gear.w > screenW ? Side::Left : Side::Right;
}

Side opposite(Side s) { return s == Side::Left ? Side::Right : Side::Left; }

Pair docked(Box leader, Box follower, Side side, int screenW, int screenH) {
    if (const int most = screenW - leader.w - follower.w; most >= 0) {  // the screen holds the two: whole on it
        const int before = side == Side::Left ? follower.w : 0;
        leader.x = std::clamp(leader.x, before, before + most);
    }
    follower.x = side == Side::Left ? leader.x - follower.w : leader.x + leader.w;
    follower.y = leader.y;
    return Pair{leader, inside(follower, screenW, screenH)};
}

bool covers(const std::vector<Box>& open, int x, int y) {
    for (const Box& b : open)
        if (x >= b.x && y >= b.y && x < b.x + b.w && y < b.y + b.h) return true;
    return false;
}

std::optional<Win> roundNext(const std::vector<Win>& shownTopDown) {
    if (shownTopDown.size() < 2) return std::nullopt;
    return shownTopDown.back();
}

}  // namespace uagfx::winstack
