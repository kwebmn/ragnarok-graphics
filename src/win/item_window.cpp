#include "win/item_window.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "core/char_status.hpp"
#include "core/gear_compare.hpp"
#include "core/item_ui.hpp"
#include "core/layout.hpp"
#include "core/settings/strings.hpp"
#include "core/ui_style.hpp"
#include "pad/core/config/bindings.hpp"
#include "uikit/model.hpp"
#include "win/ask_card.hpp"
#include "win/buff_overlay.hpp"
#include "win/cart_window.hpp"
#include "win/chat_window.hpp"
#include "win/client_tables.hpp"
#include "win/game_camera.hpp"
#include "win/game_memory.hpp"
#include "win/game_mode.hpp"
#include "win/item_net.hpp"
#include "win/log.hpp"
#include "win/paths.hpp"
#include "win/picture_draw.hpp"
#include "win/storage_window.hpp"
#include "win/trade_window.hpp"
#include "win/uaui.hpp"
#include "win/words.hpp"
#include "win/world_mouse.hpp"

namespace uagfx::win::itemswin {
namespace {

namespace iw = uagfx::itemwin;
using itemactions::Kind;
using settings::Text;
using winstack::Win;

// uaRO.exe's: the bag in the session. The gear worn is in it too, by its flag; the arrows worn are known by their place
// alone, which the server tells (0x013c) - the flag the login's list gives them stays on after others are worn
constexpr uint32_t kList = 0x771148 + 0xF1C, kArrowsNow = 0x772034, kArrowsFlag = 0x8000;
constexpr int kGameWindow = 8;
// ... its box of a thing picked up, 180 x 32 at the top's middle (UI window 0x3A), shown by the pickup's packet
constexpr gamewnd::Known kPickedBox{gamewnd::kManager + 0x16C, 0x698960};
// ... the world mode's messages: a card to be put into a slot, a drag of the bag's begun, and let go at the cursor
constexpr int kCard = 0x88, kDrag = 0x11, kLetGo = 0x12;
constexpr uint64_t kConfirmMs = 3000, kToastMs = 2000;
constexpr int kMostGains = 40;  // told the log a game

constexpr PlacedWindow::Kept kKept{"items", layout::kItemsState, {0.08f, 0.23f}, uistyle::itemScale};
constexpr ThingsWindow::About kAbout{
    "items",
    "items: [interface] items",
    "items: the game's «Речі» window",
    "tabs6",  // «tab» was that of three
    {gamewnd::kManager + 0x8C, 0x69B8A0, 0x4B9DF0, 0x4BA530},
    200,
    std::nullopt,  // the gear taken off: the game's own drop
    windrag::Kind::Item,
    padcarry::From::Bag,
};

// «+N …» of a thing come into the bag: a gold pill over the window's right end, with the bag closed in the screen's
// lower middle; its last 0.4 s fading. Drawn only.
const char* kToast = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="it" data-model="itemtoast" data-style-width="w + 'px'" data-style-height="h + 'px'">
<span class="toast" data-style-width="w + 'px'" data-style-height="h + 'px'" data-style-line-height="h + 'px'"
  data-style-border-radius="h / 2 + 'px'" data-style-border-width="s + 'px'" data-style-font-size="13 * s + 'px'"
  data-style-opacity="seen">{{text}}</span>
</body></rml>)RML";

struct Toast {
    std::string words;
    uint64_t until = 0;
    uaui::Doc doc;
    float w = 0, h = 0, s = 1, seen = 1;
    Rml::String text;

    void tell(const std::string& what) { words = what, until = GetTickCount64() + kToastMs; }

