// 3.0.27-beta.79 (F189): which of the driver's parts of the interface go into which picture of the game - the parts
// drawn are the ones laid out at the last present
#include "core/parts_turn.hpp"
#include "test.hpp"

using uagfx::partsturn::Asked;
using uagfx::partsturn::Parts;
using uagfx::partsturn::Turn;
using uagfx::partsturn::Where;

namespace {
Where world(unsigned starts) { return {starts, false, true}; }
Where loading(unsigned starts) { return {starts, true, true}; }  // inside the start: the game mode is there already
const Where kLogin{0, false, false};
}  // namespace

// The pictures of a gate, one after another, as uaRO.exe draws them
TEST(parts_turn_a_gate) {
    Turn t;
    t.laid(world(3));
    CHECK(t.of(world(3)) == Parts::All);
    // the map's start draws its loading picture itself: the last thing laid out was the old map's
    CHECK(t.of(loading(4)) == Parts::LoadingBar);
    t.laid(loading(4));
    CHECK(t.of(loading(4)) == Parts::LoadingBar);  // a long load: the next of them
    t.laid(loading(4));
    CHECK(t.of(world(4)) == Parts::Pointer);  // the new map's first, a black one: what is laid out is the load's
    t.laid(world(4));
    CHECK(t.of(world(4)) == Parts::All);
}

// A start whose picture never came to a present (none drawn, its scene not begun): the parts are still the old map's
TEST(parts_turn_a_start_with_no_picture) {
    Turn t;
    t.laid(world(7));
    CHECK(t.of(world(8)) == Parts::Pointer);
    t.laid(world(8));
    CHECK(t.of(world(8)) == Parts::All);
}

// The way in from the characters, and out of the world to them: the map's minimap not over the characters' picture
TEST(parts_turn_the_way_in_and_out) {
    Turn t;
    CHECK(t.of(kLogin) == Parts::All);  // the game's very first picture: nothing laid out yet
    t.laid(kLogin);
    CHECK(t.of(kLogin) == Parts::All);
    CHECK(t.of(loading(1)) == Parts::LoadingBar);
    t.laid(loading(1));
    CHECK(t.of(world(1)) == Parts::Pointer);
    t.laid(world(1));
    CHECK(t.of(world(1)) == Parts::All);
    const Where out{1, false, false};
    CHECK(t.of(out) == Parts::Pointer);
    t.laid(out);
    CHECK(t.of(out) == Parts::All);
}

// Another build of the game: its map starts not watched, its modes not known - as before
TEST(parts_turn_another_build) {
    Turn t;
    for (int i = 0; i < 3; ++i) {
        CHECK(t.of(Where{}) == Parts::All);
        t.laid(Where{});
    }
}

// 3.0.27-beta.80 (F191): a panel is asked for within the interface's frame, the corner it is sized by after its end
TEST(parts_turn_what_a_frame_of_the_interface_has) {
    Asked asked;
    const unsigned panel = asked.now();
    CHECK(asked.here(panel));
    asked.end();
    const unsigned corner = asked.now();
    CHECK(!asked.here(panel));  // not asked for again: gone
    CHECK(asked.here(corner));  // the next frame's
}

// The loading picture's frame comes between: its own bar alone, no corner left from the map before
TEST(parts_turn_a_frame_of_its_own_begins_anew) {
    Asked asked;
    asked.end();
    const unsigned corner = asked.now();
    asked.anew();
    const unsigned bar = asked.now();
    CHECK(!asked.here(corner));
    CHECK(asked.here(bar));
    asked.end();
    const unsigned next = asked.now();  // the present after it asks for its own again
    CHECK(asked.here(next));
    CHECK(!asked.here(bar));
}
