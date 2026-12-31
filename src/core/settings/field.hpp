#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <type_traits>

#include "core/config.hpp"

namespace uagfx::settings {

// 3.0.29-beta.48 (the code audit's task 14: a setting was written out in five places - its field, its reading, its
// word, its change in a running game, its row in the settings): where a setting's value lives in Config. Made from a
// pointer to its member - &Config::taa, &SoundSettings::rate, {&Config::uiGroups, 2} - or, for a value with rules of
// its own, from the two functions that take and give its word. Every row of the settings' list (schema.hpp) has one:
// the file's reading, the word shown, a change in a running game and the renderer's process go by it.
class Field {
public:
    // Word: a line of text or one of the setting's words; Letter: a key's letter, 0 none; Choice: an enum whose
    // values are the places of the setting's words
    enum class Kind : uint8_t { None, Flag, Number, Word, Letter, Choice, Own };
    // A word of the file taken into `c` (`low`: in lower case, `raw`: as written); false: not one of the setting's,
    // what stood stays. `which`: the one of a row of values that share the two functions.
    using Take = bool (*)(Config& c, int which, const std::string& low, const std::string& raw);
    using Give = std::string (*)(const Config& c, int which);

    Field() = default;
    template <class Part, class T>
    Field(T Part::*member) {
        place(part(static_cast<Part*>(nullptr)).*member);
    }
    template <class Part, class T, size_t N>
    Field(T (Part::*member)[N], int which) {
        place((part(static_cast<Part*>(nullptr)).*member)[which]);
    }
    template <class Part, class T, size_t N>
    Field(std::array<T, N> Part::*member, int which) {
        place((part(static_cast<Part*>(nullptr)).*member)[size_t(which)]);
    }
    Field(Take take, Give give, int which = 0) : kind_(Kind::Own), at_(uint32_t(which)), take_(take), give_(give) {}

    Kind kind() const { return kind_; }
    // Which of a row of values it is; -1: none of them
    template <class Part, class T, size_t N>
    int placeIn(std::array<T, N> Part::*row) const {
        const uint32_t first = placeOf(&(part(static_cast<Part*>(nullptr)).*row));
        const bool in = kind_ != Kind::Own && at_ >= first && at_ < first + N * sizeof(T);
        return in ? int((at_ - first) / sizeof(T)) : -1;
    }
    bool operator==(const Field& o) const { return kind_ == o.kind_ && at_ == o.at_ && take_ == o.take_; }

    // A flag, a number, a letter or a choice, as a number; a word
    int value(const Config& c) const { return valueAt(reinterpret_cast<const char*>(&c) + at_); }
    void set(Config& c, int v) const { setAt(reinterpret_cast<char*>(&c) + at_, v); }
    const std::string& word(const Config& c) const {
        return *reinterpret_cast<const std::string*>(reinterpret_cast<const char*>(&c) + at_);
    }
    std::string& word(Config& c) const { return *reinterpret_cast<std::string*>(reinterpret_cast<char*>(&c) + at_); }
    // By its own functions (Kind::Own)
    bool take(Config& c, const std::string& low, const std::string& raw) const { return take_(c, int(at_), low, raw); }
    std::string give(const Config& c) const { return give_(c, int(at_)); }

    bool same(const Config& a, const Config& b) const;
    void copy(Config& to, const Config& from) const;

    // Whether it is one of the effects' ([effects] and a part of [view3d]): these alone in an EffectSettings
    bool ofEffects() const {
        return kind_ != Kind::Own && at_ >= effectsAt() && at_ < effectsAt() + sizeof(EffectSettings);
    }
    int value(const EffectSettings& e) const {
        return valueAt(reinterpret_cast<const char*>(&e) + (at_ - effectsAt()));
    }
    void set(EffectSettings& e, int v) const { setAt(reinterpret_cast<char*>(&e) + (at_ - effectsAt()), v); }

private:
    // A Config never made, only measured: where its members lie
    static Config& whole() {
        alignas(Config) static char room[sizeof(Config)];
        return *reinterpret_cast<Config*>(room);
    }
    static uint32_t effectsAt() { return placeOf(&whole().effects); }
    static uint32_t placeOf(const void* member) {
        return uint32_t(static_cast<const char*>(member) - reinterpret_cast<const char*>(&whole()));
    }
    // The part of Config a member's class is
    static Config& part(Config*) { return whole(); }
    static EffectSettings& part(EffectSettings*) { return whole().effects; }
    static AiSettings& part(AiSettings*) { return whole().ai; }
    static SoundSettings& part(SoundSettings*) { return whole().sound; }
    static NotifySettings& part(NotifySettings*) { return whole().notify; }
    static ConnectionSettings& part(ConnectionSettings*) { return whole().connection; }
    static roext::Settings& part(roext::Settings*) { return whole().roext; }
    static gamewindow::Settings& part(gamewindow::Settings*) { return whole().gameWindow; }

    template <class T>
    void place(const T& member) {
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
    int valueAt(const char* p) const;
    void setAt(char* p, int v) const;

    Kind kind_ = Kind::None;
    uint8_t size_ = 0;
    uint32_t at_ = 0;  // its place in Config (Kind::Own: `which`)
    Take take_ = nullptr;
    Give give_ = nullptr;
};

}  // namespace uagfx::settings