    void frame(bool on, double k, int targetW, int targetH, const panel::Standing* bag) {
        const uint64_t t = GetTickCount64();
        if (!on || t >= until || k <= 0 || targetW <= 0 || targetH <= 0 || !uaui::ready()) return doc.show(false);
        if (!doc.made()) {
            doc.passive = true;
            if (!doc.make("item toast", kToast, [this](Rml::DataModelConstructor& m) {
                    m.Bind("w", &w), m.Bind("h", &h), m.Bind("s", &s), m.Bind("seen", &seen), m.Bind("text", &text);
                }))
                return;
        }
        const float scale = uistyle::readingScale(k);
        const int wide = int(std::ceil(measure(words, 13 * scale, true) + 24 * scale));
        const int high = int(std::ceil(26 * scale));
        int x = (targetW - wide) / 2, y = int(float(targetH) * 0.78f);
        if (bag) x = bag->x + bag->w - wide, y = bag->y - high - int(6 * scale);
        uikit::put(doc, "w", w, float(wide));
        uikit::put(doc, "h", h, float(high));
        uikit::put(doc, "s", s, scale);
        uikit::put(doc, "seen", seen, std::clamp(float(until - t) / 400.0f, 0.0f, 1.0f));
        uikit::put(doc, "text", text, words);
        doc.place(std::clamp(x, 0, std::max(0, targetW - wide)), std::clamp(y, 0, std::max(0, targetH - high)));
        doc.show(true);
    }
};

// 3.0.11-beta.113: this character's «★» things, kept in a file for each name; read when another character plays
struct Stars {
    std::set<int> ids;
    std::string who;

    static std::string file() { return layout::join(gameDir(), layout::kItemsStarred); }

    const std::set<int>& now() {
        const std::string name = readOwnName();
        if (name != who) {
            who = name;
            std::string text;
            readTextFile(file(), text);
            ids = iw::starredOf(text, who);
        }
        return ids;
    }
    void toggle(int id) {
        now();
        if (who.empty()) return;  // no character known
        const bool on = ids.erase(id) == 0;
        if (on) ids.insert(id);
        std::string text;
        readTextFile(file(), text);
        if (!writeFileAtomic(file(), iw::withStarred(text, who, ids)))
            LOG_INFO("items: %s cannot be written", file().c_str());
        LOG_INFO("items: #%d %s «★»", id, on ? "into" : "out of");
    }
};
Stars& stars() {
    static Stars s;
    return s;
}

struct State final : ThingsWindow {
    State() : ThingsWindow(Win::Items, kKept, kAbout) {}

    int worn = 0;               // the gear worn: it holds places of the bag
    std::set<int> unseen;       // the places of those come since, till pointed at: «нове»
    Toast toast;
    bool toasts = true;         // [interface] item_toast
    gamewnd::Hidden pickedBox;
    bool boxTold = false;
    bool bonuses = false;       // [interface] gear_bonuses
    std::string wornTold;       // the log's
    int bonusesTold = -1, gainsTold = 0;
    int asked = 0;              // the place of what is used on a second double click, when that was asked
    uint64_t askedAt = 0;
    struct Answer {
        iw::Flash flash;
        uint64_t since;
    };
    std::vector<Answer> answers;  // the cells of those used just now
    iw::WearWatch wear;           // 3.0.18-beta.224 (R-5K5NRW): a wear's waits for what the server says of it
    iw::Flash wearFlash;

    // ---- its things ----

    void readThings() override {
        items.clear();
        infos.clear();
        std::vector<gearcompare::Worn> gear;
        const uint32_t arrows = read32(kArrowsNow);
        for (const gameitem::Thing& t : gameitem::list(kList)) {
            if (!t.index || !t.id) continue;
            if (t.worn && !(t.worn & kArrowsFlag)) {
                gear.push_back(wornOf(t));
                continue;
            }
            iw::Item it = itemOf(t);
            it.worn = arrows && uint32_t(it.index) == arrows;
            it.fresh = unseen.count(it.index) > 0;
            items.push_back(std::move(it));
            infos.push_back(t.at);
        }
        worn = int(gear.size());
        compare(gear);
        for (auto u = unseen.begin(); u != unseen.end();)  // gone from the bag, or worn: no longer new
            u = atPlace(*u) ? std::next(u) : unseen.erase(u);
        charstatus::Status st;
        if (!readOwnStatus(st)) return;
        const buffs::Timers& icons = buffoverlay::timers();
        show.overweight = icons.on(36) ? 2 : icons.on(35) ? 1 : 0;  // the server's word on it
        show.weight = st.weight, show.weightMost = st.weightMost, show.zeny = st.zeny;
    }
    bool stale() const override { return items.empty(); }
    std::optional<stashbook::Kind> keptAs() const override { return stashbook::Kind::Bag; }

