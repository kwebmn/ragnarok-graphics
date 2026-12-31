#include "win/pick_card.hpp"

#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "core/hotbar_panel.hpp"
#include "core/item_window.hpp"
#include "core/pick_card.hpp"
#include "core/reference_index.hpp"
#include "core/settings/strings.hpp"
#include "core/skill_info.hpp"
#include "core/text_field.hpp"
#include "pad/core/config/bindings.hpp"
#include "pad/win/runtime.hpp"
#include "win/chances_watch.hpp"
#include "win/chat_window.hpp"
#include "win/client_tables.hpp"
#include "win/code_page.hpp"
#include "win/game_camera.hpp"
#include "win/game_files.hpp"
#include "win/game_item.hpp"
#include "win/game_memory.hpp"
#include "win/game_mode.hpp"
#include "win/game_wnd.hpp"
#include "win/info_card.hpp"
#include "win/live_card.hpp"
#include "win/log.hpp"
#include "win/paths.hpp"
#include "win/updates_hook.hpp"
#include "win/words.hpp"

namespace uagfx::win::pickcardwin {
namespace {

namespace pc = uagfx::pickcard;
using settings::Text;

// 3.0.11-beta.261 (the tester: «телепорт в старому стилі»): Menu - a skill's menu (UI window 0x27: Teleport's and Warp
// Portal's places from 0x011c); its list a vector of 16-byte strings (+0x6C its first, +0x70 past the last; a
// string's words at +4, its length +8), the chosen row in its list box (+0x60, the box's +100), the skill at +0x64;
// the game puts «cancel» last (left out here: the card's own cancel sends it)
// 3.0.11-beta.263 (the tester: «подивитися по коду які вміння генерують меню (крафт стріл, крафт поушенів і т.д) і всі
// поміняти проактивно»): the skills' other lists - Weapon Repair's (0x01FC, UI window 0x6B), the upgrade's (0x0221,
// 0x6F), Forging's and Pharmacy's (0x018D, 0x4F) with their rows in a list box as Menu's (its words +0x58 / +0x5C,
// 16-byte strings); Arrow Crafting's and cooking's (0x01AD / 0x025A, 0x5E: cooking when its +0x98 is 2) and the
// incubator's eggs (0x01A6, 0x5A) with things' nodes as the magnifier's.
// 3.0.11-beta.295 (the owner: «Меню Auto Spell — надо сделать»): Auto Spell's (0x01CD, UI window 0x63 at the
// manager's +0x1C8, class 0x699FF8, SendMsg 0x48A7B0): its skills' numbers a vector (+0x9C first, +0xA0 past the last,
// message 0x1F adds one), the chosen row +0x68; OK 0x76 sends mode message 0xB1 with the chosen skill, 0x77 closes
// 3.0.18-beta.1 (the owner: «отложенные окна ... делай»): Change Cart's (UI window 0x5F at the manager's +0x1C4,
// class 0x699F60, SendMsg 0x48A0B0) - a button a cart, each sending the game mode's message 0xA7 with its number
// (packet 0x01AF); the carts by the base level as the game's window offers them (FUN_00489470: 1 to 40 one, 41-65
// two, 66-80 three, 81-90 four, 91 on five). No chosen place of its own: the card keeps the choice
enum class Kind : uint8_t { Identify, Compound, Menu, Repair, Upgrade, Produce, Arrows, Eggs, AutoSpell, Cart };
bool boxed(Kind k) { return k == Kind::Menu || k == Kind::Repair || k == Kind::Upgrade || k == Kind::Produce; }
// uaRO.exe's: each of the windows and what the log calls it; their list (a std::list of ITEM_INFOs), the chosen place
// (-1 none)
struct GamePick {
    Kind kind;
    gamewnd::Known window;
    const char* what;
};
constexpr GamePick kPicks[] = {
    {Kind::Identify, {gamewnd::kManager + 0xAC, 0x699118, 0x47C580}, "picks: the game's magnifier window"},
    {Kind::Compound, {gamewnd::kManager + 0xB8, 0x6991B0, 0x47CF20}, "picks: the game's card window"},
    {Kind::Menu, {gamewnd::kManager + 0xBC, 0x698FE8, 0x47AB10}, "picks: the game's skill menu"},
    {Kind::Repair, {gamewnd::kManager + 0xB0, 0x69BCE8, 0x4C4B70}, "picks: the game's repair window"},
    {Kind::Upgrade, {gamewnd::kManager + 0xB4, 0x69BD80, 0x4C5550}, "picks: the game's upgrade window"},
    {Kind::Produce, {gamewnd::kManager + 0x19C, 0x69BE18, 0x4C5EB0}, "picks: the game's making window"},
    {Kind::Arrows, {gamewnd::kManager + 0x1C0, 0x699E30, 0x488E00}, "picks: the game's arrows or cooking window"},
    {Kind::Eggs, {gamewnd::kManager + 0x1B8, 0x699D98, 0x4888E0}, "picks: the game's incubator window"},
    {Kind::AutoSpell, {gamewnd::kManager + 0x1C8, 0x699FF8, 0x48A7B0}, "picks: the game's Auto Spell window"},
    {Kind::Cart, {gamewnd::kManager + 0x1C4, 0x699F60, 0x48A0B0}, "picks: the game's cart change window"}};
constexpr uint32_t kBaseLevel = 0x771F94;
constexpr int kCartMsg = 0xA7, kCartWindow = 0x5F;
// 3.0.27-beta.65 (R-39V6J2: the game's crash at its 0x6721DC as the making's list was cancelled): the making's message
// (packet 0x018E: the thing, 0 - cancelled, and its materials) reads three things; the window's own cancel gives it one
// on its stack, the next two whatever lies past it
constexpr int kMakeMsg = 0x8F, kProduceWindow = 0x4F;
int g_cartChosen = -1;  // the card's choice in the cart's window (it has none of its own)
constexpr size_t kMostTyped = 40;  // 3.0.24-beta.24: the search's letters
constexpr uint32_t kBoxFirst = 0x58, kBoxPast = 0x5C, kArrowsWhat = 0x98;
constexpr uint32_t kSpellsFirst = 0x9C, kSpellsPast = 0xA0;  // .295: Auto Spell's skills
constexpr uint32_t kSkillNames = 0x74B9AC;  // the game's AEGIS names by skill number (win/skill_window)
constexpr int kMostSkill = 3000;
constexpr uint32_t kMenuFirst = 0x6C, kMenuPast = 0x70, kMenuBox = 0x60, kMenuBoxChosen = 100, kMenuSkill = 0x64;
constexpr uint32_t kList = 0x7C, kChosen = 0x68;

// 3.0.18-beta.87 (live windows, group 2): a list to pick from a live window - rows with their icons, a click
// picks, twice OKs
const char* kLive = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lw pkw" data-style-background-color="ground">
<div class="head"><span class="title">{{title}}</span></div>
<div class="msg" data-if="message != ''">{{message}}</div>
<ua-field class="field ctl" data-if="searchable" data-class-typing="typing" data-event-click="pk_search()"><span
  class="ph" data-if="search == '' && !typing">{{searchWord}}</span>{{search}}<span class="caret"
  data-if="typing" data-class-off="!caretOn"></span></ua-field>
<div class="list"><div class="row ctl" data-for="e : entries" data-class-on="e.index == selected"
  data-event-click="pk_choose(e.index)"
  data-event-dblclick="pk_ok()" data-event-mousedown="pk_card(e.index)"><img data-if="e.icon != ''"
  data-attr-src="e.icon"/><div class="pwho"><span class="name" data-style-color="e.colour">{{e.name}}</span><span
  class="inside"
  data-if="e.inside != ''">{{e.inside}}</span></div></div>
<div class="hint" data-if="entries.size == 0">{{empty}}</div></div>
<div class="hint" data-if="hint != ''">{{hint}}</div>
<div class="btns"><div class="btn ctl" data-event-click="pk_cancel()">{{cancel}}</div>
<div class="btn main ctl" data-class-off="selected == -1" data-event-click="pk_ok()">{{ok}}</div></div>
<div id="ring" class="ring"></div>
</body></rml>)RML";
struct EntryView {
    Rml::String name, icon, inside, colour = "#eef2f8";
    int index = 0;  // 3.0.24-beta.24: its place in the game's list (a search shows some)
    bool operator==(const EntryView& o) const {
        return name == o.name && icon == o.icon && inside == o.inside && colour == o.colour && index == o.index;
    }
};

struct State : LiveCard {
    State() : LiveCard(winstack::Win::Pick) {}
    gamewnd::Hidden game;
    std::vector<EntryView> views;
    uaui::Pictures icons;
    Rml::String title, message, ok, cancel, empty, hint;
    int selected = -1;
    // 3.0.24-beta.24 (the spec's «Вибір речі»: «поиск по названию»): a list of more than 6 rows has a search field
    Rml::String search, searchWord;
    bool searchable = false, typing = false, caretOn = false;
    WPARAM skipChar = 0;  // the character a key that stopped the typing brings, not the game's
    unsigned codePage = 0;
    Kind kind = Kind::Identify;
    uint32_t window = 0;  // the game's window shown now
    std::vector<pc::Entry> entries;
    int told = 0;
};

State& state() {
    static State s;
    return s;
}

void setTyping(State& s, bool on) { uikit::put(s.live.doc, "typing", s.typing, on); }
void setSearch(State& s, const std::string& text) { uikit::put(s.live.doc, "search", s.search, text); }

// Where the game keeps the chosen row (0: nowhere)
uint32_t chosenAt(uint32_t window, Kind kind) {
    if (kind == Kind::Cart) return 0;
    if (!boxed(kind)) return window + kChosen;
    const uint32_t box = read32(window + kMenuBox);
    return box ? box + kMenuBoxChosen : 0;
}

int32_t chosenOf(uint32_t window, Kind kind) {
    if (kind == Kind::Cart) return g_cartChosen;
    const uint32_t at = chosenAt(window, kind);
    return at ? int32_t(read32(at)) : -1;
}

// The one up; null: none
const GamePick* gamePick(uint32_t& window) {
    for (const GamePick& g : kPicks)
        if ((window = g.window.now()) != 0) return &g;
    return nullptr;
}

// 3.0.19-beta.1 (the testers: «тут код карти прописує, а встарому назви»): the client's names of maps
// (data\mapnametable.txt) as the game finds the file, else our reader of its archives; looked for again in 10 s while
// none read (the game's files busy while a map loads)
const std::map<std::string, std::string>& clientMapNames() {
    static std::map<std::string, std::string> names;
    static ULONGLONG at = 0;
    if (!names.empty() || (at && GetTickCount64() - at < 10000)) return names;
    at = GetTickCount64();
    std::string text;
    if (!readGameFile("data\\mapnametable.txt", text)) {
        gamefiles::Reader files(gameDir());
        std::vector<uint8_t> bytes;
        if (files.read("data\\mapnametable.txt", bytes, nullptr)) text.assign(bytes.begin(), bytes.end());
    }
    names = refindex::mapNames(text);
    LOG_INFO("picks: %zu names of maps from the client's mapnametable.txt (Warp Portal's and Teleport's rows)",
             names.size());
    return names;
}

std::vector<pc::Entry> readMenu(uint32_t window, unsigned codePage, bool box) {
    std::vector<pc::Entry> out;
    const uint32_t list = box ? read32(window + kMenuBox) : window;  // .263: the list box's own words
    if (!list) return out;
    const uint32_t first = read32(list + (box ? kBoxFirst : kMenuFirst)),
                   past = read32(list + (box ? kBoxPast : kMenuPast));
    if (!first || past <= first || (past - first) / 16 > 64) return out;
    for (uint32_t at = first; at < past; at += 16) {
        char buf[65] = {};
        const uint32_t words = read32(at + 4), len = read32(at + 8);
        if (words && len) readGame(words, buf, std::min<uint32_t>(len, 64));
        std::string name = buf;
        if (at + 16 >= past && name == "cancel") break;  // the game's own last row
        for (const char* end : {".gat", ".rsw"})  // Teleport's save point: its map's name
            if (name.size() > 4 && name.compare(name.size() - 4, 4, end) == 0) name.resize(name.size() - 4);
        pc::Entry e;
        e.name = name.empty() ? "-" : utf8Of(widened(name, codePage));
        if (!box) {  // 3.0.19-beta.1: Teleport's and Warp Portal's maps by the client's names, the code under each
            const pc::Place p = pc::placeOf(clientMapNames(), name);
            if (!p.code.empty()) e.name = p.name, e.inside = p.code;
        }
        out.push_back(std::move(e));
    }
    return out;
}

std::string readText(uint32_t at) {
    char buf[64] = {};
    if (!at || !readGame(at, buf, sizeof buf - 1)) return "";
    return buf;
}

// .295: Auto Spell's skills - a skill's name (the server's, English) and its icon (its AEGIS name in small letters)
std::vector<pc::Entry> readSpells(const State& s, uint32_t window) {
    std::vector<pc::Entry> out;
    const uint32_t first = read32(window + kSpellsFirst), past = read32(window + kSpellsPast);
    if (!first || past <= first || (past - first) / 4 > 16) return out;
    const uint32_t names = read32(kSkillNames);
    const bool known = names && readText(read32(names + 4)) == "NV_BASIC";
    for (uint32_t at = first; at < past; at += 4) {
        const int id = int(read32(at));
        std::string aegis = known && id > 0 && id < kMostSkill ? readText(read32(names + 4 * uint32_t(id))) : "";
        if (aegis.rfind("Skill not defined", 0) == 0) aegis.clear();
        const char* named = skillinfo::name(id);
        pc::Entry e;
        e.name = *named ? std::string(named) : !aegis.empty() ? aegis : "#" + std::to_string(id);
        if (!aegis.empty())
            e.icon = clienttables::icon(hotbar::lowered(aegis), itemwin::iconSide(s.scale) * 7 / 8, 4 * s.scale);
        out.push_back(std::move(e));
    }
    return out;
}

// 3.0.18-beta.1: the carts the base level has, as the game's window counts them
std::vector<pc::Entry> readCarts() {
    const uint32_t level = read32(kBaseLevel);
    const int count = level >= 91 ? 5 : level >= 81 ? 4 : level >= 66 ? 3 : level >= 41 ? 2 : 1;
    std::vector<pc::Entry> out;
    for (int k = 1; k <= count; ++k) {
        pc::Entry e;
        e.name = settings::fmt(say(Text::PickCartRow), {std::to_string(k)});
        out.push_back(std::move(e));
    }
    return out;
}

std::vector<pc::Entry> readList(const State& s, uint32_t window) {
    if (s.kind == Kind::AutoSpell) return readSpells(s, window);
    if (s.kind == Kind::Cart) return readCarts();
    if (boxed(s.kind)) {
        std::vector<pc::Entry> rows = readMenu(window, s.codePage, s.kind != Kind::Menu);
        if (s.kind == Kind::Produce)  // 3.0.25-beta.23 (RO Classic+ 7): Pharmacy's chance under each potion ("" off)
            for (size_t i = 0; i < rows.size(); ++i) rows[i].inside = chancewatch::pharmacyRow(i, rows.size());
        return rows;
    }
    std::vector<pc::Entry> out;
    for (const gameitem::Thing& t : gameitem::list(window + kList)) {
        pc::Entry e;
        e.name = gameitem::name(t, s.codePage, &e.inside);
        e.info = t.at;
        e.colour = infocardwin::nameHex(t.id, t.raw, uitheme::Group::Items);
        e.refine = t.refine;
        e.icon = clienttables::itemIcon(t.id, itemwin::iconSide(s.scale) * 7 / 8, 4 * s.scale);
        out.push_back(std::move(e));
    }
    return out;
}

std::string titleOf(const State& s) {
    switch (s.kind) {
        case Kind::Identify: return say(Text::PickIdentifyTitle);
        case Kind::Compound: return say(Text::PickCompoundTitle);
        case Kind::Menu: {  // 3.0.11-beta.261: the skill's name over its menu
            const std::string skill = skillinfo::name(int(read32(s.window + kMenuSkill)));
            return skill.empty() ? say(Text::PickMenuTitle) : skill;
        }
        case Kind::Repair: return say(Text::PickRepairTitle);
        case Kind::Upgrade: return say(Text::PickUpgradeTitle);
        case Kind::Produce: return say(Text::PickProduceTitle);
        case Kind::Arrows: {  // .263: Arrow Crafting's window cooks too
            uint16_t what = 0;
            readGame(s.window + kArrowsWhat, &what, 2);
            return say(what == 2 ? Text::PickCookTitle : Text::PickArrowsTitle);
        }
        case Kind::Eggs: return say(Text::PickEggsTitle);
        case Kind::AutoSpell: return "Auto Spell";  // .295: as players call it (the server: «Hindsight»)
        case Kind::Cart: return say(Text::PickCartTitle);
    }
    return "";
}

void choose(State& s, int row) {
    if (!s.window || row < 0 || row >= int(s.entries.size())) return;
    if (s.kind == Kind::Cart) {  // 3.0.18-beta.1: the card's own choice
        g_cartChosen = row;
    } else {
        const uint32_t at = chosenAt(s.window, s.kind);
        if (!at) return;
        write32(at, uint32_t(row));
    }
    uikit::put(s.live.doc, "selected", s.selected, row);
}

void press(State& s, int id) {
    uint32_t window = 0;
    const GamePick* const pick = gamePick(window);
    if (!pick) return;
    const bool ok = id == pc::kOkButton;
    if (ok && chosenOf(window, pick->kind) < 0) return;  // nothing chosen: the game's ignores it
    const uint32_t mode = gamemode::standing();
    if (pick->kind == Kind::Cart) {  // 3.0.18-beta.1: the chosen cart as its button sends it, then the window closed
        if (ok && mode) {
            gamemode::send(mode, kCartMsg, g_cartChosen + 1);
            LOG_INFO("picks: cart %d chosen - the game mode's 0x%X", g_cartChosen + 1, unsigned(kCartMsg));
        }
        gamewnd::remove(kCartWindow);
        g_cartChosen = -1;
        return;
    }
    if (pick->kind == Kind::Produce && !ok && mode) {
        alignas(8) static const uint8_t kNothing[3 * iteminfo::kSize] = {};
        if (s.told++ < 30) LOG_INFO("picks: cancel - the game mode's 0x%X with no thing", unsigned(kMakeMsg));
        gamemode::send(mode, kMakeMsg, 0, int(uintptr_t(kNothing)));
        gamewnd::remove(kProduceWindow);
        return;
    }
    if (s.told++ < 30) LOG_INFO("%s: %s - its 0x%X", pick->what, ok ? "OK" : "cancel", unsigned(id));
    gamewnd::press(window, id);
}

// What the markup shows of it; `padNow`: played with the controller - its buttons in the hint
void fill(State& s, bool padNow) {
    const bool searchable = pc::searchable(s.entries.size()) || !s.search.empty();  // 3.0.24-beta.24
    if (!searchable) setSearch(s, ""), setTyping(s, false);
    std::vector<EntryView> views;
    for (const int at : pc::shownOf(s.entries, s.search)) {
        const pc::Entry& e = s.entries[size_t(at)];
        EntryView v;
        v.index = at;
        v.name = e.refine > 0 ? "+" + std::to_string(e.refine) + " " + e.name : e.name;
        v.inside = e.inside;
        v.colour = e.colour;
        v.icon = s.icons.of(e.icon);
        views.push_back(std::move(v));
    }
    uikit::put(s.live.doc, "entries", s.views, std::move(views));
    const bool identify = s.kind == Kind::Identify, compound = s.kind == Kind::Compound;
    const std::string ok = say(identify ? Text::PickIdentifyOk : compound ? Text::PickCompoundOk : Text::PickMenuOk);
    const std::string cancel = say(Text::MsgCancel);
    const std::string hint =
        !padNow ? say(Text::ThingCardTip)  // 3.0.18-beta.142: Y the thing's card
                : std::string(uapad::buttonLabel(0)) + ": " + ok + " \xC2\xB7 " + uapad::buttonLabel(3) + ": " +
                      say(Text::VendPadCard) + " \xC2\xB7 " + uapad::buttonLabel(1) + ": " + cancel;
    uikit::Values(s.live.doc)(s.title, titleOf(s))(
        s.message, say(identify ? Text::PickIdentifyHint : compound ? Text::PickCompoundHint : Text::PickMenuHint))(
        s.ok, ok)(s.cancel, cancel)(s.empty, say(Text::PickEmpty))(s.hint, hint)(s.searchable, searchable)(
        s.searchWord, say(Text::ItemsSearch))(s.caretOn, s.typing && (GetTickCount64() / 530) % 2 == 0);
}

}  // namespace

