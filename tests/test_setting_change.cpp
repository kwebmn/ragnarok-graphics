// 3.0.24-beta.37 (the laptop's run, AMD Radeon 610M): effects.ao = 1 through the MCP's «setting» did nothing - written
// straight, the effects' set «auto» went on deciding the switches; a change made as Alt+O makes it: the set made the
// player's own first, the value checked, a value already so said
#include <cstdio>
#include <string>
#include <vector>

#include "core/config.hpp"
#include "core/effect_groups.hpp"
#include "core/live_config.hpp"
#include "core/setting_change.hpp"
#include "core/settings/schema.hpp"
#include "test.hpp"

using namespace uagfx;
namespace sc = uagfx::settingchange;

TEST(setting_change_an_effect_under_a_set_makes_the_set_own) {
    Config c;
    c.effects.preset = EffectPreset::Auto;
    std::vector<settings::IniEdit> e;
    CHECK(sc::edits(c, 1, "effects.ao", "1", e) == sc::Outcome::Edits);
    bool custom = false;
    int ao = 0;
    for (const settings::IniEdit& x : e) {
        custom = custom || (x.section == "effects" && x.key == "preset" && x.value == "custom");
        ao += x.key == "ao";
    }
    CHECK(custom);
    CHECK_EQ(ao, 1);  // written once, last
    CHECK(!e.empty() && e.back().section == "effects" && e.back().key == "ao" && e.back().value == "1");
    // off under the weak set: so already, nothing written
    e.clear();
    CHECK(sc::edits(c, 1, "effects.ao", "0", e) == sc::Outcome::Same);
    CHECK(e.empty());
    // not an effect: its line alone
    c.uiTheme = "dark";
    e.clear();
    CHECK(sc::edits(c, 1, "interface.theme", "light", e) == sc::Outcome::Edits);
    CHECK_EQ(e.size(), size_t(1));
    // a value it does not take, a key it does not know
    e.clear();
    CHECK(sc::edits(c, 1, "effects.ao", "7", e) == sc::Outcome::Invalid);
    CHECK(sc::edits(c, 1, "effects.no_such_one", "1", e) == sc::Outcome::Unknown);
    CHECK(e.empty());
    // custom already: the switch alone
    c.effects.preset = EffectPreset::Custom;
    e.clear();
    CHECK(sc::edits(c, 1, "effects.ao", "1", e) == sc::Outcome::Edits);
    CHECK_EQ(e.size(), size_t(1));
}

// 3.0.27-beta.73 (F178, TestHD 26.12: DLSS off and then «quality» again in one game - the file stayed «off», the next
// start had no DLSS): a key that waits for the next start is shown and changed as the file has it
TEST(setting_change_a_key_that_waits_is_put_back_in_the_same_game) {
    const auto read = [](const Config& running, const std::string& ini) {  // the file changed, read by the running game
        return liveUpdate(running, parseConfig(ini)).next;
    };
    const settings::IniSetting& dlss = *settings::findSetting("quality.dlss");
    const Config start = parseConfig("[quality]\ndlss = quality\n");
    CHECK(!sc::waits(start, "quality.dlss"));
    const Config off = read(start, "[quality]\ndlss = off\n");
    CHECK(off.dlss == start.dlss);  // the game runs on with what it started with
    CHECK_EQ(settings::tokenOf(dlss, sc::shown(off, 3)), std::string("off"));
    CHECK(sc::waits(off, "quality.dlss"));
    CHECK(!sc::waits(off, "quality.msaa") && !sc::waits(off, "quality.no_such_one"));
    std::vector<settings::IniEdit> e;
    CHECK(sc::edits(off, 3, "quality.dlss", "off", e) == sc::Outcome::Same && e.empty());
    CHECK(sc::edits(off, 3, "quality.dlss", "quality", e) == sc::Outcome::Edits);
    CHECK(e.size() == 1 && e[0].section == "quality" && e[0].key == "dlss" && e[0].value == "quality");
    const Config set = read(start, "[quality]\ndlss = off\n[effects]\npreset = strong\n");
    CHECK(!set.effects.ao && sc::shown(set, 3).effects.ao);  // an effect: as its set has it
    const Config back = read(off, "[quality]\ndlss = quality\n");
    CHECK_EQ(settings::tokenOf(dlss, sc::shown(back, 3)), std::string("quality"));
    CHECK(!sc::waits(back, "quality.dlss"));
    // a kind of the AI pictures: hidden at once - nothing waits; one the game started without does
    const Config ai = parseConfig("[ai]\nenabled = 1\nground = 1\nobjects = 0\n");
    const Config kinds = read(ai, "[ai]\nenabled = 1\nground = 0\nobjects = 1\nmodel = anime\n");
    CHECK(!sc::waits(kinds, "ai.ground") && sc::waits(kinds, "ai.objects") && sc::waits(kinds, "ai.model"));
}

