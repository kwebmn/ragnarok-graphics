#include "core/skill_window.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "core/hash64.hpp"
#include "core/settings/strings.hpp"
#include "core/skill_plan.hpp"

namespace uagfx::skillwin {
namespace {

// At scale 1, as the styles have them (ui_theme_css `.skl`): a row of the list, the tree's view
constexpr float kRow = 46, kViewW = 676, kViewH = kRows * kRow - 10;
constexpr float kNotch = 60, kEdge = 12, kLeastThumb = 0.05f;  // ... of its track
constexpr int kNotchRows = 3;
const std::string kDot = " \xC2\xB7 ";

std::string fill(const std::string& form, const std::string& v) { return settings::fmt(form, {v}); }

int countOf(const Data& d, int tab) {
    const Tab* t = tabOf(d, tab);
    return t ? int(t->skills.size()) : 0;
}

int lastFirst(const Data& d, const Layout& L) { return std::max(0, countOf(d, L.tab) - L.shown); }

const panel::Box* nodeOf(const Layout& L, int index) {
    for (const skilltreeview::Node& n : L.plan.nodes)
        if (n.index == index) return &n.box;
    return nullptr;
}

}  // namespace

const Tab* tabOf(const Data& d, int tab) {
    return d.tabs.empty() ? nullptr : &d.tabs[size_t(std::clamp(tab, 0, int(d.tabs.size()) - 1))];
}

const Skill* skillAt(const Data& d, int tab, int index) {
    return index >= 0 && index < countOf(d, tab) ? &tabOf(d, tab)->skills[size_t(index)] : nullptr;
}

bool canRaise(const Skill& k, int points) {
    return points > 0 && k.up && k.lock == Lock::None && (k.most <= 0 || k.level < k.most);
}

bool plusOn(const Data& d, const Skill& k, bool plan) {
    return plan ? skillplan::canPlan(d, k) : canRaise(k, d.points);
}

bool usable(const Skill& k) { return k.level > 0 && k.type != 0; }

std::string info(const Skill& k, const Texts& t) {
    switch (k.lock) {
        case Lock::Quest: return t.quest;
        case Lock::Wedding: return t.wedding;
        case Lock::SoulLink: return t.soulLink;
        case Lock::Earlier: return fill(t.earlier, k.lockJob);
        case Lock::NextJob: return t.afterChange;
        case Lock::Needs:
        case Lock::None: break;
    }
    if (k.level <= 0 || k.lock == Lock::Needs) return k.needs.empty() ? t.unlearned : fill(t.needs, k.needs);
    if (k.type == 0) return t.passive;
    std::string line = (k.type & 32) ? t.trap : (k.type & 16) ? t.ally : (k.type & 2) ? t.ground
                       : (k.type & 4) ? t.self : t.enemy;
    if (k.sp > 0) line += kDot + fill(t.sp, std::to_string(k.sp));
    if (k.range > 1) line += kDot + fill(t.range, std::to_string(k.range));
    return line;
}

std::string levelText(const Skill& k) {
    const int level = skillplan::extra(k) > 0 ? k.target : k.level;
    return std::to_string(level) + (k.most > 0 ? "/" + std::to_string(k.most) : "");
}

std::string pointsText(const Data& d, const Texts& t) { return fill(t.points, std::to_string(skillplan::left(d))); }

std::string plannedText(const Data& d, const Texts& t) {
    const int cost = skillplan::cost(d);
    return cost > 0 ? fill(t.planned, std::to_string(cost)) : std::string();
}

std::vector<const Skill*> opens(const Data& d, int id) {
    std::vector<const Skill*> out;
    for (const Tab& tab : d.tabs)
        for (const Skill& k : tab.skills)
            for (const auto& [need, level] : k.req)
                if (need == id && out.size() < 5) out.push_back(&k);
    return out;
}

std::vector<std::string> cardFacts(const Data& d, const Texts& t, int skill) {
    const Skill* k = skilltreeview::find(d, skill);
    if (!k) return {};
    std::vector<std::string> out{
        settings::fmt(t.levelOf, {std::to_string(k->level), std::to_string(std::max(k->most, k->level))})};
    if (!k->req.empty()) out.push_back(t.needsHead + ":");
    for (const auto& [need, want] : k->req) {
        const Skill* r = skilltreeview::find(d, need);
        const int have = r ? r->level : 0;
        const std::string name = (r ? r->name : "#" + std::to_string(need)) + " " + std::to_string(want);
        out.push_back(have >= want ? name + " \xE2\x9C\x93"
                                   : name + " (" + std::to_string(have) + "/" + std::to_string(want) + ")");
    }
    std::string after;
    for (const Skill* o : opens(d, skill)) after += (after.empty() ? "" : ", ") + o->name;
    if (!after.empty()) out.push_back(t.unlocks + ": " + after);
    std::string sp;
    for (size_t i = 0; i < k->spLevels.size(); ++i)
        sp += (i ? kDot : " ") + std::to_string(i + 1) + ": " + std::to_string(k->spLevels[i]);
    if (!sp.empty()) out.push_back(t.spByLevel + ":" + sp);
    return out;
}

uint64_t keyOf(const Data& d) {
    const auto& [tabs, points, notice] = d;
    Key64 key;
    for (const Tab& tab : tabs) {
        const auto& [name, skills, choices, chosen] = tab;
        for (const std::string& c : choices) key.add(c);
        for (const Skill& k : skills) {
            // what a skill needs, its SP and its description go with its id and its names
            const auto& [id, words, aegis, needs, type, level, most, use, sp, range, up, lock, lockJob, req, target,
                         spLevels, desc, icon, sent] = k;
            key.all(id, words, aegis, needs, type, level, most, use, sp, range, up, lock, lockJob, target, icon,
                    sent, req.size(), spLevels.size(), desc.size());
        }
        key.all(name, skills.size(), choices.size(), chosen);
    }
    return key.all(tabs.size(), points, notice).value();
}

uint64_t keyOf(const Show& sh) {
    const auto& [rows, tab, scroll, hover, focus, pad, sony, keys, tree, treeX, treeY, plan, applying] = sh;
    return Key64().all(rows, tab, scroll, hover.part, hover.index, focus, pad, sony, keys, tree, treeX, treeY, plan,
                       applying).value();
}

int litOf(const Show& sh) {
    const Part p = sh.hover.part;
    return p == Part::Row || p == Part::Plus || p == Part::Minus ? sh.hover.index : sh.focus;
}

std::vector<PadHint> padHints(const Data& d, const Show& sh, const Texts& t) {
    using padglyph::Button;
    std::vector<PadHint> out;
    const Skill* k = skillAt(d, sh.tab, sh.focus);
    const bool uses = k && usable(*k) && !sh.plan;  // in the plan its own buttons alone: «Apply» is there too
    if (uses) out.push_back({Button::A, &t.use});
    if (k && plusOn(d, *k, sh.plan)) out.push_back({Button::Y, &t.raise});
    if (k && sh.plan && skillplan::extra(*k) > 0) out.push_back({Button::X, &t.lower});
    if (uses) out.push_back({Button::X, &t.assign});
    if (sh.plan && skillplan::cost(d) > 0) out.push_back({Button::Start, sh.applying ? &t.applying : &t.apply});
    out.push_back({Button::B, &t.close});
    return out;
}

int listRows(const Data& d, int most) {
    size_t tall = 0;
    for (const Tab& tab : d.tabs) tall = std::max(tall, tab.skills.size());
    return std::clamp(int(tall), kLeastRows, std::max(kLeastRows, most));
}

int iconSide(float scale) { return int(std::lround(32 * scale)); }

float rowStep(float scale) { return kRow * (scale > 0 ? scale : 1.0f); }

Layout layout(float scale, const Data& d, const Show& sh) {
    Layout L;
    const float s = L.s = scale > 0 ? scale : 1.0f;
    const Tab* tab = tabOf(d, sh.tab);
    L.tab = tab ? int(tab - d.tabs.data()) : 0;
    L.tree = sh.tree;
    L.shown = sh.tree ? kRows : listRows(d, sh.rows);
    if (!sh.tree) {
        L.first = std::clamp(sh.scroll, 0, lastFirst(d, L));
        return L;
    }
    L.view = {0, 0, kViewW * s, kViewH * s};
    L.plan = skilltreeview::arrange(d, L.tab, s);
    L.maxX = std::max(0.0f, L.plan.w - L.view.w);
    L.maxY = std::max(0.0f, L.plan.h - L.view.h);
    L.scrollX = std::clamp(sh.treeX * s, 0.0f, L.maxX);
    L.scrollY = std::clamp(sh.treeY * s, 0.0f, L.maxY);
    return L;
}

Hit hitTest(const Layout& L, float x, float y) {
    if (!L.glass.contains(x, y)) return {};
    const std::pair<const panel::Box*, Part> kButtons[] = {
        {&L.close, Part::Close}, {&L.planButton, Part::Plan},   {&L.apply, Part::Apply},
        {&L.reset, Part::Reset}, {&L.viewList, Part::ViewList}, {&L.viewTree, Part::ViewTree}};
    for (const auto& [box, part] : kButtons)
        if (box->contains(x, y)) return {part, -1};
    for (size_t i = 0; i < L.tabs.size(); ++i)
        if (L.tabs[i].contains(x, y)) return {Part::Tab, int(i)};
    for (size_t i = 0; i < L.choices.size(); ++i)
        if (L.choices[i].contains(x, y)) return {Part::Choice, int(i)};
    const float wide = 4 * L.s;  // a scroll bar is a little wider to take
    const auto near = [&](const panel::Box& b) {
        return b.w > 0 && panel::Box{b.x - wide, b.y - wide, b.w + 2 * wide, b.h + 2 * wide}.contains(x, y);
    };
    if (near(L.scroll)) return {Part::BarV, -1};
    if (near(L.scrollH)) return {Part::BarH, -1};
    const Hit ground{y < L.title.y + L.title.h ? Part::Title : Part::Body, -1};
    if (L.tree && !L.view.contains(x, y)) return ground;  // a node past its view is not there
    for (const Cell& c : L.cells) {  // the small parts first: a node's stand out of it
        const std::pair<const panel::Box*, Part> kParts[] = {
            {&c.plus, Part::Plus}, {&c.minus, Part::Minus}, {&c.less, Part::Less}, {&c.more, Part::More}};
        for (const auto& [box, part] : kParts)
            if (box->contains(x, y)) return {part, c.index};
    }
    for (const Cell& c : L.cells)
        if (c.box.contains(x, y)) return {Part::Row, c.index};
    return L.tree ? Hit{Part::View, -1} : ground;
}

panel::Box iconBox(const Layout& L, int index) {
    for (const Cell& c : L.cells)
        if (c.index == index) return c.icon;
    return {};
}

// ---- its scrolled parts ----

bool inSight(Show& sh, const Data& d, const Layout& L) {
    if (!L.tree) {
        sh.scroll = std::clamp(std::clamp(L.first, sh.focus - L.shown + 1, std::max(sh.focus, 0)), 0, lastFirst(d, L));
        return sh.scroll != L.first;
    }
    const panel::Box* b = nodeOf(L, sh.focus);
    if (!b) return false;
    const float edge = kEdge * L.s;
    const auto by = [edge](float at, float size, float from, float view) {
        if (at - edge < from) return at - edge - from;
        return std::max(0.0f, at + size + edge - from - view);
    };
    const float x = sh.treeX, y = sh.treeY;
    scrollTree(sh, L, by(b->x, b->w, L.scrollX, L.view.w), by(b->y, b->h, L.scrollY, L.view.h));
    return std::abs(sh.treeX - x) > 0.01f || std::abs(sh.treeY - y) > 0.01f;
}

void scrollTree(Show& sh, const Layout& L, float dx, float dy) {
    if (!L.tree) return;
    // From where it is to stand, not from where it was drawn: two moves may come between two frames
    const auto to = [&L](float at, float by, float most) {
        return std::clamp(std::clamp(at * L.s, 0.0f, most) + by, 0.0f, most) / L.s;
    };
    sh.treeX = to(sh.treeX, dx, L.maxX);
    sh.treeY = to(sh.treeY, dy, L.maxY);
}

void wheel(Show& sh, const Data& d, const Layout& L, bool up, bool shift) {
    if (!L.tree) {
        const int last = lastFirst(d, L);
        sh.scroll = std::clamp(std::clamp(sh.scroll, 0, last) + (up ? -kNotchRows : kNotchRows), 0, last);
        return;
    }
    const float by = (up ? -kNotch : kNotch) * L.s;
    const bool level = shift || (L.maxY <= 0 && L.maxX > 0);
    scrollTree(sh, L, level ? by : 0, level ? 0 : by);
}

Thumb thumbOf(const Layout& L, const Data& d, bool level) {
    float view = float(L.shown), whole = float(countOf(d, L.tab)), at = float(L.first), most = float(lastFirst(d, L));
    if (L.tree && level) view = L.view.w, whole = L.plan.w, at = L.scrollX, most = L.maxX;
    if (L.tree && !level) view = L.view.h, whole = L.plan.h, at = L.scrollY, most = L.maxY;
    if (most <= 0 || (level && !L.tree)) return {};
    const float size = std::clamp(view / whole, kLeastThumb, 1.0f);
    return {(1 - size) * at / most, size};
}

void barTo(Show& sh, const Data& d, const Layout& L, bool level, float x, float y) {
    const panel::Box& b = level ? L.scrollH : L.scroll;
    const Thumb thumb = thumbOf(L, d, level);
    if (thumb.size <= 0 || b.w <= 0 || b.h <= 0) return;
    const float at = level ? (x - b.x) / b.w : (y - b.y) / b.h;
    const float part = std::clamp((at - thumb.size / 2) / std::max(0.001f, 1 - thumb.size), 0.0f, 1.0f);
    if (!L.tree) sh.scroll = int(std::lround(part * float(lastFirst(d, L))));
    else if (level) sh.treeX = part * L.maxX / L.s;
    else sh.treeY = part * L.maxY / L.s;
}

int treeStep(const Layout& L, int from, int dx, int dy) {
    const panel::Box* a = nodeOf(L, from);
    if (!a) return from;
    const auto middle = [](const panel::Box& b) { return std::pair<float, float>{b.x + b.w / 2, b.y + b.h / 2}; };
    const auto [ax, ay] = middle(*a);
    int best = from;
    float nearest = 0;
    for (const skilltreeview::Node& n : L.plan.nodes) {
        const auto [x, y] = middle(n.box);
        const float along = dx ? (x - ax) * float(dx) : (y - ay) * float(dy);
        if (along < 1.0f) continue;  // not that way
        const float far = along + 2 * std::abs(dx ? y - ay : x - ax);
        if (best != from && far >= nearest) continue;
        best = n.index;
        nearest = far;
    }
    return best;
}

}  // namespace uagfx::skillwin
