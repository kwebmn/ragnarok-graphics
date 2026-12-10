#include "win/carry_icon.hpp"
#include "win/game_memory.hpp"
#include "win/ui_field.hpp"
#include "win/stash_watch.hpp"
#include "win/storage_window.hpp"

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
#include "win/ask_card.hpp"
#include "win/chances_watch.hpp"
#include "win/client_tables.hpp"
#include "win/info_card.hpp"
#include "win/code_page.hpp"
#include "win/game_camera.hpp"
#include "win/item_window.hpp"
#include "win/cart_window.hpp"
#include "win/item_net.hpp"
#include "win/log.hpp"
#include "win/pad_carry.hpp"
#include "win/paths.hpp"
#include "win/picture_draw.hpp"
#include "win/real_ddraw.hpp"
#include "win/ui_cost.hpp"
#include "win/window_input.hpp"
#include "win/window_shadow.hpp"
#include "win/item_grid_ui.hpp"
#include "win/uaui.hpp"
#include "win/window_stack.hpp"
#include "win/words.hpp"

namespace uagfx::win::storagewin {
namespace {

namespace iw = uagfx::itemwin;

// uaRO.exe's: the windows' manager's storage window (UI window 0x21, made at the server's 0x00f2 and gone at its
// 0x00f8; its class's vtable, its SendMsg FUN_004bb8a0 - message 6 with 0x87 its close button: the game mode's 0x3F -
// and its drop FUN_004bb6c0 - a bag thing's drag: the count window, mode 7, or straight in for one), a window's shown
// flag; the item card's window (0xC, its message 0x18 an ITEM_INFO), MakeWindow FUN_004d42d0
constexpr uint32_t kWindowMgr = 0x727ED8, kStorageAt = kWindowMgr + 0x114, kStorageClass = 0x69B938;
constexpr uint32_t kShown = 0x38, kSendMsgSlot = 0x94, kStorageSendMsg = 0x4BB8A0, kDropSlot = 0x2C;
constexpr uint32_t kStorageDrop = 0x4BB6C0, kMakeWindow = 0x4D42D0;
constexpr int kButtonMsg = 6, kCloseButton = 0x87, kItemCard = 0xC, kShowItem = 0x18;
// The game mode (its SendMsg FUN_005707d0 at vtable + 0x14): 0x3C a storage thing's drag begun (its place, how many -
// the storage window's press FUN_004bb2a0), 0x11 a bag thing's (as «Речі»'s press), 0x12 let go at the cursor's x, y,
// 0x13 the drag ended; its drag at +0x32C (the kind, the place, ... how many at +0x10)
constexpr uint32_t kModeNow = 0x74B57C, kModeMsgSlot = 0x14, kModeMsg = 0x5707D0, kDragInfo = 0x32C;
constexpr int kStorageDragMsg = 0x3C, kBagDragMsg = 0x11, kDropMsg = 0x12, kEndDragMsg = 0x13;
// The storage: the session's list (+0xF40, its count +0xF44), each node's ITEM_INFO at +8 as the bag's
constexpr uint32_t kSession = 0x771148, kStorage = kSession + 0xF40, kStorageCount = kSession + 0xF44, kInfo = 8;
// 3.0.24-beta.136 (R-DZPF2T, the tester's guild storage of 1070 things - 2338 places): the list read whole; 1000 left
// the rest out (no card of the game's for them, their tab by a kind of 0 - «Витратне»), a crash at the card
constexpr size_t kInfoSize = 0x48, kMostNodes = 4000;
constexpr ULONGLONG kReadMs = 500, kBlinkMs = 530, kTipMs = 400;
constexpr size_t kMostTyped = 72;  // bytes (3.0.18-beta.72: UTF-8 - 24 letters of any language)

using ModeMsgFn = int(__attribute__((thiscall)) *)(uint32_t mode, int msg, int a, int b, int c);
using MakeFn = uint32_t(__attribute__((thiscall)) *)(uint32_t manager, int id);
using DropFn = void(__attribute__((thiscall)) *)(uint32_t self, int x, int y, uint32_t drag);

bool g_packets = false;  // 3.0.24-beta.4: [interface] storage_packets

struct State {
    iw::BarDrag bar;  // 3.0.18-beta.204: the scroll bar held
    // 3.0.18-beta.155 (the owner: several things picked with Ctrl and taken together): the things picked
    // (Ctrl / Shift / Ctrl+A), those being taken into the bag (one each 250 ms, a stack's count all)
    itempick::Picked picked;
    std::vector<int> takeQueue;
    itempick::Pace takePace;  // 3.0.22-beta.7: the batch's pace - the last one's «how many» answered too
    bool searchAll = false;  // 3.0.18-beta.72: Ctrl+A in the search
    // 3.0.24-beta.51 (the audit 28.11, S1): «Упорядкувати» on (the shown by kind and name, the server's order kept),
    // the own button pointed at
    bool sorted = false;
    int hoverAct = -1;
    itemgridui::Ui grid;  // 3.0.18-beta.27: the window drawn by uaUI
    int gridGen = 0;
    bool gridShown = false;
    WindowShadow shadow;
    WindowEdge edge;  // the top of two or more windows (win/window_stack)
    int tipOf = -1;   // the cell pointed at since tipSince
    ULONGLONG tipSince = 0;
    bool on = false, shown = false, hid = false, stateRead = false, bagAsked = false;
    unsigned codePage = 0;
    float k = 0, scale = 1;
    int targetW = 0, targetH = 0;
    float fx = 0.30f, fy = 0.23f;  // its place: a share of the free room to its left and above it
    std::vector<iw::Item> items;
    std::vector<uint32_t> infos;  // each thing's ITEM_INFO in the game's memory (its card's)
    ULONGLONG readAt = 0;
    uint32_t countRead = 0;  // the session's count at the last read
    int places = 0, most = 0;  // 0x00f2's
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
    int lastCell = -1;
    ULONGLONG lastClick = 0;
    int told = 0, pressesTold = 0;
    int press = -1;  // the pressed thing (of `items`), -1 none: dragged once the cursor moves, else a click
    float pressX = 0, pressY = 0;
    bool dragging = false;
    int padFocus = 0;
    bool padNow = false;
    panel::Picture dragIcon;  // the dragged thing's icon under the cursor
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
    const uint32_t w = read32(kStorageAt);
    return w && read32(w) == kStorageClass ? w : 0;
}

// Its shown flag held at 0 while the new one shows it, back after
void hold(State& s, uint32_t window, bool on) {
    if (!window) {
        s.hid = false;
        return;
    }
    if (on) {
        if (read32(window + kShown) && write32(window + kShown, 0) && !s.hid) {
            LOG_INFO("storage: the game's storage window hidden for «Склад» (its shown flag 0)");
            s.hid = true;
        }
    } else if (s.hid) {
        write32(window + kShown, 1);
        s.hid = false;
        LOG_INFO("storage: the game's storage window back");
    }
}

uint32_t modeNow() {
    const uint32_t mode = read32(kModeNow);
    return mode && inGameWorld() && read32(read32(mode) + kModeMsgSlot) == kModeMsg ? mode : 0;
}

bool modeMsg(int msg, int a, int b) {
    const uint32_t mode = modeNow();
    if (!mode) return false;
    reinterpret_cast<ModeMsgFn>(uintptr_t(kModeMsg))(mode, msg, a, b, 0);
    return true;
}

void readState(State& s) {
    if (s.stateRead) return;
    s.stateRead = true;
    std::string text;
    if (!readTextFile(layout::join(gameDir(), layout::kStorageState), text)) return;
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
        } else if (std::sscanf(line.c_str(), "tab %d", &tab) == 1 && tab >= 0 && tab < iw::kTabs) {
            s.show.tab = iw::Tab(tab);
        }
    }
}

