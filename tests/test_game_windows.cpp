// 3.0.3-beta.6: the game windows as they tell each other - the live ones, Ctrl+Tab's previous one, the keys taken
// in the game window (core/game_windows)
#include <string>
#include <vector>

#include "core/game_windows.hpp"
#include "test.hpp"

using namespace uagfx;
using gamewindows::Action;

namespace {

gamewindows::Entry entry(uint32_t pid, int number, uint64_t frontAt, const char* name) {
    gamewindows::Entry e{};
    e.pid = pid;
    e.window = 0x1000 + pid;
    e.number = uint32_t(number);
    e.frontAt = frontAt;
    gamewindows::putName(e, name);
    e.baseLevel = 99;
    e.jobLevel = 70;
    e.hp = 85;
    e.sp = 40;
    return e;
}

std::vector<gamewindows::Window> three(uint64_t lena, uint64_t prist, uint64_t linker) {
    gamewindows::Table t{};
    t.entries[0] = entry(10, 1, lena, "Lena");
    t.entries[1] = entry(20, 2, prist, "Prist");
    t.entries[2] = entry(30, 3, linker, "Linker");
    return gamewindows::windows(t, [](const gamewindows::Entry&) { return true; });
}

const bool kCtrl = true, kAlt = true, kShift = true;

}  // namespace

TEST(game_windows_live_ones_by_number) {
    gamewindows::Table t{};
    t.entries[2] = entry(30, 3, 0, "Linker");
    t.entries[0] = entry(10, 1, 500, "Lena");
    t.entries[1] = entry(20, 2, 400, "Prist");
    t.entries[4] = entry(50, 5, 0, "Gone");
    const auto all = gamewindows::windows(t, [](const gamewindows::Entry& e) { return e.pid != 50; });
    CHECK_EQ(all.size(), size_t(3));
    if (all.size() != 3) return;
    CHECK_EQ(all[0].number, 1);
    CHECK_EQ(all[0].name, std::string("Lena"));
    CHECK_EQ(all[1].number, 2);
    CHECK_EQ(all[2].number, 3);
    CHECK_EQ(all[2].window, uint32_t(0x1000 + 30));
    CHECK_EQ(all[2].hp, 85);
    CHECK_EQ(all[2].jobLevel, 70);
}

TEST(game_windows_an_entry_out_of_its_place_is_none) {
    gamewindows::Table t{};
    t.entries[0] = entry(10, 2, 0, "Lena");  // window 2 in the first place: not written by a game of ours
    t.entries[1] = entry(20, 0, 0, "Prist");
    t.entries[2] = entry(0, 3, 0, "Free");  // no process: a free place
    CHECK(gamewindows::windows(t, [](const gamewindows::Entry&) { return true; }).empty());
}

TEST(game_windows_a_name_without_its_end_is_cut) {
    gamewindows::Table t{};
    t.entries[0] = entry(10, 1, 0, "");
    for (size_t i = 0; i < gamewindows::kName; ++i) t.entries[0].name[i] = 'x';
    const auto all = gamewindows::windows(t, [](const gamewindows::Entry&) { return true; });
    CHECK_EQ(all.size(), size_t(1));
    if (!all.empty()) CHECK_EQ(all[0].name, std::string(gamewindows::kName - 1, 'x'));
}

TEST(game_windows_a_name_is_cut_at_a_whole_letter) {
    gamewindows::Entry e{};
    gamewindows::putName(e, "Lena");
    CHECK_EQ(std::string(e.name), std::string("Lena"));
    gamewindows::putName(e, std::string(60, 'a'));
    CHECK_EQ(std::string(e.name), std::string(47, 'a'));
    std::string cyrillic;
    for (int i = 0; i < 23; ++i) cyrillic += "\xd0\x96";  // the server's 23 letters, two bytes each: whole
    gamewindows::putName(e, cyrillic);
    CHECK_EQ(std::string(e.name), cyrillic);
    gamewindows::putName(e, cyrillic + "\xd0\x96");  // one more: cut at a whole letter
    CHECK_EQ(std::string(e.name), cyrillic);
    gamewindows::putName(e, "Bo");
    CHECK_EQ(std::string(e.name), std::string("Bo"));
}

