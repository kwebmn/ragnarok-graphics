#include "core/skill_saves.hpp"
#include "test.hpp"

using uagfx::skillsaves::Levels;
using uagfx::skillsaves::toAnotherMap;

// What was read as the character entered is in the registry already: nothing to write from map to map
TEST(skill_saves_what_was_read_is_held) {
    Levels l;
    l.holds("AL_HEAL0", 10);
    CHECK(l.held("AL_HEAL0", 10));
    CHECK(!l.held("AL_HEAL0", 9));   // another level chosen since
    CHECK(!l.held("AL_HEAL1", 10));  // another slot's character: never asked for
    CHECK(!l.held("", 10));
}

// A level written is the one held from then on; the one before it no more
TEST(skill_saves_the_last_one_written_counts) {
    Levels l;
    l.holds("WZ_METEOR0", 10);
    l.holds("WZ_METEOR0", 3);
    CHECK(l.held("WZ_METEOR0", 3));
    CHECK(!l.held("WZ_METEOR0", 10));
    l.holds("WZ_METEOR0", 0);
    CHECK(l.held("WZ_METEOR0", 0));
}

// None of that name in the registry, or a write that failed: it is written at the next way out, a nought too
TEST(skill_saves_a_missing_one_is_not_held) {
    Levels l;
    CHECK(!l.held("SM_BASH0", 0));
    l.holds("SM_BASH0", 5);
    l.lost("SM_BASH0");
    CHECK(!l.held("SM_BASH0", 5));
    CHECK(!l.held("SM_BASH0", 0));
    l.lost("SM_BASH0");  // twice is all right
    CHECK(!l.held("SM_BASH0", 5));
}

// A character enters: what an earlier one left is forgotten, whatever the registry answers now
TEST(skill_saves_forgets_at_a_login) {
    Levels l;
    l.holds("AL_HEAL0", 10);
    l.holds("AL_HEAL1", 4);
    l.clear();
    CHECK(!l.held("AL_HEAL0", 10));
    CHECK(!l.held("AL_HEAL1", 4));
}

// The mode manager's words: only a way out that leads to another map leaves anything out
TEST(skill_saves_only_on_the_way_to_another_map) {
    CHECK(toAnotherMap(1, 1, 0));
    CHECK(!toAnotherMap(1, 0, 0));  // to the characters' window
    CHECK(!toAnotherMap(0, 1, 0));  // out of the game: its loop ends (the next kind is still the last one asked for)
    CHECK(!toAnotherMap(1, 1, 1));  // the window closed
    CHECK(!toAnotherMap(1, 2, 0));  // no kind this build knows
}