void keepState(const State& s) {
    char text[64];
    std::snprintf(text, sizeof text, "at %.4f %.4f\ntab %d\n", s.fx, s.fy, int(s.show.tab));
    const std::string path = layout::join(gameDir(), layout::kStorageState);
    if (!writeFileAtomic(path, std::string(text))) LOG_INFO("storage: %s cannot be written", path.c_str());
}

// The storage as the session has it
void readStorage(State& s) {
    s.items.clear();
    s.infos.clear();
    const auto& names = clienttables::itemNames();
    const auto& unknown = clienttables::unknownNames();
    const auto& files = clienttables::itemFiles();
    const uint32_t head = read32(kStorage);
    s.countRead = read32(kStorageCount);
    if (!head) return;
    const std::set<int>& stars = itemswin::starredIds();  // «Речі»'s «★»
    uint32_t node = read32(head);
    for (size_t n = 0; node && node != head && n < kMostNodes; ++n, node = read32(node)) {
        uint8_t raw[kInfoSize] = {};
        if (!readGame(node + kInfo, raw, sizeof raw)) break;
        const uint32_t index = rd32(raw, 0x08), ptr = rd32(raw, 0x30), len = rd32(raw, 0x34);
        if (!index || !ptr || !len || len > 16) continue;
        char digits[17] = {};
        if (!readGame(ptr, digits, len)) continue;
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
        // 3.0.18-beta.118 (the owner: «в вендинге не видно карт»): its cards in its name, as the game names it
        it.name = cardnames::namedFromInfo(it.name, raw, clienttables::cardWords());
        it.name = infocardwin::withSlots(it.name, it.id, raw);  // 3.0.18-beta.145: «Jur [3]»
        it.elementRgb = infocardwin::elementColour(it.id, raw);  // 3.0.18-beta.144
        const auto f = files.find(id);
        if (f != files.end()) it.icon = clienttables::icon(f->second, iw::iconSide(s.scale), 4 * s.scale);
        it.starred = stars.count(it.id) > 0;
        s.items.push_back(it);
        s.infos.push_back(node + kInfo);
    }
}

// 3.0.24-beta.4 (items via packets): the storage as the server told it (win/item_net) - its things, their counts;
// the game's own list gives only the words and the picture of a thing it also holds (its card, its slots' cards)
void readStoragePackets(State& s) {
    readStorage(s);
    std::vector<iw::Item> game = std::move(s.items);
    std::vector<uint32_t> gameInfos = std::move(s.infos);
    s.items.clear();
    s.infos.clear();
    const auto& names = clienttables::itemNames();
    const auto& files = clienttables::itemFiles();
    for (const itemstate::Item& x : itemnet::state().storage()) {
        iw::Item it;
        uint32_t info = 0;
        for (size_t k = 0; k < game.size(); ++k)
            if (game[k].index == int(x.index) && game[k].id == int(x.id)) {
                it = game[k];
                info = gameInfos[k];
                break;
            }
        if (!info) {  // the game has none such: its number's words and picture
            it.index = int(x.index);
            it.id = int(x.id);
            it.identified = x.identified;
            it.refine = x.refine;
            it.type = iw::kindOfServer(x.type, x.places);  // 3.0.24-beta.136: its tab (was 0 - «Витратне»)
            const std::string id = std::to_string(x.id);
            const auto w = names.find(id);
            it.name = w == names.end() ? "#" + id : utf8Of(widened(hotbar::spaced(w->second), s.codePage));
            const auto f = files.find(id);
            if (f != files.end()) it.icon = clienttables::icon(f->second, iw::iconSide(s.scale), 4 * s.scale);
        }
        it.count = int(x.amount);
        s.items.push_back(it);
        s.infos.push_back(info);
    }
}