// Every setting of the windows and every value of it: shown as the file has it, said to wait where it does (the log's
// line names it too), and what it was before to be chosen again
TEST(setting_change_every_setting_shows_what_the_file_says) {
    int wrong = 0, waiting = 0, looked = 0;
    const std::string own = "[effects]\npreset = custom\n";  // the player's own set: its switches as the file's
    const Config running = parseConfig(own);
    const auto say = [&wrong](const std::string& key, const std::string& token, const char* what) {
        if (++wrong <= 20) std::printf("    %s = %s: %s\n", key.c_str(), token.c_str(), what);
    };
    for (const settings::IniSetting& s : settings::iniSettings()) {
        const std::string key = settings::sectionKey(s), was = settings::tokenOf(s, running);
        std::vector<std::string> tokens(s.tokens.begin(), s.tokens.end());
        if (s.control == settings::Control::Slider) tokens = {std::to_string(s.min), std::to_string(s.max)};
        for (const std::string& token : tokens) {
            const Config file = parseConfig((key == "effects.preset" ? "" : own) + "[" + s.section + "]\n" + s.key +
                                            " = " + token + "\n");
            if (settings::tokenOf(s, file) != token || token == was) continue;
            ++looked;
            const LiveUpdate u = liveUpdate(running, file);
            std::vector<settings::IniEdit> e;
            if (settings::tokenOf(s, sc::shown(u.next, 3)) != token) say(key, token, "not shown");
            if (sc::edits(u.next, 3, key, token, e) != sc::Outcome::Same) say(key, token, "written once more");
            if (sc::edits(u.next, 3, key, was, e) != sc::Outcome::Edits) say(key, token, "not to be put back");
            const bool now = settings::tokenOf(s, u.next) == token;  // the game follows it already
            if (sc::waits(u.next, key) == (now || !u.applied.empty())) say(key, token, "waits or not, said wrong");
            if (u.applied.empty() == u.waiting.empty()) say(key, token, "told by the log in no way, or in both");
            if (u.waiting.size() > 1) say(key, token, "told by the log more than once");
            waiting += u.waiting.empty() ? 0 : 1;
        }
    }
    CHECK_EQ(wrong, 0);
    CHECK(looked > 900 && waiting > 200);
}

// 3.0.27-beta.84 (F201: the windows looked at in three languages, each switch by hand on the login window's strip): the
// words' language, no row of Alt+O, by the MCP's `setting` too
TEST(setting_change_the_language_of_the_words) {
    Config c;
    c.language = "en";
    std::vector<settings::IniEdit> e;
    CHECK(sc::edits(c, 1, "utility.language", "en", e) == sc::Outcome::Same);
    CHECK(sc::edits(c, 1, "utility.language", "de", e) == sc::Outcome::Invalid);
    CHECK(sc::edits(c, 1, "utility.language", "", e) == sc::Outcome::Invalid);
    CHECK(e.empty());
    CHECK(sc::edits(c, 1, "utility.language", "uk", e) == sc::Outcome::Edits);
    CHECK_EQ(e.size(), size_t(1));
    CHECK(!e.empty() && e[0].section == "utility" && e[0].key == "language" && e[0].value == "uk");
    // Windows' own, as with no such line
    e.clear();
    CHECK(sc::edits(c, 1, "utility.language", "auto", e) == sc::Outcome::Edits);
    CHECK(!e.empty() && e[0].value == "auto");
    c.language = "";
    CHECK(sc::edits(c, 1, "utility.language", "auto", e) == sc::Outcome::Same);
    CHECK(sc::edits(c, 1, "utility.seen", "3.0.27", e) == sc::Outcome::Unknown);  // the rest of the section is ours
}