    gearcompare::Worn wornOf(const gameitem::Thing& t) const {
        gearcompare::Worn w;
        w.id = t.id;
        w.refine = t.refineRaw > 0 && t.refineRaw <= 99 ? t.refineRaw : 0;
        w.name = (w.refine ? "+" + std::to_string(w.refine) + " " : "") + clienttables::itemWords(t.id, true, codePage);
        std::copy(std::begin(t.cards), std::end(t.cards), w.cards.begin());
        return w;
    }

    // 3.0.11-beta.285 (the owner's feature 13): the bag's gear against the worn, in its tips
    void compare(const std::vector<gearcompare::Worn>& gear) {
        std::string now = std::to_string(gear.size()) + ":";
        for (const gearcompare::Worn& w : gear)
            now += " " + std::to_string(w.id) + (gearcompare::find(w.id) ? "" : "?") + "+" + std::to_string(w.refine);
        if (now != wornTold)
            LOG_INFO("items: the worn gear for the comparison - %s (? not in the gear table)", now.c_str());
        wornTold = now;
        const gearcompare::Texts t{say(Text::ItemsCompareInstead), say(Text::ItemsCompareNone),
                                   say(Text::ItemsCompareSlots)};
        const gearcompare::BonusTexts bt{
            say(Text::ItemsBonusBetter), say(Text::ItemsBonusWorse), say(Text::ItemsBonusPerfectDodge),
            say(Text::ItemsBonusCritDamage), say(Text::ItemsBonusRanged), say(Text::ItemsBonusCast),
            say(Text::ItemsBonusHeal), say(Text::ItemsBonusHpRegen), say(Text::ItemsBonusSpRegen)};
        int told = 0;
        for (iw::Item& it : items) {
            if (!it.identified || !it.location) continue;
            it.compare = gearcompare::line(it.id, it.refine, gear, t);
            if (!bonuses) continue;
            const gearcompare::BonusLines lines = gearcompare::bonusLines(
                it.id, {it.cards[0], it.cards[1], it.cards[2], it.cards[3]}, gear, bt);
            it.gains = lines.better, it.losses = lines.worse;
            told += !lines.better.empty() || !lines.worse.empty();
        }
        if (bonuses && told != bonusesTold)
            LOG_INFO("items: the gear's bonuses against the worn - %d things tell some ([interface] gear_bonuses)",
                     told);
        if (bonuses) bonusesTold = told;
    }

    void came(const packets::Pickup& p) {
        const std::string name = clienttables::itemWords(p.item, true, codePage);
        unseen.insert(int(p.index));
        toast.tell("+" + std::to_string(p.amount) + " " + name);
        readAt = 0;
        if (gainsTold++ >= kMostGains) return;
        LOG_INFO("items: %s #%d x%d came into the bag (its place %d, the server's kind %d) - «Речі» shows it under "
                 "«%s»%s",
                 name.c_str(), int(p.item), int(p.amount), int(p.index), int(p.type),
                 tabWords().tabs[int(iw::tabOf(p.type))].c_str(), shown ? ", open now" : "");
    }
    void pointedAt(const iw::Item& it) override {
        if (unseen.erase(it.index)) readAt = 0;
    }

    // The game's own box of a thing picked up not drawn: the toast stands for it
    void gameDraws() override {
        const uint32_t box = kPickedBox.now();
        if (toasts && box && !boxTold && read32(box + gamewnd::kShown)) {
            boxTold = true;
            LOG_INFO("items: the game's box of a thing picked up hidden - «+N …» stands for it "
                     "([interface] item_toast)");
        }
        pickedBox.hold(box, toasts, nullptr);
    }

    // ---- where they go ----

    bool lights(windrag::Kind dragged) const override {
        return dragged == windrag::Kind::Worn || dragged == windrag::Kind::Stored || dragged == windrag::Kind::Carted;
    }
    std::optional<Kind> way() const override {
        if (storagewin::window().shown) return Kind::ToStorage;
        return cartwin::window().shown ? std::optional(Kind::ToCart) : std::nullopt;
    }
    std::optional<Kind> wayOver(std::optional<Win> under) const override {
        if (under == Win::Storage) return Kind::ToStorage;
        return under == Win::Cart ? std::optional(Kind::ToCart) : std::nullopt;
    }
    bool picksAll() const override { return !storagewin::window().shown; }  // the storage's own first

