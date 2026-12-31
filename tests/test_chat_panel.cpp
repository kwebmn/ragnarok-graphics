// 3.0.11-beta.41: the chat (core/chat_panel) - the game's lines into its channels, the tabs, the rows broken at words,
// its places and the mouse over them
#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <variant>
#include <vector>

#include "core/chat_panel.hpp"
#include "core/server_lines.hpp"
#include "core/game_packets.hpp"
#include "core/item_packets.hpp"
#include "core/settings/search.hpp"
#include "test.hpp"

using namespace uagfx;
using namespace uagfx::chatpanel;

namespace {

Texts texts() {
    Texts t;
    const char* tabs[6] = {"Усі", "Група", "Гільдія", "Шепіт", "Торг", "Бій"};
    for (int i = 0; i < 6; ++i) t.tabs[i] = tabs[i];
    t.from = "від {1}";
    t.to = "до {1}";
    t.send = "Enter — надіслати · Tab — канал";
    t.type = "Enter — писати · Tab — канал";
    t.newer = "\xE2\x86\x93";
    t.newOne = t.newFew = t.newMany = "{1} new \xE2\x86\x93";  // 3.0.26-beta.6
    t.ownTabs[0] = "System";
    t.ownTabs[1] = "Loot";
    t.ownTabs[2] = "News";
    t.closeTab = "Close the tab";
    const char* menu[] = {"Whisper",          "Block whispers",  "Copy the name",  "Copy the line",
                          "Invite to the party", "Add as a friend", "Copy the chosen"};
    for (int i = 0; i < 7; ++i) t.menu[i] = menu[i];  // 3.0.26-beta.7
    t.blocked = "Blocked...";
    t.unblock = "Unblock";
    t.noBlocked = "Nobody is blocked";
    t.waiting = "Wait...";
    return t;
}

std::string all(const Line& l) {
    std::string s;
    for (const Span& sp : l.spans) s += sp.text;
    return s;
}

}  // namespace

TEST(chat_lines_from_the_game) {
    const Texts t = texts();
    const Line pub = fromGame(Source::Public, "Rin : ПРОДАМ: Elunium 10 шт", 0xFFFFFF, t, 5);
    CHECK(pub.kind == Kind::Public && pub.who == "Rin" && pub.trade && pub.ms == 5);
    CHECK(pub.spans.size() == 2 && pub.spans[0].name && pub.spans[0].text == "Rin");
    CHECK(all(pub) == "Rin: ПРОДАМ: Elunium 10 шт");
    CHECK(!fromGame(Source::PublicOwn, "Sora : hi all", 0xFFFFFF, t, 0).trade);
    const Line party = fromGame(Source::Party, "Tor : Збираємося", 0xC8C8FF, t, 0);
    CHECK(party.kind == Kind::Party && party.who == "Tor" && all(party) == "[Група] Tor: Збираємося");
    CHECK(party.spans[0].rgb == kParty && party.spans[1].name);
    const Line guild = fromGame(Source::Guild, "Kael : хто на GH?", 0xFFFFFF, t, 0);
    CHECK(guild.kind == Kind::Guild && all(guild) == "[Гільдія] Kael: хто на GH?");
    const Line in = fromGame(Source::Whisper, "( From Nova ) : продаси Clip?", 0xFFFF, t, 0);
    CHECK(in.kind == Kind::Whisper && in.who == "Nova" && all(in) == "[від Nova] продаси Clip?");
    CHECK(in.spans[1].name && in.spans[1].text == "Nova");
    const Line out = fromGame(Source::WhisperResult, "( To Nova ) : так", 0xFFFF, t, 0);
    CHECK(out.kind == Kind::Whisper && out.who == "Nova" && all(out) == "[до Nova] так");
    const Line gone = fromGame(Source::WhisperResult, "Nova is not online", 0xFFFF, t, 0);
    CHECK(gone.kind == Kind::Whisper && gone.who.empty() && gone.spans[0].rgb == 0xFFFF00);
    const Line ann = fromGame(Source::Announce, "Server restart in 5 minutes", 0xFFFF, t, 0);
    CHECK(ann.kind == Kind::Announce && ann.spans[0].rgb == 0xFFFF00 && ann.spans[0].bold);
    const Line sys = fromGame(Source::Other, "You got 10 zeny", 0xFF00, t, 0);
    CHECK(sys.kind == Kind::System && sys.spans[0].rgb == 0x00FF00);
    CHECK(gameRgb(0x9BCD9B) == 0x9BCD9B && gameRgb(0xFF) == 0xFF0000);
    CHECK(tradeLike("S> Clip 400k") && tradeLike("куплю Elu") && tradeLike("Обмін"));
    CHECK(!tradeLike("привіт усім"));
    CHECK(grouped(6140) == "6 140" && grouped(1288) == "1 288" && grouped(12) == "12");
    CHECK(grouped(1000000) == "1 000 000");
}

TEST(chat_tabs_show_their_lines) {
    const Texts t = texts();
    Line battle;
    battle.kind = Kind::Battle;
    Line loot;
    loot.kind = Kind::Loot;
    const Line trade = fromGame(Source::Public, "Rin : WTB Clip", 0xFFFFFF, t, 0);
    const Line party = fromGame(Source::Party, "Tor : go", 0xFFFFFF, t, 0);
    CHECK(!shows(Tab::All, battle) && shows(Tab::All, loot) && shows(Tab::All, trade) && shows(Tab::All, party));
    CHECK(shows(Tab::Battle, battle) && shows(Tab::Battle, loot) && !shows(Tab::Battle, party));
    CHECK(shows(Tab::Trade, trade) && !shows(Tab::Trade, party) && shows(Tab::Party, party));
    CHECK(unreadOn(party) == 1 && unreadOn(trade) == -1 && unreadOn(battle) == -1);
}

TEST(chat_search_matches_words_and_speaker) {  // 3.0.11-beta.284 (the owner's feature 17)
    chatpanel::Line l;
    l.who = "Ольга";
    l.spans.push_back(chatpanel::Span{"Продам Poring Card", chatpanel::kText});
    CHECK(chatpanel::matches(l, ""));
    CHECK(chatpanel::matches(l, settings::foldCase("poring")));
    CHECK(chatpanel::matches(l, settings::foldCase("ПРОДАМ")));
    CHECK(chatpanel::matches(l, settings::foldCase("ольга")));
    CHECK(!chatpanel::matches(l, settings::foldCase("куплю")));
}

// 3.0.12-beta.3 (players' screenshots): the server's MVP lines glued - spaced; «Not Enough SP» in the player's
// language; a player's own words never touched
TEST(chat_tidies_the_server_mvp_lines_and_no_sp) {
    Texts t = texts();
    t.noSp = "Недостатньо SP";
    const auto text = [](const Line& l) {
        std::string s;
        for (const Span& p : l.spans) s += p.text;
        return s;
    };
    CHECK(text(fromGame(Source::Other, "Congratulations! You are the MVP! Your reward EXP Points are29587acquired!",
                        0xFFFF, t, 0)) ==
          "Congratulations! You are the MVP! Your reward EXP Points are 29587 acquired!");
    CHECK(text(fromGame(Source::Other, "Congratulations! You are the MVP! Your reward item isBlue Potion", 0xFFFF, t,
                        0)) == "Congratulations! You are the MVP! Your reward item is Blue Potion");
    CHECK(text(fromGame(Source::Other, "Not Enough SP", 0x0000FF, t, 0)) == "Недостатньо SP");
    const Line spaced = fromGame(Source::Other, "Your reward EXP Points are 5 acquired!", 0, t, 0);
    CHECK(text(spaced) == "Your reward EXP Points are 5 acquired!");
    CHECK(text(fromGame(Source::Public, "Rin : Your reward item isX", 0xFFFFFF, t, 0)).find("isX") !=
          std::string::npos);
}

// 3.0.13-beta.3 (the owner's pick 24 of «50 идей»): the chat's colours - the party's, the guild's, one's own and the
// others' words; a GM's (the game's own colour) kept
TEST(chat_lines_in_the_players_colours) {
    Texts t = texts();
    t.party = chatColour("orange", kParty);
    t.guild = chatColour("violet", kGuild);
    t.own = chatColour("yellow", 0);
    t.others = chatColour("white", 0);
    CHECK(chatColour("default", kParty) == kParty && chatColour("nonsense", 7) == 7);
    CHECK(fromGame(Source::Party, "Tor : hi", 0xFFFFFF, t, 0).spans[0].rgb == 0xFFB067);
    CHECK(fromGame(Source::Guild, "Kael : hi", 0xFFFFFF, t, 0).spans[0].rgb == 0xC3A6FF);
    CHECK(fromGame(Source::PublicOwn, "Me : hi", 0xFFFFFF, t, 0).spans[1].rgb == 0xF3E27A);
    CHECK(fromGame(Source::Public, "Rin : hi", 0xFFFFFF, t, 0).spans[1].rgb == 0xFFFFFF);
    CHECK(fromGame(Source::Public, "GM : hi", 0x00FFFF, t, 0).spans[1].rgb != 0xFFFFFF);  // a GM's own colour
    const Texts plain = texts();
    CHECK(fromGame(Source::Public, "Rin : hi", 0xFFFFFF, plain, 0).spans[1].rgb == kText);
}

// 3.0.13-beta.3 (the owner's pick 28 of «50 идей»): [interface] chat_log - a line with its time, the fight's skipped
TEST(chat_log_line_with_its_time) {
    const Texts t = texts();
    const Line party = fromGame(Source::Party, "Tor : hi\nall", 0xFFFFFF, t, 0);
    const std::string l = logLine(party, 9, 5, 7);
    CHECK(l.rfind("[09:05:07] ", 0) == 0 && l.find("Tor") != std::string::npos);
    CHECK(l.find('\n') == l.size() - 1 && l.find("hi all") != std::string::npos);
    Line fight;
    fight.kind = Kind::Battle;
    fight.spans = {Span{"Poring -12", kText, false, false}};
    CHECK(logLine(fight, 1, 2, 3).empty());
}

// 3.0.13-beta.12 (the owner's pick 21 of «50 идей»): a line past the server's 70 sent as pieces cut between words,
// none longer than the piece, none starting with a space; one long word cut where it must
TEST(chat_long_line_cut_between_words) {
    std::string text;
    for (int i = 0; i < 30; ++i) text += "word" + std::to_string(i) + " ";
    const std::vector<std::string> p = pieces(text, kChatPiece);
    CHECK(p.size() >= 3);
    std::string joined;
    for (const std::string& s : p) {
        CHECK(!s.empty() && s.size() <= kChatPiece && s.front() != ' ' && s.back() != ' ');
        joined += s + " ";
    }
    CHECK(joined == text);  // nothing lost, the spaces between the pieces the ones cut at
    CHECK(pieces("short", kChatPiece).size() == 1);
    const std::vector<std::string> word = pieces(std::string(150, 'x'), kChatPiece);
    CHECK(word.size() == 3 && word[0].size() == kChatPiece && word[2].size() == 150 - 2 * kChatPiece);
}


