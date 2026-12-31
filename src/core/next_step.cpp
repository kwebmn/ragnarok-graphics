#include "core/next_step.hpp"

#include <algorithm>
#include <cstdlib>
#include <sstream>

#include "core/reference_route.hpp"

namespace uagfx::nextstep {
namespace {

using settings::Text;

constexpr int kNewcomer = 10;     // below this level a Novice is one
constexpr int kJobMost = 10;      // a Novice's job level that opens a profession
constexpr int kBasicMost = 9;     // the guilds take no one below it (their scripts: getskilllv(1) < 9)
constexpr int kPiledPoints = 10, kPiledSkills = 3;  // left unspent so many after the first time: told again
constexpr int kFarthest = 6;      // moves to a field on foot
constexpr int kWearUpTo = 7;      // from this level on a thing lying in the bag may be no Novice's: told no more
constexpr size_t kWorthPaying = 3;  // moves less by a paid way

const char *const kBridge = "new_zone01", *const kSchool = "new_zone02", *const kYard = "new_zone03",
                  *const kLast = "new_zone04";

// A map one gains levels on: no town (the server takes no experience there: nopenalty), no arena, no closed place
bool openGround(const refindex::MapHints& m) {
    for (const std::string& f : m.flags)
        for (const char* no : {"nopenalty", "pvp", "gvg", "noexp", "nowarp", "restricted", "nosave", "noskill"})
            if (f.compare(0, std::string(no).size(), no) == 0) return false;
    return true;
}

bool lessonsOnly(const std::string& map) { return map == kBridge || map == kSchool; }

// More gear on than the server gives a new character: the knife and the cotton shirt
bool moreThanNew(const Now& n) { return n.worn.size() >= 3; }

Goal at(const char* map, int x, int y) { return Goal{map, x, y}; }

// The school's three halls (new_zone02): the entrance with its receptionist, the lessons, the practice
enum class Hall : uint8_t { Entrance, Lessons, Practice };
Hall hallOf(const Now& n) {
    if (n.y >= 0 && n.y < 60) return Hall::Entrance;
    return n.y >= 140 && n.x < 140 ? Hall::Practice : Hall::Lessons;
}

// Through the school to the monsters (`out`: a Novice who is to leave - by the entrance or through the field too)
void throughSchool(Card& c, const Now& n, bool out, bool metElmeen) {
    c.act = Act::Way;
    c.button = Text::NextWay;
    switch (hallOf(n)) {
        case Hall::Entrance:
            c.body = out ? Text::NextOutReception : Text::NextTrainBody;
            c.goal = at(kSchool, 100, 29);
            break;
        case Hall::Lessons:  // the assistants' room at its side is left by its own warp
            c.body = Text::NextLessonBody;
            c.goal = n.y >= 140 ? at(kSchool, 156, 171) : at(kSchool, 99, 105);
            break;
        case Hall::Practice:
            c.body = metElmeen ? Text::NextFieldBody : Text::NextPracticeBody;
            c.goal = metElmeen ? at(kSchool, 38, 182) : at(kSchool, 17, 182);
            break;
    }
}

// Off the training ground into the world; false: not on it
bool outOfTraining(Card& c, const Now& n, bool metElmeen) {
    if (n.map == kSchool) {
        throughSchool(c, n, true, metElmeen);
        return true;
    }
    if (n.map == kYard) c.body = Text::NextOutKeyman, c.goal = at(kYard, 96, 174);
    else if (n.map == kLast) c.body = Text::NextOutFinal, c.goal = at(kLast, 100, 29);
    else if (n.map == kBridge) c.body = Text::NextEnterBody, c.goal = at(kBridge, 148, 112);
    else return false;
    c.act = Act::Way;
    c.button = Text::NextWay;
    return true;
}

// To another map, unless one is there or none is known
void toField(Card& c, const Now& n, const std::string& field, Text button) {
    if (field.empty() || field == n.map) return;
    c.act = Act::Way;
    c.button = button;
    c.goal.map = field;
}

}  // namespace

const std::array<Guild, kGuildCount> kGuilds = {{
    {1, "izlude_in", 74, 172, Text::NextJobSwordman, Text::NextLineSwordman, Text::NextTownSwordman,
     Text::NextBecomeSwordman, Text::NextTalkSwordman},
    {2, "geffen_in", 164, 124, Text::NextJobMage, Text::NextLineMage, Text::NextTownMage, Text::NextBecomeMage,
     Text::NextTalkMage},
    {3, "payon_in02", 64, 71, Text::NextJobArcher, Text::NextLineArcher, Text::NextTownArcher, Text::NextBecomeArcher,
     Text::NextTalkArcher},
    {6, "moc_prydb1", 39, 129, Text::NextJobThief, Text::NextLineThief, Text::NextTownThief, Text::NextBecomeThief,
     Text::NextTalkThief},
    {5, "alberta_in", 53, 43, Text::NextJobMerchant, Text::NextLineMerchant, Text::NextTownMerchant,
     Text::NextBecomeMerchant, Text::NextTalkMerchant},
    {4, "prt_church", 184, 41, Text::NextJobAcolyte, Text::NextLineAcolyte, Text::NextTownAcolyte,
     Text::NextBecomeAcolyte, Text::NextTalkAcolyte},
}};

std::string keyOf(const std::string& name) {
    static const char* digits = "0123456789abcdef";
    std::string hex;
    for (const char c : name) hex += std::string(1, digits[uint8_t(c) >> 4]) + digits[uint8_t(c) & 15];
    return hex;
}

File parse(const std::string& text) {
    File f;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream words(line);
        std::string what, key;
        words >> what;
        if (what == "asked") {
            int v = 0;
            f.asked = (words >> v) && v == 1;
            continue;
        }
        int fought = 0, wore = 0, spent = 0, learnt = 0, finished = 0, chosen = -1;
        if (what != "char" || !(words >> key >> fought >> wore >> spent >> learnt >> finished >> chosen)) continue;
        if (key.size() % 2 || key.find_first_not_of("0123456789abcdef") != std::string::npos) continue;
        Kept k;
        k.fought = fought == 1, k.wore = wore == 1, k.spent = spent == 1, k.learnt = learnt == 1;
        k.finished = finished == 1;
        k.chosen = chosen >= 0 && chosen < kGuildCount ? chosen : -1;
        f.chars[key] = k;
    }
    return f;
}