    // 3.0.26-beta.7 (the chat's way B): Shift and a click with nothing to pick for - its «[Name]» at the end of the
    // chat's line, a link to «Довідник» there; a double click's second press does nothing more
    bool pressedOn(const iw::Item& it, UINT m) override {
        if (way() || GetKeyState(VK_SHIFT) >= 0) return false;
        if (m == WM_LBUTTONDBLCLK) return chatwin::takesWords();
        return chatwin::putIntoLine("[" + clienttables::itemWords(it.id, it.identified, codePage) + "]");
    }

    void letGo(const iw::Item& it, std::optional<Kind> to) override {
        if (to) return ThingsWindow::letGo(it, to);
        const char* did = "let go through the game's own drop";
        if (cursorOverWorld()) {
            did = "onto the ground, our own packet";
            const uint16_t place = uint16_t(it.index);
            if (it.count > 1)
                askcardwin::askCount(say(Text::CountDrop), it.count,
                                     [place](int n) { itemnet::drop(place, uint32_t(n)); });
            else itemnet::drop(place, 1);
        } else {  // onto a window of the game's, or a part of ours it knows (win/world_mouse): the hotbar, the gear
            int x = 0, y = 0;
            if (!readGameCursor(x, y) || !gamemode::tell(kDrag, it.index, it.count)) did = "left";
            else gamemode::tell(kLetGo, x, y);
        }
        if (tell()) LOG_INFO("items: #%d x%d dragged - %s", it.id, it.count, did);
    }

    // ---- used ----

    void use(int cell, const char* how) override {
        const iw::Item* it = shownAt(cell);
        if (!it) return;
        readAt = 0;
        if (storagewin::window().shown) return send(*it, Kind::ToStorage, how);
        if (tradewin::window().shown) {
            const bool put = tradewin::put(it->index, it->count);
            if (tell()) LOG_INFO("items: %s - #%d x%d %s", how, it->id, it->count, put ? "offered" : "not offered");
            return;
        }
        const iw::Use kind = iw::useOf(*it);
        const uint64_t t = GetTickCount64();
        if (kind == iw::Use::Confirm && !(asked == it->index && t - askedAt < kConfirmMs)) {
            asked = it->index, askedAt = t;
            if (tell()) LOG_INFO("items: %s - #%d asked once, again to use it", how, it->id);
            return;
        }
        asked = 0;
        const char* did = useNow(*it, kind);
        if (tell()) LOG_INFO("items: %s - #%d (kind %d) %s", how, it->id, it->type, did);
        if (kind != iw::Use::None) answer(*it, kind, cell - show.scroll * layout.columns, t);
    }

    // As the game's own window: used, worn, arrows worn; a card is put into a slot by the game, its list comes first
    static const char* useNow(const iw::Item& it, iw::Use kind) {
        const uint16_t place = uint16_t(it.index);
        switch (kind) {
            case iw::Use::Use:
            case iw::Use::Confirm: return wordsOf(itemnet::use(place), "used");
            case iw::Use::Wear:
            case iw::Use::Ammo: return wordsOf(itemnet::equip(place, uint16_t(it.location)), "worn");
            case iw::Use::Card: return gamemode::tell(kCard, it.index, 0) ? "to be put into a slot" : "not put";
            case iw::Use::None: break;
        }
        return "is not used";
    }
    static const char* wordsOf(itemactions::Result r, const char* done) {
        switch (r) {
            case itemactions::Result::Sent: return done;
            case itemactions::Result::Busy: return "waits for the one before";
            case itemactions::Result::NotConnected: return "not sent: no map server connection";
            case itemactions::Result::NothingToMove: break;
        }
        return "not sent: nothing there";
    }

    // 3.0.11-beta.44: its cell answers - a ring, its word rising
    void answer(const iw::Item& it, iw::Use kind, int cell, uint64_t t) {
        iw::Flash f;
        if (cell >= 0 && cell < int(layout.cells.size())) f.cell = layout.cells[size_t(cell)];
        f.icon = it.icon;
        if (kind != iw::Use::Card) f.label = "\xE2\x88\x92" "1";  // a minus sign
        if (kind == iw::Use::Wear || kind == iw::Use::Ammo) {
            wearFlash = f;
            wear.asked(it.index, kind == iw::Use::Ammo, t);
        } else if (f.cell.w > 0) {
            answers.push_back({f, t});
        }
    }

