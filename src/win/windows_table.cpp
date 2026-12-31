#include "win/windows_table.hpp"

#include "win/ask_card.hpp"
#include "win/cart_window.hpp"
#include "win/char_make.hpp"
#include "win/char_select.hpp"
#include "win/chatroom_window.hpp"
#include "win/command_window.hpp"
#include "win/emote_window.hpp"
#include "win/equip_window.hpp"
#include "win/guild_card.hpp"
#include "win/homun_card.hpp"
#include "win/info_card.hpp"
#include "win/item_window.hpp"
#include "win/live_card.hpp"
#include "win/login_card.hpp"
#include "win/macro_card.hpp"
#include "win/menu_window.hpp"
#include "win/merc_card.hpp"
#include "win/msg_box.hpp"
#include "win/my_shop.hpp"
#include "win/next_step.hpp"
#include "win/npc_talk.hpp"
#include "win/options_card.hpp"
#include "win/party_setup.hpp"
#include "win/pet_card.hpp"
#include "win/pick_card.hpp"
#include "win/popup_window.hpp"
#include "win/quests_window.hpp"
#include "win/reference_window.hpp"
#include "win/room_window.hpp"
#include "win/server_card.hpp"
#include "win/shop_window.hpp"
#include "win/skill_window.hpp"
#include "win/social_card.hpp"
#include "win/stat_window.hpp"
#include "win/storage_window.hpp"
#include "win/things_window.hpp"
#include "win/tip_window.hpp"
#include "win/trade_window.hpp"
#include "win/vend_setup.hpp"
#include "win/vend_shop.hpp"
#include "win/whisper_setup.hpp"
#include "win/whisper_window.hpp"

