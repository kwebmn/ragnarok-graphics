#include "win/walk_mode.hpp"
#include "win/ui_field.hpp"
#include "win/chat_window.hpp"

#include <windowsx.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

#include "core/key_binds.hpp"
#include "core/chat_panel.hpp"
#include "core/item_packets.hpp"
#include "core/chat_keys.hpp"
#include "core/chat_line.hpp"
#include "core/chat_match.hpp"
#include "core/server_lines.hpp"
#include "core/voice_line.hpp"
#include "core/voice_model.hpp"
#include "core/ui_chime.hpp"
#include "core/ui_icons.hpp"
#include "core/settings/search.hpp"
#include "core/hotbar_panel.hpp"
#include "core/layout.hpp"
#include "core/settings/strings.hpp"
#include "core/ui_style.hpp"
#include "pad/win/game_window.hpp"
#include "win/context.hpp"
#include "win/client_tables.hpp"
#include "win/code_page.hpp"
#include "win/game_camera.hpp"
#include "win/game_memory.hpp"
#include "win/hud_edit.hpp"
#include "win/item_net.hpp"
#include "win/log.hpp"
#include "win/open_page.hpp"
#include "win/options_card.hpp"
#include "win/voice_input.hpp"
#include "win/part_marks.hpp"
#include "win/map_start.hpp"
#include "win/minimap_proto.hpp"
#include "win/npc_talk.hpp"
#include "win/paths.hpp"
#include "win/picture_draw.hpp"
#include "win/real_ddraw.hpp"
#include "win/sound_hook.hpp"
#include "win/social_card.hpp"
#include "win/reference_load.hpp"
#include "win/reference_window.hpp"
#include "win/target_card.hpp"
#include "win/ui_cost.hpp"
#include "win/uaui.hpp"
#include "win/ui_sheet.hpp"
#include "win/window_input.hpp"
#include "win/window_stack.hpp"
#include "win/words.hpp"