    void eachFrame(uint64_t t) override {
        const auto there = [this](bool worn) {
            return [this, worn](int place) {
                const iw::Item* it = atPlace(place);
                return it && it->worn == worn;
            };
        };
        const iw::WearWatch::Answer said =
            wear.waiting() ? wear.check(there(false), there(true), t) : iw::WearWatch::Answer::None;
        if (said != iw::WearWatch::Answer::None) {
            const bool on = said == iw::WearWatch::Answer::Worn;
            wearFlash.label = say(on ? Text::ItemsWorn : Text::ItemsNotWorn);
            wearFlash.rgb = on ? 0x5FD08A : 0xFF6B5E;
            if (wearFlash.cell.w > 0) answers.push_back({wearFlash, t});
            if (!on && tell()) LOG_INFO("items: not worn - the server refused it (the game's own words say why)");
        }
        show.flashes.clear();
        for (auto a = answers.begin(); a != answers.end();) {
            a->flash.t = float(t - a->since) / iw::kFlashMs;
            if (a->flash.t >= 1) {
                a = answers.erase(a);
            } else {
                show.flashes.push_back(a->flash);
                ++a;
            }
        }
    }

    // ---- its words ----

    iw::Texts words() const override {
        iw::Texts t = tabWords();
        t.title = itemui::bagTitle(say(Text::ItemsTitle), int(items.size()), worn);
        t.hotkey = "Alt+E";
        t.fresh = say(Text::ItemsFresh);
        t.worn = say(Text::ItemsWorn);
        t.weight = say(Text::CharWeight);
        t.keys = say(itemui::hintOf(itemui::Window::Items));
        const auto by = [this](Text mouse, Text pad) {  // the controller's words begin with its button
            return padNow ? std::string(uapad::buttonLabel(0)) + ": " + say(pad) : say(mouse);
        };
        t.use = by(Text::ItemsUse, Text::ItemsPadUse);
        t.wear = by(Text::ItemsWear, Text::ItemsPadWear);
        t.card = by(Text::ItemsCard, Text::ItemsPadCard);
        if (storagewin::window().shown) t.all = by(Text::ItemsToStorage, Text::ItemsPadToStorage);
        else if (tradewin::window().shown) t.all = by(Text::ItemsToTrade, Text::ItemsPadToTrade);
        if (padNow) t.info = settings::fmt(say(Text::ItemsPadMore), {uapad::buttonLabel(2), uapad::buttonLabel(3)});
        return t;
    }
    std::string pickedWords(size_t n) const override {
        return settings::fmt(say(Text::PickedPut), {std::to_string(n)});
    }
};

State& state() {
    static State s;
    return s;
}

}  // namespace

ThingsWindow& window() { return state(); }

void frame(HWND game, bool on, unsigned codePage, double k, int w, int h, bool toast) {
    State& s = state();
    s.toasts = toast;
    s.frame(game, on, codePage, k, w, h);
    s.toast.frame(on && toast, k, w, h, s.shown ? &s.layout : nullptr);
}

void packet(const packets::Event& e) {
    if (const auto* p = std::get_if<packets::Pickup>(&e); p && p->ok) state().came(*p);
}

void setGearBonuses(bool on) {
    State& s = state();
    if (on == s.bonuses) return;
    s.bonuses = on;
    s.readAt = 0;  // the tips told anew at once
    LOG_INFO("items: [interface] gear_bonuses = %d", on ? 1 : 0);
}

bool open() {
    if (kAbout.game.now()) return true;
    if (!inGameWorld()) return false;
    gamewnd::make(kGameWindow);
    const bool made = kAbout.game.now() != 0;
    LOG_INFO("items: the game's «Речі» window %s beside another", made ? "made" : "not made");
    return made;
}

const std::set<int>& starredIds() { return stars().now(); }

void toggleStar(int id) { stars().toggle(id); }

void putAll(iw::Tab tab, const char* how) {
    state().queue(Kind::ToStorage, iw::toPut(state().items, tab), how);
}

const std::vector<iw::Item>& lastBag() { return state().items; }

}  // namespace uagfx::win::itemswin