TEST(game_windows_previous_is_the_one_in_front_last) {
    const auto all = three(500, 900, 700);
    const gamewindows::Window* p = gamewindows::previous(all, 20);
    CHECK(p && p->number == 3);  // from Prist: Linker was in front after Lena
    p = gamewindows::previous(all, 10);
    CHECK(p && p->number == 2);
}

TEST(game_windows_previous_never_in_front_is_the_next_one) {
    auto all = three(0, 0, 0);
    const gamewindows::Window* p = gamewindows::previous(all, 10);
    CHECK(p && p->number == 2);
    p = gamewindows::previous(all, 30);
    CHECK(p && p->number == 1);  // after the last, the first
    all = three(0, 0, 400);
    p = gamewindows::previous(all, 10);
    CHECK(p && p->number == 3);  // the one ever in front before the ones never
}

TEST(game_windows_previous_alone_is_none) {
    gamewindows::Table t{};
    t.entries[0] = entry(10, 1, 500, "Lena");
    const auto all = gamewindows::windows(t, [](const gamewindows::Entry&) { return true; });
    CHECK(gamewindows::previous(all, 10) == nullptr);
}

TEST(game_windows_by_number) {
    const auto all = three(0, 0, 0);
    const gamewindows::Window* w = gamewindows::byNumber(all, 2);
    CHECK(w && w->name == "Prist");
    CHECK(gamewindows::byNumber(all, 7) == nullptr);
}

TEST(game_windows_keys_back_and_numbers) {
    const WindowKeys all = WindowKeys::All;
    CHECK(gamewindows::keyAction(gamewindows::kTab, kCtrl, !kAlt, !kShift, all).action == Action::Back);
    CHECK(gamewindows::keyAction(gamewindows::kTab, kCtrl, !kAlt, kShift, all).action == Action::Back);
    CHECK(gamewindows::keyAction(gamewindows::kTab, kCtrl, kAlt, !kShift, all).action == Action::None);  // Windows'
    CHECK(gamewindows::keyAction(gamewindows::kTab, !kCtrl, !kAlt, !kShift, all).action == Action::None);
    gamewindows::KeyAction a = gamewindows::keyAction('3', kCtrl, kAlt, !kShift, all);
    CHECK(a.action == Action::Window && a.number == 3);
    a = gamewindows::keyAction(gamewindows::kPad0 + 8, kCtrl, kAlt, !kShift, all);
    CHECK(a.action == Action::Window && a.number == 8);
    CHECK(gamewindows::keyAction('9', kCtrl, kAlt, !kShift, all).action == Action::None);
    CHECK(gamewindows::keyAction('0', kCtrl, kAlt, !kShift, all).action == Action::Panel);
    CHECK(gamewindows::keyAction(gamewindows::kPad0, kCtrl, kAlt, !kShift, all).action == Action::Panel);
}

TEST(game_windows_keys_the_games_own_are_left) {
    const WindowKeys all = WindowKeys::All;
    CHECK(gamewindows::keyAction('1', !kCtrl, kAlt, !kShift, all).action == Action::None);  // a chat macro
    CHECK(gamewindows::keyAction('1', kCtrl, !kAlt, !kShift, all).action == Action::None);  // an emotion
    CHECK(gamewindows::keyAction('1', kCtrl, kAlt, kShift, all).action == Action::None);
    CHECK(gamewindows::keyAction(0x70, kCtrl, kAlt, !kShift, all).action == Action::None);  // F1: the hotkey bar
}

// 3.0.24-beta.159 (a player: «doing @ automaticly switches client window»): AltGr is Ctrl+Alt to Windows - where the
// keyboard's layout types a character with it (the Spanish and Swiss AltGr+2 «@», the French AltGr+0) that is typing:
// no window, no panel; Ctrl+Tab as ever
TEST(game_windows_keys_altgr_typing_is_left) {
    const WindowKeys all = WindowKeys::All;
    constexpr bool kTypes = true;
    CHECK(gamewindows::keyAction('2', kCtrl, kAlt, !kShift, all, kTypes).action == Action::None);
    CHECK(gamewindows::keyAction('0', kCtrl, kAlt, !kShift, all, kTypes).action == Action::None);
    CHECK(gamewindows::keyAction(gamewindows::kTab, kCtrl, !kAlt, !kShift, all, kTypes).action == Action::Back);
    const gamewindows::KeyAction a = gamewindows::keyAction('2', kCtrl, kAlt, !kShift, all, !kTypes);
    CHECK(a.action == Action::Window && a.number == 2);  // a layout with nothing there (US): the switch
}

