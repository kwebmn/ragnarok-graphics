#pragma once
#include <cstdint>
#include <string>

namespace uagfx::mapreads {

// 3.0.27-beta.48 (TestHD 22.12: the run's first map and every town read twice, one read after the other, the world
// past their edges on the picture 3-5 s later than it could be): the maps the reading thread (win/gpu/map_world) is
// asked for and how far it has come. A wish told while a map is read - its own ground, its neighbours, a town's
// garlands - needs that map read again only when the thread has looked at the wish already: it looks at them at these
// places, in this order. Kept under the caller's lock.
// 3.0.27-beta.51: Snow - the ground's own hold of the snow (core/snow_hold), once the neighbours' ground is made
enum class Look : uint8_t { None, Ground, Snow, FlatWalls, Eaves };

// 3.0.27-beta.69 (F168; the owner's PC 25.12: the world past a map's edges 3-6 s after the map, players on a map 29 s
// at the median, 63 % of the ways off it a portal): one map more, the one the player walks to (core/next_map), read
// ahead - when none is asked for waits, given up for one that is -, and kept: asked for then, it is there at once, or
// the read under way goes on for the ask. What a read done is for: the ask, the way ahead, no one
enum class Given : uint8_t { None, Asked, Kept };

class Reads {
  public:
    uint32_t ask(const std::string& name);  // its number; the latest asked for is the one read
    // the map asked for is the one kept: its number, the read no longer kept here; 0: it is not (ask for it)
    uint32_t serve(const std::string& name);
    // the map expected next, "" none (the shown one never); true: something new to read. What is read of another, or
    // of the same before a word of "" (other wishes), is given up; what was kept goes: see keeps()
    bool expect(const std::string& name);
    bool keeps() const { return next_ == Next::Kept; }

    // the thread's: the next one to read, its number 0 for one read ahead; false: none
    bool take(std::string& name, uint32_t& serial);
    bool ahead() const { return ahead_; }  // the read under way is of a map not asked for (yet)
    void look(Look at);                    // the thread looks at those wishes now
    // the read under way is of use to no one, or stands in the way of one that is asked for: given up here and now
    // (true - the thread drops what it has made; an ask told a moment later starts anew)
    bool leave();
    Given done(uint32_t& serial);  // done: whose it is, and the number of the ask it answers
    // 3.0.29-beta.47: it ended with an error: true - an ask waits for an answer, its number; one read ahead is no one's
    // (asked for, the map is read anew)
    bool failed(uint32_t& serial);
    // a wish the thread looks at there, told now: is the map `name` read with it all the same. 3.0.27-beta.71 (F177):
    // the read ahead taken over by an ask - any wish: those it was made with, foretold, are looked at when it is taken
    bool inTime(const std::string& name, Look at) const;

  private:
    bool left() const;
    enum class Next : uint8_t { None, Wanted, Kept };  // the map expected: to be read (or under way), read
    std::string wanted_, reading_, nextName_;
    bool asked_ = false, busy_ = false;
    bool ahead_ = false, given_ = false;  // busy_ with the expected one; expected no more
    bool foretold_ = false;               // begun as the expected one, whoever it is for by now
    Next next_ = Next::None;
    Look looked_ = Look::None;
    uint32_t serial_ = 0, readingSerial_ = 0;
};

}  // namespace uagfx::mapreads