void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight) {
    State& s = state();
    s.codePage = codePage;
    s.turn(on, "picks: [interface] picks");
    s.make("pick", kLive, [&s](Rml::DataModelConstructor& m) {
        uikit::rows<EntryView>(m, "inside", &EntryView::inside, "colour", &EntryView::colour, "name", &EntryView::name,
                               "icon", &EntryView::icon, "index", &EntryView::index);
        m.Bind("entries", &s.views);
        m.Bind("title", &s.title);
        m.Bind("message", &s.message);
        m.Bind("ok", &s.ok);
        m.Bind("cancel", &s.cancel);
        m.Bind("empty", &s.empty);
        m.Bind("hint", &s.hint);
        m.Bind("selected", &s.selected);
        m.Bind("searchable", &s.searchable);  // 3.0.24-beta.24: the search
        m.Bind("typing", &s.typing);
        m.Bind("caretOn", &s.caretOn);
        m.Bind("search", &s.search);
        m.Bind("searchWord", &s.searchWord);
        uikit::on(m, "pk_search", [&s] { setTyping(s, true); });
        uikit::on(m, "pk_choose", [&s](int row) {
            setTyping(s, false);  // 3.0.24-beta.24: a row clicked - the search stops typing
            choose(s, row);
        });
        uikit::on(m, "pk_card", [&s](Rml::Event& e, int row) {  // 3.0.18-beta.142: a right click - the thing's card
            if (e.GetParameter<int>("button", 0) == 1 && row >= 0 && size_t(row) < s.entries.size())
                infocardwin::showItem(s.entries[size_t(row)].info);
        });
        uikit::on(m, "pk_ok", [&s] { press(s, pc::kOkButton); });
        uikit::on(m, "pk_cancel", [&s] { press(s, pc::kCancelButton); });
    });
    const bool world = inGameWorld();
    uint32_t window = 0;
    const GamePick* const pick = world ? gamePick(window) : nullptr;
    if (world) s.game.hold(window, on, pick ? pick->what : nullptr);
    if (!s.open(on && pick, game, k, targetWidth, targetHeight)) {
        s.window = 0;
        return;
    }
    s.kind = pick->kind;
    if (std::exchange(s.window, window) != window) {  // another list: its own choice, no search yet
        setSearch(s, ""), setTyping(s, false);
        g_cartChosen = -1;
        LOG_INFO("%s - the new card shows it", pick->what);
    }
    s.entries = readList(s, window);
    const int chosen = chosenOf(window, s.kind);
    uikit::put(s.live.doc, "selected", s.selected, chosen < int(s.entries.size()) ? chosen : -1);
    fill(s, uapad::runtime::navLook().shown);
    s.put([&s](int w, int h) { return cardplace::box(w, h, s.targetW, s.targetH); });
    int row = int(s.views.size()) - 1;  // the chosen thing's among those the search keeps, -1 not one of them
    while (row >= 0 && s.views[size_t(row)].index != s.selected) --row;
    s.live.follow(".row", row, s.search);
}