// 3.0.18-beta.170 (R-CD8KCP: the chat's frame grew from 0.13 to 1.33 ms in three minutes of hunting - each kill,
// pick-up or experience line wrapped all its up to 200 lines again, every word measured): a line's rows kept while it
// stays the same - its number, its spans' count, its repeats - and the width, the size and the look do too
TEST(chat_panel_wrap_cache_measures_only_new_or_changed_lines) {
    int calls = 0;
    const Measure m = [&](const std::string& s, float px, bool) {
        ++calls;
        return float(s.size()) * px * 0.5f;
    };
    Line a, b;
    a.serial = 1;
    a.spans = {Span{"Poring dropped Jellopy ", kText, false, false}};
    b.serial = 2;
    b.spans = {Span{"Base EXP +12", kText, true, false}};
    const std::vector<const Line*> both = {&a, &b};
    WrapCache cache;
    const std::vector<Row> first = cache.wrap(both, 120, 10, m, 1);
    CHECK(first.size() == wrap(both, 120, 10, m).size());  // the same rows as the whole wrap
    const int afterFirst = calls;
    const std::vector<Row> again = cache.wrap(both, 120, 10, m, 1);
    CHECK_EQ(calls, afterFirst);  // nothing measured again
    CHECK(again.size() == first.size());
    b.spans.push_back(Span{" · Job EXP +4", kText, true, false});  // the kill's line got its experience
    calls = 0;
    cache.wrap(both, 120, 10, m, 1);
    CHECK(calls > 0);
    const int changedOnly = calls;
    calls = 0;
    wrap(std::vector<const Line*>{&b}, 120, 10, m);
    CHECK_EQ(changedOnly, calls);  // the changed line alone measured
    calls = 0;
    cache.wrap(both, 200, 10, m, 1);  // another width: all again
    CHECK(calls > 0);
    calls = 0;
    cache.wrap(both, 200, 10, m, 2);  // another look (the words' sizes may differ): all again
    CHECK(calls > 0);
}

TEST(chat_panel_wrap_cache_keeps_each_piece_on_its_line_of_the_list) {
    const Measure m = [](const std::string& s, float px, bool) { return float(s.size()) * px * 0.5f; };
    Line a, b, c;
    a.serial = 1;
    a.spans = {Span{"one", kText, false, false}};
    b.serial = 2;
    b.spans = {Span{"two", kText, false, false}};
    c.serial = 3;
    c.spans = {Span{"three", kText, false, false}};
    WrapCache cache;
    cache.wrap({&a, &b, &c}, 200, 10, m, 1);
    const std::vector<Row> rows = cache.wrap({&b, &c}, 200, 10, m, 1);  // a filtered out: b first now
    CHECK(rows.size() == 2);
    CHECK(rows[0][0].text == "two" && rows[0][0].line == 0);
    CHECK(rows[1][0].text == "three" && rows[1][0].line == 1);
    Line d;  // no number (0): never kept, always wrapped
    d.spans = {Span{"four", kText, false, false}};
    const std::vector<Row> withD = cache.wrap({&d}, 200, 10, m, 1);
    CHECK(withD.size() == 1 && withD[0][0].text == "four" && withD[0][0].line == 0);
}

// 3.0.18-beta.245 («Довідник» › chat links): «[Name]» in a line - a thing's or a monster's name the reference knows
// becomes its link (the brackets kept), the rest of the words as they were
TEST(chat_panel_bracketed_names_link_to_the_reference) {
    const auto resolve = [](const std::string& name) -> std::pair<int, int> {
        if (name == "Poring Card") return {4001, 0};
        if (name == "Poring") return {0, 1002};
        return {0, 0};
    };
    std::vector<chatpanel::Span> in{chatpanel::Span{"Ann: ", chatpanel::kText, true, true},
                                    chatpanel::Span{"WTS [Poring Card] 1kk, kill [Poring] [Nobody] [oops", 0xFFFFFF}};
    const std::vector<chatpanel::Span> out = chatpanel::bracketLinks(in, resolve);
    CHECK_EQ(out.size(), size_t(6));
    if (out.size() != 6) return;
    CHECK(out[0].name && out[0].text == "Ann: ");  // the speaker's span untouched
    CHECK(out[1].text == "WTS " && out[1].item == 0 && out[1].rgb == 0xFFFFFF);
    CHECK(out[2].text == "[Poring Card]" && out[2].item == 4001 && out[2].mob == 0);
    CHECK(out[3].text == " 1kk, kill ");
    CHECK(out[4].text == "[Poring]" && out[4].mob == 1002);
    CHECK(out[5].text == " [Nobody] [oops" && out[5].item == 0 && out[5].mob == 0);
    const std::vector<chatpanel::Span> none = chatpanel::bracketLinks({chatpanel::Span{"no names here", 1}}, resolve);
    CHECK(none.size() == 1 && none[0].text == "no names here");
}

// 3.0.22-beta.48 (the owner 21.11: «хочу нажать на чат и стрелкой вверх мотать историю, а оно не дает»): the history
// by the keys - ↑ ↓ a row, PgUp PgDn a page, End back to the newest; within 0 (the newest) .. most
TEST(chat_panel_keys_scroll_the_history) {
    using cp = uagfx::chatpanel::ScrollKey;
    CHECK_EQ(uagfx::chatpanel::scrollBy(0, 30, 7, cp::Up), 1);
    CHECK_EQ(uagfx::chatpanel::scrollBy(1, 30, 7, cp::Down), 0);
    CHECK_EQ(uagfx::chatpanel::scrollBy(0, 30, 7, cp::Down), 0);  // the newest already
    CHECK_EQ(uagfx::chatpanel::scrollBy(2, 30, 7, cp::PageUp), 8);  // a page: its rows less one
    CHECK_EQ(uagfx::chatpanel::scrollBy(28, 30, 7, cp::PageUp), 30);  // no further than the oldest
    CHECK_EQ(uagfx::chatpanel::scrollBy(20, 30, 7, cp::End), 0);
    CHECK_EQ(uagfx::chatpanel::scrollBy(5, 0, 7, cp::Up), 0);  // all of it in sight: nothing to scroll
}

// 3.0.22-beta.48 (the owner: «одна высота пускай будет свернутый чат максимально»): F10 round 7, 12, 4 and 1 row
TEST(chat_panel_f10_heights_end_folded) {
    CHECK_EQ(uagfx::chatpanel::kHeightCount, 4);
    CHECK_EQ(uagfx::chatpanel::kHeights[3], 1);
    CHECK_EQ(uagfx::chatpanel::kFoldedHeight, 3);
}

// 3.0.23-beta.14 (the owner: «чат работал когда нажимаешь на строку в чате а не когда просто в игре нажимаешь кнопки
// ходьбы туда сюда, получается что чат забирает эти кнопки»): the chat takes the walking keys only once it is taken
// up - a click on it, Enter on an empty line, a letter typed; Enter that sends, Enter on an empty line again, Esc and a
// click away let it go
TEST(chat_panel_taken_up_by_a_click_enter_or_a_letter) {
    using E = chatpanel::EngageEvent;
    namespace cp = chatpanel;
    CHECK(!cp::engagedAfter(false, E::ClickAway, true));
    CHECK(cp::engagedAfter(false, E::ClickOnChat, true));
    CHECK(cp::engagedAfter(false, E::Enter, true));     // Enter on an empty line: to type
    CHECK(!cp::engagedAfter(true, E::Enter, true));     // again: let go
    CHECK(!cp::engagedAfter(true, E::Enter, false));    // sends: let go
    CHECK(!cp::engagedAfter(false, E::Enter, false));
    CHECK(cp::engagedAfter(false, E::Letter, true));
    CHECK(!cp::engagedAfter(true, E::Escape, false));
    CHECK(!cp::engagedAfter(true, E::ClickAway, false));
    // 3.0.26-beta.7: a new map (a wing, an NPC's teleport) lets it go - unless words wait in its line
    CHECK(!cp::engagedAfter(true, E::NewMap, true));
    CHECK(cp::engagedAfter(true, E::NewMap, false));
    CHECK(!cp::engagedAfter(false, E::NewMap, false));
    CHECK(cp::arrowsToChat(true, true));
    CHECK(!cp::arrowsToChat(false, true));   // the game's field has the keys, the chat not taken up: walking
    CHECK(!cp::arrowsToChat(true, false));
}

// 3.0.27-beta.53 (R-XMMV74's cause here too): the server says these in the player's language since 02.12 (the very
// lines of uAthena's db/lang_*.txt) - each short in the interface's words, whatever language it came in
TEST(chat_panel_the_servers_lines_in_every_language) {
    chatpanel::Texts t;
    t.autoloot = "Loot to {1}", t.autolootOff = "Loot off", t.expOn = "Exp on", t.expOff = "Exp off";
    t.zenyOn = "Zeny on", t.zenyOff = "Zeny off";
    const char* const said[][6] = {
        {"Autolooting items with drop rates of 12.50% and below.", "Autoloot is now off.", "Gained exp is now shown",
         "Gained exp will not be shown.", "Gained zeny is now shown", "Gained zeny will not be shown."},
        {"Автопідбір предметів із шансом дропу 12.50% і нижче.", "Автопідбір тепер вимкнено.",
         "Отриманий досвід тепер показується", "Отриманий досвід не показуватиметься.",
         "Отримані zeny тепер показуються", "Отримані zeny не показуватимуться."},
        {"Автоподбор предметов с шансом дропа 12.50% и ниже.", "Автоподбор теперь выключен.",
         "Полученный опыт теперь показывается", "Полученный опыт не будет показываться.",
         "Полученные zeny теперь показываются", "Полученные zeny не будут показываться."},
        {"Autoloot item dengan drop rate 12.50% ke bawah.", "Autoloot sekarang nonaktif.",
         "Exp yang didapat sekarang ditampilkan", "Exp yang didapat tidak akan ditampilkan.",
         "Zeny yang didapat sekarang ditampilkan", "Zeny yang didapat tidak akan ditampilkan."}};
    const char* const shown[6] = {"Loot to 12.50%", "Loot off", "Exp on", "Exp off", "Zeny on", "Zeny off"};
    for (const auto& lines : said)
        for (int k = 0; k < 6; ++k) {
            chatpanel::Line l;
            CHECK(chatpanel::shortSystem(lines[k], t, l));
            CHECK(l.kind == chatpanel::Kind::System && l.spans.size() == 1 && l.spans[0].text == shown[k]);
            CHECK_EQ(int(serverlines::read(lines[k])), k + 1);
        }
    chatpanel::Line as;
    CHECK(!chatpanel::shortSystem("Отриманий предмет показується", t, as));
    CHECK(!chatpanel::shortSystem("Автопідбір предметів із шансом дропу і нижче.", t, as));  // no rate
    CHECK(serverlines::read("") == serverlines::Line::None);
}

