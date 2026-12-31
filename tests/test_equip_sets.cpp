#include <string>
#include <vector>

#include "core/equip_sets.hpp"
#include "core/item_actions.hpp"
#include "test.hpp"

using namespace uagfx;
namespace es = uagfx::equipsets;
namespace ew = uagfx::equipwin;

namespace {
ew::Worn worn(int index, int id, int refine = 0, int card = 0) {
    ew::Worn w;
    w.index = index, w.id = id, w.refine = refine, w.cards[0] = card;
    return w;
}
}  // namespace

// 3.0.18-beta.154 (the owner: ideas from the later clients - their Equip Switch): a set of what is worn kept (each
// slot's thing by its number, refine and cards - the bag's places change), put on again: what is worn already left,
// each other thing found in the bag (the same refine and cards first) and worn where it was
TEST(equip_sets_kept_and_put_on) {
    ew::Worn now[ew::kSlots];
    now[ew::Weapon] = worn(5, 1201, 7, 4001);
    now[ew::Armor] = worn(6, 2301, 4);
    const es::Set set = es::capture(now);
    CHECK_EQ(set.things.size(), size_t(2));
    // later: another armour worn, the knife in the bag
    ew::Worn later[ew::kSlots];
    later[ew::Armor] = worn(6, 2301, 4);
    later[ew::Weapon] = worn(9, 1101, 0);
    std::vector<es::Owned> bag;
    bag.push_back(es::Owned{11, 1201, 0, {0, 0, 0, 0}, false});  // the same knife, no refine: not the one
    bag.push_back(es::Owned{12, 1201, 7, {4001, 0, 0, 0}, false});
    const std::vector<es::Step> steps = es::plan(set, bag, later);
    CHECK_EQ(steps.size(), size_t(1));  // the armour worn already
    CHECK(steps.size() == 1 && steps[0].index == 12 && steps[0].at == ew::kBits[ew::Weapon]);
    // the exact one gone: the same number and refine still serves
    bag.erase(bag.begin() + 1);
    bag.push_back(es::Owned{13, 1201, 7, {0, 0, 0, 0}, false});
    const std::vector<es::Step> near = es::plan(set, bag, later);
    CHECK(near.size() == 1 && near[0].index == 13);
    // kept as words, read back
    const es::Set back = es::Set::parse(set.text());
    CHECK_EQ(back.things.size(), size_t(2));
    CHECK(es::plan(back, bag, later).size() == 1);
    CHECK(es::Set::parse("").things.empty());
}

// 3.0.18-beta.219: whether all of a set is worn now - the same things at the same refine; an empty set is not
TEST(equip_sets_say_whether_worn_now) {
    ew::Worn now[ew::kSlots];
    now[ew::Weapon] = worn(5, 1201, 7, 4001);
    now[ew::Armor] = worn(6, 2301, 4);
    const es::Set empty;
    CHECK(!es::wornNow(empty, now));
    const es::Set kept = es::capture(now);
    CHECK(es::wornNow(kept, now));
    ew::Worn later[ew::kSlots];
    later[ew::Armor] = worn(6, 2301, 4);
    later[ew::Weapon] = worn(9, 1101, 0);
    CHECK(!es::wornNow(kept, later));
    ew::Worn refined[ew::kSlots];  // the same knife at another refine: not this set's
    refined[ew::Armor] = worn(6, 2301, 4);
    refined[ew::Weapon] = worn(5, 1201, 6, 4001);
    CHECK(!es::wornNow(kept, refined));
}

