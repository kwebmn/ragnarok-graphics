#include "win/things_window.hpp"

#include <algorithm>
#include <set>
#include <unordered_map>

#include "core/hash64.hpp"
#include "core/settings/strings.hpp"
#include "core/text_field.hpp"
#include "core/window_place.hpp"
#include "pad/win/runtime.hpp"
#include "win/ask_card.hpp"
#include "win/chances_watch.hpp"
#include "win/client_tables.hpp"
#include "win/game_camera.hpp"
#include "win/game_memory.hpp"
#include "win/game_mode.hpp"
#include "win/held_button.hpp"
#include "win/info_card.hpp"
#include "win/item_net.hpp"
#include "win/item_window.hpp"
#include "win/log.hpp"
#include "win/pad_carry.hpp"
#include "win/stash_watch.hpp"
#include "win/ui_field.hpp"
#include "win/window_input.hpp"
#include "win/window_stack.hpp"
#include "win/words.hpp"

namespace uagfx::win {
namespace {

namespace iw = uagfx::itemwin;
using itemactions::Kind;
using itemstate::Where;
using settings::Text;

// uaRO.exe's: a window's drop - its vtable + 0x2C, given the drag (its kind, 1 a thing of the bag; its place at +4, how
// many at +0x10); the game mode's message that ends the drag; the close button of its windows
constexpr uint32_t kDropSlot = 0x2C, kBagDrag = 1;
constexpr int kEndDrag = 0x13, kCloseButton = 0x87;
using DropFn = void(__attribute__((thiscall)) *)(uint32_t self, int x, int y, uint32_t drag);

constexpr uint64_t kBlinkMs = 530;
constexpr size_t kMostTyped = 72;  // bytes of UTF-8: 24 letters of any language

const char* wordsOf(Kind way) {
    const Where to = itemactions::arriving(way);
    return to == Where::Storage ? "into the storage" : to == Where::Cart ? "into the cart" : "into the bag";
}

// Those moved together, one after another: the three windows' in one line. The bag's window need not be open for it,
// the storage's and the cart's do
struct Going {
    Kind way;
    int place;
};
struct Line {
    std::vector<Going> going;
    itempick::Pace pace;
};
Line& line() {
    static Line l;
    return l;
}

bool touches(const Going& g, Where side) {
    return itemactions::leaving(g.way) == side || itemactions::arriving(g.way) == side;
}

// The storage or the cart closed: what was on its way there or from there stays where it is
void giveUp(winstack::Win w) {
    if (w == winstack::Win::Items) return;
    const Where side = w == winstack::Win::Storage ? Where::Storage : Where::Cart;
    std::vector<Going>& l = line().going;
    l.erase(std::remove_if(l.begin(), l.end(), [side](const Going& g) { return touches(g, side); }), l.end());
}

void stepLine(uint64_t t) {
    Line& l = line();
    itempick::step(l.pace, t, l.going.size(), [&l] {
        const Going next = l.going.front();
        l.going.erase(l.going.begin());
        moveThing(next.way, next.place, kWhole, false);  // the whole of it, as many as there are by now
    });
}

}  // namespace

Moved moveThing(Kind way, int place, int count, bool ask) {
    const Where to = itemactions::arriving(way);
    const itemstate::Item* was = itemnet::state().find(itemactions::leaving(way), uint16_t(place));
    if (!was && count == kWhole) return {false, "the server told of none there"};
    const int most = std::min(was ? int(was->amount) : kWhole, std::max(1, count));
    const itemnet::Fit fit = itemnet::fitIn(to, was ? was->id : 0, most);
    if (fit.most <= 0) {
        itemnet::note(fit.words);
        return {false, "nothing of it fits there (its weight or places)"};
    }
    if (ask && most > 1) {
        const Text title = to == Where::Storage ? Text::CountStorage
                           : to == Where::Cart  ? Text::CountCart
                                                : Text::CountBag;
        askcardwin::askCount(say(title), fit.most,
                             [way, place](int n) { itemnet::ask(way, uint16_t(place), uint32_t(n)); }, fit.words);
        return {true, "asked how many"};
    }
    switch (itemnet::ask(way, uint16_t(place), uint32_t(fit.most))) {
        case itemactions::Result::Sent: return {true, "sent"};
        case itemactions::Result::Busy: return {false, "the one before waits"};
        case itemactions::Result::NotConnected: return {false, "not sent: no map server connection"};
        case itemactions::Result::NothingToMove: break;
    }
    return {false, "nothing there"};
}

// ---- its frame ----

void ThingsWindow::frame(HWND game, bool now, unsigned page, double pixels, int w, int h) {
    codePage = page;
    turn(now, about.turned);
    const bool world = inGameWorld();
    const uint32_t window = world ? about.game.now() : 0;
    if (world) hidden_.hold(window, on, about.hidden);
    if (!open(on && window, game, pixels, w, h)) return gone();

    itemnet::frame();
    const uint64_t t = GetTickCount64();
    if (fresh || t - readAt >= about.readMs || stale()) {
        readAt = t;
        readThings();
        const std::set<int>& stars = itemswin::starredIds();
        for (iw::Item& it : items) it.starred = stars.count(it.id) > 0;
        stashwatch::note(about.stash, items, codePage);
        stashwatch::prices(items);
        thingsKey_ = iw::keyOf(items);
    }
    giveUpLost(press_);
    if (fresh) opened();
    if (!way()) picked.clear();
    if (picked.count()) {  // those gone from here let go
        std::vector<int> there;
        for (const iw::Item& it : items) there.push_back(it.index);
        picked.keepOnly(there);
    }
    stepLine(t);
    eachFrame(t);

    const windowsizes::Cells cells = windowstack::cellsOf(win);
    if (fresh || layout.s != scale || layout.columns != cells.columns || layout.rows != cells.rows) {
        layout = iw::layout(0, 0, scale, cells);
        stand();
    }
    windowstack::setCellStep(win, iw::cellStep(scale));
    Key64 key;
    if (key.all(thingsKey_, int(show.tab), show.search, sorted).value() != shownKey_) {
        shownKey_ = key.value();
        shownItems = iw::shownOf(items, show.tab, show.search);
        if (sorted) shownItems = iw::sortedOf(items, shownItems);
    }
    show.picked = picked.list();
    show.pickedText = picked.count() ? pickedWords(picked.count()) : footerWords();
    show.also = itemnet::lastWords();  // why the last one did not go well, for a while
    if (show.also.empty()) show.also = stashwatch::also(show.search, codePage, {about.stash, stashbook::Kind::Bag});
    show.scroll = std::clamp(show.scroll, 0, iw::mostScroll(layout, shownItems.size()));
    show.caretOn = (t / kBlinkMs) % 2 == 0;
    show.dropping = lights(windrag::now().kind);
    look(t);
    grid_.acts = acts();
    grid_.frame(about.name, true, shownKey_, layout, items, shownItems, show, words());
    settle();
    grid_.tipAt(layout, show);
}

void ThingsWindow::gone() {
    show.typing = false;
    bar_.release();
    if (press_.dragging) windrag::clear();
    press_ = {};
    picked.clear();
    giveUp(win);
    grid_.frame(about.name, false, 0, layout, items, shownItems, show, {});
    closed();
}

void ThingsWindow::look(uint64_t t) {
    iw::Hit h;
    int cx = 0, cy = 0;
    if (!moving && windowstack::cursorIn(win, cx, cy)) h = hit(float(cx) * k, float(cy) * k);
    show.hover = iw::pointedCell(h);
    show.hoverTab = h.part == iw::Part::Tab ? h.index : -1;
    show.hoverClose = h.part == iw::Part::Close;
    hoverAct = h.part == iw::Part::Act ? h.index : -1;
    if (const iw::Item* it = shownAt(show.hover)) pointedAt(*it);
    show.tip = tip_.frame(show.hover, t);
    padNow = uapad::runtime::navLook().shown;
    if (!padNow || shownItems.empty()) return;
    padFocus = std::clamp(padFocus, 0, int(shownItems.size()) - 1);
    show.hover = padFocus;
    show.tip = true;
}

void ThingsWindow::beforeGameDraw() {
    if (!on || !inGameWorld()) return;
    hidden_.hold(about.game.now(), true, about.hidden);
    gameDraws();
}

// ---- its things ----

iw::Item ThingsWindow::itemOf(const gameitem::Thing& t) const {
    iw::Item it;
    it.index = t.index;
    it.id = t.id;
    it.type = t.type;
    it.location = int(t.location);
    it.count = t.count;
    std::copy(std::begin(t.cards), std::end(t.cards), std::begin(it.cards));
    it.identified = t.identified;
    it.refine = t.refine;
    it.chance = chancewatch::refineTip(t.id, t.refineRaw, t.identified);
    it.name = gameitem::name(t, codePage);
    it.elementRgb = infocardwin::elementColour(t.id, t.raw);
    it.icon = clienttables::itemIcon(t.id, iw::iconSide(scale), 4 * scale);
    return it;
}

void ThingsWindow::readServer(const std::vector<itemstate::Item>& server, uint32_t gameList) {
    const std::vector<gameitem::Thing> game = gameitem::list(gameList);
    const auto keyOf = [](int place, int id) { return uint64_t(uint32_t(place)) << 32 | uint32_t(id); };
    std::unordered_map<uint64_t, const gameitem::Thing*, Hash64> known;
    known.reserve(game.size());
    for (const gameitem::Thing& t : game) known.emplace(keyOf(t.index, t.id), &t);
    items.clear();
    infos.clear();
    for (const itemstate::Item& x : server) {
        const auto at = known.find(keyOf(x.index, x.id));
        iw::Item it;
        if (at != known.end()) {
            it = itemOf(*at->second);
        } else {  // the game's list has none such: what the server tells of it
            it.index = x.index;
            it.id = x.id;
            it.type = iw::kindOfServer(x.type, x.places);
            it.identified = x.identified;
            it.refine = x.refine;
            it.name = clienttables::itemWords(x.id, x.identified, codePage);
            it.icon = clienttables::itemIcon(x.id, iw::iconSide(scale), 4 * scale);
        }
        it.count = int(x.amount);
        items.push_back(std::move(it));
        infos.push_back(at != known.end() ? at->second->at : 0);
    }
}

iw::Texts ThingsWindow::tabWords() const {
    iw::Texts t;
    constexpr Text kTabWords[iw::kTabs] = {Text::ItemsTabAll,   Text::ItemsTabItemsShort, Text::ItemsTabGearShort,
                                           Text::ItemsTabCards, Text::ItemsTabEtc,        Text::ItemsTabStarred};
    for (int i = 0; i < iw::kTabs; ++i) t.tabs[i] = say(kTabWords[i]);
    t.search = say(Text::ItemsSearch);
    t.info = say(Text::ItemsInfo);
    return t;
}

const iw::Item* ThingsWindow::shownAt(int cell) const {
    return cell >= 0 && cell < int(shownItems.size()) ? &items[size_t(shownItems[size_t(cell)])] : nullptr;
}

const iw::Item* ThingsWindow::atPlace(int place) const {
    const auto at = std::find_if(items.begin(), items.end(), [place](const iw::Item& it) { return it.index == place; });
    return at == items.end() ? nullptr : &*at;
}

std::vector<int> ThingsWindow::shownPlaces() const {
    std::vector<int> places;
    for (const int i : shownItems) places.push_back(items[size_t(i)].index);
    return places;
}

const panel::Picture* ThingsWindow::carried() {
    const iw::Item* it = press_.dragging ? atPlace(press_.index) : nullptr;
    return it ? it->icon : nullptr;
}

std::string ThingsWindow::keptLines() const {
    return std::string(about.tabLine) + ' ' + std::to_string(int(show.tab)) + '\n';
}

void ThingsWindow::keptLine(const std::string& line) {
    int tab = 0;
    if (winplace::number(line, about.tabLine, tab) && tab >= 0 && tab < iw::kTabs) show.tab = iw::Tab(tab);
}

// ---- several at once ----

int ThingsWindow::queue(Kind way, const std::vector<int>& places, const char* how) {
    Line& l = line();
    if (l.going.empty()) l.pace.next = 0;  // the first at once
    int n = 0;
    for (const int place : places) {
        const iw::Item* it = atPlace(place);
        const auto same = [&](const Going& g) { return g.way == way && g.place == place; };
        if (!it || it->worn || std::any_of(l.going.begin(), l.going.end(), same)) continue;
        l.going.push_back({way, place});
        ++n;
    }
    if (tell()) LOG_INFO("%s: %s - %d thing(s) %s", about.name, how, n, wordsOf(way));
    return n;
}

int ThingsWindow::queuePicked(Kind way, const char* how) {
    const std::vector<int> places = picked.list();
    picked.clear();
    return queue(way, places, how);
}

// ---- the mouse ----

iw::Hit ThingsWindow::hit(float x, float y) const {
    return iw::hitTest(layout, shownItems.size(), show.scroll, x - float(layout.x), y - float(layout.y));
}

bool ThingsWindow::mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result) {
    if (!shown || (!mouseButton(m) && m != WM_MOUSEWHEEL && m != WM_MOUSEMOVE)) return false;
    float x = 0, y = 0;
    if (!pointerInTarget(game, m, lp, k, targetW, targetH, x, y)) return false;
    // the scroll's thumb held, the title dragged, a thing pressed: theirs till the button is let go
    const bool held = m == WM_MOUSEMOVE || m == WM_LBUTTONUP;
    if (bar_.on && m == WM_MOUSEMOVE && !(wp & MK_LBUTTON)) bar_.release();  // let go outside the game's window
    if (bar_.on && held) {
        bar_.move(layout, shownItems.size(), show.scroll, y - float(layout.y));
        if (m == WM_LBUTTONUP) bar_.release();
        result = 0;
        return true;
    }
    if (dragged(m, x, y)) {
        result = 0;
        return true;
    }
    if (press_.index >= 0 && held) {
        if (m == WM_MOUSEMOVE) return carrying(x, y);
        released(x, y);
        result = 0;
        return true;
    }
    const iw::Hit h = hit(x, y);
    if (h.part == iw::Part::None) {
        if (m == WM_LBUTTONDOWN || m == WM_RBUTTONDOWN) show.typing = false;  // elsewhere: the search lets the keys go
        return false;
    }
    if (m == WM_MOUSEMOVE) return false;  // what is pointed at is the frame's; the game's cursor goes on
    result = 0;
    if (m == WM_MOUSEWHEEL) {
        const int by = GET_WHEEL_DELTA_WPARAM(wp) > 0 ? -1 : 1;
        show.scroll = std::clamp(show.scroll + by, 0, iw::mostScroll(layout, shownItems.size()));
        return true;
    }
    if (m == WM_RBUTTONDOWN) {
        const int cell = iw::pointedCell(h);
        const iw::Item* it = shownAt(cell);
        const std::optional<Kind> to = way();
        if (it && to && !it->worn && GetKeyState(VK_MENU) < 0) queue(*to, {it->index}, "Alt and a right click");
        else if (it) card(cell);
        return true;
    }
    if (m != WM_LBUTTONDOWN && m != WM_LBUTTONDBLCLK) return true;
    if (h.part != iw::Part::Search) show.typing = false;
    switch (h.part) {
        case iw::Part::Scroll: bar_.press(layout, shownItems.size(), show.scroll, y - float(layout.y)); break;
        case iw::Part::Close: closeIt(); break;
        case iw::Part::Tab:
            show.tab = iw::Tab(h.index);
            show.scroll = 0;
            keep();
            break;
        case iw::Part::Search: show.typing = true; break;
        case iw::Part::Star:
            if (const iw::Item* it = shownAt(h.index)) itemswin::toggleStar(it->id);
            readAt = 0;
            break;
        case iw::Part::Picked:
            if (const std::optional<Kind> to = way(); to && picked.count()) queuePicked(*to, "the footer's button");
            else footerPressed();
            break;
        case iw::Part::Act: act(h.index); break;
        case iw::Part::Cell: pressed(h.index, m, x, y); break;
        case iw::Part::Title: grab(x, y); break;
        default: break;
    }
    return true;
}