namespace uagfx::win::chatwin {
namespace {

namespace cp = uagfx::chatpanel;

// uaRO.exe's: the windows' manager's message (FUN_004db310 - ECX the manager, the message, the words, their colour
// 0x00BBGGRR (0 white), one more; ret 0x10): 1 and 0x14 a line into the chat; its first bytes, whole instructions
constexpr uint32_t kPush = 0x4DB310;
const uint8_t kPushCode[] = {0x55, 0x8B, 0xEC, 0x6A, 0xFF};  // push ebp; mov ebp, esp; push -1
using PushFn = int(__attribute__((thiscall)) *)(uint32_t manager, int msg, const char* text, int colour, int more);

// Its callers by where they return to: core/chat_panel sourceOf (3.0.26-beta.2: the guild's words fixed)

// The windows' manager: its chat window (UI window 1, its class's vtable; its place the manager keeps at +4, +8 and
// whether the player shows it at +0x10), the control with the keys (+0x6C, FUN_004ce510 gives them); a window's shown
// flag and place, the chat window's Move (vtable + 0x18, FUN_0045e880); its edits - the words (+0x68, 70 letters) and
// the whisper's name (+0x6C): GetText FUN_00443300 (while it has the keys the IME's words into it first), the caret
// after it at +0x4C (the IME's +0x48), SetText at the name's vtable + 0x98 (FUN_00446210); the send mode DAT_00772d60
// (0 near, 1 the party, 2 the guild), the battle mode and its typing
constexpr uint32_t kWindowMgr = 0x727ED8, kChatAt = kWindowMgr + 0x84, kChatClass = 0x697D78;
constexpr uint32_t kSavedX = kWindowMgr + 4, kSavedY = kWindowMgr + 8, kShownChoice = kWindowMgr + 0x10;
constexpr uint32_t kFocus = kWindowMgr + 0x6C, kSetFocus = 0x4CE510;
constexpr uint32_t kShown = 0x38, kRect = 0x14, kMoveSlot = 0x18, kMove = 0x45E880;
constexpr uint32_t kWordsEdit = 0x68, kNameEdit = 0x6C, kWordsClass = 0x696438, kNameClass = 0x696394;
constexpr uint32_t kGetText = 0x443300, kCaretAt = 0x4C, kSetTextSlot = 0x98, kSetText = 0x446210;
// 3.0.13-beta.12: the words' field's own SetText (its class 0x696438's vtable + 0x98) - not the name's 0x446210: the
// checks for that one on the words' field never passed (the «/p» line and the menu's «/ex» left the field as it was)
constexpr uint32_t kSetTextWords = 0x4431C0;
constexpr uint32_t kMode = 0x772D60, kBattle = 0x772D54, kTyping = 0x772D58;
// The character's account, the session's skills (a list: a node's next at +0, its SKILL_INFO at +8 - its id +4, its
// name +0x1C, FUN_00642860)
constexpr uint32_t kOwnAccount = 0x771F7C, kSkills = 0x771148 + 0x2D8;
constexpr int kAway = -4000;  // the game's chat window's x while the new one shows
using GetTextFn = const char*(__attribute__((thiscall)) *)(uint32_t edit);
using SetTextFn = void(__attribute__((thiscall)) *)(uint32_t edit, const char* text);
using SetFocusFn = void(__attribute__((thiscall)) *)(uint32_t manager, uint32_t control);
using MoveFn = void(__attribute__((thiscall)) *)(uint32_t window, int x, int y);

constexpr size_t kMostLines = 400, kMostBattle = 300, kMostPending = 512, kMostNodes = 512;
constexpr ULONGLONG kQuietMs = 12000, kBlinkMs = 530, kKillExpMs = 2500, kHitKeepMs = 20000;
constexpr ULONGLONG kServerExpMs = 120000;  // 3.0.12-beta.3

struct Raw {
    std::string text;
    uint32_t colour = 0;
    cp::Source source = cp::Source::Other;
    ULONGLONG ms = 0;
    std::string who;  // 3.0.26-beta.4: its packet's speaker (the game's bytes) - a whisper's second row has no head
};

struct State {
    uisheet::Sheet sheet;  // 3.0.18-beta.32: the chat drawn by uaUI
    int sheetGen = 0;
    bool sheetShown = false;
    bool on = false, shown = false, moved = false, forced = false, oldTold = false, folded = false;
    bool overChat = false;  // 3.0.22-beta.48: the pointer over it (its keys scroll the history)
    bool overRows = false;  // 3.0.26-beta.10: over its rows (the key hints' drag line)
    cp::LineHistory history;  // 3.0.24-beta.46: the lines sent this game - ↑ ↓ in the taken-up line (as the original)
    bool engaged = false;   // 3.0.23-beta.14: taken up (cp::engagedAfter) - only then ↑ ↓ are its
    int heightBefore = 0, rowsBefore = 0;  // 3.0.22-beta.48: «—»'s way back
    int backTold = 0, backLen = -1;        // 3.0.22-beta.48: Backspace watched (the owner's «выпадает с чата»)
    bool backFocus = false;
    ULONGLONG backAt = 0;
    bool inputTold = false, swallowTab = false;
    bool widthTold = false;  // 3.0.18-beta.216 (R-JPMWSD): the input's two widths told once
    unsigned swallowChar = 0;
    int pasteTold = 0;  // 3.0.18-beta.84: Ctrl+V/C/X's control character, not into the game's field
    bool searching = false;  // 3.0.11-beta.284 (the owner's feature 17): Ctrl+F in the field - its words the search's
    std::string search;      // UTF-8
    WPARAM skipChar = 0;     // the character a key the search took makes next
    unsigned codePage = 0;
    std::vector<Raw> pending;
    std::deque<cp::Line> lines, battle;
    uint64_t version = 0;
    uint32_t serials = 0;     // 3.0.18-beta.170: each line's own number (the wrap cache's key)
    cp::WrapCache wrapCache;  // 3.0.18-beta.170 (R-CD8KCP): the lines' rows kept - a new or changed one alone wrapped
    ULONGLONG lastLine = 0;
    cp::Show show;
    int height = 0;
    cp::Input input;
    float k = 0, scale = 1;
    int targetW = 0, targetH = 0;
    cp::Layout layout;
    std::vector<const cp::Line*> rowLines;  // valid while `version` is the rows' own (a line out of the store after)
    uint64_t rowsVersion = 0;
    std::vector<cp::Row> rows;
    std::string rowsKey, key;
    std::string rowsTab;  // 3.0.26-beta.6: the rows' tab (the view kept only within one)
    int anchorTold = 0;
    panel::Picture picture;
    uint32_t texture = 0;
    int texW = 0, texH = 0;
    bool upload = false;
    std::map<uint32_t, ULONGLONG> hitAt;  // the monsters the character hit, when
    uint32_t exp[3] = {0, 0, 0};
    bool expKnown[3] = {false, false, false};
    cp::Line* killLine = nullptr;
    // 3.0.12-beta.3 (a player's screenshot: «Досвід: Base +19 950 · Job +25 110» and then «Base EXP +19 950», «Job
    // EXP +25 110»): the server tells the experience itself (@showexp) - when it last did; ours not added meanwhile
    ULONGLONG serverExpAt = 0;
    bool log = false;  // 3.0.13-beta.3: [interface] chat_log
    bool longLines = true;  // 3.0.13-beta.12: [interface] long_chat
    int longTold = 0;
    int logTold = 0;
    std::string coloursKey;  // 3.0.13-beta.3: [interface] chat_* colours
    uint32_t party = cp::kParty, guild = cp::kGuild, own = 0, others = 0;
    int serverExpTold = 0;
    ULONGLONG killAt = 0;
    std::map<uint16_t, std::string> skillNames;
    int linesTold = 0, clicksTold = 0;
    int tabChannelTold = 0;  // 3.0.27-beta.1: a tab turned the line's channel
    // 3.0.11-beta.240 (the chat concept, stage 1): the last who whispered (/r), a command's channel and whisper to put
    // back once its words are sent, how long the chat stays lit when idle ([interface] chat_fade; 0 always)
    std::string replyTo;
    bool restoreOn = false;
    int restoreMode = 0;
    std::string restoreName;
    ULONGLONG restoreAt = 0;
    ULONGLONG fadeMs = 12000;
    int commandsTold = 0;
    // 3.0.11-beta.241 (the chat concept, stage 2): its size by its corner - the width at scale 1, the rows (0: F10's),
    // being dragged, read once
    int width = cp::kWidth, customRows = 0;
    bool sizing = false, sizeRead = false;
    std::map<std::string, int> personUnread;  // 3.0.11-beta.242: each one's whispers not read yet
    // 3.0.26-beta.6 (stage 5a): [interface] chat_mention, chat_times; the last mention's chime; the rows' lines'
    // serials (the view kept while scrolled up) and the newest one seen at the newest («N нових ↓»)
    int mention = 2;  // [interface] chat_mention: 0 off, 1 the mark, 2 the mark and a chime
    bool timesOn = false, personTabsOn = true;
    bool eventsOneRowOn = false;  // 3.0.26-beta.8: [interface] chat_events_one_row
    cp::TabRef menuTab;  // the tab whose «Закрити вкладку» is open (the tabs may move under it meanwhile)
    ULONGLONG mentionAt = 0;
    int mentionTold = 0;
    std::vector<uint32_t> rowSerials;
    uint32_t seenSerial = 0;
    // 3.0.26-beta.7 (stage 5b): the rows' words chosen by the mouse - its ends as their lines' (kept while the rows
    // are made again); a press on the rows waits for a move (none: the name's or the link's click, as before)
    cp::Anchor selFrom, selTo;
    size_t selFromAt = 0, selToAt = 0;
    bool selecting = false, selMoved = false, fieldDrag = false;
    float selX = 0, selY = 0;
    cp::Hit selHit;
    uint32_t selSerial = 0;  // the pressed name's line
    uint32_t copied = 0, put = 0;  // the chosen words copied, things put into the line (the key hints' learned)
    int copyTold = 0, chooseTold = 0;
    // the blocked list asked by «Заблоковані…» (0x00d3, its answer 0x00d4): when; the game's own lines of it then
    // kept out of the chat (they are in the list) - how many more, until when
    ULONGLONG listAskedAt = 0, listUntil = 0;
    int listLines = 0, listTold = 0;
    unsigned arrivalsSeen = 0;  // 3.0.26-beta.7: the map's starts and moves known (a new one lets the chat go)
    bool keyHeld = false;       // this key's auto repeat (facts().held)
    int arriveTold = 0, holdTold = 0, enterNameTold = 0;
    bool barDrag = false;  // 3.0.11-beta.245: the scroll bar's thumb dragged
    // 3.0.26-beta.3 (way B, stages 1-2 - docs/superpowers/specs/2026-12-13-chat-b-design.md): [interface]
    // chat_own_line - the chat's own line (core/chat_line) and one owner of the keys (core/chat_keys); the game's
    // field carries a line only while it is sent
    bool ownWanted = true;
    chatline::LineEdit line;
    WPARAM skipLetter = 0;  // the letter of a key the router took (its WM_CHAR follows)
    int escTold = 0;        // 3.0.26-beta.34: Esc's let go told
    int spaceHoldTold = 0;  // 3.0.26-beta.8: the battle mode's Space kept - its first lines told
    bool keyPassed = false;  // the last key press went on to the game (its control letter goes too)
    WPARAM lastDown = 0;     // the last key pressed
    bool spaceTypes = false;  // its Space types (the router's word at the press; the battle mode's Space is the game's)
    ULONGLONG sentAt = 0;   // the last line given to the game's Enter
    int routeTold = 0, sendTold = 0, strayTold = 0;
    // 3.0.26-beta.4 (way B, stage 3): each pushed line's kind from the chat packet whose words it carries
    // (core/chat_match); the things just picked up (the game's echo of them dropped); the lines dropped or merged
    chatmatch::Matcher matcher;
    std::deque<std::pair<std::string, ULONGLONG>> picks;
    int kindTold = 0, echoTold = 0, emptyExpTold = 0, shotTold = 0;
    // 3.0.26-beta.14 (the owner 13.12: «активируешь режим кнопкой, например микрофончик и все что говоришь падает в
    // чат»): [interface] chat_voice and chat_voice_language; the microphone on (its button) and paused (the game
    // behind), the phrase waiting in the line (core/voice_line), the last phrase's time (5 minutes quiet: off), why it
    // stopped (the bar says it for 30 s), an MCP check's phrase (its sending only logged)
    bool voiceWanted = false;
    std::string voiceLanguage;
    bool micOn = false, micPaused = false, voiceDry = false;
    voiceline::Pending heard;
    ULONGLONG lastPhraseAt = 0, micAt = 0, problemAt = 0, outAt = 0;  // outAt: out of the maps since
    voiceline::Problem problem = voiceline::Problem::None;
    uint32_t problemCode = 0;
    int phraseTold = 0;
    int voiceHoldTold = 0;  // 3.0.26-beta.18: «speech again while a phrase waits» lines
};

State& state() {
    static State s;
    return s;
}


uintptr_t g_push = 0;

const char* sourceName(cp::Source s);

int __attribute__((thiscall)) pushed(uint32_t manager, int msg, const char* text, int colour, int more) {
    if ((msg == 1 || msg == 0x14) && text) {
        const uint32_t from = uint32_t(reinterpret_cast<uintptr_t>(__builtin_return_address(0)));
        const cp::Source byCaller = cp::sourceOf(from);
        State& s = state();
        const std::string raw(text, strnlen(text, 512));
        const ULONGLONG now = GetTickCount64();
        // 3.0.26-beta.7: the blocked list asked by «Заблоковані…» - the game's own print of the server's answer (its
        // title, the names; 0xFFFF00) is in the list, not again in the chat
        if (s.listLines > 0 && now < s.listUntil && uint32_t(colour) == 0xFFFF00) {
            --s.listLines;
            return reinterpret_cast<PushFn>(g_push)(manager, msg, text, colour, more);
        }
        cp::Source source = byCaller;
        std::string who;
        // 3.0.26-beta.4 (way B, stage 3): the packet tap working - the kind of the packet whose words it carries,
        // none's the game's own; the callers' table only without the tap
        if (s.matcher.live(now)) {
            bool known = false;
            const cp::Source byWords = s.matcher.match(raw, now, known, who);
            source = known ? byWords : cp::Source::Other;
            if (source != byCaller && s.kindTold < 20) {
                ++s.kindTold;
                LOG_INFO("chat: a line's kind by its packet %s, by its caller %s (%zu bytes)", sourceName(source),
                         sourceName(byCaller), raw.size());
            }
        }
        std::vector<Raw>& p = s.pending;
        if (p.size() >= kMostPending) p.erase(p.begin());
        p.push_back(Raw{raw, uint32_t(colour), source, now, who});
        // 3.0.11-beta.213: @mobsearch's answers for the minimap (whatever the new chat's switch)
        minimapproto::heard(utf8Of(widened(p.back().text, state().codePage)), p.back().ms);
    }
    return reinterpret_cast<PushFn>(g_push)(manager, msg, text, colour, more);
}

// 3.0.13-beta.12: an edit's SetText as its own class has it (the words' 0x4431C0, the name's 0x446210); 0 another
uint32_t setTextOf(uint32_t edit) {
    const uint32_t f = edit ? read32(read32(edit) + kSetTextSlot) : 0;
    return f == kSetText || f == kSetTextWords ? f : 0;
}

std::string utf8(const State& s, const std::string& game) { return utf8Of(widened(game, s.codePage)); }

cp::Texts texts() {
    cp::Texts t;
    const settings::Text tabs[cp::kTabs] = {settings::Text::ChatTabAll,     settings::Text::ChatTabParty,
                                            settings::Text::ChatTabGuild,   settings::Text::ChatTabWhisper,
                                            settings::Text::ChatTabTrade,   settings::Text::ChatTabBattle};
    for (int i = 0; i < cp::kTabs; ++i) t.tabs[i] = say(tabs[i]);
    t.from = say(settings::Text::ChatFrom);
    t.to = say(settings::Text::ChatTo);
    t.send = say(settings::Text::ChatHintSend);
    const std::string toggle = keybinds::keyName(  // 3.0.24-beta.56 (item 4): the player's toggle ([keys])
        Context::get().config.keys.scan[int(keybinds::Bind::Toggle)], say(settings::Text::KeySpace));
    t.walk = settings::fmt(say(settings::Text::ChatHintWalk), {toggle});  // 3.0.18-beta.208
    t.type = say(settings::Text::ChatHintType);
    t.newer = "\xE2\x86\x93";  // ↓
    t.commands[0] = say(settings::Text::ChatCmdParty);  // 3.0.11-beta.240
    t.commands[1] = say(settings::Text::ChatCmdGuild);
    t.commands[2] = say(settings::Text::ChatCmdWhisper);
    t.commands[3] = say(settings::Text::ChatCmdReply);
    t.menu[0] = say(settings::Text::ChatMenuWhisper);
    t.menu[1] = say(settings::Text::ChatMenuBlock);
    t.menu[2] = say(settings::Text::ChatMenuCopy);
    t.menu[3] = say(settings::Text::ChatMenuCopyLine);  // 3.0.11-beta.244
    t.menu[4] = say(settings::Text::ChatMenuInvite);  // 3.0.26-beta.7 (stage 5b)
    t.menu[5] = say(settings::Text::ChatMenuFriend);
    t.menu[6] = say(settings::Text::ChatMenuCopyChosen);
    t.blocked = say(settings::Text::ChatBlocked);
    t.unblock = say(settings::Text::ChatUnblock);
    t.noBlocked = say(settings::Text::ChatNoBlocked);
    t.waiting = say(settings::Text::ChatWaiting);
    t.filters[0] = say(settings::Text::ChatFilterSystem);  // 3.0.11-beta.243
    t.filters[1] = say(settings::Text::ChatFilterLoot);
    t.filters[2] = say(settings::Text::ChatFilterAnnounce);
    t.filters[3] = say(settings::Text::ChatFilterTrade);
    t.autoloot = say(settings::Text::ChatSysAutoloot);
    t.autolootOff = say(settings::Text::ChatSysAutolootOff);
    t.expOn = say(settings::Text::ChatSysExpOn);
    t.expOff = say(settings::Text::ChatSysExpOff);
    t.zenyOn = say(settings::Text::ChatSysZenyOn);
    t.zenyOff = say(settings::Text::ChatSysZenyOff);
    t.expGained = say(settings::Text::ChatSysExpGained);
    t.noSp = say(settings::Text::ChatSysNoSp);  // 3.0.12-beta.3
    t.search = say(settings::Text::ChatSearch);  // 3.0.11-beta.284
    t.searchHint = say(settings::Text::ChatSearchHint);
    t.limit = playlimit::wordsIn(language());  // 3.0.24-beta.31: the server's daily play-time limit
    t.notOnline = say(settings::Text::ChatSysNotOnline);  // 3.0.24-beta.32: the party's invite by name
    t.nearby = say(settings::Text::ChatNear);  // 3.0.26-beta.5
    t.whisperName = say(settings::Text::ChatWhisperName);
    t.noWhispers = say(settings::Text::ChatNoWhispers);
    t.ownTabs[0] = say(settings::Text::ChatOwnTabSystem);  // 3.0.26-beta.6
    t.ownTabs[1] = say(settings::Text::ChatOwnTabLoot);
    t.ownTabs[2] = say(settings::Text::ChatOwnTabAnnounce);
    t.closeTab = say(settings::Text::ChatCloseTab);
    t.newOne = say(settings::Text::ChatNewOne);
    t.newFew = say(settings::Text::ChatNewFew);
    t.newMany = say(settings::Text::ChatNewMany);
    return t;
}

// 3.0.18-beta.216 (R-JPMWSD «при переміщенні курсора він стає на букву, а не між буквами»): the words measured as
// uaUI draws them - its faces letter by letter at RmlUi's whole-pixel size; GDI's whole line came out other than the
// letters drawn and the caret stood in a letter. GDI's only while uaUI does not draw
float measure(const std::string& utf8Text, float px, bool bold) {
    const float drawn = uaui::textWidth(utf8Text, px, bold);
    return drawn >= 0 ? drawn : float(wordsWidth(utf8Wide(utf8Text), px, bold));
}

const char* sourceName(cp::Source s) {
    switch (s) {
        case cp::Source::Public: return "one near";
        case cp::Source::PublicOwn: return "the character near";
        case cp::Source::Whisper: return "a whisper";
        case cp::Source::WhisperResult: return "a whisper's answer";
        case cp::Source::Announce: return "an announcement";
        case cp::Source::Party: return "the party";
        case cp::Source::Guild: return "the guild";
        case cp::Source::Other: return "the game";
    }
    return "?";
}

// 3.0.13-beta.3: [interface] chat_log - the line appended to today's file (several game windows append to it too)
void logged(State& s, const cp::Line& line) {
    if (!s.log) return;
    SYSTEMTIME t{};
    GetLocalTime(&t);
    const std::string text = cp::logLine(line, t.wHour, t.wMinute, t.wSecond);
    if (text.empty()) return;
    const std::string folder = layout::join(gameDir(), layout::kChatLogs);
    CreateDirectoryA(folder.c_str(), nullptr);
    char day[16];
    std::snprintf(day, sizeof day, "%04d-%02d-%02d.txt", t.wYear, t.wMonth, t.wDay);
    const std::string file = folder + "\\" + day;
    FILE* f = std::fopen(file.c_str(), "ab");
    if (!f) {
        if (s.logTold++ < 3) LOG_INFO("chat: [interface] chat_log - %s could not be opened", file.c_str());
        return;
    }
    std::fwrite(text.data(), 1, text.size(), f);
    std::fclose(f);
}

// 3.0.18-beta.245 («Довідник» › chat links): the reference's things and monsters by their names (small letters) for
// «[Name]» in the players' lines - made again when another pack is read; a name of several: the smallest thing's
// number, the monster met on a map before the others
struct Names {
    std::shared_ptr<const refindex::Index> of;
    std::unordered_map<std::string, int> items, mobs;
};

std::string smallLetters(std::string s) {
    for (char& ch : s)
        if (ch >= 'A' && ch <= 'Z') ch = char(ch - 'A' + 'a');
    return s;
}

std::pair<int, int> namedInReference(const std::string& name) {
    static Names n;
    const std::shared_ptr<const refindex::Index> ix = reference::index();
    if (!ix) return {0, 0};
    if (ix != n.of) {
        n.of = ix;
        n.items.clear();
        n.mobs.clear();
        for (const auto& [id, it] : ix->items) {
            const auto [at, fresh] = n.items.emplace(smallLetters(it.name), id);
            if (!fresh && id < at->second) at->second = id;
        }
        for (const auto& [id, m] : ix->mobs) {
            const bool met = refindex::inGame(*ix, id);  // 3.0.19-beta.3: the site's word
            const auto [at, fresh] = n.mobs.emplace(smallLetters(m.name), id);
            if (!fresh && met && !refindex::inGame(*ix, at->second)) at->second = id;
        }
    }
    const std::string key = smallLetters(name);
    if (const auto i = n.items.find(key); i != n.items.end()) return {i->second, 0};
    if (const auto m = n.mobs.find(key); m != n.mobs.end()) return {0, m->second};
    return {0, 0};
}

std::string ownName(const State& s);

void add(State& s, cp::Line line) {
    logged(s, line);  // 3.0.13-beta.3
    if (line.kind == cp::Kind::Public || line.kind == cp::Kind::Party || line.kind == cp::Kind::Guild ||
        line.kind == cp::Kind::Whisper)  // 3.0.18-beta.245: «[Name]» - its card in «Довідник» by a click
        line.spans = cp::bracketLinks(line.spans, namedInReference);
    const ULONGLONG now = GetTickCount64();
    // 3.0.11-beta.243 (the chat concept, stage 4): the same line again within a minute - «×N» on the one before;
    // 3.0.27-beta.1 (the owner 15.12): the game's short lines no longer merge «a · b» - each a line of its own
    if (!s.lines.empty() && chatmatch::sameAgain(s.lines.back(), line)) {
        ++s.version;
        return;
    }
    const int u = cp::unreadOn(line);
    // 3.0.26-beta.6: a person's tab or an own tab shown - their fixed tab not read
    const bool read = u == int(s.show.tab) && s.show.ownTab < 0 &&
                      (u != int(cp::Tab::Whisper) || s.show.person.empty() || s.show.person == line.who);
    if (u >= 0 && !read) ++s.show.unread[u];
    if (line.time.empty()) {  // 3.0.26-beta.6: «14:32» ([interface] chat_times)
        SYSTEMTIME st{};
        GetLocalTime(&st);
        char hm[8];
        std::snprintf(hm, sizeof hm, "%02u:%02u", unsigned(st.wHour), unsigned(st.wMinute));
        line.time = hm;
    }
    // (mentioned() takes the public's, the party's and the guild's alone)
    if (s.mention > 0 && cp::mentioned(line, ownName(s))) {  // 3.0.26-beta.6: one's own name in another one's words
        line.mention = true;
        if (s.mention > 1 && now - s.mentionAt > 2000) {
            s.mentionAt = now;
            static const std::vector<uint8_t> wav = chime::wav(chime::Kind::Mention);
            playOwn(wav.data());
        }
        if (s.mentionTold++ < 5)
            LOG_INFO("chat: one's own name in another one's line - marked%s", s.mention > 1 ? ", a chime" : "");
    }
    if (cp::shows(s.show.tab, line)) s.lastLine = now;
    std::deque<cp::Line>& to = line.kind == cp::Kind::Battle ? s.battle : s.lines;
    line.serial = ++s.serials;
    to.push_back(std::move(line));
    if (to.size() > (&to == &s.battle ? kMostBattle : kMostLines)) {
        if (&to.front() == s.killLine) s.killLine = nullptr;
        to.pop_front();
    }
    ++s.version;
}

// The lines the game pushed since: into the chat's (the words not logged - whispers are private)
void take(State& s) {
    if (s.pending.empty()) return;
    const cp::Texts t = texts();
    for (const Raw& r : s.pending) {
        if (s.linesTold < 12) {
            ++s.linesTold;
            LOG_INFO("chat: a line from %s (%zu bytes, colour %06X)", sourceName(r.source), r.text.size(), r.colour);
        }
        const std::string words = utf8(s, r.text);
        const serverlines::Line told = serverlines::read(words);  // 3.0.27-beta.53: whatever language it says it in
        if (words.find("Experience Gained Base:") != std::string::npos ||
            told == serverlines::Line::ExpOn) {  // 3.0.12-beta.3
            if (!s.serverExpAt && s.serverExpTold++ < 3)
                LOG_INFO("chat: the server tells the experience - the chat's own lines of it held");
            s.serverExpAt = GetTickCount64();
        } else if (told == serverlines::Line::ExpOff) {
            s.serverExpAt = 0;
        }
        // 3.0.26-beta.4 (way B, stage 3 - events): an experience of nothing; the game's echo of a pick-up already told
        if (chatmatch::emptyExp(words)) {
            if (s.emptyExpTold++ < 3) LOG_INFO("chat: the server's experience line of 0 and 0 - not shown");
            continue;
        }
        if (r.source == cp::Source::Other || r.source == cp::Source::PublicOwn) {
            const auto echo = std::find_if(s.picks.begin(), s.picks.end(), [&](const auto& pk) {
                return r.ms >= pk.second && r.ms - pk.second <= chatmatch::kMergeMs &&
                       chatmatch::pickupEcho(words, pk.first);
            });
            if (echo != s.picks.end()) {
                s.picks.erase(echo);
                if (s.echoTold++ < 3) LOG_INFO("chat: the game's own line of a pick-up - «Підібрано» told it already");
                continue;
            }
        }
        cp::Texts tc = t;  // 3.0.13-beta.3: the player's colours
        tc.party = s.party;
        tc.guild = s.guild;
        tc.own = s.own;
        tc.others = s.others;
        cp::Line line = cp::fromGame(r.source, words, r.colour, tc, r.ms);
        cp::markOwn(line, ownName(s));  // 3.0.26-beta.30: one's own party or guild words - no tab's new line
        // 3.0.26-beta.4: a whisper's second row (no head) is the same one's - shown with it under their name
        if (line.kind == cp::Kind::Whisper && line.who.empty() && !r.who.empty()) line.who = utf8(s, r.who);
        if (line.kind == cp::Kind::System && line.who.empty()) {  // 3.0.26-beta.4: the game's events
            std::string file;
            cp::Line known;
            if (chatmatch::screenshotLine(words, file)) {
                line.spans = {cp::Span{settings::fmt(say(settings::Text::ChatScreenshot), {file}), cp::kSystem,
                                       false, false}};
                line.event = true;
                if (s.shotTold++ < 3) LOG_INFO("chat: a screenshot's line - its file's name alone");
            } else if (chatmatch::letters(words) <= chatmatch::kShortLetters && !cp::shortSystem(words, tc, known)) {
                line.event = true;  // a short line of the game's: one with the ones beside it
            }
        }
        if (r.source == cp::Source::Whisper && !line.who.empty()) s.replyTo = line.who;  // 3.0.11-beta.240: /r
        if (line.kind == cp::Kind::Whisper && !line.who.empty()) {  // 3.0.11-beta.242: the ones whispered with
            std::vector<std::string>& p = s.show.people;
            p.erase(std::remove(p.begin(), p.end(), line.who), p.end());
            p.insert(p.begin(), line.who);
            if (p.size() > 12) p.pop_back();
            const bool reading = s.show.tab == cp::Tab::Whisper && s.show.ownTab < 0 &&
                                 (s.show.person.empty() || s.show.person == line.who);
            if (r.source == cp::Source::Whisper && !reading) ++s.personUnread[line.who];
            if (s.personTabsOn) cp::keepPersonTab(s.show.personTabs, p, line.who, s.show.person);  // 3.0.26-beta.6
        }
        add(s, std::move(line));
    }
    s.pending.clear();
}

uint32_t gameChat() {
    const uint32_t w = read32(kChatAt);
    return w && read32(w) == kChatClass ? w : 0;
}

bool moveWindow(uint32_t window, int x, int y) {
    if (read32(read32(window) + kMoveSlot) != kMove) return false;
    reinterpret_cast<MoveFn>(uintptr_t(kMove))(window, x, y);
    return true;
}

// The game's chat window out of sight while the new one shows (shown all the same: its edit takes the IME's words as
// it draws); back where the game keeps it after
void holdOldChat(State& s, bool on) {
    const uint32_t chat = gameChat();
    if (!chat) {
        if (on && !s.oldTold) {
            s.oldTold = true;
            LOG_INFO("chat: the game's chat window is not where this build has it - it stays as it is");
        }
        return;
    }
    int32_t r[4] = {0, 0, 0, 0};
    if (!readGame(chat + kRect, r, sizeof r)) return;
    if (on) {
        if (r[0] != kAway && moveWindow(chat, kAway, r[1])) {
            if (!s.moved)
                LOG_INFO("chat: the game's chat window (%d, %d) moved off the screen - its input works on for the new "
                         "chat", r[0], r[1]);
            s.moved = true;
        }
        if (!read32(chat + kShown) && write32(chat + kShown, 1)) s.forced = true;
    } else if (s.moved) {
        moveWindow(chat, int(read32(kSavedX)), int(read32(kSavedY)));
        if (s.forced) write32(chat + kShown, read32(kShownChoice) ? 1 : 0);
        s.moved = s.forced = false;
        LOG_INFO("chat: the game's chat window back at its place");
    }
}

std::string editText(uint32_t edit) {
    const char* t = reinterpret_cast<GetTextFn>(uintptr_t(kGetText))(edit);
    return t ? std::string(t, strnlen(t, 256)) : std::string();
}

// 3.0.13-beta.12 (pick 21 of «50 идей»): [interface] long_chat - the game's field takes kChatLongest letters (its
// edit's most, +0x54, 70 the game's own); Enter on a longer line sends all its pieces but the last through the chat
// window's own Enter (its message 6 with the field's 0x76, vtable + 0x94, FUN_0045ef90: the field's words read,
// the field emptied, sent by the channel or the whisper set) - the last left in the field for the game's own Enter
constexpr uint32_t kEditMost = 0x54, kWindowMsgSlot = 0x94, kWindowMsg = 0x45EF90, kEnterMsg = 6, kWordsId = 0x76;
using WindowMsgFn = int(__attribute__((thiscall)) *)(uint32_t window, uint32_t from, int msg, int a, int b, int c);

uint32_t wordsEdit();

// 3.0.24-beta.46: a line of the history into the game's words field (cut to its most), the caret after it
void putLine(State& s, uint32_t words, const std::string& line) {
    const uint32_t set = setTextOf(words);
    if (!set) return;
    std::string game = narrowed(utf8Wide(line), s.codePage);
    const size_t most = std::max<size_t>(1, read32(words + kEditMost));
    if (game.size() > most) game.resize(most);
    reinterpret_cast<SetTextFn>(uintptr_t(set))(words, game.c_str());
    if (read32(words + kCaretAt) != uint32_t(game.size())) write32(words + kCaretAt, uint32_t(game.size()));
}

void sendLong(State& s, uint32_t words) {
    const std::string text = editText(words);
    if (text.size() <= cp::kChatPiece || text[0] == '/') return;  // the game's own line, or a command
    const uint32_t chat = gameChat();
    if (!chat || read32(read32(chat) + kWindowMsgSlot) != kWindowMsg || !setTextOf(words))
        return;
    const std::vector<std::string> parts = cp::pieces(text, cp::kChatPiece);
    if (parts.size() < 2) return;
    for (size_t i = 0; i + 1 < parts.size(); ++i) {
        reinterpret_cast<SetTextFn>(uintptr_t(setTextOf(words)))(words, parts[i].c_str());
        reinterpret_cast<WindowMsgFn>(uintptr_t(kWindowMsg))(chat, words, kEnterMsg, kWordsId, 0, 0);
    }
    reinterpret_cast<SetTextFn>(uintptr_t(setTextOf(words)))(words, parts.back().c_str());
    if (s.longTold++ < 10) LOG_INFO("chat: a long line (%zu bytes) sent as %zu", text.size(), parts.size());
}

uint32_t wordsEdit() {
    const uint32_t chat = gameChat(), e = chat ? read32(chat + kWordsEdit) : 0;
    return e && read32(e) == kWordsClass ? e : 0;
}

uint32_t nameEdit() {
    const uint32_t chat = gameChat(), e = chat ? read32(chat + kNameEdit) : 0;
    return e && read32(e) == kNameClass ? e : 0;
}

// 3.0.26-beta.3: the own line in use - [interface] chat_own_line with the new chat on
bool ownLine(const State& s) { return s.ownWanted && s.on; }

// The router's facts now (core/chat_keys): the game's focus on another field than the chat's words (the whisper's
// name too: the game's own field types it), the walk and battle modes, the player's switches
// 3.0.26-beta.7: an empty line's Enter the NPC's this long after its talk was seen, the game's after a map's start or
// a teleport
constexpr ULONGLONG kAfterTalkMs = 1000, kAfterMapMs = 1500;

chatkeys::Facts facts(const State& s) {
    chatkeys::Facts f;
    f.world = inGameWorld();
    f.shown = s.on;
    const uint32_t focus = read32(kFocus);
    f.otherField = focus != 0 && focus != wordsEdit();
    f.nameField = focus != 0 && focus == nameEdit();  // 3.0.26-beta.8: the battle mode's Space kept there too
    f.nameTyped = f.nameField && !editText(focus).empty();  // 3.0.26-beta.31: Enter there - the words next
    f.engaged = s.engaged;
    f.lineEmpty = inputEmpty();  // 3.0.26-beta.31: the own line's or (the old way) the game's words field
    f.walkMode = walkmodewin::on();
    f.walkTyping = walkmodewin::typing();
    f.battle = read32(kBattle) != 0;
    f.battleTyping = read32(kTyping) != 0;
    const Config& c = Context::get().config;
    f.arrowsWalk = c.arrowsWalk;
    f.spaceAction = c.spaceAction;
    f.pointerOver = s.overChat;
    f.searching = s.searching;
    f.linesSelected = cp::hasSelection(s.show);  // 3.0.26-beta.7: the rows' chosen words - Ctrl+C copies them
    // 3.0.26-beta.7 (players: «чат активується при вінгі або телепорті від нпц»; R-B3F24Y): an NPC's talk open or
    // just over, a map's start running or just over, a teleport just come - an empty line's Enter theirs; a held key
    const ULONGLONG now = GetTickCount64(), talk = npcwin::talkSeenAt(), arrived = arrivedAt();
    f.npcTalk = talk != 0 && now - talk < kAfterTalkMs;
    f.justArrived = mapStarting() || (arrived != 0 && now - arrived < kAfterMapMs);
    f.held = s.keyHeld;
    return f;
}

// 3.0.26-beta.7: why an Enter was kept (the log)
const char* keptWhy(const chatkeys::Facts& f) {
    return f.npcTalk ? "an NPC's talk" : f.justArrived ? "a new map or a teleport" : "held down";
}

// The caret in the own line: the keys are the chat's
bool caretIn(const State& s) { return ownLine(s) && chatkeys::owner(facts(s)) == chatkeys::Owner::Chat; }

}  // namespace

bool inputEmpty() {
    if (ownLine(state())) return state().line.text().empty();  // 3.0.26-beta.3
    const uint32_t words = wordsEdit();
    return !words || editText(words).empty();
}

bool engaged() {
    const State& s = state();
    return ownLine(s) ? caretIn(s) : s.engaged;  // 3.0.26-beta.3: the caret in the own line
}

bool escForLine() {
    const State& s = state();
    return ownLine(s) && chatkeys::escForLine(facts(s));  // the old way (the game's field): its Esc as before
}

bool arrowsFree() {
    const State& s = state();
    return ownLine(s) ? !caretIn(s) : inputEmpty() && !s.engaged;  // the owner 13.12: the caret decides
}

bool focusInChat() {
    const uint32_t focus = read32(kFocus);
    return focus == 0 || focus == wordsEdit() || focus == nameEdit();
}

// 3.0.26-beta.27 (the MCP check 15.12: «Te» typed into the whisper's name field came nowhere in the walk mode): the
// world's keys leave the name field its letters, Space and arrows (core chatpanel::worldKeys)
bool keysToWorld() {
    const uint32_t focus = read32(kFocus);
    const cp::Focus f = focus == 0              ? cp::Focus::None
                        : focus == wordsEdit() ? cp::Focus::Words
                        : focus == nameEdit()  ? cp::Focus::Name
                                               : cp::Focus::Other;
    return cp::worldKeys(f);
}

void clearLine() {
    if (ownLine(state())) {  // 3.0.26-beta.3
        state().line.clear();
        state().key.clear();
    }
    const uint32_t words = wordsEdit();
    if (const uint32_t set = words ? setTextOf(words) : 0) reinterpret_cast<SetTextFn>(uintptr_t(set))(words, "");
}

bool gameBattle() { return read32(kBattle) != 0; }

bool gameBattleTyping() { return read32(kTyping) != 0; }  // 3.0.26-beta.8

namespace {

// 3.0.11-beta.241: the size by the corner - «width 640», «rows 10» (rows 0: F10's)
void readSize(State& s) {
    s.sizeRead = true;
    std::string text;
    if (!readTextFile(layout::join(gameDir(), layout::kChatState), text)) return;
    int w = 0, r = 0;
    const size_t wAt = text.find("width ");
    if (wAt != std::string::npos && std::sscanf(text.c_str() + wAt, "width %d", &w) == 1)
        s.width = std::clamp(w, cp::kLeastWidth, cp::kMostWidth);
    if (const size_t at = text.find("rows "); at != std::string::npos && std::sscanf(text.c_str() + at, "rows %d", &r))
        s.customRows = r == 0 ? 0 : std::clamp(r, cp::kLeastRows, cp::kMostRows);
    int hide = 0;  // 3.0.11-beta.243: «Усі»'s filters
    const size_t hAt = text.find("hide ");
    if (hAt != std::string::npos && std::sscanf(text.c_str() + hAt, "hide %d", &hide) == 1) s.show.hide = hide & 15;
    if (const size_t oAt = text.find("\nown "); oAt != std::string::npos) {  // 3.0.26-beta.6: the own tabs' kinds
        s.show.ownTabs.clear();
        for (size_t i = oAt + 5; i < text.size() && text[i] >= '0' && text[i] <= '2'; ++i)
            if (std::find(s.show.ownTabs.begin(), s.show.ownTabs.end(), text[i] - '0') == s.show.ownTabs.end())
                s.show.ownTabs.push_back(text[i] - '0');
    }
}

void keepSize(const State& s) {
    char text[96];
    std::string own;  // 3.0.26-beta.6: the own tabs' kinds, «-» none
    for (const int k : s.show.ownTabs) own += char('0' + k);
    std::snprintf(text, sizeof text, "width %d\nrows %d\nhide %d\nown %s\n", s.width, s.customRows, s.show.hide,
                  own.empty() ? "-" : own.c_str());
    const std::string path = layout::join(gameDir(), layout::kChatState);
    if (!writeFileAtomic(path, std::string(text))) LOG_INFO("chat: %s cannot be written", path.c_str());
}

void readInput(State& s) {
    cp::Input in;
    if (ownLine(s)) {  // 3.0.26-beta.3: the own line's words, caret and chosen ones; the counter while it holds words
        in.own = true;
        in.text = s.line.text();
        in.caret = s.line.caret();
        in.anchor = s.line.anchor();
        if (!in.text.empty()) in.counter = chatline::counter(in.text);
    } else if (const uint32_t words = wordsEdit()) {
        const std::string raw = editText(words);
        in.text = utf8(s, raw);
        const uint32_t caret = read32(words + kCaretAt);
        if (caret <= raw.size()) in.caret = utf8(s, raw.substr(0, caret)).size();
        if (!raw.empty() && !s.inputTold) {
            s.inputTold = true;
            LOG_INFO("chat: the game's input read - %zu bytes, its caret at %u (+0x48 %u)", raw.size(), caret,
                     read32(words + 0x48));
        }
        const float px = 12 * s.layout.s, drawn = raw.size() >= 6 ? uaui::textWidth(in.text, px, false) : -1;
        if (drawn >= 0 && !s.widthTold) {  // 3.0.18-beta.216 (R-JPMWSD): what the caret stood off by (no words told)
            s.widthTold = true;
            LOG_INFO("chat: the input's %zu bytes %.0f px wide as uaUI draws them, %d px as GDI's whole line - the "
                     "caret by uaUI's",
                     raw.size(), double(drawn), wordsWidth(utf8Wide(in.text), px, false));
        }
    }
    if (const uint32_t name = nameEdit()) {
        in.whisper = utf8(s, editText(name));
        in.whisperFocus = read32(kFocus) == name;
    }
    const uint32_t mode = read32(kMode);
    in.mode = mode <= 2 ? int(mode) : 0;
    in.battle = read32(kBattle) != 0;
    in.typing = !in.battle || read32(kTyping) != 0;
    if (walkmodewin::on()) {  // 3.0.18-beta.208: the walk mode - typing after Enter, its own hint
        in.walk = true;
        in.typing = walkmodewin::typing();
    }
    if (in.own) in.typing = caretIn(s);  // 3.0.26-beta.3: the router's owner
    in.caretOn = (GetTickCount64() / kBlinkMs) % 2 == 0;
    in.replyTo = s.replyTo;  // 3.0.11-beta.240
    s.input = in;
}

void giveKeys(uint32_t control) {
    if (control) reinterpret_cast<SetFocusFn>(uintptr_t(kSetFocus))(kWindowMgr, control);
}

// The whisper's name into the game's field (its own SetText, the field's words as the game's code page has them)
bool setName(const State& s, const std::string& utf8Name) {
    const uint32_t name = nameEdit();
    if (!name || read32(read32(name) + kSetTextSlot) != kSetText) return false;
    const std::string game = narrowed(utf8Wide(utf8Name), s.codePage);
    reinterpret_cast<SetTextFn>(uintptr_t(kSetText))(name, game.c_str());
    return true;
}

// The channel round: near, the party, the guild, a whisper (its name's field takes the keys); a whisper's name set
// - back near
// 3.0.24-beta.47 (the laptop: «Група» chosen with no party - «hi» said to everyone near): the game sends its party or
// guild mode as near words when the character has none - the party's name (0x772D88, as the character block reads
// it), the guild's id (0x74B6D4, as the guild card)
constexpr uint32_t kPartyNameAt = 0x772D88, kGuildIdAt = 0x74B6D4;
bool inParty() {
    const uint32_t at = read32(kPartyNameAt);
    char first = 0;
    return at && readGame(at, &first, 1) && first != 0;
}
bool inGuild() { return read32(kGuildIdAt) != 0; }

void nextChannel(State& s) {
    const cp::Input& in = s.input;
    if (in.whisperFocus) {
        giveKeys(wordsEdit());
        // 3.0.26-beta.27: a name typed - the walk mode's letters type the words to it next, not walk
        if (cp::typeAfterName(in)) walkmodewin::typeNow();
    } else if (!in.whisper.empty()) {
        setName(s, "");
        write32(kMode, 0);
        giveKeys(wordsEdit());
    } else {
        const int next = cp::nextChannel(in.mode, inParty(), inGuild());  // .47: only the channels it has
        if (next == 3) {
            write32(kMode, 0);
            giveKeys(nameEdit());
        } else {
            write32(kMode, uint32_t(next));
        }
    }
    s.key.clear();
}

std::string ownName(const State& s) { return utf8(s, readOwnName()); }

std::string actorName(const State& s, uint32_t id, uint32_t me) {
    if (id == me) return ownName(s);
    const int cls = targetpanel::actorClass(id);
    const auto index = reference::index();
    if (cls >= 0 && index) {
        const auto m = index->mobs.find(cls);
        if (m != index->mobs.end()) return m->second.name;
    }
    return "?";
}

// One of the character's skills by its id: its name's words (data\skillnametable.txt by its name in the session's
// list); "" none
std::string skillName(State& s, uint16_t id) {
    if (!id) return "";
    const auto known = s.skillNames.find(id);
    if (known != s.skillNames.end()) return known->second;
    std::string words;
    const uint32_t head = read32(kSkills);
    uint32_t node = head ? read32(head) : 0;
    for (size_t n = 0; node && node != head && n < kMostNodes; ++n, node = read32(node)) {
        if (read32(node + 8 + 4) != id) continue;
        char buf[48] = {};
        const uint32_t at = read32(node + 8 + 0x1C);
        if (!at || !readGame(at, buf, sizeof buf - 1)) break;
        std::string aegis(buf, strnlen(buf, sizeof buf - 1));
        for (char& c : aegis)
            if (c >= 'a' && c <= 'z') c = char(c - 'a' + 'A');
        const auto& table = clienttables::skillNames();
        const auto w = table.find(aegis);
        words = w != table.end() ? hotbar::spaced(w->second) : aegis;
        break;
    }
    s.skillNames[id] = words;
    return words;
}

void battleHit(State& s, const packets::Hit& h, uint32_t me) {
    cp::Line l;
    l.kind = cp::Kind::Battle;
    l.ms = GetTickCount64();
    const bool mine = h.source == me;
    const std::string skill = mine ? skillName(s, h.skill) : "";
    if (!skill.empty())
        l.spans.push_back(cp::Span{skill, cp::kSystem, true, false});
    else
        l.spans.push_back(cp::Span{actorName(s, h.source, me), cp::kText, true, false});
    l.spans.push_back(cp::Span{" \xE2\x86\x92 ", cp::kMuted, false, false});  // →
    l.spans.push_back(cp::Span{actorName(s, h.target, me), cp::kText, true, false});
    if (h.damage > 0)
        l.spans.push_back(cp::Span{" " + cp::grouped(h.damage), mine ? cp::kSystem : cp::kRed, true, false});
    else
        l.spans.push_back(cp::Span{" " + say(settings::Text::ChatMiss), cp::kMuted, false, false});
    add(s, std::move(l));
}

// «{1} переможено»: the form's words round the name
void named(cp::Line& l, const std::string& form, const std::string& name, uint32_t nameRgb, int item = 0,
           int mob = 0) {
    const size_t at = form.find("{1}");
    const std::string before = at == std::string::npos ? "" : form.substr(0, at);
    const std::string after = at == std::string::npos ? " " + form : form.substr(at + 3);
    if (!before.empty()) l.spans.push_back(cp::Span{before, cp::kMuted, false, false});
    l.spans.push_back(cp::Span{name, nameRgb, true, false, item, mob});  // 3.0.11-beta.244: a link to «Довідник»
    if (!after.empty()) l.spans.push_back(cp::Span{after, cp::kMuted, false, false});
}

void killed(State& s, uint32_t id, uint32_t me) {
    cp::Line l;
    l.kind = cp::Kind::Loot;
    l.ms = GetTickCount64();
    const int cls = targetpanel::actorClass(id);  // 3.0.11-beta.244: a monster's - its page in «Довідник»
    named(l, say(settings::Text::ChatKilled), actorName(s, id, me), cp::kText, 0, cls >= 1001 && cls < 4000 ? cls : 0);
    add(s, std::move(l));
    s.killLine = &s.lines.back();
    s.killAt = GetTickCount64();
}

void picked(State& s, const packets::Pickup& p) {
    const auto& items = clienttables::itemNames();
    const auto it = items.find(std::to_string(p.item));
    const std::string name = it != items.end() ? utf8(s, hotbar::spaced(it->second)) : "#" + std::to_string(p.item);
    cp::Line l;
    l.kind = cp::Kind::Loot;
    l.ms = GetTickCount64();
    named(l, say(settings::Text::ChatPicked), name, cp::kText, p.item > 0 ? int(p.item) : 0);
    l.spans.push_back(cp::Span{" \xC3\x97" + std::to_string(p.amount), cp::kMuted, false, false});  // ×N
    add(s, std::move(l));
    s.picks.emplace_back(name, GetTickCount64());  // 3.0.26-beta.4: the game's own «You got NAME (N).» of it dropped
    while (s.picks.size() > 8) s.picks.pop_front();
}

// The experience's growth: onto the kill just before it (· Base EXP +6 · Job EXP +2), else a line of its own
void experience(State& s, uint16_t type, uint32_t value) {
    if (!s.expKnown[type]) {
        s.expKnown[type] = true;
        s.exp[type] = value;
        return;
    }
    const long long grew = (long long)value - (long long)s.exp[type];
    s.exp[type] = value;
    if (grew <= 0) return;  // a level up starts it over
    if (s.serverExpAt && GetTickCount64() - s.serverExpAt < kServerExpMs) return;  // 3.0.12-beta.3: told by it
    const std::string words = (type == 1 ? "Base EXP +" : "Job EXP +") + cp::grouped(grew);
    const uint32_t rgb = type == 1 ? cp::kBaseExp : cp::kJobExp;
    if (s.killLine && GetTickCount64() - s.killAt < kKillExpMs) {
        s.killLine->spans.push_back(cp::Span{" \xC2\xB7 ", cp::kMuted, false, false});
        s.killLine->spans.push_back(cp::Span{words, rgb, true, false});
        ++s.version;
        return;
    }
    cp::Line l;
    l.kind = cp::Kind::Loot;
    l.ms = GetTickCount64();
    l.spans.push_back(cp::Span{words, rgb, true, false});
    add(s, std::move(l));
}

void render(State& s) {
    ++s.sheetGen;
}

int mostScroll(const State& s);
void clearChosen(State& s);

// The tab's lines as rows, made again when a line came or changed, the tab or the width changed
void makeRows(State& s) {
    const std::string folded = s.searching ? settings::foldCase(s.search) : std::string();  // 3.0.11-beta.284
    const std::string key = std::to_string(s.version) + ';' + std::to_string(int(s.show.tab)) + s.show.person + 'h' +
                            std::to_string(s.show.hide) + ';' + folded + ';' +
                            std::to_string(int(s.layout.lines.w)) + ';' + std::to_string(s.layout.px) +
                            (s.show.look == cp::Look::Classic ? "C" : "M") +  // 3.0.26-beta.5
                            (s.timesOn ? "T" : "") + 'o' + std::to_string(s.show.ownTab) +  // 3.0.26-beta.6
                            (s.eventsOneRowOn ? "E" : "");  // 3.0.26-beta.9: its switch shows at once
    if (key == s.rowsKey) return;
    // 3.0.26-beta.6 (stage 5a): scrolled up - the row at the view's bottom kept there
    const cp::Anchor anchor = cp::anchorOf(s.rows, s.rowSerials, s.show.scroll);
    const std::string tabWas = s.rowsTab;
    s.rowsTab = std::to_string(int(s.show.tab)) + s.show.person + 'o' + std::to_string(s.show.ownTab);
    s.rowsKey = key;
    s.rowsVersion = s.version;
    s.rowLines.clear();
    if (s.show.tab == cp::Tab::Battle) {  // the battle's and the kills' and pick-ups' by their time
        size_t a = 0, b = 0;
        while (a < s.battle.size() || b < s.lines.size()) {
            if (b < s.lines.size() && !cp::shows(cp::Tab::Battle, s.lines[b])) {
                ++b;
                continue;
            }
            if (b >= s.lines.size() || (a < s.battle.size() && s.battle[a].ms <= s.lines[b].ms))
                s.rowLines.push_back(&s.battle[a++]);
            else
                s.rowLines.push_back(&s.lines[b++]);
        }
    } else if (s.show.ownTab >= 0) {  // 3.0.26-beta.6: an own tab - its kind alone
        for (const cp::Line& l : s.lines)
            if (cp::showsOwn(s.show.ownTab, l)) s.rowLines.push_back(&l);
    } else {
        for (const cp::Line& l : s.lines)
            if (cp::showsWith(s.show.tab, s.show.person, l, s.show.hide)) s.rowLines.push_back(&l);  // .242, .243
    }
    if (!folded.empty())  // 3.0.11-beta.284: the search's - the lines with its words
        s.rowLines.erase(std::remove_if(s.rowLines.begin(), s.rowLines.end(),
                                        [&](const cp::Line* l) { return !cp::matches(*l, folded); }),
                         s.rowLines.end());
    if (s.rowLines.size() > 200) s.rowLines.erase(s.rowLines.begin(), s.rowLines.end() - 200);
    s.rows = s.wrapCache.wrap(s.rowLines, s.layout.lines.w, s.layout.px, measure, uistyle::generation(),
                              s.show.look == cp::Look::Classic, s.timesOn);  // .26-beta.5: as the game wrote them
    // .26-beta.4: an event one dim row; whole in «Події» (3.0.26-beta.8, players: «тексти системних повідомлень не
    // видно, там експа, получені речі» - an option, [interface] chat_events_one_row; off: whole, in their colours)
    if (s.eventsOneRowOn && s.show.tab == cp::Tab::All && s.show.ownTab < 0)
        s.rows = cp::eventsOneRow(std::move(s.rows), s.rowLines, s.layout.lines.w, s.layout.px, measure);
    s.rowSerials = cp::serialsOf(s.rowLines);  // (the rows' lines - eventsOneRow keeps their order)
    if (s.show.scroll > 0 && tabWas == s.rowsTab) {  // 3.0.26-beta.6: the same row at the view's bottom
        const int was = s.show.scroll;
        s.show.scroll = std::clamp(cp::scrollTo(anchor, s.rows, s.rowSerials, s.show.scroll), 0, mostScroll(s));
        if (was != s.show.scroll && s.anchorTold++ < 5)
            LOG_INFO("chat: scrolled up - the rows read kept in view (%d rows up now)", s.show.scroll);
    }
    int newer = 0;  // «N нових ↓»: the lines since the view left the newest
    for (const uint32_t serial : s.rowSerials) newer += serial > s.seenSerial ? 1 : 0;
    s.show.newer = s.show.scroll > 0 ? newer : 0;
    if (s.selFrom.serial != 0) {  // 3.0.26-beta.7: the chosen words kept on their lines (gone with either line)
        const int a = cp::rowOf(s.selFrom, s.rows, s.rowSerials), b = cp::rowOf(s.selTo, s.rows, s.rowSerials);
        if (a < 0 || b < 0) {
            clearChosen(s);
        } else {
            s.show.selA = cp::Spot{a, s.selFromAt};
            s.show.selB = cp::Spot{b, s.selToAt};
        }
    }
}

void block(const State& s, HWND game) {  // the mouse's clicks over it are its own, not the world's
    RECT client{};
    if (s.targetW <= 0 || s.targetH <= 0 || !GetClientRect(game, &client)) return;
    const panel::Box& b = s.layout.glass;
    const float x0 = float(s.layout.x) + b.x, y0 = float(s.layout.y) + b.y;
    const RECT r = clientBox(client, s.targetW, s.targetH, x0, y0, b.w, b.h);
    uapad::gamewindow::setBlocked(uapad::gamewindow::Blocker::Chat, game, &r, false);
}

void hide(State& s) {
    if (s.shown) uapad::gamewindow::setBlocked(uapad::gamewindow::Blocker::Chat, nullptr, nullptr, false);
    s.shown = false;
}

int mostScroll(const State& s) { return std::max(0, int(s.rows.size()) - s.layout.rows); }

// ---- 3.0.26-beta.7 (way B, stage 5b): the rows' words chosen by the mouse, copied ----

void clearChosen(State& s) {
    s.selFrom = s.selTo = cp::Anchor{};
    s.show.selA = s.show.selB = cp::Spot{};
}

// The chosen words to the clipboard as they read (a line's rows joined, each line on a line of its own)
bool copyChosen(State& s, const char* how) {
    if (!cp::hasSelection(s.show)) return false;
    const std::string text = cp::selectedText(s.rows, s.show.selA, s.show.selB);
    if (text.empty()) return false;
    uifield::setClipboard(text);
    ++s.copied;
    if (s.copyTold++ < 10) LOG_INFO("chat: the chosen words copied (%s, %zu bytes)", how, text.size());
    return true;
}

// ---- 3.0.26-beta.3 (way B, stages 1-2): the own line's keys and its sending ----

using chatkeys::Do;
using chatkeys::Key;

Key keyOf(WPARAM wp, bool ctrl, bool alt) {
    if (wp == VK_F10) return alt ? Key::AltF10 : Key::F10;
    if (alt && !ctrl && wp == VK_RETURN) return Key::AltEnter;  // 3.0.26-beta.8: the guild's, as the original's
    if (alt) return Key::Other;  // Alt+letters: the game's windows; AltGr's letters come as WM_CHAR
    if (ctrl) {
        switch (wp) {
            case VK_RETURN: return Key::CtrlEnter;
            case 'A': return Key::CtrlA;
            case 'C': return Key::CtrlC;
            case 'V': return Key::CtrlV;
            case 'X': return Key::CtrlX;
            case 'Z': return Key::CtrlZ;
            case 'F': return Key::CtrlF;
            case VK_LEFT: return Key::CtrlLeft;
            case VK_RIGHT: return Key::CtrlRight;
            default: return Key::Other;
        }
    }
    switch (wp) {
        case VK_RETURN: return Key::Enter;
        case VK_ESCAPE: return Key::Escape;
        case VK_BACK: return Key::Back;
        case VK_DELETE: return Key::Delete;
        case VK_LEFT: return Key::Left;
        case VK_RIGHT: return Key::Right;
        case VK_UP: return Key::Up;
        case VK_DOWN: return Key::Down;
        case VK_HOME: return Key::Home;
        case VK_END: return Key::End;
        case VK_PRIOR: return Key::PageUp;
        case VK_NEXT: return Key::PageDown;
        case VK_TAB: return Key::Tab;
        case VK_SPACE: return Key::Space;
        default: return Key::Other;  // a letter's press: its WM_CHAR types
    }
}

void heightKey(State& s, bool alt) {  // F10 its height round, Alt+F10 away until one types (as before)
    if (alt) {
        s.folded = !s.folded;
    } else {
        s.height = (s.height + 1) % cp::kHeightCount;
        s.customRows = 0;
        keepSize(s);
        s.folded = false;
    }
    s.key.clear();
    LOG_INFO("chat: %s", s.folded ? "folded away (Alt+F10)" : "its height changed (F10)");
}

void editKey(State& s, Key k, bool shift) {
    chatline::LineEdit& e = s.line;
    const std::string before = e.text();
    switch (k) {
        case Key::Back: e.back(); break;
        case Key::Delete: e.del(); break;
        case Key::Left: e.left(shift); break;
        case Key::Right: e.right(shift); break;
        case Key::Home: e.home(shift); break;
        case Key::End: e.end(shift); break;
        case Key::CtrlLeft: e.wordLeft(shift); break;
        case Key::CtrlRight: e.wordRight(shift); break;
        case Key::CtrlA: e.selectAll(); break;
        case Key::CtrlC:  // the chosen words, or the whole line (as before); 3.0.26-beta.7: the rows' chosen ones
            if (!e.hasSelection() && copyChosen(s, "Ctrl+C in the line")) break;
            if (!e.text().empty()) uifield::setClipboard(e.hasSelection() ? e.selected() : e.text());
            break;
        case Key::CtrlX:
            if (!e.hasSelection()) e.selectAll();
            if (e.hasSelection()) uifield::setClipboard(e.cut());
            break;
        case Key::CtrlV:
            if (e.insert(textfield::oneLine(uifield::clipboardText())) && s.pasteTold++ < 10)
                LOG_INFO("chat: Ctrl+V - pasted into the own line (%zu letters now)", e.letters());
            break;
        case Key::CtrlZ: e.undo(); break;
        default: break;
    }
    if (e.text() != before) s.history.typed();
    s.key.clear();
}

// The words, a piece at a time, into the game's field: the pieces but the last by the chat window's own Enter (its
// message 6), the last left for the game's own Enter (its checks, the battle mode's typing switch) - or, for the
// party (Ctrl+Enter), the guild (Alt+Enter, 3.0.26-beta.8: its send, FUN_00567900, reads Alt held too) and the pad's
// keyboard (`byWindow`), by message 6 too. The channel and the whisper of a command («/p», «/w Ім'я», «/r») or of
// Ctrl+Enter set for these words and put back after, as 3.0.11-beta.240's. False: the game's Enter is to go on.
// `to`: 0 the line's own channel, 1 the party, 2 the guild
bool sendOwn(State& s, int to, bool byWindow = false) {
    const uint32_t words = wordsEdit(), chat = gameChat();
    if (!words || !chat || !setTextOf(words) || read32(read32(chat) + kWindowMsgSlot) != kWindowMsg) {
        if (s.sendTold++ < 3)
            LOG_INFO("chat: the game's field or its Enter not where this build has them - the line kept, not sent");
        return true;
    }
    const std::string typed = s.line.text();
    cp::Command c;
    const bool command = cp::command(typed, s.replyTo, c);
    const std::string text = command ? c.words : typed;
    const std::string whisper = to ? "" : command ? c.whisper : s.input.whisper;
    const int mode = to ? to : command ? (c.whisper.empty() ? c.mode : 0) : int(read32(kMode));
    // a game's own command («/where») goes to no channel
    if (!text.empty() && text[0] != '/' && whisper.empty() && !cp::canSend(mode, inParty(), inGuild())) {  // .24-b.47
        cp::Line l;
        l.kind = cp::Kind::System;
        l.ms = GetTickCount64();
        // 3.0.26-beta.9: Ctrl+Enter's or Alt+Enter's - the channel stays as it was (no «the channel is «All» again»)
        const settings::Text said = to ? (mode == 1 ? settings::Text::ChatNoPartyLine : settings::Text::ChatNoGuildLine)
                                       : (mode == 1 ? settings::Text::ChatNoParty : settings::Text::ChatNoGuild);
        l.spans.push_back(cp::Span{say(said), cp::kSystem, false, false});
        add(s, std::move(l));
        if (!to) write32(kMode, 0);
        LOG_INFO("chat: a line for the %s with none - not sent", mode == 1 ? "party" : "guild");
        return true;  // the words stay in the line
    }
    s.history.sent(typed);
    // a command of the game's own («/ex», «/where», «/bm», «/memo»): whole, as typed
    const std::vector<std::string> parts =
        !text.empty() && text[0] == '/' ? std::vector<std::string>{text} : chatline::piecesByLetters(text);
    s.line.clear();
    s.engaged = false;
    s.key.clear();
    if (parts.empty()) return true;
    const bool switched = to || command;
    if (switched && !s.restoreOn) {
        s.restoreMode = int(read32(kMode)) <= 2 ? int(read32(kMode)) : 0;
        s.restoreName = s.input.whisper;
    }
    setName(s, whisper);
    if (whisper.empty()) write32(kMode, uint32_t(mode));
    giveKeys(words);
    const auto put = [&](const std::string& utf8Words) {
        std::string game = narrowed(utf8Wide(utf8Words), s.codePage);
        const size_t most = std::max<size_t>(1, read32(words + kEditMost));
        if (game.size() > most) game.resize(most);
        reinterpret_cast<SetTextFn>(uintptr_t(setTextOf(words)))(words, game.c_str());
    };
    const bool allByWindow = to || byWindow;
    const size_t byEnter = allByWindow ? parts.size() : parts.size() - 1;
    for (size_t i = 0; i < byEnter; ++i) {
        put(parts[i]);
        reinterpret_cast<WindowMsgFn>(uintptr_t(kWindowMsg))(chat, words, kEnterMsg, kWordsId, 0, 0);
    }
    if (s.sendTold++ < 20)
        LOG_INFO("chat: the own line sent - %zu bytes as %zu message(s) to %s", typed.size(), parts.size(),
                 !whisper.empty() ? "a whisper" : mode == 1 ? "the party" : mode == 2 ? "the guild" : "those near");
    if (allByWindow) {  // all sent: the channel back now
        if (!editText(words).empty()) {
            LOG_INFO("chat: the window's Enter left the words in the game's field - emptied");
            reinterpret_cast<SetTextFn>(uintptr_t(setTextOf(words)))(words, "");
        }
        if (switched) {
            write32(kMode, uint32_t(s.restoreMode));
            setName(s, s.restoreName);
            s.restoreOn = false;
        }
        return true;
    }
    put(parts.back());
    s.sentAt = GetTickCount64();
    if (switched) {
        s.restoreOn = true;
        s.restoreAt = GetTickCount64();
    }
    return false;  // the game's own Enter sends the last
}

// 3.0.26-beta.3: words in the game's field the own line did not take (an input method's) - into the own line, the
// game's field emptied (never while a line is on its way)
void absorbStray(State& s) {
    const uint32_t words = wordsEdit();
    if (!words || s.restoreOn || GetTickCount64() - s.sentAt < 1500 || !setTextOf(words)) return;
    const std::string raw = editText(words);
    if (raw.empty()) return;
    if (raw.find_first_not_of(' ') != std::string::npos) {  // spaces alone (the battle mode's Space): only wiped
        s.line.end(false);
        s.line.insert(utf8(s, raw));
    }
    reinterpret_cast<SetTextFn>(uintptr_t(setTextOf(words)))(words, "");
    s.key.clear();
    if (s.strayTold++ < 5) LOG_INFO("chat: %zu bytes found in the game's field - taken into the own line", raw.size());
}

bool ownKeyDown(State& s, WPARAM wp, bool ctrl, bool alt, bool shift);

// The own line's keys: what the router says (core/chat_keys); true - taken
bool ownKey(State& s, UINT m, WPARAM wp) {
    const bool ctrl = GetKeyState(VK_CONTROL) < 0, alt = GetKeyState(VK_MENU) < 0;
    const bool shift = GetKeyState(VK_SHIFT) < 0;
    if (m == WM_CHAR || m == WM_SYSCHAR) {
        if (s.skipLetter && wp == s.skipLetter) {
            s.skipLetter = 0;
            return true;
        }
        if (m != WM_CHAR) return false;
        if (wp < 32 || wp == 127) {  // a control's letter: its key's way (the game's Enter sends), else the chat's
            if (s.keyPassed) return false;
            return caretIn(s);
        }
        if (ctrl && !alt) return false;               // AltGr (Ctrl+Alt) types
        if (wp == ' ' && s.lastDown == VK_SPACE && !s.spaceTypes) return false;  // its press went to the game
        if (chatkeys::route(wp == ' ' ? Key::Space : Key::Letter, facts(s)) != Do::Type) return false;
        if (!s.engaged) LOG_INFO("chat: taken up (a letter typed)");
        s.engaged = true;
        if (s.line.insert(typedUtf8(unsigned(wp)))) s.history.typed();
        s.key.clear();
        return true;
    }
    if (m != WM_KEYDOWN && m != WM_SYSKEYDOWN) return false;
    s.skipLetter = 0;  // a letter skipped belongs to the press before it only
    s.lastDown = wp;
    const bool took = ownKeyDown(s, wp, ctrl, alt, shift);
    s.keyPassed = !took;
    return took;
}

bool ownKeyDown(State& s, WPARAM wp, bool ctrl, bool alt, bool shift) {
    const Key k = keyOf(wp, ctrl, alt);
    const chatkeys::Facts f = facts(s);
    const Do d = chatkeys::route(k, f);
    if (k == Key::Space) s.spaceTypes = d == Do::Type;
    if (d != Do::Pass && d != Do::Type && d != Do::Hold && s.routeTold < 40) {
        ++s.routeTold;
        const chatkeys::Owner o = chatkeys::owner(f);
        LOG_INFO("chat: the key 0x%X - %s (the keys %s)", unsigned(wp), chatkeys::name(d),
                 o == chatkeys::Owner::Chat ? "the chat's" : o == chatkeys::Owner::Game ? "the game's" : "a field's");
    }
    switch (d) {
        case Do::Pass:
        case Do::Type:  // its WM_CHAR types
        case Do::Walk:
        case Do::Act:
        case Do::Search:  // searchKey's (before the windows)
            return false;
        case Do::Copy: return copyChosen(s, "Ctrl+C");  // 3.0.26-beta.7: the rows' chosen words
        case Do::Hold:  // 3.0.26-beta.7 (R-B3F24Y): an NPC's, a new map's or a held Enter - from the chat and the game
            if (k == Key::Space) {  // 3.0.26-beta.8: the battle mode's Space, its typing off (the game's turned it on)
                if (s.spaceHoldTold++ < 10)
                    LOG_INFO("chat: Space kept - the battle mode's typing stays off (Enter turns it on)");
                s.skipLetter = ' ';
                s.key.clear();
                return true;
            }
            if (s.holdTold++ < 10) LOG_INFO("chat: Enter kept - %s (neither the chat nor the battle mode's typing on)",
                                            keptWhy(f));
            s.skipLetter = 13;
            s.key.clear();
            return true;
        case Do::Edit:
            s.engaged = true;
            editKey(s, k, shift);
            return true;
        case Do::Send: {
            const bool took = sendOwn(s, 0);  // 0: the game's Enter sends the last piece (its letter too)
            if (took) s.skipLetter = 13;
            return took;
        }
        case Do::SendParty:
            s.skipLetter = 10;  // Ctrl+Enter's line feed
            return sendOwn(s, 1);
        case Do::SendGuild:     // 3.0.26-beta.8: Alt+Enter (players: «перестало працювати альт + ентер»)
            s.skipLetter = 13;  // its WM_SYSCHAR
            return sendOwn(s, 2);
        case Do::Open:
            if (!f.walkMode) s.engaged = true;
            s.skipLetter = 13;
            s.key.clear();
            return true;
        case Do::LetGo:
            s.engaged = false;
            s.key.clear();
            // 3.0.26-beta.34 (the owner 15.12, «да»: the first Esc only lets the line go, the menu with the second -
            // till then Esc went on to the game and opened its menu too): its letter kept as well. The battle mode's
            // typing is the game's own switch: its Esc the game's as before
            if (k == Key::Escape && !chatkeys::escForLine(f)) return false;
            if (k == Key::Escape && s.escTold++ < 10)
                LOG_INFO("chat: Esc - the line let go, the game's menu not opened");
            s.skipLetter = k == Key::Enter ? 13 : 27;
            return true;
        case Do::History: {
            std::string out;
            if (s.history.step(wp == VK_UP, s.line.text(), out)) s.line.set(out);
            s.key.clear();
            return true;
        }
        case Do::Scroll: {
            const cp::ScrollKey sk = wp == VK_UP     ? cp::ScrollKey::Up
                                     : wp == VK_DOWN  ? cp::ScrollKey::Down
                                     : wp == VK_PRIOR ? cp::ScrollKey::PageUp
                                     : wp == VK_NEXT  ? cp::ScrollKey::PageDown
                                                      : cp::ScrollKey::End;
            s.show.scroll = cp::scrollBy(s.show.scroll, mostScroll(s), s.layout.rows, sk);
            s.key.clear();
            return true;
        }
        case Do::Channel:
            nextChannel(s);
            s.skipLetter = k == Key::Enter ? 13 : 9;  // 3.0.26-beta.31: Enter after a whisper's name too
            return true;
        case Do::Height:
        case Do::Fold: heightKey(s, d == Do::Fold); return true;
    }
    return false;
}

}  // namespace

void install() {
    static bool done = false;
    if (done) return;
    done = true;
    auto* at = reinterpret_cast<uint8_t*>(uintptr_t(kPush));
    uint8_t now[sizeof kPushCode] = {};
    SIZE_T got = 0;
    if (!ReadProcessMemory(GetCurrentProcess(), at, now, sizeof now, &got) || got != sizeof now ||
        std::memcmp(now, kPushCode, sizeof now) != 0) {
        LOG_INFO("chat: the game's lines are not where this build of uaRO.exe has them - the new chat stays empty");
        return;
    }
    auto* t = static_cast<uint8_t*>(VirtualAlloc(nullptr, 16, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    if (!t) return;
    std::memcpy(t, kPushCode, sizeof kPushCode);  // its first instructions, then on to the rest
    t[sizeof kPushCode] = 0xE9;
    const int32_t back = int32_t(uintptr_t(kPush) + sizeof kPushCode -
                                 (reinterpret_cast<uintptr_t>(t) + sizeof kPushCode + 5));
    std::memcpy(t + sizeof kPushCode + 1, &back, 4);
    FlushInstructionCache(GetCurrentProcess(), t, 16);
    g_push = reinterpret_cast<uintptr_t>(t);
    DWORD old = 0;
    if (!VirtualProtect(at, sizeof kPushCode, PAGE_EXECUTE_READWRITE, &old)) return;
    uint8_t jump[sizeof kPushCode];
    jump[0] = 0xE9;
    const int32_t to = int32_t(reinterpret_cast<uintptr_t>(&pushed) - (uintptr_t(kPush) + 5));
    std::memcpy(jump + 1, &to, 4);
    std::memcpy(at, jump, sizeof jump);
    DWORD unused = 0;
    VirtualProtect(at, sizeof kPushCode, old, &unused);
    FlushInstructionCache(GetCurrentProcess(), at, sizeof kPushCode);
    LOG_INFO("chat: the game's lines read as it pushes them into its chat (uaRO.exe 0x%X)", kPush);
}

void packet(const packets::Event& e) {
    State& s = state();
    // 3.0.26-beta.4 (way B, stage 3): the chat packets' words wait for the lines the game pushes of them
    const ULONGLONG now = GetTickCount64();
    s.matcher.saw(now);
    if (const auto* c = std::get_if<packets::Chat>(&e)) {
        s.matcher.heard(cp::Source::Public, c->text, "", now);
    } else if (const auto* o = std::get_if<packets::OwnChat>(&e)) {
        s.matcher.heard(cp::Source::PublicOwn, o->text, "", now);
    } else if (const auto* w = std::get_if<packets::Whisper>(&e)) {
        s.matcher.heard(cp::Source::Whisper, w->text, w->from, now);
    } else if (std::get_if<packets::WhisperResult>(&e)) {
        s.matcher.whisperResult(now);
    } else if (const auto* pc = std::get_if<packets::PartyChat>(&e)) {
        s.matcher.heard(cp::Source::Party, pc->text, "", now);
    } else if (const auto* gc = std::get_if<packets::GuildChat>(&e)) {
        s.matcher.heard(cp::Source::Guild, gc->text, "", now);
    } else if (const auto* a = std::get_if<packets::Announce>(&e)) {
        s.matcher.heard(cp::Source::Announce, a->text, "", now);
    } else if (const auto* wl = std::get_if<packets::WhisperList>(&e)) {  // 3.0.26-beta.7: the blocked list
        s.show.blocked.clear();
        for (const std::string& n : wl->names) s.show.blocked.push_back(utf8(s, n));
        s.show.blockedWaiting = false;
        if (s.listAskedAt && now - s.listAskedAt < 5000) {  // asked by «Заблоковані…»: the game's print of it
            s.listLines = int(wl->names.size()) + 1;          // (its title, the names) kept out of the chat
            s.listUntil = now + 3000;
        }
        s.listAskedAt = 0;
        s.key.clear();
        if (s.listTold++ < 10) LOG_INFO("chat: the blocked list came - %zu names", wl->names.size());
    }
    const uint32_t me = read32(kOwnAccount);
    if (!me) return;
    if (const auto* h = std::get_if<packets::Hit>(&e)) {
        if (h->source != me && h->target != me) return;
        if (h->source == me && h->target != me) s.hitAt[h->target] = GetTickCount64();
        battleHit(s, *h, me);
    } else if (const auto* v = std::get_if<packets::Vanish>(&e)) {
        const auto it = s.hitAt.find(v->id);
        if (it == s.hitAt.end()) return;
        const bool fresh = GetTickCount64() - it->second < kHitKeepMs;
        s.hitAt.erase(it);
        if (v->type == 1 && fresh) killed(s, v->id, me);
    } else if (const auto* p = std::get_if<packets::Pickup>(&e)) {
        if (p->ok && p->amount > 0) picked(s, *p);
    } else if (const auto* x = std::get_if<packets::StatusLong>(&e)) {
        if (x->type == 1 || x->type == 2) experience(s, x->type, x->value);
    }
}

// 3.0.26-beta.14 (the owner 13.12: the chat's microphone - his answers: a phrase goes by itself in 2 s, Esc cancels;
// Windows' own recogniser; a button at the chat): on or off - its button, a setting, the game behind. Off keeps a
// waiting phrase going only when its own button turned it off (the player done speaking); else the words stay for Enter
void micSwitch(State& s, bool on, const char* why, bool keepPending) {
    if (on == s.micOn) return;
    s.micOn = on;
    s.micPaused = false;
    const ULONGLONG now = GetTickCount64();
    if (on) {
        s.problem = voiceline::Problem::None;
        s.problemAt = 0;
        s.lastPhraseAt = s.micAt = now;
        voice::start(s.voiceLanguage);
    } else {
        voice::stop();
        voiceline::micOff(s.heard, now, keepPending);  // 3.0.26-beta.18: by its button - a held phrase goes in 2 s
    }
    s.key.clear();
    LOG_INFO("chat: the microphone %s - %s", on ? "on" : "off", why);
}

// A phrase heard (or an MCP check's): into the line - an empty line's (or the voice's own words') goes in 2 s
void putPhrase(State& s, const std::string& heard, bool dry) {
    const std::string phrase = voiceline::tidy(heard);
    if (phrase.empty()) return;
    std::string out;
    const ULONGLONG now = GetTickCount64();
    if (!voiceline::put(s.heard, s.line.text(), phrase, chatline::kMost, now, out)) {
        LOG_INFO("chat: a phrase heard (%zu bytes) - no room left in the line", phrase.size());
        return;
    }
    s.line.set(out);
    s.history.typed();
    s.key.clear();
    s.voiceDry = dry;
    s.lastPhraseAt = now;
    if (s.phraseTold++ < 40)
        LOG_INFO("chat: a phrase into the line (%zu bytes%s) - %s", phrase.size(), dry ? ", an MCP check's" : "",
                 s.heard.armed ? "goes in 2 s unless Esc" : "after the player's words: Enter sends");
}

// Each frame (and behind): the phrases into the line, the waiting one sent in its time, the game behind or between
// maps (paused; off after a minute out of the maps - the characters' screen), 5 minutes quiet (off), why it stopped
void voiceFrame(State& s, HWND game, bool allowed, bool world) {
    const ULONGLONG now = GetTickCount64();
    voice::tick();  // 3.0.26-beta.16: uaro-voice.exe's lines; a minute paused - it ends
    if (s.micOn && !allowed) micSwitch(s, false, "the chat, its own line or [interface] chat_voice off", false);
    if (!s.micOn || world) s.outAt = 0;
    else if (!s.outAt) s.outAt = now;
    if (s.micOn && s.outAt && now - s.outAt > 60000) micSwitch(s, false, "a minute out of the maps", false);
    if (s.micOn) {
        const bool front = world && game && GetForegroundWindow() == game;
        if (!front && !s.micPaused) {
            voice::stop();
            s.micPaused = true;
            s.heard.armed = false;  // not sent while the player looks elsewhere: Enter sends it
            s.key.clear();
            LOG_INFO("chat: the microphone paused - %s", world ? "the game behind" : "out of the map (a map change?)");
        } else if (front && s.micPaused) {
            s.micPaused = false;
            s.lastPhraseAt = s.micAt = now;
            voice::start(s.voiceLanguage);
            s.key.clear();
            LOG_INFO("chat: the microphone on again - the game in front, on a map");
        }
    }
    if (s.micOn && !s.micPaused) {
        for (const std::string& heard : voice::takePhrases()) putPhrase(s, heard, false);
        // 3.0.26-beta.16: words that came to nothing - the waiting phrase's 2 s anew; the player speaking again - it
        // waits on (the next words join it)
        if (voice::takeDropped()) voiceline::rearm(s.heard, now);
        if (voice::takeSpeech()) {
            if (s.heard.armed && s.voiceHoldTold++ < 40)  // 3.0.26-beta.18: why a phrase waits on - the log
                LOG_INFO("chat: speech again while a phrase waits - it holds (20 s at most)");
            voiceline::hold(s.heard, now);
            s.lastPhraseAt = now;
        }
        if (voice::state() == voiceline::State::Failed) {
            s.problem = voice::problem();
            s.problemCode = voice::problemCode();
            s.problemAt = now;
            micSwitch(s, false, "its recogniser stopped", true);
        } else if (now - s.lastPhraseAt > voiceline::kQuietOffMs) {
            s.problem = voiceline::Problem::Quiet;
            s.problemAt = now;
            micSwitch(s, false, "5 minutes without a phrase", true);
        }
    }
    voiceline::watch(s.heard, s.line.text());
    if (voiceline::due(s.heard, s.line.text(), now)) {
        const size_t bytes = s.heard.text.size();
        s.heard = voiceline::Pending{};
        if (s.voiceDry) {
            s.line.clear();
            s.key.clear();
            LOG_INFO("chat: a phrase's time came - an MCP check's, not sent (%zu bytes)", bytes);
        } else if (ownLine(s)) {
            sendOwn(s, 0, true);
            LOG_INFO("chat: a phrase sent by itself (%zu bytes)", bytes);
        }
        s.voiceDry = false;
    }
    if (s.problemAt && now - s.problemAt > 30000) {
        s.problem = voiceline::Problem::None;
        s.problemAt = 0;
        s.key.clear();
    }
    // 3.0.26-beta.18 (the owner's test 14.12: «not downloaded - click here» stood over the download): gone once the
    // download runs - the bar counts it - or the models are there (a broken model's only by a download anew)
    const bool getting = voice::download().running;
    if ((s.problem == voiceline::Problem::NoModel && (getting || voice::modelsReady())) ||
        (s.problem == voiceline::Problem::Model && getting)) {
        s.problem = voiceline::Problem::None;
        s.problemAt = 0;
        s.key.clear();
    }
}

// The input row's microphone and the bar's words this frame
void voiceShow(State& s) {
    cp::Input& in = s.input;
    const ULONGLONG now = GetTickCount64();
    in.voice = s.voiceWanted && ownLine(s);
    const voiceline::State st = s.micOn ? voice::state() : voiceline::State::Off;
    in.mic = s.micOn ? (st == voiceline::State::Listening && !s.micPaused ? 2 : 1)
                     : s.problem != voiceline::Problem::None ? 3 : 0;
    in.voiceAlert = false;
    in.voiceBar.clear();
    if (!in.voice) return;
    const bool waiting = !s.heard.text.empty() && s.line.text() == s.heard.text;
    if (waiting && s.heard.armed) {
        in.voiceBar = settings::fmt(say(settings::Text::ChatVoiceSendIn),
                                    {std::to_string(std::max(1, voiceline::secondsLeft(s.heard, now)))});
    } else if (waiting) {
        in.voiceBar = say(settings::Text::ChatVoiceKept);
    } else if (s.problem != voiceline::Problem::None) {
        in.voiceAlert = true;
        char code[16];
        std::snprintf(code, sizeof code, "0x%08X", unsigned(s.problemCode));
        switch (s.problem) {  // 3.0.26-beta.16: uaro-voice.exe's (Whisper's) problems
        case voiceline::Problem::NoModel:
            in.voiceBar = say(settings::Text::ChatVoiceNoModel);
            break;
        case voiceline::Problem::Model:
            in.voiceBar = say(settings::Text::ChatVoiceModel);
            break;
        case voiceline::Problem::OldCpu:
            in.voiceBar = say(settings::Text::ChatVoiceOldCpu);
            break;
        case voiceline::Problem::Microphone:
            in.voiceBar = say(settings::Text::ChatVoiceMicrophone);
            break;
        case voiceline::Problem::Quiet:
            in.voiceBar = say(settings::Text::ChatVoiceQuiet);
            break;
        case voiceline::Problem::NoHelper:
            in.voiceBar = say(settings::Text::ChatVoiceNoHelper);
            break;
        default:
            in.voiceBar = settings::fmt(say(settings::Text::ChatVoiceOther), {code});
            break;
        }
    } else if (const voice::Download d = voice::download(); d.running && !s.micOn) {  // 3.0.26-beta.18
        const uint64_t total = d.total ? d.total : voicemodel::totalSize();
        const auto mb = [](uint64_t bytes) { return std::to_string((bytes + (1u << 19)) >> 20); };
        in.voiceBar = settings::fmt(say(settings::Text::VoiceModelGetting),
                                    {std::to_string(voicemodel::percent(d.done, total)), mb(d.done), mb(total)});
    } else if (s.micOn && !s.micPaused && voice::silent()) {  // muted, or Windows keeps desktop programs from it
        in.voiceAlert = true;
        in.voiceBar = say(settings::Text::ChatVoiceSilent);
    } else if (s.micOn && !s.micPaused && st == voiceline::State::Starting) {
        in.voiceBar = say(settings::Text::ChatVoiceStarting);
    } else if (s.micOn && !s.micPaused && st == voiceline::State::Listening && now - s.micAt < 6000) {
        // its first seconds; then the red button. The language in the player's words; auto names none
        const std::string code = voiceline::languageCode(s.voiceLanguage);
        const settings::Text name = code == "uk"   ? settings::Text::ChatVoiceLanguageUkrainian
                                    : code == "ru" ? settings::Text::ChatVoiceLanguageRussian
                                    : code == "en" ? settings::Text::ChatVoiceLanguageEnglish
                                                   : settings::Text::Count;
        in.voiceBar = name == settings::Text::Count
                          ? say(settings::Text::ChatVoiceListeningAuto)
                          : settings::fmt(say(settings::Text::ChatVoiceListening), {say(name)});
    }
}

static void frameInner(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight) {
    State& s = state();
    s.codePage = codePage;
    take(s);  // the lines kept with the chat off too: on, it shows them
    partMark("chat take");  // 3.0.18-beta.171: its part split
    if (on != s.on) {
        s.on = on;
        s.key.clear();
        LOG_INFO("chat: [interface] chat = %d", on ? 1 : 0);
    }
    const bool world = inGameWorld();
    if (const unsigned a = arrivals(); a != s.arrivalsSeen) {  // 3.0.26-beta.7: a new map, a teleport
        s.arrivalsSeen = a;
        const bool was = s.engaged;
        s.engaged = cp::engagedAfter(s.engaged, cp::EngageEvent::NewMap, inputEmpty());
        if (was && !s.engaged && s.arriveTold++ < 10)
            LOG_INFO("chat: let go - a new map or a teleport (its line empty)");
    }
    if (world) holdOldChat(s, on);
    voiceFrame(s, game, on && s.voiceWanted && ownLine(s), world);  // 3.0.26-beta.14: the microphone
    if (!on || !world || !game || k <= 0 || targetWidth <= 0 || targetHeight <= 0) {
        hide(s);
        return;
    }
    // 3.0.11-beta.67: [interface] text_size's too; 3.0.11-beta.75: its size in «Розміщення інтерфейсу»
    const float scale = uistyle::readingScale(k) * hudedit::sizeOf(hudlayout::Part::Chat);
    s.k = float(k);
    s.scale = scale;
    s.targetW = targetWidth;
    s.targetH = targetHeight;
    readInput(s);
    voiceShow(s);  // 3.0.26-beta.14
    partMark("chat input");
    // 3.0.11-beta.240: a command's words sent (the field empty again) - its channel and whisper put back
    if (ownLine(s)) absorbStray(s);  // 3.0.26-beta.3
    const bool fieldEmpty = ownLine(s) ? (!wordsEdit() || editText(wordsEdit()).empty()) : s.input.text.empty();
    if (s.restoreOn && (fieldEmpty || GetTickCount64() - s.restoreAt > 3000)) {
        s.restoreOn = false;
        write32(kMode, uint32_t(s.restoreMode));
        setName(s, s.restoreName);
    }
    if (s.searching) {  // 3.0.11-beta.284: the field shows the search's words
        if (wordsEdit() == 0 || read32(kFocus) != wordsEdit()) {
            s.searching = false;
            s.search.clear();
            s.key.clear();
            LOG_INFO("chat: the search closed (the field left)");
        } else {
            s.input.text = s.search;
            s.input.caret = std::string::npos;
            s.input.anchor = std::string::npos;  // 3.0.26-beta.3
            s.input.counter.clear();
            s.input.whisper.clear();
            s.input.whisperFocus = false;
            s.input.searching = true;
        }
    }
    const ULONGLONG now = GetTickCount64();
    if (s.backAt && now - s.backAt >= 60) {  // 3.0.22-beta.48: Backspace's after
        const uint32_t words = wordsEdit();
        const bool focus = words && read32(kFocus) == words;
        const int len = words ? int(editText(words).size()) : -1;
        ++s.backTold;
        LOG_INFO("chat: Backspace - the field %s the keys (%s before), its words %d bytes (%d before), the focus at "
                 "0x%X, the field 0x%X", focus ? "has" : "lost", s.backFocus ? "had" : "had not", len, s.backLen,
                 read32(kFocus), words);
        s.backAt = 0;
    }
    int cx = 0, cy = 0;
    cp::Hit hit;
    if (windowstack::hudCursor(cx, cy) && s.layout.w > 0)
        hit = cp::hitTest(s.layout, s.rows, s.show, float(cx) * float(k) - float(s.layout.x),
                          float(cy) * float(k) - float(s.layout.y));
    const bool over = hit.part != cp::Part::None;
    partMark("chat hover");
    const bool busy = !s.input.text.empty() || s.input.whisperFocus || (s.input.battle && s.input.typing) ||
                      (s.input.own && s.input.typing);  // 3.0.26-beta.3: the caret in the own line
    if (s.folded && !busy) {  // Alt+F10: out of sight until one types
        hide(s);
        return;
    }
    // 3.0.11-beta.240: [interface] chat_fade - its ground fades after this long idle; 0 never
    const bool quiet = s.fadeMs > 0 && !busy && !over && s.show.scroll == 0 && now - s.lastLine > s.fadeMs;
    s.show.hoverTab = hit.part == cp::Part::Tab ? hit.index : -1;
    s.show.hoverLine = hit.part == cp::Part::Name ? hit.index : -1;
    s.show.hoverMode = hit.part == cp::Part::Mode;
    s.show.hoverClear = hit.part == cp::Part::Clear;
    s.show.hoverNewer = hit.part == cp::Part::Newer;
    s.show.hoverAddTab = hit.part == cp::Part::AddTab;  // 3.0.26-beta.6
    s.show.hoverBlocked = hit.part == cp::Part::Blocked;  // 3.0.26-beta.7
    s.show.hoverUnblock = hit.part == cp::Part::Unblock ? hit.index : -1;
    if (s.show.blockedWaiting && now - s.listAskedAt > 5000) s.show.blockedWaiting = false;  // no answer
    if (s.show.scroll == 0) {  // at the newest: all seen
        s.show.newer = 0;
        if (!s.rowSerials.empty()) s.seenSerial = std::max(s.seenSerial, s.rowSerials.back());
    }
    s.show.hoverItem = hit.part == cp::Part::Item ? hit.index : -1;
    s.show.hoverLink = hit.part == cp::Part::Link ? hit.index : 0;  // 3.0.11-beta.244
    s.show.hoverBar = hit.part == cp::Part::Bar || s.barDrag;      // 3.0.11-beta.245
    s.show.hoverFilters = hit.part == cp::Part::Filters;  // 3.0.11-beta.243
    s.show.hoverSearch = hit.part == cp::Part::Search;    // 3.0.18-beta.105
    s.show.hoverFold = hit.part == cp::Part::Fold;        // 3.0.22-beta.48
    s.show.hoverUp = hit.part == cp::Part::Up;            // 3.0.26-beta.5: the classic look's parts
    s.show.hoverDown = hit.part == cp::Part::Down;
    s.show.hoverNameField = hit.part == cp::Part::NameField;
    s.show.hoverWhispers = hit.part == cp::Part::Whispers;
    s.show.hoverVoice = hit.part == cp::Part::Voice;  // 3.0.26-beta.14
    s.show.hoverVoiceBar = hit.part == cp::Part::VoiceBar;
    s.show.hoverChannels = hit.part == cp::Part::Channels;
    s.show.hoverPopup = hit.part == cp::Part::Popup ? hit.index : -1;
    if (s.show.popup == 2) {  // the channels' list: the ones the character lacks dim
        s.show.hasParty = inParty();
        s.show.hasGuild = inGuild();
    }
    s.show.folded = s.customRows == 0 && s.height % cp::kHeightCount == cp::kFoldedHeight;
    s.overChat = over;
    s.overRows = over && (hit.part == cp::Part::Lines || hit.part == cp::Part::Name || hit.part == cp::Part::Link);
    s.show.hoverFilter = hit.part == cp::Part::Filter ? hit.index : -1;
    s.show.hoverRowLine = hit.part == cp::Part::Lines || hit.part == cp::Part::Name ? hit.index : -1;
    {
        SYSTEMTIME st{};
        GetLocalTime(&st);
        s.show.clockSec = st.wHour * 3600 + st.wMinute * 60 + st.wSecond;
        s.show.nowMs = GetTickCount64();
    }
    s.show.peopleUnread.clear();
    for (const std::string& p : s.show.people) s.show.peopleUnread.push_back(s.personUnread[p]);
    if (!s.sizeRead) readSize(s);
    if (s.show.popup == cp::kPopupTab) {  // 3.0.26-beta.6: a tab's menu under its tab, wherever that went; gone - shut
        s.show.popupTab = -1;
        for (size_t i = cp::kTabs; i < s.layout.tabRefs.size(); ++i)
            if (s.layout.tabRefs[i].own == s.menuTab.own && s.layout.tabRefs[i].person == s.menuTab.person)
                s.show.popupTab = int(i);
        if (s.show.popupTab < 0) s.show.popup = 0;
    }
    s.show.hoverGrip = hit.part == cp::Part::Grip || s.sizing;
    s.layout = cp::layout(int(std::lround(10 * scale)), targetHeight - int(std::lround(10 * scale)), scale,
                          s.customRows > 0 ? s.customRows : cp::kHeights[s.height % cp::kHeightCount],
                          quiet && !s.sizing, s.show,
                          s.input, texts(), measure, cp::fitWidth(s.width, scale, targetWidth));  // .26-beta.3
    hudedit::place(hudlayout::Part::Chat, float(k), targetWidth, targetHeight, s.layout.w, s.layout.h, s.layout.x,
                   s.layout.y);  // 3.0.11-beta.75: where the player put it
    partMark("chat layout");
    makeRows(s);
    partMark("chat rows");
    s.show.lineTimes.clear();  // 3.0.11-beta.243: the rows' lines' times (the one pointed at shows its own)
    if (s.rowsVersion == s.version)
        for (const cp::Line* l : s.rowLines) s.show.lineTimes.push_back(l->ms);
    s.show.scroll = std::min(s.show.scroll, mostScroll(s));
    const cp::Input& in = s.input;
    const bool caret =
        !quiet && in.caretOn && (in.whisperFocus || (in.typing && (in.own || !in.text.empty())));  // .26-beta.3
    std::string key = std::to_string(s.version) + ';' + s.rowsKey + ';' + std::to_string(s.layout.w) + 'x' +
                      std::to_string(s.layout.h) + ';' + std::to_string(scale) + ';' + (quiet ? "q" : "") +
                      std::to_string(s.show.scroll) + ';' + std::to_string(s.show.hoverTab) + ',' +
                      std::to_string(s.show.hoverLine) + (s.show.hoverMode ? "m" : "") +
                      (s.show.hoverClear ? "c" : "") + (s.show.hoverNewer ? "n" : "") + ';';
    for (int u : s.show.unread) key += std::to_string(u) + ',';
    key += std::to_string(s.show.hoverRowLine) +
           (s.show.hoverRowLine >= 0 ? std::to_string(s.show.clockSec / 60) : std::string()) +
           (s.show.filtersOpen ? "F" : "") + (s.show.hoverFilters ? "f" : "") + (s.show.hoverSearch ? "q" : "") +
           std::to_string(s.show.hoverFilter) +
           ';';  // 3.0.11-beta.243
    // 3.0.11-beta.242: the whispers' row, the one chosen, a name's menu; 3.0.11-beta.241: the grip pointed at
    key += ';' + s.show.person + '|' + (s.show.hoverAddTab ? "+" : "") + std::to_string(s.show.ownTab) + ':' +
           std::to_string(s.show.ownTabs.size()) + ',' + std::to_string(s.show.newer) + ',' +
           std::to_string(s.show.popupTab) + ',' + std::to_string(s.show.menuLine) +
           ',' + std::to_string(s.show.hoverItem) + (s.show.hoverGrip ? "g" : "") + (s.show.menuNamed ? "N" : "") +
           std::to_string(s.show.hoverLink) + (s.show.hoverBar ? "b" : "") + ';';
    key += std::string(s.show.look == cp::Look::Classic ? "C" : "M") + std::to_string(s.show.popup) + ',' +
           std::to_string(s.show.hoverPopup) + (s.show.hoverUp ? "u" : "") + (s.show.hoverDown ? "d" : "") +
           (s.show.hoverNameField ? "n" : "") + (s.show.hoverWhispers ? "w" : "") +
           (s.show.hoverChannels ? "h" : "") + (s.show.hasParty ? "P" : "") + (s.show.hasGuild ? "G" : "") + ';';
    for (size_t i = 0; i < s.show.people.size(); ++i)
        key += s.show.people[i] + ':' + std::to_string(s.show.peopleUnread[i]) + ',';
    key += ';' + std::to_string(s.show.selA.row) + ':' + std::to_string(s.show.selA.at) + '-' +  // 3.0.26-beta.7
           std::to_string(s.show.selB.row) + ':' + std::to_string(s.show.selB.at) + (s.show.hoverBlocked ? "B" : "") +
           std::to_string(s.show.hoverUnblock) + (s.show.blockedWaiting ? "W" : "") + ';';
    for (const std::string& b : s.show.blocked) key += b + ',';
    key += ';' + in.text + '|' + std::to_string(in.caret) + '|' + std::to_string(in.anchor) + '|' + in.whisper + '|' +
           std::to_string(in.mode) +
           (in.whisperFocus ? "f" : "") + (in.battle ? "b" : "") + (in.walk ? "w" : "") + (in.typing ? "t" : "") +
           (caret ? "|" : "");
    if (in.voice)  // 3.0.26-beta.14: the microphone, its bar
        key += ";V" + std::to_string(in.mic) + (in.voiceAlert ? "!" : "") + (s.show.hoverVoice ? "h" : "") +
               (s.show.hoverVoiceBar ? "b" : "") + in.voiceBar;
    if (const std::string drawn = key + '#' + std::to_string(uistyle::generation()) + (uaui::ready() ? "u" : "");
        drawn != s.key) {  // its grounds (3.0.18-beta.32: uaUI's or the picture)
        s.key = drawn;
        render(s);
        partMark("chat key, drawn anew");
    } else {
        partMark("chat key");
    }
    s.shown = true;
    block(s, game);
    partMark("chat block");
}

bool panelBox(int& x, int& y, int& w, int& h) {
    const State& s = state();
    if (!s.shown) return false;
    x = s.layout.x;
    y = s.layout.y;
    w = s.layout.w;
    h = s.layout.h;
    return true;
}

// 3.0.18-beta.32 (docs/superpowers/plans/2026-11-09-uaui-migration.md, stage 5 - by hand): the chat in RmlUi's
// markup, line by line as core chatpanel paints it - its glass (fainter while quiet), the tabs (the shown one's gold
// line, the unread badges), the input, the channel's chip and chevron, ✕, the caret, «нові ↓», the hints' card, the
// whispers' people chips, the corner's grip, the scroll bar, the filters' gear and menu, a name's menu, the name or
// link pointed at underlined; the words where core chatpanel places them. A part of the screen (not a window)
static void fillSheet(State& s, uisheet::Content& c) {
    const cp::Layout& L = s.layout;
    const cp::Show& sh = s.show;
    const cp::Input& in = s.input;
    const cp::Texts t = texts();
    const float sc = L.s;
    constexpr uint32_t kCard = 0x10141C, kWhite = 0xFFFFFF, kBlack = 0x000000, kGold = 0xF3C653, kAccent = 0x5DB2FF;
    constexpr uint32_t kMuted = cp::kMuted, kChosen = 0x4A7FD0;  // .26-beta.7: chosen words
    const cp::View v = cp::view(L, s.rows, in, sh, t, measure);
    // 3.0.26-beta.5 (the chat's way B, stage 4; the owner 13.12: «Б»): «Класичний» - the original's strip
    const bool classic = sh.look == cp::Look::Classic;
    auto& u = c.under;
    const auto icon = [&](uiicons::Icon which, const panel::Box& b, uint32_t rgb, float alpha, float stroke) {
        const int px = std::max(4, int(std::ceil(b.w)));
        const std::string key = "u" + std::to_string(int(which)) + ':' + std::to_string(px) + ':' +
                                std::to_string(rgb);
        const std::string src = s.sheet.made(key, px, px, [&](panel::Picture& p) {
            uiicons::draw(p, which, 0, 0, float(px), rgb, alpha, stroke);
        });
        c.icons.push_back(uisheet::Icon{b.x, b.y, float(px), float(px), 1, src});
    };
    c.w = float(L.w), c.h = float(L.h);
    c.op = L.quiet ? 0.72f : 1.0f;
    // 3.0.24-beta.55 (the audit 28.11, H7: the quiet chat's white lines hard to read over light stones): its ground
    // at 0.6 of the panels' while quiet (0.45 before)
    if (classic)  // a dark see-through strip, square, no rim
        c.rect(u, L.glass, 0, kBlack, (L.quiet ? 0.6f : 1.0f) * uistyle::chat() * 0.72f);
    else
        c.rect(u, L.glass, 10 * sc, kCard, L.quiet ? uistyle::chat() * 0.6f : uistyle::chat(), kWhite,
               L.quiet ? 0.04f : 0.09f, 1.0f * sc);
    for (size_t i = 0; i < L.tabs.size(); ++i) {
        const panel::Box& b = L.tabs[i];
        const bool on = cp::tabOn(L, sh, i);  // 3.0.26-beta.6: the people's and the own tabs too
        if (classic) {  // the tab shown on a lighter ground, square
            if (on || int(i) == sh.hoverTab) c.rect(u, b, 0, kWhite, on ? 0.13f : 0.06f);
        } else {
            if (on || int(i) == sh.hoverTab) c.rect(u, b, 7 * sc, kWhite, on ? 0.07f : 0.04f);
            if (on)
                c.rect(u, panel::Box{b.x + L.tabPad / 2 - 1 * sc, b.y + b.h - 3 * sc, b.w - L.tabPad + 2 * sc, 2 * sc},
                       1 * sc, kGold, 0.95f);  // 3.0.26-beta.29: under the words, the room round them as it is
        }
        if (i < v.badges.size()) c.rect(u, v.badges[i], v.badges[i].h / 2, kAccent, 0.95f);
    }
    if (L.addTab.w > 0) {  // 3.0.26-beta.6: «+» - an own tab
        const panel::Box& b = L.addTab;
        if (sh.hoverAddTab || sh.popup == cp::kPopupAddTab) c.rect(u, b, classic ? 0 : 6 * sc, kWhite, 0.10f);
        const float side = 12 * sc;
        icon(uiicons::Icon::Plus, panel::Box{b.x + (b.w - side) / 2, b.y + (b.h - side) / 2, side, side},
             sh.hoverAddTab ? kWhite : kMuted, 1.0f, 2.2f);
    }
    for (const panel::Box& b : v.selection) c.rect(u, b, 0, kChosen, 0.45f);  // 3.0.26-beta.7: the chosen words
    for (size_t i = 0; i < v.mentions.size(); ++i) {  // 3.0.26-beta.6: one's own name - gold at the left
        if (i < v.mentionTints.size()) c.rect(u, v.mentionTints[i], 0, kGold, 0.08f);
        c.rect(u, v.mentions[i], 1 * sc, kGold, 0.95f);
    }
    c.rect(u, panel::Box{0, L.tabsRow.h, L.glass.w, 1 * sc}, 0, kWhite, 0.06f);
    // 3.0.24-beta.47 (the owner: «в светлой форме чат должен быть похож на чат с оригинала»): the light tone's line
    // white as the original's, its words and caret dark (the strip stays dark: uitheme Theme::whiteLine)
    const bool whiteLine = !classic && uaui::themeOf(uitheme::Group::Chat).whiteLine;
    constexpr uint32_t kInk = cp::kInk, kInkQuiet = cp::kInkQuiet;
    if (classic) {  // the white line across its bottom - grey while the keys walk (the walk or the battle mode)
        const bool grey = cp::keysWalk(in);  // 3.0.26-beta.15: white while the whisper's name field has the keys
        c.rect(u, L.input, 0, grey ? 0xB9BFC9 : kWhite, grey ? 0.9f : 0.97f);
        if (sh.hoverNameField || in.whisperFocus) c.rect(u, L.name, 3 * sc, kInk, in.whisperFocus ? 0.08f : 0.05f);
        c.rect(u, panel::Box{L.name.x + L.name.w + 3 * sc, L.input.y + 6 * sc, 1 * sc, L.input.h - 12 * sc}, 0, kInk,
               0.25f);  // the name field's divider
        c.rect(u, L.mode, L.mode.h / 2, kInk, sh.hoverMode ? 0.15f : 0.08f);  // the chip: a grey pill, its dot
        c.rect(u, v.dot, v.dot.w / 2, v.dotRgb, 1.0f, kInk, 0.45f, 1.0f * sc);
        if (L.clear.w > 0 && sh.hoverClear) c.rect(u, L.clear, 3 * sc, kInk, 0.08f);
        const auto round = [&](const panel::Box& b, bool hover, bool open, uiicons::Icon which) {
            const cp::Fill f = cp::roundButton(hover, open);  // 3.0.27-beta.6: solid - its white icon readable
            c.rect(u, b, b.w / 2, f.rgb, f.alpha);
            const float side = std::floor(b.w * 0.62f);
            icon(which, panel::Box{b.x + (b.w - side) / 2, b.y + (b.h - side) / 2, side, side}, kWhite, 1.0f, 2.4f);
        };
        round(L.whispersButton, sh.hoverWhispers, sh.popup == 1, uiicons::Icon::Friends);  // the whisper list
        round(L.channelsButton, sh.hoverChannels, sh.popup == 2, uiicons::Icon::Down);     // the channels
        for (int k2 = 0; k2 < 2; ++k2) {  // ▲ ▼ and the scroll's track between them
            const panel::Box& b = k2 ? L.down : L.up;
            const bool hover = k2 ? sh.hoverDown : sh.hoverUp;
            if (hover) c.rect(u, b, 0, kWhite, 0.12f);
            icon(k2 ? uiicons::Icon::PadDown : uiicons::Icon::PadUp, b, kWhite, hover ? 0.95f : 0.62f, 3.0f);
        }
        c.rect(u, L.bar, 0, kWhite, 0.07f);
    } else if (whiteLine) {
        c.rect(u, L.input, 8 * sc, kWhite, 0.96f, 0x9AA3B5, 0.55f, 1.0f * sc);
    } else {
        c.rect(u, L.input, 8 * sc, kBlack, 0.38f, kWhite, 0.10f, 1.0f * sc);
    }
    // 3.0.24-beta.48 (the laptop: «Усі» gone on the white line - its chip white): a light channel's chip dark there
    const auto light = [](uint32_t rgb) {
        return 0.2126f * float((rgb >> 16) & 0xFF) + 0.7152f * float((rgb >> 8) & 0xFF) + 0.0722f * float(rgb & 0xFF) >
               150.0f;
    };
    const bool inkChip = whiteLine && light(v.chipRgb);
    const uint32_t chip = inkChip ? kInk : v.chipRgb;
    if (!classic) {
        c.rect(u, L.mode, 6 * sc, chip, sh.hoverMode ? 0.22f : inkChip ? 0.09f : 0.16f);
        if (v.chevron.w > 0) icon(uiicons::Icon::Down, v.chevron, chip, 0.9f, 2.4f);
        if (L.clear.w > 0 && sh.hoverClear) c.rect(u, L.clear, 5 * sc, kWhite, 0.14f);
    }
    // 3.0.26-beta.5: the own line's chosen words seen (3.0.26-beta.3 chose them unseen)
    c.rect(u, v.chosen, 2 * sc, kAccent, classic || whiteLine ? 0.32f : 0.42f);
    c.rect(u, v.caret, 0, whiteLine ? kInk : v.caretRgb, 0.95f);
    if (L.newer.w > 0) c.rect(u, L.newer, 6 * sc, kAccent, sh.hoverNewer ? 0.45f : 0.28f);
    for (const panel::Box& b : v.pills)  // 3.0.24-beta.55 (the audit 28.11, CH3): the repeat «×2» a pill apart;
        c.rect(u, b, b.h / 2, cp::kPillRgb, cp::kPillAlpha, kWhite, 0.18f, 1.0f * sc);  // .25-beta.9: its ground dark
    if (L.hints.w > 0) c.rect(u, L.hints, 8 * sc, kCard, 0.96f, kWhite, 0.14f, 1.0f * sc);
    const float a = sh.hoverGrip ? 0.8f : L.quiet ? 0.15f : 0.35f;  // the corner's grip: two short slants
    for (int k = 0; k < 2; ++k) {
        const float d = (5 + 4 * float(k)) * sc;
        for (float t2 = 0; t2 < d; t2 += 1.0f * sc)
            c.rect(u, panel::Box{L.grip.x + L.grip.w - 4 * sc - d + t2, L.grip.y + 4 * sc + t2, 1.2f * sc, 1.2f * sc},
                   0, kWhite, a);
    }
    if (v.thumb.w > 0) {
        if (!classic) c.rect(u, L.bar, L.bar.w / 2, kWhite, 0.05f);
        c.rect(u, v.thumb, classic ? 0 : v.thumb.w / 2, kWhite, sh.hoverBar ? 0.45f : 0.25f);
    }
    if (L.filtersButton.w > 0) {
        const panel::Box& b = L.filtersButton;
        if (sh.hoverFilters || sh.filtersOpen) c.rect(u, b, 6 * sc, kWhite, 0.10f);
        const float side = 14 * sc;
        icon(uiicons::Icon::Gear, panel::Box{b.x + (b.w - side) / 2, b.y + (b.h - side) / 2, side, side},
             sh.hide ? kGold : kMuted, 1.0f, 2.0f);
    }
    if (L.foldButton.w > 0) {  // 3.0.22-beta.48: «—» (gold while folded)
        const panel::Box& b = L.foldButton;
        if (sh.hoverFold) c.rect(u, b, 6 * sc, kWhite, 0.10f);
        c.rect(u, panel::Box{b.x + 6 * sc, b.y + b.h / 2 - 1 * sc, b.w - 12 * sc, 2 * sc}, 1 * sc,
               sh.folded ? kGold : kMuted, 1.0f);
    }
    if (L.searchButton.w > 0) {  // 3.0.18-beta.105: the search's magnifier (gold while it searches)
        const panel::Box& b = L.searchButton;
        if (sh.hoverSearch || s.searching) c.rect(u, b, 6 * sc, kWhite, s.searching ? 0.14f : 0.10f);
        const float side = 13 * sc;
        icon(uiicons::Icon::Search, panel::Box{b.x + (b.w - side) / 2, b.y + (b.h - side) / 2, side, side},
             s.searching ? kGold : kMuted, 1.0f, 2.0f);
    }
    auto& o = c.over;
    auto& top = c.topBoxes;  // 3.0.26-beta.7: the menus over the rows' words (their words: cp::Words::top)
    if (L.voiceButton.w > 0) {  // 3.0.26-beta.14: the microphone - red listening, amber starting, gold stopped by a
        // problem; off: the classic's blue round button, the card's quiet one
        const panel::Box& b = L.voiceButton;
        const uint32_t lit = in.mic == 2 ? 0xE5483D : in.mic == 1 ? 0xE39B2D : in.mic == 3 && classic ? 0xB8923A : 0;
        const cp::Fill blue = cp::roundButton(sh.hoverVoice, false);  // 3.0.27-beta.6: as the others
        if (classic || lit)
            c.rect(u, b, b.w / 2, lit ? lit : blue.rgb, lit ? 1.0f : blue.alpha);
        else if (sh.hoverVoice)
            c.rect(u, b, b.w / 2, kWhite, 0.12f);
        const float side = std::floor(b.w * 0.62f);
        icon(uiicons::Icon::Mic, panel::Box{b.x + (b.w - side) / 2, b.y + (b.h - side) / 2, side, side},
             classic || lit ? kWhite : in.mic == 3 ? kGold : kMuted, 1.0f, 2.2f);
    }
    if (L.voiceBar.w > 0)  // its bar over the rows' words (its words: cp::Words::top)
        c.rect(top, L.voiceBar, 6 * sc, kCard, 0.97f, in.voiceAlert ? kGold : in.mic == 2 ? 0xE5483D : kWhite,
               in.voiceAlert || sh.hoverVoiceBar ? 0.6f : 0.22f, 1.0f * sc);
    if (L.filtersMenu.w > 0) {
        c.rect(top, L.filtersMenu, 8 * sc, kCard, 0.97f, kWhite, 0.16f, 1.0f * sc);
        for (size_t i = 0; i < L.filters.size(); ++i) {
            const panel::Box& f = L.filters[i];
            if (int(i) == sh.hoverFilter) c.rect(top, f, 6 * sc, kWhite, 0.08f);
            const bool on = !(sh.hide & (1 << i));
            c.rect(top, panel::Box{f.x + 6 * sc, f.y + (f.h - 12 * sc) / 2, 12 * sc, 12 * sc}, 3 * sc,
                   on ? kGold : kWhite, on ? 0.9f : 0.05f, on ? kGold : kWhite, 0.6f, 1.0f * sc);
        }
        if (L.blockedItem.w > 0) {  // «Заблоковані…» under a thin line
            const panel::Box& b = L.blockedItem;
            c.rect(top, panel::Box{b.x + 6 * sc, b.y, b.w - 12 * sc, 1 * sc}, 0, kWhite, 0.12f);
            if (sh.hoverBlocked) c.rect(top, b, 6 * sc, kWhite, 0.08f);
        }
    }
    if (L.menu.w > 0) {
        c.rect(top, L.menu, 8 * sc, kCard, 0.97f, kWhite, 0.16f, 1.0f * sc);
        if (sh.hoverItem >= 0 && sh.hoverItem < int(L.items.size()))
            c.rect(top, L.items[size_t(sh.hoverItem)], 6 * sc, kWhite, 0.10f);
    }
    for (const cp::Underline& x : v.underlines) c.rect(o, x.box, 0, x.rgb, 0.8f);
    if (L.popup.w > 0) {  // 3.0.26-beta.5: a round button's list - over everything, the rows' words too
        c.rect(c.topBoxes, L.popup, 0, kCard, 0.97f, kWhite, 0.16f, 1.0f * sc);
        if (sh.hoverPopup >= 0 && size_t(sh.hoverPopup) < L.popupItems.size())
            c.rect(c.topBoxes, L.popupItems[size_t(sh.hoverPopup)], 0, kWhite, 0.10f);
        for (size_t i = 0; i < L.popupSide.size(); ++i)  // 3.0.26-beta.7: a blocked name's «Розблокувати»
            c.rect(c.topBoxes, L.popupSide[i], 4 * sc, kWhite, int(i) == sh.hoverUnblock ? 0.16f : 0.06f);
        for (const cp::Underline& d : v.popupDots) c.rect(c.topBoxes, d.box, d.box.w / 2, d.rgb, 1.0f, kBlack, 0.4f,
                                                          1.0f * sc);
        c.sayInto(c.topWords, cp::popupWords(L, in, sh, t));
    }
    std::vector<cp::Words> words = cp::words(L, s.rows, in, sh, t, measure);
    if (whiteLine) {  // .47: the white line's words dark (the channel's chip keeps its colour)
        const auto inside = [](const panel::Box& b, const panel::Box& in) {
            const float x = b.x + b.w / 2, y = b.y + b.h / 2;
            return in.w > 0 && x >= in.x && x <= in.x + in.w && y >= in.y && y <= in.y + in.h;
        };
        for (cp::Words& w : words)
            if (inside(w.box, L.mode))
                w.rgb = inkChip ? kInk : w.rgb;  // .48: «Усі»'s white words dark; a channel's colour kept
            else if (inside(w.box, L.input))
                w.rgb = w.rgb == cp::kMuted ? kInkQuiet : kInk;
    }
    // 3.0.26-beta.7: the menus' words in the top layer, over the rows' (before: the rows' showed through them)
    const auto menusFrom = std::stable_partition(words.begin(), words.end(), [](const cp::Words& w) { return !w.top; });
    std::vector<cp::Words> menus(std::make_move_iterator(menusFrom), std::make_move_iterator(words.end()));
    words.erase(menusFrom, words.end());
    c.say(words);
    if (!menus.empty()) c.sayInto(c.topWords, menus);
    if (classic) {  // 3.0.26-beta.5: the rows' words with the original's dark outline
        const char* outline = sc >= 1.75f ? " outline2" : " outline";
        for (uisheet::Word& w : c.words) {
            const float x = w.x + w.w / 2, y = w.y + w.h / 2;
            if (x >= L.lines.x && x <= L.lines.x + L.lines.w && y >= L.lines.y && y <= L.lines.y + L.lines.h)
                w.cls += outline;
        }
    }
}

void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight) {
    frameInner(game, on, codePage, k, targetWidth, targetHeight);
    State& s = state();
    s.sheetShown = s.sheet.frame("chat", s.shown, false, s.layout.x, s.layout.y, s.sheetGen,
                                 [&](uisheet::Content& c) { fillSheet(s, c); });
}

void draw(FrameRecord& record, gpu::Renderer& renderer) {
    (void)record;  // the old edition (its picture) gone: uaUI draws it
    (void)renderer;
}

// 3.0.26-beta.7 (stage 5b): a press on the rows let go unmoved - the name's or the link's click (as the press did)
void clickRow(State& s, const cp::Hit& h) {
    const char* did = "";
    if (h.part == cp::Part::Link) {  // 3.0.11-beta.244: a thing or a monster in «Довідник»
        if (h.index > 0)
            referencewin::openItem(h.index);
        else if (h.index < 0)
            referencewin::openMob(-h.index);
        did = "a link to «Довідник»";
    } else if (h.part == cp::Part::Name && s.selSerial != 0 && s.rowsVersion == s.version) {  // the line by serial
        const auto it = std::find(s.rowSerials.begin(), s.rowSerials.end(), s.selSerial);
        const size_t i = size_t(it - s.rowSerials.begin());
        if (it != s.rowSerials.end() && i < s.rowLines.size() && !s.rowLines[i]->who.empty()) {
            const bool set = setName(s, s.rowLines[i]->who);
            giveKeys(wordsEdit());
            if (set) walkmodewin::typeNow();  // 3.0.26-beta.12: the walk mode's letters type the whisper
            did = set ? "a name clicked - the whisper goes to it" : "a name clicked - the game's field not found";
        }
    }
    if (*did && s.clicksTold++ < 12) LOG_INFO("chat: %s", did);
}

// A press on the rows: the chosen words gone, new ones from here once it moves (the own line's chosen ones go too)
void startChoosing(State& s, const cp::Hit& h, float tx, float ty) {
    clearChosen(s);
    if (s.line.hasSelection()) s.line.place(s.line.caret(), false);
    s.selecting = true, s.selMoved = false;
    s.selX = tx, s.selY = ty;
    s.selHit = h;
    s.selSerial = h.part == cp::Part::Name && h.index >= 0 && size_t(h.index) < s.rowSerials.size()
                      ? s.rowSerials[size_t(h.index)]
                      : 0;
    const cp::Spot a =
        cp::spotAt(s.layout, s.rows, s.show.scroll, tx - float(s.layout.x), ty - float(s.layout.y), measure);
    if (a.row < 0) return;
    s.show.selA = s.show.selB = a;
    s.selFrom = s.selTo = cp::anchorAt(s.rows, s.rowSerials, a.row);
    s.selFromAt = s.selToAt = a.at;
}

// The server's blocked list asked (0x00d3; its answer 0x00d4 - packet())
void askBlocked(State& s) {
    const bool sent = itemnet::sendOwn(itempackets::whisperListAsk());
    s.listAskedAt = sent ? GetTickCount64() : 0;
    s.show.blockedWaiting = sent;
    if (s.listTold++ < 10) LOG_INFO("chat: the blocked list asked - %s", sent ? "sent" : "not sent (no connection)");
}

bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result) {
    State& s = state();
    if (!s.shown) return false;
    const bool button = mouseButton(m);
    if (!button && m != WM_MOUSEWHEEL &&
        !(m == WM_MOUSEMOVE && (s.sizing || s.barDrag || s.selecting || s.fieldDrag)))  // .26-beta.7: the last two
        return false;
    float tx = 0, ty = 0;  // 3.0.11-beta.43: where the game's cursor stands, as the hover
    if (!pointerInTarget(game, m, lp, s.k, s.targetW, s.targetH, tx, ty)) return false;
    if (s.barDrag) {  // 3.0.11-beta.245: the scroll bar's thumb dragged - the history follows
        s.show.scroll = std::clamp(cp::scrollAt(s.layout, s.rows.size(), ty - float(s.layout.y)), 0, mostScroll(s));
        if (m == WM_LBUTTONUP) s.barDrag = false;
        s.key.clear();
        result = 0;
        return true;
    }
    if (s.sizing) {  // 3.0.11-beta.241: its corner dragged - the width and the rows follow, kept when let go
        cp::sizeTo(s.layout, tx, ty, s.width, s.customRows);
        if (m == WM_LBUTTONUP) {
            s.sizing = false;
            keepSize(s);
            LOG_INFO("chat: its size by its corner - %d wide, %d rows", s.width, s.customRows);
        }
        s.key.clear();
        result = 0;
        return true;
    }
    if (s.fieldDrag && m != WM_MOUSEWHEEL) {  // 3.0.26-beta.7: a press in the own line dragged - chosen to here
        if (ownLine(s) && m != WM_LBUTTONDOWN)
            s.line.place(cp::fieldByteAt(s.layout, s.input, measure, tx - float(s.layout.x)), true);
        if (m != WM_MOUSEMOVE) s.fieldDrag = false;
        if (m != WM_LBUTTONDOWN) {
            s.key.clear();
            result = 0;
            return true;
        }
    }
    if (s.selecting && m != WM_MOUSEWHEEL) {  // 3.0.26-beta.7: a press on the rows - moved: their words chosen
        if (!s.selMoved && std::fabs(tx - s.selX) + std::fabs(ty - s.selY) > 4.0f) s.selMoved = true;
        if (s.selMoved && m != WM_LBUTTONDOWN) {
            const cp::Spot b = cp::spotAt(s.layout, s.rows, s.show.scroll, tx - float(s.layout.x),
                                          ty - float(s.layout.y), measure);
            if (b.row >= 0) {
                s.show.selB = b;
                s.selTo = cp::anchorAt(s.rows, s.rowSerials, b.row);
                s.selToAt = b.at;
            }
        }
        if (m != WM_MOUSEMOVE) {  // let go (or another press - its let-go lost): unmoved, the click
            s.selecting = false;
            if (m == WM_LBUTTONUP && !s.selMoved)
                clickRow(s, s.selHit);
            else if (cp::hasSelection(s.show) && s.chooseTold++ < 10)
                LOG_INFO("chat: words chosen in the rows by the mouse");
        }
        if (m != WM_LBUTTONDOWN) {
            s.key.clear();
            result = 0;
            return true;
        }
    }
    const cp::Hit h = cp::hitTest(s.layout, s.rows, s.show, tx - float(s.layout.x), ty - float(s.layout.y));
    if (m == WM_LBUTTONDOWN || m == WM_RBUTTONDOWN) {  // 3.0.23-beta.14: a click on it takes it up, away lets it go
        const bool was = s.engaged;
        s.engaged = cp::engagedAfter(s.engaged, h.part == cp::Part::None ? cp::EngageEvent::ClickAway
                                                                         : cp::EngageEvent::ClickOnChat,
                                     inputEmpty());
        if (was != s.engaged) LOG_INFO("chat: %s by a click", s.engaged ? "taken up" : "let go");
    }
    if (h.part == cp::Part::None) {
        if (m == WM_LBUTTONDOWN && (s.show.menuLine >= 0 || s.show.popup)) {  // .242: a press away closes a menu
            s.show.menuLine = -1;
            s.show.popup = 0;  // 3.0.26-beta.5: a round button's list too
            s.key.clear();
        }
        return false;
    }
    result = 0;
    if (m == WM_MOUSEWHEEL) {  // three rows a notch, up into the history
        const int by = GET_WHEEL_DELTA_WPARAM(wp) > 0 ? 3 : -3;
        s.show.scroll = std::clamp(s.show.scroll + by, 0, mostScroll(s));
        s.key.clear();
        return true;
    }
    // 3.0.11-beta.242: a right click on a name - its menu; a press elsewhere closes it
    // 3.0.11-beta.244: on another part of a line - its own menu (copy it)
    if (m == WM_RBUTTONDOWN && h.part == cp::Part::Tab && h.index >= cp::kTabs) {  // 3.0.26-beta.6: «Закрити»
        s.show.popup = cp::kPopupTab;
        s.show.popupTab = h.index;
        s.menuTab = size_t(h.index) < s.layout.tabRefs.size() ? s.layout.tabRefs[size_t(h.index)] : cp::TabRef{};
        s.show.menuLine = -1;
        s.key.clear();
        return true;
    }
    if (m == WM_RBUTTONDOWN && (h.part == cp::Part::Name || h.part == cp::Part::Lines) && h.index >= 0) {
        s.show.menuNamed = h.part == cp::Part::Name;
        s.show.menuLine = h.index;
        s.show.popup = 0;
        s.show.menuX = tx - float(s.layout.x);
        s.show.menuY = ty - float(s.layout.y);
        s.key.clear();
        return true;
    }
    if (m != WM_LBUTTONDOWN) return true;
    const int menuLine = s.show.menuLine;
    s.show.menuLine = -1;
    const int popup = s.show.popup;  // 3.0.26-beta.5: a press anywhere but its list and its buttons closes it
    if (h.part != cp::Part::Popup && h.part != cp::Part::Body) s.show.popup = 0;
    if (h.part != cp::Part::Filter && h.part != cp::Part::Filters) s.show.filtersOpen = false;  // 3.0.11-beta.243
    const char* did = "";
    switch (h.part) {
        case cp::Part::Bar:  // 3.0.11-beta.245: the scroll bar - to where it was pressed, dragged on
            s.barDrag = true;
            s.show.scroll = std::clamp(cp::scrollAt(s.layout, s.rows.size(), ty - float(s.layout.y)), 0, mostScroll(s));
            did = "the scroll bar";
            break;
        case cp::Part::Link:   // 3.0.11-beta.244: a thing or a monster in «Довідник»; a name: the whisper to it -
        case cp::Part::Name:   // 3.0.26-beta.7 (stage 5b): when let go unmoved (clickRow); a press on the rows
        case cp::Part::Lines:  // dragged chooses their words
            startChoosing(s, h, tx, ty);
            break;
        case cp::Part::Search:  // 3.0.18-beta.105: the magnifier - the search opened (its words typed) or closed
            s.searching = !s.searching;
            s.search.clear();
            s.key.clear();
            LOG_INFO("chat: the search %s (its magnifier)", s.searching ? "opened" : "closed");
            break;
        case cp::Part::Filters:  // 3.0.11-beta.243: «Усі»'s filters' menu
            s.show.filtersOpen = !s.show.filtersOpen;
            did = "the filters";
            break;
        case cp::Part::Filter:
            if (h.index >= 0 && h.index < 4) {
                s.show.hide ^= 1 << h.index;
                keepSize(s);
                did = "a filter";
            }
            break;
        case cp::Part::Item:  // 3.0.11-beta.242: a name's menu
            if (cp::menuAction(s.show, h.index) == 6) {  // 3.0.26-beta.7: «Копіювати вибране»
                if (copyChosen(s, "the menu")) did = "the menu - the chosen words copied";
                break;
            }
            if (s.rowsVersion == s.version && menuLine >= 0 && size_t(menuLine) < s.rowLines.size() &&
                (cp::menuAction(s.show, h.index) == 3 || !s.rowLines[size_t(menuLine)]->who.empty())) {
                const std::string who = s.rowLines[size_t(menuLine)]->who;
                const int action = cp::menuAction(s.show, h.index);  // 3.0.11-beta.244
                if (action == 0) {  // whisper
                    setName(s, who);
                    giveKeys(wordsEdit());
                    walkmodewin::typeNow();  // 3.0.26-beta.12: the walk mode's letters type the whisper
                    did = "the menu - a whisper";
                } else if (action == 1) {  // the game's own «/ex Name» in the field, the player's Enter sends it
                    const uint32_t words = wordsEdit();
                    if (words && setTextOf(words)) {
                        setName(s, "");
                        const std::string game = narrowed(utf8Wide("/ex " + who), s.codePage);
                        reinterpret_cast<SetTextFn>(uintptr_t(setTextOf(words)))(words, game.c_str());
                        giveKeys(words);
                    }
                    did = "the menu - «/ex» put in the field";
                } else if (action == 4) {  // 3.0.26-beta.7: «Запросити в групу» (our own 0x02c4)
                    socialcardwin::inviteToParty(who);
                    did = "the menu - asked into the party";
                } else if (action == 5) {  // «Додати в друзі» (the game's own 0x0202)
                    socialcardwin::askToBeFriends(who);
                    did = "the menu - a friend request";
                } else {  // the name (3.0.11-beta.244: or the whole line) to the clipboard
                    std::string text = who;
                    if (action == 3) {  // 3.0.26-beta.5: as it is shown (the classic look's words as the game's)
                        text.clear();
                        const cp::Line& l = *s.rowLines[size_t(menuLine)];
                        const bool classic = s.show.look == cp::Look::Classic && !l.classic.empty();
                        for (const cp::Span& sp : classic ? l.classic : l.spans) text += sp.text;
                    }
                    const std::wstring wide = utf8Wide(text);
                    if (OpenClipboard(game)) {
                        EmptyClipboard();
                        if (HGLOBAL g = GlobalAlloc(GMEM_MOVEABLE, (wide.size() + 1) * sizeof(wchar_t))) {
                            if (void* p = GlobalLock(g)) {
                                std::memcpy(p, wide.c_str(), (wide.size() + 1) * sizeof(wchar_t));
                                GlobalUnlock(g);
                                if (!SetClipboardData(CF_UNICODETEXT, g)) GlobalFree(g);
                            } else {
                                GlobalFree(g);
                            }
                        }
                        CloseClipboard();
                    }
                    did = action == 3 ? "the menu - the line copied" : "the menu - the name copied";
                }
            }
            break;
        case cp::Part::Grip:  // 3.0.11-beta.241
            s.sizing = true;
            did = "its corner taken";
            break;
        case cp::Part::Tab: {  // 3.0.26-beta.6: a fixed one, a person's (their whispers, the line to them), an own one
            const cp::TabRef r = h.index >= 0 && size_t(h.index) < s.layout.tabRefs.size()
                                     ? s.layout.tabRefs[size_t(h.index)]
                                     : cp::TabRef{cp::Tab(std::clamp(h.index, 0, cp::kTabs - 1)), std::string(), -1};
            s.show.tab = r.tab;
            s.show.person = r.person;
            s.show.ownTab = r.own;
            if (r.own < 0 && r.person.empty()) s.show.unread[int(r.tab)] = 0;
            if (r.own < 0 && r.person.empty() && r.tab == cp::Tab::Whisper) s.personUnread.clear();  // all read
            if (!r.person.empty()) {  // theirs read - «Шепіт»'s count less by them
                int& all = s.show.unread[int(cp::Tab::Whisper)];
                all = std::max(0, all - s.personUnread[r.person]);
                s.personUnread[r.person] = 0;
                setName(s, r.person);
                giveKeys(wordsEdit());
            }
            s.show.scroll = 0;
            s.lastLine = GetTickCount64();
            did = r.own >= 0 ? "an own tab opened" : !r.person.empty() ? "a person's tab opened" : "a tab opened";
            // 3.0.27-beta.1 (the owner 15.12: «гильдчат кажется не работает если нажать на вкладку гильдия» - his words
            // there went to those near): «Група» and «Гільдія» turn the line to their channel, as a person's tab
            if (r.own < 0 && r.person.empty()) {
                const int channel = cp::tabChannel(r.tab, inParty(), inGuild());
                if (channel > 0) {
                    if (!s.input.whisper.empty()) setName(s, "");
                    write32(kMode, uint32_t(channel));
                    giveKeys(wordsEdit());
                    did = channel == 2 ? "a tab opened - the line to the guild"
                                       : "a tab opened - the line to the party";
                    if (s.tabChannelTold++ < 20) LOG_INFO("chat: %s", did);
                }
            }
            break;
        }
        case cp::Part::AddTab:  // 3.0.26-beta.6: «+» - the kinds left for an own tab
            s.show.popup = popup == cp::kPopupAddTab ? 0 : cp::kPopupAddTab;
            s.show.hoverPopup = -1;
            did = "«+» - the own tabs' kinds";
            break;
        case cp::Part::Mode:
            if (!s.input.whisper.empty()) {
                giveKeys(nameEdit());
                did = "the whisper's name to change";
            } else {
                nextChannel(s);
                did = "the channel round";
            }
            break;
        case cp::Part::Clear:
            setName(s, "");
            giveKeys(wordsEdit());
            did = "the whisper's name cleared";
            break;
        case cp::Part::Field:
            giveKeys(wordsEdit());
            if (ownLine(s)) {  // 3.0.26-beta.3: the caret where it was pressed (Shift: chosen to there)
                s.engaged = true;
                s.line.place(cp::fieldByteAt(s.layout, s.input, measure, tx - float(s.layout.x)),
                             GetKeyState(VK_SHIFT) < 0);
                s.fieldDrag = true;  // 3.0.26-beta.7: dragged on - the words chosen to the pointer
                clearChosen(s);      // (one choice at a time: the rows' gone)
            }
            did = "the words' field given the keys";
            break;
        case cp::Part::Newer:
            s.show.scroll = 0;
            did = "back to the newest";
            break;
        case cp::Part::Up:  // 3.0.26-beta.5 (the classic look): ▲ ▼ a row
        case cp::Part::Down:
            s.show.scroll = std::clamp(s.show.scroll + (h.part == cp::Part::Up ? 1 : -1), 0, mostScroll(s));
            did = h.part == cp::Part::Up ? "the up arrow - a row up" : "the down arrow - a row down";
            break;
        case cp::Part::NameField:  // the game's whisper's name field takes the keys (as the original's)
            giveKeys(nameEdit());
            s.engaged = true;
            did = "the whisper's name field";
            break;
        case cp::Part::Voice:  // 3.0.26-beta.14: the microphone on or off
            micSwitch(s, !s.micOn, "its button", true);
            did = s.micOn ? "the microphone on" : "the microphone off";
            break;
        case cp::Part::VoiceBar:  // why it stopped: what to do about it, a click away
            if (s.problem == voiceline::Problem::Microphone || (s.micOn && voice::silent())) {
                openPage(L"ms-settings:privacy-microphone");
                did = "Windows' microphone page opened";
            } else if (s.problem == voiceline::Problem::NoModel || s.problem == voiceline::Problem::Model) {
                // 3.0.26-beta.16: the settings found at the row with the model's button
                did = optionscardwin::openAt("interface.chat_voice", "the chat's voice bar")
                          ? "the settings opened at «voice input»"
                          : "the settings not available now";
            }
            break;
        case cp::Part::Whispers:  // the round buttons' lists, opened or closed
        case cp::Part::Channels: {
            const int want = h.part == cp::Part::Whispers ? 1 : 2;
            s.show.popup = popup == want ? 0 : want;
            s.show.hoverPopup = -1;
            did = want == 1 ? "the whisper list" : "the channels' list";
            break;
        }
        case cp::Part::Popup:
            if (popup == cp::kPopupAddTab) {  // 3.0.26-beta.6: an own tab of this kind, shown
                const std::vector<int> kinds = cp::addable(s.show);
                if (h.index >= 0 && size_t(h.index) < kinds.size()) {
                    s.show.ownTabs.push_back(kinds[size_t(h.index)]);
                    s.show.ownTab = kinds[size_t(h.index)];
                    s.show.tab = cp::Tab::All;
                    s.show.person.clear();
                    s.show.scroll = 0;
                    keepSize(s);
                    did = "an own tab made";
                }
            } else if (popup == cp::kPopupTab) {  // a person's or an own tab closed
                const cp::TabRef r = s.menuTab;
                if (r.own >= 0 || !r.person.empty()) {
                    if (r.own >= 0) {
                        std::vector<int>& o = s.show.ownTabs;
                        o.erase(std::remove(o.begin(), o.end(), r.own), o.end());
                        if (s.show.ownTab == r.own) s.show.ownTab = -1;
                        keepSize(s);
                    } else {  // their tab gone until they whisper again (still in the whispers' list)
                        std::vector<std::string>& p = s.show.personTabs;
                        p.erase(std::remove(p.begin(), p.end(), r.person), p.end());
                        if (s.show.person == r.person) s.show.person.clear();
                    }
                    s.show.scroll = 0;
                    did = "a tab closed";
                }
            } else if (popup == 1 && h.index >= 0 && size_t(h.index) < s.show.people.size()) {  // a whisper to them
                setName(s, s.show.people[size_t(h.index)]);
                giveKeys(wordsEdit());
                s.engaged = true;
                did = "the whisper list - a name";
            } else if (popup == 2 && h.index >= 0 && h.index < 3) {
                if ((h.index == 1 && !inParty()) || (h.index == 2 && !inGuild())) {
                    did = "the channels' list - one the character lacks";
                } else {
                    if (!s.input.whisper.empty()) setName(s, "");
                    write32(kMode, uint32_t(h.index));
                    giveKeys(wordsEdit());
                    s.engaged = true;
                    did = "the channels' list - a channel";
                }
            }
            s.show.popup = popup == cp::kPopupBlocked ? popup : 0;  // 3.0.26-beta.7: the blocked list stays
            break;
        case cp::Part::Blocked:  // 3.0.26-beta.7: «Заблоковані…» - the server's list asked, shown under the gear
            s.show.blocked.clear();
            askBlocked(s);
            s.show.popup = cp::kPopupBlocked;
            s.show.hoverUnblock = -1;
            did = "the blocked list opened («Заблоковані…»)";
            break;
        case cp::Part::Unblock:  // a name's «Розблокувати» - the game's «/in Name» (0x00cf), the list asked again
            if (popup == cp::kPopupBlocked && h.index >= 0 && size_t(h.index) < s.show.blocked.size()) {
                const std::string name = s.show.blocked[size_t(h.index)];
                const itempackets::Bytes b = itempackets::whisperAllow(narrowed(utf8Wide(name), s.codePage));
                if (!b.empty() && itemnet::sendOwn(b)) {
                    s.show.blocked.erase(s.show.blocked.begin() + h.index);
                    askBlocked(s);
                    did = "a name's whispers let through («Розблокувати»)";
                }
            }
            s.show.popup = cp::kPopupBlocked;
            break;
        case cp::Part::Fold:  // 3.0.22-beta.48: «—» - folded to its newest line, or back as it was
            if (s.customRows == 0 && s.height % cp::kHeightCount == cp::kFoldedHeight) {
                s.height = s.heightBefore % cp::kHeightCount;
                s.customRows = s.rowsBefore;
                did = "unfolded («—»)";
            } else {
                s.heightBefore = s.height, s.rowsBefore = s.customRows;
                s.height = cp::kFoldedHeight, s.customRows = 0;
                did = "folded to its newest line («—»)";
            }
            keepSize(s);
            break;
        default:
            break;
    }
    if (*did && s.clicksTold++ < 12) LOG_INFO("chat: %s", did);
    s.key.clear();
    return true;
}

// 3.0.11-beta.284 (the owner's feature 17): Ctrl+F in the chat's field - the search: the words typed (the game's
// field keeps its own), the tab's lines with them; Backspace, Esc or Enter (closes), Ctrl+F again closes. Ctrl+F
// elsewhere stays «Довідник»'s
bool searchKey(UINT m, WPARAM wp, LPARAM lp) {
    State& s = state();
    (void)lp;
    if ((m == WM_CHAR || m == WM_SYSCHAR) && s.skipChar && wp == s.skipChar) {
        s.skipChar = 0;
        return true;
    }
    if (!s.on || !s.shown || !inGameWorld()) return false;
    const uint32_t words = wordsEdit();
    // 3.0.16-beta.4 (a player: «щось у мене перестав довидник откриватись ... жму контр F» - the game keeps its chat
    // field focused nearly always, so Ctrl+F was the chat's search and «Довідник» never came): the chat's search only
    // with words typed in its field; else Ctrl+F is «Довідник»'s
    const bool inField = ownLine(s) ? caretIn(s)  // 3.0.26-beta.3: while the keys are the chat's
                                    : words && read32(kFocus) == words && !editText(words).empty();
    const bool ctrl = GetKeyState(VK_CONTROL) < 0, alt = GetKeyState(VK_MENU) < 0;
    const auto close = [&](const char* why) {
        s.searching = false;
        s.search.clear();
        s.key.clear();
        LOG_INFO("chat: the search closed (%s)", why);
    };
    if (m == WM_KEYDOWN && wp == 'F' && ctrl && !alt && (inField || s.searching)) {
        if (s.searching) {
            close("Ctrl+F");
        } else {
            s.searching = true;
            s.search.clear();
            s.key.clear();
            LOG_INFO("chat: the search opened (Ctrl+F in the field)");
        }
        s.skipChar = 6;
        return true;
    }
    if (!s.searching) return false;
    if (m == WM_KEYDOWN) {
        if (wp == VK_ESCAPE || wp == VK_RETURN) {
            close(wp == VK_ESCAPE ? "Esc" : "Enter");
            s.skipChar = wp == VK_ESCAPE ? 27 : 13;
            return true;
        }
        if (wp == VK_BACK) {
            while (!s.search.empty() && (uint8_t(s.search.back()) & 0xC0) == 0x80) s.search.pop_back();
            if (!s.search.empty()) s.search.pop_back();
            s.skipChar = 8;
            s.key.clear();
            return true;
        }
        return wp != VK_CONTROL && wp != VK_SHIFT && wp != VK_MENU && !ctrl;  // the game's keys held back
    }
    if (m == WM_CHAR && wp >= 32 && !ctrl) {
        const char c = char(wp);
        s.search += utf8(s, std::string(1, c));
        if (s.search.size() > 60) s.search.resize(60);
        s.key.clear();
        return true;
    }
    return false;
}

bool key(UINT m, WPARAM wp, LPARAM lp) {
    State& s = state();
    if (m == WM_KEYDOWN && wp == VK_ESCAPE && s.shown && s.show.popup) {  // 3.0.26-beta.5: Esc closes a list first
        s.show.popup = 0;
        s.skipLetter = 27;
        s.key.clear();
        return true;
    }
    s.keyHeld = m == WM_KEYDOWN && ((lp >> 30) & 1) != 0;  // 3.0.26-beta.7: a held key's repeat (facts().held)
    // 3.0.26-beta.3: one owner of the keys (3.0.26-beta.7: and out of a map - a map's loading - none of the old way's
    // taking up: a letter or Space pressed on the loading screen left the chat taken up after a wing or a teleport)
    if (ownLine(s)) return inGameWorld() && ownKey(s, m, wp);
    // 3.0.26-beta.8: the old way's battle mode Space with its typing off kept as the own line's (the router's), its
    // letter too - the game would turn its typing on by it
    if (m == WM_CHAR && s.skipLetter && wp == s.skipLetter) {
        s.skipLetter = 0;
        return true;
    }
    if (m == WM_KEYDOWN) s.skipLetter = 0;
    if (m == WM_KEYDOWN && wp == VK_SPACE && s.shown && inGameWorld() &&
        chatkeys::route(chatkeys::Key::Space, facts(s)) == chatkeys::Do::Hold) {
        if (s.spaceHoldTold++ < 10)
            LOG_INFO("chat: Space kept - the battle mode's typing stays off (the game's field)");
        s.skipLetter = ' ';
        return true;
    }
    // 3.0.26-beta.31 (the owner 15.12: «ок, делай»): the old way's Enter after a whisper's name with no words - the
    // words next as Tab (the walk mode's typing opened), not the game's Enter that left the line
    if (m == WM_KEYDOWN && wp == VK_RETURN && s.shown && inGameWorld() &&
        chatkeys::route(chatkeys::Key::Enter, facts(s)) == chatkeys::Do::Channel) {
        nextChannel(s);
        s.engaged = true;
        s.skipLetter = 13;
        if (s.enterNameTold++ < 10) LOG_INFO("chat: Enter after a whisper's name - the words next");
        return true;
    }
    // 3.0.26-beta.7: the old way's Enter kept as the own line's - an NPC's, a new map's or a held one on an empty field
    // (the battle mode's typing off): neither the chat taken up nor the game's typing switched on by it
    if (m == WM_KEYDOWN && wp == VK_RETURN && s.shown && !s.engaged && inGameWorld() && inputEmpty()) {
        const chatkeys::Facts f = facts(s);
        if (!f.otherField && (f.npcTalk || f.justArrived || f.held) && !(f.battle && f.battleTyping)) {
            if (s.holdTold++ < 10) LOG_INFO("chat: Enter kept - %s (the game's field)", keptWhy(f));
            return true;
        }
    }
    // 3.0.23-beta.14: Enter, Esc and a letter typed take the chat up or let it go (cp::engagedAfter)
    if (m == WM_KEYDOWN && (wp == VK_RETURN || wp == VK_ESCAPE) && s.shown) {
        const bool was = s.engaged;
        s.engaged = cp::engagedAfter(s.engaged, wp == VK_RETURN ? cp::EngageEvent::Enter : cp::EngageEvent::Escape,
                                     inputEmpty());
        if (was != s.engaged)
            LOG_INFO("chat: %s (%s)", s.engaged ? "taken up" : "let go", wp == VK_RETURN ? "Enter" : "Esc");
    } else if (m == WM_CHAR && wp >= 32 && wp != 127 && !s.engaged && focusInChat()) {
        s.engaged = cp::engagedAfter(s.engaged, cp::EngageEvent::Letter, inputEmpty());
        LOG_INFO("chat: taken up (a letter typed)");
    }
    if (m == WM_CHAR && (wp >= 32 || wp == 8) && wp != 127 && focusInChat()) s.history.typed();  // .46: edited
    if (m == WM_CHAR && wp == '\t' && s.swallowTab) {  // the Tab the channel took: not into the game's field
        s.swallowTab = false;
        return true;
    }
    if (m == WM_CHAR && s.swallowChar && wp == s.swallowChar) {
        s.swallowChar = 0;
        return true;
    }
    // 3.0.18-beta.84 (the owner's «свой ввод текста» for the chat's line): the game's field keeps the line (its
    // sending, its IME, the battle mode's guard) with the new interface's fields' clipboard - Ctrl+V pastes one line at
    // the end (in the game's code page, as much as the field takes), Ctrl+C copies the line, Ctrl+X cuts it
    if (m == WM_KEYDOWN && GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) >= 0 &&
        (wp == 'V' || wp == 'C' || wp == 'X') && s.on && inGameWorld()) {
        const uint32_t words = wordsEdit();
        if (words && read32(kFocus) == words && setTextOf(words)) {
            const std::string now = editText(words);
            if (wp == 'V') {
                const std::string paste =
                    narrowed(widened(textfield::oneLine(uifield::clipboardText()), CP_UTF8), s.codePage);
                const size_t most = std::max<size_t>(1, read32(words + kEditMost));
                std::string line = now + paste;
                if (line.size() > most) line.resize(most);
                reinterpret_cast<SetTextFn>(uintptr_t(setTextOf(words)))(words, line.c_str());
                if (s.pasteTold++ < 10)
                    LOG_INFO("chat: Ctrl+V - %zu letters pasted into the line", line.size() - now.size());
            } else if (!now.empty()) {
                uifield::setClipboard(utf8(s, now));
                if (wp == 'X') reinterpret_cast<SetTextFn>(uintptr_t(setTextOf(words)))(words, "");
            }
            s.swallowChar = wp == 'V' ? 0x16 : wp == 'C' ? 0x03 : 0x18;
            return true;
        }
    }
    if (!s.on || !inGameWorld()) return false;
    const bool down = m == WM_KEYDOWN || m == WM_SYSKEYDOWN;
    if (!down) return false;
    if (wp == VK_F10) {  // the game's own chat out of sight: F10 the new one's height, Alt+F10 away until one types
        if (GetKeyState(VK_MENU) < 0)
            s.folded = !s.folded;
        else {
            s.height = (s.height + 1) % cp::kHeightCount;  // 3.0.22-beta.48: the last one folded
            s.customRows = 0;  // 3.0.11-beta.241: F10's heights over the corner's rows
            keepSize(s);
            s.folded = false;
        }
        s.key.clear();
        LOG_INFO("chat: %s", s.folded ? "folded away (Alt+F10)" : "its height changed (F10)");
        return true;
    }
    // 3.0.22-beta.48 (the owner: «хочу нажать на чат и стрелкой вверх мотать историю, а оно не дает»): ↑ ↓ PgUp PgDn
    // End scroll the history while the chat has the keys or the pointer is over it (End: not while words are typed)
    if (s.shown && (wp == VK_UP || wp == VK_DOWN || wp == VK_PRIOR || wp == VK_NEXT || wp == VK_END) &&
        GetKeyState(VK_CONTROL) >= 0 && GetKeyState(VK_MENU) >= 0) {
        const uint32_t words = wordsEdit();
        const bool keys = words && read32(kFocus) == words;
        // 3.0.23-beta.14: ↑ ↓ only with the chat taken up (in play the game's field always has the keys: they walk);
        // 3.0.24-beta.46 (the owner: «как в оригинале»): there they walk the lines sent before (cp::LineHistory) as the
        // original's line does - the messages scroll by PgUp, PgDn, End and the wheel
        if (wp == VK_UP || wp == VK_DOWN) {
            if (!cp::arrowsToChat(s.engaged, keys)) return false;
            std::string out;
            if (s.history.step(wp == VK_UP, utf8(s, editText(words)), out)) putLine(s, words, out);
            s.key.clear();
            return true;
        }
        const bool mine = keys || s.overChat;
        if (mine && !(wp == VK_END && keys && !editText(words).empty())) {
            const cp::ScrollKey k = wp == VK_UP     ? cp::ScrollKey::Up
                                    : wp == VK_DOWN  ? cp::ScrollKey::Down
                                    : wp == VK_PRIOR ? cp::ScrollKey::PageUp
                                    : wp == VK_NEXT  ? cp::ScrollKey::PageDown
                                                     : cp::ScrollKey::End;
            s.show.scroll = cp::scrollBy(s.show.scroll, mostScroll(s), s.layout.rows, k);
            s.key.clear();
            return true;
        }
    }
    // 3.0.22-beta.48 (the owner: «нажимаю бекспейс и выпадает с чата, и то что написано стирается»): watched - the
    // field's focus and words before, told the next frame after
    if (wp == VK_BACK && s.backTold < 12) {
        const uint32_t words = wordsEdit();
        s.backFocus = words && read32(kFocus) == words;
        s.backLen = words ? int(editText(words).size()) : -1;
        s.backAt = GetTickCount64();
    }
    // 3.0.11-beta.240 (the chat concept, stage 1): Enter on «/p», «/g», «/w Ім'я», «/r» - the words alone into the
    // game's field, its channel (or whisper's name) set for them; the game sends as its own, the channel put back after
    if (wp == VK_RETURN && m == WM_KEYDOWN && s.shown) {
        const uint32_t words = wordsEdit();
        if (words && read32(kFocus) == words) {
            // 3.0.24-beta.47: a party's or a guild's line with none goes nowhere (the game would say it near)
            const std::string typed = utf8(s, editText(words));
            cp::Command asked;
            const bool command = cp::command(typed, s.replyTo, asked);
            const int mode = command ? (asked.whisper.empty() ? asked.mode : 0)
                                     : (s.input.whisper.empty() ? int(read32(kMode)) : 0);
            if (!typed.empty() && !cp::canSend(mode, inParty(), inGuild())) {
                cp::Line l;
                l.kind = cp::Kind::System;
                l.ms = GetTickCount64();
                l.spans.push_back(cp::Span{say(mode == 1 ? settings::Text::ChatNoParty : settings::Text::ChatNoGuild),
                                           cp::kSystem, false, false});
                add(s, std::move(l));
                write32(kMode, 0);
                LOG_INFO("chat: a line for the %s with none - not sent, the channel near again",
                         mode == 1 ? "party" : "guild");
                return true;  // the words stay in the line
            }
            s.history.sent(typed);  // 3.0.24-beta.46: as typed («/p …» too), for ↑
            cp::Command c;
            if (cp::command(utf8(s, editText(words)), s.replyTo, c) &&
                setTextOf(words)) {
                if (!s.restoreOn) {
                    s.restoreMode = s.input.mode;
                    s.restoreName = s.input.whisper;
                }
                const std::string game = narrowed(utf8Wide(c.words), s.codePage);
                reinterpret_cast<SetTextFn>(uintptr_t(setTextOf(words)))(words, game.c_str());
                if (!c.whisper.empty()) {
                    setName(s, c.whisper);
                } else {
                    setName(s, "");
                    write32(kMode, uint32_t(c.mode));
                }
                s.restoreOn = true;
                s.restoreAt = GetTickCount64();
                if (s.commandsTold++ < 10)
                    LOG_INFO("chat: a command - %s", !c.whisper.empty() ? "a whisper" : c.mode == 1 ? "the party"
                                                                                                   : "the guild");
            }
        }
        if (s.longLines && words && read32(kFocus) == words) sendLong(s, words);  // 3.0.13-beta.12
        return false;  // the game's Enter sends
    }
    if (wp == VK_TAB && m == WM_KEYDOWN && GetKeyState(VK_CONTROL) >= 0 && GetKeyState(VK_MENU) >= 0 && s.shown) {
        const uint32_t words = wordsEdit();
        if (!words || read32(kFocus) != words) {  // the name's field: the game's own Tab
            // 3.0.26-beta.29 (the MCP check 15.12): the game moves the caret to the words; a name typed opens the
            // walk mode's typing as the own line's Tab does (cp::typeAfterName) - the words typed next, not walking
            if (words && read32(kFocus) == nameEdit() && cp::typeAfterName(s.input)) walkmodewin::typeNow();
            return false;
        }
        nextChannel(s);
        s.swallowTab = true;
        return true;
    }
    return false;
}

