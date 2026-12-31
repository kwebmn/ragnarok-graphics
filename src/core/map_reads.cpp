#include "core/map_reads.hpp"

namespace uagfx::mapreads {

uint32_t Reads::ask(const std::string& name) {
    wanted_ = name;
    ++serial_;
    const bool goesOn = ahead_ && !given_ && reading_ == name;  // under way ahead: on with it, for this ask
    asked_ = !goesOn;
    if (goesOn) ahead_ = false, readingSerial_ = serial_;
    if (nextName_ == name) expect("");
    return serial_;
}

uint32_t Reads::serve(const std::string& name) {
    if (!keeps() || nextName_ != name) return 0;
    expect("");
    wanted_ = name;
    asked_ = false;
    return ++serial_;
}

bool Reads::expect(const std::string& name) {
    const std::string next = name == wanted_ ? std::string() : name;
    if (next == nextName_) return false;
    nextName_ = next;
    next_ = next.empty() ? Next::None : Next::Wanted;
    given_ = true;  // what is under way ahead, if anything
    return next_ == Next::Wanted;
}

bool Reads::take(std::string& name, uint32_t& serial) {
    if (!asked_ && next_ != Next::Wanted) return false;
    ahead_ = foretold_ = !asked_;
    name = reading_ = ahead_ ? nextName_ : wanted_;
    serial = readingSerial_ = ahead_ ? 0 : serial_;
    asked_ = given_ = false;
    busy_ = true;
    looked_ = Look::None;
    return true;
}

bool Reads::left() const {
    if (!busy_) return false;
    return ahead_ ? asked_ || given_ : wanted_ != reading_;
}

void Reads::look(Look at) {
    if (at > looked_) looked_ = at;
}

bool Reads::leave() {
    if (!left()) return false;
    busy_ = ahead_ = false;
    return true;
}

Given Reads::done(uint32_t& serial) {
    const bool ahead = ahead_, use = ahead ? !given_ : wanted_ == reading_;
    serial = readingSerial_;
    busy_ = ahead_ = false;
    if (!use) return Given::None;
    if (ahead) next_ = Next::Kept;
    return ahead ? Given::Kept : Given::Asked;
}

bool Reads::failed(uint32_t& serial) {
    const bool waited = !ahead_ && wanted_ == reading_;
    serial = readingSerial_;
    if (ahead_ && !given_ && next_ == Next::Wanted) next_ = Next::None;
    busy_ = ahead_ = false;
    return waited;
}

bool Reads::inTime(const std::string& name, Look at) const {
    if (asked_ && wanted_ == name) return true;  // not begun yet
    return busy_ && !ahead_ && reading_ == name && (foretold_ || at > looked_);
}

}  // namespace uagfx::mapreads