void ThingsWindow::pressed(int cell, UINT m, float x, float y) {
    const iw::Item* it = shownAt(cell);
    if (!it) return;
    const int place = it->index;
    const std::optional<Kind> to = way();
    const bool shift = GetKeyState(VK_SHIFT) < 0;
    const uint64_t t = GetTickCount64();
    const bool twice = place == lastPlace_ && (m == WM_LBUTTONDBLCLK || t - lastClick_ <= GetDoubleClickTime());
    lastPlace_ = -1;
    if (to && (shift || GetKeyState(VK_CONTROL) < 0)) {
        if (shift) picked.range(shownPlaces(), place);
        else picked.toggle(place);
        return;
    }
    if (pressedOn(*it, m)) return;
    if (twice && to && picked.has(place)) {
        queuePicked(*to, "a double click on one of the picked");
        return;
    }
    if (!picked.has(place)) picked.clear();  // a click elsewhere: the picks let go
    if (twice) {
        use(cell, "a double click");
        return;
    }
    lastPlace_ = place;  // a click, or a drag once it moves
    lastClick_ = t;
    windrag::pressed(press_, place, x, y);
}

// The pressed thing after the cursor, once that has moved far enough: told to the windows that take it, they light up
bool ThingsWindow::carrying(float x, float y) {
    const bool already = press_.dragging;
    if (!windrag::moved(press_, x, y, scale)) return false;
    if (const iw::Item* it = already ? nullptr : atPlace(press_.index))
        windrag::set({about.drags, it->id, uint32_t(it->location), it->type});
    return true;
}