void beforeGameDraw() {
    State& s = state();
    if (s.on && inGameWorld()) holdOldChat(s, true);
}

void padChannel() {
    State& s = state();
    if (!s.shown) return;
    nextChannel(s);
    s.key.clear();
}

void padScroll(int by) {
    State& s = state();
    if (!s.shown || by == 0) return;
    s.show.scroll = std::clamp(s.show.scroll + by, 0, mostScroll(s));
    s.key.clear();
}

void setColours(const std::string& party, const std::string& guild, const std::string& own,
                const std::string& others) {  // 3.0.13-beta.3
    State& s = state();
    const std::string key = party + ',' + guild + ',' + own + ',' + others;
    if (key == s.coloursKey) return;
    s.coloursKey = key;
    s.party = cp::chatColour(party, cp::kParty);
    s.guild = cp::chatColour(guild, cp::kGuild);
    s.own = cp::chatColour(own, 0);
    s.others = cp::chatColour(others, 0);
    LOG_INFO("chat: the colours - party %s, guild %s, own %s, others %s", party.c_str(), guild.c_str(), own.c_str(),
             others.c_str());
}

void setLongLines(bool on) {  // 3.0.13-beta.12: the field's most each frame
    State& s = state();
    s.longLines = on;
    const uint32_t words = wordsEdit();
    if (!words) return;
    const uint32_t want = on ? uint32_t(cp::kChatLongest) : 70u, now = read32(words + kEditMost);
    if ((now == 70u || now == uint32_t(cp::kChatLongest)) && now != want) write32(words + kEditMost, want);
}