namespace uagfx::win::windowstable {
namespace {

using infocardwin::Kind;
using uapad::gamewindow::Blocker;
using winstack::Win;

// Closed by its own ✕'s command
template <class Command, void (*Press)(Command), Command Close>
bool pressed() {
    Press(Close);
    return true;
}
#define CLOSED_BY(ns, command) pressed<ns::PadCommand, ns::padCommand, ns::PadCommand::command>

// The three cards of one module (win/info_card), each of its kind
template <Kind K>
constexpr Row card(Win win, const char* name, Blocker blocker) {
    return Row{win, name, blocker,
               [] { return infocardwin::shown(K); },
               [](int& x, int& y, int& w, int& h) { return infocardwin::box(K, x, y, w, h); },
               [](FrameRecord& record, gpu::Renderer& renderer) { infocardwin::draw(K, record, renderer); },
               [](HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result) {
                   return infocardwin::mouse(K, game, m, wp, lp, result);
               }}
        .keys([](UINT m, WPARAM wp, LPARAM lp) { return infocardwin::key(K, m, wp, lp); })
        .closes([] {
            infocardwin::close(K);
            return true;
        });
}

// 3.0.29-beta.51: a window of one live document (win/live_card)
template <LiveCard& (*Card)()>
constexpr Row live(Win win, const char* name, Blocker blocker) {
    return Row{win,
               name,
               blocker,
               [] { return Card().shown; },
               [](int& x, int& y, int& w, int& h) { return Card().box(x, y, w, h); },
               [](FrameRecord& record, gpu::Renderer& renderer) { Card().draw(record, renderer); },
               [](HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result) {
                   return Card().mouse(game, m, wp, lp, result);
               }};
}
#define CARD(win, ns, name) live<ns::card>(Win::win, name, Blocker::win).hides(ns::beforeGameDraw)

// 3.0.29-beta.53: a window the player places (win/placed_window)
using Mouse = bool (*)(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result);
template <auto Of>
constexpr Row placed(Win win, const char* name, Blocker blocker, Mouse mouse) {
    return Row{win,
               name,
               blocker,
               [] { return Of().shown; },
               [](int& x, int& y, int& w, int& h) { return Of().box(x, y, w, h); },
               [](FrameRecord& record, gpu::Renderer& renderer) { Of().draw(record, renderer); },
               mouse}
        .moves([](int x, int y, bool keep) { Of().moveTo(x, y, keep); }, [] { return Of().moving; });
}
#define PLACED(win, ns, name) placed<ns::window>(Win::win, name, Blocker::win, ns::mouse).hides(ns::beforeGameDraw)

// 3.0.29-beta.52: a window of things (win/things_window)
template <ThingsWindow& (*Of)()>
constexpr Row things(Win win, const char* name, Blocker blocker, const char* size) {
    return placed<Of>(win, name, blocker,
                      [](HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result) {
                          return Of().mouse(game, m, wp, lp, result);
                      })
        .hides([] { Of().beforeGameDraw(); })
        .keys([](UINT m, WPARAM wp, LPARAM) { return Of().key(m, wp); })
        .closes([] {
            Of().pad(ThingsPad::Close);
            return true;
        })
        .takes([](int x, int y, uint32_t drag) { return Of().drop(x, y, drag); })
        .sized(size, Corner::Cells);
}

// A window whose functions go by the names all of them have; OWN: with none of the game's behind it
#define OWN(win, ns, name) Row{Win::win, name, Blocker::win, ns::shown, ns::box, ns::draw, ns::mouse}
#define WINDOW(win, ns, name) \
    Row { Win::win, name, Blocker::win, ns::shown, ns::box, ns::draw, ns::mouse, ns::beforeGameDraw }

constexpr std::array<Row, size_t(winstack::kWins)> kRows = {
    things<itemswin::window>(Win::Items, "«Речі»", Blocker::Items, "items"),
    PLACED(Stats, statswin, "«Характеристики»").closes(CLOSED_BY(statswin, Close)).sized("stats"),
    WINDOW(Skills, skillswin, "«Навички»")
        .closes(CLOSED_BY(skillswin, Close))
        .moves([](int x, int y, bool) { skillswin::moveTo(x, y); })
        .sized("skills", Corner::Rows, 8),  // core/skill_window kRows
    WINDOW(Equip, equipwin, "«Спорядження»")
        .closes(CLOSED_BY(equipwin, Close))
        .takes(equipwin::drop)
        .moves(equipwin::moveTo, equipwin::moving)
        .sized("equip"),
    WINDOW(Shop, shopwin, "the shop")
        .keys(shopwin::key)
        .moves([](int x, int y, bool) { shopwin::moveTo(x, y); })
        .sized("shop", Corner::Rows, 10),  // core/shop_window kListRows
    CARD(Npc, npcwin, "the NPC talk").keys(npcwin::key).sized("npc"),
    Row{Win::Reference, "«Довідник»", Blocker::Reference, referencewin::isOpen, referencewin::box, referencewin::draw,
        referencewin::mouse}
        .keys(referencewin::key)
        .closes(CLOSED_BY(referencewin, Close))
        .sized("reference"),  // its box, not a zoom (win/reference_window)
    things<storagewin::window>(Win::Storage, "«Склад»", Blocker::Storage, "storage"),
    PLACED(Trade, tradewin, "«Обмін»")
        .keys(tradewin::key)
        .closes(CLOSED_BY(tradewin, Cancel))
        .takes(tradewin::drop)
        .sized("trade"),
    WINDOW(Menu, menuwin, "the menu").keys(menuwin::key),
    card<Kind::Item>(Win::ItemCard, "the item card", Blocker::ItemCard).hides(infocardwin::beforeGameDraw),
    card<Kind::Skill>(Win::SkillCard, "the skill card", Blocker::SkillCard),
    CARD(Ask, askcardwin, "the request").keys(askcardwin::key).closes(askcardwin::close),
    CARD(Message, msgboxwin, "the message box").keys(msgboxwin::key).closes(msgboxwin::close),
    WINDOW(Login, loginwin, "the login").keys(loginwin::key),
    WINDOW(CharSelect, charselectwin, "the character select"),
    WINDOW(CharMake, charmakewin, "the character make").keys(charmakewin::key),
    things<cartwin::window>(Win::Cart, "«Візок»", Blocker::Cart, "cart"),
    CARD(Vending, vendshopwin, "«Лавка»").closes(vendshopwin::close).sized("vending"),
    CARD(Pick, pickcardwin, "the choice of things")
        .keys(pickcardwin::key)
        .closes(pickcardwin::close)
        .sized("pick"),
    WINDOW(PartySetup, partysetupwin, "the party's settings").closes(partysetupwin::close),
    CARD(Pet, petcardwin, "the pet").closes(petcardwin::close).sized("pet"),
    WINDOW(Homun, homuncardwin, "the homunculus").closes(homuncardwin::close).sized("homun"),
    WINDOW(Merc, merccardwin, "the mercenary").closes(merccardwin::close).sized("merc"),
    WINDOW(Options, optionscardwin, "the game's options").closes(optionscardwin::close).sized("options"),
    CARD(Social, socialcardwin, "the friends and the party").closes(socialcardwin::close).sized("social"),
    CARD(Servers, servercardwin, "the server select"),
    WINDOW(Guild, guildcardwin, "the guild").keys(guildcardwin::key).closes(guildcardwin::close).sized("guild"),
    CARD(MyShop, myshopwin, "one's own shop").sized("my_shop"),
    CARD(WhisperSetup, whispersetupwin, "the whisper's settings")
        .closes(whispersetupwin::close)
        .sized("whisper_setup"),
    CARD(Macros, macrocardwin, "the chat's macros").closes(macrocardwin::close).sized("macros"),
    CARD(Tip, tipwin, "the tip of the day").keys(tipwin::key).closes(tipwin::close),
    WINDOW(Emotes, emotewin, "the emotions").closes(emotewin::close),
    CARD(Commands, commandwin, "the command list").closes(commandwin::close).sized("commands"),
    CARD(ChatRoom, chatroomwin, "the chat room").closes(chatroomwin::close).sized("chat_room_make"),
    WINDOW(Room, roomwin, "the chat room's own").sized("chat_room"),
    CARD(Popup, popupwin, "a popup menu").clicks(popupwin::mouse).closes(popupwin::close),
    WINDOW(Whispers, whisperwin, "the whisper cards").closes(whisperwin::close).sized("whisper"),
    CARD(VendSetup, vendsetupwin, "the shop's opening")
        .keys(vendsetupwin::key)
        .closes(vendsetupwin::close)
        .sized("shop_setup"),
    card<Kind::Card>(Win::SlotCard, "a slot's card", Blocker::SlotCard),
    Row{Win::NextStep, "the newcomer's questions", Blocker::NextStepAsk, nextstepwin::shown, nextstepwin::box,
        nextstepwin::draw, nextstepwin::mouse}
        .closes(nextstepwin::close),
    OWN(Quests, questswin, "the quests").closes(questswin::close),
};

constexpr bool inOrder() {
    for (size_t i = 0; i < kRows.size(); ++i)
        if (kRows[i].win != Win(i) || !kRows[i].shown) return false;
    return true;
}
static_assert(inOrder(), "a row for each winstack::Win, in its order");

}  // namespace

const std::array<Row, size_t(winstack::kWins)>& all() { return kRows; }

const Row* of(Blocker b) {
    for (const Row& r : kRows)
        if (r.blocker == b) return &r;
    return nullptr;
}

}  // namespace uagfx::win::windowstable