// What a set holds but neither is worn nor in the bag (sold, stored) - told after it is put on
TEST(equip_sets_missing_things_told) {
    ew::Worn now[ew::kSlots];
    now[ew::Weapon] = worn(5, 1201, 7, 4001);
    now[ew::Armor] = worn(6, 2301, 4);
    now[ew::Shoes] = worn(7, 2401, 0);
    const es::Set kept = es::capture(now);
    ew::Worn later[ew::kSlots];
    later[ew::Armor] = worn(6, 2301, 4);  // worn: not missing
    std::vector<es::Owned> bag;
    bag.push_back(es::Owned{12, 1201, 7, {0, 0, 0, 0}, false});  // the knife (its card gone): in the bag, not missing
    const std::vector<es::Thing> gone = es::missing(kept, bag, later);
    CHECK_EQ(gone.size(), size_t(1));
    CHECK(gone.size() == 1 && gone[0].id == 2401 && gone[0].slot == ew::Shoes);  // the shoes: nowhere
    bag.push_back(es::Owned{14, 2401, 0, {0, 0, 0, 0}, false});
    CHECK(es::missing(kept, bag, later).empty());
}

// 3.0.18-beta.220 (the owner on «should a set take off what it has not?»: «снимать»): a set put on takes off first what
// is worn where it has nothing - a two-hander's other half left alone; «worn» means just that set
TEST(equip_sets_take_off_what_the_set_has_not) {
    ew::Worn saved[ew::kSlots];
    saved[ew::Weapon] = worn(5, 1201, 7);
    const es::Set set = es::capture(saved);  // the knife alone
    ew::Worn now[ew::kSlots];
    now[ew::Weapon] = worn(5, 1201, 7);
    now[ew::Garment] = worn(8, 2501, 0);  // a manteau put on since
    CHECK(!es::wornNow(set, now));  // the manteau too: not just the set
    const std::vector<es::Step> steps = es::plan(set, {}, now);
    CHECK_EQ(steps.size(), size_t(1));
    CHECK(steps.size() == 1 && steps[0].off && steps[0].slot == ew::Garment);
    ew::Worn bow[ew::kSlots];  // a two-handed bow: its other half at the shield's slot
    bow[ew::Weapon] = worn(9, 1705, 0);
    bow[ew::Shield] = worn(9, 1705, 0);
    bow[ew::Shield].spill = true;
    const es::Set bowSet = es::capture(bow);
    CHECK(es::plan(bowSet, {}, bow).empty());  // its half is not taken off
    CHECK(es::wornNow(bowSet, bow));
    ew::Worn arrows[ew::kSlots];  // the bow and arrows on, the set the knife alone: both taken off, the knife worn
    arrows[ew::Weapon] = bow[ew::Weapon];
    arrows[ew::Shield] = bow[ew::Shield];
    arrows[ew::Ammo] = worn(11, 1750, 0);
    std::vector<es::Owned> bag;
    bag.push_back(es::Owned{5, 1201, 7, {0, 0, 0, 0}, false});
    const std::vector<es::Step> swap = es::plan(set, bag, arrows);
    CHECK_EQ(swap.size(), size_t(2));
    CHECK(swap.size() == 2 && swap[0].off && swap[0].slot == ew::Ammo);  // the take-offs first
    CHECK(swap.size() == 2 && !swap[1].off && swap[1].index == 5 && swap[1].slot == ew::Weapon);  // the bow replaced
}

