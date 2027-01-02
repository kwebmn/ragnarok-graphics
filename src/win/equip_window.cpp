#include "win/equip_window.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <string>
#include <utility>

#include "core/card_names.hpp"
#include "core/equip_window.hpp"
#include "core/hash64.hpp"
#include "core/item_info.hpp"
#include "core/item_ui.hpp"
#include "core/layout.hpp"
#include "core/mount_icon.hpp"
#include "core/pad_glyphs.hpp"
#include "core/settings/strings.hpp"
#include "core/ui_style.hpp"
#include "core/window_drag.hpp"
#include "pad/win/runtime.hpp"
#include "win/chances_watch.hpp"
#include "win/client_tables.hpp"
#include "win/collection_watch.hpp"
#include "win/game_item.hpp"
#include "win/game_memory.hpp"
#include "win/game_mode.hpp"
#include "win/game_wnd.hpp"
#include "win/gear.hpp"
#include "win/gear_sets.hpp"
#include "win/head_picture.hpp"
#include "win/held_button.hpp"
#include "win/hero_picture.hpp"
#include "win/info_card.hpp"
#include "win/item_net.hpp"
#include "win/log.hpp"
#include "win/pack_pictures.hpp"
#include "win/placed_part.hpp"
#include "win/reference_load.hpp"
#include "win/words.hpp"
#include "uikit/equip_live.hpp"

namespace uagfx::win::equipwin {
namespace {

namespace ew = uagfx::equipwin;
namespace el = uikit::equip;
using ew::Act;
using ew::Part;
using settings::Text;

// uaRO.exe's equipment window (UI window 10)
constexpr gamewnd::Known kEquip{gamewnd::kManager + 0x94, 0x698668, 0x470F90, 0x46F550};
constexpr int kWornDragMsg = 0x16;  // the game mode's message: a worn thing's drag begun (where it is worn)
// 3.0.18-beta.114 (the owner: «нету кнопки для анманта пеко итд»): the game's window's one button (0xB6) - by the
// character's options the mode's message for the cart, the falcon or the Peco, each its 0x012a to the server. With
// one's own shop open the game says its line in the chat instead
constexpr uint32_t kOptions = 0x77191C, kShopOpen = 0x728028;
constexpr int kMountMsg[] = {0, 0x58, 0x91, 0x92};  // by ew::Mount
constexpr int kCloseShopLine = 0x20D, kRed = 0xFF;

constexpr uint32_t kReadMs = 200;
constexpr int kMostWornTold = 40;
constexpr size_t kMostSetIcons = 6;
constexpr float kFigureW = 150, kFigureH = 210, kPortrait = 96;
constexpr uint32_t kSignGold = 0xE6CB8A;
constexpr const char* kPad = "the controller";

constexpr PlacedWindow::Kept kKept{"equip", layout::kEquipState, {0.5f, 0.22f}, uistyle::readingScale};

ew::Texts words() {
    static constexpr Text kLabels[ew::kSlots] = {
        Text::EquipHeadMid,   Text::EquipHeadLow, Text::EquipArmor,  Text::EquipGarment, Text::EquipAccessory,
        Text::EquipHeadTop,   Text::EquipWeapon,  Text::EquipShield, Text::EquipShoes,
        Text::EquipAccessory, Text::EquipAmmo};
    ew::Texts t;
    t.title = say(Text::EquipTitle), t.hotkey = "Alt+Q";
    std::transform(std::begin(kLabels), std::end(kLabels), t.labels, [](Text label) { return say(label); });
    t.empty = "\xE2\x80\x94";
    t.cards = say(Text::EquipCards), t.drag = say(itemui::hintOf(itemui::Window::Equip));
    t.pickNone = say(Text::EquipPickNone), t.takenBy = say(Text::EquipTakenBy), t.choose = say(Text::EquipChoose);
    t.mountOff[int(ew::Mount::Cart)] = say(Text::EquipCartOff);
    t.mountOff[int(ew::Mount::Falcon)] = say(Text::EquipFalconOff);
    t.mountOff[int(ew::Mount::Peco)] = say(Text::EquipPecoOff);
    t.yes = say(Text::MsgYes), t.no = say(Text::MsgNo);
    t.setsTitle = say(Text::EquipSetsTitle), t.setsHint = say(Text::EquipSetsHint);
    t.setPut = say(Text::EquipSetPutOn), t.setWorn = say(Text::EquipSetWornNow);
    t.setKeep = say(Text::EquipSetMenuKeep), t.setClear = say(Text::EquipSetMenuClear);
    t.setEmpty = say(Text::EquipSetEmpty);
    t.off = say(Text::EquipPadOff), t.put = say(Text::EquipPadPut), t.change = say(Text::EquipPadChange);
    t.card = say(Text::EquipPadCard), t.close = say(Text::SkillsPadClose), t.back = say(Text::EquipPadBack);
    return t;
}

struct Window final : PlacedPart<el::Model, ew::Layout, el::rml, el::bind, el::refit> {
    Window() : PlacedPart(winstack::Win::Equip, kKept) {}

