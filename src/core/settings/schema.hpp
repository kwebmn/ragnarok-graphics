#pragma once
#include <string>
#include <vector>

#include "core/config_choices.hpp"
#include "core/settings/field.hpp"
#include "core/settings/ini_edit.hpp"
#include "core/settings/lang.hpp"

namespace uagfx::settings {

// The settings app's pages in the order of its list (stage 2 spec §6.1): Chat holds the whisper, login and chat macro
// rows the Game page has no room for; Smoothing comes with stage 4 (spec §13), Input and dgVoodoo with 0.6.3; Ai (the
// [ai] section) and AiCache (what the texture pack holds, 0.48) with 0.12; Effects (the [effects] section) with 0.18;
// Pack (the texture pack's builder) with 0.43; Pad (uaRO Pad, the gamepad) with 1.4; Debug (2.6) the developer's
// switches - the Developer mode's page.
enum class Page : uint8_t {
    Render, Screen, Quality, Smoothing, Effects, Ai, AiCache, Pack, Frames, Sound, Pad, Game, Chat, Diagnostics,
    Service, Debug, Launcher,  // 2.11: the launcher «Гра»'s rows
    Interface                  // 3.0.11-beta.3: the new interface's switches (its own item)
};
constexpr int kPageCount = 18;
constexpr Page kNoPage = Page(255);  // 3.0.29-beta.48: a key no page shows one to one (hiddenKeys)
Text pageName(Page p);

enum class Control : uint8_t { Check, Slider, Choice, Number, Line };  // Line: a line of text

// 3.0.29-beta.48: what is out of the ordinary about a setting (IniSetting::marks)
enum Mark : uint8_t {
    kNextStart = 1,      // read at the game's start alone; the rest apply in a running game at once
    kClamp = 2,          // a number past its limits is taken as the nearest one; elsewhere it is not taken
    kWithInterface = 4,  // on (its second word) with the new interface, where the file does not name it; off without it
    kAiKind = 8,         // a kind of the AI pictures: at once, but for one the game started without (aiWaits)
    kQuiet = 16,         // a change of it is not told
    kNotInClassic = 32,  // off (its first word) in the game's own look (classicLook), as the kWithInterface ones
};

// One key of uaro-graphics.ini, whole: where it stands in the file, how the settings show it, where its value lives
// (3.0.29-beta.48: parseConfig, tokenOf, liveUpdate and the bridge to the renderer's process go by this row alone - a
// new setting is a member of config.hpp and a row of iniSettings()).
struct IniSetting {
    const char* section;
    const char* key;
    Page page;
    Control control;
    int min;
    int max;
    int step;
    std::vector<const char*> tokens;  // Check: {off, on}; Choice: the file's words in the order of `choices`
    std::vector<Text> choices;        // Choice
    Text label;
    Text hint;
    const char* unit;                 // after a slider's number
    Field field;
    uint8_t marks = 0;  // Mark
};
const std::vector<IniSetting>& iniSettings();
const IniSetting* findSetting(const std::string& sectionKey);
std::string sectionKey(const IniSetting& s);  // "quality.sharpen"
// The keys no page shows one to one: the Screen page's own, what the driver keeps for itself, an old file's
const std::vector<IniSetting>& hiddenKeys();
const std::vector<const IniSetting*>& everyKey();    // iniSettings(), then hiddenKeys()
const std::vector<const IniSetting*>& effectKeys();  // those of them that live in EffectSettings
const IniSetting* findKey(const std::string& sectionKey);
int indexOf(const std::string& sectionKey);  // its place in everyKey(); -1: no such key
// The file's word taken into `c` (`low`: in lower case, `raw`: as written); false: not one of the setting's - what
// stood stays
bool takeWord(const IniSetting& s, const std::string& low, const std::string& raw, Config& c);
// The value the driver uses for it, as the word the file holds: "1", "150", "sharp".
std::string tokenOf(const IniSetting& s, const Config& c);
const char* choiceToken(const char* sectionKey, int value);  // a choice's word by its place in the list
// Whether a word is one this setting takes (a number in its range, one of its tokens).
bool validToken(const IniSetting& s, const std::string& token);
// 3.0.27-beta.88 (F217: «Auto: {1}» in Alt+O): a choice's word number `at` as it is shown - the card's own set in
// «Auto: Medium» (`cardLevel` 0..3)
std::string choiceWord(Lang l, const IniSetting& s, size_t at, int cardLevel);

}  // namespace uagfx::settings
