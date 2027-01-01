#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "core/guild_skills.hpp"
#include "core/guild_tabs.hpp"
#include "core/window_spots.hpp"

namespace uagfx::guildcard {

// 3.0.11-beta.165 (task 6 of the remaining windows: the guild, Alt+G): the game's guild window (each of its tabs a
// UI window of its own, 0x3C-0x41) drawn by the driver; ✕ the game's close (6 / 0x87). 3.0.22-beta.26
// (docs/superpowers/plans/2026-11-19-guild-window.md - the tester: «а ГІ можливо також картинки скілів»; the owner:
// «все делай»): rebuilt as «Навички» is - a head, six tabs underlined, a list with a side panel, a foot. The parts that
// need no Windows: the tabs' views (what each shows, from the game's guild object, its members' list and the server's
// packets), what of the window fits the screen.
constexpr int kWindows = 6;
constexpr uint32_t kFirstAt = 0x170;  // the manager's place of the first of them (4 apart)
enum class Tab : uint8_t { Info, Members, Positions, Skills, Expelled, Notice };
// 3.0.11-beta.210: a click switches the game's own tab (its message 0x45; the game checks the rights, 0x0168 bits)
constexpr int kTabs = 6, kTabMsg = 0x45;
// 3.0.27-beta.4 (the owner 15.12: «делай на своих пакетах, чтобы не зависить от старого интерфейса»): the game's own
// guild windows never shown while the card is on - its positions and members edited on the card by our own packets
bool allowed(int tab, uint32_t rights);  // members 1, positions 2, expelled 0x10, the notice 0x80
// 3.0.22-beta.26: the master's rights (0xD7) hold the notice's 0x80, a member's (0x57) do not
constexpr uint32_t kMasterRight = 0x80;
inline bool isMaster(uint32_t rights) { return (rights & kMasterRight) != 0; }

struct Info {
    std::string name, master, territory;  // UTF-8
    int level = 0, members = 0, most = 0, average = 0, tax = 0;
    long long exp = 0, nextExp = 0;
};
struct Member {  // as the game keeps them (its list: +0 the account, +4 the character)
    std::string name, title, job;  // UTF-8
    int level = 0;
    bool online = false;
    uint32_t account = 0, character = 0;
};
// .271: the server's notice: its subject up to 59 bytes, its body up to 119 (the game's code page)
constexpr size_t kSubjectMost = 59, kBodyMost = 119;
// The castles in the server's words (msg 300 + N: «None Taken», «Two Castles», «Total Domination» - all 24); -1 other
int castles(const std::string& territory);

// The window's words (strings.cpp's, uk/ru/en; «{1}» filled)
struct Texts {
    std::string title, hotkey, tabs[kTabs], sub, none;
    // «Інформація»
    std::string infoSub, expLine, master, average, castles, yourTax, yourTaxValue, allies, enemies, notice, gifts;
    std::string nearMaster, warOnly, online, offline, allMembers;
    // «Учасники»
    std::string search, count, colName, colJob, colLevel, colPosition, colGiven, inGame, away, position, given;
    std::string givenValue, whisper, party, friendly, expel, membersHints;
    // 3.0.27-beta.4: one's own leaving; the foot's asking line - its words, the reason's hint, the two buttons
    std::string leave, expelAsk, leaveAsk, reasonHint, expelDo, leaveDo;
    // «Посади»
    std::string colRights, colTax, colPeople, invite, expelRight, noRights, folded, edit, peopleOn;
    std::string posName, taxHint, masterRights;  // 3.0.27-beta.4: the master's position editor
    // 3.0.27-beta.4: an alliance or an enmity ended by the master - asked at the foot; the hint under them
    std::string breakAllyAsk, breakEnemyAsk, breakAllyDo, breakEnemyDo, relationHint;
    // 3.0.27-beta.4: the master's emblem from the game's emblem folder - the head's button, the foot's question, the
    // list's lines
    std::string emblemWord, emblemAsk, emblemDo, emblemNone, emblemDir, emblemSize, emblemNotBmp, emblemBig;
    std::string emblemMore;  // «Ще {1} — прокрутіть коліщатком»
    std::string positionNumber;  // 3.0.27-beta.2: «Посада {1}», a position with no name
    // «Навички»
    std::string groups[guildskills::kGroups], groupsMore[guildskills::kGroups], kinds[3], sp, lines[14], about[14];
    std::string levelsLabel, youLabel, youNear, whereLabel, coolLabel, needsLabel, whereAura, whereWar, coolShared;
    std::string ready, wait, use, raiseTo, places, need, points, memberFoot, skillHints, whoRaises, whoRaisesText;
    std::string coolRow, levelOf;  // «перезарядка, ще {1}», «рівень {1} з {2}»
    // «Вигнані», «Оголошення»
    std::string expelledHead, account, reason, fieldTitle, fieldBody, save, cancel, editHint, counter, preview;
    std::string previewNote, noticeEmpty;
    // the controller's words
    std::string padTabs, padPick, padUse, padRaise, padAssign, padClose, padActions;
    // 3.0.22-beta.27: no guild
    std::string noGuild, noGuildSub, join, joinText, make, makeText;
};

enum class Sort : uint8_t { Online, Level, Position, Given };
enum class Part : uint8_t {
    None, Body, Title, Close, Tab, Skill, Plus, Use, Raise, Member, Head, Search, Action, Position, Edit, Expelled,
    Field, Save, Cancel, AllMembers,
    MembersBar,  // 3.0.23-beta.15: the members' scroll bar (pressed and dragged)
    // 3.0.27-beta.4: the master's position box on a member's card and a position in its list (the index: its id); the
    // foot's asking line - the reason's field, «Вигнати» / «Вийти», «Скасувати»
    PickBox, Pick, AskField, AskYes, AskNo,
    // the master's position editor - a right's pill (0 invite, 1 expel), the tax's «–» (0) and «+» (1); the folded
    // positions' line (unfolds them)
    Toggle, Step, Unfold,
    Ally, Enemy,  // an ally's or an enemy's name on «Інформація» (the master's: ends it) - the index its guild's id
    Emblem, EmblemFile, EmblemDir  // the master's «Емблема…», a picture of the folder (its index), the folder opened
};
// 3.0.27-beta.4: the master's position editor on «Посади» - the position (-1 none), its name typed (UTF-8), the rights
// and the tax as changed, the field typed into (0 the name, 1 the tax)
struct PositionEdit {
    int id = -1;
    std::string name;
    bool invite = false, expel = false;
    int tax = 0, field = 0;
};
constexpr int kTaxMost = 50;      // the server's guild_exp_limit (uAthena's battle config)
int taxBy(int tax, int by);       // «–» / «+»: within 0-50
int taxTyped(int tax, int digit);  // a digit typed after it (kept as it was past 50)
// 3.0.27-beta.4 (the owner 15.12: «делай на своих пакетах»): what the window's foot asks before our own packet - a
// member's expelling (0x015b), one's own leaving (0x0159)
// Ally / Enemy: ended by 0x0183 (asked: the guild); Emblem: set by 0x0153 (asked: the emblem folder's picture)
enum class Ask : uint8_t { None, Expel, Leave, Ally, Enemy, Emblem };
struct Hit {
    Part part = Part::None;
    int index = -1;
    bool operator==(const Hit& o) const { return part == o.part && index == o.index; }
    bool operator!=(const Hit& o) const { return !(*this == o); }
};
constexpr Hit kGround{Part::Body, -1};  // where nothing else of it is
using Layout = panel::Spots<Hit>;
// What the player changed and what is under the mouse
struct Show {
    Tab tab = Tab::Info;
    uint32_t rights = 0xFF;
    bool pad = false, sony = false;
    int skill = 10000;         // the chosen skill (its id)
    uint32_t member = 0;       // the chosen member (its character), 0 the first
    int position = -1, expelled = 0;
    int first[kTabs] = {};     // each tab's first row shown
    Hit hover;
    bool editing = false;      // .271: the notice edited - its fields (UTF-8), the one typed into, the caret
    std::string subject, body;
    int field = 0;
    bool caret = true;
    std::string search;        // «Учасники»: the search, typed into while `typing`
    bool typing = false;
    bool all = false;          // 3.0.29-beta.58: Ctrl+A - the field typed into, all its words chosen
    Sort sort = Sort::Online;
    int coolMs = 0;            // the four war skills' shared cooldown left
    std::string me;            // the player's name (UTF-8)
    // 3.0.27-beta.4: the master's position list open on the card; asked at the foot - what, about whom (its
    // character), the reason typed (UTF-8)
    bool picking = false;
    Ask ask = Ask::None;
    uint32_t asked = 0;
    std::string reason;
    PositionEdit pos;       // the master's position editor
    bool unfolded = false;  // «Ще N посад без людей» pressed: every position shown
    bool emblems = false;   // the master's emblem list open on «Інформація»
};

// 3.0.27-beta.4: a picture of the game's emblem folder (<client>\emblem\*.bmp) - its size (0: not a BMP read; -1: too
// big a file to read), its bytes packed (the game's own window takes 24 x 24 only, the server 2000 packed bytes at
// most)
struct EmblemFile {
    std::string name;  // UTF-8
    int width = 0, height = 0;
    size_t packed = 0;
    bool fits() const { return width == 24 && height == 24 && packed > 0 && packed <= guildtabs::kEmblemMost; }
};
EmblemFile emblemFile(const std::string& name, const std::string& bytes);
struct EmblemV {
    int id = 0;
    std::string name, line;
    std::string picture;  // the window's source for it (the Windows side's)
    float side = 0;
    bool fits = false, hot = false;
};

// At scale 1: 760 wide, the body 558 high; a member's row 28 (17 shown), a position's 26 (all 20 unfolded), an expelled
// one's 30 (17 shown) - 3.0.27-beta.7 (the laptop 15.12: at 125 % the window covered the bar's F5-F9; the owner's
// «делай» 16.12): 17 members' rows, not 20 (the body 642 before)
constexpr float kWide = 760, kBodyH = 558;
constexpr float kHigh = kBodyH + 46 + 32 + 8 + 8 + 41 + 4;  // its head, tabs, gaps and foot
// Where it stands till the player moves it, in shares of the screen's room left free: over the hotbar's cells
constexpr float kFirstX = 0.93f, kFirstY = 0.34f;
constexpr int kMemberRows = 17, kPositionRows = 16, kExpelledRows = 17;
constexpr int kEmblemRows = 12;  // 3.0.27-beta.4: the master's emblem list (the wheel from Show::first[Info])
// 3.0.23-beta.15 (a tester: «окно огромне і навіть кінця низу немає»): `scale` made smaller where the window would be
// taller (or wider) than the screen (a margin kept) - its bottom and its corner on the screen
float fitScale(int targetW, int targetH, float scale);

// What it is drawn from, as one number (core/hash64 Key64): another - its words said again. What the server's packets
// said is counted by the window itself
uint64_t keyOf(const Info& g);
uint64_t keyOf(const std::vector<Member>& members);
uint64_t keyOf(const Show& sh);

// ---- the tabs' views (what uikit guild shows)
struct FootV {
    std::string left;
    bool gold = false;
    std::vector<std::string> hints;              // the mouse's
    std::vector<std::pair<int, std::string>> pad;  // a controller's: padglyph::Button, its words
};
struct SkillRowV {
    int id = 0;
    std::string group, groupMore;  // over the first of a group
    std::string aegis, name, kind, info, level;
    bool active = false, locked = false, learned = false, focus = false, hot = false, plus = false, plusHot = false;
    std::vector<int> dots;  // 1 learned, 0 not (none past 5)
};
struct LevelV {
    std::string n, what;
    bool now = false;
};
struct NeedV {
    std::string what;
    bool met = false;
};
struct SkillSideV {
    int id = 0;
    std::string aegis, name, kind, about, you, where, cool, wait, raiseWord, useWord, who;
    bool active = false, ready = false, use = false, useOff = false, raise = false, useHot = false, raiseHot = false;
    std::vector<LevelV> levels;
    std::vector<NeedV> needs;
    // its labels: «Вам зараз», «Рівні», «Де діє», «Перезарядка», «Потрібно», «Хто піднімає»
    std::string youLabel, levelsLabel, whereLabel, coolLabel, needsLabel, whoLabel;
};
struct SkillsView {
    std::vector<SkillRowV> rows;
    SkillSideV side;
};
SkillsView skillsView(const std::vector<guildskills::Row>& rows, const Show& sh, const Texts& t, bool master);

struct FactV {
    std::string label, value;
    bool dot = false;
};
struct GiftV {
    std::string aegis, what, from;
};
struct PersonV {
    std::string name, job;
};
struct RelationV {  // 3.0.27-beta.4: an ally or an enemy - its guild's id and name, under the master's mouse
    int id = 0;
    std::string name;
    bool hot = false;
};
struct InfoView {
    std::string name, sub, expLine;
    std::string alliesLabel, enemiesLabel, noticeLabel, giftsLabel, allWord, none;
    float expShare = 0;  // 0..1
    std::vector<FactV> facts;
    std::vector<RelationV> allies, enemies;
    bool alliances = false;  // the server's list seen
    bool canBreak = false;   // 3.0.27-beta.4: the master's - each pressable, the hint under them
    std::string relationHint;
    // 3.0.27-beta.4: the master's «Емблема…» and its list (the folder empty: said so; the folder's own row last)
    bool canEmblem = false, emblemHot = false, picking = false, dirHot = false;
    std::string emblemWord, emblemNone, emblemDir, emblemMore;
    std::vector<EmblemV> emblems;
    std::string subject, body;
    std::vector<GiftV> gifts;
    std::string onlineHead, offline;
    std::vector<PersonV> online;
};
InfoView infoView(const Info& g, const std::vector<Member>& members, const guildtabs::Data& d,
                  const std::vector<guildskills::Row>& skills, const Show& sh, const Texts& t,
                  const std::vector<EmblemFile>& emblems = {});

struct MemberRowV {
    uint32_t character = 0;
    std::string name, job, level, position, given;
    bool online = false, focus = false, hot = false, me = false;
};
struct HeadV {
    std::string name;
    bool on = false, hot = false;
};
// A member's actions on its card (the hit's index): «Написати», «Запросити в групу», «У друзі»; 3.0.27-beta.4:
// «Вигнати з гільдії…» for one whose position may expel, one's own «Вийти з гільдії…» (the position: the card's box)
enum class Act : uint8_t { Whisper, Party, Friend, Expel, Leave };
constexpr int kActs = 5;
constexpr uint32_t kAllActs = 0x1F;
// 3.0.27-beta.2: what each action does; 3.0.27-beta.4: the expelling and the leaving asked at the foot first (the
// game's members' window no more)
enum class Does : uint8_t { Nothing, Whisper, PartyInvite, FriendRequest, AskExpel, AskLeave };
Does doesFor(Act a);
struct PickV {  // 3.0.27-beta.4: a position in the master's list - its id, name, rights and tax; the member's own now
    int id = 0;
    std::string name, line;
    bool on = false, hot = false;
};
struct CardV {
    bool shown = false, online = false, master = false;
    std::string name, sub, position, given;
    std::vector<std::pair<int, std::string>> actions;  // Act, its words
    int hotAction = -1;
    // 3.0.27-beta.4: the master's position box (another's card, not the master's own) - open, under the mouse
    bool canPick = false, picking = false, pickHot = false;
    std::vector<PickV> picks;
};
struct MembersView {
    std::string count, searchWord, placeholder, positionLabel, givenLabel;
    std::vector<HeadV> heads;  // the columns: name, class, level, position, given (a click sorts)
    std::vector<MemberRowV> rows;
    int total = 0;  // the list's length (searched), for the scroll
    int first = 0;  // 3.0.23-beta.15: the first row shown
    CardV card;
};
// The members in the list's order (sorted, searched): their indices into `members`
std::vector<size_t> memberOrder(const std::vector<Member>& members, const guildtabs::Data& d, const Show& sh);
// `acts`: the actions the window can do now (1 << Act)
MembersView membersView(const Info& g, const std::vector<Member>& members, const guildtabs::Data& d, const Show& sh,
                        const Texts& t, bool master, uint32_t acts = kAllActs);

struct PositionRowV {
    int id = 0;
    std::string name, tax, people;
    std::vector<std::string> rights;
    bool focus = false, hot = false;
};
struct PositionsView {
    std::vector<HeadV> heads;  // «Посада», «Права», «Податок», «Людей»
    std::vector<PositionRowV> rows;
    std::string folded;
    std::string sideName, sideRights, sideTax, sidePeople, editWord, noRights, rightsLabel, taxLabel;
    bool canEdit = false, editHot = false, foldHot = false;
    // 3.0.27-beta.4: the master's editor - the name and its letters counted, the rights (the master's own fixed), the
    // tax; which part is under the mouse
    bool editing = false, rightsFixed = false, invite = false, expel = false, caret = false;
    bool inviteHot = false, expelHot = false, minusHot = false, plusHot = false, saveHot = false, cancelHot = false;
    int field = 0;
    std::string editName, editTax, nameCount, nameLabel, inviteWord, expelWord, saveWord, cancelWord, hint, taxHint;
    std::string fixedNote;
};
// `nameBytes`: the edited name's length in the game's letters (its count against the server's 23)
PositionsView positionsView(const guildtabs::Data& d, const Show& sh, const Texts& t, size_t nameBytes = 0);
// The position the side shows: the one chosen if listed (folded ones not), the first listed otherwise; -1 none
int chosenPosition(const guildtabs::Data& d, const Show& sh);

// 3.0.27-beta.4: the foot's asking line (the mock-up's fig. 3 on /docs/guild/) - «Вигнати Oren?» or «Вийти з гільдії
// «Grona»?», the reason typed (its hint while empty), the two buttons and which is under the mouse; none once the one
// asked about is gone from the list
struct AskV {
    bool shown = false, caret = false, fieldHot = false, yesHot = false, noHot = false;
    bool field = false;  // the reason's field (the expelling, the leaving; an alliance's end takes none)
    std::string title, reason, placeholder, yes, no;
};
AskV askOf(const Info& g, const std::vector<Member>& members, const guildtabs::Data& d, const Show& sh,
           const Texts& t, const std::vector<EmblemFile>& emblems = {});

struct ExpelledRowV {
    std::string name, reason;
    bool focus = false, hot = false;
};
struct ExpelledView {
    std::string head, accountLabel, reasonLabel, nameLabel, none;
    std::vector<ExpelledRowV> rows;
    std::string sideName, sideAccount, sideReason;
};
ExpelledView expelledView(const guildtabs::Data& d, const Show& sh, const Texts& t);

struct NoticeView {
    std::string subject, body, subjectCount, bodyCount;  // the fields' words while edited; the notice's otherwise
    std::string fieldTitle, fieldBody, hint, previewLabel, previewNote, saveWord, cancelWord, editWord, label, none;
    bool editing = false, canEdit = false, empty = false;
    int field = 0;
    bool caret = false, saveHot = false, cancelHot = false, editHot = false;
};
NoticeView noticeView(const guildtabs::Data& d, const Show& sh, const Texts& t, size_t subjectBytes, size_t bodyBytes);

// `write`: the chosen member is in the game and not the player - the controller's A writes to them (3.0.29-beta.59)
FootV footOf(const Show& sh, const Texts& t, int points, bool master, bool write);
std::string fmt(const std::string& pattern, const std::vector<std::string>& values);  // {1}, {2}... filled

// 3.0.19-beta.1 (the testers: «не видно значок ГІ твоеї»): the guild's emblem from the game's own file
// (<client>\_tmpEmblem\<server>_<guild id>_<emblem id>.ebm, written by uaRO.exe's FUN_0063aab0 from the packet
// 0x0152: the BMP zlib-packed as the server keeps it; a plain BMP taken too) - side x side ARGB, its magenta
// (255, 0, 255, the game's key) see-through, made bigger pixel for pixel; empty when it is not one
std::vector<uint32_t> emblemPixels(const std::string& file, int side);

}  // namespace uagfx::guildcard
