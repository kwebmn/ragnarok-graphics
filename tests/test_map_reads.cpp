// 3.0.27-beta.48 (core/map_reads): what the maps' reading thread is asked for - a wish told in time isn't a reason to
// read the map again; 3.0.27-beta.69: the map the player goes to next read ahead
#include <string>

#include "core/map_reads.hpp"
#include "test.hpp"

using namespace uagfx;
using mapreads::Given;
using mapreads::Look;

// the latest asked for alone is read, by its number
TEST(map_reads_the_latest_asked_for) {
    mapreads::Reads r;
    std::string name;
    uint32_t serial = 0;
    CHECK(!r.take(name, serial));
    CHECK_EQ(r.ask("prontera"), 1u);
    CHECK_EQ(r.ask("izlude"), 2u);
    CHECK(r.take(name, serial));
    CHECK(name == "izlude" && serial == 2u);
    CHECK(!r.take(name, serial));
    r.done(serial);
    CHECK_EQ(r.ask("izlude"), 3u);  // asked for again: read again
    CHECK(r.take(name, serial));
    CHECK(name == "izlude" && serial == 3u);
}

// a town come to from a field (Rachel 22.12): the garlands' wish comes on with the first picture there, the town's
// read asked for just before it - or under way, not come to the eaves yet
TEST(map_reads_a_wish_told_in_time) {
    mapreads::Reads r;
    std::string name;
    uint32_t serial = 0;
    CHECK(!r.inTime("rachel", Look::Eaves));  // nothing asked for
    r.ask("rachel");
    CHECK(r.inTime("rachel", Look::Ground) && r.inTime("rachel", Look::Eaves));
    CHECK(!r.inTime("ra_fild03", Look::Eaves));  // another map's read
    CHECK(r.take(name, serial));
    CHECK(r.inTime("rachel", Look::Ground) && r.inTime("rachel", Look::Eaves));
    CHECK(!r.inTime("ra_fild03", Look::Eaves));
    r.look(Look::Ground);
    CHECK(!r.inTime("rachel", Look::Ground));  // too late for the own ground's, in time for those after it
    CHECK(r.inTime("rachel", Look::FlatWalls) && r.inTime("rachel", Look::Eaves));
    CHECK(r.inTime("rachel", Look::Snow));  // 3.0.27-beta.51: the snow's, while the neighbours' ground is made
    r.look(Look::Snow);
    CHECK(!r.inTime("rachel", Look::Snow) && r.inTime("rachel", Look::FlatWalls));
    r.look(Look::Eaves);
    CHECK(!r.inTime("rachel", Look::FlatWalls) && !r.inTime("rachel", Look::Eaves));
    r.done(serial);
    CHECK(!r.inTime("rachel", Look::Ground) && !r.inTime("rachel", Look::Eaves));
}

// the next map asked for while one is read: the wishes are looked at anew for it
TEST(map_reads_the_next_map_looks_anew) {
    mapreads::Reads r;
    std::string name;
    uint32_t serial = 0;
    r.ask("ra_fild03");
    CHECK(r.take(name, serial));
    r.look(Look::Eaves);
    r.ask("rachel");
    CHECK(r.inTime("rachel", Look::Eaves));
    CHECK(!r.inTime("ra_fild03", Look::Eaves));
    r.done(serial);
    CHECK(r.inTime("rachel", Look::Ground));
    CHECK(r.take(name, serial));
    CHECK(name == "rachel");
    CHECK(r.inTime("rachel", Look::Ground) && r.inTime("rachel", Look::Eaves));
    // the same map asked for again while it is read: that read has all of them
    r.look(Look::Eaves);
    r.ask("rachel");
    CHECK(r.inTime("rachel", Look::Ground));
}

// 3.0.27-beta.69 (F168): the map the player walks to read ahead - after the one asked for, never before it; its read is
// kept, no number of an ask's
TEST(map_reads_the_next_map_after_the_asked_one) {
    mapreads::Reads r;
    std::string name;
    uint32_t serial = 7;
    r.ask("prontera");
    CHECK(r.expect("prt_fild08"));
    CHECK(r.take(name, serial));
    CHECK(name == "prontera" && serial == 1u && !r.ahead());
    CHECK(!r.leave() && !r.keeps());
    CHECK(r.done(serial) == Given::Asked);
    CHECK_EQ(serial, 1u);
    CHECK(r.take(name, serial));
    CHECK(name == "prt_fild08" && serial == 0u && r.ahead());
    CHECK(!r.leave() && !r.keeps());
    CHECK(!r.inTime("prt_fild08", Look::Ground));  // the ahead read's wishes are its own
    CHECK(r.done(serial) == Given::Kept);
    CHECK(r.keeps() && !r.ahead());
    CHECK(!r.take(name, serial));                             // read once
    CHECK(!r.expect("prt_fild08") && r.keeps());              // told again: nothing to do
    CHECK(!r.take(name, serial));
}