// 3.0.24-beta.32 (the party's invite by name): the server's «Character '%s' is not online.» in the player's words
TEST(chat_panel_not_online_in_the_players_words) {
    chatpanel::Texts t;
    t.notOnline = "{1} is away";
    chatpanel::Line l;
    CHECK(chatpanel::shortSystem("Character 'Big Mike' is not online.", t, l));
    CHECK(l.kind == chatpanel::Kind::System && l.spans.size() == 1 && l.spans[0].text == "Big Mike is away");
    chatpanel::Line as;
    CHECK(!chatpanel::shortSystem("Character '' is not online.", t, as));
    chatpanel::Texts none;
    CHECK(!chatpanel::shortSystem("Character 'Big Mike' is not online.", none, as));
}

// 3.0.24-beta.46 (the owner: «чтобы чат хранил историю и кнопки верх вниз в окне чата работали. в строке», «как в
// оригинале»): the lines sent from the chat's line this game, as typed («/p …» too) - ↑ the older, ↓ back, past the
// newest the words being typed again; kept until the game closes
TEST(chat_panel_line_history_walks_as_the_originals_line) {
    LineHistory h;
    std::string out = "unchanged";
    CHECK(!h.step(true, "", out));  // nothing sent yet
    h.sent("/where");
    h.sent("/p hello");
    h.sent("");          // an empty line: not kept
    h.sent("/p hello");  // the newest again: not twice
    CHECK(h.step(true, "dra", out) && out == "/p hello");  // ↑: the newest, the draft «dra» kept
    CHECK(h.step(true, out, out) && out == "/where");
    CHECK(!h.step(true, out, out) && out == "/where");    // the oldest: stays
    CHECK(h.step(false, out, out) && out == "/p hello");  // ↓: newer
    CHECK(h.step(false, out, out) && out == "dra");       // past the newest: the draft back
    CHECK(!h.step(false, out, out) && out == "dra");      // the line itself: nothing below
}

TEST(chat_panel_line_history_a_letter_typed_starts_again_from_the_newest) {
    LineHistory h;
    h.sent("one");
    h.sent("two");
    std::string out;
    CHECK(h.step(true, "", out) && out == "two");
    CHECK(h.step(true, out, out) && out == "one");
    h.typed();  // «one» edited: the walk starts again, the edited words the draft
    CHECK(h.step(true, "one!", out) && out == "two");
    CHECK(h.step(false, out, out) && out == "one!");
    for (int i = 0; i < int(kHistoryLines) + 10; ++i) h.sent("line " + std::to_string(i));
    CHECK_EQ(h.size(), kHistoryLines);  // the oldest go
}

// 3.0.24-beta.47 (the laptop: «Група» chosen with no party - «hi» went to everyone near): the game sends its party or
// guild mode as near words when the character has none - Tab skips the channels it has not; such a line is not sent
TEST(chat_panel_party_and_guild_channels_only_with_one) {
    CHECK_EQ(nextChannel(0, true, true), 1);   // near -> the party
    CHECK_EQ(nextChannel(1, true, true), 2);   // -> the guild
    CHECK_EQ(nextChannel(2, true, true), 3);   // -> the whisper's name
    CHECK_EQ(nextChannel(0, false, true), 2);  // no party: near -> the guild
    CHECK_EQ(nextChannel(0, false, false), 3);  // neither: near -> the whisper's name
    CHECK_EQ(nextChannel(0, true, false), 1);
    CHECK_EQ(nextChannel(1, true, false), 3);  // the party, no guild -> the whisper's name
    CHECK(canSend(0, false, false));            // near always
    CHECK(!canSend(1, false, true) && canSend(1, true, false));
    CHECK(!canSend(2, true, false) && canSend(2, false, true));
}

// 3.0.24-beta.55 (the audit 28.11, CH3: «146, 90×2» - the repeat glued to the words): the repeat a pill of its own -
// «×2» apart from the words by a gap, wider than its letters by its padding; never merged into the words before it
TEST(chat_panel_repeat_is_a_pill_apart) {
    const Measure m = [](const std::string& s, float px, bool) { return float(s.size()) * px * 0.5f; };
    Line l;
    l.spans = {Span{"146, 90", kText, false, false}};
    l.repeat = 2;
    const std::vector<Row> rows = wrap({&l}, 400, 12, m);
    CHECK(rows.size() == 1);
    if (rows.size() != 1 || rows[0].size() < 2) return;
    const Piece& words = rows[0][rows[0].size() - 2];
    const Piece& pill = rows[0].back();
    CHECK(pill.pill && pill.text == "\xC3\x97" "2");
    CHECK(pill.x >= words.x + words.w + 0.3f * 12);  // a gap
    CHECK(pill.w >= std::ceil(m(pill.text, 12, true)) + 0.5f * 12);  // its padding
    CHECK(!words.pill && words.text == "146, 90");
}

// 3.0.24-beta.55: the pill's ground in the view - a box round its letters on its row, its words in its middle
TEST(chat_panel_view_has_the_pills_ground) {
    const Measure m = [](const std::string& s, float px, bool) { return float(s.size()) * px * 0.5f; };
    Line l;
    l.spans = {Span{"146, 90", kText, false, false}};
    l.repeat = 3;
    Show sh;
    Input in;
    const Texts t = texts();
    const Layout L = layout(0, 600, 1.0f, 6, false, sh, in, t, m);
    const std::vector<Row> rows = wrap({&l}, L.lines.w, L.px, m);
    const View v = view(L, rows, in, sh, t, m);
    CHECK_EQ(v.pills.size(), size_t(1));
    if (v.pills.size() != 1 || rows.empty()) return;
    const Piece& p = rows[0].back();
    CHECK(std::abs(v.pills[0].x - (L.lines.x + p.x)) < 0.5f && std::abs(v.pills[0].w - p.w) < 0.5f);
    CHECK(v.pills[0].h > 0 && v.pills[0].h < L.rowH);
}

// 3.0.24-beta.67 (the full check 29.11: «The deal has been canceled.» in the game's pure red on the chat's dark ground,
// 2.39:1; the owner: «реши»): a colour of the game's that reads worse than the chat's own red (kRed, 3.8:1) on that
// ground lifted toward white, its hue kept; a colour that reads well left as the game gave it
TEST(chat_panel_game_colours_readable_on_its_ground) {
    using namespace uagfx::chatpanel;
    const uint32_t red = readable(0xFF0000);
    CHECK(contrastOnGround(0xFF0000) < 3.0);
    CHECK(contrastOnGround(red) >= 3.8);
    CHECK((red >> 16 & 0xFF) == 0xFF && (red >> 8 & 0xFF) == (red & 0xFF) && (red & 0xFF) < 0xA0);  // still red
    CHECK(readable(0x9BCD9B) == 0x9BCD9B);  // reads well: as the game's
    CHECK(readable(0xFFFFFF) == 0xFFFFFF);
    const Texts t;
    const Line sys = fromGame(Source::Other, "The deal has been canceled.", 0x0000FF, t, 0);
    CHECK(!sys.spans.empty() && sys.spans[0].rgb == red);
}

// 3.0.25-beta.9 (the desktop check 9.12, ui: «×5» #9aa3b5 on #5a5c5f, 2.64:1): the repeat's muted letters read on their
// pill as the chat's own colours on its ground (3.8:1, kRed's)
TEST(chat_panel_repeat_pill_reads) {
    using namespace uagfx::chatpanel;
    uint32_t pill = 0;  // the pill's ground over the chat's
    for (int shift = 0; shift < 24; shift += 8) {
        const float under = float((kGround >> shift) & 255), over = float((kPillRgb >> shift) & 255);
        pill |= uint32_t(std::lround(under + (over - under) * kPillAlpha)) << shift;
    }
    CHECK(contrastOn(kMuted, pill) >= 3.8);
    CHECK(contrastOn(kMuted, kGround) == contrastOnGround(kMuted));
}

// 3.0.26-beta.2 (the testers' doc 13.12: «в чаті гі общаємось, а вкладка ГІ пуста, тіки в Усі»): a line's source by
// where its push returns to in uaRO.exe - the guild's words (0x017f) are pushed by the game's packets' loop itself
// (its case 0x17f: the call at 0x57BD03, colour 0xB4FFB4), not by FUN_00596640 (0x01c2, a voucher's time left)
TEST(chat_source_of_the_guilds_words_is_the_packets_loops_own_push) {
    CHECK(sourceOf(0x57BD08) == Source::Guild);
    CHECK(sourceOf(0x596715) == Source::Other);  // 0x01c2's line (the call at 0x596710): the game's own
    CHECK(sourceOf(0x579C7C) == Source::PublicOwn);
    CHECK(sourceOf(0x57E79D) == Source::Public);  // 0x008d's two calls: 0x57E798, 0x57E84A
    CHECK(sourceOf(0x57E84F) == Source::Public);
    CHECK(sourceOf(0x588D48) == Source::Party);  // 0x0109's (0x588D43)
    CHECK(sourceOf(0x57FC10) == Source::Whisper);
    CHECK(sourceOf(0x580400) == Source::WhisperResult);
    CHECK(sourceOf(0x57F500) == Source::Announce);  // 0x009a's
    CHECK(sourceOf(0x596800) == Source::Announce);  // 0x01c3's
    CHECK(sourceOf(0x57BC90) == Source::Other);  // another of the loop's own lines (the call at 0x57BC8B)
}

// 3.0.26-beta.3 (the chat page 13.12, R4: «Tongue×1», «…переможено» glued to the name on the players' screenshots): a
// piece's leading space is drawn - its words start that much to the right (RmlUi drops a box's leading space)
TEST(chat_words_keep_leading_space) {
    const Texts t = texts();
    const Measure m = [](const std::string& s, float px, bool) { return float(s.size()) * px * 0.5f; };
    Line l;
    l.kind = Kind::Loot;
    l.spans.push_back(Span{"Tongue", kText, true, false});
    l.spans.push_back(Span{" \xC3\x97" "1", kMuted, false, false});
    Show sh;
    Input in;
    const Layout L = layout(0, 600, 1.0f, 6, false, sh, in, t, m);
    const std::vector<Row> rows = wrap(std::vector<const Line*>{&l}, L.lines.w, L.px, m);
    CHECK(rows.size() == 1 && rows[0].size() == 2);
    const std::vector<Words> ws = words(L, rows, in, sh, t, m);
    bool found = false;
    for (const Words& w : ws)
        if (w.text == "\xC3\x97" "1") {
            found = true;
            CHECK(std::abs(w.box.x - (L.lines.x + rows[0][1].x + m(" ", L.px, false))) < 0.01f);
        }
    CHECK(found);
}

// 3.0.26-beta.3 (a player's chat past the screen's left edge: the game 960x540, the interface at 200 %): never wider
// than the screen less its margins
TEST(chat_fit_width_small_screen) {
    CHECK_EQ(fitWidth(520, 2.0f, 960), 460);
    CHECK_EQ(fitWidth(520, 1.0f, 1920), 520);
    CHECK_EQ(fitWidth(900, 1.0f, 640), 620);
    const Texts t = texts();
    const Measure m = [](const std::string& s, float px, bool) { return float(s.size()) * px * 0.5f; };
    Show sh;
    Input in;
    const Layout L = layout(0, 600, 2.0f, 6, false, sh, in, t, m, 300);  // below the corner's least: kept
    CHECK_EQ(L.w, 600);
}

