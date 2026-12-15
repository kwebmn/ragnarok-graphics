#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

#include "core/play_limit.hpp"
#include "core/window_panel.hpp"

namespace uagfx::chatpanel {

// 3.0.11-beta.41 (stage 8 of the new interface; the owner: «делай чат»): the chat redrawn at the bottom left, style A
// (the concept's chat with tabs, v23): one window with its tabs «Усі», «Група», «Гільдія», «Шепіт», «Торг», «Бій» (the
// battle's log one of them), each channel its colour, the newest line at the bottom, the input's row under them with
// its channel. The game's own lines come as the game pushes them into its chat (win/chat_window tells where each came
// from); the battle's from the packets. Idle, it dims to its last lines. The parts that need no Windows; the words by
// GDI (win/chat_window).

enum class Kind : uint8_t { Public, Party, Guild, Whisper, Announce, System, Battle, Loot };
// Where a line of the game's came from (the caller of its push): one near, the character's own near, a whisper, a
// whisper's answer (the character's own sent ones among them), an announcement, the party's, the guild's, the rest
enum class Source : uint8_t { Public, PublicOwn, Whisper, WhisperResult, Announce, Party, Guild, Other };

constexpr uint32_t kText = 0xEEF2F8, kMuted = 0x9AA3B5, kFaint = 0x7E889A, kParty = 0x7FD3FF, kGuild = 0x9FE07C;
constexpr uint32_t kWhisper = 0xFFAEE0, kSystem = 0xF3C653, kRed = 0xFF7D6E, kBaseExp = 0xA8B4FF, kJobExp = 0x7FE0D0;
// 3.0.26-beta.5 (stage 4, «Класичний»): the words on the white line - dark, a hint's quieter
constexpr uint32_t kInk = 0x14171D, kInkQuiet = 0x5B6170;

struct Span {
    std::string text;  // UTF-8
    uint32_t rgb = kText;
    bool bold = false;
    bool name = false;  // the one who said it: a click whispers to them
    int item = 0, mob = 0;  // 3.0.11-beta.244: a thing's or a monster's name - a click opens it in «Довідник»
    bool pill = false;      // 3.0.24-beta.55: a pill of its own (the repeat «×2»): a gap before it, its padding
};
// 3.0.18-beta.245 («Довідник» › chat links): «[Name]» in the words - a thing's or a monster's name `resolve` knows
// ({item, mob}; {0, 0} none) becomes its link span (the brackets kept); the speaker's and the links' spans untouched
std::vector<Span> bracketLinks(const std::vector<Span>& in,
                               const std::function<std::pair<int, int>(const std::string& name)>& resolve);
struct Line {
    Kind kind = Kind::System;
    std::vector<Span> spans;
    std::string who;     // who said it ("" none), as the game wrote it (UTF-8)
    bool trade = false;  // one near selling or buying
    uint64_t ms = 0;
    int repeat = 1;      // 3.0.11-beta.243: the same line again right after: «×N»
    uint32_t serial = 0;  // 3.0.18-beta.170: its own number (WrapCache's key); 0 - none, never kept
    // 3.0.26-beta.4 (the chat's way B, stage 3): one of the game's short lines (merged ones too) or a screenshot's -
    // an event: in «Події», in «Усі» one dim row
    bool event = false;
    // 3.0.26-beta.5 (stage 4, «Класичний»): the line as the game wrote it («( From Луна ) : дякую!», «Луна : ...»)
    // in its colour - the player's own colour for a channel kept; empty: `spans` in either look
    std::vector<Span> classic;
    // 3.0.26-beta.6 (stage 5a): one's own name in another one's words (mentioned()); its time «14:32» when it came
    bool mention = false;
    std::string time;
    // 3.0.26-beta.30 (the MCP check 15.12: one's own sent whisper lit «Шепіт 1»): one's own words - a whisper sent,
    // the character's own line near (fromGame), in the party or the guild (markOwn) - no tab's new line
    bool sent = false;
};

struct Texts {
    std::string tabs[6];       // «Усі», «Група», «Гільдія», «Шепіт», «Торг», «Бій»
    std::string from, to;      // «від {1}», «до {1}»
    std::string send, type;    // the empty field's hint: «Enter — надіслати · Tab — канал», «Enter — писати …»
    std::string walk;          // 3.0.18-beta.208: the walk mode's «Ходьба · Enter — писати · ` — вимкнути»
    std::string newer;         // the scrolled history's way back down
    // 3.0.11-beta.240 (the chat concept, stage 1): the commands' hints over the input while «/» is typed - «/p — у
    // групу», «/g — у гільдію», «/w Ім'я — шепіт», «/r — відповісти {1}»
    std::string commands[4];
    // 3.0.26-beta.6 (stage 5a): the own tabs' names (showsOwn's kinds), a tab's «Закрити вкладку», «N нових ↓» by the
    // count's form (1, 2-4, 5 and up - newerText)
    std::string ownTabs[3], closeTab, newOne, newFew, newMany;
    std::string menu[7];      // «Шепнути», «Блокувати шепіт», «Копіювати ім'я»; .244 «Копіювати рядок»
    // 3.0.26-beta.7 (stage 5b): menu 4 «Запросити в групу», 5 «Додати в друзі», 6 «Копіювати вибране»; the blocked
    // list's «Заблоковані…» (the gear's menu), «Розблокувати», «Нікого не заблоковано», «Зачекайте…»
    std::string blocked, unblock, noBlocked, waiting;
    // 3.0.11-beta.243 (the chat concept, stage 4): «Усі»'s filters - «Системні рядки», «Підібране й досвід»,
    // «Оголошення», «Торгівля»; the server's own lines shorter - «Автолут: до {1}», «Автолут вимкнено», «Показ досвіду
    // ввімкнено» / «вимкнено», «Показ зені ввімкнено» / «вимкнено», «Досвід: Base +{1} · Job +{2}»
    std::string filters[4];
    std::string autoloot, autolootOff, expOn, expOff, zenyOn, zenyOff, expGained, noSp;  // .243, 3.0.12-beta.3
    playlimit::Words limit;  // 3.0.24-beta.31: the server's daily play-time limit (core/play_limit)
    std::string notOnline;   // 3.0.24-beta.32: «Character '%s' is not online.» (the party's invite by name) - «{1} …»
    std::string search, searchHint;  // 3.0.11-beta.284: «Пошук», «Шукати в рядках · Esc — закрити»
    // 3.0.26-beta.5 (way B; the owner 13.12: «ок» to «Поруч»): the near channel in the line, the classic look's
    // whisper's field when empty, its list of the ones whispered with when there are none
    std::string nearby, whisperName, noWhispers;
    // 3.0.13-beta.3 (the owner's pick 24 of «50 идей»: «Свои цвета каналов чата»): the party's and the guild's
    // colours, one's own and the others' words in the public chat (0: the game's) - a GM's own colour kept
    uint32_t party = kParty, guild = kGuild, own = 0, others = 0;
};
// 3.0.13-beta.3 (the owner's pick 28 of «50 идей»: «Журнал чата в файл по дням»): [interface] chat_log - a line as
// the log keeps it, «[hh:mm:ss] words ×N»; "" a line the log skips (the fight's)
std::string logLine(const Line& l, int hour, int minute, int second);
// 3.0.13-beta.12 (the owner's pick 21 of «50 идей»: «Длиннее строка чата»): the server takes a line of 70 letters at
// most (uAthena CHATBOX_SIZE; a public one longer is dropped, a whisper cut) - a longer one sent as several, cut at
// spaces, each `most` bytes at most (a word longer than that cut where it must); the game's code page's bytes
constexpr size_t kChatPiece = 68, kChatLongest = 234;
std::vector<std::string> pieces(const std::string& text, size_t most);
// 3.0.13-beta.3: [interface] chat_party, chat_guild, chat_own, chat_others - a colour by its name; "default" (or
// unknown) `fallback`
uint32_t chatColour(const std::string& token, uint32_t fallback);
// 3.0.11-beta.243: «Усі»'s filters - each bit hides one kind there
constexpr int kHideSystem = 1, kHideLoot = 2, kHideAnnounce = 4, kHideTrade = 8;
// The server's own words made short (the autoloot, the shown experience and zeny, «Experience Gained …»); false: as
// they came. A gained experience's line becomes the loot's (its filter, «Бій»)
bool shortSystem(const std::string& text, const Texts& t, Line& out);
// «14:32» for a line `ago` ms old when the day's clock stands at `nowSec` seconds
std::string clock(uint64_t ago, int nowSec);
// 3.0.11-beta.240: the input's own commands - «/p words» the party, «/g words» the guild, «/w Name words» (a name with
// spaces in quotes) a whisper, «/r words» a whisper to the last who whispered; false none of them (the words as typed)
struct Command {
    int mode = 0;          // 0 near, 1 the party, 2 the guild
    std::string whisper;   // the name a whisper goes to; "" none
    std::string words;     // what is sent
};
bool command(const std::string& utf8, const std::string& replyTo, Command& out);
bool commandHints(const std::string& utf8);  // «/», «/p» ... typed and no space yet: the hints shown

uint32_t gameRgb(uint32_t colorRef);  // the game's 0x00BBGGRR as 0xRRGGBB
// 3.0.24-beta.67 (the full check 29.11: «The deal has been canceled.» in the game's pure red on the chat's dark
// ground, 2.39:1; the owner: «реши»): the ground as the check measured it (the chat's card over the world), a
// colour's contrast on it (WCAG's), and a game's colour under the chat's own red's (kRed, 3.8:1) lifted toward
// white till it reads as well - its hue kept; one that reads well left as the game gave it
constexpr uint32_t kGround = 0x444549;
double contrastOnGround(uint32_t rgb);
double contrastOn(uint32_t rgb, uint32_t ground);  // WCAG's, any two colours
// 3.0.27-beta.6 (the laptop's ui check 15.12: the classic look's white icons 2.81 on its blue round buttons - the
// blue at 0.86 over the white line): the round buttons' blue solid, a deeper one under the mouse, the deepest open
struct Fill {
    uint32_t rgb = 0;
    float alpha = 1.0f;
};
Fill roundButton(bool hover, bool open);
// 3.0.25-beta.9 (the desktop check 9.12: the repeat «×5» 2.64:1 - its pill's white ground lightened the chat's under
// its muted letters): the pill's ground darker than the chat's (its rim stays light); over the chat's, as the check sees
// it
constexpr uint32_t kPillRgb = 0x000000;
constexpr float kPillAlpha = 0.3f;
uint32_t pillGround();
uint32_t readable(uint32_t rgb);
// A line's source by where the game's push into its chat (FUN_004db310) returns to in uaRO.exe: the packets'
// handlers; the rest the game's own lines (3.0.26-beta.2: from win/chat_window, the guild's words fixed)
Source sourceOf(uint32_t returnAddress);
// A line the game pushed into its chat (UTF-8), from where it came, in the game's colour
Line fromGame(Source source, const std::string& text, uint32_t colorRef, const Texts& t, uint64_t ms);
// One near selling or buying: «S>», «B>», «WTS», «WTB», «продам», «куплю», «обмін» ...
bool tradeLike(const std::string& utf8);

enum class Tab : uint8_t { All, Party, Guild, Whisper, Trade, Battle };
// 3.0.26-beta.5 (the chat's way B, stage 4; the owner 13.12: «Б», the default «Класичний»): the original's strip, or
// today's card
enum class Look : uint8_t { Classic, Modern };
constexpr int kTabs = 6;
// What a tab shows: «Усі» all but the battle's hits (its kills and pick-ups too), «Торг» one near selling or buying,
// «Бій» the battle's hits, kills, experience and pick-ups
bool shows(Tab tab, const Line& line);
// 3.0.11-beta.242: on «Шепіт» with one chosen - that one's whispers only
bool showsWith(Tab tab, const std::string& person, const Line& line, int hide = 0);
int unreadOn(const Line& line);  // the tab a new line counts on while another one is open; -1 none
// 3.0.26-beta.30: a party's or a guild's line by the character itself (`ownName`, "" unknown) - sent, not new
void markOwn(Line& line, const std::string& ownName);
// 3.0.11-beta.284 (the owner's feature 17): a line with these words (case folded, in its words or its speaker's)
bool matches(const Line& line, const std::string& foldedWords);

// The input's row as the game has it now (its edit's words and caret, its send mode, the whisper's name)
struct Input {
    std::string text;            // UTF-8
    size_t caret = std::string::npos;  // bytes into `text`; npos its end
    bool typing = true;          // the keys go to the chat (the battle mode: after Enter)
    bool battle = false;         // the game's battle mode
    bool walk = false;           // 3.0.18-beta.208: the walk mode (win/walk_mode) - typing after Enter
    int mode = 0;                // 0 near, 1 the party, 2 the guild
    std::string whisper;         // the name the words go to (UTF-8); "" none
    bool whisperFocus = false;   // the name being typed
    bool caretOn = true;         // the caret's blink
    std::string replyTo;         // 3.0.11-beta.240: the last who whispered (UTF-8); "" none
    bool searching = false;      // 3.0.11-beta.284: the field is the search's (Ctrl+F in it): `text` its words
    // 3.0.26-beta.3 (way B, stage 2): the chat's own line - its caret shows while it has the keys (`typing`), empty
    // too; the chosen words' other end (bytes; npos none); «9 / 70» at the field's right ("" none)
    bool own = false;
    size_t anchor = std::string::npos;
    std::string counter;
    // 3.0.26-beta.14 (the owner 13.12: «кнопка микрофон у чата»): the microphone at the line's right ([interface]
    // chat_voice) - `mic` 0 off, 1 starting, 2 listening, 3 stopped by a problem; its bar over the rows' bottom left
    // ("" none: the countdown «Надішлю за 2 с · Esc — скасувати», or why it stopped - `voiceAlert`, in gold)
    bool voice = false;
    int mic = 0;
    std::string voiceBar;
    bool voiceAlert = false;
};

using Measure = std::function<float(const std::string& utf8, float px, bool bold)>;
  // panel::wordsWidth

// A row of the lines' area: its pieces left to right (x from the area's left)
struct Piece {
    std::string text;
    uint32_t rgb = kText;
    bool bold = false, name = false;
    float x = 0, w = 0;
    int line = -1;  // which of the lines given
    int item = 0, mob = 0;  // 3.0.11-beta.244: as its span's
    bool pill = false;      // 3.0.24-beta.55: as its span's - drawn on a ground of its own
    bool mention = false;   // 3.0.26-beta.6: its line's (Line::mention)
};
// 3.0.24-beta.55 (the audit 28.11, CH3: «90×2»): a pill's gap before it and its padding each side, of the text's size
constexpr float kPillGap = 0.4f, kPillPad = 0.35f;
using Row = std::vector<Piece>;
// The lines as rows `width` wide at `px`, broken at spaces (a word wider than a row by its letters); `classic` - their
// words as the game wrote them (Line::classic) where they have them
// 3.0.26-beta.6: `times` - its time («14:32», Line::time) dim before each line's first row
std::vector<Row> wrap(const std::vector<const Line*>& lines, float width, float px, const Measure& m,
                      bool classic = false, bool times = false);
// 3.0.26-beta.4 (the chat's way B, stage 3; my call for the owner's «делай как лучше будет»): an event - the battle's,
// the loot's and experience, the game's short lines - in «Усі» its first row alone, dim, «…» where it was cut
bool eventLine(const Line& l);
std::vector<Row> eventsOneRow(std::vector<Row> rows, const std::vector<const Line*>& lines, float width, float px,
                              const Measure& m);

// 3.0.18-beta.170 (R-CD8KCP: the chat's frame grew from 0.13 to 1.33 ms in three minutes of hunting - each kill,
// pick-up or experience line wrapped all its up to 200 lines again, every word measured): wrap's rows of each line
// kept while it stays the same (its number, its spans' count, its repeats), and the width, the size and the look
// (`generation`) do too - only a new or changed line measured; the lines no longer given let go
class WrapCache {
public:
    std::vector<Row> wrap(const std::vector<const Line*>& lines, float width, float px, const Measure& m,
                          int generation, bool classic = false, bool times = false);

private:
    struct Kept {
        size_t spans = 0;
        int repeat = 0;
        std::vector<Row> rows;
    };
    std::unordered_map<uint32_t, Kept> kept_;
    float width_ = -1, px_ = -1;
    int generation_ = 0;
    bool classic_ = false, times_ = false;
};

// 3.0.26-beta.6 (the chat's way B, stage 5a): what a tab shows - a fixed one, a person's whispers (Tab::Whisper with
// their name), an own tab's kind (showsOwn; -1 none)
struct TabRef {
    Tab tab = Tab::All;
    std::string person;
    int own = -1;
};
// 3.0.26-beta.7 (the chat's way B, stage 5b): a place in the rows - a row (of the rows; -1 none) and a byte of its
// words (its pieces' texts one after another)
struct Spot {
    int row = -1;
    size_t at = 0;
};
struct Show {
    Tab tab = Tab::All;
    int scroll = 0;  // rows up from the newest
    int unread[kTabs] = {};
    int hoverTab = -1, hoverLine = -1;  // the line whose name is pointed at
    bool hoverMode = false, hoverClear = false, hoverNewer = false;
    bool hoverGrip = false;  // 3.0.11-beta.241
    bool hoverBar = false;   // 3.0.11-beta.245
    // 3.0.11-beta.242 (the chat concept, stage 3: «шёпот по собеседникам»): on «Шепіт» the ones whispered with, the
    // latest first, their unread; the one shown ("" all); a name's menu (its line, where; -1 none) and the item pointed
    std::vector<std::string> people;
    std::vector<int> peopleUnread;
    std::string person;
    int menuLine = -1, hoverItem = -1;
    bool menuNamed = true;  // 3.0.11-beta.244: a name's menu (its four), else a line's (copy it alone)
    int hoverLink = 0;      // 3.0.11-beta.244: the link pointed at - a thing's id, a monster's as -id; 0 none
    float menuX = 0, menuY = 0;
    // 3.0.11-beta.243: «Усі»'s filters (kHide*), their menu open, pointed at; the line pointed at (its time), the clock
    int hide = 0;
    bool filtersOpen = false, hoverFilters = false;
    // 3.0.26-beta.7 (stage 5b): the rows' words chosen by the mouse (row -1 none); the blocked list (the server's
    // 0x00d4; «Зачекайте…» while asked) and its pointed parts
    Spot selA, selB;
    std::vector<std::string> blocked;
    bool blockedWaiting = false, hoverBlocked = false;
    int hoverUnblock = -1;
    bool hoverSearch = false;  // 3.0.18-beta.105
    bool hoverFold = false, folded = false;  // 3.0.22-beta.48
    int hoverFilter = -1, hoverRowLine = -1;
    uint64_t nowMs = 0;
    int clockSec = -1;  // the day's seconds now; < 0 no times
    std::vector<uint64_t> lineTimes;  // the rows' lines' ms (as their Line::ms), by the rows' line index
    // 3.0.26-beta.5 (stage 4): the look; the round buttons' list open (0 none, 1 the ones whispered with, 2 the
    // channels) and its item pointed at; ▲ ▼, the whisper's field and the buttons pointed at
    Look look = Look::Modern;
    int popup = 0, hoverPopup = -1;
    bool hasParty = true, hasGuild = true;  // the channels' list: the ones the character lacks dim
    // 3.0.26-beta.6 (stage 5a): the own tabs (showsOwn's kinds, in their order) and the one shown (-1 none); a tab's
    // menu's tab (kPopupTab); the lines come since the view left the newest («N нових ↓»); «+» pointed at
    std::vector<int> ownTabs;
    int ownTab = -1, popupTab = -1, newer = 0;
    // the people's tabs in the order they came (keepPersonTab - a tab never moves), kPersonTabs at most
    std::vector<std::string> personTabs;
    bool hoverAddTab = false;
    bool hoverUp = false, hoverDown = false, hoverNameField = false, hoverWhispers = false, hoverChannels = false;
    bool hoverVoice = false, hoverVoiceBar = false;  // 3.0.26-beta.14: the microphone, its bar
};

struct Layout {
    float s = 1;
    bool quiet = false;  // idle: dimmed to its last lines, no tabs, no input
    int x = 0, y = 0, w = 0, h = 0;  // the picture in the target
    int rows = 0;                     // the lines' rows shown
    float px = 12.5f, rowH = 18;      // the lines' words and rows
    panel::Box glass, tabsRow, lines, input, mode, clear, field, newer;
    panel::Box counter;  // 3.0.26-beta.3: the own line's «9 / 70» at the field's right (w 0: none)
    panel::Box hints;  // 3.0.11-beta.240: the commands' hints over the rows (w 0: none)
    panel::Box grip;   // 3.0.11-beta.241: its top right corner - drags its size
    // 3.0.11-beta.242: a name's menu and its items
    panel::Box menu;
    std::vector<panel::Box> items;
    panel::Box filtersButton, filtersMenu;  // 3.0.11-beta.243
    // 3.0.26-beta.7: the gear's menu's «Заблоковані…»; the blocked list's «Розблокувати», one a name
    panel::Box blockedItem;
    std::vector<panel::Box> popupSide;
    panel::Box searchButton;  // 3.0.18-beta.105: the tabs' row's magnifier, left of the gear (every tab)
    panel::Box foldButton;    // 3.0.22-beta.48: «—» left of the magnifier
    panel::Box bar;  // 3.0.11-beta.245 (the owner: «в чате нету скрола»): the history's scroll bar's track
    std::vector<panel::Box> filters;
    std::vector<panel::Box> tabs;
    // 3.0.26-beta.29: the room round a tab's words (20 px x the scale; less, 8 at the least, in a crowded row) -
    // the words at half of it from the tab's left
    float tabPad = 20;
    // 3.0.26-beta.5 (stage 4, «Класичний»): ▲ ▼ right of the rows, the whisper's name field at the line's left, the
    // two round buttons at its right and their list (w 0: none)
    panel::Box up, down, name, whispersButton, channelsButton, popup;
    std::vector<panel::Box> popupItems;
    Look look = Look::Modern;
    // 3.0.26-beta.6 (stage 5a): what each of `tabs` shows (the fixed six, then the people's, then the own ones); «+»
    std::vector<TabRef> tabRefs;
    panel::Box addTab;
    panel::Box voiceButton, voiceBar;  // 3.0.26-beta.14 (w 0: none)
};
// Its bottom left at (left, bottom) in the target; 3.0.11-beta.241: `width` at scale 1 (kLeast..kMost, by its corner)
constexpr int kWidth = 520, kLeastWidth = 360, kMostWidth = 900, kLeastRows = 4, kMostRows = 20;
constexpr size_t kPopupMost = 8;  // 3.0.26-beta.5: the whisper list's names
// 3.0.26-beta.6: Show::popup's lists - the classic look's round buttons', «+»'s kinds, a person's or own tab's menu
constexpr int kPopupWhispers = 1, kPopupChannels = 2, kPopupAddTab = 3, kPopupTab = 4;
constexpr int kPopupBlocked = 5;  // 3.0.26-beta.7: the blocked list, under «Усі»'s gear
constexpr size_t kPersonTabs = 4;  // the people's tabs at most
// 3.0.26-beta.3 (a player's chat past the screen's left edge, the game 960x540 at 200 %): the width (at scale 1) the
// screen takes - its margins 10 each side at `scale`; under the corner's least if it must
int fitWidth(int width, float scale, int targetWidth);
Layout layout(int left, int bottom, float scale, int rows, bool quiet, const Show& sh, const Input& in, const Texts& t,
              const Measure& m, int width = kWidth);
// 3.0.11-beta.241 (the chat concept, stage 2: «размер мышью»): its corner dragged to (x, y) in the target - the width
// (scale 1) and the rows it gives, its bottom left staying
void sizeTo(const Layout& L, float x, float y, int& width, int& rows);

enum class Part : uint8_t {
    None, Tab, Name, Lines, Mode, Clear, Field, Newer, Body, Grip, Item, Filters, Filter, Link, Bar,
    Search,  // 3.0.18-beta.105: the magnifier - the search opened or closed
    Fold,    // 3.0.22-beta.48: «—» - folded to its newest line, or back
    // 3.0.26-beta.5 (stage 4): ▲ ▼, the whisper's name field, the round buttons, an item of their list
    Up, Down, NameField, Whispers, Channels, Popup,
    AddTab,  // 3.0.26-beta.6: «+» after the tabs - an own tab's list
    Blocked, Unblock,  // 3.0.26-beta.7: the gear's menu's «Заблоковані…», a name's «Розблокувати»
    Voice, VoiceBar    // 3.0.26-beta.14: the microphone; its bar over the rows (why it stopped: Windows' page)
};
// 3.0.11-beta.245: the scroll bar - its thumb for `total` rows (w 0: all of them shown), the scroll (rows up from the
// newest) the cursor's y on its track gives (the thumb's middle there)
panel::Box barThumb(const Layout& L, size_t total, int scroll);
int scrollAt(const Layout& L, size_t total, float y);
// 3.0.22-beta.48 (the owner: «стрелкой вверх мотать историю»): the scroll (rows up from the newest, 0..most) after a
// key - ↑ ↓ a row, PgUp PgDn a page of `rows` (less one), End the newest
enum class ScrollKey : uint8_t { Up, Down, PageUp, PageDown, End };
int scrollBy(int scroll, int most, int rows, ScrollKey key);
// 3.0.23-beta.14 (the owner: «чат работал когда нажимаешь на строку в чате а не когда просто в игре нажимаешь кнопки
// ходьбы»): the game's field always has the keys in play - the chat is «taken up» only by a click on it, Enter on an
// empty line or a letter typed; let go by Enter (sending or on an empty line again), Esc and a click away. Only then
// do ↑ ↓ (its history, the line) go to it - else to walking
// 3.0.26-beta.7: NewMap - a map's start (a wing, an NPC's teleport) lets it go unless words wait in its line
enum class EngageEvent : uint8_t { ClickOnChat, ClickAway, Enter, Escape, Letter, NewMap };
bool engagedAfter(bool engaged, EngageEvent e, bool lineEmpty);
bool arrowsToChat(bool engaged, bool fieldHasKeys);
// 3.0.24-beta.46 (the owner: «чтобы чат хранил историю и кнопки верх вниз в окне чата работали. в строке», «как в
// оригинале»): the lines sent from the chat's line this game, as typed («/p …» too), newest last - ↑ ↓ in the taken-up
// line walk them as the original's line does (the messages scroll by PgUp, PgDn and the wheel); the words being typed
// kept below the newest; until the game closes
constexpr size_t kHistoryLines = 50;
// 3.0.24-beta.47 (the laptop: «Група» chosen with no party - «hi» went to everyone near): the game sends its party or
// guild mode (1, 2) as near words when the character has none. Tab's next channel - the party only in one, the guild
// only in one, then 3: the whisper's name; a line in a mode the character has no such channel for is not sent
int nextChannel(int mode, bool party, bool guild);
// 3.0.27-beta.1 (the owner 15.12: «гильдчат кажется не работает если нажать на вкладку гильдия» - the words typed
// there went to those near): the channel a click on a fixed tab turns the line to - 1 «Група» with a party, 2
// «Гільдія» with a guild (as a person's tab turns it to their whisper); -1 keep it
int tabChannel(Tab tab, bool party, bool guild);
bool canSend(int mode, bool party, bool guild);
class LineHistory {
public:
    void sent(const std::string& line);  // an empty line or the newest again: not kept
    // ↑ (older) or ↓ from the line's words now; false: nothing to change (the oldest, or the line itself)
    bool step(bool older, const std::string& now, std::string& out);
    void typed();  // a letter typed: the walk starts again from the newest, the words as edited the draft
    size_t size() const { return lines_.size(); }

private:
    std::vector<std::string> lines_;
    int at_ = -1;  // -1: the line itself; else the line shown of lines_
    std::string draft_;
};
// 3.0.22-beta.48 (the owner: «одна высота пускай будет свернутый чат максимально»): F10's rows, round - the last the
// chat folded to its newest line (its tabs and its field kept); the tabs' «—» goes there and back
constexpr int kHeights[] = {7, 12, 4, 1};
constexpr int kHeightCount = 4, kFoldedHeight = 3;
// 3.0.11-beta.244: a menu's item - by its place, the action it does (0 whisper, 1 block, 2 copy the name, 3 the line;
// 3.0.26-beta.7: 4 into the party, 5 a friend, 6 the chosen words); their count
int menuAction(const Show& sh, int index);
int menuCount(const Show& sh);
struct Hit {
    Part part = Part::None;
    int index = -1;  // a tab's; a name's line (of the rows' lines)
};
// The rows' first shown and how many (the newest at the bottom, `scroll` rows up)
void shown(const Layout& L, const std::vector<Row>& rows, int scroll, size_t& first, size_t& count);
Hit hitTest(const Layout& L, const std::vector<Row>& rows, const Show& sh, float x, float y);
// 3.0.26-beta.10: a press the chat takes itself - not held by the interface layout (its whole window dragged): its
// corner, its scroll bar, the rows (words chosen by a drag) and the own line; its tabs, buttons and frame move it
bool pressIsChats(Part p);


enum class Align : uint8_t { Left, Right, Center };
struct Words {
    panel::Box box;
    std::string text;  // UTF-8
    uint32_t rgb = kText;
    float px = 12;
    bool bold = false;
    Align align = Align::Left;
    bool top = false;  // 3.0.26-beta.7: a menu's (a name's, the gear's) - the sheet's top layer, over the rows' words
};
std::vector<Words> words(const Layout& L, const std::vector<Row>& rows, const Input& in, const Show& sh,
                         const Texts& t, const Measure& m);
// The field's words as shown (their tail when wider than it, «…» before) and the caret's x from the field's left
std::string fieldText(const Layout& L, const Input& in, const Measure& m, float& caretX);
// 3.0.26-beta.3: the own line's byte nearest to a press at `x` (the panel's pixels) - a letter's start
size_t fieldByteAt(const Layout& L, const Input& in, const Measure& m, float x);

std::string grouped(long long n);  // 6 140, 1 288

// 3.0.18-beta.32 (uaUI's chat): what paint() decides beyond the layout - each tab's unread badge (w 0 none), the
// channel chip's colour and its chevron, the caret (the name's or the words'), the scroll's thumb, the underlines of
// the name or the link pointed at
struct Underline {
    panel::Box box;
    uint32_t rgb = 0;
};
struct View {
    std::vector<panel::Box> badges;
    uint32_t chipRgb = 0, caretRgb = 0;
    panel::Box chevron, caret, thumb;
    panel::Box chosen;  // 3.0.26-beta.3: the own line's chosen words
    std::vector<panel::Box> selection;  // 3.0.26-beta.7: the rows' chosen words, a box a row
    std::vector<Underline> underlines;
    std::vector<panel::Box> pills;  // 3.0.24-beta.55: the repeats' grounds on the rows shown
    // 3.0.26-beta.5 (stage 4, «Класичний»): the chip's dot in the colour the line will be in
    panel::Box dot;
    uint32_t dotRgb = 0;
    std::vector<Underline> popupDots;  // the channels' list: each one's dot
    // 3.0.26-beta.6 (stage 5a): a mention's gold mark at its rows' left and their light ground
    std::vector<panel::Box> mentions, mentionTints;
};
View view(const Layout& L, const std::vector<Row>& rows, const Input& in, const Show& sh, const Texts& t,
          const Measure& m);
// 3.0.26-beta.5 (stage 4): a round button's list's words - over all else (the sheet's top), apart from words()
std::vector<Words> popupWords(const Layout& L, const Input& in, const Show& sh, const Texts& t);

// ---- 3.0.26-beta.6 (the chat's way B, stage 5a; the owner 13.12: the ten modern ones «надо») ----
// The tab `i` of the layout shown now (a person's: theirs; «Шепіт» with none of the people's lit; an own tab's kind)
bool tabOn(const Layout& L, const Show& sh, size_t i);
// An own tab's kind: 0 the system's lines, 1 the picked up and experience, 2 the announcements (the trade's is «Торг»)
bool showsOwn(int kind, const Line& l);
std::vector<int> addable(const Show& sh);  // the kinds «+» still offers, in their order
// One whispered with: their tab after the others (never moved, so a click never lands on another one's); full - the
// one whispered with longest ago (by `people`, the latest first) gives its place, never the one `shown`
void keepPersonTab(std::vector<std::string>& tabs, const std::vector<std::string>& people, const std::string& who,
                   const std::string& shown);
// One's own name a whole word (any case, a letter neither side) in another one's words - the public's, the party's,
// the guild's (a whisper is to one already, one's own line and the game's never)
bool mentioned(const Line& l, const std::string& ownName);
// «N нових ↓»: the row at the view's bottom (its line's serial, its row in that line; serial 0 - at the newest, none)
// and the scroll that keeps it there in the rows made again
struct Anchor {
    uint32_t serial = 0;
    int k = 0;
};
Anchor anchorOf(const std::vector<Row>& rows, const std::vector<uint32_t>& serials, int scroll);
int scrollTo(const Anchor& a, const std::vector<Row>& rows, const std::vector<uint32_t>& serials, int fallback);
std::vector<uint32_t> serialsOf(const std::vector<const Line*>& lines);
std::string newerText(int count, const Texts& t);  // «↓» alone at none

// ---- 3.0.26-beta.7 (the chat's way B, stage 5b; the owner 13.12: the ten modern ones «надо») ----
std::string rowText(const Row& row);  // its pieces' texts one after another
// The place under (x, y), the chat's own: above the rows - the first shown one's start; below - the last one's end;
// the nearest letters' edge by `m`
Spot spotAt(const Layout& L, const std::vector<Row>& rows, int scroll, float x, float y, const Measure& m);
// The words between two places (either order) as they read: a line's rows one after another (their spaces kept, a
// long word's pieces joined), «\n» between lines; the spaces at a line's end dropped
std::string selectedText(const std::vector<Row>& rows, Spot a, Spot b);
bool hasSelection(const Show& sh);  // words chosen (two places apart)
// 3.0.26-beta.15: the keys walk (the walk mode's or the battle mode's, typing closed) - the classic line grey, «Ходьба»
// in it; not while the whisper's name field has them (the game's focus there: they type the name)
bool keysWalk(const Input& in);
// 3.0.26-beta.27 (the MCP check 15.12: the walk mode swallowed the letters typed into the whisper's name field): where
// the game's focus is - nowhere, the chat's words line, its whisper's name field, another field of the game's
enum class Focus { None, Words, Name, Other };
// The world's keys (walking, Space acting, the arrows, the 3D view's) - with no field's focus or the words line's alone;
// the name field keeps its letters, Space and arrows, as the game's other fields do
bool worldKeys(Focus f);
// Tab or the chip out of the whisper's name field: with a name in it the words for that person come next - the walk
// mode's typing opened (as a click on a name opens it); an empty one goes back near, the keys walking
bool typeAfterName(const Input& in);
// A row as its line's serial and its row in that line (Anchor) and back (-1 gone) - the chosen words' ends kept
// while the rows are made again
Anchor anchorAt(const std::vector<Row>& rows, const std::vector<uint32_t>& serials, int row);
int rowOf(const Anchor& a, const std::vector<Row>& rows, const std::vector<uint32_t>& serials);

}  // namespace uagfx::chatpanel