// 3.0.24-beta.24 (the spec's «Вибір речі»: «поиск по названию»): the search's keys while it types - letters in any
// language, Backspace, Delete clears; Enter, Esc, Tab, ↓ stop the typing (Esc then does not close the window); Alt+...
// the game's. 3.0.29-beta.52: past it Enter is the list's OK - of a row in sight (a search may hide the chosen one)
bool key(UINT m, WPARAM wp, LPARAM) {
    State& s = state();
    if (s.skipChar && m == WM_CHAR) {
        const bool skip = wp == s.skipChar;
        s.skipChar = 0;
        if (skip) return true;
    }
    if (!s.shown) return false;
    if (!s.typing) {
        const bool seen = std::any_of(s.views.begin(), s.views.end(),
                                      [&s](const EntryView& v) { return v.index == s.selected; });
        const bool chat = chatwin::engaged() || !chatwin::inputEmpty() || !chatwin::keysToWorld();
        if (m != WM_KEYDOWN || wp != VK_RETURN || !pc::enterPicks(seen ? s.selected : -1, s.typing, chat)) return false;
        press(s, pc::kOkButton);
        return true;
    }
    if (m == WM_KEYDOWN || m == WM_SYSKEYDOWN) {
        if (GetKeyState(VK_MENU) < 0) return false;
        switch (wp) {
            case VK_ESCAPE:
            case VK_RETURN:
            case VK_TAB:
            case VK_DOWN:
                setTyping(s, false);
                s.skipChar = wp == VK_ESCAPE ? 27 : wp == VK_RETURN ? 13 : wp == VK_TAB ? 9 : 0;
                return true;
            case VK_BACK: {
                textfield::Field f{s.search, false};
                textfield::backspace(f);
                setSearch(s, f.text);
                s.skipChar = 8;
                return true;
            }
            case VK_DELETE: setSearch(s, ""); return true;
            default: return true;  // every key the search's while it types
        }
    }
    if (m == WM_CHAR && wp >= 32 && wp != 127 && GetKeyState(VK_CONTROL) >= 0) {
        textfield::Field f{s.search, false};
        if (textfield::type(f, typedUtf8(unsigned(wp)), kMostTyped)) setSearch(s, f.text);
        return true;
    }
    return m == WM_KEYUP || m == WM_CHAR || m == WM_DEADCHAR;
}