// 3.0.26-beta.3 (way B, stage 2): the own line's caret shows while it has the keys (empty too); its chosen words a box;
// the counter at the field's right
TEST(chat_view_selection_box) {
    const Texts t = texts();
    const Measure m = [](const std::string& s, float px, bool) { return float(s.size()) * px * 0.5f; };
    Show sh;
    Input in;
    in.own = true;
    in.typing = true;
    in.caretOn = true;
    Layout L = layout(0, 600, 1.0f, 6, false, sh, in, t, m);
    View v = view(L, {}, in, sh, t, m);
    CHECK(v.caret.w > 0 && std::abs(v.caret.x - L.field.x) < 0.01f);  // empty: the caret at its start
    in.text = "helloworld";
    in.caret = 10;
    in.anchor = 5;
    in.counter = "10 / 70";
    L = layout(0, 600, 1.0f, 6, false, sh, in, t, m);
    v = view(L, {}, in, sh, t, m);
    const float px = 12;
    CHECK(std::abs(v.chosen.x - (L.field.x + m("hello", px, false))) < 0.01f);
    CHECK(std::abs(v.chosen.w - m("world", px, false)) < 0.01f);
    CHECK(L.counter.w > 0 && L.field.x + L.field.w <= L.counter.x);
    bool counted = false;
    for (const Words& w : words(L, {}, in, sh, t, m)) counted = counted || w.text == "10 / 70";
    CHECK(counted);
    in.typing = false;  // no keys: no caret, no box
    v = view(L, {}, in, sh, t, m);
    CHECK(v.caret.w == 0 && v.chosen.w == 0);
}

// 3.0.26-beta.3: a press in the own line puts the caret between the letters nearest to it
TEST(chat_field_byte_at_press) {
    const Texts t = texts();
    const Measure m = [](const std::string& s, float px, bool) { return float(s.size()) * px * 0.5f; };
    Show sh;
    Input in;
    in.own = true;
    in.typing = true;
    in.text = "abcdef";
    in.caret = 6;
    const Layout L = layout(0, 600, 1.0f, 6, false, sh, in, t, m);
    CHECK_EQ(fieldByteAt(L, in, m, L.field.x - 20), size_t(0));
    CHECK_EQ(fieldByteAt(L, in, m, L.field.x + 6 * 2.4f), size_t(2));   // nearer to 2 letters than to 3
    CHECK_EQ(fieldByteAt(L, in, m, L.field.x + 6 * 2.6f), size_t(3));
    CHECK_EQ(fieldByteAt(L, in, m, L.field.x + 500), size_t(6));
    in.text = "жук";  // never half a letter
    in.caret = 6;
    const size_t at = fieldByteAt(L, in, m, L.field.x + 6 * 2.9f);
    CHECK(at == 2 || at == 4);
}

// 3.0.26-beta.4 (the chat's way B, stage 3): in «Усі» an event is one dim row, cut with «…»; in «Події» whole
TEST(chat_events_one_row_in_all) {
    const Measure m = [](const std::string& s, float px, bool) { return float(s.size()) * px * 0.5f; };
    Line loot;
    loot.kind = Kind::Loot;
    loot.serial = 1;
    loot.spans.push_back(Span{"Picked: a very long thing name that goes on and on past one row", kText, false, false});
    Line said;
    said.kind = Kind::Public;
    said.serial = 2;
    said.spans.push_back(Span{"Ann: and this one is a player's long words over two rows too", kText, false, false});
    const std::vector<const Line*> lines = {&loot, &said};
    const std::vector<Row> whole = wrap(lines, 120, 10, m);
    size_t lootRows = 0;
    for (const Row& r : whole) lootRows += !r.empty() && r.front().line == 0;
    CHECK(lootRows > 1);
    const std::vector<Row> one = eventsOneRow(whole, lines, 120, 10, m);
    size_t lootNow = 0, saidNow = 0, saidBefore = 0;
    for (const Row& r : whole) saidBefore += !r.empty() && r.front().line == 1;
    for (const Row& r : one) {
        if (r.empty()) continue;
        if (r.front().line == 0) {
            ++lootNow;
            CHECK(r.back().text.size() >= 3 && r.back().text.compare(r.back().text.size() - 3, 3, "\xE2\x80\xA6") == 0);
            for (const Piece& p : r) CHECK_EQ(p.rgb, kFaint);
            CHECK(r.back().x + r.back().w <= 120 + 1);
        }
        saidNow += r.front().line == 1;
    }
    CHECK_EQ(lootNow, size_t(1));
    CHECK_EQ(saidNow, saidBefore);  // the players' words untouched
}

// 3.0.26-beta.4: «Події» - the battle, the loot and the game's short lines (merged ones too)
TEST(chat_events_tab_shows_events) {
    Line l;
    l.kind = Kind::System;
    CHECK(!shows(Tab::Battle, l));
    l.event = true;
    CHECK(shows(Tab::Battle, l));
    CHECK(shows(Tab::All, l));
    l.kind = Kind::Loot;
    l.event = false;
    CHECK(shows(Tab::Battle, l));
}

// 3.0.26-beta.4 (a regression of 3.0.26-beta.2: the server tells the character its own lines by the guild's packet
// 0x017f - uAthena's clif_disp_onlyself: the experience, the welcome, the scripts' dispbottom): only «Name : words»
// is the guild's
TEST(chat_guild_self_message_is_system) {
    Texts t = texts();
    t.expGained = "Exp: {1} / {2}";
    const Line e = fromGame(Source::Guild, "Experience Gained Base:12 (0.10%) Job:8 (0.20%)", 0xB4FFB4, t, 1);
    CHECK(e.kind == Kind::Loot);
    const Line w = fromGame(Source::Guild, "Welcome to the server, have fun", 0xB4FFB4, t, 1);
    CHECK(w.kind == Kind::System);
    CHECK(all(w).find("[") == std::string::npos);
    const Line g = fromGame(Source::Guild, "Ann : hi guild", 0xB4FFB4, t, 1);
    CHECK(g.kind == Kind::Guild);
    CHECK_EQ(g.who, std::string("Ann"));
}

namespace {
bool insideOf(const panel::Box& a, const panel::Box& b) {
    return a.w > 0 && a.h > 0 && a.x >= b.x - 0.01f && a.y >= b.y - 0.01f && a.x + a.w <= b.x + b.w + 0.01f &&
           a.y + a.h <= b.y + b.h + 0.01f;
}
panel::Box middleOf(const panel::Box& b) { return panel::Box{b.x + b.w / 2, b.y + b.h / 2, 0, 0}; }
}  // namespace

// 3.0.26-beta.5 (the chat's way B, stage 4 - «Класичний», the owner 13.12: «Б»): the original's strip - the input a
// white line across its whole width at its bottom: the whisper's name, the channel's chip, the words, the counter,
// two round buttons; ▲ ▼ right of the rows
TEST(chat_classic_layout_parts_inside) {
    const Texts t = texts();
    const Measure m = [](const std::string& s, float px, bool) { return float(s.size()) * px * 0.5f; };
    Show sh;
    sh.look = Look::Classic;
    Input in;
    in.own = true;
    in.typing = true;
    in.text = "tak";
    in.counter = "3 / 70";
    const Layout L = layout(0, 700, 1.0f, 8, false, sh, in, t, m, 520);
    CHECK(insideOf(L.input, L.glass));
    CHECK(L.input.x == 0 && L.input.w == L.glass.w);
    CHECK(std::fabs(L.input.y + L.input.h - L.glass.h) < 0.01f);
    const panel::Box parts[] = {L.name, L.mode, L.field, L.counter, L.whispersButton, L.channelsButton};
    for (const panel::Box& b : parts) CHECK(insideOf(b, L.input));
    for (size_t i = 1; i < std::size(parts); ++i) CHECK(parts[i - 1].x + parts[i - 1].w <= parts[i].x + 0.01f);
    CHECK(insideOf(L.up, L.glass));
    CHECK(insideOf(L.down, L.glass));
    CHECK(L.up.y + L.up.h <= L.down.y);
    CHECK(L.lines.x + L.lines.w <= L.up.x);
    CHECK(L.lines.y + L.lines.h <= L.input.y);
    // the modern card keeps its own: no name field, no arrows, no round buttons
    Show modern;
    const Layout M = layout(0, 700, 1.0f, 8, false, modern, in, t, m, 520);
    CHECK(M.name.w == 0 && M.up.w == 0 && M.whispersButton.w == 0);
}

// The lines in the original's own words and colours: «( From Луна ) : дякую!» as the game wrote it, the name a
// name (a click whispers); no «[Група]» before the party's
TEST(chat_classic_spans_original_format) {
    const Texts t = texts();
    const Line w = fromGame(Source::Whisper, "( From \xD0\x9B\xD1\x83\xD0\xBD\xD0\xB0 ) : \xD0\xB4\xD1\x8F\xD0\xBA"
                                             "\xD1\x83\xD1\x8E!", 0x00FFFF, t, 1);
    std::string joined;
    bool named = false;
    for (const Span& sp : w.classic) {
        joined += sp.text;
        if (sp.name) named = sp.text == "\xD0\x9B\xD1\x83\xD0\xBD\xD0\xB0";
        CHECK_EQ(sp.rgb, uint32_t(0xFFFF00));  // the game's yellow (0x00BBGGRR 0x00FFFF)
    }
    CHECK_EQ(joined, std::string("( From \xD0\x9B\xD1\x83\xD0\xBD\xD0\xB0 ) : "
                                 "\xD0\xB4\xD1\x8F\xD0\xBA\xD1\x83\xD1\x8E!"));
    CHECK(named);
    const Line p = fromGame(Source::Party, "Boris : waiting", 0xC8C8FF, t, 1);
    joined.clear();
    for (const Span& sp : p.classic) joined += sp.text;
    CHECK_EQ(joined, std::string("Boris : waiting"));
    const Line said = fromGame(Source::Public, "Luna : who is in GH?", 0, t, 1);
    joined.clear();
    for (const Span& sp : said.classic) {
        joined += sp.text;
        CHECK_EQ(sp.rgb, uint32_t(0xFFFFFF));  // the game's 0: white
    }
    CHECK_EQ(joined, std::string("Luna : who is in GH?"));
    // wrap in the classic look takes these words
    const Measure m = [](const std::string& s, float px, bool) { return float(s.size()) * px * 0.5f; };
    const std::vector<const Line*> lines = {&p};
    const std::vector<Row> rows = wrap(lines, 400, 10, m, true);
    std::string row;
    for (const Piece& pc : rows.front()) row += pc.text;
    CHECK_EQ(row, std::string("Boris : waiting"));
}

