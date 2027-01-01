// 3.0.18-beta.208 (the keyboard concept, stage 2; the owner: «а что если мы специальный режим сделаем для ходьбы на
// клавиатуре?»): the walk mode - ` (Ё) switches it, the letters stop typing, W A S D and the numpad walk, Enter opens
// the chat and sends, Esc closes it
#include "core/key_walk.hpp"
#include "core/walk_mode.hpp"
#include "test.hpp"

using namespace uagfx;
using walkmode::Act;
using walkmode::Key;

namespace {

Key down(unsigned vk, unsigned scan, bool chatEmpty = true) {
    Key k;
    k.vk = vk;
    k.scan = scan;
    k.down = true;
    k.chatEmpty = chatEmpty;
    return k;
}

Key up(unsigned vk, unsigned scan) {
    Key k = down(vk, scan);
    k.down = false;
    return k;
}

constexpr unsigned kTilde = 0xC0, kTildeScan = 0x29;

}  // namespace

TEST(walk_mode_toggle) {
    walkmode::Mode m;
    CHECK(!m.on());
    CHECK(m.key(down(kTilde, kTildeScan, false)) == Act::Pass);  // words in the chat line: ` types there
    CHECK(!m.on());
    Key ctrl = down(kTilde, kTildeScan);
    ctrl.ctrl = true;  // Ctrl+`: the effects console
    CHECK(m.key(ctrl) == Act::Pass);
    CHECK(m.key(down(kTilde, kTildeScan)) == Act::Toggle);
    CHECK(m.on() && !m.typing());
    CHECK(m.key(down(kTilde, kTildeScan, false)) == Act::Toggle);  // on: off whatever the line holds
    CHECK(!m.on());
}

TEST(walk_mode_keys_while_on) {
    walkmode::Mode m;
    m.set(true);
    CHECK(m.key(down('P', 0x19)) == Act::Swallow);  // a letter: not into the chat
    CHECK(m.key(down('0', 0x0B)) == Act::Swallow);
    CHECK(m.key(down(0xBA, 0x27)) == Act::Swallow);  // a sign (; ж)
    Key altE = down('E', 0x12);
    altE.alt = true;  // Alt+E: the game's window
    CHECK(m.key(altE) == Act::Pass);
    CHECK(m.key(down(0x70, 0x3B)) == Act::Pass);  // F1: the game's slot
    CHECK(m.key(down(0x1B, 0x01)) == Act::Pass);  // Esc: the game's (windows, the menu)
    CHECK(m.key(down(0x2D, 0x52, true)) == Act::Pass);  // Insert: sit, the game's
}

TEST(walk_mode_wasd_and_the_numpad) {
    using namespace keywalk;
    walkmode::Mode m;
    m.set(true);
    CHECK(m.key(down('W', 0x11)) == Act::Swallow);
    CHECK_EQ(int(m.dirs()), int(kUp));
    CHECK(m.key(down('D', 0x20)) == Act::Swallow);
    CHECK_EQ(int(m.dirs()), int(kUp | kRight));
    CHECK(m.key(up('W', 0x11)) == Act::Swallow);
    CHECK_EQ(int(m.dirs()), int(kRight));
    CHECK(m.key(up('D', 0x20)) == Act::Swallow);
    CHECK_EQ(int(m.dirs()), 0);
    CHECK(m.key(down(0x26, 0x48)) == Act::Swallow);  // the arrow up (the numpad's 8 has the same scan code)
    CHECK_EQ(int(m.dirs()), int(kUp));
    CHECK(m.key(up(0x26, 0x48)) == Act::Swallow);
    CHECK(m.key(down(0x69, 0x49)) == Act::Swallow);  // the numpad's 9: up and right at once
    CHECK_EQ(int(m.dirs()), int(kUp | kRight));
    CHECK(m.key(down(0x65, 0x4C)) == Act::Swallow);  // its 5: stop
    CHECK_EQ(int(m.dirs()), 0);
    Key home = down(0x24, 0x47);
    home.extended = true;  // Home's own key (the numpad's 7 without the extended bit): the game's
    CHECK(m.key(home) == Act::Pass);
    CHECK_EQ(int(m.dirs()), 0);
}

TEST(walk_mode_chat) {
    walkmode::Mode m;
    m.set(true);
    m.key(down('W', 0x11));
    CHECK(m.key(down(0x0D, 0x1C)) == Act::OpenChat);  // Enter: the chat line - the walk stops
    CHECK(m.typing());
    CHECK_EQ(int(m.dirs()), 0);
    CHECK(m.key(down('H', 0x23)) == Act::Pass);  // typing
    CHECK(m.key(down(kTilde, kTildeScan, false)) == Act::Pass);  // ` types too
    CHECK(m.key(down(0x0D, 0x1C, false)) == Act::Send);  // Enter: the game sends it, back to walking
    CHECK(!m.typing() && m.on());
    CHECK(m.key(down(0x0D, 0x1C)) == Act::OpenChat);
    CHECK(m.key(down(0x1B, 0x01, false)) == Act::CancelChat);  // Esc: the line cleared, back to walking
    CHECK(!m.typing() && m.on());
}