std::string text(const File& f) {
    std::ostringstream out;
    out << "asked " << (f.asked ? 1 : 0) << "\n";
    for (const auto& [key, k] : f.chars)
        out << "char " << key << ' ' << k.fought << ' ' << k.wore << ' ' << k.spent << ' ' << k.learnt << ' '
            << k.finished << ' ' << k.chosen << "\n";
    return out.str();
}

WayTurn wayTurn(const Goal& goal, const Goal& led, const std::string& looked, const std::string& here, bool shown) {
    if (here.empty() || here != looked) return WayTurn::Wait;
    if (goal.map != led.map || goal.x != led.x || goal.y != led.y) return WayTurn::Make;
    return shown ? WayTurn::Keep : WayTurn::Lost;
}

bool asks(const File& f, const Now& now) { return !f.asked && now.job == 0 && now.baseLevel < kNewcomer; }

bool leads(const Kept* kept, const Now& now) {
    if (kept) return !kept->finished;
    return now.job == 0 && now.baseLevel < kNewcomer;
}

Kept begin(const Now& now) {
    Kept k;
    k.fought = !lessonsOnly(now.map) && (now.baseLevel >= 3 || now.jobLevel >= 3);
    k.wore = moreThanNew(now);
    k.learnt = now.basicSkill > 0;
    return k;
}