// The round buttons' lists: the ones whispered with, the channels - their items hit
TEST(chat_popup_items_hit) {
    const Texts t = texts();
    const Measure m = [](const std::string& s, float px, bool) { return float(s.size()) * px * 0.5f; };
    Show sh;
    sh.look = Look::Classic;
    sh.popup = 2;  // the channels
    Input in;
    Layout L = layout(0, 700, 1.0f, 8, false, sh, in, t, m, 520);
    CHECK_EQ(L.popupItems.size(), size_t(3));
    for (size_t i = 0; i < L.popupItems.size(); ++i) {
        CHECK(insideOf(L.popupItems[i], L.glass));
        const panel::Box c = middleOf(L.popupItems[i]);
        const Hit h = hitTest(L, {}, sh, c.x, c.y);
        CHECK(h.part == Part::Popup && h.index == int(i));
    }
    sh.popup = 1;  // the ones whispered with
    sh.people = {"Luna", "Boris"};
    L = layout(0, 700, 1.0f, 8, false, sh, in, t, m, 520);
    CHECK_EQ(L.popupItems.size(), size_t(2));
    const std::vector<Words> ws = popupWords(L, in, sh, t);
    bool luna = false, boris = false;
    for (const Words& x : ws) luna = luna || x.text == "Luna", boris = boris || x.text == "Boris";
    CHECK(luna && boris);
    sh.people.clear();  // none yet: one line saying so, no item to pick
    L = layout(0, 700, 1.0f, 8, false, sh, in, t, m, 520);
    CHECK(L.popupItems.empty());
    CHECK(L.popup.w > 0);
}

// ▲ ▼ and the line's own parts by the pointer
TEST(chat_classic_hit_arrows_scroll) {
    const Texts t = texts();
    const Measure m = [](const std::string& s, float px, bool) { return float(s.size()) * px * 0.5f; };
    Show sh;
    sh.look = Look::Classic;
    Input in;
    const Layout L = layout(0, 700, 1.0f, 8, false, sh, in, t, m, 520);
    const auto at = [&](const panel::Box& b) {
        const panel::Box c = middleOf(b);
        return hitTest(L, {}, sh, c.x, c.y).part;
    };
    CHECK(at(L.up) == Part::Up);
    CHECK(at(L.down) == Part::Down);
    CHECK(at(L.name) == Part::NameField);
    CHECK(at(L.whispersButton) == Part::Whispers);
    CHECK(at(L.channelsButton) == Part::Channels);
    CHECK(at(L.mode) == Part::Mode);
    CHECK(at(L.field) == Part::Field);
}

// ---- 3.0.26-beta.6 (the chat's way B, stage 5a; the owner 13.12: the ten modern ones «надо») ----

// Whisper tabs per person: after the fixed six, the latest first, as many as fit, at most four; each its unread
// badge; «Шепіт»'s row of people gone (the tabs are it)
TEST(chat_person_tabs_fit) {
    const Texts t = texts();
    const Measure m = [](const std::string& s, float px, bool) { return float(s.size()) * px * 0.3f; };
    Show sh;
    sh.people = {"Luna", "Boris", "Kat", "Mira", "Olen"};
    sh.peopleUnread = {2, 0, 0, 0, 0};
    sh.personTabs = sh.people;  // in the order they came
    Input in;
    Layout L = layout(0, 700, 1.0f, 8, false, sh, in, t, m, 900);
    CHECK_EQ(L.tabs.size(), size_t(kTabs + 4));
    CHECK_EQ(L.tabRefs.size(), L.tabs.size());
    CHECK(L.tabRefs[kTabs].person == "Luna" && L.tabRefs[kTabs + 3].person == "Mira");
    for (size_t i = 1; i < L.tabs.size(); ++i) CHECK(L.tabs[i - 1].x + L.tabs[i - 1].w <= L.tabs[i].x);
    const View v = view(L, {}, in, sh, t, m);
    CHECK(v.badges.size() == L.tabs.size() && v.badges[kTabs].w > 0 && v.badges[kTabs + 1].w == 0);
    L = layout(0, 700, 1.0f, 8, false, sh, in, t, m, 560);  // narrow: those that fit before the buttons
    CHECK(L.tabs.size() > size_t(kTabs) && L.tabs.size() < size_t(kTabs + 4));
    const float limit = L.foldButton.w > 0 ? L.foldButton.x : L.searchButton.w > 0 ? L.searchButton.x : L.grip.x;
    for (size_t i = kTabs; i < L.tabs.size(); ++i) CHECK(L.tabs[i].x + L.tabs[i].w <= limit);
    sh.tab = Tab::Whisper;  // a person's tab shown: theirs lit, «Шепіт» not; a click on it - its index
    sh.person = "Boris";
    L = layout(0, 700, 1.0f, 8, false, sh, in, t, m, 900);
    CHECK(!tabOn(L, sh, size_t(Tab::Whisper)));
    CHECK(tabOn(L, sh, size_t(kTabs + 1)));
    const Hit h = hitTest(L, {}, sh, L.tabs[kTabs + 1].x + 2, L.tabs[kTabs + 1].y + 2);
    CHECK(h.part == Part::Tab && h.index == kTabs + 1);
    bool named = false;
    for (const Words& w : words(L, {}, in, sh, t, m)) named = named || w.text == "Boris";
    CHECK(named);
}

// Mention: one's own name, a whole word in any case, in another one's line - the public's, the party's, the guild's;
// its rows marked at their left
TEST(chat_mention_whole_word) {
    const Texts t = texts();
    const Line a = fromGame(Source::Public, "Boris : luna, come here", 0, t, 1);
    CHECK(mentioned(a, "Luna"));
    CHECK(!mentioned(fromGame(Source::Public, "Boris : lunar eclipse", 0, t, 1), "Luna"));
    CHECK(!mentioned(fromGame(Source::Public, "Boris : halluna", 0, t, 1), "Luna"));
    // «ЛУНА!» in the party for «Луна»
    CHECK(mentioned(fromGame(Source::Party, "Boris : \xD0\x9B\xD0\xA3\xD0\x9D\xD0\x90!", 0xC8C8FF, t, 1),
                    "\xD0\x9B\xD1\x83\xD0\xBD\xD0\xB0"));
    // a Cyrillic letter after it: not a whole word («Лунара»)
    CHECK(!mentioned(fromGame(Source::Guild, "Boris : \xD0\x9B\xD1\x83\xD0\xBD\xD0\xB0\xD1\x80\xD0\xB0", 0, t, 1),
                     "\xD0\x9B\xD1\x83\xD0\xBD\xD0\xB0"));
    CHECK(mentioned(fromGame(Source::Public, "Boris : hi \xC2\xABLuna\xC2\xBB", 0, t, 1), "Luna"));  // «Luna»
    CHECK(!mentioned(fromGame(Source::PublicOwn, "Luna : hi Luna", 0, t, 1), "Luna"));  // one's own
    CHECK(!mentioned(fromGame(Source::Whisper, "( From Boris ) : Luna?", 0x00FFFF, t, 1), "Luna"));  // to one already
    CHECK(!mentioned(fromGame(Source::Other, "Luna has joined", 0, t, 1), "Luna"));  // the game's own
    CHECK(!mentioned(a, ""));
    CHECK(!mentioned(fromGame(Source::Public, "Luna : hi all", 0, t, 1), "Luna"));  // the name alone said it
    Line marked = a;
    marked.mention = true;
    const Measure m = [](const std::string& s, float px, bool) { return float(s.size()) * px * 0.5f; };
    const std::vector<const Line*> lines = {&marked};
    const std::vector<Row> rows = wrap(lines, 400, 10, m);
    CHECK(rows.front().front().mention);
    Show sh;
    Input in;
    const Layout L = layout(0, 700, 1.0f, 8, false, sh, in, t, m, 520);
    const View v = view(L, rows, in, sh, t, m);
    CHECK_EQ(v.mentions.size(), size_t(1));
    if (!v.mentions.empty()) CHECK(v.mentions[0].x < L.lines.x);
}

// «N нових ↓»: scrolled up, the lines coming never move the rows read - the same row stays at the bottom (by its
// line's serial, the oldest ones dropped at 200 too); the pill counts the new ones
TEST(chat_anchor_keeps_view) {
    std::vector<Line> store(12);
    for (int i = 0; i < 12; ++i) {
        store[size_t(i)].serial = uint32_t(i + 1);
        store[size_t(i)].spans = {Span{"line " + std::to_string(i), kText, false, false}};
    }
    const Measure m = [](const std::string& s, float px, bool) { return float(s.size()) * px * 0.5f; };
    std::vector<const Line*> before, after;
    for (int i = 0; i < 10; ++i) before.push_back(&store[size_t(i)]);
    for (int i = 2; i < 12; ++i) after.push_back(&store[size_t(i)]);
    const std::vector<Row> rb = wrap(before, 400, 10, m), ra = wrap(after, 400, 10, m);
    const Anchor a = anchorOf(rb, serialsOf(before), 3);
    CHECK(a.serial == 7 && a.k == 0);
    CHECK_EQ(scrollTo(a, ra, serialsOf(after), 3), 5);
    CHECK(anchorOf(rb, serialsOf(before), 0).serial == 0);  // at the newest the view follows
    CHECK_EQ(scrollTo(Anchor{99, 0}, ra, serialsOf(after), 3), 3);  // its line gone: as it was
    store[6].spans = {Span{std::string(60, 'a') + " " + std::string(60, 'b'), kText, false, false}};  // two rows
    const std::vector<Row> r2 = wrap(after, 400, 10, m);
    CHECK_EQ(r2.size(), size_t(11));
    const Anchor second{7, 1};
    CHECK_EQ(scrollTo(second, r2, serialsOf(after), 0), 5);
    CHECK_EQ(scrollTo(Anchor{7, 0}, r2, serialsOf(after), 0), 6);  // its first row at the bottom: that row
    CHECK(anchorOf(r2, serialsOf(after), 5).serial == 7 && anchorOf(r2, serialsOf(after), 5).k == 1);
    const Texts t = texts();
    CHECK_EQ(newerText(1, t), std::string("1 new \xE2\x86\x93"));
    CHECK_EQ(newerText(0, t), std::string("\xE2\x86\x93"));
    Texts uk = t;
    uk.newOne = "{1} \xD0\xBD\xD0\xBE\xD0\xB2\xD0\xB8\xD0\xB9 \xE2\x86\x93";
    uk.newFew = "{1} \xD0\xBD\xD0\xBE\xD0\xB2\xD1\x96 \xE2\x86\x93";
    uk.newMany = "{1} \xD0\xBD\xD0\xBE\xD0\xB2\xD0\xB8\xD1\x85 \xE2\x86\x93";
    CHECK_EQ(newerText(21, uk), "21 " + std::string("\xD0\xBD\xD0\xBE\xD0\xB2\xD0\xB8\xD0\xB9 \xE2\x86\x93"));
    CHECK_EQ(newerText(3, uk), "3 " + std::string("\xD0\xBD\xD0\xBE\xD0\xB2\xD1\x96 \xE2\x86\x93"));
    CHECK_EQ(newerText(12, uk), "12 " + std::string("\xD0\xBD\xD0\xBE\xD0\xB2\xD0\xB8\xD1\x85 \xE2\x86\x93"));
    Show sh;
    sh.scroll = 5;
    sh.newer = 2;
    Input in;
    const Layout L = layout(0, 700, 1.0f, 8, false, sh, in, t, m, 520);
    bool said = false;
    for (const Words& w : words(L, {}, in, sh, t, m)) said = said || w.text == newerText(2, t);
    CHECK(said);
    CHECK(L.newer.w >= m(newerText(2, t), 11, true));
}

