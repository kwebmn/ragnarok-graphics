#include "win/upkeep_watch.hpp"
#include "win/char_block.hpp"
#include "win/game_memory.hpp"
#include "win/own_windows.hpp"

#include <windowsx.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "core/char_block.hpp"
#include "core/char_status.hpp"
#include "core/exp_rate.hpp"
#include "core/game_packets.hpp"
#include "core/layout.hpp"
#include "core/settings/strings.hpp"
#include "core/sprite_file.hpp"
#include "core/ui_glide.hpp"
#include "core/ui_motion.hpp"
#include "core/ui_style.hpp"
#include "pad/win/game_window.hpp"
#include "win/ammo_watch.hpp"
#include "win/buff_overlay.hpp"
#include "win/code_page.hpp"
#include "win/exp_gain.hpp"
#include "win/game_camera.hpp"
#include "win/head_picture.hpp"
#include "win/hud_edit.hpp"
#include "win/log.hpp"
#include "win/net_predict.hpp"
#include "win/party_panel.hpp"
#include "win/paths.hpp"
#include "win/picture_draw.hpp"
#include "win/real_ddraw.hpp"
#include "win/ui_cost.hpp"
#include "win/updates_hook.hpp"
#include "win/uaui.hpp"
#include "win/window_input.hpp"
#include "win/window_stack.hpp"
#include "win/words.hpp"
#include "core/ui_icons.hpp"