TEST(game_windows_keys_as_the_setting_says) {
    CHECK(gamewindows::keyAction('3', kCtrl, kAlt, !kShift, WindowKeys::Back).action == Action::None);
    CHECK(gamewindows::keyAction('0', kCtrl, kAlt, !kShift, WindowKeys::Back).action == Action::None);
    CHECK(gamewindows::keyAction(gamewindows::kTab, kCtrl, !kAlt, !kShift, WindowKeys::Back).action ==
          Action::Back);
    CHECK(gamewindows::keyAction(gamewindows::kTab, kCtrl, !kAlt, !kShift, WindowKeys::Off).action == Action::None);
    CHECK(gamewindows::keyAction('3', kCtrl, kAlt, !kShift, WindowKeys::Off).action == Action::None);
}

TEST(game_windows_the_characters_numbers_in_its_entry) {
    gamewindows::Entry e{};
    charstatus::Status s;
    s.baseLevel = 99;
    s.jobLevel = 70;
    s.hp = 3;
    s.hpMost = 10000;  // a little left: 1 %, not none
    s.sp = 40;
    s.spMost = 100;
    gamewindows::putStatus(e, &s);
    CHECK_EQ(int(e.baseLevel), 99);
    CHECK_EQ(int(e.jobLevel), 70);
    CHECK_EQ(int(e.hp), 1);
    CHECK_EQ(int(e.sp), 40);
    s.hp = 0;
    s.sp = 150;  // over its most for a moment
    gamewindows::putStatus(e, &s);
    CHECK_EQ(int(e.hp), 0);
    CHECK_EQ(int(e.sp), 100);
    s.spMost = 0;  // not had yet
    s.baseLevel = 1000;
    gamewindows::putStatus(e, &s);
    CHECK_EQ(int(e.sp), -1);
    CHECK_EQ(int(e.baseLevel), 0);
    gamewindows::putStatus(e, nullptr);  // another build of the exe: nothing known
    CHECK(e.baseLevel == 0 && e.jobLevel == 0 && e.hp == -1 && e.sp == -1);
}

// 3.0.3-beta.9: on its full screen uaRO.exe draws nothing while its window is not active (0x6ebfec, 0x6e4bdc): only
// a window that draws behind another is asked to get its picture whole
TEST(game_windows_tell_whether_they_draw_behind) {
    gamewindows::Table t{};
    t.entries[0] = entry(10, 1, 0, "Lena");
    t.entries[1] = entry(20, 2, 0, "Prist");
    t.entries[1].flags = gamewindows::kDrawsBehind;
    const auto all = gamewindows::windows(t, [](const gamewindows::Entry&) { return true; });
    CHECK(all.size() == 2 && !all[0].drawsBehind && all[1].drawsBehind);
    CHECK(all.size() == 2 && !all[0].noServer && !all[1].noServer);
}

// 3.0.29-beta.71
TEST(game_windows_tell_whether_their_server_is_gone) {
    gamewindows::Table t{};
    t.entries[0] = entry(10, 1, 0, "Lena");
    t.entries[0].flags = gamewindows::kNoServer;
    t.entries[1] = entry(20, 2, 0, "Prist");
    t.entries[1].flags = gamewindows::kDrawsBehind | gamewindows::kNoServer;
    const auto all = gamewindows::windows(t, [](const gamewindows::Entry&) { return true; });
    CHECK(all.size() == 2 && all[0].noServer && all[1].noServer);
    CHECK(all.size() == 2 && !all[0].drawsBehind && all[1].drawsBehind);
}

TEST(game_windows_a_summon_is_taken_once) {
    int32_t seen = 0;
    CHECK(!gamewindows::summoned(20, 1, 10, seen));  // another game's
    CHECK(gamewindows::summoned(10, 2, 10, seen));
    CHECK_EQ(seen, 2);
    CHECK(!gamewindows::summoned(10, 2, 10, seen));  // the same one again
    CHECK(gamewindows::summoned(10, 3, 10, seen));
}