// Line times ([interface] chat_times): «14:32» before each line, on its first row alone, dim; either look
TEST(chat_times_prefix) {
    Line l;
    l.time = "14:32";
    l.spans = {Span{"Boris", kText, true, true}, Span{": hello there", kText, false, false}};
    const std::vector<const Line*> lines = {&l};
    const Measure m = [](const std::string& s, float px, bool) { return float(s.size()) * px * 0.5f; };
    std::vector<Row> rows = wrap(lines, 400, 10, m, false, true);
    CHECK(rows.front().front().text == "14:32 " && rows.front().front().rgb == kFaint);
    CHECK(rows.front()[1].name);
    rows = wrap(lines, 400, 10, m, false, false);
    CHECK(rows.front().front().text == "Boris");
    l.spans = {Span{std::string(60, 'a') + " " + std::string(40, 'b'), kText, false, false}};
    rows = wrap(lines, 400, 10, m, false, true);
    CHECK(rows.size() >= 2 && rows[1].front().text.rfind("14:32", 0) != 0);
    l.classic = {Span{"Boris : hello", 0xFFFFFF, false, false}};
    rows = wrap(lines, 400, 10, m, true, true);
    CHECK(rows.front().front().text == "14:32 ");
    l.time.clear();  // a line with no time: nothing before it
    rows = wrap(lines, 400, 10, m, true, true);
    CHECK(rows.front().front().text == "Boris : hello");
}

// Own tabs: «+» after the tabs - a tab of one of «Усі»'s kinds (the system's lines, the picked up and experience, the
// announcements; the trade's is «Торг» already), at most three; each its kind alone; its list the kinds left
TEST(chat_own_tab_shows_one_filter) {
    Line sys, loot, ann, pub, trade;
    sys.kind = Kind::System;
    loot.kind = Kind::Loot;
    ann.kind = Kind::Announce;
    pub.kind = Kind::Public;
    trade.kind = Kind::Public;
    trade.trade = true;
    CHECK(showsOwn(0, sys) && !showsOwn(0, loot) && !showsOwn(0, ann) && !showsOwn(0, pub));
    CHECK(showsOwn(1, loot) && !showsOwn(1, sys) && !showsOwn(1, pub));
    CHECK(showsOwn(2, ann) && !showsOwn(2, sys));
    CHECK(!showsOwn(3, trade) && !showsOwn(-1, sys));
    const Texts t = texts();
    const Measure m = [](const std::string& s, float px, bool) { return float(s.size()) * px * 0.3f; };
    Show sh;
    sh.ownTabs = {2};
    Input in;
    Layout L = layout(0, 700, 1.0f, 8, false, sh, in, t, m, 900);
    CHECK_EQ(L.tabs.size(), size_t(kTabs + 1));
    CHECK(L.tabRefs.back().own == 2);
    CHECK(L.addTab.w > 0 && L.addTab.x >= L.tabs.back().x + L.tabs.back().w);
    Hit h = hitTest(L, {}, sh, L.addTab.x + L.addTab.w / 2, L.addTab.y + L.addTab.h / 2);
    CHECK(h.part == Part::AddTab);
    sh.ownTab = 2;  // shown: its tab lit, «Усі» not
    CHECK(tabOn(L, sh, L.tabs.size() - 1) && !tabOn(L, sh, 0));
    sh.ownTabs = {0, 1, 2};  // all three: no «+»
    L = layout(0, 700, 1.0f, 8, false, sh, in, t, m, 900);
    CHECK(L.addTab.w == 0);
    sh.ownTabs = {1};
    sh.ownTab = -1;
    sh.popup = kPopupAddTab;
    L = layout(0, 700, 1.0f, 8, false, sh, in, t, m, 900);
    CHECK_EQ(addable(sh), (std::vector<int>{0, 2}));
    CHECK_EQ(L.popupItems.size(), size_t(2));
    const std::vector<Words> ws = popupWords(L, in, sh, t);
    bool first = false, third = false;
    for (const Words& w : ws) first = first || w.text == t.ownTabs[0], third = third || w.text == t.ownTabs[2];
    CHECK(first && third);
    sh.popup = kPopupTab;  // a tab's own menu: «Закрити вкладку»
    sh.popupTab = int(L.tabs.size()) - 1;
    L = layout(0, 700, 1.0f, 8, false, sh, in, t, m, 900);
    CHECK_EQ(L.popupItems.size(), size_t(1));
    h = hitTest(L, {}, sh, L.popupItems[0].x + 2, L.popupItems[0].y + 2);
    CHECK(h.part == Part::Popup && h.index == 0);
}

// A person's tab keeps its place: a new one goes after the others; four - the one whispered with longest ago gives
// its place, never the one shown; one already there stays where it is
TEST(chat_person_tabs_keep_order) {
    std::vector<std::string> tabs, people;
    const auto whisper = [&](const std::string& who, const std::string& shown) {
        people.erase(std::remove(people.begin(), people.end(), who), people.end());
        people.insert(people.begin(), who);
        keepPersonTab(tabs, people, who, shown);
    };
    whisper("Luna", "");
    whisper("Boris", "");
    whisper("Luna", "");  // Luna again: no tab moves
    CHECK(tabs == (std::vector<std::string>{"Luna", "Boris"}));
    whisper("Kat", "");
    whisper("Mira", "");
    whisper("Luna", "");
    whisper("Olen", "Boris");  // full: Boris whispered with longest ago but shown - Kat gives her place
    CHECK(tabs == (std::vector<std::string>{"Luna", "Boris", "Mira", "Olen"}));
    whisper("Ivan", "");  // now Boris, the longest ago, gives his
    CHECK(tabs == (std::vector<std::string>{"Luna", "Mira", "Olen", "Ivan"}));
    keepPersonTab(tabs, people, "", "");  // no name: nothing
    CHECK_EQ(tabs.size(), size_t(4));
}

// ---- 3.0.26-beta.7 (the chat's way B, stage 5b; the owner 13.12: the ten modern ones «надо») ----

// Mouse selection: the words between two places as they read - a line's rows one after another (its spaces kept), a
// new line between lines; the place under the pointer by the letters' edges; its rows lit
TEST(chat_selection_text_across_rows) {
    const Measure m = [](const std::string& s, float px, bool) { return float(s.size()) * px * 0.5f; };
    Show sh;
    Input in;
    const Texts t = texts();
    const Layout L = layout(0, 700, 1.0f, 8, false, sh, in, t, m, 520);
    const float lw = L.px * 0.5f;  // a letter's width
    Line a, b;
    a.serial = 1, b.serial = 2;
    a.spans = {Span{"Boris : hello there my friend", kText, false, false}};
    b.spans = {Span{"Kat : hi", kText, false, false}};
    const std::vector<const Line*> lines = {&a, &b};
    const std::vector<Row> rows = wrap(lines, 21 * lw, L.px, m);  // «Boris : hello there » fits, «my» not
    CHECK_EQ(rows.size(), size_t(3));
    if (rows.size() != 3) return;
    CHECK_EQ(rowText(rows[0]), std::string("Boris : hello there "));
    CHECK_EQ(selectedText(rows, Spot{0, 8}, Spot{2, 3}), std::string("hello there my friend\nKat"));
    CHECK_EQ(selectedText(rows, Spot{2, 3}, Spot{0, 8}), std::string("hello there my friend\nKat"));  // either way
    CHECK_EQ(selectedText(rows, Spot{0, 14}, Spot{0, 19}), std::string("there"));
    CHECK(selectedText(rows, Spot{1, 2}, Spot{1, 2}).empty());
    const float top = L.lines.y + L.lines.h - 3 * L.rowH;  // the three rows at the bottom
    Spot p = spotAt(L, rows, 0, L.lines.x + 8.2f * lw, top + 2, m);  // nearer the 8th letter's edge than the 9th
    CHECK(p.row == 0 && p.at == 8);
    p = spotAt(L, rows, 0, L.lines.x + 500, top + 2.5f * L.rowH, m);  // past the row's end: its end
    CHECK(p.row == 2 && p.at == rowText(rows[2]).size());
    p = spotAt(L, rows, 0, L.lines.x + 3, L.lines.y - 50, m);  // above them all: the first shown row's start
    CHECK(p.row == 0 && p.at == 0);
    sh.selA = Spot{0, 8};
    sh.selB = Spot{2, 3};
    const View v = view(L, rows, in, sh, t, m);
    CHECK_EQ(v.selection.size(), size_t(3));
    if (v.selection.size() == 3) {
        CHECK(std::fabs(v.selection[0].x - (L.lines.x + 8 * lw)) < 0.5f);
        CHECK(std::fabs(v.selection[2].w - 3 * lw) < 0.5f);  // «Kat»
    }
    // the ends kept by their lines while the rows are made again (one more line on top)
    const Anchor e = anchorAt(rows, serialsOf(lines), 1);
    CHECK(e.serial == 1 && e.k == 1);
    Line z;
    z.serial = 9;
    z.spans = {Span{"zzz", kText, false, false}};
    const std::vector<const Line*> more = {&z, &a, &b};
    const std::vector<Row> rows2 = wrap(more, 21 * lw, L.px, m);
    CHECK_EQ(rowOf(e, rows2, serialsOf(more)), 2);
    CHECK_EQ(rowOf(Anchor{77, 0}, rows2, serialsOf(more)), -1);
}

// A word longer than a row (broken by its letters): selected whole, nothing put between its pieces
TEST(chat_selection_long_word) {
    const Measure m = [](const std::string& s, float px, bool) { return float(s.size()) * px * 0.5f; };
    Line a;
    a.serial = 1;
    const std::string word(25, 'a');
    a.spans = {Span{"x " + word, kText, false, false}};
    const std::vector<const Line*> lines = {&a};
    const std::vector<Row> rows = wrap(lines, 60, 10, m);
    CHECK(rows.size() >= 3);
    const int last = int(rows.size()) - 1;
    CHECK_EQ(selectedText(rows, Spot{0, 0}, Spot{last, rowText(rows.back()).size()}), "x " + word);
    CHECK_EQ(selectedText(rows, Spot{0, 2}, Spot{last, rowText(rows.back()).size()}), word);
}