// the player goes there: the read kept answers the ask; a map it is not of asks for its own
TEST(map_reads_the_kept_one_serves) {
    mapreads::Reads r;
    std::string name;
    uint32_t serial = 0;
    r.ask("prontera"), r.take(name, serial), r.done(serial);
    r.expect("prt_fild08"), r.take(name, serial), r.done(serial);
    CHECK_EQ(r.serve("izlude"), 0u);
    CHECK(r.keeps());
    CHECK_EQ(r.serve("prt_fild08"), 2u);
    CHECK(!r.keeps());
    CHECK_EQ(r.serve("prt_fild08"), 0u);                     // given once
    CHECK(!r.take(name, serial));                             // and nothing left to read
    CHECK(!r.inTime("prt_fild08", Look::Eaves));             // a wish told now: read again for it
    CHECK_EQ(r.ask("prt_fild08"), 3u);
    CHECK(r.take(name, serial) && serial == 3u);
}

// the player there while it is read: that read goes on for them, by the ask's number; the wishes it has yet to look at
// are in time
TEST(map_reads_the_next_map_taken_over) {
    mapreads::Reads r;
    std::string name;
    uint32_t serial = 0;
    r.expect("prt_fild08");
    CHECK(r.take(name, serial) && r.ahead());
    r.look(Look::Ground);
    CHECK_EQ(r.serve("prt_fild08"), 0u);                     // not done yet
    CHECK_EQ(r.ask("prt_fild08"), 1u);
    CHECK(!r.leave() && !r.ahead());
    CHECK(r.inTime("prt_fild08", Look::Snow));
    CHECK(!r.take(name, serial));                             // not read twice
    CHECK(r.done(serial) == Given::Asked);
    CHECK_EQ(serial, 1u);
    CHECK(!r.keeps() && !r.take(name, serial));
}

// 3.0.27-beta.71 (F177; a town in winter come to through its gate - read twice): the wishes the read ahead has looked
// at were foretold for it - whoever takes it sees whether they are the ones told now (MapWorld::poll). The next one
// read is no such one, nor another map's
TEST(map_reads_a_wish_foretold) {
    mapreads::Reads r;
    std::string name;
    uint32_t serial = 0;
    r.expect("prontera"), r.take(name, serial);
    r.look(Look::Eaves);
    CHECK(!r.inTime("prontera", Look::Eaves));               // not asked for yet
    r.ask("prontera");
    CHECK(r.inTime("prontera", Look::Ground) && r.inTime("prontera", Look::Eaves));
    CHECK(!r.inTime("izlude", Look::Eaves));
    r.done(serial);
    CHECK(!r.inTime("prontera", Look::Eaves));
    r.ask("prontera"), r.take(name, serial);                 // read again, for this ask from its start
    r.look(Look::Ground);
    CHECK(!r.inTime("prontera", Look::Ground) && r.inTime("prontera", Look::Eaves));
}

// the wishes of the map expected are others now: "" and the name again - what was made of it with the old ones is of no
// use, for the way ahead or for an ask
TEST(map_reads_the_next_map_with_other_wishes) {
    mapreads::Reads r;
    std::string name;
    uint32_t serial = 0;
    r.expect("prt_fild08"), r.take(name, serial);
    CHECK(!r.expect("") && r.expect("prt_fild08"));
    CHECK(r.leave());
    CHECK(r.take(name, serial) && name == "prt_fild08" && r.ahead());
    r.expect(""), r.expect("prt_fild08");
    CHECK(r.done(serial) == Given::None && !r.keeps());      // done before its next check
    CHECK(r.take(name, serial) && name == "prt_fild08");
    CHECK(!r.leave());
    r.expect(""), r.expect("prt_fild08");
    CHECK_EQ(r.ask("prt_fild08"), 1u);                       // the player there: read anew
    CHECK(r.leave());
    CHECK(r.take(name, serial) && name == "prt_fild08" && serial == 1u);
    CHECK(r.done(serial) == Given::Asked && !r.take(name, serial));
    // the one kept likewise
    r.expect("izlude"), r.take(name, serial), r.done(serial);
    r.expect(""), r.expect("izlude");
    CHECK(!r.keeps() && r.take(name, serial) && name == "izlude");
}

// another map asked for: the read ahead is left at once, and gone on with after it while it is still expected
TEST(map_reads_an_ask_comes_first) {
    mapreads::Reads r;
    std::string name;
    uint32_t serial = 0;
    r.expect("prt_fild08");
    r.take(name, serial);
    r.look(Look::Ground);
    r.ask("prontera");                                        // the map shown again, for a wish
    CHECK(r.ahead());
    CHECK(r.leave());
    CHECK(!r.leave() && !r.ahead());                          // once
    CHECK(r.take(name, serial) && name == "prontera" && serial == 1u);
    CHECK(r.inTime("prontera", Look::Ground));               // its looks its own
    CHECK(r.done(serial) == Given::Asked);
    CHECK(r.take(name, serial) && name == "prt_fild08" && serial == 0u);
    r.ask("prontera");
    CHECK(r.done(serial) == Given::Kept);                    // done before the thread's next check: kept
    CHECK(r.keeps());
    CHECK(r.take(name, serial) && name == "prontera");
    CHECK(r.keeps());                                         // while another is read
}

