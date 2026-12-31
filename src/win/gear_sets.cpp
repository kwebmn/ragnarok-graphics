#include "win/gear_sets.hpp"

#include <windows.h>

#include <cstdio>
#include <utility>
#include <vector>

#include "core/settings/strings.hpp"
#include "win/client_tables.hpp"
#include "win/game_camera.hpp"
#include "win/game_wnd.hpp"
#include "win/gear.hpp"
#include "win/item_net.hpp"
#include "win/log.hpp"
#include "win/paths.hpp"
#include "win/words.hpp"

namespace uagfx::win::gearsets {
namespace {

using settings::Text;

constexpr uint32_t kClosedReadMs = 500;  // the gear looked at this often for the chips alone
constexpr ULONGLONG kNoteMs = 6000;
constexpr int kChatColour = 0x64FFFF;
constexpr size_t kMostNamed = 3;

struct State {
    std::string who;  // whose they are
    equipsets::Sets sets;
    equipsets::PuttingOn putting;
    std::string note;
    ULONGLONG noteUntil = 0;
    unsigned codePage = 0;
    bool seen = false;
};

State& state() {
    static State s;
    return s;
}

std::string folder() { return gameDir() + "\\uaro-graphics\\equip-sets"; }

std::string fileOf(const std::string& who) {  // the name as hex: a player's may hold anything
    std::string hex;
    char b[3];
    for (const unsigned char c : who) std::snprintf(b, sizeof b, "%02x", c), hex += b;
    return folder() + '\\' + hex + ".txt";
}

void write(const State& s) {
    CreateDirectoryA(folder().c_str(), nullptr);
    writeFileAtomic(fileOf(s.who), equipsets::textOf(s.sets));
    gear::changed();  // the rows are told with it
}

void tell(State& s, Text text, int set, const std::string& more = {}) {
    s.note = settings::fmt(say(text), {std::to_string(set + 1), more});
    s.noteUntil = GetTickCount64() + kNoteMs;
    if (!s.seen) gamewnd::chatOurs(s.note, kChatColour, s.codePage);
}

std::vector<equipsets::Owned> owned(const gear::Gear& g) {
    std::vector<equipsets::Owned> bag;
    for (const gameitem::Thing& t : g.bag)
        bag.push_back({t.index, t.id, t.refine, {t.cards[0], t.cards[1], t.cards[2], t.cards[3]}, t.worn != 0,
                       t.identified});
    return bag;
}

itemactions::Result ask(const equipsets::Step& step) {
    gear::changed();
    return step.off ? itemnet::unequip(uint16_t(step.index)) : itemnet::equip(uint16_t(step.index), uint16_t(step.at));
}

// What came of it: all of it worn, or things of it are not in the bag (named), or the server refused some (the level,
// the job) or did not answer
void ended(State& s, int set) {
    const gear::Gear& g = gear::now();
    if (equipsets::wornNow(s.sets[size_t(set)], g.slots)) {
        LOG_INFO("equip: the set %d worn", set + 1);
        return tell(s, Text::EquipSetDone, set);
    }
    const std::vector<equipsets::Thing> gone = equipsets::missing(s.sets[size_t(set)], owned(g), g.slots);
    if (gone.empty()) {
        LOG_INFO("equip: the set %d - not all of it worn (the game refused some)", set + 1);
        return tell(s, Text::EquipSetPartly, set);
    }
    std::string names;
    for (size_t i = 0; i < gone.size() && i < kMostNamed; ++i) names += (i ? ", " : "") + words(gone[i]);
    if (gone.size() > kMostNamed) names += ", \xE2\x80\xA6";
    LOG_INFO("equip: the set %d - %zu thing(s) neither worn nor in the bag", set + 1, gone.size());
    tell(s, Text::EquipSetMissing, set, names);
}

}  // namespace

void frame(unsigned codePage, bool seen) {
    State& s = state();
    s.codePage = codePage;
    s.seen = seen;
    if (s.noteUntil && GetTickCount64() >= s.noteUntil) s.noteUntil = 0, s.note.clear();
    if (!inGameWorld()) return;
    if (const std::string who = readOwnName(); !who.empty() && who != s.who) {
        s.who = who;
        s.putting.stop();
        std::string text;
        readTextFile(fileOf(who), text);
        s.sets = equipsets::setsOf(text);
        gear::changed();
    }
    const int set = s.putting.set();
    const auto waits = [](int index) { return itemnet::waiting(itemstate::Where::Bag, uint16_t(index)); };
    if (s.putting.turn(GetTickCount(), waits, ask)) ended(s, set);
}

void put(int set) {
    State& s = state();
    if (s.sets[size_t(set)].things.empty()) return;
    const gear::Gear& g = gear::now();
    std::vector<equipsets::Step> steps = equipsets::plan(s.sets[size_t(set)], owned(g), g.slots);
    LOG_INFO("equip: the set %d put on - %zu thing(s) to wear", set + 1, steps.size());
    if (!steps.empty()) tell(s, Text::EquipSetPutting, set);
    s.putting.begin(set, std::move(steps));  // none: the next frame says why
}

void keep(int set) {
    State& s = state();
    equipsets::Set now = equipsets::capture(gear::now().slots);
    if (now.things.empty()) return tell(s, Text::EquipSetNothingWorn, set);  // not over the one there
    const size_t things = now.things.size();
    s.sets[size_t(set)] = std::move(now);
    write(s);
    LOG_INFO("equip: the set %d kept - %zu thing(s)", set + 1, things);
    tell(s, Text::EquipSetKept, set, std::to_string(things));
}

void clear(int set) {
    State& s = state();
    s.sets[size_t(set)] = {};
    write(s);
    LOG_INFO("equip: the set %d cleared", set + 1);
    tell(s, Text::EquipSetCleared, set);
}

void click(int set, bool kept) {
    if (set < 0 || set >= equipsets::kSets || !inGameWorld()) return;
    LOG_INFO("equip: the hotbar's chip of the set %d %s", set + 1, kept ? "right-clicked" : "clicked");
    gear::changed();
    const int now = look(set);
    if (kept || now == 0) keep(set);
    else if (now == 2) tell(state(), Text::EquipSetDone, set);
    else put(set);
}

int look(int set) {
    if (set < 0 || set >= equipsets::kSets || state().sets[size_t(set)].things.empty()) return 0;
    return equipsets::wornNow(state().sets[size_t(set)], gear::now(kClosedReadMs).slots) ? 2 : 1;
}

const equipsets::Set& set(int set) { return state().sets[size_t(set)]; }

std::string words(const equipsets::Thing& t) {
    const std::string name = clienttables::itemWords(t.id, true, state().codePage);
    return t.refine > 0 ? "+" + std::to_string(t.refine) + " " + name : name;
}

const std::string& note() { return state().note; }

}  // namespace uagfx::win::gearsets