// The name's menu: «Шепнути», «Запросити в групу», «Додати в друзі», «Копіювати ім'я», «Копіювати рядок», «Блокувати
// шепіт»; a line's: «Копіювати рядок» (and «Копіювати вибране» first while words are chosen)
TEST(chat_name_menu_items) {
    Show sh;
    sh.menuNamed = true;
    CHECK_EQ(menuCount(sh), 6);
    const int named[] = {0, 4, 5, 2, 3, 1};
    for (int i = 0; i < 6; ++i) CHECK_EQ(menuAction(sh, i), named[i]);
    sh.menuNamed = false;
    CHECK_EQ(menuCount(sh), 1);
    CHECK_EQ(menuAction(sh, 0), 3);
    sh.selA = Spot{0, 1};
    sh.selB = Spot{1, 2};
    CHECK_EQ(menuCount(sh), 2);
    CHECK(menuAction(sh, 0) == 6 && menuAction(sh, 1) == 3);
    const Texts t = texts();
    const Measure m = [](const std::string& s, float px, bool) { return float(s.size()) * px * 0.3f; };
    Input in;
    sh.menuNamed = true;
    sh.menuLine = 0;
    sh.menuX = 100, sh.menuY = 200;
    const Layout L = layout(0, 700, 1.0f, 8, false, sh, in, t, m, 600);
    CHECK_EQ(L.items.size(), size_t(6));
    bool invite = false, friendAsk = false, othersUnder = true;
    for (const Words& w : words(L, {}, in, sh, t, m)) {
        invite = invite || w.text == t.menu[4], friendAsk = friendAsk || w.text == t.menu[5];
        bool item = false;  // a menu's words in the sheet's top layer - over the rows' words, never under them
        for (const std::string& x : t.menu) item = item || w.text == x;
        if (item) CHECK(w.top);
        else othersUnder = othersUnder && !w.top;
    }
    CHECK(invite && friendAsk && othersUnder);
    sh.menuLine = -1;  // the gear's menu too, «Заблоковані…» with it
    sh.filtersOpen = true;
    const Layout G = layout(0, 700, 1.0f, 8, false, sh, in, t, m, 600);
    bool blockedTop = false, filterTop = false;
    for (const Words& w : words(G, {}, in, sh, t, m)) {
        blockedTop = blockedTop || (w.text == t.blocked && w.top);
        filterTop = filterTop || (w.text == t.filters[0] && w.top);
    }
    CHECK(blockedTop && filterTop);
}

// The blocked list: «Усі»'s gear menu - «Заблоковані…»; the server's list (0x00d4) under it, each name with
// «Розблокувати» (the packet 0x00cf, «/in»); none - its line; asked - «Зачекайте…»
TEST(chat_blocked_list_from_packet) {
    std::vector<uint8_t> p(4 + 2 * 24, 0);
    p[0] = 0xd4, p[2] = uint8_t(p.size());
    std::memcpy(&p[4], "Luna", 4);
    std::memcpy(&p[28], "Boris", 5);
    const packets::Event e = packets::parse(p.data(), p.size());
    const auto* l = std::get_if<packets::WhisperList>(&e);
    CHECK(l != nullptr);
    if (!l) return;
    const Texts t = texts();
    const Measure m = [](const std::string& s, float px, bool) { return float(s.size()) * px * 0.3f; };
    Input in;
    Show sh;
    sh.filtersOpen = true;  // the gear's menu: its fifth row
    Layout L = layout(0, 700, 1.0f, 8, false, sh, in, t, m, 600);
    CHECK(L.blockedItem.w > 0);
    Hit h = hitTest(L, {}, sh, L.blockedItem.x + 4, L.blockedItem.y + 4);
    CHECK(h.part == Part::Blocked);
    sh.filtersOpen = false;
    sh.popup = kPopupBlocked;
    sh.blocked = l->names;
    L = layout(0, 700, 1.0f, 8, false, sh, in, t, m, 600);
    CHECK_EQ(L.popupItems.size(), size_t(2));
    CHECK_EQ(L.popupSide.size(), size_t(2));
    if (L.popupSide.size() == 2) {
        h = hitTest(L, {}, sh, L.popupSide[1].x + 2, L.popupSide[1].y + 2);
        CHECK(h.part == Part::Unblock && h.index == 1);
    }
    bool name = false, unblock = false;
    for (const Words& w : popupWords(L, in, sh, t)) {
        name = name || w.text == "Boris";
        unblock = unblock || w.text == t.unblock;
    }
    CHECK(name && unblock);
    sh.blocked.clear();
    L = layout(0, 700, 1.0f, 8, false, sh, in, t, m, 600);
    CHECK(L.popup.w > 0 && L.popupItems.empty());
    bool none = false;
    for (const Words& w : popupWords(L, in, sh, t)) none = none || w.text == t.noBlocked;
    CHECK(none);
    sh.blockedWaiting = true;
    bool waiting = false;
    for (const Words& w : popupWords(L, in, sh, t)) waiting = waiting || w.text == t.waiting;
    CHECK(waiting);
    const itempackets::Bytes b = itempackets::whisperAllow("Luna");
    CHECK(b.size() == 27 && b[0] == 0xcf && b[1] == 0x00 && b[2] == 'L' && b[5] == 'a' && b[6] == 0 && b[26] == 1);
    CHECK(itempackets::whisperAllow(std::string(24, 'x')).empty());  // longer than a name
    CHECK(itempackets::whisperListAsk() == (itempackets::Bytes{0xd3, 0x00}));
}

// 3.0.26-beta.10 (the MCP check 13.12: a drag over the rows moved the whole chat window - the interface layout's press
// gate took every press but the corner's and the scroll bar's): the rows' and the own line's presses are the chat's (a
// drag chooses words, an unmoved one is the name's or the link's click); its tabs, buttons and frame stay the layout's
// - the window moved by them
TEST(chat_rows_and_line_presses_are_the_chats) {
    for (const Part p : {Part::Lines, Part::Name, Part::Link, Part::Field, Part::Grip, Part::Bar})
        CHECK(pressIsChats(p));
    for (const Part p : {Part::None, Part::Tab, Part::Body, Part::Mode, Part::AddTab, Part::Search, Part::NameField})
        CHECK(!pressIsChats(p));
}

// 3.0.26-beta.14 (the owner 13.12: «кнопка микрофон у чата»): the microphone - a third round button left of the two in
// the classic strip, at the line's right in the card; none without [interface] chat_voice; a click on it is Voice
TEST(chat_voice_button_in_both_looks) {
    const Texts t = texts();
    const Measure m = [](const std::string& s, float px, bool) { return float(s.size()) * px * 0.5f; };
    Show sh;
    sh.look = Look::Classic;
    Input in;
    in.own = true;
    in.typing = true;
    in.text = "tak";
    in.counter = "3 / 70";
    Layout L = layout(0, 700, 1.0f, 8, false, sh, in, t, m, 520);
    CHECK(L.voiceButton.w == 0);  // off: none
    in.voice = true;
    L = layout(0, 700, 1.0f, 8, false, sh, in, t, m, 520);
    const panel::Box parts[] = {L.name, L.mode, L.field, L.counter, L.voiceButton, L.whispersButton, L.channelsButton};
    for (const panel::Box& b : parts) CHECK(insideOf(b, L.input));
    for (size_t i = 1; i < std::size(parts); ++i) CHECK(parts[i - 1].x + parts[i - 1].w <= parts[i].x + 0.01f);
    CHECK(L.voiceButton.w > 0 && L.voiceButton.w == L.whispersButton.w);
    CHECK(hitTest(L, {}, sh, L.voiceButton.x + L.voiceButton.w / 2, L.voiceButton.y + L.voiceButton.h / 2).part ==
          Part::Voice);
    Show modern;
    const Layout M = layout(0, 700, 1.0f, 8, false, modern, in, t, m, 520);
    CHECK(M.voiceButton.w > 0);
    CHECK(insideOf(M.voiceButton, M.input));
    CHECK(M.field.x + M.field.w <= M.voiceButton.x);
    CHECK(M.counter.x + M.counter.w <= M.voiceButton.x + 0.01f);
    CHECK(hitTest(M, {}, modern, M.voiceButton.x + 2, M.voiceButton.y + 2).part == Part::Voice);
}

// Its bar over the rows' bottom left - the countdown, or why it stopped; a click on it is VoiceBar; its words on the
// sheet's top layer (over the rows' words)
TEST(chat_voice_bar_over_the_rows) {
    const Texts t = texts();
    const Measure m = [](const std::string& s, float px, bool) { return float(s.size()) * px * 0.5f; };
    for (const Look look : {Look::Classic, Look::Modern}) {
        Show sh;
        sh.look = look;
        Input in;
        in.own = true;
        in.voice = true;
        in.voiceBar = "Sends in 2 s - Esc cancels";
        const Layout L = layout(0, 700, 1.0f, 8, false, sh, in, t, m, 520);
        CHECK(L.voiceBar.w > 0);
        CHECK(insideOf(L.voiceBar, L.lines));
        CHECK(std::fabs(L.voiceBar.y + L.voiceBar.h - (L.lines.y + L.lines.h)) < 0.01f);
        CHECK(hitTest(L, {}, sh, L.voiceBar.x + 4, L.voiceBar.y + 4).part == Part::VoiceBar);
        bool onTop = false;
        for (const Words& w : words(L, {}, in, sh, t, m))
            if (w.text == in.voiceBar) onTop = w.top;
        CHECK(onTop);
        in.voiceBar.clear();
        CHECK(layout(0, 700, 1.0f, 8, false, sh, in, t, m, 520).voiceBar.w == 0);
    }
}

// The owner 13.12 on .14: «там где сейчас курсор в чате, хотя там и активный чат но полоска стала серенькой» - the
// whisper's name field had the keys (the game's focus there, the walk mode on): its caret blinked, but the line was
// grey with «Walking · Enter: type» as if the keys walked
TEST(chat_name_field_with_the_keys_is_not_walking) {
    Texts t = texts();
    t.walk = "Walking - Enter: type";
    const Measure m = [](const std::string& s, float px, bool) { return float(s.size()) * px * 0.5f; };
    Show sh;
    sh.look = Look::Classic;
    Input in;
    in.own = true;
    in.walk = true;
    in.typing = false;
    const auto walkHint = [&] {
        bool seen = false;
        const Layout L = layout(0, 700, 1.0f, 8, false, sh, in, t, m, 520);
        for (const Words& w : words(L, {}, in, sh, t, m)) seen = seen || w.text == t.walk;
        return seen;
    };
    CHECK(keysWalk(in));
    CHECK(walkHint());
    in.whisperFocus = true;  // the name field has the keys: they type there
    CHECK(!keysWalk(in));
    CHECK(!walkHint());
    in.whisperFocus = false;
    in.walk = false;
    in.battle = true;  // the game's battle mode, its typing off: the keys are the game's
    CHECK(keysWalk(in));
    in.whisperFocus = true;
    CHECK(!keysWalk(in));
}

// The MCP check 15.12 (chat_name_keys_26b15): the walk mode on, the chip turned to «Whisper» - the name field's caret
// blinked, the line white, but the letters typed came nowhere: the walk mode took the name field for the chat's line
// (chatwin::focusInChat) and swallowed them. The world's keys (walking, Space acting, the arrows, the 3D view's) are
// no field's or the chat's words line's alone - a name's field keeps its own, as the game's other fields do
TEST(chat_world_keys_leave_the_whisper_name_field_its_letters) {
    CHECK(worldKeys(Focus::None));
    CHECK(worldKeys(Focus::Words));
    CHECK(!worldKeys(Focus::Name));
    CHECK(!worldKeys(Focus::Other));
}