void ThingsWindow::released(float x, float y) {
    const int place = windrag::released(press_);
    if (place < 0) return;  // a click
    windrag::clear();
    lastPlace_ = -1;
    const iw::Item* it = atPlace(place);
    if (!it) return;  // gone meanwhile
    readAt = 0;
    const std::optional<Kind> to = wayOver(windowstack::at(int(x), int(y)));
    if (to && picked.count() > 1 && picked.has(place)) queuePicked(*to, "the picked let go");
    else letGo(*it, to);
}

void ThingsWindow::send(const iw::Item& it, Kind way, const char* how) {
    const char* did = moveThing(way, it.index, it.count, true).words;
    if (tell()) LOG_INFO("%s: %s - #%d x%d %s: %s", about.name, how, it.id, it.count, wordsOf(way), did);
}

void ThingsWindow::letGo(const iw::Item& it, std::optional<Kind> to) {
    if (to) send(it, *to, "let go");
}

void ThingsWindow::use(int cell, const char* how) {
    const std::optional<Kind> to = way();
    if (const iw::Item* it = shownAt(cell); it && to) send(*it, *to, how);
}

void ThingsWindow::closeIt() { gamewnd::press(about.game.now(), kCloseButton); }

bool ThingsWindow::card(int cell) {
    const int at = shownItems[size_t(cell)];
    const bool known = infocardwin::showItem(infos[size_t(at)]);
    if (known) tip_.opened(cell);  // no tip under its card
    else if (tell()) LOG_INFO("%s: #%d - no card: the game's own list has none such", about.name, items[size_t(at)].id);
    return known;
}