bool ownLineOn() { return ownLine(state()) && inGameWorld(); }

std::string ownLineText() { return state().line.text(); }

void setOwnLineText(const std::string& utf8) {
    State& s = state();
    s.line.set(utf8);
    s.history.typed();
    s.key.clear();
}

void sendOwnLine() {
    State& s = state();
    if (!ownLine(s) || s.line.text().empty()) return;
    sendOwn(s, 0, true);
}

void setMention(int way) {  // 3.0.26-beta.6
    State& s = state();
    way = std::clamp(way, 0, 2);
    if (way == s.mention) return;
    s.mention = way;
    LOG_INFO("chat: [interface] chat_mention = %d", way);
}

void setEventsOneRow(bool on) {  // 3.0.26-beta.8
    State& s = state();
    if (on == s.eventsOneRowOn) return;
    s.eventsOneRowOn = on;
    s.key.clear();
    LOG_INFO("chat: [interface] chat_events_one_row = %d (%s)", on ? 1 : 0,
             on ? "the events in «Усі» one faint row each" : "the events whole, in their own colours");
}

void setVoice(bool on, const std::string& language) {  // 3.0.26-beta.14
    State& s = state();
    if (on == s.voiceWanted && language == s.voiceLanguage) return;
    const bool restart = s.micOn && on && language != s.voiceLanguage;
    s.voiceWanted = on;
    s.voiceLanguage = language;
    s.key.clear();
    LOG_INFO("chat: [interface] chat_voice = %d, chat_voice_language = %s", on ? 1 : 0,
             language.empty() ? "auto" : language.c_str());
    if (!on) {
        micSwitch(s, false, "[interface] chat_voice off", false);
        s.problem = voiceline::Problem::None;
        s.problemAt = 0;
    } else if (restart) {
        voice::start(language);  // the new language at once (the paused process takes it)
        s.micAt = GetTickCount64();
    }
}