// 3.0.26-beta.7 (R-B3F24Y; the owner 13.12: «чат активується при вінгі або телепорті від нпц»): an NPC's or a new
// map's Enter (the chat's word) and a held Enter's repeats open no line - the mode walks on
TEST(walk_mode_enter_after_an_npc_or_held_opens_nothing) {
    walkmode::Mode m;
    m.set(true);
    Key enter = down(0x0D, 0x1C);
    enter.enterKept = true;
    CHECK(m.key(enter) == Act::Swallow);
    CHECK(!m.typing() && m.on());
    enter.enterKept = false;
    enter.repeat = true;
    CHECK(m.key(enter) == Act::Swallow);
    CHECK(!m.typing());
    enter.repeat = false;
    CHECK(m.key(enter) == Act::OpenChat);  // a press of its own: as ever
    CHECK(m.typing());
    enter.repeat = true;  // held on: the line sent (an empty one: nothing), the mode walks again - then nothing more
    CHECK(m.key(enter) == Act::Send);
    CHECK(m.key(enter) == Act::Swallow);
    CHECK(!m.typing() && m.on());
    Key words = down(0x0D, 0x1C, false);  // words left in the line: Enter opens it to them, as ever
    words.enterKept = true;
    CHECK(m.key(words) == Act::OpenChat);
}

TEST(walk_mode_set_and_lost) {
    walkmode::Mode m;
    m.set(true);
    m.key(down('A', 0x1E));
    m.lost();  // the window lost the keys
    CHECK_EQ(int(m.dirs()), 0);
    m.key(down(0x0D, 0x1C));
    m.set(false);
    CHECK(!m.on() && !m.typing());
    CHECK(m.key(down('A', 0x1E)) == Act::Pass);  // off: letters type
}

// 3.0.18-beta.209 (stage 3): the walk mode's letters for the quick actions - one key, one action
TEST(walk_mode_actions) {
    using walkmode::Do;
    walkmode::Mode m;
    m.set(true);
    const auto act = [&](unsigned vk, unsigned scan, bool shift = false) {
        Key k = down(vk, scan);
        k.shift = shift;
        return m.key(k);
    };
    CHECK(act(' ', 0x39) == Act::Action && m.action() == Do::Attack);
    CHECK(act('F', 0x21) == Act::Action && m.action() == Do::Pickup);
    CHECK(act('R', 0x13) == Act::Action && m.action() == Do::Talk);
    CHECK(act('C', 0x2E) == Act::Action && m.action() == Do::Sit);
    CHECK(act(0x09, 0x0F) == Act::Action && m.action() == Do::NextTarget);
    CHECK(act(0x09, 0x0F, true) == Act::Action && m.action() == Do::PrevTarget);
    CHECK(act('Q', 0x10) == Act::Action && m.action() == Do::CameraLeft);
    CHECK(act('E', 0x12) == Act::Action && m.action() == Do::CameraRight);
    CHECK(act('1', 0x02) == Act::Action && m.action() == Do::Slot && m.slot() == 0);
    CHECK(act('9', 0x0A) == Act::Action && m.action() == Do::Slot && m.slot() == 8);
    CHECK(act('0', 0x0B) == Act::Swallow);  // no action: just not typed
    CHECK(m.key(up(' ', 0x39)) == Act::Swallow);  // let go: nothing more
    m.key(down(0x0D, 0x1C));  // typing: the same keys type
    CHECK(act('F', 0x21) == Act::Pass);
    CHECK(act(0x09, 0x0F) == Act::Pass);  // Tab: the chat's channel while typing
}

// 3.0.18-beta.214 (R-CX44S5's log: «off (`)», then «on by the settings», «off by the settings» within 0.3 s): the
// settings' [interface] walk_mode followed when it changes - the toggle's own writes coming back are not
TEST(walk_mode_follows_the_settings_not_its_own_write) {
    walkmode::FileFollow f;
    CHECK(f.follow(true, 0));        // the start: the file's value taken
    CHECK(!f.follow(true, 16));      // no change: nothing
    f.wrote(1000);                   // ` turned it off, "0" written
    CHECK(!f.follow(true, 1016));    // the old value still read: not «on by the settings»
    CHECK(!f.follow(false, 1300));   // the own write read back: not «off by the settings» either
    CHECK(f.follow(true, 10000));    // «Налаштування» switched it later: followed
    f.wrote(20000);                  // two toggles at once: off, then on
    f.wrote(20200);
    CHECK(!f.follow(false, 20300));  // the first write's value read back between them: the mode stays
    CHECK(!f.follow(true, 20900));
    CHECK(f.follow(false, 30000));   // long after: the settings' again
}