    gamewnd::Behind game{kEquip, "equip: the game's equipment window"};
    unsigned codePage = 0;
    ew::Data data;
    ew::Show show;

    void frame(HWND wnd, bool now, unsigned page, double pixels, int w, int h) {
        codePage = page;
        turn(now, "equip: [interface] equip");
        const uint32_t window = game.hold(on);
        const bool up = open(on && window, wnd, pixels, w, h);
        gearsets::frame(page, up);
        giveUpLost(press_);
        if (!up) return closed();
        const gear::Gear& g = gear::now(kReadMs);
        if (fresh || gear::times() != readTimes_ || scale != readScale_) {
            readTimes_ = gear::times();
            readScale_ = scale;
            read(g);
        }
        if (fresh && tell())
            LOG_INFO("equip: «Спорядження» open - %zu thing(s) worn, %zu in the bag", g.worn.size(), g.bag.size());
        figure();
        look();
        give(Key64().all(ew::keyOf(data), ew::keyOf(show)).value(), [this](el::Model& m) {
            const el::Sources from{live.pictures(show.sony), [this](int side) {
                return live.made("mount" + std::to_string(side), side, side, [](panel::Picture& p) {
                    mounticon::paint(p.px, p.width, p.height, kSignGold);
                });
            }};
            el::fill(m, data, show, words(), scale, from);
        });
    }

    void closed() {
        if (press_.dragging) windrag::clear();
        press_ = {};
        pressed_ = {};
        show.asked = false;
        show.picking = -1;
        worn_.clear();  // told again at the next opening
        hide();
    }

    // ---- what it shows ----

    const panel::Picture* icon(int id) const {
        return clienttables::itemIcon(id, ew::iconSide(scale), 4 * scale);
    }

    void read(const gear::Gear& g) {
        for (const gameitem::Thing& t : g.worn) collectionwatch::noteThing(t.id, t.cards);
        std::copy(std::begin(g.slots), std::end(g.slots), data.slots);
        const auto refs = reference::index();
        ew::eachSlot(g.worn, [&](int slot, const gameitem::Thing& t, bool) {
            ew::Worn& w = data.slots[slot];
            w.name = clienttables::itemWords(t.id, t.identified, codePage);
            w.icon = icon(t.id);
            w.chance = chancewatch::refineShort(t.id, t.refineRaw, t.identified);
            if (t.identified) {
                w.name = cardnames::named(w.name, w.cards, clienttables::cardWords());
                w.element = infocardwin::elementOf(t.id, w.cards);
            }
            if (!refs) return;
            const auto it = refs->items.find(t.id);
            if (it != refs->items.end()) w.slots = std::clamp(it->second.slots, 0, 4);
        });
        if (show.picking >= 0) listPicks(g);
        for (int i = 0; i < ew::kSetRows; ++i) data.sets[i] = setRow(i);
        tellWorn();
    }

    ew::SetRow setRow(int set) const {
        ew::SetRow r;
        const std::vector<equipsets::Thing>& things = gearsets::set(set).things;
        r.kept = !things.empty();
        r.worn = gearsets::look(set) == 2;
        for (const equipsets::Thing& t : things) {
            r.things += (r.things.empty() ? "" : ", ") + gearsets::words(t);
            const panel::Picture* p = r.icons.size() < kMostSetIcons ? icon(t.id) : nullptr;
            if (p) r.icons.push_back(p);
        }
        return r;
    }

    // 3.0.18-beta.216 (R-RASZHM «одел шмотку 15001 и она кудато пропала»): each slot's thing in the log - when the
    // window opens and when another is worn
    void tellWorn() {
        static constexpr const char* kNames[ew::kSlots] = {
            "the middle head", "the low head", "the armour", "the garment", "the left accessory", "the top head",
            "the weapon", "the shield", "the shoes", "the right accessory", "the ammo"};
        std::string now;
        for (int i = 0; i < ew::kSlots; ++i) {
            const ew::Worn& w = data.slots[i];
            if (w.index <= 0 || w.spill) continue;
            now += (now.empty() ? "" : ", ") + std::string(kNames[i]) + " #" + std::to_string(w.id) + ' ' + w.name;
        }
        if (now.empty()) now = "nothing";
        if (now == worn_) return;
        worn_ = std::move(now);
        if (wornTold_++ < kMostWornTold) LOG_INFO("equip: worn - %s", worn_.c_str());
    }

