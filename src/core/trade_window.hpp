#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/item_window.hpp"
#include "core/window_panel.hpp"

namespace uagfx::tradewin {

// 3.0.11-beta.116 (the windows plan's stage 7, «Обмін»; the concept «Концепция окон и инвентаря», stage 4): the trade
// redrawn in style A - two sides, «Ви» left and the partner right, ten cells each (the game's ten slots a side), the
// zeny offered under each (yours typed in its field), «Готово» marks, the buttons «Готово», «Обмін», «Скасувати»; the
// partner's things or zeny changed after your «Готово» in red with a warning line (the scam the game does not show).
// The parts that need no Windows; the words by GDI (win/trade_window).

constexpr int kSlots = 10, kColumns = 5;

struct Thing {
    int id = 0, count = 0, refine = 0;  // count 0: an empty slot
    bool identified = true;
    std::string name;  // UTF-8
    const panel::Picture* icon = nullptr;
};
struct Side {
    Thing slots[kSlots];
    long long zeny = 0;
    bool ready = false;  // «Готово» pressed (the game's lock)
};

// The partner's slots and zeny changed while you were ready - red from then on (the slots by their place: the game
// fills the first empty one and takes none back during a trade)
struct Late {
    bool slots[kSlots] = {};
    bool zeny = false;
    bool any() const;
};
Late watchLate(const Side& before, const Side& now, bool meReady, Late was);
// 3.0.24-beta.24 (the spec's «Обмін»: «то, что другой положил (и зени, что выставил) за 5 с до своего «Готово»»):
// when each of the partner's slots and their zeny last changed (GetTickCount ms; 0 never), and at your «Готово» what
// changed within kLateMs before it - red with what changes after (watchLate)
constexpr uint32_t kLateMs = 5000;
struct Changed {
    uint32_t slots[kSlots] = {};
    uint32_t zeny = 0;
};
Changed stamp(const Side& before, const Side& now, uint32_t nowMs, Changed was);
Late lateBefore(const Changed& c, uint32_t readyMs, Late was);
std::string tipFirst(const Thing& x);  // 3.0.18-beta.95: a pointed thing's tip, its first line

// 3.0.29-beta.54 (seen live 31.12: zeny offered, and nothing more could be - neither another sum nor a thing): your
// zeny in the trade, offered by our own packet - the whole sum each time, the server keeps the last one, tells the
// partner and answers only to refuse it (uAthena trade_tradeadditem). The game's own field waited after a sum for an
// answer that comes with «Готово» alone, and let every offer go till then
class ZenyOffer {
public:
    long long now() const { return sent_.empty() ? 0 : sent_.back(); }  // what the server has of yours
    // The sum of the digits typed, `have` at most; 0: nothing to send - none typed, or the server has it already
    long long sumOf(const std::string& typed, long long have) const;
    void sent(long long sum) { sent_.push_back(sum); }
    void refused();  // of those sent the greatest: past what the partner can hold
    void clear() { sent_.clear(); }
    // With the zeny the game itself has as offered by you, from «Готово» on (0 before): what is shown as yours, and
    // what the game is to add to its own then - it would add what it sent last, a thing's count too
    long long shown(long long games) const { return games ? games : now(); }
    long long toAdd(long long games) const { return now() > games ? now() - games : 0; }

private:
    std::vector<long long> sent_;
};

bool canReady(const Side& me);                                  // not pressed yet
bool canTrade(const Side& me, const Side& them, bool traded);  // both ready, «Обмін» not pressed yet

struct Texts {
    std::string title, partner;  // «Обмін», the partner's name
    std::string you, zeny;       // «Ви», «Зені»
    std::string ready, trade, cancel;  // the buttons and the marks: «Готово», «Обмін», «Скасувати»
    std::string late;   // «Змінено після вашого «Готово»»
    std::string refused;  // the sum the server did not take, said in the same place; empty: none
    std::string hint;   // «Перетягніть речі з «Речі» або двічі клацніть»
    std::string info;   // the tip's: «ПКМ — картка»
};

struct Show {
    int hover = -1;        // the cell pointed at: 0-9 yours, 10-19 the partner's
    int hoverButton = -1;  // 0 «Готово», 1 «Обмін», 2 «Скасувати»
    bool hoverClose = false;
    bool tip = true;
    bool typing = false;   // the zeny field has the keys
    std::string typed;     // its digits
    bool caretOn = true;
    bool traded = false;   // «Обмін» pressed
    bool dropping = false;  // a bag thing dragged: your side lit (a drop there offers it)
    Late late;
};
// 3.0.29-beta.53 (the audit 31.12, task 16): each as one number of all that it holds (core/hash64 Key64) - another
// number, the window drawn again
uint64_t keyOf(const Side& side);
uint64_t keyOf(const Show& sh);
uint64_t keyOf(const Texts& t);

struct Layout : panel::Standing {
    float s = 1;
    panel::Box title, close, mineHead, theirHead, mineZeny, theirZeny, zenyField, warn, hint;
    panel::Box cells[2 * kSlots];  // yours, then the partner's
    panel::Box buttons[3];
};
Layout layout(int x, int y, float scale);

enum class Part : uint8_t { None, Close, Title, Cell, Zeny, Button, Body };
struct Hit {
    Part part = Part::None;
    int index = -1;  // a cell's (0-19), a button's (0-2)
};
Hit hitTest(const Layout& L, float x, float y);
}  // namespace uagfx::tradewin
