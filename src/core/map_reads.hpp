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

class Reads {
  public:
    uint32_t ask(const std::string& name);           // its number; the latest asked for is the one read
    bool take(std::string& name, uint32_t& serial);  // the thread: that one; false: none asked for since the last
    void look(Look at);                              // the thread looks at those wishes now
    void done();                                     // the map read, handed over
    // a wish the thread looks at there, told now: is the map `name` read with it all the same
    bool inTime(const std::string& name, Look at) const;

  private:
    std::string wanted_, reading_;
    bool asked_ = false, busy_ = false;
    Look looked_ = Look::None;
    uint32_t serial_ = 0;
};

}  // namespace uagfx::mapreads