bool close() {
    State& s = state();
    if (!s.shown) return false;
    press(s, pc::kCancelButton);
    return true;
}

void beforeGameDraw() {
    State& s = state();
    uint32_t window = 0;
    if (!s.on || !inGameWorld()) return;
    if (const GamePick* const pick = gamePick(window)) s.game.hold(window, true, pick->what);
}

void padCommand(PadCommand c) {
    State& s = state();
    if (!s.shown) return;
    const int n = int(s.entries.size());
    switch (c) {
        case PadCommand::Up:  // 3.0.24-beta.30: over the rows a typed search keeps
            choose(s, std::max(0, pc::stepShown(pc::shownOf(s.entries, s.search), s.selected, -1)));
            break;
        case PadCommand::Down:
            choose(s, std::max(0, pc::stepShown(pc::shownOf(s.entries, s.search), s.selected, 1)));
            break;
        case PadCommand::Ok: press(s, pc::kOkButton); break;
        case PadCommand::Cancel: press(s, pc::kCancelButton); break;
        case PadCommand::Card:  // 3.0.18-beta.142
            if (s.selected >= 0 && s.selected < n)
                infocardwin::showItem(s.entries[size_t(s.selected)].info);
            break;
    }
}

LiveCard& card() { return state(); }

}  // namespace uagfx::win::pickcardwin
