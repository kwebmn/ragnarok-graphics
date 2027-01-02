#include "core/window_stack.hpp"

#include <algorithm>
#include <cstdint>
#include <utility>

namespace uagfx::winstack {

namespace {

bool has(const std::vector<Win>& order, Win w) { return std::find(order.begin(), order.end(), w) != order.end(); }

void toTop(std::vector<Win>& order, Win w) {
    order.erase(std::remove(order.begin(), order.end(), w), order.end());
    order.push_back(w);
}

}  // namespace

void Stack::see(Win w, bool shown, bool back) {
    if (shown == has(order_, w)) return;
    if (!shown) {
        order_.erase(std::find(order_.begin(), order_.end(), w));
        return;
    }
    if (!back) toTop(all_, w);
    else if (!has(all_, w)) all_.insert(all_.begin(), w);
    std::vector<Win> now;
    for (const Win o : all_)
        if (o == w || has(order_, o)) now.push_back(o);
    order_ = std::move(now);
}

void Stack::raise(Win w) {
    if (!has(order_, w)) return;
    toTop(order_, w), toTop(all_, w);
}

void MapChange::frame(bool starting, uint64_t nowMs) {
    starting_ = starting;
    if (starting) frames_ = 0, ended_ = nowMs;
    else if (frames_ < kFrames) ++frames_;
    else if (nowMs - ended_ > kMs) gone_ = {};
}

bool MapChange::back(Win w, bool shown) {
    bool &was = shown_[size_t(w)], &gone = gone_[size_t(w)];
    const bool its = shown && gone;
    gone = !shown && (gone || (was && starting_));
    was = shown;
    return its;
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
    const Box right = inside(Box{o.x + o.w + gap, y, wanted.w, wanted.h}, screenW, screenH);
    if (!crowded(right, open)) return right;
    const Box left = inside(Box{o.x - gap - wanted.w, y, wanted.w, wanted.h}, screenW, screenH);
    if (!crowded(left, open)) return left;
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

std::vector<Docking::Move> Docking::frame(const Now& now, int screenW, int screenH) {
    std::vector<Move> moves;
    const auto move = [&moves](Win w, Box& from, const Box& to, bool keep) {
        if (keep || to.x != from.x || to.y != from.y) moves.push_back({w, to.x, to.y, keep});
        from = to;
    };
    std::optional<Box> bag = now.bag, beside = now.beside;
    if (!bag) home_.reset();
    if (!bag || !beside || now.partner != partner_) {  // another beside it is docked anew when it opens
        on_ = unsaved_ = false;
        partner_ = now.partner;
        if (home_) move(Win::Items, *bag, Box{home_->x, home_->y, bag->w, bag->h}, false);
        home_.reset();
    }
    if (!bag || !beside) return moves;
    if (now.opened && !on_) {
        on_ = true;
        side_ = dockSide(*bag, *beside, screenW);
    }
    if (!on_) return moves;
    const bool dragged = now.bagDragged || now.besideDragged;
    if (dragged) home_.reset();  // where the player puts them they stay
    if (dragged && now.apart) {
        on_ = unsaved_ = false;
        return moves;
    }
    Pair to;
    if ((now.besideDragged || now.besideSized) && !now.bagDragged) {
        to = docked(*beside, *bag, opposite(side_), screenW, screenH);
        std::swap(to.leader, to.follower);
    } else {
        to = docked(*bag, *beside, side_, screenW, screenH);
    }
    const bool keep = !dragged && unsaved_;  // the drag over
    if (!dragged && !keep && !home_ && (to.leader.x != bag->x || to.leader.y != bag->y)) home_ = bag;
    unsaved_ = dragged;
    move(Win::Items, *bag, to.leader, keep);
    move(now.partner, *beside, to.follower, keep);
    return moves;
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