// Played with the controller - its buttons in the tip («A: у сумку · Y: картка»)
iw::Texts texts(bool pad = false);

iw::Texts texts(bool pad) {
    iw::Texts t;
    t.title = say(settings::Text::StorageTitle);
    t.tabs[0] = say(settings::Text::ItemsTabAll);
    t.tabs[1] = say(settings::Text::ItemsTabItemsShort);  // 3.0.24-beta.20: the tabs' column - short words
    t.tabs[2] = say(settings::Text::ItemsTabGearShort);
    t.tabs[3] = say(settings::Text::ItemsTabCards);
    t.tabs[4] = say(settings::Text::ItemsTabEtc);
    t.tabs[5] = say(settings::Text::ItemsTabStarred);  // 3.0.24-beta.20: a word (no ★ in the font)
    t.search = say(settings::Text::ItemsSearch);
    t.weight = say(settings::Text::StoragePlaces);
    t.keys = say(itemui::hintOf(itemui::Window::Storage));  // 3.0.24-beta.20
    t.all = say(settings::Text::StorageTake);
    t.info = say(settings::Text::ItemsInfo);
    if (pad) {
        t.all = std::string(uapad::buttonLabel(0)) + ": " + say(settings::Text::StoragePadTake);
        std::string more = say(settings::Text::StoragePadMore);  // 3.0.11-beta.121: X takes, Y its card
        if (const size_t at = more.find("{1}"); at != std::string::npos) more.replace(at, 3, uapad::buttonLabel(2));
        if (const size_t at = more.find("{2}"); at != std::string::npos) more.replace(at, 3, uapad::buttonLabel(3));
        t.info = more;
    }
    return t;
}

float measure(const std::string& utf8Text, float px, bool bold) {
    return float(wordsWidth(utf8Wide(utf8Text), px, bold));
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
    uapad::gamewindow::setBlocked(uapad::gamewindow::Blocker::Storage, game, &r, false);
}

void hide(State& s) {
    if (s.shown) uapad::gamewindow::setBlocked(uapad::gamewindow::Blocker::Storage, nullptr, nullptr, false);
    if (s.dragging) windrag::clear();
    s.shown = false;
    s.moving = false;
    s.press = -1;
    s.dragging = false;
}

void place(State& s) {
    const iw::Texts t = texts();
    // 3.0.24-beta.48: its own columns and rows (the corner's whole cells), its cell's step for the corner
    s.layout = iw::layout(0, 0, s.scale, t, measure, windowstack::cellsOf(winstack::Win::Storage));
    windowstack::setCellStep(winstack::Win::Storage, iw::cellStep(s.scale));
    s.grid.refit(s.layout);  // 3.0.18-beta.94: the live grid's boxes - the clicks and drops where it draws
    const int roomX = std::max(0, s.targetW - s.layout.w), roomY = std::max(0, s.targetH - s.layout.h);
    s.layout.x = int(std::lround(s.fx * float(roomX)));
    s.layout.y = int(std::lround(s.fy * float(roomY)));
}

// A storage thing into the bag at once, as a drag of it let go over «Речі»: the game's drag of it begun (0x3C) and
// given to the game's «Речі» window's drop (made first when not open) - the game's count window for a stack
const char* take(State& s, const iw::Item& it, bool howMany = false) {
    if (g_packets) {  // 3.0.24-beta.4: the driver's own packet
        // 3.0.24-beta.7 (the owner: «делай склад»): a stack by a double click or a drag asks how many (our own
        // «Скільки штук»); Alt+RMB and the picked ones go whole
        if (howMany && it.count > 1) {
            const int index = it.index;
            // 3.0.24-beta.22 (the spec's «Скільки штук»: «предел по весу и месту»): no more than the bag takes
            const itemnet::Fit fit = itemnet::fitIn(itemstate::Where::Bag, it.id, it.count);
            if (fit.most <= 0) return "nothing of it fits in the bag (its weight or places)";
            askcardwin::askCount(say(settings::Text::CountBag), fit.most, [index](int n) {
                itemnet::ask(itemactions::Kind::FromStorage, uint16_t(index), uint32_t(n));
            }, fit.words);
            return "asked how many (items via packets)";
        }
        const itemactions::Result r = itemnet::ask(itemactions::Kind::FromStorage, uint16_t(it.index),
                                                   uint32_t(std::max(1, it.count)));
        s.readAt = 0;
        return r == itemactions::Result::Sent ? "sent by the driver (items via packets)"
               : r == itemactions::Result::Busy ? "waits for the one before (items via packets)"
                                                : "not sent (items via packets)";
    }
    const uint32_t mode = modeNow();
    if (!mode) return "not taken (the game mode not found)";
    if (!modeMsg(kStorageDragMsg, it.index, it.count) || read32(mode + kDragInfo) != 6)
        return "not taken (the game began no drag of it)";
    if (!itemswin::giveDrag(mode + kDragInfo)) {
        modeMsg(kEndDragMsg, 0, 0);
        return "not taken (the game's «Речі» window not made)";
    }
    s.readAt = 0;
    return it.count > 1 ? "given to the game's «Речі» window's drop (its count window)" : "taken into the bag";
}