    // 3.0.18-beta.111 (the owner: «из спрайтов, настоящего»): the character in the middle, made again when its looks,
    // its way (◀ ▶) or its size are others; no sprites of it - its portrait
    void figure() {
        const heropicture::Looks l = heropicture::own();
        const int w = int(std::lround(kFigureW * scale)), h = int(std::lround(kFigureH * scale));
        const uint64_t key = Key64().all(l.job, l.sex, l.head, l.colour, l.low, l.top, l.middle, l.cloth, l.weapon,
                                         l.shield, l.options, facing_, w, h, packpictures::iconsStamp()).value();
        if (key == figureKey_) return;
        figureKey_ = key;
        std::string from;
        data.turns = heropicture::make(l, facing_, w, h, figure_, &from);
        const bool made = data.turns || headpicture::make(l.sex, l.head, l.colour, int(std::lround(kPortrait * scale)),
                                                          figure_);
        data.figure = made ? &figure_ : nullptr;
        ++data.figureMade;
        if (tell()) LOG_INFO("equip: the character from its sprites - %s", from.c_str());
    }

    void look() {
        const uapad::runtime::Look pad = uapad::runtime::navLook();
        show.pad = pad.shown, show.sony = pad.sony, show.keys = padglyph::keyCaps();
        if (show.focus < 0 || show.focus >= ew::kSlots + ew::kSetRows) show.focus = ew::Weapon;
        choose(show.pickFocus);  // the list may have grown shorter
        float x = 0, y = 0;  // under the controller its own place is lit alone
        show.hover = !pad.shown && pointed(x, y) ? ew::hitTest(layout, x, y) : ew::Hit{};
        const windrag::Thing& dragged = windrag::now();
        show.carried = dragged.kind != windrag::Kind::None;
        show.dropFits = 0;
        for (int i = 0; dragged.kind == windrag::Kind::Item && i < ew::kSlots; ++i)
            if (ew::fits(dragged.location, i)) show.dropFits |= 1u << i;
        data.mount = ew::mountOf(read32(kOptions));
        if (data.mount == ew::Mount::None) show.asked = false;
        const std::string& note = gearsets::note();
        data.setsNote = note.empty() ? itemnet::lastWords() : note;
    }

    const panel::Picture* carried() override { return press_.dragging ? data.slots[press_.index].icon : nullptr; }

    // ---- what is done in it ----

    void close() { gamewnd::press(kEquip.now(), gamewnd::kClose); }

    // A thing of the bag put on: into `slot` - its place alone when the thing goes there: told both rings' (or an
    // assassin's two hands) the server chooses by itself -, below 0 where it goes
    bool putOn(int index, int slot, const char* by) {
        gear::now();
        const gameitem::Thing* t = gear::inBag(index);
        if (!t || !t->location) return false;
        if (!t->identified) {  // the server would refuse it with the words for a wrong class
            itemnet::note(gameitem::name(*t, codePage) + ": " + say(Text::ItemsUnknown));
            return false;
        }
        const uint32_t at = slot < 0 ? t->location : ew::placeIn(t->location, slot);
        const bool sent = itemnet::equip(uint16_t(index), uint16_t(at)) == itemactions::Result::Sent;
        if (tell())
            LOG_INFO("equip: %s puts on #%d (the bag's %d) at 0x%X - %s", by, t->id, index, unsigned(at),
                     sent ? "sent" : "not sent");
        gear::changed();
        return sent;
    }

    void takeOff(int slot, const char* by) {
        const ew::Worn& w = data.slots[slot];
        if (w.index <= 0) return;
        const bool sent = itemnet::unequip(uint16_t(w.index)) == itemactions::Result::Sent;
        gear::changed();
        if (tell())
            LOG_INFO("equip: %s takes off #%d (index %d) - %s", by, w.id, w.index, sent ? "sent" : "not sent");
    }

    void openPicks(int slot) {
        show.picking = slot;
        show.pickFocus = 0;
        show.asked = false;  // the list lies over the question
        listPicks(gear::now());
        if (tell()) LOG_INFO("equip: what fits the slot %d - %zu thing(s) of the bag", slot, data.picks.size());
    }

