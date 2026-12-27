#include "core/pad_nav.hpp"

#include <algorithm>
#include <cmath>

namespace uagfx::padnav {

int first(const std::vector<panel::Box>& targets) {
    int best = -1;
    for (int i = 0; i < int(targets.size()); ++i) {
        const panel::Box& b = targets[size_t(i)];
        if (best < 0) {
            best = i;
            continue;
        }
        const panel::Box& o = targets[size_t(best)];
        if (b.y + b.h / 2 < o.y - 1 || (std::fabs(b.y - o.y) <= 1 && b.x < o.x)) best = i;
    }
    return best;
}

int next(const std::vector<panel::Box>& targets, int from, Dir d) {
    if (from < 0 || from >= int(targets.size())) return first(targets);
    const panel::Box& a = targets[size_t(from)];
    const float ax = a.x + a.w / 2, ay = a.y + a.h / 2;
    int best = from;
    float bestScore = 0;
    for (int i = 0; i < int(targets.size()); ++i) {
        if (i == from) continue;
        const panel::Box& b = targets[size_t(i)];
        const float bx = b.x + b.w / 2, by = b.y + b.h / 2;
        const bool level = d == Dir::Left || d == Dir::Right;
        float along = 0;
        switch (d) {
            case Dir::Up: along = a.y - (b.y + b.h); break;
            case Dir::Down: along = b.y - (a.y + a.h); break;
            case Dir::Left: along = a.x - (b.x + b.w); break;
            case Dir::Right: along = b.x - (a.x + a.w); break;
        }
        // aside: the gap between the two (below nought: one's side overlaps the other's)
        const float gap = level ? std::max(b.y - (a.y + a.h), a.y - (b.y + b.h))
                                : std::max(b.x - (a.x + a.w), a.x - (b.x + b.w));
        // ahead: its near edge past (or touching) ours, a little of an overlap allowed. One that lies over ours along
        // the way is beside us - but for one inside the other (a row's own button), by their middles
        const float little = std::max(1.0f, (level ? std::min(a.w, b.w) : std::min(a.h, b.h)) / 4);
        if (along < -little) {
            along = d == Dir::Up ? ay - by : d == Dir::Down ? by - ay : d == Dir::Left ? ax - bx : bx - ax;
            if (gap >= 0 || along <= little) continue;
        }
        // to the side: what stands in our own line, however far; up and down: the next line, a little aside or not.
        // The middles only tell apart those the way leads to alike
        const float score =
            along + (level ? 100 : 2) * std::max(gap, 0.0f) + 0.01f * std::fabs(level ? by - ay : bx - ax);
        if (best == from || score < bestScore) best = i, bestScore = score;
    }
    return best;
}

namespace {

// Whole between the two, one of them over the other
bool between(const panel::Box& a, const panel::Box& b, const panel::Box& c) {
    const panel::Box &top = a.y < c.y ? a : c, &low = a.y < c.y ? c : a;
    return b.y >= top.y + top.h - 1 && b.y + b.h <= low.y + 1;
}

}  // namespace

int first(const std::vector<Target>& targets) {
    std::vector<panel::Box> boxes;
    std::vector<int> numbers;
    for (int pass = 0; pass < 3 && boxes.empty(); ++pass)  // those in sight; none: any but the cross; none: the cross
        for (int i = 0; i < int(targets.size()); ++i) {
            const Target& t = targets[size_t(i)];
            if (pass == 2 || (!t.cross && (pass == 1 || t.seen))) boxes.push_back(t.box), numbers.push_back(i);
        }
    const int at = first(boxes);
    return at < 0 ? -1 : numbers[size_t(at)];
}

int next(const std::vector<Target>& targets, int from, Dir d) {
    if (from < 0 || from >= int(targets.size())) return first(targets);
    const int own = targets[size_t(from)].list;
    const bool level = d == Dir::Left || d == Dir::Right;
    // among those of one list alone (0 - of all), at most as far as `till` (-1 no limit)
    const auto among = [&](int list, int till) {
        std::vector<panel::Box> boxes;
        std::vector<int> numbers;
        int here = 0;
        for (int i = 0; i < int(targets.size()); ++i) {
            const Target& t = targets[size_t(i)];
            if (i == from) {
                here = int(boxes.size());
            } else {
                if (!t.seen && (own == 0 || t.list != own)) continue;
                if (list != 0 && t.list != list) continue;
                if (till >= 0 && !between(targets[size_t(from)].box, t.box, targets[size_t(till)].box)) continue;
            }
            boxes.push_back(t.box), numbers.push_back(i);
        }
        return numbers[size_t(next(boxes, here, d))];
    };
    int at = own != 0 && !level ? among(own, -1) : from;
    if (at == from) at = among(0, -1);
    // up and down no line of a list is passed by: one that lies whole between is the next, however far aside
    for (size_t i = 0; i < targets.size() && !level && at != from && targets[size_t(at)].list != 0; ++i) {
        const int nearer = among(targets[size_t(at)].list, at);
        if (nearer == from) break;
        at = nearer;
    }
    return at;
}

int kept(const std::vector<Target>& was, int focus, const std::vector<Target>& now) {
    if (focus < 0 || focus >= int(was.size())) return -1;
    const Target& stood = was[size_t(focus)];
    int nearest = -1;
    float least = 0;
    for (int i = 0; i < int(now.size()); ++i) {
        const Target& t = now[size_t(i)];
        if (stood.what && t.what == stood.what) return i;
        if (!t.seen) continue;
        const float dx = t.box.x + t.box.w / 2 - stood.box.x - stood.box.w / 2;
        const float dy = t.box.y + t.box.h / 2 - stood.box.y - stood.box.h / 2;
        const float away = dx * dx + dy * dy;
        if (nearest < 0 || away < least) nearest = i, least = away;
    }
    return nearest;
}

}  // namespace uagfx::padnav
