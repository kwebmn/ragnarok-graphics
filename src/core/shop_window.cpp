#include "core/shop_window.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "core/char_block.hpp"
#include "core/hash64.hpp"
#include "core/reference_index.hpp"
#include "core/shop_guard.hpp"
#include "core/text.hpp"

namespace uagfx::shopwin {

using charblock::grouped;

namespace {

constexpr float kRowH = 35, kIcon = 26;  // at scale 1
constexpr int kNear = 15;                // cells: the NPC a character trades with stands this near
constexpr int kNotchRows = 3;            // the list's a notch of the wheel; the cart's one
constexpr size_t kMostDigits = 5;
constexpr uint32_t kRepeatAfterMs = 400, kRepeatEveryMs = 80, kFasterAfterMs = 1500;

const Ware* wareAt(const Data& d, int at) {
    return at >= 0 && at < int(d.wares.size()) ? &d.wares[size_t(at)] : nullptr;
}

void place(Data& d, int ware, int amount) {  // the row's amount, made when it had none (0 kept)
    if (const int at = lineOf(d.cart, ware); at >= 0) d.cart[size_t(at)].amount = amount;
    else d.cart.push_back({ware, amount});
}

int listed(const Data& d, const Show& sh) { return int(shownOf(d.wares, sh.search.text).size()); }

}  // namespace

uint64_t keyOf(const Data& d) {
    const auto& [tab, name, map, wares, cart, zeny, weight, weightMost, waiting] = d;
    Key64 key;
    for (const Ware& w : wares) {
        const auto& [id, price, tenths, count, refine, identified, words, icon, type, cards, at] = w;
        key.all(id, price, tenths, count, refine, identified, words, icon, type, cards, at);
    }
    for (const Line& l : cart) {
        const auto& [ware, amount] = l;
        key.all(ware, amount);
    }
    return key.all(tab, name, map, wares.size(), cart.size(), zeny, weight, weightMost, waiting).value();
}

bool sameWares(const std::vector<Ware>& a, const std::vector<Ware>& b) {
    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](const Ware& x, const Ware& y) {
        return x.id == y.id && x.place == y.place && x.count == y.count;
    });
}

// ---- the cart ----

int mostFor(const Data& d, int ware) {
    const Ware* w = wareAt(d, ware);
    if (!w) return 0;
    if (d.tab == Tab::Sell) return std::max(0, w->count);
    long long most = kMostBought, others = 0, othersWeight = 0;
    for (const Line& l : d.cart) {
        const Ware* o = l.ware == ware ? nullptr : wareAt(d, l.ware);
        if (!o) continue;
        others += (long long)o->price * l.amount;
        if (o->weight > 0) othersWeight += (long long)o->weight * l.amount;
    }
    if (w->price > 0) most = std::min(most, std::max(0LL, (d.zeny - others) / w->price));
    if (w->weight > 0 && d.weightMost > 0)
        most = std::min(most, std::max(0LL, ((long long)d.weightMost - d.weight) * 10 - othersWeight) / w->weight);
    return int(std::max(0LL, most));
}

void put(Data& d, int ware, int by) {
    if (!wareAt(d, ware) || by == 0) return;
    const int amount = int(std::clamp<long long>((long long)amountOf(d.cart, ware) + by, 0, mostFor(d, ware)));
    if (amount > 0) place(d, ware, amount);
    else takeBack(d, ware);
}

void takeBack(Data& d, int ware) {
    if (const int at = lineOf(d.cart, ware); at >= 0) d.cart.erase(d.cart.begin() + at);
}

int putMisc(Data& d) {
    int rows = 0;
    for (int i = 0; d.tab == Tab::Sell && i < int(d.wares.size()); ++i) {
        const Ware& w = d.wares[size_t(i)];
        const int more = w.count - amountOf(d.cart, i);
        if (more <= 0 || !shopguard::misc(w.type) ||
            shopguard::askBeforeSelling(w.refine, w.cards) != shopguard::Ask::None)
            continue;
        put(d, i, more);
        ++rows;
    }
    return rows;
}

int amountOf(const std::vector<Line>& cart, int ware) {
    const int at = lineOf(cart, ware);
    return at < 0 ? 0 : cart[size_t(at)].amount;
}

int lineOf(const std::vector<Line>& cart, int ware) {
    for (size_t i = 0; i < cart.size(); ++i)
        if (cart[i].ware == ware) return int(i);
    return -1;
}

void beginEdit(Data& d, Edit& e, int ware) {
    if (!wareAt(d, ware) || e.ware == ware) return;
    endEdit(d, e);  // the one typed before stays as typed
    e = {ware, "", amountOf(d.cart, ware)};
}

