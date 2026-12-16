#include "win/chat_window.hpp"
#include "win/carry_icon.hpp"
#include "win/game_memory.hpp"
#include "win/ui_field.hpp"
#include "win/stash_watch.hpp"
#include "win/item_window.hpp"

#include <windowsx.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <vector>

#include "core/card_names.hpp"
#include "core/gear_compare.hpp"
#include "core/char_status.hpp"
#include "core/hotbar_panel.hpp"
#include "core/item_pick.hpp"
#include "core/item_ui.hpp"
#include "core/item_window.hpp"
#include "core/layout.hpp"
#include "core/settings/strings.hpp"
#include "core/ui_style.hpp"
#include "core/window_drag.hpp"
#include "pad/core/config/bindings.hpp"
#include "pad/win/game_window.hpp"
#include "pad/win/runtime.hpp"
#include "win/cart_window.hpp"
#include "win/ask_card.hpp"
#include "win/pad_carry.hpp"
#include "win/buff_overlay.hpp"
#include "win/chances_watch.hpp"
#include "win/client_tables.hpp"
#include "win/info_card.hpp"
#include "win/code_page.hpp"
#include "win/game_camera.hpp"
#include "win/log.hpp"
#include "win/paths.hpp"
#include "win/item_grid_ui.hpp"
#include "win/item_net.hpp"
#include "win/uaui.hpp"
#include "win/world_mouse.hpp"
#include "win/picture_draw.hpp"
#include "win/real_ddraw.hpp"
#include "win/storage_window.hpp"
#include "win/trade_window.hpp"
#include "win/ui_cost.hpp"
#include "win/window_input.hpp"
#include "win/window_shadow.hpp"
#include "win/window_stack.hpp"
#include "win/words.hpp"

