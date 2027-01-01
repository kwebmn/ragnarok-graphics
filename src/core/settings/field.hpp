#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

#include "core/config_choices.hpp"

namespace uagfx::roext {
struct Settings;
}
namespace uagfx::gamewindow {
struct Settings;
}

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
    // From a member of Config or of a part of it (core/settings/field_of.hpp: the settings' list makes them)
    template <class Part, class T>
    Field(T Part::*member);
    template <class Part, class T, size_t N>
    Field(T (Part::*member)[N], int which);
    template <class Part, class T, size_t N>
    Field(std::array<T, N> Part::*member, int which);
    Field(Take take, Give give, int which = 0) : kind_(Kind::Own), at_(uint32_t(which)), take_(take), give_(give) {}

    Kind kind() const { return kind_; }
    // Which of a row of values it is; -1: none of them
    template <class Part, class T, size_t N>
    int placeIn(std::array<T, N> Part::*row) const;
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
    bool ofEffects() const;
    int value(const EffectSettings& e) const;
    void set(EffectSettings& e, int v) const;

private:
    static Config& whole();
    static uint32_t effectsAt();
    static uint32_t placeOf(const void* member);
    static Config& part(Config*);
    static EffectSettings& part(EffectSettings*);
    static AiSettings& part(AiSettings*);
    static SoundSettings& part(SoundSettings*);
    static NotifySettings& part(NotifySettings*);
    static ConnectionSettings& part(ConnectionSettings*);
    static roext::Settings& part(roext::Settings*);
    static gamewindow::Settings& part(gamewindow::Settings*);
    template <class T>
    void place(const T& member);
    int valueAt(const char* p) const;
    void setAt(char* p, int v) const;

    Kind kind_ = Kind::None;
    uint8_t size_ = 0;
    uint32_t at_ = 0;  // its place in Config (Kind::Own: `which`)
    Take take_ = nullptr;
    Give give_ = nullptr;
};

}  // namespace uagfx::settings