// The pressed thing let go after a drag: the game's drag of it begun (0x3C, as its own window's press) and let go at
// once where the cursor is (0x12, as its frame on the button's coming up): over «Речі» its drop takes it
const char* dropAt(const iw::Item& it) {
    if (g_packets) {  // 3.0.24-beta.4: let go out of «Склад» - into the bag, ours; .8 over «Візок» - into the cart
        int gx = 0, gy = 0;
        if (readGameCursor(gx, gy) && cartwin::over(gx, gy)) {
            if (it.count > 1) {
                const int index = it.index;
                const itemnet::Fit fit = itemnet::fitIn(itemstate::Where::Cart, it.id, it.count);  // 3.0.24-beta.22
                if (fit.most <= 0) return "nothing of it fits in the cart (its weight or places)";
                askcardwin::askCount(say(settings::Text::CountCart), fit.most, [index](int n) {
                    itemnet::ask(itemactions::Kind::StorageToCart, uint16_t(index), uint32_t(n));
                }, fit.words);
                return "asked how many (into the cart)";
            }
            itemnet::ask(itemactions::Kind::StorageToCart, uint16_t(it.index), 1);
            return "sent into the cart by the driver";
        }
        return take(state(), it, true);
    }
    int cx = 0, cy = 0;
    if (!readGameCursor(cx, cy)) return "not dropped (no cursor)";
    if (!modeMsg(kStorageDragMsg, it.index, it.count)) return "not dropped (the game mode not found)";
    modeMsg(kDropMsg, cx, cy);
    return "let go through the game's own drop";
}

bool card(const State& s, size_t at) {
    if (at >= s.infos.size()) return false;
    // 3.0.24-beta.136 (R-DZPF2T: uaRO.exe 0x478569 read at 0x34): a thing the game's list does not hold has no
    // ITEM_INFO - the game's card would read it at 0
    if (!s.infos[at]) {
        static int told = 0;
        if (told++ < 10)
            LOG_INFO("storage: #%d has no record in the game's own list - its card not asked of the game",
                     at < s.items.size() ? s.items[at].id : 0);
        return false;
    }
    const uint32_t window = reinterpret_cast<MakeFn>(uintptr_t(kMakeWindow))(kWindowMgr, kItemCard);
    const uint32_t send = window ? read32(read32(window) + kSendMsgSlot) : 0;
    if (!send) return false;
    reinterpret_cast<SendMsgFn>(uintptr_t(send))(window, 0, kShowItem, int(s.infos[at]), 0, 0);
    return true;
}

bool closeGameWindow() {
    if (g_packets) {  // 3.0.24-beta.4: the server closes it (0x00f8) and the game's window with it
        itemnet::ask(itemactions::Kind::CloseStorage, 0, 0);
        return true;
    }
    const uint32_t window = gameWindow();
    if (!window || read32(read32(window) + kSendMsgSlot) != kStorageSendMsg) return false;
    reinterpret_cast<SendMsgFn>(uintptr_t(kStorageSendMsg))(window, 0, kButtonMsg, kCloseButton, 0, 0);
    return true;
}

// 3.0.18-beta.155: the picked ones into the bag, one a step
void takePicked(State& s, const char* how) {
    if (!s.picked.count()) return;
    s.takeQueue = s.picked.list();
    s.takePace.next = 0;
    s.picked.clear();
    if (s.told++ < 30) LOG_INFO("storage: %s - %zu picked thing(s) into the bag", how, s.takeQueue.size());
    s.key.clear();
}

void takeSteps(State& s) {
    itempick::step(s.takePace, GetTickCount64(), s.takeQueue.size(), askcardwin::countAll, [&] {
        const int index = s.takeQueue.front();
        s.takeQueue.erase(s.takeQueue.begin());
        for (const iw::Item& it : s.items)
            if (it.index == index) {
                take(s, it);
                break;
            }
    });
}

// 3.0.24-beta.51 (the audit 28.11, S1): «Склад»'s own buttons - «Упорядкувати» (the shown by kind and name, on and
// off), «Покласти все з «Різне»» (the bag's misc things, not the starred, into it), «Забрати все з вкладки» (the
// tab's shown, whole, into the bag - one a step, as the picked)
void act(State& s, int which) {
    if (which == 0) {
        s.sorted = !s.sorted;
        s.show.scroll = 0;
        if (s.told++ < 30) LOG_INFO("storage: «Упорядкувати» %s", s.sorted ? "on" : "off");
    } else if (which == 1) {
        const int n = itemswin::putAll(iw::toPut(itemswin::lastBag(), iw::Tab::Etc), "«Покласти все з «Різне»»");
        if (s.told++ < 30) LOG_INFO("storage: «Покласти все з «Різне»» - %d thing(s) on their way", n);
    } else if (which == 2 && (s.show.tab != iw::Tab::All || !s.show.search.empty())) {
        if (s.takeQueue.empty()) s.takePace.next = 0;
        int n = 0;
        for (const int i : s.shownItems) {
            const int index = s.items[size_t(i)].index;
            if (std::find(s.takeQueue.begin(), s.takeQueue.end(), index) == s.takeQueue.end())
                s.takeQueue.push_back(index), ++n;
        }
        if (s.told++ < 30) LOG_INFO("storage: «Забрати все з вкладки» - %d thing(s) into the bag", n);
    }
    s.key.clear();
}

// 3.0.22-beta.7 (a player: «Alt + Right Click instead of dragging»; the owner: «делай»): a thing whole into the bag -
// a batch of one (its «how many» answered «all of it», no more than the weight lets in)
void takeWhole(State& s, size_t at, const char* how) {
    if (at >= s.items.size()) return;
    const iw::Item& it = s.items[at];
    for (const int queued : s.takeQueue)
        if (queued == it.index) return;  // on its way already
    if (s.takeQueue.empty()) s.takePace.next = 0;
    s.takeQueue.push_back(it.index);
    if (s.told++ < 30) LOG_INFO("storage: %s on #%d x%d - the whole of it into the bag", how, it.id, it.count);
    s.key.clear();
}