void typeDigit(Data& d, Edit& e, int ware, char digit) {
    if (digit < '0' || digit > '9' || !wareAt(d, ware)) return;
    beginEdit(d, e, ware);
    if (e.digits.size() >= kMostDigits) return;
    e.digits += digit;
    while (e.digits.size() > 1 && e.digits[0] == '0') e.digits.erase(e.digits.begin());
    const int most = mostFor(d, ware), want = std::atoi(e.digits.c_str());
    if (want > most) e.digits = std::to_string(most);
    place(d, ware, std::min(want, most));
}

void eraseDigit(Data& d, Edit& e) {
    if (e.ware < 0) return;
    if (!e.digits.empty()) e.digits.pop_back();
    place(d, e.ware, std::atoi(e.digits.c_str()));
}

void endEdit(Data& d, Edit& e) {
    if (e.ware < 0) return;
    if (amountOf(d.cart, e.ware) <= 0) takeBack(d, e.ware);
    e = {};
}

void cancelEdit(Data& d, Edit& e) {
    if (e.ware < 0) return;
    if (e.before > 0) place(d, e.ware, e.before);
    else takeBack(d, e.ware);
    e = {};
}

Sums sums(const Data& d) {
    Sums s;
    long long tenths = 0;
    bool any = false;
    for (const Line& l : d.cart) {
        const Ware* w = wareAt(d, l.ware);
        if (!w || l.amount <= 0) continue;
        any = true;
        s.total += (long long)w->price * l.amount;
        if (w->weight > 0) tenths += (long long)w->weight * l.amount;
    }
    const bool buy = d.tab == Tab::Buy;
    s.zenyAfter = buy ? d.zeny - s.total : d.zeny + s.total;
    const long long after = (long long)d.weight * 10 + (buy ? tenths : -tenths);
    s.weightAfter = std::max(0LL, after / 10);
    s.weightPercent = d.weightMost > 0 ? int(s.weightAfter * 100 / d.weightMost) : 0;
    s.ok = any && (!buy || (s.zenyAfter >= 0 && (d.weightMost <= 0 || after <= (long long)d.weightMost * 10)));
    return s;
}

std::string weightText(int tenths) {
    if (tenths % 10 == 0) return std::to_string(tenths / 10);
    return std::to_string(tenths / 10) + "." + std::to_string(std::abs(tenths % 10));
}

std::string money(long long zeny) { return (zeny < 0 ? "\xE2\x88\x92" + grouped(-zeny) : grouped(zeny)) + " z"; }

int matchShop(const std::vector<refindex::Shop>& shops, const std::string& map, const std::vector<int>& items, int x,
              int y) {
    int best = -1, bestScore = 0, bestDistance = 0;
    for (size_t i = 0; i < shops.size(); ++i) {
        const refindex::Shop& s = shops[i];
        if (s.map != map) continue;
        const int score = int(std::count_if(items.begin(), items.end(), [&s](int id) {
            return std::any_of(s.items.begin(), s.items.end(), [id](const auto& it) { return it.first == id; });
        }));
        const int distance = std::max(std::abs(s.x - x), std::abs(s.y - y));
        const bool better = score > bestScore || (score == bestScore && (best < 0 || distance < bestDistance));
        if (better && (score > 0 || distance <= kNear)) best = int(i), bestScore = score, bestDistance = distance;
    }
    return best;
}

// ---- how it is shown ----

bool ofCart(Part p) { return p >= Part::Line && p <= Part::TakeBack; }

uint64_t keyOf(const Show& sh) {
    const auto& [over, rows, scroll, cartScroll, typing, caretOn, search, pad, sony, keys, cartFocus, framed, ware,
                 line, edit, said] = sh;
    const auto& [words, all] = search;
    const auto& [typed, digits, before] = edit;
    return Key64().all(over.part, over.index, rows, scroll, cartScroll, typing, caretOn, words, all, pad, sony, keys,
                       cartFocus, framed, ware, line, typed, digits, before, said).value();
}

std::vector<int> shownOf(const std::vector<Ware>& wares, const std::string& search) {
    std::vector<int> out;
    const std::string want = text::lower(search);
    for (size_t i = 0; i < wares.size(); ++i)
        if (want.empty() || text::lower(wares[i].name).find(want) != std::string::npos) out.push_back(int(i));
    return out;
}

int framedWare(const Data& d, const Show& sh) {
    if (sh.cartFocus) return sh.line >= 0 && sh.line < int(d.cart.size()) ? d.cart[size_t(sh.line)].ware : -1;
    const std::vector<int> shown = shownOf(d.wares, sh.search.text);
    return sh.ware >= 0 && sh.ware < int(shown.size()) ? shown[size_t(sh.ware)] : -1;
}

int scrollFor(int focus, int scroll, int rows, int count) {
    if (focus < scroll) scroll = focus;
    if (focus >= scroll + rows) scroll = focus - rows + 1;
    return std::clamp(scroll, 0, std::max(0, count - rows));
}

