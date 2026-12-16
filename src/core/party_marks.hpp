#pragma once
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <vector>

#include "core/settings/strings.hpp"

namespace uagfx::partymarks {

// 3.0.27-beta.10 (#292, RO Classic+'s party pings; the owner 16.12 «можно», «приступай»): [interface] party_marks - the
// middle mouse button over the world sends the party a mark as an ordinary party chat line, «» Сюди: prontera 150, 180»
// on a cell, «» Ціль: Poring · prt_fild08 21, 307» on a monster (players without our client read the words); our
// clients draw a party line so made as a mark on the ground and on the minimap for kShowMs. «»» and «·» are in cp1251
// (0xBB, 0xB7) - «⚑» is not. The words in the sender's language, read in any of the three.
enum class Kind : uint8_t { Here, Target };
struct Mark {
    Kind kind = Kind::Here;
    std::string map;     // the map's name as the game has it («prt_fild08», «1@tower»)
    int x = 0, y = 0;    // the cell
    std::string target;  // Target: the monster's name, UTF-8
    std::string from;    // the sender's name as the line had it, UTF-8 (parse)
};
// The line's words, UTF-8 (the game's code page made of it to send)
std::string line(const Mark& m, settings::Lang lang);
// A party chat's text («Name : words», UTF-8) read as a mark; nothing: not one
std::optional<Mark> parse(const std::string& text);

// One mark a kGapMs and kBurst within kBurstMs - the party's chat not flooded (uAthena's min_chat_delay is 0)
constexpr uint32_t kGapMs = 1500, kBurstMs = 20000;
constexpr size_t kBurst = 4;
class Limiter {
public:
    bool allow(uint64_t nowMs);  // true: this one may go (counted)

private:
    std::deque<uint64_t> sent_;
};

// The marks shown: one a sender (its new one replaces its last) for kShowMs; a hidden sender's none («Не показувати
// мітки цього гравця» of the party card's menu, till the game is closed - as the game's own /ex)
constexpr uint32_t kShowMs = 10000;
struct Shown {
    Mark mark;
    float age = 0;  // 0 new .. 1 gone
};
class Board {
public:
    void add(const Mark& m, uint64_t nowMs);
    void hide(const std::string& from, bool hidden);
    bool hidden(const std::string& from) const;
    std::vector<Shown> live(const std::string& map, uint64_t nowMs) const;

private:
    struct Held {
        Mark mark;
        uint64_t at = 0;
    };
    std::vector<Held> held_;
    std::vector<std::string> hidden_;
};

// The party chat's packet 0x0108 (CZ_REQUEST_CHAT_PARTY: <len>.W <text>, NUL-ended) of `gameText` - «Name : words»
// in the game's code page, as the game's own Enter sends it
using Bytes = std::vector<uint8_t>;
Bytes packet(const std::string& gameText);

}  // namespace uagfx::partymarks