namespace uagfx::win::charpanel {
namespace {

namespace cb = uagfx::charblock;

// uaRO.exe's: the windows' manager and its UI window 0 (Basic Info: its class's vtable, its shown flag the manager
// draws it and gives it the mouse by - FUN_004cd720, FUN_004cea60 -, its SendMsg FUN_0046c980: message 6 a button's)
constexpr uint32_t kWindowMgr = 0x727ED8, kBasicInfo = kWindowMgr + 0x90, kBasicInfoClass = 0x6984A0;
constexpr uint32_t kShown = 0x38, kSendMsgSlot = 0x94, kSendMsg = 0x46C980;
constexpr int kButtonMsg = 6;
// 3.0.27-beta.86 (F208): the «UP» buttons the game shows after a new level - UI windows 0x15 (the base's) and 0x31 (the
// job's), each one button 0x7E, which opens «Status» or «Skills» (the windows' maker 0x4D42D0 takes the «UP» away as it
// makes that window, whoever asked for it)
struct LevelWindow {
    uint32_t at, cls, sendMsg;
};
constexpr LevelWindow kLevelWindow[2] = {{kWindowMgr + 0xE4, 0x69C158, 0x4878F0},
                                         {kWindowMgr + 0xE8, 0x69C1F0, 0x487960}};
constexpr int kLevelButton = 0x7E;
// The session's character: its class, its sex (+0x1CA4, which GetSex FUN_006425b0 keeps in +0x770), its head and
// hair colour (its head's sprite: win/head_picture)
constexpr uint32_t kJob = 0x771F8C, kSex = 0x772DEC, kHead = 0x7718F4, kHairColour = 0x771910;
// 3.0.11-beta.235 (the concept «Блок персонажа»): the guild's name (a std::string's text and length, as the guild
// window reads it - win/guild_card), the party's name (char*), the character's account (its hits and its death)
constexpr uint32_t kGuildName = 0x74B654, kPartyName = 0x772D88, kOwnAccount = 0x771F7C;
// the server's natural regen periods (uAthena conf/battle/player.conf natural_healhp_interval / sp)
constexpr int kHpEverySec = 6, kSpEverySec = 8;
// 3.0.11-beta.238: the session's skills (a std::list: its head at +0x2D8, a node's record at +8 - its id the second
// int, its level the fourth, as «Навички» reads them); the regen skills' ids (uAthena skill_db); the last fight's cost
// shown this long, its last second fading
constexpr uint32_t kSkillList = 0x771148 + 0x2D8;
constexpr int kHpRecovery = 4, kSpRecovery = 9, kSpiritualCadence = 260, kMeditatio = 363, kNinpou = 533;
constexpr ULONGLONG kCostMs = 4000, kCostFadeMs = 1000, kFightIdleMs = 8000;
constexpr ULONGLONG kWarnMs = 2000;  // the low HP warning's
constexpr ULONGLONG kTipMs = 400, kPressMs = 160;  // 3.0.11-beta.51: the concept's tip after 0.4 s; a press shown
// 3.0.11-beta.114 (the concept «Концепция окон и инвентаря», question 10 «можна»): the ammo worn running low on the
// info line - read by win/ammo_watch (3.0.11-beta.125: shared with the hotbar's pill)

struct State {
    CharacterLook look = CharacterLook::Off;
    bool shown = false, stateRead = false, hidOld = false, oldTold = false;
    cb::View view = cb::View::Full;
    float k = 0, scale = 1;
    int targetW = 0, targetH = 0;
    cb::Data data;
    cb::Layout layout;
    cb::Show show;
    bool wasLow = false;
    ULONGLONG warnUntil = 0;
    std::string portraitKey;
    panel::Picture portrait;
    int clicksLogged = 0;
    // 3.0.11-beta.235: this session (from the character's first frame): its start, its zeny then, the monsters it hit
    // (the recent ones), those of them that died, its deaths
    ULONGLONG sessionAt = 0;
    long long zenyAt = -1;
    std::set<uint32_t> hit;
    int kills = 0, deaths = 0;
    // 3.0.11-beta.238: the regen skills' levels (read once a second), the fight under way (HP and SP at its first hit,
    // the last hit), the last fight's cost and when
    std::map<int, int> skills;
    ULONGLONG skillsAt = 0;
    bool fight = false;
    int fightHp = 0, fightSp = 0;
    ULONGLONG lastHitAt = 0, costAt = 0;
    float hpCost = -1, spCost = -1;
    ULONGLONG warnAt = 0, levelAt = 0;
    int lastBase = 0, lastJob = 0;
    cb::View shownView = cb::View::Full;  // 3.0.11-beta.49: compact while the windows are open
    int hoverId = 0, pressedButton = -1;  // 3.0.11-beta.51: what is pointed at since when (its tip after 0.4 s)
    ULONGLONG hoverSince = 0, pressedUntil = 0;
    bool ammoArrows = true;  // 3.0.11-beta.114: the ammo worn arrows or other (win/ammo_watch)
    int overweightTold = -2;  // 3.0.11-beta.139: the overweight state last told the log
    // 3.0.11-beta.141 (the owner: «блок с персонажем должен работать от альт-V ... прогресбар с бейз опытом и джоб
    // опытом ... точное количество опыта. и побольше подробностей»): the small view Alt+V folds to (the last one used);
    // the experience gained (core/exp_rate) - whose, its pace once a second
    cb::View small = cb::View::Compact;
    exprate::Track baseTrack, jobTrack;
    std::string trackName;
    ULONGLONG paceAt = 0;
    double basePerHour = -1, jobPerHour = -1;
    int keysLogged = 0;
    bool uiShown = false;  // 3.0.18-beta.17: drawn by uaUI this frame
    bool levelMarks = true, hidLevel[2] = {};  // 3.0.27-beta.86
};

State& state() {
    static State s;
    return s;
}

// 3.0.11-beta.139 (the owner: «пишет что 60% но хп воостанавливается»): the server's own overweight state - its status
// icons SI_WEIGHT90 (36: no attacks nor skills, 90 %) and SI_WEIGHT50 (35: no natural regen - uaRO's
// natural_heal_weight_rate is 70 %, not the classic 50)
int ownOverweight() {
    const buffs::Timers& t = buffoverlay::timers();
    return t.on(36) ? 2 : t.on(35) ? 1 : 0;
}

// UI window 0 when it is the Basic Info window of this build
uint32_t basicInfo() {
    const uint32_t window = read32(kBasicInfo);
    return window && read32(window) == kBasicInfoClass ? window : 0;
}

// Its shown flag held: 0 while the block shows (each frame - the game shows it again on a new map), 1 back
void holdGameWindow(State& s, bool hide) {
    const uint32_t window = basicInfo();
    if (!window) {
        if (hide && !s.oldTold) {
            s.oldTold = true;
            LOG_INFO("character: the game's Basic Info window is not where this build has it - it stays as it is");
        }
        return;
    }
    const uint32_t shown = read32(window + kShown);
    if (hide && shown != 0 && write32(window + kShown, 0)) {
        if (!s.hidOld) LOG_INFO("character: the game's Basic Info window hidden for the block (its shown flag 0)");
        s.hidOld = true;
    } else if (!hide && s.hidOld && shown == 0) {
        write32(window + kShown, 1);
        s.hidOld = false;
        LOG_INFO("character: the game's Basic Info window back");
    }
}

uint32_t levelWindow(int i) {  // 3.0.27-beta.86: 0 - no new level, or not this build's window
    const uint32_t window = read32(kLevelWindow[i].at);
    return window && read32(window) == kLevelWindow[i].cls &&
                   read32(kLevelWindow[i].cls + kSendMsgSlot) == kLevelWindow[i].sendMsg
               ? window
               : 0;
}

void holdLevelWindows(State& s, bool hide) {
    for (int i = 0; i < 2; ++i) {
        const uint32_t window = levelWindow(i);
        if (!window) {
            s.hidLevel[i] = false;
        } else if (hide && read32(window + kShown) != 0 && write32(window + kShown, 0)) {
            if (!s.hidLevel[i])
                LOG_INFO("character: the game's «UP» button (%s) hidden for the block's own", i ? "job" : "base");
            s.hidLevel[i] = true;
        } else if (!hide && s.hidLevel[i]) {
            write32(window + kShown, 1);
            s.hidLevel[i] = false;
        }
    }
}

bool pressLevel(int i) {
    const uint32_t window = levelWindow(i);
    if (window)
        reinterpret_cast<SendMsgFn>(uintptr_t(kLevelWindow[i].sendMsg))(window, 0, kButtonMsg, kLevelButton, 0, 0);
    return window != 0;
}

// One of the Basic Info window's buttons, as its own: its SendMsg (message 6) with the button's command
bool press(int command) {
    const uint32_t window = basicInfo();
    if (!window || read32(read32(window) + kSendMsgSlot) != kSendMsg) return false;
    reinterpret_cast<SendMsgFn>(uintptr_t(kSendMsg))(window, 0, kButtonMsg, command, 0, 0);
    return true;
}

void readState(State& s) {
    if (s.stateRead) return;
    s.stateRead = true;
    std::string text;
    if (!readTextFile(layout::join(gameDir(), layout::kCharacterState), text)) return;
    if (text.find("view compact") != std::string::npos) s.view = cb::View::Compact;
    if (text.find("view icon") != std::string::npos) s.view = cb::View::Icon;
    if (text.find("small icon") != std::string::npos) s.small = cb::View::Icon;  // 3.0.11-beta.141: Alt+V's
    if (s.view != cb::View::Full) s.small = s.view;
}

const char* viewToken(cb::View v) {
    return v == cb::View::Compact ? "compact" : v == cb::View::Icon ? "icon" : "full";
}

void keepState(const State& s) {
    const std::string path = layout::join(gameDir(), layout::kCharacterState);
    if (!writeFileAtomic(path, std::string("view ") + viewToken(s.view) + "\nsmall " + viewToken(s.small) + "\n"))
        LOG_INFO("character: %s cannot be written", path.c_str());
}

// Another view (a click on the portrait, Alt+V): the one before fades out under it (3.0.11-beta.46), kept for the
// next start
void changeView(State& s, cb::View v) {
    s.view = v;
    if (v != cb::View::Full) s.small = v;
    s.shownView = s.view;
    keepState(s);
}

// The portrait: the head's first frame (standing, facing down) in its hair colour, fitted into `side` (3.0.11-beta.80:
// win/head_picture, the party's faces too)
void makePortrait(State& s, int side) {
    const int sex = int(read32(kSex)) != 0 ? 1 : 0;  // as FUN_0062e7b0: not 0 - a man
    const int head = int(read32(kHead));
    const int colour = int(read32(kHairColour));
    const std::string key = std::to_string(sex) + ':' + std::to_string(head) + ':' + std::to_string(colour) + ':' +
                            std::to_string(side);
    if (key == s.portraitKey) return;
    s.portraitKey = key;
    std::string from;
    if (headpicture::make(sex, head, colour, side, s.portrait, &from))
        LOG_INFO("character: the portrait - %s", from.c_str());
    else
        LOG_INFO("character: %s - the portrait the name's letter", from.c_str());
}

cb::Texts texts() {
    cb::Texts t;
    t.weight = say(settings::Text::CharWeight);
    t.points = say(settings::Text::CharPoints);
    t.lowHp = say(settings::Text::CharLowHp);
    t.ammo = say(state().ammoArrows ? settings::Text::CharArrows : settings::Text::CharAmmo);  // 3.0.11-beta.114
    t.broken = say(settings::Text::CharBroken);  // 3.0.16-beta.13
    t.pet = say(settings::Text::CharPet);
    t.homun = say(settings::Text::CharHomun);
    t.overweight1 = say(settings::Text::CharOverweight1);  // 3.0.11-beta.139
    t.overweight2 = say(settings::Text::CharOverweight2);
    t.skillPoints = say(settings::Text::CharSkillPoints);  // 3.0.11-beta.141: the experience's words
    t.expMax = say(settings::Text::CharExpMax);
    t.hour = say(settings::Text::CharHour);
    t.minute = say(settings::Text::CharMinute);
    t.toLevel = say(settings::Text::CharToLevel);
    t.levelIn = say(settings::Text::CharLevelIn);
    t.perHour = say(settings::Text::CharPerHour);
    t.session = say(settings::Text::CharSession);
    t.lastGain = say(settings::Text::CharLastGain);
    t.fold = say(settings::Text::CharFold);
    t.unfold = say(settings::Text::CharUnfold);
    t.guild = say(settings::Text::CharGuild);  // 3.0.11-beta.235
    t.party = say(settings::Text::CharParty);
    t.regen = say(settings::Text::CharRegen);
    t.regenFull = say(settings::Text::CharRegenFull);
    t.regenToFull = say(settings::Text::CharRegenToFull);
    t.regenNone = say(settings::Text::CharRegenNone);
    t.sessionHead = say(settings::Text::CharSessionHead);
    t.killed = say(settings::Text::CharKilled);
    t.deaths = say(settings::Text::CharDeaths);
    t.tipWeight = say(settings::Text::CharTipWeight);
    t.tipPoints = say(settings::Text::CharTipPoints);
    t.tipSkillPoints = say(settings::Text::CharTipSkillPoints);
    t.tipRegen1 = say(settings::Text::CharTipRegen1);
    t.tipRegen2 = say(settings::Text::CharTipRegen2);
    t.tipAtk = say(settings::Text::CharTipAtk);
    t.tipDef = say(settings::Text::CharTipDef);
    t.tipFlee = say(settings::Text::CharTipFlee);
    t.tipAspd = say(settings::Text::CharTipAspd);
    t.tipOpen = say(settings::Text::CharTipOpen);
    t.tipTime = say(settings::Text::CharTipTime);
    t.tipZeny = say(settings::Text::CharTipZeny);
    t.tipKills = say(settings::Text::CharTipKills);
    t.tipDeaths = say(settings::Text::CharTipDeaths);
    t.tipOnline = say(settings::Text::CharTipOnline);
    t.regenPerMin = say(settings::Text::CharRegenPerMin);  // 3.0.11-beta.238
    t.standing = say(settings::Text::CharStanding);
    t.sitting = say(settings::Text::CharSitting);
    t.regenNatural = say(settings::Text::CharRegenNatural);
    t.regenSkill = say(settings::Text::CharRegenSkill);
    t.regenSitSkill = say(settings::Text::CharRegenSitSkill);
    t.fightCost = say(settings::Text::CharFightCost);
    const settings::Text names[cb::kButtons] = {settings::Text::CharStats,  settings::Text::CharEquip,
                                                settings::Text::CharItems,  settings::Text::CharSkills,
                                                settings::Text::CharFriends, settings::Text::CharOptions};
    for (int i = 0; i < cb::kButtons; ++i) t.buttons[i] = say(names[i]);
    t.decimal = language() == settings::Lang::En ? '.' : ',';
    return t;
}

void uiRect(float& x, float& y, float& w, float& h);

void block(const State& s, HWND game) {  // the mouse's clicks over it are its own, not the game's
    RECT client{};
    if (s.targetW <= 0 || s.targetH <= 0 || !GetClientRect(game, &client)) return;
    panel::Box b = s.layout.block;
    float x0 = float(s.layout.x) + b.x, y0 = float(s.layout.y) + b.y;
    uiRect(x0, y0, b.w, b.h);  // 3.0.18-beta.50 (R-VMGJE8): as uaUI draws it - its clicks and the editor's frame
    const RECT r = clientBox(client, s.targetW, s.targetH, x0, y0, b.w, b.h);
    uapad::gamewindow::setBlocked(uapad::gamewindow::Blocker::Character, game, &r, false);
}

void hide(State& s) {
    if (s.shown) uapad::gamewindow::setBlocked(uapad::gamewindow::Blocker::Character, nullptr, nullptr, false);
    s.shown = false;
}

float share(int value, int next, int level) {
    if (next > 0) return std::clamp(float(value) / float(next), 0.0f, 1.0f);
    return level > 0 ? 1.0f : -1.0f;  // next 0: the last level
}


// ---- 3.0.18-beta.17 (the owner: «Переписывать 73 части в разметку RmlUi вручную»): the block as an RmlUi document
// while [interface] uaui is on - the same words (core/char_block model), its places the layout's (concept px = dp),
// the clicks through RmlUi's events into press() and changeView(); its picture not painted then ----

const char* kDoc = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="cb" data-model="charblock" data-style-width="(w + extra_w) / 14 + 'rem'"
  data-style-height="(h) / 14 + 'rem'">
<div class="card" data-style-width="(w) / 14 + 'rem'" data-style-height="(h) / 14 + 'rem'"
  data-if="view != 2 && !(view == 1 && look == 1)"></div>
<div class="zone" style="left: 0; top: 0;" data-style-width="(w) / 14 + 'rem'" data-style-height="(h) / 14 + 'rem'"
     data-event-mouseover="hover(3, 0)" data-event-mouseout="unhover()"></div>
<div data-if="view == 0">
 <div class="portrait" style="left: 0.857143rem; top: 0.857143rem; width: 3.857143rem; height: 3.857143rem;"
   data-event-click="portrait()"
      data-event-mouseover="hover(4, 0)" data-event-mouseout="unhover()">
  <img data-if="portrait != ''" data-attr-src="portrait"/>
  <span class="letter" style="font-size: 1.571429rem; line-height: 3.857143rem;"
    data-if="portrait == ''">{{letter}}</span></div>
 <div class="line" style="left: 5.571429rem; top: 1rem; height: 1.428571rem;"><span class="name">{{name}}</span>
  <span class="job">{{job_name}}</span></div>
 <span class="levels">{{levels}}</span>
 <div data-if="weight_shown">
  <span class="line muted" style="left: 5.571429rem; top: 2.571429rem;">{{weight_label}}</span>
  <div class="track" style="left: 8.428571rem; top: 3rem; width: 4.285714rem; height: 0.357143rem;"><div
    class="fill weightfill" data-style-width="weight_w + '%'"></div></div>
  <span class="line" style="left: 13.142857rem; top: 2.571429rem; font-weight: bold;"
    data-attr-class="'line ' + weight_tone">{{weight_pct}}</span>
 </div>
 <span class="line" style="left: 16.714286rem; top: 2.571429rem; font-weight: bold;"
   data-if="zeny_shown">{{zeny}} <span class="muted" style="font-weight: normal;">z</span></span>
 <div class="line" style="left: 5.571429rem; top: 3.857143rem;"><span class="chip" data-for="c : social"
   data-attr-class="'chip ' + c.tone">{{c.text}}</span></div>
 <div class="line" style="left: 5.571429rem; top: 5.071429rem;"><span class="chip" data-for="c : points"
   data-attr-class="'chip ' + c.tone + (c.act != '' ? ' btn' : '')"
   data-event-click="chip(c.act)">{{c.text}}</span></div>
 <span class="label" style="left: 0.857143rem; top: 6.714286rem;">HP</span>
 <div class="track" style="left: 3.428571rem; top: 6.928571rem; width: 12.857143rem; height: 0.714286rem;"><div
   class="fill hp" data-class-low="low" data-style-width="hp_w + '%'"></div></div>
 <span class="num" style="left: 16.857143rem; top: 6.714286rem; width: 8.857143rem;" data-class-low="low"
   data-if="hp_shown">{{hp}}</span>
 <span class="small" style="left: 3.428571rem; top: 7.785714rem;"
   data-attr-class="'small ' + hp_regen.tone">{{hp_regen.text}}</span>
 <span class="small" style="right: 0.857143rem; top: 7.785714rem;"
   data-attr-class="'small ' + hp_regen_right.tone">{{hp_regen_right.text}}</span>
 <span class="label" style="left: 0.857143rem; top: 9rem;">SP</span>
 <div class="track" style="left: 3.428571rem; top: 9.214286rem; width: 12.857143rem; height: 0.714286rem;"><div
   class="fill sp" data-style-width="sp_w + '%'"></div></div>
 <span class="num" style="left: 16.857143rem; top: 9rem; width: 8.857143rem;" data-if="sp_shown">{{sp}}</span>
 <span class="small" style="left: 3.428571rem; top: 10.071429rem;"
   data-attr-class="'small ' + sp_regen.tone">{{sp_regen.text}}</span>
 <span class="small" style="right: 0.857143rem; top: 10.071429rem;"
   data-attr-class="'small ' + sp_regen_right.tone">{{sp_regen_right.text}}</span>
 <div class="cell" style="top: 11.428571rem; width: 5.857143rem; height: 2.285714rem;" data-for="c, i : battle"
   data-style-left="(12 + i * 88.5) / 14 + 'rem'"
      data-event-mouseover="hover(0, 6 + i)" data-event-mouseout="unhover()" data-event-click="zone(6 + i)">
  <span class="k">{{c.key}}</span><span class="v" data-attr-class="'v ' + c.tone">{{c.value}}</span></div>
 <div data-if="!session_shown">
  <div data-if="base.shown" data-event-mouseover="hover(1, 0)" data-event-mouseout="unhover()">
   <span class="label" style="left: 0.857143rem; top: 14.285714rem;">{{base.label}}</span>
   <div class="track" style="left: 3.428571rem; top: 14.642857rem; width: 12.857143rem; height: 0.428571rem;"><div
     class="fill base" data-style-width="base.w + '%'"></div></div>
   <span class="num muted"
     style="left: 16.857143rem; top: 14.285714rem; width: 8.857143rem; font-size: 0.857143rem;">{{base.pct}}</span>
   <span class="small muted" style="left: 3.428571rem; top: 15.428571rem;">{{base.numbers}}</span>
   <span class="small" style="right: 0.857143rem; top: 15.428571rem;"
     data-attr-class="'small ' + base.right_tone">{{base.right}}</span>
  </div>
  <div data-if="job.shown" data-event-mouseover="hover(1, 1)" data-event-mouseout="unhover()">
   <span class="label" style="left: 0.857143rem; top: 16.714286rem;">{{job.label}}</span>
   <div class="track" style="left: 3.428571rem; top: 17.071429rem; width: 12.857143rem; height: 0.428571rem;"><div
     class="fill jobx" data-style-width="job.w + '%'"></div></div>
   <span class="num muted"
     style="left: 16.857143rem; top: 16.714286rem; width: 8.857143rem; font-size: 0.857143rem;">{{job.pct}}</span>
   <span class="small muted" style="left: 3.428571rem; top: 17.857143rem;">{{job.numbers}}</span>
   <span class="small" style="right: 0.857143rem; top: 17.857143rem;"
     data-attr-class="'small ' + job.right_tone">{{job.right}}</span>
  </div>
 </div>
 <div data-if="session_shown">
  <span class="small muted" style="left: 0.857143rem; top: 14.285714rem; font-weight: bold; font-size: 0.75rem;"
        data-event-mouseover="hover(0, 10)" data-event-mouseout="unhover()">{{session_head}}</span>
  <div class="cell" style="top: 15.571429rem; width: 8rem; height: 2.285714rem;" data-for="c, i : session"
       data-style-left="(12 + i * 118) / 14 + 'rem'" data-event-mouseover="hover(0, 11 + i)"
         data-event-mouseout="unhover()">
   <span class="k">{{c.key}}</span><span class="v" data-attr-class="'v ' + c.tone">{{c.value}}</span></div>
 </div>
 <div class="zone" style="left: 5.571429rem; top: 2.571429rem; width: 10.714286rem; height: 1.214286rem;"
   data-event-mouseover="hover(0, 0)" data-event-mouseout="unhover()"></div>
 <div class="zone" style="left: 16.714286rem; top: 2.571429rem; width: 9rem; height: 1.214286rem;"
   data-event-mouseover="hover(0, 1)" data-event-mouseout="unhover()"></div>
 <div class="zone" style="left: 5.571429rem; top: 3.857143rem; width: 20.142857rem; height: 1.142857rem;"
   data-event-mouseover="hover(0, 2)" data-event-mouseout="unhover()"></div>
 <div class="zone" style="left: 5.571429rem; top: 5.071429rem; width: 20.142857rem; height: 1.142857rem;"
   data-event-mouseover="hover(0, 3)" data-event-mouseout="unhover()" data-event-click="zone(3)"></div>
 <div class="zone" style="left: 3.428571rem; top: 7.785714rem; width: 22.285714rem; height: 0.928571rem;"
   data-event-mouseover="hover(0, 4)" data-event-mouseout="unhover()"></div>
 <div class="zone" style="left: 3.428571rem; top: 10.071429rem; width: 22.285714rem; height: 0.928571rem;"
   data-event-mouseover="hover(0, 5)" data-event-mouseout="unhover()"></div>
 <div class="button" style="width: 2.285714rem; height: 1.857143rem;" data-for="b, i : buttons"
   data-style-left="(12 + i * 38) / 14 + 'rem'"
      data-style-top="(h - game_row) / 14 + 'rem'" data-event-click="press(i)" data-event-mouseover="hover(2, i)"
      data-event-mouseout="unhover()">
  <img data-attr-src="b"/></div>
 <div class="button own" style="width: 2.285714rem; height: 1.857143rem;" data-for="b, i : own"
   data-style-left="(12 + i * own_step) / 14 + 'rem'"
      data-style-top="(h - 38) / 14 + 'rem'" data-class-lit="b.lit" data-event-click="own(i)"
        data-event-mouseover="hover(5, i)"
      data-event-mouseout="unhover()"><img data-attr-src="b.icon"/></div>
</div>
<div data-if="view == 1 && look == 0">
 <div class="portrait" style="left: 0.714286rem; top: 0.714286rem; width: 3.285714rem; height: 3.285714rem;"
   data-event-click="portrait()"
      data-event-mouseover="hover(4, 0)" data-event-mouseout="unhover()">
  <img data-if="portrait != ''" data-attr-src="portrait"/>
  <span class="letter" style="font-size: 1.357143rem; line-height: 3.285714rem;"
    data-if="portrait == ''">{{letter}}</span></div>
 <div class="track" style="left: 4.714286rem; top: 1rem; width: 15.857143rem; height: 0.714286rem;"><div
   class="fill hp" data-class-low="low" data-style-width="hp_w + '%'"></div></div>
 <div class="track" style="left: 4.714286rem; top: 2.071429rem; width: 15.857143rem; height: 0.571429rem;"><div
   class="fill sp" data-style-width="sp_w + '%'"></div></div>
 <span class="num" style="left: 4.714286rem; top: 3rem; text-align: left;" data-class-low="low">{{hp_compact}}</span>
 <span class="num" style="left: 11.285714rem; top: 3rem; width: 9.285714rem;">{{sp_compact}}</span>
 <div class="track" style="left: 0.714286rem; top: 4.428571rem; width: 20rem; height: 0.214286rem;"><div
   class="fill base" data-style-width="base.w + '%'"></div></div>
 <div class="track" style="left: 0.714286rem; top: 4.785714rem; width: 20rem; height: 0.214286rem;"><div
   class="fill jobx" data-style-width="job.w + '%'"></div></div>
</div>
<div data-if="view == 2 || (view == 1 && look == 1)">
 <div class="abs" style="left: 0; top: 0; border-radius: 999px; background-color: #00000080;"
      data-style-width="(ring_d) / 14 + 'rem'" data-style-height="(ring_d) / 14 + 'rem'"></div>
 <ua-ring class="abs" style="left: 0; top: 0;" data-style-width="(ring_d) / 14 + 'rem'"
   data-style-height="(ring_d) / 14 + 'rem'"
          data-attr-width="ring_hp_w" data-attr-value="hp_w / 100"
            data-attr-fill="low ? '#ff5a4e' : '#5bd36c'" track="#ffffff1f"></ua-ring>
 <ua-ring class="abs" data-style-left="(ring_gap) / 14 + 'rem'" data-style-top="(ring_gap) / 14 + 'rem'"
          data-style-width="(ring_d - 2 * ring_gap) / 14 + 'rem'"
            data-style-height="(ring_d - 2 * ring_gap) / 14 + 'rem'"
          data-attr-width="ring_sp_w" data-attr-value="sp_w / 100" fill="#4f8bff" track="#ffffff14"></ua-ring>
 <div class="portrait" data-style-left="(ring_d / 2 - ring_pic) / 14 + 'rem'"
   data-style-top="(ring_d / 2 - ring_pic) / 14 + 'rem'"
      data-style-width="(2 * ring_pic) / 14 + 'rem'" data-style-height="(2 * ring_pic) / 14 + 'rem'"
        data-event-click="portrait()"
      data-event-mouseover="hover(3, 0)" data-event-mouseout="unhover()">
  <img data-if="portrait != ''" data-attr-src="portrait"/>
  <span class="letter" data-if="portrait == ''"
    data-style-line-height="(2 * ring_pic) / 14 + 'rem'">{{letter}}</span></div>
 <span class="badge" data-style-left="(ring_d / 2 - ring_badge_w / 2) / 14 + 'rem'"
   data-style-top="(ring_d - ring_badge_h * 0.6 - ring_gap) / 14 + 'rem'"
       data-style-width="(ring_badge_w) / 14 + 'rem'" data-style-height="(ring_badge_h) / 14 + 'rem'"
         data-style-line-height="(ring_badge_h) / 14 + 'rem'">{{badge}}</span>
</div>
<div data-if="view != 0 && own.size > 0">
 <div class="button own more" style="width: 2.142857rem; height: 1.857143rem; top: 0;"
   data-style-left="(w + 6) / 14 + 'rem'"
      data-class-lit="own_open" data-event-click="own_more()" data-event-mouseover="hover(7, 0)"
      data-event-mouseout="unhover()"><span class="dots">&#x2026;</span></div>
 <div class="button own" style="width: 2.285714rem; height: 1.857143rem; top: 0;" data-if="own_open"
   data-for="b, i : own"
      data-style-left="(w + 42 + i * 38) / 14 + 'rem'" data-class-lit="b.lit" data-event-click="own(i)"
      data-event-mouseover="hover(6, i)" data-event-mouseout="unhover()"><img data-attr-src="b.icon"/></div>
</div>
<div data-if="view != 0">
 <div class="button mark" data-for="k, i : marks" data-style-left="(w + 6 + k.left) / 14 + 'rem'"
      data-style-top="(own.size > 0 ? 32 : 0) / 14 + 'rem'" data-style-width="(k.width) / 14 + 'rem'"
      data-event-click="mark(i)" data-event-mouseover="hover(8, i)" data-event-mouseout="unhover()"><img
      data-attr-src="k.act == 'stats' ? stats_gold : skills_gold"/><span class="n">{{k.count}}</span></div>
</div>
<span class="warning away" id="warning" data-style-top="(h + 8) / 14 + 'rem'" style="left: 0;">{{low_text}}</span>
<div class="tip" data-if="tip.size > 0" data-style-left="(tip_left) / 14 + 'rem'"
  data-style-top="(tip_top) / 14 + 'rem'">
 <p data-for="l, i : tip" data-class-first="i == 0">{{l}}</p></div>
</body></rml>)RML";

struct Ui {
    uaui::Doc doc;
    cb::Model m;
    int view = 0, look = 0;
    float w = 372, h = 312, hpW = 0, spW = 0, weightW = 0;
    uiglide::Glide hpGlide, spGlide;
    struct Exp {
        bool shown = false;
        Rml::String label, pct, numbers, right, rightTone;
        float w = 0;
    } base, job;
    std::vector<Rml::String> buttons, tip;
    // 3.0.18-beta.120 (the concept «Ігровий інтерфейс»): the second row - our windows (ownwin::row),
    // lit while open
    struct OwnV {
        Rml::String icon;
        bool lit = false;
    };
    std::vector<OwnV> own;
    std::vector<closedwin::Own> ownKinds;
    float ownStep = 38;  // 3.0.29-beta.21 (R-2DEG8V: the tenth of our buttons stood past the full block's edge)
    float gameRow = 38;  // the game's row's top from the block's foot (72 over the second row)
    // 3.0.18-beta.128 (item 7): the small views' «…» right of the block, our windows' row beside it when open; the
    // body that much wider (its blocker takes their clicks)
    bool ownOpen = false;
    float extraW = 0;
    panel::Picture ownIcons[size_t(closedwin::Own::Count)];
    std::string ownSrc[size_t(closedwin::Own::Count)];
    float ownPx = 0;
    int ownGen = 0;
    uint32_t ownInk = 0, iconsInk = 0;  // 3.0.24-beta.46: the icons' ink by the theme (painted again when it changes)
    uint32_t goldInk = 0;  // 3.0.27-beta.86: the new level's buttons' icons - «Характеристики», «Навички»
    panel::Picture goldIcons[2];
    std::string goldSrc[2];
    Rml::String gold[2];
    Rml::String portrait, portraitSrc;
    float tipLeft = 0, tipTop = 0;
    float ringD = 98, ringGap = 7, ringPic = 31, ringBadgeW = 32, ringBadgeH = 18, ringHpW = 5, ringSpW = 4;
    std::string key;
    int portraitGen = 0;
    std::string portraitKey;
    panel::Picture icons[cb::kButtons];
    float iconsScale = 0;
    int iconsGen = 0;
    std::string iconSrc[cb::kButtons];
    bool warningShown = false;
    int hoverKind = -1, hoverIndex = -1;
};

Ui& ui() {
    static Ui u;
    return u;
}

// 3.0.18-beta.49: the size uaUI draws it at last frame - the editor's frame round what is seen; untouched while uaUI
// does not draw it (3.0.18-beta.221: its size in «Розміщення інтерфейсу» in its own layout, not a picture scaled)
void uiSize(int& w, int& h) {
    int x = 0, y = 0, dw = 0, dh = 0;
    if (!uaui::ready() || !ui().doc.box(x, y, dw, dh)) return;
    w = dw, h = dh;
}

// The place and size uaUI draws it at last frame, in the target's pixels; untouched while uaUI does not draw it
void uiRect(float& x, float& y, float& w, float& h) {
    int dx = 0, dy = 0, dw = 0, dh = 0;
    if (!uaui::ready() || !ui().doc.box(dx, dy, dw, dh)) return;
    x = float(dx), y = float(dy), w = float(dw), h = float(dh);  // 3.0.18-beta.221: its size in its layout
}

// 3.0.18-beta.120: the second row's icons and tips
uiicons::Icon ownIcon(closedwin::Own o) {
    using closedwin::Own;
    switch (o) {
        case Own::Reference: return uiicons::Icon::Search;
        case Own::Hunt: return uiicons::Icon::Battle;
        case Own::Mvp: return uiicons::Icon::Mvp;
        case Own::Tracker: return uiicons::Icon::Quest;
        case Own::Party: return uiicons::Icon::Npc;
        case Own::Recap: return uiicons::Icon::Warn;
        case Own::Behind: return uiicons::Icon::ViewBehind;  // 3.0.21-beta.12: a camera
        case Own::Eyes: return uiicons::Icon::ViewEyes;      // an eye
        case Own::Collection: return uiicons::Icon::Card;    // 3.0.25-beta.22: «Колекція»
        case Own::Quests: return uiicons::Icon::Route;       // 3.0.27-beta.92: «Квесты»
        default: return uiicons::Icon::Tables;
    }
}

std::string ownTip(closedwin::Own o) {
    using closedwin::Own;
    static const settings::Text kTips[size_t(Own::Count)] = {
        settings::Text::CharOwnReference, settings::Text::CharOwnHunt,  settings::Text::CharOwnMvp,
        settings::Text::CharOwnTracker,   settings::Text::CharOwnParty, settings::Text::CharOwnRecap,
        settings::Text::CharOwnSettings,  settings::Text::CharOwnBehind, settings::Text::CharOwnEyes,
        settings::Text::CharOwnCollection,  // 3.0.25-beta.22
        settings::Text::HudPartNextStep, settings::Text::CharOwnQuests};  // 3.0.27-beta.92
    if (size_t(o) >= size_t(Own::Count)) return "";
    const std::string key = ownwin::keyOf(o);  // 3.0.18-beta.125: the key the player gave it
    return say(kTips[size_t(o)]) + (key.empty() ? "" : " \xC2\xB7 " + key);
}

void tipFor(int kind, int index) {  // the tip of what the mouse is over (kind: 0 zone, 1 exp row, 2 button, 3 body,
    Ui& u = ui();                    // 4 portrait)
    u.hoverKind = kind, u.hoverIndex = index;
    std::vector<std::string> lines;
    if (kind == 0 && index >= 0 && index < cb::kZones) lines = u.m.zoneTips[index];
    else if (kind == 1) lines = index == 0 ? u.m.baseExp.tip : u.m.jobExp.tip;
    else if (kind == 2 && index >= 0 && index < cb::kButtons) lines = {texts().buttons[index]};
    else if ((kind == 5 || kind == 6) && index >= 0 && size_t(index) < u.ownKinds.size())
        lines = {ownTip(u.ownKinds[size_t(index)])};
    else if (kind == 7) lines = {say(settings::Text::CharOwnMore)};
    else if (kind == 8 && index >= 0 && size_t(index) < u.m.marks.size()) lines = u.m.marks[size_t(index)].tip;
    else if (kind == 3 && u.view != 0) lines = u.m.bodyTip;
    else if (kind == 4 && !u.m.portraitTip.empty()) lines = {u.m.portraitTip};
    u.tip.assign(lines.begin(), lines.end());
    u.tipLeft = kind == 2 || kind == 5 ? 12 + float(index) * 38
                : kind == 6               ? u.w + 42 + float(index) * 38
                : kind == 7               ? u.w + 6
                : kind == 8 && !lines.empty() ? u.w + 6 + u.m.marks[size_t(index)].left
                                              : 0;
    u.tipTop = u.h + 6 + (u.warningShown ? 36 : 0);
    u.doc.dirty("tip");
    u.doc.dirty("tip_left");
    u.doc.dirty("tip_top");
}

bool uiMake() {
    Ui& u = ui();
    if (u.doc.made()) return true;
    return u.doc.make("charblock", kDoc, [&](Rml::DataModelConstructor& m) {
        if (auto c = m.RegisterStruct<cb::Chip>()) {
            c.RegisterMember("text", &cb::Chip::text);
            c.RegisterMember("tone", &cb::Chip::tone);
            c.RegisterMember("act", &cb::Chip::act);  // 3.0.24-beta.50
        }
        if (auto k = m.RegisterStruct<cb::Mark>()) {  // 3.0.27-beta.86
            k.RegisterMember("count", &cb::Mark::count);
            k.RegisterMember("act", &cb::Mark::act);
            k.RegisterMember("left", &cb::Mark::left);
            k.RegisterMember("width", &cb::Mark::width);
        }
        if (auto c = m.RegisterStruct<cb::Cell>()) {
            c.RegisterMember("key", &cb::Cell::key);
            c.RegisterMember("value", &cb::Cell::value);
            c.RegisterMember("tone", &cb::Cell::tone);
        }
        if (auto e = m.RegisterStruct<Ui::Exp>()) {
            e.RegisterMember("shown", &Ui::Exp::shown);
            e.RegisterMember("label", &Ui::Exp::label);
            e.RegisterMember("pct", &Ui::Exp::pct);
            e.RegisterMember("numbers", &Ui::Exp::numbers);
            e.RegisterMember("right", &Ui::Exp::right);
            e.RegisterMember("right_tone", &Ui::Exp::rightTone);
            e.RegisterMember("w", &Ui::Exp::w);
        }
        m.RegisterArray<std::vector<cb::Chip>>();
        m.RegisterArray<std::vector<cb::Mark>>();
        m.Bind("marks", &u.m.marks);
        m.Bind("stats_gold", &u.gold[0]);
        m.Bind("skills_gold", &u.gold[1]);
        m.RegisterArray<std::vector<cb::Cell>>();
        m.RegisterArray<std::vector<Rml::String>>();
        m.Bind("view", &u.view);
        m.Bind("look", &u.look);
        m.Bind("w", &u.w);
        m.Bind("h", &u.h);
        m.Bind("name", &u.m.name);
        m.Bind("job_name", &u.m.job);  // 3.0.18-beta.46: «job» is the job bar's
        m.Bind("levels", &u.m.levels);
        m.Bind("letter", &u.m.letter);
        m.Bind("badge", &u.m.badge);
        m.Bind("portrait", &u.portrait);
        m.Bind("low", &u.m.low);
        m.Bind("low_text", &u.m.lowText);
        m.Bind("weight_shown", &u.m.weightShown);
        m.Bind("weight_label", &u.m.weightLabel);
        m.Bind("weight_pct", &u.m.weightPct);
        m.Bind("weight_tone", &u.m.weightTone);
        m.Bind("weight_w", &u.weightW);
        m.Bind("zeny_shown", &u.m.zenyShown);
        m.Bind("zeny", &u.m.zeny);
        m.Bind("social", &u.m.social);
        m.Bind("points", &u.m.points);
        m.Bind("hp_shown", &u.m.hpShown);
        m.Bind("sp_shown", &u.m.spShown);
        m.Bind("hp", &u.m.hp);
        m.Bind("sp", &u.m.sp);
        m.Bind("hp_compact", &u.m.hpCompact);
        m.Bind("sp_compact", &u.m.spCompact);
        m.Bind("hp_w", &u.hpW);
        m.Bind("sp_w", &u.spW);
        m.Bind("hp_regen", &u.m.hpRegen);
        m.Bind("hp_regen_right", &u.m.hpRegenRight);
        m.Bind("sp_regen", &u.m.spRegen);
        m.Bind("sp_regen_right", &u.m.spRegenRight);
        m.Bind("battle", &u.m.battle);
        m.Bind("session", &u.m.session);
        m.Bind("session_shown", &u.m.sessionShown);
        m.Bind("session_head", &u.m.sessionHead);
        m.Bind("base", &u.base);
        m.Bind("job", &u.job);
        m.Bind("buttons", &u.buttons);
        if (auto o = m.RegisterStruct<Ui::OwnV>()) {
            o.RegisterMember("icon", &Ui::OwnV::icon);
            o.RegisterMember("lit", &Ui::OwnV::lit);
        }
        m.RegisterArray<std::vector<Ui::OwnV>>();
        m.Bind("own", &u.own);
        m.Bind("game_row", &u.gameRow);
        m.Bind("own_step", &u.ownStep);
        m.Bind("own_open", &u.ownOpen);
        m.Bind("extra_w", &u.extraW);
        m.BindEventCallback("own_more", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
            Ui& u = ui();
            u.ownOpen = !u.ownOpen;
            u.doc.dirty("own_open");
            u.key.clear();  // its width again
        });
        m.Bind("tip", &u.tip);
        m.Bind("tip_left", &u.tipLeft);
        m.Bind("tip_top", &u.tipTop);
        m.Bind("ring_d", &u.ringD);
        m.Bind("ring_gap", &u.ringGap);
        m.Bind("ring_pic", &u.ringPic);
        m.Bind("ring_badge_w", &u.ringBadgeW);
        m.Bind("ring_badge_h", &u.ringBadgeH);
        m.Bind("ring_hp_w", &u.ringHpW);
        m.Bind("ring_sp_w", &u.ringSpW);
        m.BindEventCallback("portrait", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
            State& s = state();
            changeView(s, cb::nextView(s.view));
            LOG_INFO("character: the block %s (uaUI)", s.view == cb::View::Full      ? "full"
                                                       : s.view == cb::View::Compact ? "compact"
                                                                                     : "folded to its icon");
        });
        m.BindEventCallback("press", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& a) {
            const int i = a.empty() ? -1 : a[0].Get<int>();
            if (i < 0 || i >= cb::kButtons) return;
            const bool sent = press(cb::kButton[i].command);
            State& s = state();
            if (s.clicksLogged++ < 10)
                LOG_INFO("character: the Basic Info window's button 0x%X %s (uaUI)", cb::kButton[i].command,
                         sent ? "pressed through the window" : "not pressed - the window is not where this build has it");
        });
        m.BindEventCallback("own", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& a) {
            Ui& u = ui();
            const int i = a.empty() ? -1 : a[0].Get<int>();
            if (i < 0 || size_t(i) >= u.ownKinds.size()) return;
            ownwin::press(u.ownKinds[size_t(i)], "the character block's icon");
        });
        m.BindEventCallback("zone", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& a) {
            const int z = a.empty() ? -1 : a[0].Get<int>();
            if (z >= 0 && z < cb::kZones && (cb::opensStats(cb::Zone(z)) || z == int(cb::Zone::Points)))
                press(cb::kButton[0].command);
        });
        // 3.0.24-beta.50 (the audit 28.11, item 8): the free points' buttons - «Характеристики», «Навички»
        m.BindEventCallback("chip", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& a) {
            const std::string act = a.empty() ? std::string() : a[0].Get<std::string>();
            if (act == "stats") press(cb::kButton[0].command);
            else if (act == "skills") press(cb::kButton[3].command);
            else return;
            LOG_INFO("character: the free points' button opened %s", act.c_str());
        });
        m.BindEventCallback("mark", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& a) {
            const std::vector<cb::Mark>& marks = ui().m.marks;
            const int i = a.empty() ? -1 : a[0].Get<int>();
            if (i < 0 || size_t(i) >= marks.size()) return;
            const std::string act = marks[size_t(i)].act;
            const bool sent = pressLevel(act == "stats" ? 0 : 1);
            LOG_INFO("character: the new level's button %s %s", sent ? "opened" : "found no window of the game's for",
                     act.c_str());
        });
        m.BindEventCallback("hover", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& a) {
            if (a.size() >= 2) tipFor(a[0].Get<int>(), a[1].Get<int>());
        });
        m.BindEventCallback("unhover", [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&) {
            Ui& u = ui();
            u.hoverKind = u.hoverIndex = -1;
            if (!u.tip.empty()) u.tip.clear(), u.doc.dirty("tip");
        });
    });
}