bool ThingsWindow::drop(int gameX, int gameY, uint32_t drag) {
    if (!over(gameX, gameY)) return false;
    readAt = 0;
    if (about.takes && drag && read32(drag) == kBagDrag) {
        const int place = int(read32(drag + 4)), count = int(read32(drag + 0x10));
        gamemode::tell(kEndDrag, 0, 0);
        const char* did = moveThing(*about.takes, place, count, true).words;
        if (tell()) LOG_INFO("%s: the bag's thing at %d (x%d) let go over it - %s", about.name, place, count, did);
        return true;
    }
    const uint32_t window = about.game.now();
    if (!window || read32(read32(window) + kDropSlot) != about.drop) return false;
    reinterpret_cast<DropFn>(uintptr_t(about.drop))(window, 0, 0, drag);
    if (tell()) LOG_INFO("%s: a drag let go over it - given to the drop of the game's own window", about.name);
    return true;
}

// ---- the keys, the controller ----

bool ThingsWindow::key(UINT m, WPARAM wp) {
    if (!shown) return false;
    if (show.typing) {
        textfield::Field field{show.search, searchAll_};
        uifield::Result did = uifield::Result::None;
        const bool took = uifield::key(field, m, wp, kMostTyped, did);
        show.search = field.text;
        searchAll_ = field.all;
        if (did == uifield::Result::Done) show.typing = false;
        if (did == uifield::Result::Changed) show.scroll = 0;
        return took;
    }
    if (m != WM_KEYDOWN) return false;
    if (wp == 'A' && GetKeyState(VK_CONTROL) < 0 && way() && picksAll()) {
        picked.all(shownPlaces());
        return true;
    }
    if (wp != VK_ESCAPE || !picked.count()) return false;
    picked.clear();  // Esc: the picks first
    return true;
}