namespace uagfx::win::itemswin {
namespace {

namespace iw = uagfx::itemwin;

// uaRO.exe's: the windows' manager's «Речі» (UI window 8, its class's vtable, its SendMsg FUN_004b9df0 - message 6
// with 0x87 its close button - and its drop FUN_004ba530), a window's shown flag; the item card's window (0xC, its
// message 0x18 an ITEM_INFO), MakeWindow FUN_004d42d0
constexpr uint32_t kWindowMgr = 0x727ED8, kItemsAt = kWindowMgr + 0x8C, kItemsClass = 0x69B8A0;
// 3.0.11-beta.186 (the tester: «тут дублюючий інтерфейс»): the game's box of a thing picked up - UI window 0x3A
// (g_windowMgr + 0x16C, 180 x 32 at the top's middle, its class's vtable 0x698960), made and shown by the pickup's
// handler (0x00a0: the chat's line, then MakeWindow 0x3A and its messages 0x4C, 0x24, 0x22)
constexpr uint32_t kNoticeAt = kWindowMgr + 0x16C, kNoticeClass = 0x698960;
constexpr uint32_t kShown = 0x38, kSendMsgSlot = 0x94, kItemsSendMsg = 0x4B9DF0, kDropSlot = 0x2C;
constexpr uint32_t kItemsDrop = 0x4BA530, kMakeWindow = 0x4D42D0;
constexpr int kButtonMsg = 6, kCloseButton = 0x87, kItemCard = 0xC, kShowItem = 0x18;
constexpr int kItemsWindow = 8;  // 3.0.11-beta.115: made for «Склад» (MakeWindow's id)
// The game mode (its SendMsg FUN_005707d0 at vtable + 0x14) and what its window sends it (FUN_004b9a10, FUN_004b98b0):
// a card into a slot, a drag begun (use, wear and arrows our own packets since 3.0.24-beta.20)
constexpr uint32_t kModeNow = 0x74B57C, kModeMsgSlot = 0x14, kModeMsg = 0x5707D0;
constexpr int kCardMsg = 0x88, kDragMsg = 0x11;
// 3.0.11-beta.43: a drag let go - the game mode's message 0x12 (the cursor's x, y), as its frame sends it when the
// button comes up (FUN_00566c80): onto a window of the game's (FUN_004ccef0, the driver's parts through win/
// world_mouse), else the ground's
constexpr int kDropMsg = 0x12;
// The bag: the session's list (a node's next at +0), each node's ITEM_INFO at +8, 72 bytes - its kind +0, where it is
// worn +4, the bag's place +8, worn now +0xC, its count +0x10, its number's words (an std::string: c_str +0x30, its
// length +0x34), identified +0x3C, refine +0x40
constexpr uint32_t kBag = 0x771148 + 0xF1C, kInfo = 8;
constexpr size_t kInfoSize = 0x48, kMostNodes = 256;
// 3.0.11-beta.118 (the owner: «нету стрел»): the arrows worn stay in the bag - their place at 0x772034 (the session's
// +0xEEC, set by 0x013c - the server sends it at the login too, after the stackables' list); the worn gear is not in
// it. 3.0.11-beta.120 (R-4T7N4D: «пишет что одето sleep arrow, хотя одеты обычные»): the place alone - the worn
// 0x8000 the login's list gives stays on those arrows after others are worn (0x013c and 0x00ac never clear it)
constexpr uint32_t kAmmoNow = 0x772034, kAmmoBit = 0x8000;
constexpr ULONGLONG kReadMs = 200, kConfirmMs = 3000, kBlinkMs = 530;
constexpr ULONGLONG kTipMs = 400;  // 3.0.11-beta.51: a cell's tip after this long pointed at (the concept's)
constexpr ULONGLONG kToastMs = 2000;  // 3.0.11-beta.112: the words of a thing come into the bag
constexpr size_t kMostTyped = 72;  // bytes (3.0.18-beta.72: UTF-8 - 24 letters of any language)

using ModeMsgFn = int(__attribute__((thiscall)) *)(uint32_t mode, int msg, int a, int b, int c);
using MakeFn = uint32_t(__attribute__((thiscall)) *)(uint32_t manager, int id);
using DropFn = void(__attribute__((thiscall)) *)(uint32_t self, int x, int y, uint32_t drag);

struct State {
    int wornCount = 0;  // 3.0.24-beta.24: the worn gear read with the bag (it holds bag places)
    iw::BarDrag bar;  // 3.0.18-beta.204: the scroll bar held
    // 3.0.18-beta.156 (the owner: the storage's picks, and so everywhere): the bag's things picked (Ctrl /
    // Shift / Ctrl+A) put together into the storage or the cart when one is open (one a step, a stack all of it)
    itempick::Picked picked;
    std::vector<std::pair<int, int>> putQueue;  // place, count
    bool putToCart = false;
    itempick::Pace putPace;  // 3.0.22-beta.7: the batch's pace - the last one's «how many» answered too
    bool searchAll = false;  // 3.0.18-beta.72: Ctrl+A in the search
    WindowShadow shadow;  // 3.0.11-beta.49
    WindowEdge edge;  // 3.0.11-beta.108: the top of two or more windows (win/window_stack)
    int tipOf = -1;       // 3.0.11-beta.51: the cell pointed at since tipSince
    ULONGLONG tipSince = 0;
    bool on = false, shown = false, hid = false, stateRead = false, skipChar = false;
    bool gearBonuses = false;  // 3.0.27-beta.13 (RO Classic+ idea 18): [interface] gear_bonuses
    unsigned codePage = 0;
    int gainsTold = 0;  // 3.0.11-beta.107: the items come into the bag told the log
    // 3.0.11-beta.112 (question 3 «да»): the things come into the bag (their places) till pointed at - «нове»; the last
    // one's words («+500 Fire Arrow») over the bag, or the screen's lower middle with it closed, for 2 s
    std::set<int> fresh;
    std::set<int> starred;    // 3.0.11-beta.113: the items' numbers in «★» (this character's)
    std::string starredOf;    // whose they are
    std::string toast;
    ULONGLONG toastUntil = 0;
    bool toastOn = true, noticeHidden = false;  // 3.0.11-beta.186: [interface] item_toast; the game's box hidden once
    float toastK = 0, toastScale = 1;
    int toastW = 0, toastH = 0;  // the target's
    bool toastUi = false;  // 3.0.18-beta.24: drawn by uaUI
    itemgridui::Ui grid;  // 3.0.18-beta.27: the window drawn by uaUI
    int gridGen = 0;
    bool gridShown = false;
    float k = 0, scale = 1;
    int targetW = 0, targetH = 0;
    float fx = 0.08f, fy = 0.23f;  // its place: a share of the free room to its left and above it (the concept's)
    std::vector<iw::Item> items;
    std::vector<uint32_t> infos;  // each item's ITEM_INFO in the game's memory (its card's)
    ULONGLONG readAt = 0;
    iw::Show show;
    iw::Layout layout;
    std::vector<int> shownItems;
    std::string key;
    panel::Picture picture;
    uint32_t texture = 0;
    int texW = 0, texH = 0;
    bool upload = false;
    bool moving = false;
    float grabX = 0, grabY = 0;
    int lastCell = -1, armed = 0;
    ULONGLONG lastClick = 0, armedAt = 0;
    int told = 0;
    // 3.0.11-beta.43 (the owner: «не перетаскивается»): a press on an item - a drag of its own once the cursor moved
    // (its icon under the cursor), the game's own drag begun and let go only when the button comes up: a press the
    // driver's part took is kept from the game, so a game's drag begun at the press never saw its button come up
    int press = -1;  // the pressed item (of `items`), -1 none
    float pressX = 0, pressY = 0;
    bool dragging = false;
    int pressesTold = 0;
    std::vector<std::pair<iw::Flash, ULONGLONG>> flashes;  // 3.0.11-beta.44: the uses answered, when
    iw::WearWatch wear;  // 3.0.18-beta.224 (R-5K5NRW): a wear's flash waits for the server's answer
    iw::Flash wearFlash;
    int padFocus = 0;      // 3.0.11-beta.91: the controller's frame (of the shown cells)
    bool padNow = false;   // played with the controller: its frame, its buttons in the tip
    panel::Picture dragIcon;  // the dragged item's icon under the cursor
    const panel::Picture* dragOf = nullptr;
    uint32_t dragTexture = 0;
    int dragW = 0, dragH = 0;
    bool dragUpload = false;
};

State& state() {
    static State s;
    return s;
}

uint32_t rd32(const uint8_t* p, size_t at) {
    uint32_t v = 0;
    std::memcpy(&v, p + at, 4);
    return v;
}

uint32_t gameWindow() {
    const uint32_t w = read32(kItemsAt);
    return w && read32(w) == kItemsClass ? w : 0;
}

// Its shown flag held at 0 while the new one shows it, back after
void hold(State& s, uint32_t window, bool on) {
    if (!window) {
        s.hid = false;
        return;
    }
    if (on) {
        if (read32(window + kShown) && write32(window + kShown, 0) && !s.hid) {
            LOG_INFO("items: the game's «Речі» window hidden for the new one (its shown flag 0)");
            s.hid = true;
        }
    } else if (s.hid) {
        write32(window + kShown, 1);
        s.hid = false;
        LOG_INFO("items: the game's «Речі» window back");
    }
}

bool modeMsg(int msg, int a, int b) {
    const uint32_t mode = read32(kModeNow);
    if (!mode || !inGameWorld() || read32(read32(mode) + kModeMsgSlot) != kModeMsg) return false;
    reinterpret_cast<ModeMsgFn>(uintptr_t(kModeMsg))(mode, msg, a, b, 0);
    return true;
}

void readState(State& s) {
    if (s.stateRead) return;
    s.stateRead = true;
    std::string text;
    if (!readTextFile(layout::join(gameDir(), layout::kItemsState), text)) return;
    float x = 0, y = 0;
    int tab = 0;
    for (size_t at = 0; at < text.size();) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        const std::string line = text.substr(at, end - at);
        at = end + 1;
        if (std::sscanf(line.c_str(), "at %f %f", &x, &y) == 2 && x >= 0 && x <= 1 && y >= 0 && y <= 1) {
            s.fx = x;
            s.fy = y;
        } else if (std::sscanf(line.c_str(), "tabs6 %d", &tab) == 1 && tab >= 0 && tab < iw::kTabs) {
            s.show.tab = iw::Tab(tab);  // 3.0.11-beta.113: the six tabs' («tab» was the three's: «Усе» then)
        }
    }
}

void keepState(const State& s) {
    char text[64];
    std::snprintf(text, sizeof text, "at %.4f %.4f\ntabs6 %d\n", s.fx, s.fy, int(s.show.tab));
    const std::string path = layout::join(gameDir(), layout::kItemsState);
    if (!writeFileAtomic(path, std::string(text))) LOG_INFO("items: %s cannot be written", path.c_str());
}

// 3.0.11-beta.113: this character's starred things, read again when another character plays (3.0.11-beta.115: «Склад»
// marks them too, through starred() / toggleStar())
void readStarred(State& s) {
    const std::string who = readOwnName();
    if (who == s.starredOf) return;
    s.starredOf = who;
    std::string text;
    readTextFile(layout::join(gameDir(), layout::kItemsStarred), text);
    s.starred = iw::starredOf(text, who);
}

// A thing into «★» or out of it, the file written; false: no character known
bool flipStar(State& s, int id) {
    readStarred(s);
    if (s.starredOf.empty()) return false;
    const bool on = s.starred.erase(id) == 0;
    if (on) s.starred.insert(id);
    for (iw::Item& it : s.items) it.starred = s.starred.count(it.id) > 0;
    s.shownItems = iw::shownOf(s.items, s.show.tab, s.show.search);
    const std::string path = layout::join(gameDir(), layout::kItemsStarred);
    std::string text;
    readTextFile(path, text);
    if (!writeFileAtomic(path, iw::withStarred(text, s.starredOf, s.starred)))
        LOG_INFO("items: %s cannot be written", path.c_str());
    s.key.clear();
    if (s.told++ < 20) LOG_INFO("items: #%d %s «★»", id, on ? "into" : "out of");
    return true;
}

// The bag as the session has it, the worn ones out (their window is the gear's)
void readBag(State& s) {
    s.items.clear();
    s.infos.clear();
    const auto& names = clienttables::itemNames();
    const auto& unknown = clienttables::unknownNames();
    const auto& files = clienttables::itemFiles();
    const uint32_t head = read32(kBag);
    if (!head) return;
    const uint32_t ammo = read32(kAmmoNow);
    uint32_t node = read32(head);
    std::vector<gearcompare::Worn> wornNow;
    s.wornCount = 0;  // 3.0.24-beta.24: the worn gear holds bag places too («Речі»'s title)
    for (size_t n = 0; node && node != head && n < kMostNodes; ++n, node = read32(node)) {
        uint8_t raw[kInfoSize] = {};
        if (!readGame(node + kInfo, raw, sizeof raw)) break;
        const uint32_t index = rd32(raw, 0x08), worn = rd32(raw, 0x0C), ptr = rd32(raw, 0x30), len = rd32(raw, 0x34);
        if (!index || !ptr || !len || len > 16) continue;
        char digits[17] = {};
        if (!readGame(ptr, digits, len)) continue;
        if (worn && !(worn & kAmmoBit)) {  // 3.0.11-beta.285: the gear worn, for the bag's gear compared with it
            const std::string wid = std::to_string(std::atoi(digits));
            const auto wn = names.find(wid);
            const int r = int(rd32(raw, 0x40));
            const std::string name = wn != names.end() ? utf8Of(widened(hotbar::spaced(wn->second), s.codePage))
                                                       : "#" + wid;
            ++s.wornCount;
            gearcompare::Worn w{std::atoi(digits), r > 0 && r <= 99 ? r : 0,
                                (r > 0 && r <= 99 ? "+" + std::to_string(r) + " " : "") + name, {}};
            for (size_t c = 0; c < 4; ++c) w.cards[c] = int(rd32(raw, 0x1C + c * 4));  // 3.0.27-beta.13: its cards
            wornNow.push_back(w);
            continue;
        }
        iw::Item it;
        it.index = int(index);
        it.id = std::atoi(digits);
        it.type = int(rd32(raw, 0x00));
        it.location = int(rd32(raw, 0x04));
        it.count = int(rd32(raw, 0x10));
        for (int c = 0; c < 4; ++c) it.cards[c] = int(rd32(raw, 0x1C + size_t(c) * 4));  // 3.0.25-beta.22
        it.identified = raw[0x3C] != 0;
        const int refine = int(rd32(raw, 0x40));
        it.refine = refine > 0 && refine <= 20 ? refine : 0;
        it.chance = chancewatch::refineTip(it.id, refine, it.identified);  // 3.0.25-beta.23: "" while off
        it.worn = ammo && index == ammo;  // 3.0.11-beta.118: the arrows worn (3.0.11-beta.120: by their place alone)
        const std::string id = std::to_string(it.id);
        std::string words;  // an unidentified one's own words, else the item's
        if (!it.identified) {
            const auto u = unknown.find(id);
            if (u != unknown.end()) words = u->second;
        }
        if (words.empty()) {
            const auto w = names.find(id);
            if (w != names.end()) words = w->second;
        }
        it.name = words.empty() ? "#" + id : utf8Of(widened(hotbar::spaced(words), s.codePage));
        if (!words.empty()) it.plain = it.name;  // 3.0.26-beta.7: before its cards and slots
        // 3.0.18-beta.118 (the owner: «в вендинге не видно карт»): its cards in its name, as the game names it
        it.name = cardnames::namedFromInfo(it.name, raw, clienttables::cardWords());
        it.name = infocardwin::withSlots(it.name, it.id, raw);  // 3.0.18-beta.145: «Jur [3]»
        it.elementRgb = infocardwin::elementColour(it.id, raw);  // 3.0.18-beta.144
        const auto f = files.find(id);
        if (f != files.end()) it.icon = clienttables::icon(f->second, iw::iconSide(s.scale), 4 * s.scale);
        s.items.push_back(it);
        s.infos.push_back(node + kInfo);
    }
    readStarred(s);  // 3.0.11-beta.113: «★» - this character's starred things
    {  // 3.0.11-beta.285 (the owner's feature 13): the bag's gear against the worn
        // 3.0.22-beta.41 (over the MCP: «+7 Bow» said «Там нічого не вдягнуто» with «+6 Cross Bow» worn): the worn
        // ones found, told when they change
        static std::string toldWorn;
        std::string worn = std::to_string(wornNow.size()) + ":";
        for (const gearcompare::Worn& w : wornNow)
            worn += " " + std::to_string(w.id) + (gearcompare::find(w.id) ? "" : "?") + "+" + std::to_string(w.refine);
        if (worn != toldWorn) {
            toldWorn = worn;
            LOG_INFO("items: the worn gear for the comparison - %s (? not in the gear table)", worn.c_str());
        }
        const gearcompare::Texts ct{say(settings::Text::ItemsCompareInstead), say(settings::Text::ItemsCompareNone),
                                    say(settings::Text::ItemsCompareSlots)};
        // 3.0.27-beta.13 (RO Classic+ idea 18): [interface] gear_bonuses - its bonuses and its cards' against the worn
        gearcompare::BonusTexts bt;
        bt.better = say(settings::Text::ItemsBonusBetter), bt.worse = say(settings::Text::ItemsBonusWorse);
        bt.perfectDodge = say(settings::Text::ItemsBonusPerfectDodge);
        bt.critDamage = say(settings::Text::ItemsBonusCritDamage), bt.ranged = say(settings::Text::ItemsBonusRanged);
        bt.cast = say(settings::Text::ItemsBonusCast), bt.heal = say(settings::Text::ItemsBonusHeal);
        bt.hpRegen = say(settings::Text::ItemsBonusHpRegen), bt.spRegen = say(settings::Text::ItemsBonusSpRegen);
        int told = 0;
        for (iw::Item& it : s.items) {
            it.gains.clear(), it.losses.clear();
            if (!it.identified || !it.location) continue;
            it.compare = gearcompare::line(it.id, it.refine, wornNow, ct);
            if (!s.gearBonuses) continue;
            const gearcompare::BonusLines bl = gearcompare::bonusLines(
                it.id, {it.cards[0], it.cards[1], it.cards[2], it.cards[3]}, wornNow, bt);
            it.gains = bl.better, it.losses = bl.worse;
            told += !bl.better.empty() || !bl.worse.empty();
        }
        static int toldBonuses = -1;
        if (s.gearBonuses && told != toldBonuses) {
            toldBonuses = told;
            LOG_INFO("items: the gear's bonuses against the worn - %d things tell some ([interface] gear_bonuses)",
                     told);
        }
    }
    for (iw::Item& it : s.items) {
        it.fresh = s.fresh.count(it.index) > 0;  // 3.0.11-beta.112
        it.starred = s.starred.count(it.id) > 0;
    }
    for (auto f = s.fresh.begin(); f != s.fresh.end();) {  // gone from the bag (or worn): no longer new
        const int at = *f;
        f = std::any_of(s.items.begin(), s.items.end(), [at](const iw::Item& it) { return it.index == at; })
                ? std::next(f)
                : s.fresh.erase(f);
    }
}

// 3.0.11-beta.91: played with the controller - its buttons in the tip («A: використати · X: призначити · Y: картка»)
iw::Texts texts(bool pad = false);

iw::Texts texts(bool pad) {
    iw::Texts t;
    t.title = say(settings::Text::ItemsTitle);
    t.hotkey = "Alt+E";
    t.tabs[0] = say(settings::Text::ItemsTabAll);  // 3.0.11-beta.113: the concept's question 9 - six tabs
    t.tabs[1] = say(settings::Text::ItemsTabItemsShort);  // 3.0.24-beta.20: the tabs' column - short words
    t.tabs[2] = say(settings::Text::ItemsTabGearShort);
    t.tabs[3] = say(settings::Text::ItemsTabCards);
    t.tabs[4] = say(settings::Text::ItemsTabEtc);
    t.tabs[5] = say(settings::Text::ItemsTabStarred);  // 3.0.24-beta.20: a word (no ★ in the font)
    t.fresh = say(settings::Text::ItemsFresh);  // 3.0.11-beta.112
    t.worn = say(settings::Text::ItemsWorn);    // 3.0.11-beta.118: the arrows worn
    t.search = say(settings::Text::ItemsSearch);
    t.weight = say(settings::Text::CharWeight);
    t.keys = say(itemui::hintOf(itemui::Window::Items));  // 3.0.24-beta.20: the keys' hint under the grid
    t.use = say(settings::Text::ItemsUse);
    t.wear = say(settings::Text::ItemsWear);
    t.card = say(settings::Text::ItemsCard);
    t.info = say(settings::Text::ItemsInfo);
    if (storagewin::shown())  // 3.0.11-beta.115: «Склад» open - a double click puts the thing into the storage
        t.all = pad ? std::string(uapad::buttonLabel(0)) + ": " + say(settings::Text::ItemsPadToStorage)
                    : say(settings::Text::ItemsToStorage);
    else if (tradewin::shown())  // 3.0.11-beta.116: «Обмін» open - into the trade
        t.all = pad ? std::string(uapad::buttonLabel(0)) + ": " + say(settings::Text::ItemsPadToTrade)
                    : say(settings::Text::ItemsToTrade);
    if (pad) {
        const std::string a = uapad::buttonLabel(0), x = uapad::buttonLabel(2), y = uapad::buttonLabel(3);
        t.use = a + ": " + say(settings::Text::ItemsPadUse);
        t.wear = a + ": " + say(settings::Text::ItemsPadWear);
        t.card = a + ": " + say(settings::Text::ItemsPadCard);
        std::string more = say(settings::Text::ItemsPadMore);
        if (const size_t at = more.find("{1}"); at != std::string::npos) more.replace(at, 3, x);
        if (const size_t at = more.find("{2}"); at != std::string::npos) more.replace(at, 3, y);
        t.info = more;
    }
    return t;
}

float measure(const std::string& utf8Text, float px, bool bold) {
    return float(wordsWidth(utf8Wide(utf8Text), px, bold));
}

int freshSum(const State& s) {  // 3.0.11-beta.112: which ones are new (for the picture's key)
    int sum = 0;
    for (const int f : s.fresh) sum += f;
    return sum;
}

void render(State& s) {
    ++s.gridGen;
}

void block(const State& s, HWND game) {  // the mouse's clicks over it are its own, not the world's
    RECT client{};
    if (s.targetW <= 0 || s.targetH <= 0 || !GetClientRect(game, &client)) return;
    const panel::Box& b = s.layout.glass;
    const float x0 = float(s.layout.x) + b.x, y0 = float(s.layout.y) + b.y;
    const RECT r = clientBox(client, s.targetW, s.targetH, x0, y0, b.w, b.h);
    uapad::gamewindow::setBlocked(uapad::gamewindow::Blocker::Items, game, &r, false);
}

void hide(State& s) {
    if (s.shown) uapad::gamewindow::setBlocked(uapad::gamewindow::Blocker::Items, nullptr, nullptr, false);
    if (s.dragging) windrag::clear();  // 3.0.11-beta.110
    s.shown = false;
    s.moving = false;
}

void place(State& s) {
    const iw::Texts t = texts();
    // 3.0.24-beta.48: its own columns and rows (the corner's whole cells), its cell's step for the corner
    s.layout = iw::layout(0, 0, s.scale, t, measure, windowstack::cellsOf(winstack::Win::Items));
    windowstack::setCellStep(winstack::Win::Items, iw::cellStep(s.scale));
    s.grid.refit(s.layout);  // 3.0.18-beta.94: the live grid's boxes - the clicks and drops where it draws
    const int roomX = std::max(0, s.targetW - s.layout.w), roomY = std::max(0, s.targetH - s.layout.h);
    s.layout.x = int(std::lround(s.fx * float(roomX)));
    s.layout.y = int(std::lround(s.fy * float(roomY)));
}

// The pressed item let go after a drag: the game's drag of it begun (0x11, as its own window's press) and let go at
// once where the cursor is (0x12, as its frame on the button's coming up)
const char* dropAt(const State& s, const iw::Item& it) {
    int cx = 0, cy = 0;
    if (!readGameCursor(cx, cy)) return "not dropped (no cursor)";
    if (!modeMsg(kDragMsg, it.index, it.count)) return "not dropped (the game mode not found)";
    modeMsg(kDropMsg, cx, cy);
    (void)s;
    return "let go through the game's own drop";
}

// 3.0.24-beta.20: by our own packet (win/item_net) - used or worn; the cell waits for the server
const char* sentOwn(itemactions::Result r, const char* done) {
    return r == itemactions::Result::Sent           ? done
           : r == itemactions::Result::Busy         ? "waits for the one before"
           : r == itemactions::Result::NotConnected ? "not sent (no map server connection)"
                                                    : "nothing there";
}

// What a double click on it does, as the game's own window: used, worn, a card into a slot, arrows worn; the items
// the game asks about first used on a second double click within 3 s
const char* use(State& s, const iw::Item& it) {
    // 3.0.24-beta.20: our own packets (the game mode's use and wear gone 3.0.26-beta.32); a card into a slot stays the
    // game's: its list comes first
    switch (iw::useOf(it)) {
        case iw::Use::Use: return sentOwn(itemnet::use(uint16_t(it.index)), "used (our packet)");
        case iw::Use::Wear:
        case iw::Use::Ammo:
            return sentOwn(itemnet::equip(uint16_t(it.index), uint16_t(it.location)), "worn (our packet)");
        case iw::Use::Confirm: {
            const ULONGLONG now = GetTickCount64();
            if (s.armed == it.index && now - s.armedAt < kConfirmMs) {
                s.armed = 0;
                return sentOwn(itemnet::use(uint16_t(it.index)), "used, asked twice (our packet)");
            }
            s.armed = it.index;
            s.armedAt = now;
            return "asked once - again to use";
        }
        case iw::Use::Card: return modeMsg(kCardMsg, it.index, 0) ? "a card to put in" : "not put";
        case iw::Use::None: break;
    }
    return "nothing to do with it";
}

// A cell's item used as a double click uses it (3.0.11-beta.91: the controller's A too) - its cell answering
void useCell(State& s, int shownIndex, ULONGLONG now, const char* how) {
    if (shownIndex < 0 || shownIndex >= int(s.shownItems.size())) return;
    const iw::Item& it = s.items[size_t(s.shownItems[size_t(shownIndex)])];
    if (storagewin::shown()) {  // 3.0.11-beta.115: «Склад» open - into the storage (the game's count window, a stack)
        const bool put = storagewin::putAsk(it.index, it.id, it.count);  // 3.0.24-beta.46: a stack asks how many
        if (s.told++ < 20)
            LOG_INFO("items: %s on #%d x%d - %s", how, it.id, it.count,
                     put ? "given to the game's storage window's drop" : "not put (the storage window not found)");
        s.readAt = 0;
        return;
    }
    if (tradewin::shown()) {  // 3.0.11-beta.116: «Обмін» open - offered (the game's count window for a stack)
        const bool put = tradewin::put(it.index, it.count);
        if (s.told++ < 20)
            LOG_INFO("items: %s on #%d x%d - %s", how, it.id, it.count,
                     put ? "given to the game's trade window's drop" : "not offered (no trade, or your offer locked)");
        s.readAt = 0;
        return;
    }
    const iw::Use kind = iw::useOf(it);
    const char* did = use(s, it);
    const bool asked = kind != iw::Use::None && !(kind == iw::Use::Confirm && s.armed == it.index);
    if (asked) {  // 3.0.11-beta.44: its cell answers - a ring, its word rising
        iw::Flash f;
        const int cell = shownIndex - s.show.scroll * s.layout.columns;
        if (cell >= 0 && cell < int(s.layout.cells.size())) f.cell = s.layout.cells[size_t(cell)];
        f.icon = it.icon;
        f.label = kind == iw::Use::Card ? "" : "\xE2\x88\x92" "1";  // −1
        f.rgb = 0xF3C653;
        if (kind == iw::Use::Wear || kind == iw::Use::Ammo) {  // 3.0.18-beta.224 (R-5K5NRW): when the server answers
            s.wearFlash = f;
            s.wear.asked(it.index, kind == iw::Use::Ammo, now);
        } else if (f.cell.w > 0) {
            s.flashes.emplace_back(f, now);
        }
    }
    if (s.told++ < 20) LOG_INFO("items: %s on #%d (kind %d) - %s", how, it.id, it.type, did);
    s.readAt = 0;
}

bool card(const State& s, size_t at) {
    if (at >= s.infos.size()) return false;
    const uint32_t window = reinterpret_cast<MakeFn>(uintptr_t(kMakeWindow))(kWindowMgr, kItemCard);
    const uint32_t send = window ? read32(read32(window) + kSendMsgSlot) : 0;
    if (!send) return false;
    reinterpret_cast<SendMsgFn>(uintptr_t(send))(window, 0, kShowItem, int(s.infos[at]), 0, 0);
    return true;
}

bool closeGameWindow() {
    const uint32_t window = gameWindow();
    if (!window || read32(read32(window) + kSendMsgSlot) != kItemsSendMsg) return false;
    reinterpret_cast<SendMsgFn>(uintptr_t(kItemsSendMsg))(window, 0, kButtonMsg, kCloseButton, 0, 0);
    return true;
}

}  // namespace