// The block by uaUI this frame: true when it is shown so (the picture not painted)
bool uiFrame(State& s, const cb::View view, const cb::Look look, const std::string& key) {
    Ui& u = ui();
    if (!uaui::ready() || !uiMake()) {
        u.doc.show(false);
        return false;
    }
    const float dp = uaui::dp();
    const float size = hudedit::sizeOf(hudlayout::Part::Character);  // its size in «Розміщення інтерфейсу»
    if (key != u.key) {  // the words and shares anew, all dirty (a second's change at most, as the picture's)
        u.key = key;
        u.m = cb::model(s.data, texts(), view, look, cb::lastLevels(s.data));
        u.view = int(view);
        u.look = int(look);
        const bool session = u.m.sessionShown;
        u.w = view == cb::View::Full ? 372 : view == cb::View::Compact && look == cb::Look::Bars ? 300 : 0;
        u.h = view == cb::View::Full ? (session ? 250.0f : 264.0f) + 10 + 26 + 12 + 34  // .120: + our row
              : view == cb::View::Compact && look == cb::Look::Bars ? 74
                                                                    : 0;
        const bool icon = view == cb::View::Icon;
        const float hpR = icon ? 28 : 46;
        u.ringD = 2 * (hpR + 3);
        u.ringGap = 3 + (hpR - (icon ? 23.0f : 39.0f));
        u.ringPic = icon ? 18 : 31;
        u.ringBadgeW = icon ? 26 : 32;
        u.ringBadgeH = icon ? 15 : 18;
        u.ringHpW = icon ? 4 : 5;
        u.ringSpW = icon ? 3 : 4;
        if (u.w == 0) u.w = u.ringD, u.h = u.ringD - u.ringGap + u.ringBadgeH * 0.4f + 3;
        u.hpW = u.m.hpShare * 100, u.spW = u.m.spShare * 100, u.weightW = u.m.weightShare * 100;
        const auto exp = [](const cb::ExpRow& r, Ui::Exp& e) {
            e.shown = r.shown, e.label = r.label, e.pct = r.pct, e.numbers = r.numbers, e.right = r.right;
            e.rightTone = r.rightTone, e.w = r.share * 100;
        };
        exp(u.m.baseExp, u.base);
        exp(u.m.jobExp, u.job);
        if (u.hoverKind >= 0) tipFor(u.hoverKind, u.hoverIndex);
        u.doc.dirtyAll();
    }
    {  // 3.0.18-beta.58: HP and SP glide to their shares with [interface] uaui_motion (at once without it)
        const uint64_t now = GetTickCount64();
        const float hp = u.hpGlide.step(u.m.hpShare * 100, now, uaui::motion());
        const float sp = u.spGlide.step(u.m.spShare * 100, now, uaui::motion());
        if (hp != u.hpW) u.hpW = hp, u.doc.dirty("hp_w");
        if (sp != u.spW) u.spW = sp, u.doc.dirty("sp_w");
    }
    // the portrait and the buttons' icons as pictures of the driver's
    const std::string pkey = s.portraitKey + (s.data.portrait ? "p" : "");
    if (pkey != u.portraitKey) u.portraitKey = pkey, ++u.portraitGen;
    const Rml::String portrait = uaui::picture(s.data.portrait, u.portraitGen, u.portraitSrc);
    if (portrait != u.portrait) u.portrait = portrait, u.doc.dirty("portrait");
    const float iconPx = 18 * dp * size;
    // 3.0.24-beta.46 (the audit 28.11: the light theme's buttons white on white): the icons' ink the theme's
    const uint32_t ink = uaui::themed(0xECEFF5, uitheme::Group::Hud);
    const uint32_t gold = uaui::themed(0xE6CB8A, uitheme::Group::Hud);  // 3.0.27-beta.86: the accent's
    if (iconPx != u.iconsScale || ink != u.iconsInk || gold != u.goldInk) {
        u.iconsScale = iconPx;
        u.iconsInk = ink;
        u.goldInk = gold;
        ++u.iconsGen;
        u.buttons.clear();
        for (int i = 0; i < cb::kButtons; ++i) {
            panel::Picture& p = u.icons[i];
            const int side = std::max(8, int(std::ceil(iconPx)));
            p.width = p.height = side;
            p.px.assign(size_t(side) * size_t(side), 0u);
            uiicons::draw(p, cb::kButton[i].icon, 0, 0, float(side), ink, 0.9f);
            u.buttons.push_back(uaui::picture(&p, u.iconsGen, u.iconSrc[i]));
        }
        u.doc.dirty("buttons");
        for (int i = 0; i < 2; ++i) {
            panel::Picture& p = u.goldIcons[i];
            const int side = std::max(8, int(std::ceil(iconPx)));
            p.width = p.height = side;
            p.px.assign(size_t(side) * size_t(side), 0u);
            uiicons::draw(p, cb::kButton[i ? 3 : 0].icon, 0, 0, float(side), gold, 1);
            u.gold[i] = uaui::picture(&p, u.iconsGen, u.goldSrc[i]);
        }
        u.doc.dirty("stats_gold");
        u.doc.dirty("skills_gold");
    }
    {  // 3.0.18-beta.120: the second row - which windows, their icons, lit while open
        u.gameRow = 72;
        const std::vector<closedwin::Own> kinds = ownwin::row();
        const bool repaint = iconPx != u.ownPx || ink != u.ownInk;
        bool changed = kinds != u.ownKinds || repaint;
        if (repaint) u.ownPx = iconPx, u.ownInk = ink, ++u.ownGen;
        std::vector<Ui::OwnV> own;
        for (const closedwin::Own o : kinds) {
            panel::Picture& p = u.ownIcons[size_t(o)];
            const int side = std::max(8, int(std::ceil(iconPx)));
            if (repaint || p.width != side) {
                p.width = p.height = side;
                p.px.assign(size_t(side) * size_t(side), 0u);
                uiicons::draw(p, ownIcon(o), 0, 0, float(side), ink, 0.9f);
            }
            own.push_back(Ui::OwnV{uaui::picture(&p, u.ownGen, u.ownSrc[size_t(o)]), ownwin::lit(o)});
        }
        for (size_t i = 0; !changed && i < own.size(); ++i)
            changed = i >= u.own.size() || own[i].lit != u.own[i].lit || own[i].icon != u.own[i].icon;
        // .128: the small views - «…» and, open, the row beside it
        float extra = u.view == 0 || kinds.empty() ? 0.0f
                                                   : 36.0f + (u.ownOpen ? 38.0f * float(kinds.size()) : 0.0f);
        if (!u.m.marks.empty()) extra = std::max(extra, 8 + u.m.marks.back().left + u.m.marks.back().width);
        if (extra != u.extraW) u.extraW = extra, u.doc.dirty("extra_w");
        if (changed) {
            u.ownKinds = kinds;
            u.own = std::move(own);
            u.doc.dirty("own");
            u.doc.dirty("game_row");
            // all in one row inside the block (372 wide, 12 from its edges, a button 32)
            u.ownStep = kinds.size() < 2 ? 38.0f : std::min(38.0f, (372.0f - 24 - 32) / float(kinds.size() - 1));
            u.doc.dirty("own_step");
        }
    }
    // the low HP warning slides in and out by the theme
    const bool warn = s.show.warning && u.m.low;
    if (warn != u.warningShown) {
        u.warningShown = warn;
        if (Rml::Element* w = u.doc.byId("warning")) w->SetClass("away", !warn);
    }
    if (Rml::ElementDocument* d = u.doc.doc()) {
        const ULONGLONG now = GetTickCount64();
        d->SetClass("flare", now - s.levelAt < motion::kLevelMs);  // a new level: its edge gold a moment
        const int a = int(std::lround(uistyle::panel() * 255));  // [interface] panel_opacity
        char ground[32];
        std::snprintf(ground, sizeof ground, "#%06x%02x", unsigned(uaui::themed(0x10141C, uitheme::Group::Hud)), a);
        static Rml::Element* groundOn = nullptr;  // 3.0.18-beta.70: set when it changes (or the body is new)
        static std::string groundWas;
        if (Rml::Element* card = d->GetFirstChild())
            if (card->IsClassSet("card") && (card != groundOn || groundWas != ground)) {
                groundOn = card, groundWas = ground;
                card->SetProperty("background-color", ground);
            }
        // 3.0.18-beta.221 (R-BN9TJA «при зменшенні вікна персонажа шрифт кадрується як картинка»): its size in
        // «Розміщення інтерфейсу» by its font - 1rem a 14th of it, every length in rem - the letters drawn at their
        // size, not a picture scaled (it was transform: scale)
        u.doc.prop("font-size", std::to_string(14 * dp * size) + "px");  // .70: on change
    }
    u.doc.place(s.layout.x, s.layout.y);
    u.doc.show(true);
    return true;
}

}  // namespace

