#include "core/map_reads.hpp"

namespace uagfx::mapreads {

uint32_t Reads::ask(const std::string& name) {
    wanted_ = name;
    asked_ = true;
    return ++serial_;
}

bool Reads::take(std::string& name, uint32_t& serial) {
    if (!asked_) return false;
    asked_ = false;
    busy_ = true;
    looked_ = Look::None;
    name = reading_ = wanted_;
    serial = serial_;
    return true;
}

void Reads::look(Look at) {
    if (at > looked_) looked_ = at;
}

void Reads::done() { busy_ = false; }

bool Reads::inTime(const std::string& name, Look at) const {
    if (asked_ && wanted_ == name) return true;  // not begun yet
    return busy_ && reading_ == name && at > looked_;
}

}  // namespace uagfx::mapreads