// another expected, or none: the read under way left, the one kept given up
TEST(map_reads_another_expected) {
    mapreads::Reads r;
    std::string name;
    uint32_t serial = 0;
    r.expect("prt_fild08");
    r.take(name, serial);
    CHECK(r.expect("izlude"));
    CHECK(r.done(serial) == Given::None);                    // even if it was done by then
    CHECK(!r.keeps());
    CHECK(r.take(name, serial) && name == "izlude" && r.ahead());
    r.done(serial);
    CHECK(r.keeps());
    CHECK(!r.expect("") && !r.keeps());
    CHECK(!r.take(name, serial));
    CHECK(r.expect("izlude"));                               // read anew
    CHECK(r.take(name, serial) && name == "izlude");
    CHECK(!r.expect(""));
    CHECK(r.leave());
    CHECK(!r.take(name, serial));
    CHECK_EQ(r.serve("izlude"), 0u);
}

// the map asked for - shown, or on its way - is never read ahead
TEST(map_reads_the_map_shown_is_not_next) {
    mapreads::Reads r;
    std::string name;
    uint32_t serial = 0;
    r.ask("prontera");
    CHECK(!r.expect("prontera"));
    r.take(name, serial);
    CHECK(!r.expect("prontera"));
    r.done(serial);
    CHECK(!r.expect("prontera"));
    CHECK(!r.take(name, serial) && !r.keeps());
    CHECK(r.expect("izlude"));
}

// a map read for the player who has gone on to another: left too - only the last one's world is wanted; its own ask
// again (a wish told late) leaves it be
TEST(map_reads_the_player_gone_on) {
    mapreads::Reads r;
    std::string name;
    uint32_t serial = 0;
    r.ask("prt_fild08");
    r.take(name, serial);
    r.ask("prt_fild08");
    CHECK(!r.leave());
    r.ask("izlude");
    CHECK(!r.ahead() && r.leave());
    CHECK(r.take(name, serial) && name == "izlude" && serial == 3u);
    r.ask("prontera");
    CHECK(r.done(serial) == Given::None);                    // no use of it
    CHECK(r.take(name, serial) && name == "prontera" && serial == 4u);
    // gone to a map kept from before: the read under way likewise
    mapreads::Reads k;
    k.expect("izlude"), k.take(name, serial), k.done(serial);
    k.ask("prontera"), k.take(name, serial);
    CHECK(!k.leave());
    CHECK_EQ(k.serve("izlude"), 2u);
    CHECK(k.leave());
    // or one asked for and not begun
    k.expect("prontera"), k.take(name, serial), k.done(serial);
    k.ask("geffen");
    CHECK_EQ(k.serve("prontera"), 4u);
    CHECK(!k.take(name, serial));
}

// 3.0.29-beta.47: a read that ended with an error: the ask is answered (the map without its world), nothing is under
// way any more; one read ahead is forgotten - asked for, the map is read anew
TEST(map_reads_one_that_failed) {
    mapreads::Reads r;
    std::string name;
    uint32_t serial = 0;
    r.ask("prontera");
    CHECK(r.take(name, serial));
    serial = 0;
    CHECK(r.failed(serial));
    CHECK_EQ(serial, 1u);
    CHECK(!r.take(name, serial) && !r.leave());
    CHECK(!r.inTime("prontera", Look::Eaves));

    r.ask("izlude");
    CHECK(r.take(name, serial));
    r.ask("geffen");  // another asked for meanwhile: no one waits for the first
    CHECK(!r.failed(serial));
    CHECK(r.take(name, serial) && name == "geffen");
    r.done(serial);

    CHECK(r.expect("gef_fild00"));  // read ahead
    CHECK(r.take(name, serial) && r.ahead());
    CHECK(!r.failed(serial));
    CHECK(!r.keeps() && !r.ahead());
    CHECK(!r.take(name, serial));  // not again and again by itself
    CHECK_EQ(r.serve("gef_fild00"), 0u);
    r.ask("gef_fild00");
    CHECK(r.take(name, serial) && name == "gef_fild00" && !r.ahead());

    r.done(serial);
    r.expect("geffen");
    CHECK(r.take(name, serial) && r.ahead());
    r.expect("prt_fild05");  // expected no more, the next one waits
    CHECK(!r.failed(serial));
    CHECK(r.take(name, serial) && name == "prt_fild05");
}