TEST(game_windows_a_switch_waits_for_the_picture_or_its_time) {
    CHECK(!gamewindows::switchNow(4, 5, 1000, 1100));  // not ready yet
    CHECK(gamewindows::switchNow(5, 5, 1000, 1100));   // its picture whole
    CHECK(gamewindows::switchNow(4, 5, 1000, 1000 + gamewindows::kSummonWaitMs));  // waited enough
}

TEST(game_windows_leaving_full_screen) {
    gamewindows::Table t{};
    t.entries[0] = entry(10, 1, 0, "Lena");
    t.entries[1] = entry(20, 2, 0, "Prist");
    const auto all = gamewindows::windows(t, [](const gamewindows::Entry&) { return true; });
    using gamewindows::Leave;
    CHECK(gamewindows::leaving(20, "2007-05-07a kRO Sakexe", all, 10) == Leave::Stay);  // to another game window
    CHECK(gamewindows::leaving(10, "2007-05-07a kRO Sakexe", all, 10) == Leave::Stay);  // back to this one
    CHECK(gamewindows::leaving(0, "", all, 10) == Leave::Wait);                          // nothing in front yet
    CHECK(gamewindows::leaving(77, "XamlExplorerHostIslandWindow", all, 10) == Leave::Wait);  // Alt+Tab held
    CHECK(gamewindows::leaving(77, "MultitaskingViewFrame", all, 10) == Leave::Wait);
    CHECK(gamewindows::leaving(77, "Progman", all, 10) == Leave::Minimise);  // the desktop
    CHECK(gamewindows::leaving(78, "Chrome_WidgetWin_1", all, 10) == Leave::Minimise);
}

TEST(game_windows_one_window_wholly_over_another) {
    const gamewindows::Box me{100, 100, 1124, 868};
    CHECK(gamewindows::covers(gamewindows::Box{0, 0, 1920, 1080}, me));
    CHECK(gamewindows::covers(me, me));
    CHECK(!gamewindows::covers(gamewindows::Box{0, 0, 1000, 1080}, me));  // part of it seen
    CHECK(!gamewindows::covers(gamewindows::Box{}, me));
}

// 3.0.4-beta.4 (the user's idea 8): a helper window's character fallen, whispered to or hit - marked on its card in
// the main window's panel
TEST(game_windows_marks_carried_in_the_entry) {
    gamewindows::Table t{};
    t.entries[1] = entry(20, 2, 0, "Prist");
    t.entries[1].diedAt = 5001;
    t.entries[1].hitAt = 5003;
    t.entries[1].whisperAt = 5005;
    const auto all = gamewindows::windows(t, [](const gamewindows::Entry&) { return true; });
    CHECK(all.size() == 1);
    if (all.empty()) return;
    CHECK(all[0].diedAt == 5001 && all[0].hitAt == 5003 && all[0].whisperAt == 5005);
    CHECK(gamewindows::stamp(0) != 0 && gamewindows::stamp(0x100000000ull) != 0);  // 0 is "never"
}

TEST(game_windows_marks_shown_while_they_matter) {
    gamewindows::Window w;
    w.hp = 0;
    w.diedAt = 1001;
    CHECK(gamewindows::marks(w, 60000).died);  // dead and not looked at
    w.hp = 40;
    CHECK(!gamewindows::marks(w, 60000).died);  // raised again
    w.hp = -1;
    w.frontAt = 2001;  // the player went to it after
    CHECK(!gamewindows::marks(w, 60000).died);
    gamewindows::Window h;
    h.hitAt = 10001;
    CHECK(gamewindows::marks(h, 10001 + gamewindows::kHitMs - 1).hit);
    CHECK(!gamewindows::marks(h, 10001 + gamewindows::kHitMs).hit);
    gamewindows::Window s;
    s.whisperAt = 20001;
    CHECK(gamewindows::marks(s, 25000).whisper);
    CHECK(!gamewindows::marks(s, 20001 + gamewindows::kWhisperMs).whisper);  // long ago
    s.frontAt = 21001;
    CHECK(!gamewindows::marks(s, 25000).whisper);  // read
    gamewindows::Window none;
    const gamewindows::Marks m = gamewindows::marks(none, 99999);
    CHECK(!m.died && !m.hit && !m.whisper);
    gamewindows::Window wrapped;  // the 32-bit clock past its end
    wrapped.hitAt = 0xFFFFFF01u;
    CHECK(gamewindows::marks(wrapped, 0x00000100u).hit);
}