namespace {

// 3.0.18-beta.24 (docs/superpowers/plans/2026-11-09-uaui-migration.md, stage 4 - by hand): «+N …» of a thing come
// into the bag in RmlUi's markup - a gold pill over the bag's right end (the bag closed: the screen's lower middle),
// its last 0.4 s fading; drawn only
const char* kToastDoc = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="it" data-model="itemtoast" data-style-width="w + 'px'" data-style-height="h + 'px'">
<span class="toast" data-style-left="x + 'px'" data-style-top="y + 'px'" data-style-width="tw + 'px'"
  data-style-height="th + 'px'" data-style-line-height="th + 'px'" data-style-border-radius="th / 2 + 'px'"
  data-style-border-width="s + 'px'" data-style-font-size="13 * s + 'px'" data-style-opacity="op">{{text}}</span>
</body></rml>)RML";

struct ToastUi {
    uaui::Doc doc;
    float w = 0, h = 0, s = 1, x = 0, y = 0, tw = 0, th = 0, op = 1;
    Rml::String text;
};

ToastUi& toastUi() {
    static ToastUi u;
    return u;
}

// Its box (x, y, w, h) in the target's pixels and its opacity now; false when not shown
bool toastPlace(const State& s, ULONGLONG now, int& x, int& y, int& w, int& h, float& fade) {
    if (!s.on || !s.toastOn || s.toast.empty() || now >= s.toastUntil || s.toastK <= 0) return false;
    const float sc = s.toastScale;
    w = int(std::ceil(measure(s.toast, 13 * sc, true) + 24 * sc));
    h = int(std::ceil(26 * sc));
    x = s.toastW / 2 - w / 2, y = int(float(s.toastH) * 0.78f);  // the bag closed: the screen's lower middle
    if (s.shown) {  // over the bag's right end
        x = s.layout.x + s.layout.w - w;
        y = s.layout.y - h - int(6 * sc);
    }
    x = std::clamp(x, 0, std::max(0, s.toastW - w));
    y = std::clamp(y, 0, std::max(0, s.toastH - h));
    fade = std::clamp(float(s.toastUntil - now) / 400.0f, 0.0f, 1.0f);  // its last 0.4 s fading
    return true;
}

