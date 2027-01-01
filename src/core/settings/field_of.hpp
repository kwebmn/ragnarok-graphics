#pragma once
#include <type_traits>

#include "core/config.hpp"
#include "core/settings/field.hpp"

namespace uagfx::settings {

// Where the members of Config lie (core/settings/field.hpp) - for the settings' list and the code that asks by a
// member; the rest read and write a setting by its Field alone and need no Config whole (3.0.29-beta.60).

// A Config never made, only measured
inline Config& Field::whole() {
    alignas(Config) static char room[sizeof(Config)];
    return *reinterpret_cast<Config*>(room);
}
inline uint32_t Field::placeOf(const void* member) {
    return uint32_t(static_cast<const char*>(member) - reinterpret_cast<const char*>(&whole()));
}
inline uint32_t Field::effectsAt() { return placeOf(&whole().effects); }
// The part of Config a member's class is
inline Config& Field::part(Config*) { return whole(); }
inline EffectSettings& Field::part(EffectSettings*) { return whole().effects; }
inline AiSettings& Field::part(AiSettings*) { return whole().ai; }
inline SoundSettings& Field::part(SoundSettings*) { return whole().sound; }
inline NotifySettings& Field::part(NotifySettings*) { return whole().notify; }
inline ConnectionSettings& Field::part(ConnectionSettings*) { return whole().connection; }
inline roext::Settings& Field::part(roext::Settings*) { return whole().roext; }
inline gamewindow::Settings& Field::part(gamewindow::Settings*) { return whole().gameWindow; }

template <class T>
void Field::place(const T& member) {
    at_ = placeOf(&member);
    size_ = uint8_t(sizeof(T));
    if constexpr (std::is_same_v<T, bool>) {
        kind_ = Kind::Flag;
    } else if constexpr (std::is_same_v<T, int>) {
        kind_ = Kind::Number;
    } else if constexpr (std::is_same_v<T, std::string>) {
        kind_ = Kind::Word;
    } else if constexpr (std::is_same_v<T, char>) {
        kind_ = Kind::Letter;
    } else {
        static_assert(std::is_enum_v<T>, "a setting is a bool, an int, a string, a letter or an enum");
        kind_ = Kind::Choice;
    }
}

template <class Part, class T>
Field::Field(T Part::*member) {
    place(part(static_cast<Part*>(nullptr)).*member);
}
template <class Part, class T, size_t N>
Field::Field(T (Part::*member)[N], int which) {
    place((part(static_cast<Part*>(nullptr)).*member)[which]);
}
template <class Part, class T, size_t N>
Field::Field(std::array<T, N> Part::*member, int which) {
    place((part(static_cast<Part*>(nullptr)).*member)[size_t(which)]);
}
template <class Part, class T, size_t N>
int Field::placeIn(std::array<T, N> Part::*row) const {
    const uint32_t first = placeOf(&(part(static_cast<Part*>(nullptr)).*row));
    const bool in = kind_ != Kind::Own && at_ >= first && at_ < first + N * sizeof(T);
    return in ? int((at_ - first) / sizeof(T)) : -1;
}

}  // namespace uagfx::settings