bool observe(Kept& kept, const Now& before, const Now& now) {
    const Kept was = kept;
    const bool more = now.baseLevel > before.baseLevel || now.jobLevel > before.jobLevel ||
                      (now.baseLevel == before.baseLevel && now.baseExp > before.baseExp);
    if (more && now.map == before.map && !lessonsOnly(now.map)) kept.fought = true;
    const auto onBefore = [&before](int place) {
        return std::find(before.worn.begin(), before.worn.end(), place) != before.worn.end();
    };
    // none before: not dressed at once, the login's list has just come
    if (before.worn.empty() ? moreThanNew(now) : !std::all_of(now.worn.begin(), now.worn.end(), onBefore))
        kept.wore = true;
    if (now.statusPoints < before.statusPoints) kept.spent = true;
    if (now.basicSkill > before.basicSkill) kept.learnt = true;
    return kept.fought != was.fought || kept.wore != was.wore || kept.spent != was.spent || kept.learnt != was.learnt;
}

bool done(Step s, const Kept& kept, const Now& now) {
    if (now.job != 0 && s <= Step::Guild) return true;
    switch (s) {
        case Step::Enter: return now.map != kBridge;
        case Step::Fight: return kept.fought;
        case Step::Wear: return kept.wore;
        case Step::Points: return kept.spent && now.statusPoints < kPiledPoints;
        case Step::Basic:
            if (now.basicSkill >= kBasicMost) return true;
            return kept.learnt && now.skillPoints < kPiledSkills && !(now.jobLevel >= kJobMost && now.skillPoints > 0);
        case Step::JobLevel: return now.jobLevel >= kJobMost;
        case Step::Choose: return kept.chosen >= 0;
        case Step::Guild: return false;
        case Step::Level: return kept.finished;
        case Step::None: break;
    }
    return true;
}

Step current(const Kept& kept, const Now& now) {
    if (kept.finished) return Step::None;
    if (now.job != 0) return Step::Level;
    for (int i = 0; i < kSteps; ++i) {
        const Step s = Step(i);
        if (done(s, kept, now)) continue;
        // nothing to put on or to spend yet: the next one, and back when there is
        if (s == Step::Wear && (now.wearable <= 0 || now.baseLevel >= kWearUpTo)) continue;
        // a gift no Novice can wear does not hold the points back
        if (s == Step::Wear && (!done(Step::Points, kept, now) && now.statusPoints >= 2)) continue;
        if (s == Step::Wear && (!done(Step::Basic, kept, now) && now.skillPoints > 0)) continue;
        if (s == Step::Points && now.statusPoints < 2) continue;
        if (s == Step::Basic && now.skillPoints <= 0) continue;
        return s;
    }
    return Step::None;
}

Card card(const Kept& kept, const Now& now, const std::string& field, bool metElmeen) {
    Card c;
    c.step = current(kept, now);
    for (int i = 0; i < kSteps; ++i) c.done[size_t(i)] = done(Step(i), kept, now);
    switch (c.step) {
        case Step::Enter:
            c.title = Text::NextEnterTitle;
            outOfTraining(c, now, metElmeen);
            break;
        case Step::Fight:
            c.title = Text::NextFightTitle, c.body = Text::NextFightBody;
            if (now.map == kSchool) {
                c.title = Text::NextTrainTitle;
                throughSchool(c, now, false, metElmeen);
            } else if (now.map == kLast) {
                outOfTraining(c, now, metElmeen);
            } else if (now.map != kYard) {
                toField(c, now, field, Text::NextFightWay);
            }
            break;
        case Step::Wear:
            c.title = Text::NextWearTitle, c.body = Text::NextWearBody, c.button = Text::NextWearOpen;
            c.act = Act::Bag;
            break;
        case Step::Points:
            c.title = Text::NextPointsTitle, c.body = Text::NextPointsBody, c.button = Text::NextPointsOpen;
            c.titleArg = std::to_string(now.statusPoints);
            c.act = Act::Stats;
            break;
        case Step::Basic:
            c.title = Text::NextBasicTitle, c.body = Text::NextBasicBody, c.button = Text::NextBasicOpen;
            c.act = Act::Skills;
            break;
        case Step::JobLevel:
            c.title = Text::NextJobTitle, c.body = Text::NextJobHere;
            c.bodyArg = std::to_string(now.jobLevel);
            if (now.map == kSchool) {
                throughSchool(c, now, false, metElmeen);
            } else if (now.map == kLast) {
                outOfTraining(c, now, metElmeen);
            } else if (now.map != kYard && now.map != field) {
                c.body = Text::NextJobAway;
                toField(c, now, field, Text::NextJobWay);
            }
            break;
        case Step::Choose:
            c.title = Text::NextChooseTitle, c.body = Text::NextChooseBody, c.button = Text::NextChooseOpen;
            c.act = Act::Choose;
            break;
        case Step::Guild: {
            const Guild& g = kGuilds[size_t(std::clamp(kept.chosen, 0, kGuildCount - 1))];
            c.title = g.talk, c.body = Text::NextGuildBody, c.button = Text::NextWay;
            c.act = Act::Way;
            c.goal.map = g.map;
            if (now.map == g.map) c.goal = at(g.map, g.x, g.y);
            else outOfTraining(c, now, metElmeen);
            break;
        }
        case Step::Level:
            c.title = Text::NextLevelTitle, c.body = Text::NextLevelAny;
            if (!field.empty()) {
                c.body = Text::NextLevelBody;
                toField(c, now, field, Text::NextWay);
            }
            break;
        case Step::None: break;
    }
    return c;
}

