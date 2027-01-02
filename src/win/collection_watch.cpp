#include "win/collection_watch.hpp"

#include <windows.h>

#include <unordered_map>
#include <utility>

#include "core/layout.hpp"
#include "core/reference_index.hpp"
#include "win/code_page.hpp"
#include "win/game_camera.hpp"
#include "win/log.hpp"
#include "win/paths.hpp"
#include "win/real_ddraw.hpp"
#include "win/reference_load.hpp"

namespace uagfx::win::collectionwatch {
namespace {

// uaRO.exe's: the own account's number (the character's unit in the hits); an actor's class (its monster)
constexpr uint32_t kOwnAccount = 0x771F7C, kActorClass = 0x20C;
constexpr uint64_t kKillMs = 15000, kSaveMs = 30000;

struct State {
    bool kills = false, book = false;
    unsigned codePage = 0;
    bool killsRead = false, bookRead = false;
    collection::Kills k;
    collection::Book b;
    std::unordered_map<uint32_t, std::pair<int, uint64_t>> fought;  // a monster hit: its class, when
    bool dirty = false;
    uint64_t changedAt = 0;
    int told = 0, cardsTold = 0;
};

State& state() {
    static State s;
    return s;
}

std::string pathOf(const char* name) { return layout::join(gameDir(), name); }

void readKills(State& s) {
    if (s.killsRead) return;
    s.killsRead = true;
    std::string text;
    if (readTextFile(pathOf(layout::kKills), text)) s.k = collection::Kills::parse(text);
}

void readBook(State& s) {
    if (s.bookRead) return;
    s.bookRead = true;
    std::string text;
    if (readTextFile(pathOf(layout::kCollection), text)) s.b = collection::Book::parse(text);
}

void saveKills(State& s) {
    if (!s.dirty) return;
    s.dirty = false;
    if (!writeFileAtomic(pathOf(layout::kKills), s.k.text()) && s.told++ < 10)
        LOG_INFO("collection: %s cannot be written", pathOf(layout::kKills).c_str());
}

// The monster the unit is - a monster of the reference alone (a player's class is a job)
int monsterOf(uint32_t id) {
    const uint32_t actor = actorAddress(id);
    uint32_t cls = 0;
    if (!actor || !readGame(actor + kActorClass, &cls, 4) || !cls) return 0;
    const auto ix = reference::index();
    return ix && ix->mobs.count(int(cls)) ? int(cls) : 0;
}

void noteIds(State& s, const std::vector<int>& ids) {
    const std::string who = account();
    if (who.empty() || ids.empty()) return;
    readBook(s);
    if (!s.b.note(who, ids)) return;
    if (!writeFileAtomic(pathOf(layout::kCollection), s.b.text()) && s.told++ < 10)
        LOG_INFO("collection: %s cannot be written", pathOf(layout::kCollection).c_str());
}

void withCards(std::vector<int>& ids, int id, const int cards[4]) {
    if (id <= 0) return;
    ids.push_back(id);
    const auto ix = reference::index();
    if (!ix) return;
    for (const int c : collection::slotCards(cards, *ix)) {
        ids.push_back(c);
        if (state().cardsTold++ < 3) LOG_INFO("collection: the card #%d in a thing's slot (#%d) counts as held", c, id);
    }
}

}  // namespace

void setOn(bool kills, bool book, unsigned codePage) {
    State& s = state();
    s.codePage = codePage;
    if (kills == s.kills && book == s.book) return;
    LOG_INFO("collection: [interface] kill_counts = %d, collection = %d", kills ? 1 : 0, book ? 1 : 0);
    if (!kills && !book) {
        saveKills(s);
        s.fought.clear();
    }
    s.kills = kills, s.book = book;
}

void packet(const packets::Event& e) {
    State& s = state();
    if (!s.kills && !s.book) return;
    if (const auto* p = std::get_if<packets::Pickup>(&e)) {  // a thing into the bag, its slots' cards with it
        if (s.book && p->ok) noteThing(p->item, p->cards);
        return;
    }
    const uint64_t now = GetTickCount64();
    if (const auto* h = std::get_if<packets::Hit>(&e)) {
        uint32_t me = 0;
        // (3.0.29-beta.80: one's homunculus' and mercenary's too)
        if (!readGame(kOwnAccount, &me, 4) || !packets::ownSide(*h, me) || h->target == me) return;
        if (s.fought.size() > 500) s.fought.clear();
        auto& f = s.fought[h->target];
        if (!f.first) f.first = monsterOf(h->target);
        f.second = now;
    } else if (const auto* v = std::get_if<packets::Vanish>(&e)) {
        const auto it = s.fought.find(v->id);
        if (it == s.fought.end() || v->type != 1) return;
        const int mob = it->second.first;
        const bool fresh = now - it->second.second < kKillMs;
        s.fought.erase(it);
        const std::string who = character();
        if (!fresh || mob <= 0 || who.empty()) return;
        readKills(s);
        s.k.kill(who, mob);
        if (!s.dirty) s.changedAt = now;
        s.dirty = true;
        if (s.told++ < 5) LOG_INFO("collection: a kill of #%d - %d for all time", mob, s.k.count(who, mob));
    }
}

void noteItems(const std::vector<uagfx::itemwin::Item>& items) {
    State& s = state();
    if (!s.book) return;
    std::vector<int> ids;
    for (const auto& it : items) withCards(ids, it.id, it.cards);
    noteIds(s, ids);
}

void noteThing(int id, const int cards[4]) {
    State& s = state();
    if (!s.book) return;
    std::vector<int> ids;
    withCards(ids, id, cards);
    noteIds(s, ids);
}

int killsOf(int mob) {
    State& s = state();
    if (!s.kills || mob <= 0) return -1;
    const std::string who = character();
    if (who.empty()) return -1;
    readKills(s);
    return s.k.count(who, mob);
}

void tick() {
    State& s = state();
    if (s.dirty && GetTickCount64() - s.changedAt >= kSaveMs) saveKills(s);
}

const collection::Kills& kills() {
    State& s = state();
    readKills(s);
    return s.k;
}

const collection::Book& book() {
    State& s = state();
    readBook(s);
    return s.b;
}

std::string account() {
    uint32_t a = 0;
    return readGame(kOwnAccount, &a, 4) && a ? std::to_string(a) : std::string();
}

std::string character() {
    const std::string name = readOwnName();
    return name.empty() ? std::string() : utf8Of(widened(name, state().codePage));
}

}  // namespace uagfx::win::collectionwatch
