#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <string>

namespace uagfx::skillwin {
struct Data;
struct Skill;
}  // namespace uagfx::skillwin

namespace uagfx::skillplan {

// 3.0.11-beta.225 (the skills concept, stage 3: «План»): points set on skills without asking the server - a skill's
// planned level (Skill::target, 0 none) above the learned one; a requirement counts by its planned level; taking a
// level off takes off the planned levels that needed it. «Застосувати» asks the server the raises one by one
// (Applying). The plan is kept per character (win/skill_window) as targets by id.
using Targets = std::map<int, int>;  // a skill's id to its planned level

int extra(const skillwin::Skill& k);                   // the levels planned above the learned
bool byPoints(const skillwin::Skill& k);               // not a quest, wedding or Soul Link one
int planLevel(const skillwin::Data& d, int id);        // learned, or planned when higher; 0 none
int cost(const skillwin::Data& d);                     // all the planned levels: the points they take
int left(const skillwin::Data& d);                     // the free points the plan leaves
bool canPlan(const skillwin::Data& d, const skillwin::Skill& k);  // one more level fits (its requirements planned)
bool up(skillwin::Data& d, int id);                    // one level more in the plan
bool down(skillwin::Data& d, int id);                  // one level less, and what needed it
int nextToApply(const skillwin::Data& d);              // a planned skill the server lets raise now; -1 none

void put(skillwin::Data& d, const Targets& t);  // onto the skills, learned levels dropping out
Targets taken(const skillwin::Data& d);         // what is still planned
std::string textOf(const Targets& t);           // its file: «id level», a line each
Targets targetsOf(const std::string& text);

// «Застосувати»: a raise asked, the next once it is learned
class Applying {
public:
    enum class End : uint8_t { None, Done, NotYet, NoAnswer };
    void begin() { on_ = true, asked_ = -1; }
    void stop() { on_ = false; }
    bool on() const { return on_; }
    int skill() const { return skill_; }  // the one asked last; after NotYet the first still planned
    // With the skills as just read; how it ended, once: all learned; none that the server lets raise now; one not
    // learned within 1.5 s, asked twice
    End turn(const skillwin::Data& d, uint32_t now, const std::function<void(int skill)>& ask);

private:
    End over(End how) { return on_ = false, how; }
    bool on_ = false;
    int asked_ = -1, skill_ = -1, level_ = 0, tries_ = 0;
    uint32_t askedAt_ = 0;
};

}  // namespace uagfx::skillplan