bool toastFrame(State& s) {
    ToastUi& u = toastUi();
    int x = 0, y = 0, w = 0, h = 0;
    float fade = 0;
    const bool shown = toastPlace(s, GetTickCount64(), x, y, w, h, fade);
    if (!uaui::ready() || !shown) {
        u.doc.show(false);
        return uaui::ready();
    }
    if (!u.doc.made()) {
        u.doc.passive = true;
        if (!u.doc.make("item toast", kToastDoc, [&](Rml::DataModelConstructor& m) {
                m.Bind("w", &u.w);
                m.Bind("h", &u.h);
                m.Bind("s", &u.s);
                m.Bind("x", &u.x);
                m.Bind("y", &u.y);
                m.Bind("tw", &u.tw);
                m.Bind("th", &u.th);
                m.Bind("op", &u.op);
                m.Bind("text", &u.text);
            }))
            return false;
    }
    // 3.0.18-beta.173 (R-AKUGNX: «item toast» all its data said again each frame - 85 times a second): only what
    // changed (its fade's opacity, mostly)
    const auto said = [&](auto& field, const auto& value, const char* name) {
        if (field == value) return;
        field = value;
        u.doc.dirty(name);
    };
    said(u.w, float(s.toastW), "w");
    said(u.h, float(s.toastH), "h");
    said(u.s, s.toastScale, "s");
    said(u.x, float(x), "x");
    said(u.y, float(y), "y");
    said(u.tw, float(w), "tw");
    said(u.th, float(h), "th");
    said(u.op, fade, "op");
    said(u.text, Rml::String(s.toast), "text");
    u.doc.place(0, 0);
    u.doc.show(true);
    return true;
}