// 3.0.29-beta.55: a set's two rings may stand either way round - swapped they were told «not in the bag», both worn
TEST(equip_sets_a_ring_serves_in_either_hand) {
    ew::Worn saved[ew::kSlots];
    saved[ew::AccL] = worn(21, 2607);  // a clip in the left, a ring in the right
    saved[ew::AccR] = worn(22, 2601);
    const es::Set set = es::capture(saved);
    ew::Worn swapped[ew::kSlots];
    swapped[ew::AccL] = worn(22, 2601);
    swapped[ew::AccR] = worn(21, 2607);
    CHECK(es::wornNow(set, swapped));
    CHECK(es::plan(set, {}, swapped).empty());
    CHECK(es::missing(set, {}, swapped).empty());
    // the ring alone, in the clip's place: the clip goes into the free one, the ring stays
    ew::Worn one[ew::kSlots];
    one[ew::AccL] = worn(22, 2601);
    std::vector<es::Owned> bag = {es::Owned{21, 2607, 0, {0, 0, 0, 0}, false}};
    CHECK(!es::wornNow(set, one));
    std::vector<es::Step> steps = es::plan(set, bag, one);
    CHECK(steps.size() == 1 && steps[0].index == 21 && steps[0].at == ew::kBits[ew::AccR] && !steps[0].off);
    // a set of the clip alone: the ring taken off, wherever the clip is
    ew::Worn clip[ew::kSlots];
    clip[ew::AccL] = worn(21, 2607);
    const es::Set single = es::capture(clip);
    steps = es::plan(single, {}, swapped);
    CHECK(steps.size() == 1 && steps[0].off && steps[0].index == 22 && steps[0].slot == ew::AccL);
    CHECK(!es::wornNow(single, swapped));
    // two alike: each worn once
    ew::Worn pair[ew::kSlots];
    pair[ew::AccL] = worn(31, 2607);
    pair[ew::AccR] = worn(32, 2607);
    const es::Set twins = es::capture(pair);
    CHECK(es::wornNow(twins, pair) && es::plan(twins, {}, pair).empty());
    CHECK_EQ(es::missing(twins, {}, clip).size(), size_t(1));
}

// ... the hands' are not alike: an assassin's second dagger strikes weaker
TEST(equip_sets_a_dagger_in_the_other_hand_is_not_worn) {
    ew::Worn saved[ew::kSlots];
    saved[ew::Weapon] = worn(5, 1201, 7);
    const es::Set set = es::capture(saved);
    ew::Worn left[ew::kSlots];
    left[ew::Shield] = worn(5, 1201, 7);
    CHECK(!es::wornNow(set, left));
}

// 3.0.29-beta.55: one not identified cannot be worn - it was asked for in place of the same thing beside it
TEST(equip_sets_pass_a_thing_not_identified) {
    ew::Worn saved[ew::kSlots];
    saved[ew::Armor] = worn(6, 2301);
    const es::Set set = es::capture(saved);
    std::vector<es::Owned> bag = {es::Owned{11, 2301, 0, {0, 0, 0, 0}, false, false}};
    const ew::Worn nothing[ew::kSlots];
    CHECK(es::plan(set, bag, nothing).empty());
    CHECK_EQ(es::missing(set, bag, nothing).size(), size_t(1));
    bag.push_back(es::Owned{12, 2301, 0, {0, 0, 0, 0}, false, true});
    const std::vector<es::Step> steps = es::plan(set, bag, nothing);
    CHECK(steps.size() == 1 && steps[0].index == 12);
    CHECK(es::missing(set, bag, nothing).empty());
}

// The character's file: its three sets, each after its number; what a player's hand spoilt is passed over
TEST(equip_sets_of_a_character_in_one_file) {
    ew::Worn now[ew::kSlots];
    now[ew::Weapon] = worn(5, 1201, 7, 4001);
    es::Sets sets;
    sets[0] = es::capture(now);
    now[ew::Armor] = worn(6, 2301, 4);
    sets[2] = es::capture(now);
    const std::string text = es::textOf(sets);
    CHECK_EQ(text, std::string("#1\n6 1201 7 4001 0 0 0\n#2\n#3\n2 2301 4 0 0 0 0\n6 1201 7 4001 0 0 0\n"));
    const es::Sets back = es::setsOf(text);
    CHECK_EQ(es::textOf(back), text);
    CHECK_EQ(es::textOf(es::setsOf("6 1101 0 0 0 0 0\n#9\n6 1101 0 0 0 0 0\n#2\nwords\n99 1 0 0 0 0 0\n")),
             std::string("#1\n#2\n#3\n"));
    CHECK_EQ(es::textOf(es::setsOf("#2\r\n6 1201 7 4001 0 0 0\r\n")),
             std::string("#1\n#2\n6 1201 7 4001 0 0 0\n#3\n"));
}