    void listPicks(const gear::Gear& g) {
        data.picks.clear();
        for (const gameitem::Thing& t : g.bag) {
            if (t.worn || !t.identified || !ew::fits(t.location, show.picking)) continue;
            if ((show.picking == ew::Ammo) != iteminfo::isAmmo(t.type)) continue;
            data.picks.push_back({t.index, t.id, t.refine, t.location, gameitem::name(t, codePage), icon(t.id)});
        }
    }

    void choose(int pick) { show.pickFocus = std::clamp(pick, 0, std::max(0, int(data.picks.size()) - 1)); }

    void wear(int pick, const char* by) {
        const int slot = std::exchange(show.picking, -1);
        if (slot >= 0 && pick >= 0 && pick < int(data.picks.size())) putOn(data.picks[size_t(pick)].index, slot, by);
    }

    void card(int slot) {
        const int index = data.slots[slot].index;
        for (const gameitem::Thing& t : gear::now(kReadMs).worn)
            if (index > 0 && t.index == index) return void(infocardwin::showItem(t.at));
    }

    void offTheMount() {
        const bool shop = read32(kShopOpen) != 0;
        if (shop) gamewnd::chatLine(gamewnd::message(kCloseShopLine), kRed, true);
        else gamemode::tell(kMountMsg[int(data.mount)]);
        if (tell())
            LOG_INFO("equip: the cart, the falcon, the Peco (%d) - %s", int(data.mount),
                     shop ? "one's own shop is open" : "asked to go");
    }

    // ---- the mouse ----

    bool mouse(HWND wnd, UINT m, WPARAM wp, LPARAM lp, LRESULT& result) {
        float x = 0, y = 0;
        if (!at(wnd, m, lp, x, y)) return false;
        if (dragged(m, x, y)) return result = 0, true;
        if (press_.index >= 0 && m == WM_MOUSEMOVE) return carrying(x, y);
        if (press_.index >= 0 && m == WM_LBUTTONUP) return released(), result = 0, true;
        const ew::Hit hit = ew::hitTest(layout, x - float(layout.x), y - float(layout.y));
        const bool left = m == WM_LBUTTONDOWN || m == WM_LBUTTONDBLCLK, right = m == WM_RBUTTONDOWN;
        if (hit.part == Part::None) {
            if (left || right) show.asked = false, show.picking = -1, pressed_ = {};
            return false;
        }
        if (m == WM_MOUSEMOVE) return false;
        if (m == WM_MOUSEWHEEL && show.picking >= 0)  // a long list by the wheel too, its ends apart
            choose(show.pickFocus + (GET_WHEEL_DELTA_WPARAM(wp) > 0 ? -1 : 1));
        if (right && hit.part == Part::Slot) card(hit.index);
        if (left) press(hit, m == WM_LBUTTONDBLCLK, x, y);
        return result = 0, true;
    }

    // `second`: a double click's - nothing when its first press did away with what was there (the list closed, the
    // question opened) and it falls on what lay under it
    void press(const ew::Hit& hit, bool second, float x, float y) {
        const bool same = std::exchange(pressed_, hit) == hit, asking = std::exchange(show.asked, false);
        if (second && !same) return;
        const int list = ew::listAfter(data, show.picking, hit, second);
        if (list != show.picking) list < 0 ? void(show.picking = list) : openPicks(list);
        switch (hit.part) {
            case Part::Close: return close();
            case Part::Title: return grab(x, y);
            case Part::Pick: return wear(hit.index, "a click on the list");
            case Part::Slot:
                show.focus = hit.index;
                if (second) takeOff(hit.index, "a double click");
                else if (data.slots[hit.index].index > 0) windrag::pressed(press_, hit.index, x, y);
                return;
            case Part::TurnLeft: facing_ = (facing_ + 1) % 8; return;
            case Part::TurnRight: facing_ = (facing_ + 7) % 8; return;
            case Part::Mount: show.asked = !asking; return;
            case Part::MountYes: return offTheMount();
            case Part::SetPut:
                if (!second) gearsets::put(hit.index);
                return;
            case Part::SetKeep:
                if (!second) gearsets::keep(hit.index);
                return;
            case Part::SetClear:
                if (!second) gearsets::clear(hit.index);
                return;
            case Part::MountNo:
            case Part::List:
            case Part::Body:
            case Part::None: return;
        }
    }

    // 3.0.11-beta.110: a worn thing pressed is a drag of our own once it moves - «Речі»'s grid lit for it -, the
    // game's begun and let go where the cursor is when the button comes up: over «Речі» it is taken off
    bool carrying(float x, float y) {
        const bool already = press_.dragging;
        if (!windrag::moved(press_, x, y, scale)) return false;
        const ew::Worn& w = data.slots[press_.index];
        if (!already) windrag::set({windrag::Kind::Worn, w.id, w.location, 0});
        return true;
    }

