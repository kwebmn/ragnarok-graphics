#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/scroll_bar.hpp"
#include "core/text_field.hpp"
#include "core/window_spots.hpp"

namespace uagfx::refindex {
struct Shop;
}

namespace uagfx::shopwin {

// 3.0.11-beta.100 (the concept's «Магазин»): the NPC's shop in place of the game's deal windows - the NPC's name and
// the map, the tabs «Купити» / «Продати»; on the left what is offered, under a search; on the right the cart (− n +
// and each row's sum), what it comes to, the zeny and the weight after it, «Купити · Enter» and «Очистити»; under them
// what the keys or the controller's buttons do. The parts of it that need no Windows: where each thing is on the
// screen, its document tells (uikit/shop_live).
// A ware is its place in Data::wares wherever one is named; only the frame the keys move goes by rows.
enum class Tab : uint8_t { Buy, Sell };
constexpr int kMostBought = 30000;  // a cart row's most when bought (the purchase packet's amount is a short)
constexpr int kListRows = 10, kLeastListRows = 6, kCartRows = 6;  // the cart's with the list's ten

struct Ware {  // a thing of the deal's list, as the game keeps it
    int id = 0;
    int price = 0;    // one's price (bought) or what one brings (sold): the server's, after Discount / Overcharge
    int weight = -1;  // in tenths (the server's item base); -1 not known
    int count = 0;    // sold: how many the bag holds, a row's most; bought: 0
    int refine = 0;
    bool identified = true;
    std::string name;
    const panel::Picture* icon = nullptr;
    int type = 0, cards = 0;  // its kind (ITEM_INFO + 0); sold: its real cards (core/shop_guard)
    int place = 0;            // sold: its place in the bag, as the packets name it
};
struct Line {  // a row of the cart
    int ware = 0;
    int amount = 0;
};

struct Data {
    Tab tab = Tab::Buy;
    std::string name, place;  // «Tool Dealer», «prontera»; the name "" not known
    std::vector<Ware> wares;
    std::vector<Line> cart;
    long long zeny = 0;
    int weight = 0, weightMost = 0;
    bool waiting = false;  // the other tab asked for, its list not here yet
};
uint64_t keyOf(const Data& d);
bool sameWares(const std::vector<Ware>& a, const std::vector<Ware>& b);  // no other thing, no other number of it

// ---- the cart ----

// 3.0.11-beta.101: the most a row may hold - sold: what the bag holds; bought: what the zeny and the weight left beside
// the cart's other rows allow (no more than kMostBought)
int mostFor(const Data& d, int ware);
// `by` more of the ware in the cart (fewer when negative), within 0 .. its most; at 0 its row leaves the cart
void put(Data& d, int ware, int by);
void takeBack(Data& d, int ware);  // its whole row out of the cart
// 3.0.24-beta.21 («вся вкладка «Різне» кнопкой»): every «Різне» thing of the sale into the cart whole, the ones asked
// about first left (core/shop_guard); how many
int putMisc(Data& d);
int amountOf(const std::vector<Line>& cart, int ware);
int lineOf(const std::vector<Line>& cart, int ware);  // its row; -1 none

// 3.0.11-beta.101: an amount typed - the first digit replaces the ware's amount (its row made when it had none), the
// next ones follow, kept within its most (shown as the most then); the row stays while typed even at 0; the typing ends
// as typed (0: the row leaves) or back as it was
struct Edit {
    int ware = -1;  // -1: none typed
    std::string digits;
    int before = 0;  // its amount when the typing began
};
void beginEdit(Data& d, Edit& e, int ware);
void typeDigit(Data& d, Edit& e, int ware, char digit);
void eraseDigit(Data& d, Edit& e);
void endEdit(Data& d, Edit& e);
void cancelEdit(Data& d, Edit& e);

struct Sums {
    long long total = 0;
    long long zenyAfter = 0;    // bought: what is left; sold: what there will be
    long long weightAfter = 0;  // the game's units
    int weightPercent = 0;
    bool ok = false;  // the confirm may go: something in the cart, money enough and not past the weight to buy it
};
Sums sums(const Data& d);

std::string weightText(int tenths);  // «7», «0.1»
std::string money(long long zeny);   // «36 000 z»

// Which shop of the reference pack on `map` the NPC is: the most of `items` (the list it sells) among its wares, else
// (a sale's list, or none of them) the nearest to the character's cell within 15 cells; -1 none
int matchShop(const std::vector<refindex::Shop>& shops, const std::string& map, const std::vector<int>& items, int x,
              int y);

// ---- how it is shown ----

// Line ... TakeBack: a row of the cart and its small parts - −, the amount, +, the cross; Etc: «Усе з «Різне»»
enum class Part : uint8_t {
    None, Close, Tab, Search, Confirm, Clear, Etc, Ware, Line, Less, Amount, More, TakeBack, ListBar, CartBar, List,
    Cart, Title, Body
};
bool ofCart(Part p);  // the cart's row or a small part of it
struct Hit {
    Part part = Part::None;
    int index = -1;  // a row's: its ware; Tab: 0 buy, 1 sell
    bool operator==(const Hit& o) const { return part == o.part && index == o.index; }
};

struct Show {
    Hit over;  // what the mouse points at
    int rows = kListRows;  // 3.0.24-beta.52: the list's - its corner's (win/window_stack), 6-16
    int scroll = 0, cartScroll = 0;  // the first row seen of the list, of the cart
    bool typing = false, caretOn = false;  // the search has the keys
    textfield::Field search;
    bool pad = false, sony = false, keys = false;  // the controller's buttons told; `keys`: as the keyboard's
    // 3.0.11-beta.101: the frame the keys and the controller move (a row of the list as it is shown, or of the cart),
    // seen once they moved it or a row was clicked
    bool cartFocus = false, framed = false;
    int ware = 0, line = 0;
    Edit edit;
    std::string said;  // for a while in the note's place: why nothing went, what is asked first
};
uint64_t keyOf(const Show& sh);
// 3.0.29-beta.58: the cart's rows, always as many fewer than the list's: both sides grow and shrink with the corner
// (of a shorter list alone the window kept its height, an empty band under it)
int cartRows(const Show& sh);

std::vector<int> shownOf(const std::vector<Ware>& wares, const std::string& search);  // the names holding it, any case
int framedWare(const Data& d, const Show& sh);  // -1 none
int scrollFor(int focus, int scroll, int rows, int count);  // the scroll that keeps the row `focus` in sight
// Kept within what there is now: the frame, how far the list and the cart are scrolled
void follow(const Data& d, Show& sh);
void showFrame(const Data& d, Show& sh);           // the frame scrolled into sight
void showLine(const Data& d, Show& sh, int ware);  // the ware's row of the cart, unless the frame is in the cart
void moveFrame(const Data& d, Show& sh, int step);
void frameOn(const Data& d, Show& sh, int ware, bool cart);  // the ware's row there, when it has one
void switchPane(const Data& d, Show& sh, bool toCart);       // ... from the other side, in sight
void wheel(const Data& d, Show& sh, Part over, bool up);
scrollbar::Thumb thumbOf(const Data& d, const Show& sh, bool cart);
void barTo(const Data& d, Show& sh, bool cart, float at);  // the thumb's middle to `at`, a share of its track

// 3.0.11-beta.101: a held button's steps (the controller's A and X) - one at the press, after 0.4 s one every 80 ms,
// after 1.5 s ten at a time
class HoldRepeat {
public:
    int step(bool held, uint32_t nowMs);

private:
    bool held_ = false;
    uint32_t downAt_ = 0, lastAt_ = 0;
};

// 3.0.22-beta.7 (a player: «in old client you double click to mark for sell all»; the owner: «делай»): what a click
// on a list's row puts in the cart - Ctrl one fewer; sold: Shift or a double click's second click all of it (put()
// keeps it to what the bag holds); bought: Shift ten; else one
int clickBy(Tab tab, bool shift, bool ctrl, bool twice);
// ... the second one: on the very ware of the click before, within a double click's time; a third begins anew
class Clicks {
public:
    bool twice(int ware, uint64_t nowMs, uint64_t withinMs);

private:
    int ware_ = -1;
    uint64_t at_ = 0;
};

struct Texts {
    std::string title;  // «Крамниця»: the NPC's name not known
    std::string buy, sell, search, ware, price, weight, cart, amount, sum;
    std::string total, left, after, weightBuy, weightSell;  // «Разом», «Залишиться», «Буде», «Вага після покупки» ...
    std::string clear, etc, note, empty, waiting;           // `etc`: «Усе з «Різне»»; `empty`: the cart's
    std::string notFound, nothingToSell;                    // the list's; the first with its «{1}»
    // The keys' and the controller's words in the footer: «вибір», «список / кошик», «+1», «−1», «кількість»,
    // «прибрати», «опис», «Закрити», the space bar's name, «клік» (of «Shift+клік»), «усе»
    std::string choose, toCart, plus, minus, typeAmount, remove, info, close, space, click, all;
    std::string editHint;  // while an amount is typed: «... найбільше {1}»
};
// The keys' row under the shop without the controller: ↑↓ choose, ←→ list / cart, Space +1, Shift+click all (sold)
// or +10 (bought), 0–9 amount, Del take back, F1 description, Esc close
struct FooterKey {
    std::string cap, words;
};
std::vector<FooterKey> footerKeys(const Texts& t, Tab tab);

int iconSide(float scale);
float rowStep(float scale);  // 3.0.24-beta.52: a list row's height - the corner's step

using Layout = panel::Spots<Hit>;
constexpr Hit kGround{Part::Body, -1};  // where nothing else of it is

}  // namespace uagfx::shopwin