Goal leg(const refindex::Index& ix, const Now& now, const Goal& goal, bool walk) {
    const refroute::Route r = refroute::findCell(ix, now.map, now.x, now.y, goal.map, goal.x, goal.y, walk);
    if (!r.found) return now.map == goal.map ? goal : Goal{goal.map, -1, -1};
    if (r.steps.empty()) return goal;
    const refindex::Move& door = r.steps.front().move;
    if (now.map != goal.map) {
        const refroute::Route any = refroute::find(ix, now.map, now.x, now.y, goal.map, walk);
        if (any.steps.size() != 1) return Goal{goal.map, -1, -1};
        const refindex::Move& taken = any.steps.front().move;
        if (taken.x == door.x && taken.y == door.y) return Goal{goal.map, -1, -1};
    }
    return Goal{now.map, door.x, door.y};
}

bool onFoot(const refindex::Index& ix, const std::string& from, int x, int y, const std::string& to, int zeny) {
    const refroute::Route foot = refroute::find(ix, from, x, y, to, true);
    const refroute::Route paid = refroute::find(ix, from, x, y, to, false);
    if (!paid.found || paid.priceUnknown || paid.conditional || paid.zeny > zeny) return true;
    return foot.found && foot.steps.size() < paid.steps.size() + kWorthPaying;
}

std::string field(const refindex::Index& ix, const std::string& from, int x, int y, int level) {
    if (!ix.maps.count(from)) return std::string();
    std::unordered_map<std::string, refroute::Far> far = refroute::movesFrom(ix, from, x, y);
    far[from] = refroute::Far{};
    std::string best;
    double most = 0;
    for (const auto& [map, f] : far) {
        if (f.paid || f.moves > kFarthest) continue;
        const auto it = ix.maps.find(map);
        if (it == ix.maps.end() || !openGround(it->second)) continue;
        if (map.compare(0, 8, "new_zone") == 0) continue;
        int fits = 0;
        bool danger = false;
        for (const refindex::MobOnMap& m : it->second.mobs) {
            const auto mob = ix.mobs.find(m.id);
            if (mob == ix.mobs.end()) continue;
            if (mob->second.boss || mob->second.lv > level + 12) danger = true;
            else if (mob->second.lv >= level - 5 && mob->second.lv <= level + 4) fits += m.count;
        }
        if (danger || fits < 10) continue;
        const double score = std::min(fits, 120) / (1.0 + 0.35 * f.moves);
        if (score > most || (score == most && map < best)) best = map, most = score;
    }
    return best;
}

}  // namespace uagfx::nextstep