    void released() {
        const int slot = windrag::released(press_);
        if (slot < 0) return;  // a click
        windrag::clear();
        const ew::Worn& w = data.slots[slot];
        const bool sent = w.index > 0 && gamemode::dropAtCursor(kWornDragMsg, int(w.location));
        gear::changed();
        if (tell())
            LOG_INFO("equip: #%d dragged and let go - %s", w.id, sent ? "by the game's own drop" : "not dropped");
    }

    // A thing of the bag goes into the slot it is let go over, by our own packet; any other drag is the game's
    // window's to take
    bool drop(int gameX, int gameY, uint32_t drag) {
        if (!over(gameX, gameY)) return false;
        gear::changed();
        const gamemode::Drag of = gamemode::dragOf(drag);
        if (of.kind != gamemode::kBagThing) return kEquip.take(drag);
        const ew::Hit hit = ew::hitTest(layout, float(gameX) * k - float(layout.x), float(gameY) * k - float(layout.y));
        gamemode::endDrag();
        putOn(of.place, hit.part == Part::Slot ? hit.index : -1, "a drag let go over it");
        return true;
    }

    // ---- the controller ----

    void pad(PadCommand c) {
        switch (c) {
            case PadCommand::Up: return step(0, -1);
            case PadCommand::Down: return step(0, 1);
            case PadCommand::Left: return step(-1, 0);
            case PadCommand::Right: return step(1, 0);
            case PadCommand::Put: return act(padglyph::Button::A);
            case PadCommand::Change: return act(padglyph::Button::X);
            case PadCommand::Card: return act(padglyph::Button::Y);
            case PadCommand::Back: return act(padglyph::Button::B);
            case PadCommand::Close:  // Esc: the list first
                if (show.picking < 0) return close();
                show.picking = -1;
                return;
        }
    }

    void step(int dx, int dy) {
        const int count = int(data.picks.size());
        if (show.picking < 0) show.focus = ew::padStep(show.focus, dx, dy);
        else if (count) show.pickFocus = (show.pickFocus + count + dy) % count;
    }

    void act(padglyph::Button b) {
        const int set = show.focus - ew::kSlots;  // in a set's row
        switch (ew::actOf(data, show, b)) {
            case Act::None: return;
            case Act::TakeOff: return takeOff(show.focus, kPad);
            case Act::Fill:
            case Act::Change: return openPicks(show.focus);
            case Act::Card: return card(show.focus);
            case Act::PutPick: return wear(show.pickFocus, kPad);
            case Act::Back: show.picking = -1; return;
            case Act::SetPut: return gearsets::put(set);
            case Act::SetKeep: return gearsets::keep(set);
            case Act::SetClear: return gearsets::clear(set);
            case Act::Close: return close();
        }
    }

private:
    windrag::Press press_;  // a worn thing: its slot
    ew::Hit pressed_;       // what the last left press was on
    panel::Picture figure_;
    uint64_t figureKey_ = 0;
    int facing_ = 0;
    std::string worn_;  // last told
    int wornTold_ = 0;
    uint32_t readTimes_ = 0;
    float readScale_ = 0;
};

Window& state() {
    static Window s;
    return s;
}

}  // namespace

PlacedWindow& window() { return state(); }

void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight) {
    state().frame(game, on, codePage, k, targetWidth, targetHeight);
}

bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result) { return state().mouse(game, m, wp, lp, result); }

bool drop(int x, int y, uint32_t drag) { return state().drop(x, y, drag); }

void beforeGameDraw() {
    if (state().on) state().game.hold(true);
}

void padCommand(PadCommand c) {
    if (state().shown) state().pad(c);
}

std::vector<padcarry::Place> slotPlaces() {
    const Window& s = state();
    std::vector<padcarry::Place> out;
    for (int i = 0; s.shown && i < ew::kSlots; ++i) {
        const panel::Box& b = s.layout.slots[size_t(i)];
        if (b.w <= 0) continue;
        padcarry::Place p;
        p.to = padcarry::To::Slot, p.index = i;
        p.x = float(s.layout.x) + b.x, p.y = float(s.layout.y) + b.y, p.w = b.w, p.h = b.h;
        out.push_back(p);
    }
    return out;
}

bool wearThing(int bagIndex, int slot) { return state().putOn(bagIndex, slot, "the controller's carry"); }

}  // namespace uagfx::win::equipwin