// ... and out of the name field by Tab or the chip: a name in it - the words for that person come next, the walk mode's
// typing opened (as a click on a name opens it, 3.0.26-beta.12); an empty one - back near, the keys walk again
TEST(chat_leaving_the_name_field_with_a_name_types_the_words) {
    Input in;
    in.whisperFocus = true;
    in.whisper = "TestHD";
    CHECK(typeAfterName(in));
    in.whisper.clear();
    CHECK(!typeAfterName(in));
    in.whisperFocus = false;
    in.whisper = "TestHD";
    CHECK(!typeAfterName(in));  // the words line's own Tab: the channel round, not this
}

// The MCP check 15.12: at each login at night uAthena whispers «( From Server ) : Night Mode is already active» (msg
// 500 by its wisp_server_name «Server»; the account's time limit and «You can not page yourself» too) - a person's tab
// «Server 1» and «Шепіт 1» came each time, and in a chat 548 wide it pushed the own tabs and «+» out of the row. The
// server's own whispers are the system's words: no person (no tab, no /r, no number), the line as the game wrote it
TEST(chat_the_servers_own_whisper_is_the_systems_words) {
    const Texts t = texts();
    const Line night = fromGame(Source::Whisper, "( From Server ) : Night Mode is already active", 0xFFFF, t, 0);
    CHECK(night.kind == Kind::System);
    CHECK(night.who.empty());
    CHECK(!shows(Tab::Whisper, night));
    CHECK(shows(Tab::All, night));
    const Line person = fromGame(Source::Whisper, "( From Nova ) : hi", 0xFFFF, t, 0);  // a person's stays theirs
    CHECK(person.kind == Kind::Whisper && person.who == "Nova");
    const Line to = fromGame(Source::WhisperResult, "( To Nova ) : hi", 0xFFFF, t, 0);
    CHECK(to.kind == Kind::Whisper && to.who == "Nova");
}

// 3.0.26-beta.36 (the night login's MCP check 15.12 05:04: the line in «Усі» a full row, none in «Події» - the card
// of .27 had them in both): the server's whisper is its notice - an event, as the login's short lines beside it
// («TestHD has logged in.», «Invisible: On»); its head «( From Server ) : » made it 46 letters, over the short
// lines' 40
TEST(chat_the_servers_own_whisper_is_an_event) {
    const Texts t = texts();
    const Line night = fromGame(Source::Whisper, "( From Server ) : Night Mode is already active", 0xFFFF, t, 0);
    CHECK(night.event);
    CHECK(eventLine(night));
    CHECK(shows(Tab::Battle, night));  // «Події»
    CHECK(shows(Tab::All, night));
    const Line person = fromGame(Source::Whisper, "( From Nova ) : hi", 0xFFFF, t, 0);  // a person's - no event
    CHECK(!person.event && !shows(Tab::Battle, person));
}

// 3.0.26-beta.28 (the owner 15.12, «ок»: at the default width a whisper's tab pushed the own tab and «+» out of the
// row): the own tabs first after the fixed ones; the people's after them, as many as fit before «+», kept at the end
TEST(chat_own_tabs_stay_before_the_people) {
    const Texts t = texts();
    const Measure m = [](const std::string& s, float px, bool) { return float(s.size()) * px * 0.3f; };
    Show sh;
    sh.people = {"Luna", "Boris", "Kat", "Mira"};
    sh.peopleUnread = {1, 0, 0, 0};
    sh.personTabs = sh.people;
    sh.ownTabs = {2};
    Input in;
    Layout L = layout(0, 700, 1.0f, 8, false, sh, in, t, m, 900);
    CHECK(L.tabRefs.size() > size_t(kTabs + 1));
    CHECK(L.tabRefs[kTabs].own == 2);               // the own one first
    CHECK(L.tabRefs[kTabs + 1].person == "Luna");   // then the people, the latest first
    CHECK(L.addTab.w > 0 && L.addTab.x >= L.tabs.back().x + L.tabs.back().w);  // «+» after them all
    int ownAlone = 0;
    for (int w = 400; w <= 900; w += 4) {
        L = layout(0, 700, 1.0f, 8, false, sh, in, t, m, w);
        bool own = false, person = false;
        for (size_t i = kTabs; i < L.tabRefs.size(); ++i) {
            own = own || L.tabRefs[i].own == 2;
            person = person || !L.tabRefs[i].person.empty();
        }
        if (person) {
            CHECK(own);             // never a person's tab in the own one's place
            CHECK(L.addTab.w > 0);  // nor in «+»'s
            CHECK(L.addTab.x >= L.tabs.back().x + L.tabs.back().w);
        }
        if (own && !person) ++ownAlone;
    }
    CHECK(ownAlone > 0);  // a width with room for the own tab and «+» but no person's
}

// 3.0.26-beta.29 (the MCP check 15.12 on beta.28: at the default width the own tab «Announcements» went with a whisper
// - not for the person's tab but for «Шепіт»'s badge: the fixed tabs grew by it): a crowded row draws its tabs closer
// (less room round the words, down to 8 px) before an own tab or «+» goes; the words stay whole in their boxes
TEST(chat_tabs_draw_closer_before_the_own_ones_go) {
    const Texts t = texts();
    const Measure m = [](const std::string& s, float px, bool) { return float(s.size()) * px * 0.3f; };
    Show plain;
    plain.ownTabs = {2};
    Show badged = plain;
    badged.unread[int(Tab::Whisper)] = 1;  // a whisper came: «Шепіт 1»
    badged.people = {"Luna"};
    badged.peopleUnread = {1};
    badged.personTabs = badged.people;
    Input in;
    int closer = 0;
    for (int w = 400; w <= 900; w += 2) {
        const Layout a = layout(0, 700, 1.0f, 8, false, plain, in, t, m, w);
        const Layout b = layout(0, 700, 1.0f, 8, false, badged, in, t, m, w);
        const bool ownA = a.tabRefs.size() > size_t(kTabs) && a.tabRefs[kTabs].own == 2;
        const bool ownB = b.tabRefs.size() > size_t(kTabs) && b.tabRefs[kTabs].own == 2;
        if (ownA && a.addTab.w > 0) {
            CHECK(ownB);             // the badge never takes the own tab's place
            CHECK(b.addTab.w > 0);   // nor «+»'s
        }
        for (size_t i = 1; i < b.tabs.size(); ++i) CHECK(b.tabs[i - 1].x + b.tabs[i - 1].w <= b.tabs[i].x);
        for (size_t i = 0; i < b.tabs.size(); ++i) {  // each box holds its words, a badge and 8 px at the least
            const TabRef& r = b.tabRefs[i];
            const std::string label = r.own >= 0 ? t.ownTabs[r.own] : !r.person.empty() ? r.person : t.tabs[int(r.tab)];
            CHECK(b.tabs[i].w >= m(label, 12, true) + 8);
        }
        if (ownB && b.tabs[0].w < m(t.tabs[0], 12, true) + 20) ++closer;
    }
    CHECK(closer > 0);  // some widths kept the own tab only by drawing the tabs closer
}

// 3.0.26-beta.30 (the MCP check 15.12 on beta.29: TestHD's own sent whisper lit «Шепіт 1»; 15.12 the own guild line
// lit «Гільдія»): one's own words - a whisper sent, one's own line near, in the party, in the guild - are no tab's new
TEST(chat_own_words_count_no_new) {
    const Texts t = texts();
    Line to = fromGame(Source::WhisperResult, "( To Nova ) : hi", 0xFFFF, t, 0);
    CHECK(to.sent && unreadOn(to) == -1);
    Line from = fromGame(Source::Whisper, "( From Nova ) : hi", 0xFFFF, t, 0);
    CHECK(!from.sent && unreadOn(from) == 3);
    Line near = fromGame(Source::PublicOwn, "Me : hi", 0x00FF00, t, 0);
    CHECK(near.sent);
    Line party = fromGame(Source::Party, "Me : hi all", 0xFFC8C8, t, 0);
    CHECK(!party.sent && unreadOn(party) == 1);
    markOwn(party, "Me");  // the window knows the character's name
    CHECK(party.sent && unreadOn(party) == -1);
    Line guild = fromGame(Source::Guild, "Luna : hi", 0xB4FFB4, t, 0);
    markOwn(guild, "Me");  // another one's: still new
    CHECK(!guild.sent && unreadOn(guild) == 2);
    markOwn(guild, "");  // no name known: nothing marked
    CHECK(!guild.sent);
}

// 3.0.27-beta.1 (the owner 15.12: «гильдчат кажется не работает если нажать на вкладку гильдия» - the words typed there
// went to those near): «Група» and «Гільдія» turn the line to their channel (1, 2) when the character has one, as a
// person's tab turns it to their whisper; any other tab keeps the channel (-1)
TEST(chat_the_guild_and_party_tabs_turn_the_line_to_their_channel) {
    using chatpanel::Tab;
    CHECK(chatpanel::tabChannel(Tab::Guild, false, true) == 2);
    CHECK(chatpanel::tabChannel(Tab::Party, true, false) == 1);
    CHECK(chatpanel::tabChannel(Tab::Guild, true, false) == -1);  // no guild: the channel kept
    CHECK(chatpanel::tabChannel(Tab::Party, false, true) == -1);  // no party: kept
    CHECK(chatpanel::tabChannel(Tab::All, true, true) == -1);
    CHECK(chatpanel::tabChannel(Tab::Whisper, true, true) == -1);
    CHECK(chatpanel::tabChannel(Tab::Trade, true, true) == -1);
    CHECK(chatpanel::tabChannel(Tab::Battle, true, true) == -1);
}

// 3.0.27-beta.6 (the laptop's ui check 15.12: the classic look's white icons 2.81 on its blue round buttons - the blue
// at 0.86 over the white line, #589bfc): the round button's blue keeps its white icon readable over the white line and
// the grey one (the keys walking), idle, under the mouse, open
TEST(chat_panel_round_buttons_icons_read) {
    namespace cp = chatpanel;
    const auto mix = [](uint32_t under, uint32_t rgb, float a) {
        uint32_t out = 0;
        for (int sh : {16, 8, 0}) {
            const float u = float((under >> sh) & 0xFF), c = float((rgb >> sh) & 0xFF);
            out |= uint32_t(std::lround(u + (c - u) * a)) << sh;
        }
        return out;
    };
    for (const uint32_t line : {mix(0x737373, 0xFFFFFF, 0.97f), mix(0x737373, 0xB9BFC9, 0.9f)})
        for (const bool hover : {false, true})
            for (const bool open : {false, true}) {
                const cp::Fill f = cp::roundButton(hover, open);
                const uint32_t ground = mix(line, f.rgb, f.alpha);
                CHECK(cp::contrastOn(0xFFFFFF, ground) >= 3.0);
            }
    // still told apart: under the mouse not as idle, open not as either
    CHECK(cp::roundButton(true, false).rgb != cp::roundButton(false, false).rgb);
    CHECK(cp::roundButton(false, true).rgb != cp::roundButton(true, false).rgb);
}