void follow(const Data& d, Show& sh) {
    const auto within = [](int at, int last) { return std::clamp(at, 0, std::max(0, last)); };
    const int wares = listed(d, sh), lines = int(d.cart.size());
    if (!lines) sh.cartFocus = false;
    sh.ware = within(sh.ware, wares - 1), sh.scroll = within(sh.scroll, wares - sh.rows);
    sh.line = within(sh.line, lines - 1), sh.cartScroll = within(sh.cartScroll, lines - kCartRows);
}

void showFrame(const Data& d, Show& sh) {
    follow(d, sh);
    if (sh.cartFocus) sh.cartScroll = scrollFor(sh.line, sh.cartScroll, kCartRows, int(d.cart.size()));
    else sh.scroll = scrollFor(sh.ware, sh.scroll, sh.rows, listed(d, sh));
}

void showLine(const Data& d, Show& sh, int ware) {
    if (const int at = lineOf(d.cart, ware); at >= 0 && !sh.cartFocus)
        sh.cartScroll = scrollFor(at, sh.cartScroll, kCartRows, int(d.cart.size()));
}

void moveFrame(const Data& d, Show& sh, int step) {
    sh.framed = true;
    (sh.cartFocus ? sh.line : sh.ware) += step;
    showFrame(d, sh);
}

void frameOn(const Data& d, Show& sh, int ware, bool cart) {
    sh.framed = true;
    sh.cartFocus = cart && !d.cart.empty();
    if (sh.cartFocus) {
        if (const int at = lineOf(d.cart, ware); at >= 0) sh.line = at;
    } else {
        const std::vector<int> shown = shownOf(d.wares, sh.search.text);
        if (const auto at = std::find(shown.begin(), shown.end(), ware); at != shown.end())
            sh.ware = int(at - shown.begin());
    }
}

void switchPane(const Data& d, Show& sh, bool toCart) {
    frameOn(d, sh, framedWare(d, sh), toCart);
    showFrame(d, sh);
}

void wheel(const Data& d, Show& sh, Part over, bool up) {
    if (ofCart(over) || over == Part::Cart || over == Part::CartBar) sh.cartScroll += up ? -1 : 1;
    else sh.scroll += up ? -kNotchRows : kNotchRows;
    follow(d, sh);
}

scrollbar::Thumb thumbOf(const Data& d, const Show& sh, bool cart) {
    if (cart) return scrollbar::thumb(float(sh.cartScroll), float(kCartRows), float(d.cart.size()));
    return scrollbar::thumb(float(sh.scroll), float(sh.rows), float(listed(d, sh)));
}

void barTo(const Data& d, Show& sh, bool cart, float at) {
    if (cart) sh.cartScroll = int(std::lround(scrollbar::brought(at, float(kCartRows), float(d.cart.size()))));
    else sh.scroll = int(std::lround(scrollbar::brought(at, float(sh.rows), float(listed(d, sh)))));
}

int HoldRepeat::step(bool held, uint32_t nowMs) {
    if (!held) {
        held_ = false;
        return 0;
    }
    if (!held_) {
        held_ = true;
        downAt_ = lastAt_ = nowMs;
        return 1;
    }
    const uint32_t heldMs = nowMs - downAt_;
    if (heldMs < kRepeatAfterMs || nowMs - lastAt_ < kRepeatEveryMs) return 0;
    lastAt_ = nowMs;
    return heldMs >= kFasterAfterMs ? 10 : 1;
}

int clickBy(Tab tab, bool shift, bool ctrl, bool twice) {
    if (ctrl) return -1;
    if (tab == Tab::Sell) return shift || twice ? kMostBought : 1;
    return shift ? 10 : 1;
}

bool Clicks::twice(int ware, uint64_t nowMs, uint64_t withinMs) {
    const bool second = ware >= 0 && ware == ware_ && nowMs - at_ <= withinMs;
    ware_ = second ? -1 : ware;
    at_ = nowMs;
    return second;
}

std::vector<FooterKey> footerKeys(const Texts& t, Tab tab) {
    return {{"\xE2\x86\x91\xE2\x86\x93", t.choose},  // ↑↓
            {"\xE2\x86\x90\xE2\x86\x92", t.toCart},  // ←→
            {t.space, t.plus},
            {"Shift+" + t.click, tab == Tab::Sell ? t.all : std::string("+10")},
            {"0\xE2\x80\x93" "9", t.typeAmount},  // 0–9
            {"Del", t.remove},
            {"F1", t.info},
            {"Esc", t.close}};
}

int iconSide(float scale) { return int(std::lround(kIcon * scale)); }

float rowStep(float scale) { return kRowH * (scale > 0 ? scale : 1.0f); }

Hit hitTest(const Layout& L, float x, float y) {
    if (!L.glass.contains(x, y)) return {};
    for (const Spot& s : L.spots)
        if (s.box.contains(x, y)) return s.hit;
    return {Part::Body, -1};
}

panel::Box boxOf(const Layout& L, const Hit& hit) {
    for (const Spot& s : L.spots)
        if (s.hit == hit) return s.box;
    return {};
}

}  // namespace uagfx::shopwin