std::vector<int> shownPlaces(const State& s) {
    std::vector<int> out;
    for (const int i : s.shownItems) out.push_back(s.items[size_t(i)].index);
    return out;
}

void takeCell(State& s, int shownIndex, const char* how) {
    if (shownIndex < 0 || shownIndex >= int(s.shownItems.size())) return;
    const iw::Item it = s.items[size_t(s.shownItems[size_t(shownIndex)])];
    const char* did = take(s, it, true);
    if (s.told++ < 30) LOG_INFO("storage: %s on #%d x%d - %s", how, it.id, it.count, did);
}


}  // namespace

static void frameInner(HWND game, bool on, unsigned codePage, double k, int targetWidth,
                       int targetHeight) {
    State& s = state();
    s.codePage = codePage;
    if (on != s.on) {
        s.on = on;
        s.key.clear();
        LOG_INFO("storage: [interface] storage = %d", on ? 1 : 0);
    }
    const bool world = inGameWorld();
    const uint32_t window = world ? gameWindow() : 0;
    if (world) hold(s, window, on);
    if (!on || !window || !game || k <= 0 || targetWidth <= 0 || targetHeight <= 0) {
        s.show.typing = false;
        s.bagAsked = false;
        hide(s);
        return;
    }
    readState(s);
    // 3.0.18-beta.151: times its own size (its corner pulled)
    const float scale = uistyle::itemScale(k) * windowstack::sizeOf(winstack::Win::Storage);
    s.k = float(k);
    s.scale = scale;
    s.targetW = targetWidth;
    s.targetH = targetHeight;
    const ULONGLONG now = GetTickCount64();
    if (!s.shown) {  // just opened: «Речі» beside it (made before the game draws its windows)
        s.bagAsked = true;
        s.readAt = 0;
        LOG_INFO("storage: the Kafra storage open - «Склад» shows it (%d of %d places)", s.places, s.most);
    }
    itemnet::frame();  // 3.0.24-beta.4: the waits' time-outs
    if (now - s.readAt >= kReadMs || read32(kStorageCount) != s.countRead) {
        s.readAt = now;
        if (g_packets) readStoragePackets(s);
        else readStorage(s);
        stashwatch::note(stashbook::Kind::Storage, s.items, s.codePage);  // 3.0.11-beta.286
        stashwatch::prices(s.items);  // 3.0.11-beta.287: the site's market in the tips
    }
    s.show.weight = s.places;
    s.show.weightMost = s.most;
    s.show.zeny = -1;
    {  // 3.0.18-beta.155: the picks - those gone let go, the footer's button, a batch being taken
        std::vector<int> there;
        for (const iw::Item& it : s.items) there.push_back(it.index);
        s.picked.keepOnly(there);
        s.show.picked = s.picked.list();
        s.show.pickedText = s.picked.count()
                                ? settings::fmt(say(settings::Text::StorageTakePicked),
                                                {std::to_string(s.picked.count())})
                                : "";
        takeSteps(s);
    }
    place(s);
    s.shownItems = iw::shownOf(s.items, s.show.tab, s.show.search);
    if (s.sorted) s.shownItems = iw::sortedOf(s.items, s.shownItems);  // 3.0.24-beta.51
    s.show.also =  // 3.0.11-beta.286
        stashwatch::also(s.show.search, s.codePage, {stashbook::Kind::Storage, stashbook::Kind::Bag});
    if (g_packets) {  // 3.0.24-beta.4: why an action did not end well, in the footer for a while
        const std::string words = itemnet::lastWords();
        if (!words.empty()) s.show.also = words;
    }
    s.show.scroll = std::clamp(s.show.scroll, 0, iw::mostScroll(s.layout, s.shownItems.size()));
    s.show.caretOn = (now / kBlinkMs) % 2 == 0;
    s.show.hover = -1;
    s.show.hoverTab = -1;
    s.show.hoverClose = false;
    int cx = 0, cy = 0;
    if (readHoverCursor(cx, cy) && !s.moving) {
        const float lx = float(cx) * float(k) - float(s.layout.x), ly = float(cy) * float(k) - float(s.layout.y);
        const iw::Hit h = iw::hitTest(s.layout, s.shownItems.size(), s.show.scroll, lx, ly);
        if (h.part == iw::Part::Cell) s.show.hover = h.index;
        if (h.part == iw::Part::Tab) s.show.hoverTab = h.index;
        s.show.hoverClose = h.part == iw::Part::Close;
        s.hoverAct = h.part == iw::Part::Act ? h.index : -1;  // 3.0.24-beta.51
    } else {
        s.hoverAct = -1;
    }
    if (s.show.hover != s.tipOf) {
        s.tipOf = s.show.hover;
        s.tipSince = now;
    }
    s.show.tip = s.show.hover >= 0 && now - s.tipSince >= kTipMs;
    s.padNow = uapad::runtime::navLook().shown;
    s.show.dropping = windrag::now().kind == windrag::Kind::Item;  // a bag thing dragged: lit, a drop here stores it
    if (s.padNow && !s.shownItems.empty()) {
        s.padFocus = std::clamp(s.padFocus, 0, int(s.shownItems.size()) - 1);
        s.show.hover = s.padFocus;
        s.show.tip = true;
    }
    std::string key = std::to_string(s.layout.x) + ',' + std::to_string(s.layout.y) + ';' + std::to_string(scale) +
                      ';' + std::to_string(int(s.show.tab)) + ';' + std::to_string(s.show.scroll) + ';' +
                      std::to_string(s.show.hover) + (s.show.tip ? "t" : "") + ',' + std::to_string(s.show.hoverTab) +
                      (s.show.hoverClose ? "x" : "") + ';' + s.show.search + (s.show.typing ? "|t" : "") +
                      (s.show.typing && s.show.caretOn ? "c" : "") + (s.show.dropping ? "D" : "") + ';' +
                      std::to_string(s.places) + '/' + std::to_string(s.most) + ';' + (s.padNow ? "P;" : ";") +
                      (s.sorted ? "S" : "") + std::to_string(s.hoverAct) + ';';  // 3.0.24-beta.51
    key += 'h' + std::to_string(iw::keyOf(s.items));  // 3.0.19-beta.47: the things as one number, not a string each
    if (const std::string drawn = key + '#' + std::to_string(uistyle::generation()) + (uaui::ready() ? "u" : "");
        drawn != s.key) {  // 3.0.18-beta.27: uaUI's or the picture
        s.key = drawn;
        render(s);
    }
    s.shown = true;
    block(s, game);
}