bool voiceKey(UINT m, WPARAM wp, LPARAM) {  // 3.0.26-beta.14
    State& s = state();
    if (m != WM_KEYDOWN || wp != VK_ESCAPE || !s.heard.armed || s.line.text() != s.heard.text) return false;
    s.line.clear();
    s.heard = voiceline::Pending{};
    s.voiceDry = false;
    s.key.clear();
    LOG_INFO("chat: Esc - the heard phrase cancelled, not sent");
    return true;
}

void voiceBehind(HWND game) {  // 3.0.26-beta.14
    State& s = state();
    if (s.micOn || s.heard.armed) voiceFrame(s, game, s.on && s.voiceWanted && ownLine(s), inGameWorld());
}

std::string voiceCheck(const std::string& phrase, bool dry, const std::string& wav, bool selftest) {  // 3.0.26-beta.14
    State& s = state();
    std::string out;
    if (!wav.empty() || selftest) {  // 3.0.26-beta.16: a WAV through Whisper, no microphone - the log's «voice: check»
        // lines; 3.0.26-beta.17: `selftest` - uaro-voice.exe's own clip
        const std::string why = voice::check(selftest ? std::string() : wav, s.voiceLanguage);
        out = why.empty() ? "check started - the log's «voice: check» lines tell the words and times; "
                          : "check not started: " + why + "; ";
    } else if (!phrase.empty()) {
        if (!ownLine(s) || !inGameWorld()) return "no own chat line now (not in a map, or [interface] chat_own_line 0)";
        putPhrase(s, phrase, dry);
        out = std::string("phrase put") +
              (dry ? " (dry: not sent when its time comes)" : " (SENT when its time comes)") + "; ";
    }
    const voiceline::State st = voice::state();
    const voice::Download d = voice::download();
    const char* names[] = {"off", "starting", "listening", "paused", "failed"};
    out += std::string("chat_voice ") + (s.voiceWanted ? "1" : "0") + ", microphone " + (s.micOn ? "on" : "off") +
           (s.micPaused ? " (paused)" : "") + ", uaro-voice " + names[int(st) < 5 ? int(st) : 0] + ", problem " +
           std::to_string(int(s.problem)) + " (" + voice::problemDetail() + "), models " +
           (voice::modelsReady() ? "ready" : "missing") + ", processor " + (voice::cpuOk() ? "ok" : "too old") +
           ", download " + (d.running ? "running " : "idle ") + std::to_string(d.done) + "/" +
           std::to_string(d.total) + (d.error.empty() ? "" : " (" + d.error + ")") + ", last language «" +
           voice::heardLanguage() + "», line " + std::to_string(s.line.text().size()) + " bytes, " +
           (s.heard.armed ? "goes in " + std::to_string(voiceline::secondsLeft(s.heard, GetTickCount64())) + " s"
                            : s.heard.text.empty() ? std::string("nothing waiting") : std::string("waits for Enter"));
    return out;
}