void frame(HWND game, CharacterLook look, bool levelMarks, unsigned codePage, double k, int targetWidth,
           int targetHeight) {
    State& s = state();
    s.levelMarks = levelMarks;
    if (look != s.look) {
        LOG_INFO("character: [interface] character = %s", characterLookToken(look));
        s.look = look;
    }
    const bool on = look != CharacterLook::Off;
    const bool world = inGameWorld();
    if (world) holdGameWindow(s, on), holdLevelWindows(s, on && levelMarks);
    if (!on || !world || !game || k <= 0 || targetWidth <= 0 || targetHeight <= 0) {
        hide(s);
        ui().doc.show(false);  // 3.0.18-beta.17
        s.lastBase = s.lastJob = 0;  // another character next: no flare for its levels
        return;
    }
    readState(s);
    charstatus::Status st;
    if (!readOwnStatus(st)) {
        hide(s);
        return;
    }
    // 3.0.11-beta.75: its size in «Розміщення інтерфейсу»
    const float scale = uistyle::partScale(k) * hudedit::sizeOf(hudlayout::Part::Character);
    s.k = float(k);
    s.scale = scale;
    s.targetW = targetWidth;
    s.targetH = targetHeight;
    const cb::Look panelLook = look == CharacterLook::Rings ? cb::Look::Rings : cb::Look::Bars;
    // 3.0.11-beta.186 (the tester: «кнопка "статуси" згортає разом з собою і меню персонажа, інші так не роблять»):
    // the block as the player set it while windows are open too - beta.49 folded it to compact under «Речі»,
    // «Характеристики» and «Довідник» alone, its buttons gone with it (the one that opened the window among them)
    const cb::View view = s.view;
    if (view != s.shownView) {
        s.shownView = view;
    }
    // 3.0.11-beta.235: the session's rows at the last levels (as the last frame's numbers had them)
    s.layout = cb::layout(view, panelLook, int(std::lround(10 * scale)), int(std::lround(10 * scale)), scale,
                          cb::lastLevels(s.data));
    {  // 3.0.18-beta.49 (R-786CGH: the editor's frame narrower than the panel): uaUI's document's own size
        int w = s.layout.w, h = s.layout.h;
        uiSize(w, h);
        hudedit::place(hudlayout::Part::Character, float(k), targetWidth, targetHeight, w, h, s.layout.x, s.layout.y);
    }
    makePortrait(s, int(std::lround(s.layout.portrait.w * 0.86f)));
    cb::Data& d = s.data;
    const std::string own = readOwnName();  // 3.0.11-beta.117: the game's code page's letters, as UTF-8
    d.name = own.empty() ? std::string() : utf8Of(widened(own, codePage));
    d.job = cb::jobName(int(read32(kJob)));
    d.baseLevel = st.baseLevel;
    d.jobLevel = st.jobLevel;
    d.hp = st.hp;
    d.hpMost = st.hpMost;
    d.sp = st.sp;
    d.spMost = st.spMost;
    d.baseExp = share(st.baseExp, st.baseNext, st.baseLevel);
    d.jobExp = share(st.jobExp, st.jobNext, st.jobLevel);
    d.weight = st.weightMost > 0 ? int(int64_t(st.weight) * 100 / st.weightMost) : -1;
    d.weightNow = st.weight;  // 3.0.11-beta.139: the numbers and the server's own overweight state
    d.weightMost = st.weightMost;
    d.overweight = ownOverweight();
    if (d.overweight != s.overweightTold && d.weight >= 0) {
        s.overweightTold = d.overweight;
        LOG_INFO("character: weight %d / %d (%d %%) - the server's overweight state %d (%s)", st.weight,
                 st.weightMost, d.weight, d.overweight,
                 d.overweight == 2 ? "90 %: no attacks nor skills" : d.overweight == 1 ? "no natural regen" : "none");
    }
    d.zeny = st.zeny;
    d.statusPoints = st.statusPoints;
    d.skillPoints = st.skillPoints;  // 3.0.11-beta.141
    d.newBase = levelMarks && levelWindow(0) != 0;
    d.newJob = levelMarks && levelWindow(1) != 0;
    d.portrait = s.portrait.width > 0 ? &s.portrait : nullptr;
    const ULONGLONG now = GetTickCount64();
    // 3.0.11-beta.141: the experience in the game's numbers, gained as it plays (another character: counted anew), its
    // pace an hour counted once a second
    if (d.name != s.trackName) {
        s.trackName = d.name;
        s.baseTrack.reset();
        s.jobTrack.reset();
        s.paceAt = 0;
        s.sessionAt = now;  // 3.0.11-beta.235: another character - its own session
        s.zenyAt = st.zeny;
        s.hit.clear();
        s.kills = s.deaths = 0;
    }
    s.baseTrack.feed(now, st.baseLevel, st.baseExp, st.baseNext);
    s.jobTrack.feed(now, st.jobLevel, st.jobExp, st.jobNext);
    if (now - s.paceAt >= 1000) {
        s.paceAt = now;
        s.basePerHour = s.baseTrack.perHour(now);
        s.jobPerHour = s.jobTrack.perHour(now);
    }
    d.baseNow = st.baseLevel > 0 ? st.baseExp : -1;
    d.baseNext = st.baseLevel > 0 ? st.baseNext : -1;
    d.jobNow = st.jobLevel > 0 ? st.jobExp : -1;
    d.jobNext = st.jobLevel > 0 ? st.jobNext : -1;
    d.basePerHour = s.basePerHour;
    d.jobPerHour = s.jobPerHour;
    d.baseSession = s.baseTrack.session();
    d.jobSession = s.jobTrack.session();
    d.baseLast = s.baseTrack.last();
    d.jobLast = s.jobTrack.last();
    // 3.0.11-beta.235: the guild and the party, the natural regen (uAthena status_calc_regen: HP 1 + VIT/5 + MaxHP/200
    // each 6 s, SP 1 + INT/6 + MaxSP/100 each 8 s, more past INT 120), the battle's numbers, this session
    const auto text = [&](uint32_t ptr, uint32_t len) -> std::string {
        if (!ptr || !len || len > 40) return "";
        char buf[41] = {};
        return readGame(ptr, buf, len) ? utf8Of(widened(std::string(buf, len), codePage)) : "";
    };
    d.guild = text(read32(kGuildName), read32(kGuildName + 4));
    {
        char party[25] = {};
        const uint32_t at = read32(kPartyName);
        d.party =
            at && readGame(at, party, 24) ? utf8Of(widened(std::string(party, strnlen(party, 24)), codePage)) : "";
        d.partyOnline = d.partyTotal = 0;
        if (!d.party.empty()) partywin::counts(d.partyOnline, d.partyTotal);
    }
    const int vit = st.statBase[2] + st.statBonus[2], intel = st.statBase[3] + st.statBonus[3];
    d.hpRegen = st.hpMost > 0 ? 1 + vit / 5 + st.hpMost / 200 : -1;
    d.spRegen = st.spMost > 0 ? 1 + intel / 6 + st.spMost / 100 + (intel >= 120 ? (intel - 120) / 2 + 4 : 0) : -1;
    d.hpEverySec = kHpEverySec;
    d.spEverySec = kSpEverySec;
    // 3.0.11-beta.238 (the owner: «когда сидишь, реген совсем другой»): sitting, and the skills' regen (uAthena
    // status_calc_regen: Increase HP Recovery lv*5 + MaxHP*lv/500, Increase SP Recovery / Spirit of the Blade lv*3 +
    // MaxSP*lv/500 each 10 s; Meditatio the natural SP +3 % a level; Spiritual Cadence sitting only)
    if (now - s.skillsAt >= 1000) {
        s.skillsAt = now;
        s.skills.clear();
        const uint32_t head = read32(kSkillList);
        uint32_t node = head ? read32(head) : 0;
        for (int n = 0; node && node != head && n < 600; ++n, node = read32(node)) {
            int32_t r[4] = {};
            if (!readGame(node + 8, r, sizeof r)) break;
            if (r[1] > 0 && r[1] < 0x10000 && r[3] > 0) s.skills[r[1]] = r[3];
        }
    }
    const auto lv = [&](int id) {
        const auto it = s.skills.find(id);
        return it == s.skills.end() ? 0 : it->second;
    };
    d.sitting = netpredictwin::sitting();
    if (d.spRegen > 0 && lv(kMeditatio) > 0) d.spRegen = d.spRegen * (100 + 3 * lv(kMeditatio)) / 100;
    d.hpSkill = lv(kHpRecovery) * 5 + lv(kHpRecovery) * st.hpMost / 500;
    d.spSkill = lv(kSpRecovery) * 3 + lv(kSpRecovery) * st.spMost / 500;
    d.spSkill += lv(kNinpou) * 3 + lv(kNinpou) * st.spMost / 500;
    d.hpSitSkill = lv(kSpiritualCadence) * 4 + lv(kSpiritualCadence) * st.hpMost / 500;
    d.spSitSkill = lv(kSpiritualCadence) * 2 + lv(kSpiritualCadence) * st.spMost / 500;
    // 3.0.11-beta.238: the last fight's cost, a while after its kill
    d.hpCost = s.hpCost;
    d.spCost = s.spCost;
    // 3.0.11-beta.239 (the owner: «в самом диалоге по опыту ничего не видно»): the last gain on the experience rows
    const expgain::Label gain = expgainwin::label();
    d.gainBase = gain.base;
    d.gainJob = gain.job;
    d.gainShown = gain.ms ? expgain::opacity(gain.ms, now, kCostMs, kCostFadeMs) : 0.0f;
    d.costShown = 0;
    if (s.costAt && now - s.costAt < kCostMs)
        d.costShown = now - s.costAt + kCostFadeMs <= kCostMs ? 1.0f : float(kCostMs - (now - s.costAt)) / kCostFadeMs;
    d.atk = st.atk;
    d.atk2 = st.atk2;
    d.def = st.def;
    d.def2 = st.def2;
    d.flee = st.flee;
    d.flee2 = st.flee2;
    d.aspd = st.aspd;
    d.sessionMinutes = s.sessionAt ? (long long)((now - s.sessionAt) / 60000) : -1;
    d.zenyGain = s.zenyAt >= 0 ? (long long)st.zeny - s.zenyAt : 0;
    d.kills = s.kills;
    d.deaths = s.deaths;
    // low HP: a short warning as it falls under a quarter
    const ammowatch::Ammo& ammo = ammowatch::read(now);  // 3.0.11-beta.114 (.125: win/ammo_watch)
    d.ammo = ammo.count;
    s.ammoArrows = ammo.arrows;
    d.broken = upkeepwatch::broken(codePage);  // 3.0.16-beta.13
    d.pet = upkeepwatch::pet();
    d.homun = upkeepwatch::homun();
    const bool low = cb::lowHp(d);
    if (low && !s.wasLow) {
        s.warnAt = now;
        s.warnUntil = now + kWarnMs;
        LOG_INFO("character: low HP - %d of %d", d.hp, d.hpMost);
    }
    s.wasLow = low;
    if (s.lastBase > 0 && (d.baseLevel > s.lastBase || d.jobLevel > s.lastJob)) {  // a new level: the gold edge
        s.levelAt = now;
        LOG_INFO("character: a new level - Base %d, Job %d%s", d.baseLevel, d.jobLevel,
                 motion::on() ? ": the block's edge flares" : "");
    }
    s.lastBase = d.baseLevel;
    s.lastJob = d.jobLevel;
    cb::Show show;
    show.warning = now < s.warnUntil;
    show.warningApart = true;  // 3.0.11-beta.46: its own picture
    int cx = 0, cy = 0;
    if (windowstack::hudCursor(cx, cy)) {
        const cb::Hit h = cb::hitTest(s.layout, float(cx) * float(k) - float(s.layout.x),
                                      float(cy) * float(k) - float(s.layout.y));
        if (h.part == cb::Part::Button) show.hoverButton = h.index;
        if (h.part == cb::Part::Exp) show.hoverExp = h.index;  // 3.0.11-beta.141: an experience row's tip
        if (h.part == cb::Part::Zone) show.hoverZone = h.index;  // 3.0.11-beta.235: a part's tip
        show.hoverPortrait = h.part == cb::Part::Portrait;     // 3.0.11-beta.141: Alt+V in its tip
        show.hoverBlock = h.part != cb::Part::None;
    }
    const int hoverId = show.hoverButton >= 0 ? 100 + show.hoverButton
                        : show.hoverExp >= 0  ? 200 + show.hoverExp
                        : show.hoverZone >= 0 ? 300 + show.hoverZone
                        : show.hoverPortrait  ? 2
                        : show.hoverBlock     ? 1
                                              : 0;
    if (hoverId != s.hoverId) {
        s.hoverId = hoverId;
        s.hoverSince = now;
    }
    show.tip = hoverId != 0 && now - s.hoverSince >= kTipMs;
    show.pressedButton = now < s.pressedUntil ? s.pressedButton : -1;
    s.show = show;
    const std::string key =
        std::to_string(int(view)) + ';' + std::to_string(int(panelLook)) + ';' + std::to_string(scale) + ';' +
        d.name + ';' + d.job + ';' + std::to_string(d.baseLevel) + ',' + std::to_string(d.jobLevel) + ';' +
        std::to_string(d.hp) + '/' + std::to_string(d.hpMost) + ',' + std::to_string(d.sp) + '/' +
        std::to_string(d.spMost) + ';' + std::to_string(int(d.baseExp * 1000)) + ',' +
        std::to_string(int(d.jobExp * 1000)) + ';' + std::to_string(d.weight) + ';' + std::to_string(d.zeny) + ';' +
        std::to_string(d.statusPoints) + ';' + std::to_string(d.ammo) + (s.ammoArrows ? "a" : "b") + ';' +
        d.broken + '|' + std::to_string(d.pet) + ',' + std::to_string(d.homun) + ';' +  // 3.0.16-beta.13
        std::to_string(d.weightNow) + '/' + std::to_string(d.weightMost) + 'o' + std::to_string(d.overweight) + ';' +
        s.portraitKey + (d.portrait ? "p" : "") + ';' +
        std::to_string(show.hoverButton) + (show.hoverBlock ? "h" : "") + (show.warning ? "w" : "") +
        (show.tip ? "t" : "") + std::to_string(show.pressedButton) + ';' +
        // 3.0.11-beta.141: the experience's numbers, its pace (once a second), the gains, the rows and the portrait
        std::to_string(d.baseNow) + '/' + std::to_string(d.baseNext) + ',' + std::to_string(d.jobNow) + '/' +
        std::to_string(d.jobNext) + ';' + std::to_string(std::llround(d.basePerHour)) + ',' +
        std::to_string(std::llround(d.jobPerHour)) + ';' + std::to_string(d.baseSession) + ',' +
        std::to_string(d.jobSession) + ',' + std::to_string(d.baseLast) + ',' + std::to_string(d.jobLast) + ';' +
        std::to_string(d.skillPoints) + 'e' + std::to_string(show.hoverExp) + (show.hoverPortrait ? "f" : "") + ';' +
        // 3.0.11-beta.235: the social line, the regen, the battle, the session, the part pointed at
        d.guild + '|' + d.party + std::to_string(d.partyOnline) + '/' + std::to_string(d.partyTotal) + ';' +
        std::to_string(d.hpRegen) + ',' + std::to_string(d.spRegen) + ';' + std::to_string(d.atk) + ',' +
        std::to_string(d.atk2) + ',' + std::to_string(d.def) + ',' + std::to_string(d.def2) + ',' +
        std::to_string(d.flee) + ',' + std::to_string(d.flee2) + ',' + std::to_string(d.aspd) + ';' +
        std::to_string(d.sessionMinutes) + ',' + std::to_string(d.zenyGain) + ',' + std::to_string(d.kills) + ',' +
        std::to_string(d.deaths) + 'z' + std::to_string(show.hoverZone) + ';' + (d.sitting ? "s" : "u") +
        std::to_string(d.hpSkill) + ',' + std::to_string(d.spSkill) + ',' + std::to_string(d.hpSitSkill) + ',' +
        std::to_string(d.spSitSkill) + ',' + std::to_string(int(d.hpCost * 1000)) + ',' +
        std::to_string(int(d.spCost * 1000)) + ',' + std::to_string(int(d.costShown * 20)) + ';' +
        std::to_string(d.gainBase) + ',' + std::to_string(d.gainJob) + ',' + std::to_string(int(d.gainShown * 20)) +
        (d.newBase ? "B" : "") + (d.newJob ? "J" : "") + '#' + std::to_string(uistyle::generation());
    s.uiShown = uiFrame(s, view, panelLook, key);  // 3.0.18-beta.17: by uaUI while [interface] uaui is on
    if (s.uiShown) {
        s.shown = true;
        block(s, game);
        return;
    }
    s.shown = true;
    block(s, game);
}