void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight) {
    frameInner(game, on, codePage, k, targetWidth, targetHeight);
    State& s = state();
    s.grid.acts = {uikit::itemgrid::ActV{say(settings::Text::StorageSort), s.sorted, s.hoverAct == 0},  // .51
                   uikit::itemgrid::ActV{say(settings::Text::StoragePutEtc), false, s.hoverAct == 1}};
    if (s.show.tab != iw::Tab::All || !s.show.search.empty())  // «Усе» unsearched: the whole storage - too much
        s.grid.acts.push_back(uikit::itemgrid::ActV{say(settings::Text::StorageTakeTab), false, s.hoverAct == 2});
    s.gridShown = s.grid.frame("storage", s.shown, s.layout.x, s.layout.y, s.gridGen, s.layout, s.items, s.shownItems,
                               s.show, texts(s.padNow), measure);
}

void draw(FrameRecord& record, gpu::Renderer& renderer) {
    State& s = state();
    s.grid.raise();  // 3.0.18-beta.43: at its place in the windows' stack
    if (!s.shown || s.k <= 0 || ((s.picture.width <= 0 || s.picture.height <= 0) && !s.gridShown)) return;
    int cursor = -1, cx = 0, cy = 0;  // under the game's own cursor, as the minimap
    const bool known = readGameCursor(cx, cy);
    if (known) cursor = panel::cursorDraw(record, float(cx), float(cy));
    const panel::Box& g = s.layout.glass;
    // 3.0.18-beta.43: the shadow the driver's, under uaUI's window too
    s.shadow.draw(record, renderer, s.layout.x + int(g.x), s.layout.y + int(g.y), int(g.w), int(g.h),
                  12 * s.scale, s.scale, s.k);
    const panel::Picture* icon = s.dragging && s.press >= 0 && size_t(s.press) < s.items.size()
                                     ? s.items[size_t(s.press)].icon
                                     : nullptr;
    if (icon && icon->width > 0 && known) {  // the dragged thing's icon under the cursor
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
    if (g_packets && drag && read32(drag) == 1) {  // 3.0.24-beta.4: a bag thing's drag - the driver's own packet
        const int place = int(read32(drag + 4)), count = int(read32(drag + 0x10));
        modeMsg(kEndDragMsg, 0, 0);
        if (count > 1) {  // 3.0.24-beta.7: a stack - how many (our own «Скільки штук»)
            // 3.0.24-beta.22 (the spec's «Скільки штук»: «у склад влізе 87»): no more than the storage's places take
            const itemstate::Item* was = itemnet::state().find(itemstate::Where::Bag, uint16_t(place));
            const itemnet::Fit fit = itemnet::fitIn(itemstate::Where::Storage, was ? was->id : 0, count);
            if (fit.most <= 0) {
                if (s.told++ < 30) LOG_INFO("storage: a bag stack (place %d) - no place for it in «Склад»", place);
                return true;
            }
            askcardwin::askCount(say(settings::Text::CountStorage), fit.most, [place](int n) {
                itemnet::ask(itemactions::Kind::ToStorage, uint16_t(place), uint32_t(n));
            }, fit.words);
            if (s.told++ < 30) LOG_INFO("storage: a bag stack (place %d, %d) let go over «Склад» - how many", place,
                                        count);
            s.readAt = 0;
            return true;
        }
        const itemactions::Result r = itemnet::ask(itemactions::Kind::ToStorage, uint16_t(place), 1);
        if (s.told++ < 30)
            LOG_INFO("storage: a bag thing (place %d) let go over «Склад» - %s", place,
                     r == itemactions::Result::Sent ? "sent by the driver" : "not sent");
        s.readAt = 0;
        return true;
    }
    const uint32_t window = gameWindow();
    if (!window || read32(read32(window) + kDropSlot) != kStorageDrop) return false;
    reinterpret_cast<DropFn>(uintptr_t(kStorageDrop))(window, 0, 0, drag);
    if (s.told++ < 30) LOG_INFO("storage: a drag let go over «Склад» - given to the game's storage window's drop");
    s.readAt = 0;
    return true;
}

bool put(int index, int count) {
    State& s = state();
    if (g_packets && s.shown) {  // 3.0.24-beta.4: the driver's own packet
        s.readAt = 0;
        return itemnet::ask(itemactions::Kind::ToStorage, uint16_t(index), uint32_t(std::max(1, count))) ==
               itemactions::Result::Sent;
    }
    const uint32_t window = s.shown ? gameWindow() : 0;
    const uint32_t mode = modeNow();
    if (!window || !mode || read32(read32(window) + kDropSlot) != kStorageDrop) return false;
    if (!modeMsg(kBagDragMsg, index, count) || read32(mode + kDragInfo) != 1) return false;
    reinterpret_cast<DropFn>(uintptr_t(kStorageDrop))(window, 0, 0, mode + kDragInfo);
    s.readAt = 0;
    return true;
}

// 3.0.24-beta.46 (the audit 28.11: a double click on Jellopy ×99 in «Речі» put all 99 into «Склад», while a double
// click in «Склад» asks): a stack from the bag asks how many as well (our «Скільки штук», no more than fits)
bool putAsk(int index, int id, int count) {
    State& s = state();
    if (!g_packets || !s.shown || count <= 1) return put(index, count);
    const itemnet::Fit fit = itemnet::fitIn(itemstate::Where::Storage, id, count);
    if (fit.most <= 0) {
        if (s.told++ < 30) LOG_INFO("storage: #%d x%d - nothing of it fits in the storage", id, count);
        return false;
    }
    askcardwin::askCount(say(settings::Text::CountStorage), fit.most, [index](int n) {
        itemnet::ask(itemactions::Kind::ToStorage, uint16_t(index), uint32_t(n));
    }, fit.words);
    s.readAt = 0;
    return true;
}

bool takeIndex(int index, int count) {  // 3.0.11-beta.121
    State& s = state();
    for (const iw::Item& it : s.items)
        if (it.index == index) {
            iw::Item one = it;
            one.count = count > 0 && count < it.count ? count : it.count;
            const char* did = take(s, one);
            if (s.told++ < 30) LOG_INFO("storage: the controller's carry - #%d %s", it.id, did);
            return true;
        }
    return false;
}

bool padThing(uagfx::padcarry::Thing& t, float& x, float& y, const panel::Picture*& icon, std::string& name) {
    const State& s = state();  // 3.0.11-beta.121
    if (!s.shown || s.padFocus < 0 || s.padFocus >= int(s.shownItems.size())) return false;
    const iw::Item& it = s.items[size_t(s.shownItems[size_t(s.padFocus)])];
    t = uagfx::padcarry::Thing{};
    t.from = uagfx::padcarry::From::Storage;
    t.index = it.index;
    t.id = it.id;
    t.type = it.type;
    t.location = uint32_t(it.location);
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
    if (s.press >= 0 && (m == WM_MOUSEMOVE || m == WM_LBUTTONUP)) {  // a thing pressed: dragged, or a click
        if (size_t(s.press) >= s.items.size()) {
            s.press = -1;
            s.dragging = false;
            return false;
        }
        if (m == WM_MOUSEMOVE) {
            if (!s.dragging && std::hypot(tx - s.pressX, ty - s.pressY) > 10 * s.scale) s.dragging = true;
            return s.dragging;
        }
        const iw::Item it = s.items[size_t(s.press)];
        const bool dragged = s.dragging;
        s.press = -1;
        s.dragging = false;
        s.key.clear();
        if (dragged && s.picked.has(it.index) && s.picked.count() > 1 &&
            !s.layout.glass.contains(tx - float(s.layout.x), ty - float(s.layout.y))) {
            takePicked(s, "the picked dragged out");  // 3.0.18-beta.155: the whole pick
        } else if (dragged && g_packets && s.layout.glass.contains(tx - float(s.layout.x), ty - float(s.layout.y))) {
            if (s.told++ < 30) LOG_INFO("storage: #%d dragged within «Склад» - left there", it.id);  // 3.0.24-beta.4
        } else if (dragged) {
            const char* did = dropAt(it);
            s.lastCell = -1;
            s.readAt = 0;
            if (s.told++ < 30) LOG_INFO("storage: #%d dragged and let go - %s", it.id, did);
        }
        result = 0;
        return true;
    }
    const iw::Hit h = iw::hitTest(s.layout, s.shownItems.size(), s.show.scroll, tx - float(s.layout.x),
                                  ty - float(s.layout.y));
    const bool press = m == WM_LBUTTONDOWN || m == WM_LBUTTONDBLCLK || m == WM_RBUTTONDOWN;
    if (press && s.pressesTold < 6) {  // where the presses land: the game's cursor against the window
        ++s.pressesTold;
        int cx = -1, cy = -1;
        readGameCursor(cx, cy);
        LOG_INFO("storage: a press (0x%X), the game's cursor (%d, %d) - the target's (%.0f, %.0f) by the %s; «Склад» "
                 "at %d, %d %dx%d: part %d", m, cx, cy, tx, ty, fromGame ? "game's cursor" : "message's point",
                 s.layout.x, s.layout.y, s.layout.w, s.layout.h, int(h.part));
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
        if (GetKeyState(VK_MENU) < 0) {  // 3.0.22-beta.7: Alt+right click - the thing whole into the bag
            takeWhole(s, at, "Alt+right click");
            return true;
        }
        const bool shownCard = card(s, at);
        if (s.told++ < 30)
            LOG_INFO("storage: #%d's card %s", s.items[at].id,
                     shownCard ? "asked of the game's item window (0xC)"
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
            if (s.told++ < 30)
                LOG_INFO("storage: its close - %s", asked ? "the game's storage window asked to close (its 0x87)"
                                                          : "the game's storage window not found");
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
        case iw::Part::Star:  // the same «★» as «Речі»'s
            if (h.index < int(s.shownItems.size())) {
                itemswin::toggleStar(s.items[size_t(s.shownItems[size_t(h.index)])].id);
                s.readAt = 0;
            }
            break;
        case iw::Part::Picked: takePicked(s, "its footer button"); break;  // 3.0.18-beta.155
        case iw::Part::Act: act(s, h.index); break;                        // 3.0.24-beta.51
        case iw::Part::Cell: {
            if (h.index >= int(s.shownItems.size())) break;
            const int place = s.items[size_t(s.shownItems[size_t(h.index)])].index;
            if (GetKeyState(VK_CONTROL) < 0 || GetKeyState(VK_SHIFT) < 0) {  // 3.0.18-beta.155: picked
                if (GetKeyState(VK_SHIFT) < 0) s.picked.range(shownPlaces(s), place);
                else s.picked.toggle(place);
                s.lastCell = -1;
                break;
            }
            const bool twice = m == WM_LBUTTONDBLCLK ||
                               (h.index == s.lastCell && GetTickCount64() - s.lastClick <= GetDoubleClickTime());
            if (s.picked.has(place) && twice) {
                takePicked(s, "a double click on one picked");
                s.lastCell = -1;
                break;
            }
            if (!s.picked.has(place)) s.picked.clear();  // a plain click elsewhere: the picks let go
            const ULONGLONG now = GetTickCount64();
            if ((h.index == s.lastCell && now - s.lastClick <= GetDoubleClickTime()) || m == WM_LBUTTONDBLCLK) {
                takeCell(s, h.index, "a double click");
                s.lastCell = -1;
                s.press = -1;
            } else {  // a click, or a drag once it moves
                s.lastCell = h.index;
                s.lastClick = now;
                s.press = s.shownItems[size_t(h.index)];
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
    if (s.shown && !s.show.typing && m == WM_KEYDOWN && wp == 'A' && GetKeyState(VK_CONTROL) < 0) {
        s.picked.all(shownPlaces(s));  // 3.0.18-beta.155: all the tab shows picked
        s.key.clear();
        return true;
    }
    if (s.shown && !s.show.typing && m == WM_KEYDOWN && wp == VK_ESCAPE && s.picked.count()) {
        s.picked.clear();  // Esc: the picks let go first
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

bool shown() { return state().shown; }

bool over(int gameX, int gameY) {
    const State& s = state();
    if (!s.shown || s.k <= 0) return false;
    return s.layout.glass.contains(float(gameX) * s.k - float(s.layout.x), float(gameY) * s.k - float(s.layout.y));
}

void setPackets(bool on) {
    if (on != g_packets) LOG_INFO("storage: %s", on ? "items via packets - the driver puts, takes and closes itself "
                                                       "([interface] storage_packets)"
                                                    : "the game's own ways (its drag and drop)");
    g_packets = on;
}

void beforeGameDraw() {
    State& s = state();
    if (!s.on || !inGameWorld()) return;
    if (const uint32_t window = gameWindow()) hold(s, window, true);
    if (s.bagAsked) {  // «Речі» beside it: the game's own window made, as its button makes it
        s.bagAsked = false;
        itemswin::open();
    }
}

void packet(const packets::Event& e) {
    const auto* c = std::get_if<packets::StorageCount>(&e);
    if (!c) return;
    State& s = state();
    s.places = c->count;
    s.most = c->most;
    s.readAt = 0;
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
            if (s.padFocus % cols == 0 && windowstack::padCross(winstack::Win::Storage, false)) break;
            s.padFocus = std::max(0, s.padFocus - 1);
            keepInSight();
            break;
        case PadCommand::Right:
            if ((s.padFocus % cols == cols - 1 || s.padFocus >= n - 1) &&
                windowstack::padCross(winstack::Win::Storage, true))
                break;
            s.padFocus = std::min(std::max(0, n - 1), s.padFocus + 1);
            keepInSight();
            break;
        case PadCommand::Take: takeCell(s, s.padFocus, "the controller's A"); break;
        case PadCommand::Card:
            if (s.padFocus >= 0 && s.padFocus < n) card(s, size_t(s.shownItems[size_t(s.padFocus)]));
            break;
        case PadCommand::TabBack:
        case PadCommand::TabOn:
            s.show.tab = iw::Tab((int(s.show.tab) + (c == PadCommand::TabOn ? 1 : iw::kTabs - 1)) % iw::kTabs);
            s.padFocus = 0;
            s.show.scroll = 0;
            break;
        case PadCommand::Close: closeGameWindow(); break;
        case PadCommand::Carry: {  // 3.0.11-beta.121: X - «Взяти», carried into the bag (win/pad_carry)
            uagfx::padcarry::Thing t;
            float x = 0, y = 0;
            const panel::Picture* icon = nullptr;
            std::string name;
            if (padThing(t, x, y, icon, name)) padcarrywin::begin(t, x, y, icon, name);
            break;
        }
    }
}

bool box(int& x, int& y, int& w, int& h) {
    const State& s = state();
    if (!s.shown) return false;
    x = s.layout.x;
    y = s.layout.y;
    w = s.layout.w;
    h = s.layout.h;
    return true;
}

void moveTo(int x, int y, bool keep) {
    State& s = state();
    if (!s.shown) return;
    const int roomX = std::max(1, s.targetW - s.layout.w), roomY = std::max(1, s.targetH - s.layout.h);
    s.fx = std::clamp(float(x) / float(roomX), 0.0f, 1.0f);
    s.fy = std::clamp(float(y) / float(roomY), 0.0f, 1.0f);
    s.layout.x = x;
    s.layout.y = y;
    if (keep) keepState(s);
}

bool moving() { return state().shown && state().moving; }

int idAtPlace(int index) {  // 3.0.18-beta.156
    for (const iw::Item& it : state().items)
        if (it.index == index) return it.id;
    return 0;
}

// 3.0.21-beta.13: the things picked now (Ctrl, Shift, Ctrl+A) - the key hints' picks learned
int pickedCount() { return int(state().picked.count()); }

}  // namespace uagfx::win::storagewin