void setPersonTabs(bool on) {  // 3.0.26-beta.6
    State& s = state();
    if (on == s.personTabsOn) return;
    s.personTabsOn = on;
    if (!on) {
        s.show.personTabs.clear();
        s.show.person.clear();
    }
    s.key.clear();
    LOG_INFO("chat: [interface] chat_person_tabs = %d", on ? 1 : 0);
}

void setTimes(bool on) {  // 3.0.26-beta.6
    State& s = state();
    if (on == s.timesOn) return;
    s.timesOn = on;
    s.key.clear();
    LOG_INFO("chat: [interface] chat_times = %d", on ? 1 : 0);
}

void setLook(bool classic) {  // 3.0.26-beta.5
    State& s = state();
    const cp::Look look = classic ? cp::Look::Classic : cp::Look::Modern;
    if (look == s.show.look) return;
    s.show.look = look;
    s.show.popup = 0;
    s.key.clear();
    LOG_INFO("chat: [interface] chat_look = %s", classic ? "classic" : "modern");
}

void setOwnLine(bool on) {  // 3.0.26-beta.3
    State& s = state();
    if (on == s.ownWanted) return;
    s.ownWanted = on;
    s.line.clear();
    s.engaged = false;
    s.key.clear();
    LOG_INFO("chat: [interface] chat_own_line = %d", on ? 1 : 0);
}