// 3.0.18-beta.215 (R-8KPDY9): the mode's walking keys checked against Windows' state of the keys - a let go taken by
// another hook (a field of the game's took the focus) does not leave the walk on
namespace {
unsigned g_modeDown[4];
int g_modeDowns = 0;
bool modeDown(unsigned vk) {
    for (int i = 0; i < g_modeDowns; ++i)
        if (g_modeDown[i] == vk) return true;
    return false;
}
}  // namespace

TEST(walk_mode_keys_checked_against_windows) {
    using namespace keywalk;
    walkmode::Mode m;
    m.set(true);
    m.key(down('W', 0x11));
    m.key(down('D', 0x20));
    CHECK_EQ(int(m.dirs()), int(kUp | kRight));
    g_modeDown[0] = 'W';
    g_modeDowns = 1;  // D's let go never came
    CHECK(m.verify(modeDown));
    CHECK_EQ(int(m.dirs()), int(kUp));
    CHECK(!m.verify(modeDown));  // nothing more to drop
    g_modeDowns = 0;
    CHECK(m.verify(modeDown));
    CHECK_EQ(int(m.dirs()), 0);
}

TEST(walk_mode_two_keys_one_way) {
    using namespace keywalk;
    walkmode::Mode m;
    m.set(true);
    m.key(down('W', 0x11));
    Key arrowUp = down(0x26, 0x48);
    arrowUp.extended = true;
    m.key(arrowUp);
    CHECK(m.key(up('W', 0x11)) == Act::Swallow);  // W let go, the arrow still held: still up
    CHECK_EQ(int(m.dirs()), int(kUp));
    Key arrowLetGo = up(0x26, 0x48);
    arrowLetGo.extended = true;
    m.key(arrowLetGo);
    CHECK_EQ(int(m.dirs()), 0);
}

TEST(walk_mode_toggle_once_a_press) {
    walkmode::Mode m;
    CHECK(m.key(down(kTilde, kTildeScan)) == Act::Toggle);
    CHECK(m.on());
    Key held = down(kTilde, kTildeScan);
    held.repeat = true;  // its auto repeat
    CHECK(m.key(held) == Act::Swallow);
    CHECK(m.on());
    m.key(up(kTilde, kTildeScan));
    CHECK(m.key(down(kTilde, kTildeScan)) == Act::Toggle);
    CHECK(!m.on());
    CHECK(m.key(held) == Act::Swallow);  // held on while off: neither on again nor typed
    CHECK(!m.on());
}

// 3.0.26-beta.12 (the MCP check 13.12: a thing's «[Name]» put into the chat's line by Shift+click - the next letters
// walked the character, the mode's typing not open): words put into the line open its typing as Enter does
TEST(walk_mode_words_put_open_the_typing) {
    walkmode::Mode m;
    m.set(true);
    m.key(down('W', 0x11));
    CHECK(m.type());
    CHECK(m.typing());
    CHECK_EQ(int(m.dirs()), 0);                                 // the walk stops
    CHECK(m.key(down('H', 0x23, false)) == Act::Pass);          // the letters type after the name
    CHECK(m.key(down(0x0D, 0x1C, false)) == Act::Send);         // Enter: the game sends the line
    CHECK(!m.typing() && m.on());
    CHECK(m.type() && !m.type());                               // typing already: nothing more
    walkmode::Mode off;
    CHECK(!off.type() && !off.typing());                        // the mode off: the line has the keys anyway
}

// 3.0.29-beta.59 (the live check of beta.58: a click into the chat's line in the walk mode left the letters walking):
// a press into the line opens its typing as Enter does; a press back on the ground with nothing typed ends it, with
// words in it not, and never the typing Enter opened
TEST(walk_mode_a_click_into_the_line_opens_the_typing) {
    walkmode::Mode m;
    CHECK(!m.type(true) && !m.clickAway(true));  // the mode off
    m.set(true);
    CHECK(!m.clickAway(true));                   // no typing to end
    CHECK(m.type(true) && m.typing());
    CHECK(!m.clickAway(false) && m.typing());    // words in the line: it goes on
    CHECK(m.clickAway(true) && !m.typing() && m.on());
    CHECK(m.key(down(0x0D, 0x1C)) == Act::OpenChat);
    CHECK(!m.type(true));                        // a click into it while Enter's typing is on changes nothing
    CHECK(!m.clickAway(true) && m.typing());
    CHECK(m.key(down(0x1B, 0x01)) == Act::CancelChat);
    CHECK(m.type(true));
    CHECK(m.key(down(0x1B, 0x01)) == Act::CancelChat);
    CHECK(m.key(down(0x0D, 0x1C)) == Act::OpenChat);
    CHECK(!m.clickAway(true));                   // the click's typing was over: this one is Enter's
}