bool panelBox(int& x, int& y, int& w, int& h) {
    const State& s = state();
    if (!s.shown) return false;
    x = s.layout.x + int(s.layout.block.x);
    y = s.layout.y + int(s.layout.block.y);
    w = int(std::ceil(s.layout.block.w));
    h = int(std::ceil(s.layout.block.h));
    return true;
}

void draw(FrameRecord& record, gpu::Renderer& renderer) {
    (void)record;  // the old edition (its pictures) gone: uaUI draws it
    (void)renderer;
}

bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result) {
    // the old edition (its picture's own clicks) gone: uaUI's events take its clicks (press, changeView)
    (void)game, (void)m, (void)wp, (void)lp, (void)result;
    return false;
}

bool key(UINT m, WPARAM wp, LPARAM lp) {
    State& s = state();
    if (!s.shown || m != WM_SYSKEYDOWN || wp != 'V' || !(lp & (1 << 29))) return false;  // Alt+V (Alt down: bit 29)
    if (lp & (1 << 30)) return true;  // held down: once
    changeView(s, cb::altV(s.shownView, s.small));
    if (s.keysLogged++ < 20)
        LOG_INFO("character: Alt+V - the block %s (the game's own Basic Info key, not given the game)",
                 s.view == cb::View::Full ? "full" : s.view == cb::View::Compact ? "compact" : "folded to its icon");
    return true;
}