void setLog(bool on) {  // 3.0.13-beta.3
    State& s = state();
    if (on != s.log) LOG_INFO("chat: [interface] chat_log = %d (uaro-graphics\\chat-logs)", on ? 1 : 0);
    s.log = on;
}

void setFade(int seconds) {  // 3.0.11-beta.240
    State& s = state();
    const ULONGLONG ms = seconds > 0 ? ULONGLONG(seconds) * 1000 : 0;
    if (ms != s.fadeMs) {
        s.fadeMs = ms;
        LOG_INFO("chat: [interface] chat_fade = %d s", seconds);
    }
}

bool ownsPress(HWND game, LPARAM lp) {  // 3.0.11-beta.241: its corner - its size, not the part dragged
    const State& s = state();
    float tx = 0, ty = 0;
    if (!s.shown || !pointerInTarget(game, WM_LBUTTONDOWN, lp, s.k, s.targetW, s.targetH, tx, ty)) return false;
    const cp::Part p = cp::hitTest(s.layout, s.rows, s.show, tx - float(s.layout.x), ty - float(s.layout.y)).part;
    // 3.0.11-beta.245: its scroll bar too; 3.0.26-beta.10 (the MCP check 13.12: a drag over the rows moved the window,
    // the beta.7 choosing never began): the rows and the own line too - the window moved by its tabs and frame
    return cp::pressIsChats(p);
}