void frameInner(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight, bool toast);

}  // namespace

// 3.0.18-beta.156: where the bag's picked go - the storage open, else the cart open; none
static int putTarget() { return storagewin::shown() ? 1 : cartwin::shown() ? 2 : 0; }

static std::vector<int> shownPlaces(const State& s) {
    std::vector<int> out;
    for (const int i : s.shownItems) out.push_back(s.items[size_t(i)].index);
    return out;
}

static void putPicked(State& s, const char* how) {
    const int to = putTarget();
    if (!s.picked.count() || !to) return;
    s.putQueue.clear();
    for (const int place : s.picked.list())
        for (const iw::Item& it : s.items)
            if (it.index == place && !it.worn) s.putQueue.emplace_back(place, it.count);
    s.putToCart = to == 2;
    s.putPace.next = 0;
    s.picked.clear();
    if (s.told++ < 20)
        LOG_INFO("items: %s - %zu picked thing(s) into the %s", how, s.putQueue.size(),
                 s.putToCart ? "cart" : "storage");
    s.key.clear();
}

// 3.0.22-beta.7 (a player: «Alt + Right Click instead of dragging»; the owner: «делай»): a thing whole into the
// storage open, else the cart open - a batch of one (its «how many» answered «all of it»); false: no place to put it
// (no storage, no cart) or worn - the click is the card's
static bool moveWhole(State& s, size_t at, const char* how) {
    const int to = putTarget();
    if (!to || at >= s.items.size() || s.items[at].worn) return false;
    const iw::Item& it = s.items[at];
    for (const auto& queued : s.putQueue)
        if (queued.first == it.index) return true;  // on its way already
    if (s.putQueue.empty()) {
        s.putToCart = to == 2;
        s.putPace.next = 0;
    }
    s.putQueue.emplace_back(it.index, it.count);
    if (s.told++ < 20)
        LOG_INFO("items: %s on #%d x%d - the whole of it into the %s", how, it.id, it.count,
                 s.putToCart ? "cart" : "storage");
    s.key.clear();
    return true;
}

int putAll(const std::vector<std::pair<int, int>>& things, const char* how) {
    State& s = state();
    const int to = putTarget();
    if (!to || things.empty()) return 0;
    if (s.putQueue.empty()) {
        s.putToCart = to == 2;
        s.putPace.next = 0;
    }
    int queued = 0;
    for (const auto& thing : things) {
        bool already = false;
        for (const auto& q : s.putQueue) already = already || q.first == thing.first;
        if (!already) s.putQueue.push_back(thing), ++queued;
    }
    if (s.told++ < 20) LOG_INFO("items: %s - %d thing(s) into the %s", how, queued, s.putToCart ? "cart" : "storage");
    s.key.clear();
    return queued;
}

static void putSteps(State& s) {
    itempick::step(s.putPace, GetTickCount64(), s.putQueue.size(), askcardwin::countAll, [&] {
        const auto [place, count] = s.putQueue.front();
        s.putQueue.erase(s.putQueue.begin());
        if (s.putToCart) cartwin::put(place, count);
        else storagewin::put(place, count);
    });
}

void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight, bool toast) {
    frameInner(game, on, codePage, k, targetWidth, targetHeight, toast);
    State& s = state();
    s.toastUi = toastFrame(s);
    iw::Texts t = texts(s.padNow);
    t.title = itemui::bagTitle(t.title, int(s.items.size()), s.wornCount);  // .20: «Речі 16/100»; .24: the worn too
    s.gridShown =
        s.grid.frame("items", s.shown, s.layout.x, s.layout.y, s.gridGen, s.layout, s.items, s.shownItems, s.show, t,
                     measure);
}