void ThingsWindow::pad(ThingsPad c) {
    if (!shown) return;
    const int most = std::max(0, int(shownItems.size()) - 1), columns = std::max(1, layout.columns);
    const auto go = [&](int to) {
        padFocus = std::clamp(to, 0, most);
        const int row = padFocus / columns;
        show.scroll = std::clamp(show.scroll, std::max(0, row - layout.rows + 1), row);
    };
    switch (c) {
        case ThingsPad::Up: go(padFocus - columns); break;
        case ThingsPad::Down: go(padFocus + columns); break;
        case ThingsPad::Left:  // past the edge: into the window docked there
            if (padFocus % columns == 0 && windowstack::padCross(win, false)) break;
            go(padFocus - 1);
            break;
        case ThingsPad::Right:
            if ((padFocus % columns == columns - 1 || padFocus >= most) && windowstack::padCross(win, true)) break;
            go(padFocus + 1);
            break;
        case ThingsPad::Take: use(padFocus, "the controller's A"); break;
        case ThingsPad::Card:
            if (shownAt(padFocus)) card(padFocus);
            break;
        case ThingsPad::Carry: {
            padcarry::Thing t;
            float x = 0, y = 0;
            const panel::Picture* icon = nullptr;
            std::string name;
            if (padThing(t, x, y, icon, name)) padcarrywin::begin(t, x, y, icon, name);
            break;
        }
        case ThingsPad::TabBack:
        case ThingsPad::TabOn:
            show.tab = iw::Tab((int(show.tab) + (c == ThingsPad::TabOn ? 1 : iw::kTabs - 1)) % iw::kTabs);
            show.scroll = padFocus = 0;
            break;
        case ThingsPad::Close: closeIt(); break;
    }
}

bool ThingsWindow::padThing(padcarry::Thing& t, float& x, float& y, const panel::Picture*& icon,
                            std::string& name) const {
    const iw::Item* it = shown && about.carries ? shownAt(padFocus) : nullptr;
    if (!it) return false;
    t = padcarry::Thing{};
    t.from = *about.carries;
    t.index = it->index;
    t.id = it->id;
    t.type = it->type;
    t.location = it->identified ? uint32_t(it->location) : 0;  // an unknown one is not worn
    t.count = it->count;
    t.value = std::to_string(it->id);
    icon = it->icon;
    name = iw::nameOf(*it);
    const int cell = padFocus - show.scroll * layout.columns;
    const panel::Box b = cell >= 0 && cell < int(layout.cells.size()) ? layout.cells[size_t(cell)] : layout.grid;
    x = float(layout.x) + b.x + b.w / 2;
    y = float(layout.y) + b.y + b.h / 2;
    return true;
}

}  // namespace uagfx::win