void beforeGameDraw() {
    State& s = state();
    if (s.look == CharacterLook::Off || !inGameWorld()) return;
    holdGameWindow(s, true);
    if (s.levelMarks) holdLevelWindows(s, true);
}

bool pressGame(int command) { return press(command); }

bool gameOpen(int command) {
    const uint32_t at = command == 0x81   ? kWindowMgr + 0x94
                        : command == 0x82 ? kWindowMgr + 0x118
                        : command == 0x7F ? kWindowMgr + 0x98
                        : command == 0x85 ? kWindowMgr + 0x11C
                                          : 0;
    return at && inGameWorld() && read32(at) != 0;
}

// 3.0.11-beta.235: this session's kills and deaths - a monster the character hit (0x008a, its skills) that died
// (0x0080 type 1), the character's own death
void packet(const packets::Event& e) {
    State& s = state();
    const uint32_t me = read32(kOwnAccount);
    if (!me) return;
    const ULONGLONG now = GetTickCount64();
    if (const auto* h = std::get_if<packets::Hit>(&e)) {
        if (h->source == me && h->target != me && h->target) {
            if (s.hit.size() > 256) s.hit.clear();
            s.hit.insert(h->target);
            if (!s.fight || now - s.lastHitAt > kFightIdleMs) {  // 3.0.11-beta.238: a fight begins - HP and SP then
                s.fight = true;
                s.fightHp = s.data.hp;
                s.fightSp = s.data.sp;
            }
            s.lastHitAt = now;
        }
    } else if (const auto* v = std::get_if<packets::Vanish>(&e)) {
        if (v->type != 1) return;
        if (v->id == me) {
            ++s.deaths;
        } else if (s.hit.erase(v->id)) {
            ++s.kills;
            // 3.0.11-beta.238: what it cost; the next one's from here
            if (s.fight && s.data.hpMost > 0 && s.data.spMost > 0) {
                s.hpCost = float(std::max(0, s.fightHp - s.data.hp)) / float(s.data.hpMost);
                s.spCost = float(std::max(0, s.fightSp - s.data.sp)) / float(s.data.spMost);
                s.costAt = now;
                s.fightHp = s.data.hp;
                s.fightSp = s.data.sp;
            }
        }
    }
}

bool expInfo(charblock::Data& d, charblock::Texts& t) {
    const State& s = state();
    if (!s.shown || s.data.baseLevel <= 0) return false;
    d = s.data;
    t = texts();
    return true;
}

}  // namespace uagfx::win::charpanel