namespace {

void frameInner(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight, bool toast) {
    State& s = state();
    s.codePage = codePage;
    s.toastOn = toast;
    if (k > 0 && targetWidth > 0 && targetHeight > 0) {  // 3.0.11-beta.112: a thing come's words, the bag closed too
        s.toastK = float(k);
        s.toastScale = uistyle::readingScale(k);
        s.toastW = targetWidth;
        s.toastH = targetHeight;
    }
    if (on != s.on) {
        s.on = on;
        s.key.clear();
        LOG_INFO("items: [interface] items = %d", on ? 1 : 0);
    }
    const bool world = inGameWorld();
    const uint32_t window = world ? gameWindow() : 0;
    if (world) hold(s, window, on);
    if (!on || !window || !game || k <= 0 || targetWidth <= 0 || targetHeight <= 0) {
        s.show.typing = false;
        hide(s);
        return;
    }
    readState(s);
    // 3.0.18-beta.151: times its own size (its corner pulled)
    const float scale = uistyle::itemScale(k) * windowstack::sizeOf(winstack::Win::Items);
    s.k = float(k);
    s.scale = scale;
    s.targetW = targetWidth;
    s.targetH = targetHeight;
    const ULONGLONG now = GetTickCount64();
    if (now - s.readAt >= kReadMs || s.items.empty()) {
        s.readAt = now;
        readBag(s);
        stashwatch::note(stashbook::Kind::Bag, s.items, s.codePage);  // 3.0.11-beta.286
        stashwatch::prices(s.items);  // 3.0.11-beta.287: the site's market in the tips
        charstatus::Status st;
        if (readOwnStatus(st)) {
            s.show.weight = st.weight;
            s.show.weightMost = st.weightMost;
            const buffs::Timers& icons = buffoverlay::timers();  // 3.0.11-beta.139: the server's overweight state
            s.show.overweight = icons.on(36) ? 2 : icons.on(35) ? 1 : 0;
            s.show.zeny = st.zeny;
        }
    }
    {  // 3.0.18-beta.156: the picks - the storage or the cart open, else none
        std::vector<int> there;
        if (putTarget())
            for (const iw::Item& it : s.items) there.push_back(it.index);
        s.picked.keepOnly(there);
        s.show.picked = s.picked.list();
        s.show.pickedText = s.picked.count() ? settings::fmt(say(settings::Text::PickedPut),
                                                             {std::to_string(s.picked.count())})
                                             : "";
        putSteps(s);
    }
    place(s);
    if (s.wear.waiting()) {  // 3.0.18-beta.224 (R-5K5NRW): the wear's answer - gone from the bag, or refused
        const auto inBag = [&](int index) {
            for (const iw::Item& it : s.items)
                if (it.index == index && !it.worn) return true;
            return false;
        };
        const auto wornAmmo = [&](int index) {
            for (const iw::Item& it : s.items)
                if (it.index == index && it.worn) return true;
            return false;
        };
        const iw::WearWatch::Answer a = s.wear.check(inBag, wornAmmo, now);
        if (a != iw::WearWatch::Answer::None) {
            const bool worn = a == iw::WearWatch::Answer::Worn;
            iw::Flash f = s.wearFlash;
            f.label = say(worn ? settings::Text::ItemsWorn : settings::Text::ItemsNotWorn);
            f.rgb = worn ? 0x5FD08A : 0xFF6B5E;
            if (f.cell.w > 0) s.flashes.emplace_back(f, now);
            if (!worn && s.told++ < 20)
                LOG_INFO("items: the wear refused - still in the bag %llu ms on (the game's own words say why)",
                         static_cast<unsigned long long>(iw::WearWatch::kWaitMs));
        }
    }
    s.show.flashes.clear();  // 3.0.11-beta.44: the uses still answering in their cells
    for (auto f = s.flashes.begin(); f != s.flashes.end();) {
        const float t = float(now - f->second) / iw::kFlashMs;
        if (t >= 1) {
            f = s.flashes.erase(f);
            continue;
        }
        f->first.t = t;
        s.show.flashes.push_back(f->first);
        ++f;
    }
    s.shownItems = iw::shownOf(s.items, s.show.tab, s.show.search);
    s.show.also = stashwatch::also(s.show.search, s.codePage, {stashbook::Kind::Bag});  // 3.0.11-beta.286
    s.show.scroll = std::clamp(s.show.scroll, 0, iw::mostScroll(s.layout, s.shownItems.size()));
    s.show.caretOn = (now / kBlinkMs) % 2 == 0;
    s.show.hover = -1;
    s.show.hoverTab = -1;
    s.show.hoverClose = false;
    int cx = 0, cy = 0;
    if (readHoverCursor(cx, cy) && !s.moving) {
        const float lx = float(cx) * float(k) - float(s.layout.x), ly = float(cy) * float(k) - float(s.layout.y);
        const iw::Hit h = iw::hitTest(s.layout, s.shownItems.size(), s.show.scroll, lx, ly);
        s.show.hover = iw::pointedCell(h);  // 3.0.11-beta.196: on its star too
        if (h.part == iw::Part::Tab) s.show.hoverTab = h.index;
        s.show.hoverClose = h.part == iw::Part::Close;
    }
    if (s.show.hover != s.tipOf) {  // 3.0.11-beta.51: the concept's - a tip after 0.4 s pointed at
        s.tipOf = s.show.hover;
        s.tipSince = now;
    }
    s.show.tip = s.show.hover >= 0 && now - s.tipSince >= kTipMs;
    if (s.show.hover >= 0 && size_t(s.show.hover) < s.shownItems.size()) {  // 3.0.11-beta.112: pointed at - seen
        iw::Item& it = s.items[size_t(s.shownItems[size_t(s.show.hover)])];
        if (it.fresh) {
            it.fresh = false;
            s.fresh.erase(it.index);
        }
    }
    s.padNow = uapad::runtime::navLook().shown;  // 3.0.11-beta.91: the controller's frame and its tip at once
    s.show.dropping = windrag::now().kind == windrag::Kind::Worn;  // 3.0.11-beta.110: a drop here takes it off
    if (s.padNow && !s.shownItems.empty()) {
        s.padFocus = std::clamp(s.padFocus, 0, int(s.shownItems.size()) - 1);
        s.show.hover = s.padFocus;
        s.show.tip = true;
    }
    std::string key = std::to_string(s.layout.x) + ',' + std::to_string(s.layout.y) + ';' + std::to_string(scale) +
                      ';' + std::to_string(int(s.show.tab)) + ';' + std::to_string(s.show.scroll) + ';' +
                      std::to_string(s.show.hover) + (s.show.tip ? "t" : "") + ',' + std::to_string(s.show.hoverTab) +
                      (s.show.hoverClose ? "x" : "") + ';' + s.show.search + (s.show.typing ? "|t" : "") +
                      (s.show.typing && s.show.caretOn ? "c" : "") + (s.show.dropping ? "D" : "") + 'n' +
                      std::to_string(s.fresh.size()) + '/' + std::to_string(freshSum(s)) + 's' +
                      std::to_string(s.starred.size()) + ';' +
                      std::to_string(s.show.flashes.size()) + '@' +
                      std::to_string(s.show.flashes.empty() ? 0 : int(s.show.flashes.front().t * 40)) + ';' +
                      std::to_string(s.show.weight) + '/' +
                      std::to_string(s.show.weightMost) + 'o' + std::to_string(s.show.overweight) + ';' +
                      std::to_string(s.show.zeny) + ';' +
                      (s.padNow ? "P;" : ";");
    key += 'h' + std::to_string(iw::keyOf(s.items));  // 3.0.19-beta.47: the things as one number, not a string each
    if (const std::string drawn = key + '#' + std::to_string(uistyle::generation()) + (uaui::ready() ? "u" : "");
        drawn != s.key) {  // its grounds (3.0.18-beta.27: uaUI's or the picture)
        s.key = drawn;
        render(s);
    }
    s.shown = true;
    block(s, game);
}

}  // namespace

void draw(FrameRecord& record, gpu::Renderer& renderer) {
    State& s = state();
    s.grid.raise();  // 3.0.18-beta.43: at its place in the windows' stack
    if (!s.shown || s.k <= 0 || ((s.picture.width <= 0 || s.picture.height <= 0) && !s.gridShown)) return;
    int cursor = -1, cx = 0, cy = 0;  // under the game's own cursor, as the minimap
    const bool known = readGameCursor(cx, cy);
    if (known) cursor = panel::cursorDraw(record, float(cx), float(cy));
    const panel::Box& g = s.layout.glass;  // 3.0.11-beta.49: its shadow under it
    // 3.0.18-beta.43: the shadow the driver's, under uaUI's window too
    s.shadow.draw(record, renderer, s.layout.x + int(g.x), s.layout.y + int(g.y), int(g.w), int(g.h),
                  12 * s.scale, s.scale, s.k);
    const panel::Picture* icon = s.dragging && s.press >= 0 && size_t(s.press) < s.items.size()
                                     ? s.items[size_t(s.press)].icon
                                     : nullptr;
    if (icon && icon->width > 0 && known) {  // the dragged item's icon under the cursor
        if (icon != s.dragOf) {
            s.dragOf = icon;
            s.dragIcon = *icon;
            s.dragUpload = true;
        }
        const int x = int(std::lround(float(cx) * s.k)) - icon->width / 2;
        const int y = int(std::lround(float(cy) * s.k)) - icon->height / 2;
        // 3.0.18-beta.91: drawn over the windows (uaUI's layer of them comes after the stack)
        carryicon::put(s.dragIcon, s.dragTexture, s.dragW, s.dragH, s.dragUpload, x, y, s.k);
    }
    if (cursor >= 0) record.moveLastBefore(record.commands().size() - size_t(cursor) - 1, size_t(cursor));
}

bool drop(int x, int y, uint32_t drag) {
    State& s = state();
    if (!s.shown || s.k <= 0) return false;
    const float tx = float(x) * s.k - float(s.layout.x), ty = float(y) * s.k - float(s.layout.y);
    if (!s.layout.glass.contains(tx, ty)) return false;
    const uint32_t window = gameWindow();
    if (!window || read32(read32(window) + kDropSlot) != kItemsDrop) return false;
    reinterpret_cast<DropFn>(uintptr_t(kItemsDrop))(window, 0, 0, drag);
    if (s.told++ < 12) LOG_INFO("items: a drag let go over «Речі» - given to the game's own window's drop");
    s.readAt = 0;
    return true;
}

bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result) {
    State& s = state();
    if (!s.shown) return false;
    const bool button = mouseButton(m);
    if (!button && m != WM_MOUSEWHEEL && m != WM_MOUSEMOVE) return false;
    float tx = 0, ty = 0;
    bool fromGame = false;
    if (!pointerInTarget(game, m, lp, s.k, s.targetW, s.targetH, tx, ty, &fromGame)) return false;
    // 3.0.18-beta.204 (a tester: «а скрол еще не працює»): the scroll bar held - the rows follow the pointer
    if (s.bar.on && m == WM_MOUSEMOVE && !(wp & MK_LBUTTON)) s.bar.release();  // let go outside the window
    if (s.bar.on && (m == WM_MOUSEMOVE || m == WM_LBUTTONUP)) {
        s.bar.move(s.layout, s.shownItems.size(), s.show.scroll, ty - float(s.layout.y));
        if (m == WM_LBUTTONUP) s.bar.release();
        result = 0;
        return true;
    }
    if (s.moving) {  // its title dragged: it follows the cursor, inside the screen
        if (m == WM_MOUSEMOVE || m == WM_LBUTTONUP) {
            const int roomX = std::max(1, s.targetW - s.layout.w), roomY = std::max(1, s.targetH - s.layout.h);
            s.fx = std::clamp((tx - s.grabX) / float(roomX), 0.0f, 1.0f);
            s.fy = std::clamp((ty - s.grabY) / float(roomY), 0.0f, 1.0f);
            if (m == WM_LBUTTONUP) {
                s.moving = false;
                keepState(s);
            }
            result = 0;
            return true;
        }
    }
    if (s.press >= 0 && (m == WM_MOUSEMOVE || m == WM_LBUTTONUP)) {  // an item pressed: dragged, or a click
        if (size_t(s.press) >= s.items.size()) {
            s.press = -1;
            if (s.dragging) windrag::clear();
            s.dragging = false;
            return false;
        }
        if (m == WM_MOUSEMOVE) {
            if (!s.dragging && std::hypot(tx - s.pressX, ty - s.pressY) > 10 * s.scale) {
                s.dragging = true;  // 3.0.11-beta.110: told to the windows that take it (lit in gold)
                const iw::Item& it = s.items[size_t(s.press)];
                windrag::set(windrag::Thing{windrag::Kind::Item, it.id, uint32_t(it.location), it.type});
            }
            return s.dragging;
        }
        const iw::Item it = s.items[size_t(s.press)];
        const bool dragged = s.dragging;
        if (dragged) windrag::clear();
        s.press = -1;
        s.dragging = false;
        s.key.clear();
        int bx = 0, by = 0, bw = 0, bh = 0;  // 3.0.18-beta.156: the picked let go over the storage or the cart
        const bool overTarget = (storagewin::box(bx, by, bw, bh) || cartwin::box(bx, by, bw, bh)) &&
                                tx >= float(bx) && ty >= float(by) && tx < float(bx + bw) && ty < float(by + bh);
        if (dragged && s.picked.has(it.index) && s.picked.count() > 1 && overTarget) {
            putPicked(s, "the picked dragged over");
        } else if (dragged && cursorOverWorld()) {  // 3.0.24-beta.20: onto the ground - our own drop
            const uint16_t index = uint16_t(it.index);
            if (it.count > 1) {
                askcardwin::askCount(say(settings::Text::CountDrop), it.count,
                                     [index](int n) { itemnet::drop(index, uint32_t(n)); });
            } else {
                itemnet::drop(index, 1);
            }
            s.lastCell = -1;
            s.readAt = 0;
            if (s.told++ < 20) LOG_INFO("items: #%d dragged onto the ground - our own drop (x%d)", it.id, it.count);
        } else if (dragged) {
            const char* did = dropAt(s, it);
            s.lastCell = -1;
            s.readAt = 0;
            if (s.told++ < 20) LOG_INFO("items: #%d dragged and let go - %s", it.id, did);
        }
        result = 0;
        return true;
    }
    const iw::Hit h = iw::hitTest(s.layout, s.shownItems.size(), s.show.scroll, tx - float(s.layout.x),
                                  ty - float(s.layout.y));
    const bool press = m == WM_LBUTTONDOWN || m == WM_LBUTTONDBLCLK || m == WM_RBUTTONDOWN;
    if (press && s.pressesTold < 12) {  // where the presses land: the game's cursor against the window
        ++s.pressesTold;
        POINT p{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        int cx = -1, cy = -1;
        readGameCursor(cx, cy);
        LOG_INFO("items: a press (0x%X) at the window's (%ld, %ld), the game's cursor (%d, %d) - the target's (%.0f, "
                 "%.0f) by the %s; «Речі» at %d, %d %dx%d: part %d", m, p.x, p.y, cx, cy, tx, ty,
                 fromGame ? "game's cursor" : "message's point", s.layout.x, s.layout.y, s.layout.w, s.layout.h,
                 int(h.part));
    }
    if (h.part == iw::Part::None) {
        if (m == WM_LBUTTONDOWN || m == WM_RBUTTONDOWN) s.show.typing = false;  // a click elsewhere: the search lets go
        return false;
    }
    if (m == WM_MOUSEMOVE) return false;  // the hover is the frame's; the game's cursor goes on
    result = 0;
    if (m == WM_MOUSEWHEEL) {
        const int by = GET_WHEEL_DELTA_WPARAM(wp) > 0 ? -1 : 1;
        s.show.scroll = std::clamp(s.show.scroll + by, 0, iw::mostScroll(s.layout, s.shownItems.size()));
        return true;
    }
    if (m == WM_RBUTTONDOWN && h.part == iw::Part::Cell && h.index < int(s.shownItems.size())) {
        const size_t at = size_t(s.shownItems[size_t(h.index)]);
        if (GetKeyState(VK_MENU) < 0 && moveWhole(s, at, "Alt+right click")) return true;  // 3.0.22-beta.7
        const bool shown = card(s, at);
        if (s.told++ < 20)
            LOG_INFO("items: #%d's card %s", s.items[at].id, shown ? "asked of the game's item window (0xC)"
                                                                    : "not shown - the game's item window not made");
        return true;
    }
    if (m != WM_LBUTTONDOWN && m != WM_LBUTTONDBLCLK) return true;
    if (h.part != iw::Part::Search) s.show.typing = false;
    switch (h.part) {
        case iw::Part::Scroll:  // 3.0.18-beta.204: the thumb taken, or the strip pressed - it jumps there
            s.bar.press(s.layout, s.shownItems.size(), s.show.scroll, ty - float(s.layout.y));
            break;
        case iw::Part::Close: {
            const bool asked = closeGameWindow();
            if (s.told++ < 20)
                LOG_INFO("items: its close - %s", asked ? "the game's own window asked to close (its 0x87)"
                                                        : "the game's window not found");
            break;
        }
        case iw::Part::Tab:
            s.show.tab = iw::Tab(h.index);
            s.show.scroll = 0;
            keepState(s);
            break;
        case iw::Part::Search:
            s.show.typing = true;
            break;
        case iw::Part::Star:  // 3.0.11-beta.113: starred or not - «★»
            if (h.index < int(s.shownItems.size())) flipStar(s, s.items[size_t(s.shownItems[size_t(h.index)])].id);
            break;
        case iw::Part::Picked: putPicked(s, "its footer button"); break;  // 3.0.18-beta.156
        case iw::Part::Cell: {
            if (h.index >= int(s.shownItems.size())) break;
            const int at = s.shownItems[size_t(h.index)];
            if (putTarget() && (GetKeyState(VK_CONTROL) < 0 || GetKeyState(VK_SHIFT) < 0)) {  // .156: picked
                const int place = s.items[size_t(at)].index;
                if (GetKeyState(VK_SHIFT) < 0) s.picked.range(shownPlaces(s), place);
                else s.picked.toggle(place);
                s.lastCell = -1;
                break;
            }
            // 3.0.26-beta.7 (the chat's way B: a thing into the line): Shift+click, no storage or cart open - its
            // «[Name]» at the chat line's end (a link to «Довідник» there); a double click's second press nothing more
            if (!putTarget() && GetKeyState(VK_SHIFT) < 0 && !s.items[size_t(at)].plain.empty() &&
                (m == WM_LBUTTONDBLCLK ? chatwin::takesWords()
                                       : chatwin::putIntoLine("[" + s.items[size_t(at)].plain + "]"))) {
                s.lastCell = -1;
                break;
            }
            if (!s.picked.has(s.items[size_t(at)].index)) s.picked.clear();
            const ULONGLONG now = GetTickCount64();
            if ((h.index == s.lastCell && now - s.lastClick <= GetDoubleClickTime()) || m == WM_LBUTTONDBLCLK) {
                useCell(s, h.index, now, "a double click");
                s.lastCell = -1;
                s.press = -1;
            } else {  // a click, or a drag once it moves
                s.lastCell = h.index;
                s.lastClick = now;
                s.press = at;
                s.pressX = tx;
                s.pressY = ty;
                s.dragging = false;
            }
            break;
        }
        case iw::Part::Title:
            s.moving = true;
            s.grabX = tx - float(s.layout.x);
            s.grabY = ty - float(s.layout.y);
            break;
        default:
            break;
    }
    s.key.clear();
    return true;
}

bool key(UINT m, WPARAM wp, LPARAM lp) {
    State& s = state();
    (void)lp;
    if (s.shown && !s.show.typing && putTarget() && m == WM_KEYDOWN && wp == 'A' && GetKeyState(VK_CONTROL) < 0 &&
        !storagewin::shown()) {  // 3.0.18-beta.156: all the tab shows (the storage's own Ctrl+A first when open)
        s.picked.all(shownPlaces(s));
        s.key.clear();
        return true;
    }
    if (s.shown && !s.show.typing && m == WM_KEYDOWN && wp == VK_ESCAPE && s.picked.count()) {
        s.picked.clear();
        s.key.clear();
        return true;
    }
    if (!s.shown || !s.show.typing) return false;
    // 3.0.18-beta.72 (the big six, E): the new interface's field - any language, the clipboard, every key its own
    textfield::Field field{s.show.search, s.searchAll};
    uifield::Result r = uifield::Result::None;
    const bool took = uifield::key(field, m, wp, kMostTyped, r);
    s.show.search = field.text;
    s.searchAll = field.all;
    if (r == uifield::Result::Done) s.show.typing = false;
    if (r == uifield::Result::Changed) s.show.scroll = 0;
    return took;
}

void setGearBonuses(bool on) {  // 3.0.27-beta.13 (RO Classic+ idea 18)
    State& s = state();
    if (on == s.gearBonuses) return;
    s.gearBonuses = on;
    s.readAt = 0;  // the tips told anew at once
    LOG_INFO("items: [interface] gear_bonuses = %d", on ? 1 : 0);
}

bool shown() { return state().shown; }

const std::set<int>& starredIds() {  // 3.0.11-beta.115
    State& s = state();
    readStarred(s);
    return s.starred;
}

void toggleStar(int id) { flipStar(state(), id); }  // 3.0.11-beta.115

bool padThing(uagfx::padcarry::Thing& t, float& x, float& y, const panel::Picture*& icon, std::string& name) {
    const State& s = state();  // 3.0.11-beta.121
    if (!s.shown || s.padFocus < 0 || s.padFocus >= int(s.shownItems.size())) return false;
    const iw::Item& it = s.items[size_t(s.shownItems[size_t(s.padFocus)])];
    t = uagfx::padcarry::Thing{};
    t.from = uagfx::padcarry::From::Bag;
    t.index = it.index;
    t.id = it.id;
    t.type = it.type;
    t.location = it.identified ? uint32_t(it.location) : 0;  // an unknown one is not worn
    t.count = it.count;
    t.value = std::to_string(it.id);
    icon = it.icon;
    name = iw::nameOf(it);
    const int cell = s.padFocus - s.show.scroll * s.layout.columns;
    const panel::Box b = cell >= 0 && cell < int(s.layout.cells.size()) ? s.layout.cells[size_t(cell)] : s.layout.grid;
    x = float(s.layout.x) + b.x + b.w / 2;
    y = float(s.layout.y) + b.y + b.h / 2;
    return true;
}

bool open() {  // 3.0.11-beta.115: as the character block's button opens it
    if (gameWindow()) return true;
    if (!inGameWorld()) return false;
    reinterpret_cast<MakeFn>(uintptr_t(kMakeWindow))(kWindowMgr, kItemsWindow);
    const bool made = gameWindow() != 0;
    LOG_INFO("items: the game's «Речі» window %s for «Склад»", made ? "made" : "not made");
    return made;
}

bool giveDrag(uint32_t drag) {  // 3.0.11-beta.115
    if (!open()) return false;
    const uint32_t window = gameWindow();
    if (!window || read32(read32(window) + kDropSlot) != kItemsDrop) return false;
    reinterpret_cast<DropFn>(uintptr_t(kItemsDrop))(window, 0, 0, drag);
    state().readAt = 0;
    return true;
}

void drawToast(FrameRecord& record, gpu::Renderer& renderer) {
    (void)record;  // the old edition (its picture) gone: uaUI draws the toast (.158)
    (void)renderer;
}

void packet(const packets::Event& e) {
    const auto* p = std::get_if<packets::Pickup>(&e);
    State& s = state();
    if (!p || !p->ok) return;
    const auto& names = clienttables::itemNames();
    const auto it = names.find(std::to_string(p->item));
    const std::string name =
        it != names.end() ? utf8Of(widened(hotbar::spaced(it->second), s.codePage)) : "#" + std::to_string(p->item);
    s.fresh.insert(int(p->index));  // 3.0.11-beta.112: «нове» till pointed at, its words for 2 s
    s.toast = "+" + std::to_string(p->amount) + " " + name;
    s.toastUntil = GetTickCount64() + kToastMs;
    s.key.clear();
    if (s.gainsTold >= 40) return;
    ++s.gainsTold;
    const iw::Tab tab = iw::tabOf(p->type);
    const settings::Text words = tab == iw::Tab::Use     ? settings::Text::ItemsTabItems
                                 : tab == iw::Tab::Gear  ? settings::Text::ItemsTabGear
                                 : tab == iw::Tab::Cards ? settings::Text::ItemsTabCards
                                                         : settings::Text::ItemsTabEtc;
    LOG_INFO("items: %s #%d x%d came into the bag (its place %d, the server's kind %d) - «Речі» shows it under «%s»%s",
             name.c_str(), int(p->item), int(p->amount), int(p->index), int(p->type), say(words).c_str(),
             s.shown ? ", open now" : "");
}

void padCommand(PadCommand c) {
    State& s = state();
    if (!s.shown) return;
    const int n = int(s.shownItems.size()), cols = s.layout.columns > 0 ? s.layout.columns : 8;
    const auto keepInSight = [&] {  // the frame's row on the grid's rows
        const int row = s.padFocus / cols;
        if (row < s.show.scroll) s.show.scroll = row;
        if (row >= s.show.scroll + s.layout.rows) s.show.scroll = row - s.layout.rows + 1;
    };
    switch (c) {
        case PadCommand::Up: s.padFocus = std::max(0, s.padFocus - cols); keepInSight(); break;
        case PadCommand::Down: s.padFocus = std::min(std::max(0, n - 1), s.padFocus + cols); keepInSight(); break;
        case PadCommand::Left:  // 3.0.11-beta.115: past the left edge - into the window docked there
            if (s.padFocus % cols == 0 && windowstack::padCross(winstack::Win::Items, false)) break;
            s.padFocus = std::max(0, s.padFocus - 1);
            keepInSight();
            break;
        case PadCommand::Right:
            if ((s.padFocus % cols == cols - 1 || s.padFocus >= n - 1) &&
                windowstack::padCross(winstack::Win::Items, true))
                break;
            s.padFocus = std::min(std::max(0, n - 1), s.padFocus + 1);
            keepInSight();
            break;
        case PadCommand::Use: useCell(s, s.padFocus, GetTickCount64(), "the controller's A"); break;
        case PadCommand::Card:
            if (s.padFocus >= 0 && s.padFocus < n) card(s, size_t(s.shownItems[size_t(s.padFocus)]));
            break;
        case PadCommand::Assign: {  // 3.0.11-beta.121: X - «Взяти» (win/pad_carry; it took «Призначити»'s place)
            uagfx::padcarry::Thing t;
            float x = 0, y = 0;
            const panel::Picture* icon = nullptr;
            std::string name;
            if (padThing(t, x, y, icon, name)) padcarrywin::begin(t, x, y, icon, name);
            break;
        }
        case PadCommand::TabBack:
        case PadCommand::TabOn:
            s.show.tab = iw::Tab((int(s.show.tab) + (c == PadCommand::TabOn ? 1 : iw::kTabs - 1)) % iw::kTabs);
            s.padFocus = 0;
            s.show.scroll = 0;
            break;
        case PadCommand::Close: closeGameWindow(); break;
    }
}

void beforeGameDraw() {
    State& s = state();
    if (!s.on || !inGameWorld()) return;
    if (const uint32_t window = gameWindow()) hold(s, window, true);
    // 3.0.11-beta.186: its box of a thing picked up not drawn - «+N …» stands for it
    const uint32_t notice = read32(kNoticeAt);
    if (s.toastOn && notice && read32(notice) == kNoticeClass && read32(notice + kShown) &&
        write32(notice + kShown, 0) && !s.noticeHidden) {
        s.noticeHidden = true;
        LOG_INFO("items: the game's box of a thing picked up hidden - «+N …» over the bag stands for it "
                 "([interface] item_toast)");
    }
}

bool box(int& x, int& y, int& w, int& h) {  // 3.0.11-beta.109
    const State& s = state();
    if (!s.shown) return false;
    x = s.layout.x;
    y = s.layout.y;
    w = s.layout.w;
    h = s.layout.h;
    return true;
}

void moveTo(int x, int y, bool keep) {  // 3.0.11-beta.109: question 4 - beside the window standing in its own place
    State& s = state();
    if (!s.shown) return;
    const int roomX = std::max(1, s.targetW - s.layout.w), roomY = std::max(1, s.targetH - s.layout.h);
    s.fx = std::clamp(float(x) / float(roomX), 0.0f, 1.0f);
    s.fy = std::clamp(float(y) / float(roomY), 0.0f, 1.0f);
    s.layout.x = x;
    s.layout.y = y;
    if (keep) keepState(s);
}

bool moving() { return state().shown && state().moving; }  // 3.0.11-beta.111

const std::vector<iw::Item>& lastBag() { return state().items; }

// 3.0.21-beta.13: the things picked now (Ctrl, Shift, Ctrl+A) - the key hints' picks learned
int pickedCount() { return int(state().picked.count()); }

}  // namespace uagfx::win::itemswin
