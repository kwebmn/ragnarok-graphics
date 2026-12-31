#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "core/reference_index.hpp"
#include "core/settings/strings.hpp"

namespace uagfx::nextstep {

// 3.0.27-beta.89 (the owner 27.12: «когда игрок начинает игру надо придумать какую-то подсказку для него, что ему
// делать»; of 80 new players in a month 56 stopped before level 10): «Что дальше» - a newcomer's card, one step at a
// time from the bridge of new_zone01 to the first profession. What the steps are, when each is done and where its way
// leads; no Windows here (win/next_step draws it).

enum class Step : uint8_t { Enter, Fight, Wear, Points, Basic, JobLevel, Choose, Guild, Level, None };
constexpr int kSteps = 8;  // Enter .. Guild, the counted ones

// The character as the game has it now
struct Now {
    std::string map;
    int x = -1, y = -1;
    int job = 0, baseLevel = 1, jobLevel = 1, baseExp = 0;
    int statusPoints = 0, skillPoints = 0, basicSkill = 0;
    std::vector<int> worn;  // the gear worn, by its places in the bag (the server's: a thing keeps its own when worn)
    int wearable = 0;       // how much gear lies in the bag
};

// What is kept of a character (uaro-graphics\next-step.txt)
struct Kept {
    bool fought = false, wore = false, spent = false, learnt = false;
    bool finished = false;  // the last card closed: no more of it
    int chosen = -1;        // the profession chosen (kGuilds), -1 none
};
struct File {
    bool asked = false;                 // «Вы уже играли в Ragnarok?» answered on this computer
    std::map<std::string, Kept> chars;  // by the name's bytes in hex
};
File parse(const std::string& text);
std::string text(const File& f);
std::string keyOf(const std::string& name);  // the name's bytes in hex

// The question is for a Novice below level 10 alone, once a computer
bool asks(const File& f, const Now& now);
// The card is for a Novice below level 10, or a character it has led before
bool leads(const Kept* kept, const Now& now);
// A character met for the first time: what it has done before the card knew it
Kept begin(const Now& now);
// What has happened between two looks at one character; true: something new to keep
bool observe(Kept& kept, const Now& before, const Now& now);

bool done(Step s, const Kept& kept, const Now& now);
Step current(const Kept& kept, const Now& now);  // the first step not done that can be done now

// The six first professions' guilds (uAthena npc\jobs\1-1), in the order of their job numbers
struct Guild {
    int job;
    const char* map;
    int x, y;
    settings::Text name, line, town, become, talk;
};
constexpr int kGuildCount = 6;
extern const std::array<Guild, kGuildCount> kGuilds;

// Where «Показать путь» leads: a cell of the map one is on, or another map; none: `map` empty
struct Goal {
    std::string map;
    int x = -1, y = -1;
};
// 3.0.27-beta.90 (F219, test2 27.12: the way from the training ground gone at Izlude, the button to press again): what
// becomes of the way the card leads - `goal` the card's, `led` the one made, `looked` the map the character was looked
// at on, `here` the game's now, `shown` whether the minimap still has it. On another map than looked at: Wait
enum class WayTurn : uint8_t { Wait, Make, Keep, Lost };
WayTurn wayTurn(const Goal& goal, const Goal& led, const std::string& looked, const std::string& here, bool shown);
enum class Act : uint8_t { None, Way, Bag, Stats, Skills, Choose, Close };
struct Card {
    Step step = Step::None;
    settings::Text title = settings::Text::Count, body = settings::Text::Count, button = settings::Text::Count;
    std::string titleArg, bodyArg;
    Act act = Act::None;
    Goal goal;
    std::array<bool, kSteps> done{};
};
// `field`: the map to gain levels on (field() below), "" none known. `metElmeen`: the practice's instructor has been
// stood by since the hall was entered (win keeps it): the way leads on to the one who sends to the field
Card card(const Kept& kept, const Now& now, const std::string& field, bool metElmeen);

// Where a character of `level` gains levels: a field or a dungeon near `from` whose monsters fit it, none far
// stronger; "" none
std::string field(const refindex::Index& ix, const std::string& from, int x, int y, int level);

// The way to a far map on foot, or the shorter one by Kafra and the ferries when its price is known and at hand
// 3.0.27-beta.91 (F222): where the way to a cell of another room or map goes now: the cell itself in the room the
// character stands in, the next door's on its map; on another map the map alone
// (x -1: followed), but beside it the right door where the way to the map alone takes another one
Goal leg(const refindex::Index& ix, const Now& now, const Goal& goal, bool walk);
bool onFoot(const refindex::Index& ix, const std::string& from, int x, int y, const std::string& to, int zeny);

}  // namespace uagfx::nextstep