namespace {

// The server's side of a set being put on: what was asked, the thing whose answer has not come yet
struct Asked {
    std::string said;
    int waits = 0;
    itemactions::Result answer = itemactions::Result::Sent;
    itemactions::Result ask(const es::Step& s) {
        if (answer != itemactions::Result::Sent) return answer;
        said += (s.off ? "-" : "+") + std::to_string(s.index) + ' ';
        waits = s.index;
        return answer;
    }
    bool turn(es::PuttingOn& p, uint32_t now) {
        return p.turn(now, [this](int index) { return waits == index; }, [this](const es::Step& s) { return ask(s); });
    }
};

std::vector<es::Step> three() {
    return {{8, ew::kBits[ew::Garment], ew::Garment, true}, {12, ew::kBits[ew::Weapon], ew::Weapon, false},
            {13, ew::kBits[ew::Armor], ew::Armor, false}};
}

}  // namespace

// 3.0.29-beta.55: the things of a set went to the game one each 150 ms, and it drops a wear asked before the answer to
// the last has come - on a slow line a part of the set stayed in the bag. Now each after the answer to the one before
TEST(equip_sets_a_thing_after_the_answer_to_the_last) {
    es::PuttingOn p;
    Asked server;
    CHECK(!p.on() && !server.turn(p, 1000) && server.said.empty());
    p.begin(1, three());
    CHECK(p.on() && p.set() == 1);
    CHECK(!server.turn(p, 1000));
    CHECK_EQ(server.said, std::string("-8 "));
    for (uint32_t t = 1016; t < 1900; t += 16) CHECK(!server.turn(p, t));  // a slow line: nothing more is asked
    CHECK_EQ(server.said, std::string("-8 "));
    server.waits = 0;  // the answer
    CHECK(!server.turn(p, 1900));
    CHECK_EQ(server.said, std::string("-8 +12 "));
    server.waits = 0;
    CHECK(!server.turn(p, 1916));
    CHECK_EQ(server.said, std::string("-8 +12 +13 "));
    CHECK(!server.turn(p, 1932));
    server.waits = 0;
    CHECK(server.turn(p, 1948));  // over: what came of it is told at once
    CHECK(!p.on());
    CHECK(!server.turn(p, 1964));
}

TEST(equip_sets_no_answer_ends_it) {
    es::PuttingOn p;
    Asked server;
    p.begin(0, three());
    server.turn(p, 1000);
    CHECK(!server.turn(p, 2999));
    server.waits = 0;  // given up by the actions' queue (itemactions::kTimeoutMs), not answered
    CHECK(server.turn(p, 1000 + itemactions::kTimeoutMs));
    CHECK_EQ(server.said, std::string("-8 "));
    CHECK(!p.on());
}

TEST(equip_sets_a_busy_thing_is_asked_again_a_lost_line_ends_it) {
    es::PuttingOn p;
    Asked server;
    server.answer = itemactions::Result::Busy;  // the player's own click on it not answered yet
    p.begin(0, three());
    CHECK(!server.turn(p, 1000) && !server.turn(p, 1016) && p.on());
    server.answer = itemactions::Result::Sent;
    CHECK(!server.turn(p, 1032));
    CHECK_EQ(server.said, std::string("-8 "));
    server.waits = 0;
    server.answer = itemactions::Result::NotConnected;
    CHECK(server.turn(p, 1048));
    CHECK(!p.on());
    p.begin(2, {});  // nothing to do: over at once
    CHECK(server.turn(p, 1064));
    p.begin(2, three());
    p.stop();
    CHECK(!p.on() && !server.turn(p, 1080));
}

TEST(equip_sets_an_empty_one_takes_nothing_off) {
    ew::Worn now[ew::kSlots];
    now[ew::Armor].index = 5;
    now[ew::Armor].id = 2301;
    CHECK(es::plan(es::Set{}, {}, now).empty());
}