bool whisperTo(const std::string& utf8Name) {
    State& s = state();
    if (utf8Name.empty() || !setName(s, utf8Name)) return false;
    giveKeys(wordsEdit());
    s.engaged = true;  // 3.0.26-beta.3: the caret in the line
    walkmodewin::typeNow();  // 3.0.26-beta.12: the walk mode's letters type the words, not walk
    return true;
}

bool putIntoLine(const std::string& utf8) {
    State& s = state();
    if (ownLine(s)) {  // 3.0.26-beta.3: at the own line's end, a space before
        if (utf8.empty()) return false;
        s.line.end(false);
        const bool spaced = s.line.text().empty() || s.line.text().back() == ' ';
        if (!s.line.insert(spaced ? utf8 : " " + utf8)) return false;
        s.engaged = true;
        s.key.clear();
        LOG_INFO("chat: a name put into the own line (%zu bytes)", s.line.text().size());
        ++s.put;
        walkmodewin::typeNow();  // 3.0.26-beta.12 (the MCP check 13.12: the next letters walked the character)
        return true;
    }
    const uint32_t words = wordsEdit();
    if (!words || utf8.empty() || !setTextOf(words)) return false;
    std::string line = editText(words);
    if (!line.empty() && line.back() != ' ') line += ' ';
    line += narrowed(utf8Wide(utf8), s.codePage);
    if (line.size() > std::max<size_t>(1, read32(words + kEditMost))) return false;
    reinterpret_cast<SetTextFn>(uintptr_t(setTextOf(words)))(words, line.c_str());
    giveKeys(words);
    LOG_INFO("chat: a name put into the line from «Довідник» (%zu bytes)", line.size());
    ++s.put;
    walkmodewin::typeNow();  // 3.0.26-beta.12
    return true;
}

bool wordsChosen() { return cp::hasSelection(state().show); }  // 3.0.26-beta.7: for the key hints
uint32_t copies() { return state().copied; }
uint32_t puts() { return state().put; }
bool takesWords() { return state().shown; }
bool pointerOverRows() { return state().shown && state().overRows; }  // 3.0.26-beta.10: for the key hints
bool pointerOverChat() { return state().shown && state().overChat; }  // 3.0.26-beta.35: the exp strip's tip

bool enterKept() {  // 3.0.26-beta.7: the walk mode's
    const chatkeys::Facts f = facts(state());
    return f.npcTalk || f.justArrived;
}

std::vector<chatpanel::Line> lastLines(size_t n) {
    const std::deque<cp::Line>& all = state().lines;
    const size_t from = all.size() > n ? all.size() - n : 0;
    return std::vector<chatpanel::Line>(all.begin() + long(from), all.end());
}

}  // namespace uagfx::win::chatwin
