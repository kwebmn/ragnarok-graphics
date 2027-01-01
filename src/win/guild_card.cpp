#include "win/guild_card.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "core/guild_card.hpp"
#include "core/guild_skills.hpp"
#include "core/guild_tabs.hpp"
#include "core/hash64.hpp"
#include "core/hotbar_panel.hpp"
#include "core/layout.hpp"
#include "core/pad_carry.hpp"
#include "core/scroll_bar.hpp"
#include "core/settings/strings.hpp"
#include "core/ui_icons.hpp"
#include "core/ui_style.hpp"
#include "core/window_drag.hpp"
#include "win/uaui.hpp"
#include "uikit/guild_live.hpp"
#include "pad/win/runtime.hpp"
#include "win/chat_window.hpp"
#include "win/client_tables.hpp"
#include "win/code_page.hpp"
#include "win/game_memory.hpp"
#include "win/game_mode.hpp"
#include "win/game_wnd.hpp"
#include "win/guild_emblem.hpp"
#include "win/guild_facts.hpp"
#include "win/held_button.hpp"
#include "win/item_net.hpp"
#include "win/log.hpp"
#include "win/open_page.hpp"
#include "win/pad_carry.hpp"
#include "win/paths.hpp"
#include "win/picture_draw.hpp"
#include "win/placed_part.hpp"
#include "win/ui_field.hpp"
#include "win/words.hpp"

namespace uagfx::win::guildcardwin {
namespace {

namespace facts = uagfx::win::guildfacts;
namespace gc = uagfx::guildcard;
namespace gl = uagfx::uikit::guild;
namespace gs = uagfx::guildskills;
using gc::Part;

// uaRO.exe's: the guild's six windows, a tab each
constexpr gamewnd::Known tabWindow(int tab, uint32_t cls, uint32_t send) {
    return {gamewnd::kManager + gc::kFirstAt + 4 * uint32_t(tab), cls, send};
}
constexpr gamewnd::Known kTabWindows[gc::kWindows] = {
    tabWindow(0, 0x69A988, 0x49D980), tabWindow(1, 0x69AAC8, 0x4A1A50), tabWindow(2, 0x69AB64, 0x4A3630),
    tabWindow(3, 0x69ACA4, 0x4A5920), tabWindow(4, 0x69AD40, 0x4A6AF0), tabWindow(5, 0x69ADDC, 0x4A7580)};
constexpr const char* kGuildWindow = "guild: the game's guild window";
// The game mode's messages: a skill raised (the packet 0x0112), used (its record, a level), dragged onto the hotbar
// (its id, name, level); the notice (the guild, its subject, its body: 0x016e); a party invite to an account (0x00fc)
constexpr int kRaiseMsg = 0x4A, kUseMsg = 0x7E, kDragMsg = 0x51, kNoticeMsg = 0x83, kPartyInviteMsg = 0x41;
// 3.0.18-beta.141: the game's friend request by a name (its 24 bytes - the packet 0x0202)
constexpr uint32_t kAddFriend = 0x4CEC50;
using AddFriendFn = void(__attribute__((stdcall)) *)(const char* name24);

constexpr int kRowsANotch = 3, kIcon = 24;  // the wheel's; a skill's icon at scale 1
constexpr size_t kSearchMost = 48;
constexpr ULONGLONG kAskAgainMs = 30000, kBlinkMs = 530;

constexpr PlacedWindow::Kept kKept{"guild", layout::kGuildState, {gc::kFirstX, gc::kFirstY}, uistyle::readingScale};

gc::Texts texts() {
    using T = settings::Text;
    struct Word {
        std::string gc::Texts::*to;
        T text;
    };
    constexpr Word kWords[] = {
        {&gc::Texts::title, T::GuildTitle}, {&gc::Texts::sub, T::GuildWSub}, {&gc::Texts::none, T::GuildNone},
        {&gc::Texts::infoSub, T::GuildWInfoSub}, {&gc::Texts::expLine, T::GuildWExpLine},
        {&gc::Texts::master, T::GuildMaster}, {&gc::Texts::average, T::GuildAverage},
        {&gc::Texts::castles, T::GuildWCastles}, {&gc::Texts::yourTax, T::GuildWYourTax},
        {&gc::Texts::yourTaxValue, T::GuildWYourTaxValue}, {&gc::Texts::allies, T::GuildWAllies},
        {&gc::Texts::enemies, T::GuildWEnemies}, {&gc::Texts::notice, T::GuildTabNotice},
        {&gc::Texts::gifts, T::GuildWGifts}, {&gc::Texts::nearMaster, T::GuildWNearMaster},
        {&gc::Texts::warOnly, T::GuildWWarOnly}, {&gc::Texts::online, T::GuildWOnline},
        {&gc::Texts::offline, T::GuildWOffline}, {&gc::Texts::allMembers, T::GuildWAllMembers},
        {&gc::Texts::search, T::GuildWSearch}, {&gc::Texts::count, T::GuildWCount},
        {&gc::Texts::colName, T::GuildWColName}, {&gc::Texts::colJob, T::GuildWColJob},
        {&gc::Texts::colLevel, T::GuildWColLevel}, {&gc::Texts::colPosition, T::GuildWColPosition},
        {&gc::Texts::colGiven, T::GuildWColGiven}, {&gc::Texts::inGame, T::GuildWInGame},
        {&gc::Texts::away, T::GuildWAway}, {&gc::Texts::position, T::GuildWColPosition},
        {&gc::Texts::given, T::GuildWGiven}, {&gc::Texts::givenValue, T::GuildWGivenValue},
        {&gc::Texts::whisper, T::GuildWWhisper}, {&gc::Texts::party, T::GuildWParty},
        {&gc::Texts::friendly, T::GuildWFriend}, {&gc::Texts::positionNumber, T::GuildWPositionNumber},
        {&gc::Texts::expel, T::GuildWExpel}, {&gc::Texts::leave, T::GuildWLeave},
        {&gc::Texts::expelAsk, T::GuildWExpelAsk}, {&gc::Texts::leaveAsk, T::GuildWLeaveAsk},
        {&gc::Texts::reasonHint, T::GuildWReasonHint}, {&gc::Texts::expelDo, T::GuildWExpelDo},
        {&gc::Texts::leaveDo, T::GuildWLeaveDo}, {&gc::Texts::membersHints, T::GuildWMembersHints},
        {&gc::Texts::colRights, T::GuildWColRights}, {&gc::Texts::colTax, T::GuildWColTax},
        {&gc::Texts::colPeople, T::GuildWColPeople}, {&gc::Texts::invite, T::GuildRightInvite},
        {&gc::Texts::expelRight, T::GuildRightExpel}, {&gc::Texts::noRights, T::GuildWNoRights},
        {&gc::Texts::folded, T::GuildWFolded}, {&gc::Texts::edit, T::GuildEdit},
        {&gc::Texts::posName, T::GuildWPosName}, {&gc::Texts::taxHint, T::GuildWTaxHint},
        {&gc::Texts::masterRights, T::GuildWMasterRights}, {&gc::Texts::breakAllyAsk, T::GuildWBreakAllyAsk},
        {&gc::Texts::breakEnemyAsk, T::GuildWBreakEnemyAsk}, {&gc::Texts::breakAllyDo, T::GuildWBreakAllyDo},
        {&gc::Texts::breakEnemyDo, T::GuildWBreakEnemyDo}, {&gc::Texts::relationHint, T::GuildWRelationHint},
        {&gc::Texts::emblemWord, T::GuildWEmblem}, {&gc::Texts::emblemAsk, T::GuildWEmblemAsk},
        {&gc::Texts::emblemDo, T::GuildWEmblemDo}, {&gc::Texts::emblemNone, T::GuildWEmblemNone},
        {&gc::Texts::emblemDir, T::GuildWEmblemDir}, {&gc::Texts::emblemSize, T::GuildWEmblemSize},
        {&gc::Texts::emblemNotBmp, T::GuildWEmblemNotBmp}, {&gc::Texts::emblemBig, T::GuildWEmblemBig},
        {&gc::Texts::emblemMore, T::GuildWEmblemMore}, {&gc::Texts::peopleOn, T::GuildWPeopleOn},
        {&gc::Texts::sp, T::GuildWSp}, {&gc::Texts::levelsLabel, T::GuildWLevels},
        {&gc::Texts::youLabel, T::GuildWYou}, {&gc::Texts::youNear, T::GuildWYouNear},
        {&gc::Texts::whereLabel, T::GuildWWhere}, {&gc::Texts::coolLabel, T::GuildWCool},
        {&gc::Texts::needsLabel, T::GuildWNeeds}, {&gc::Texts::whereAura, T::GuildWWhereAura},
        {&gc::Texts::whereWar, T::GuildWWhereWar}, {&gc::Texts::coolShared, T::GuildWCoolShared},
        {&gc::Texts::ready, T::GuildWReady}, {&gc::Texts::wait, T::GuildWWait}, {&gc::Texts::use, T::GuildWUse},
        {&gc::Texts::raiseTo, T::GuildWRaiseTo}, {&gc::Texts::places, T::GuildWPlaces},
        {&gc::Texts::need, T::GuildWNeed}, {&gc::Texts::points, T::GuildSkillPoints},
        {&gc::Texts::memberFoot, T::GuildWMemberFoot}, {&gc::Texts::skillHints, T::GuildWSkillHints},
        {&gc::Texts::whoRaises, T::GuildWWhoRaises}, {&gc::Texts::whoRaisesText, T::GuildWWhoRaisesText},
        {&gc::Texts::coolRow, T::GuildWCoolRow}, {&gc::Texts::levelOf, T::GuildWLevelOf},
        {&gc::Texts::expelledHead, T::GuildTabExpelled}, {&gc::Texts::account, T::GuildWAccount},
        {&gc::Texts::reason, T::GuildWReason}, {&gc::Texts::fieldTitle, T::GuildNoticeSubject},
        {&gc::Texts::fieldBody, T::GuildNoticeBody}, {&gc::Texts::save, T::GuildNoticeSave},
        {&gc::Texts::cancel, T::MsgCancel}, {&gc::Texts::editHint, T::GuildNoticeHint},
        {&gc::Texts::counter, T::GuildWCount}, {&gc::Texts::preview, T::GuildWPreview},
        {&gc::Texts::previewNote, T::GuildWPreviewNote}, {&gc::Texts::noticeEmpty, T::GuildWNoticeEmpty},
        {&gc::Texts::padTabs, T::GuildWPadTabs}, {&gc::Texts::padPick, T::GuildWPadPick},
        {&gc::Texts::padUse, T::GuildWUse}, {&gc::Texts::padRaise, T::GuildWPadRaise},
        {&gc::Texts::padAssign, T::GuildWPadAssign}, {&gc::Texts::padClose, T::PlateClose},
        {&gc::Texts::padActions, T::GuildWWhisper}, {&gc::Texts::noGuild, T::GuildWNoGuild},
        {&gc::Texts::noGuildSub, T::GuildWNoGuildSub}, {&gc::Texts::join, T::GuildWJoin},
        {&gc::Texts::joinText, T::GuildWJoinText}, {&gc::Texts::make, T::GuildWMake},
        {&gc::Texts::makeText, T::GuildWMakeText}};
    constexpr T kTabs[] = {T::GuildInfo,      T::GuildMembers,     T::GuildTabPositions,
                           T::GuildTabSkills, T::GuildTabExpelled, T::GuildTabNotice};
    constexpr T kGroups[] = {T::GuildWGroupCastle, T::GuildWGroupGrowth, T::GuildWGroupAuras, T::GuildWGroupWar};
    constexpr T kKinds[] = {T::GuildWPassive, T::GuildWAura, T::GuildWActive};
    gc::Texts t;
    t.hotkey = "Alt+G";
    for (const Word& w : kWords) t.*w.to = say(w.text);
    for (size_t i = 0; i < std::size(kTabs); ++i) t.tabs[i] = say(kTabs[i]);
    for (size_t i = 0; i < std::size(kGroups); ++i) t.groups[i] = say(kGroups[i]);
    for (size_t i = 0; i < std::size(kKinds); ++i) t.kinds[i] = say(kKinds[i]);
    t.groupsMore[2] = say(T::GuildWGroupAurasMore), t.groupsMore[3] = say(T::GuildWGroupWarMore);
    for (int i = 0; i < int(std::size(t.lines)); ++i) {
        t.lines[i] = say(T(int(T::GuildWLine0) + i));
        t.about[i] = say(T(int(T::GuildWAbout0) + i));
    }
    return t;
}

struct Window final : PlacedPart<gl::Model, gc::Layout, gl::rml, gl::bind, gl::refit> {
    Window() : PlacedPart(winstack::Win::Guild, kKept) {}

    void frame(HWND wnd, bool now, unsigned page, double pixels, int w, int h) {
        if (std::exchange(codePage_, page) != page) worded();
        turn(now, "guild: [interface] guild");
        const bool world = inGameWorld();
        int tab = 0;
        const uint32_t window = world ? tabOpen(&tab) : 0;
        if (!world || !on || window || facts::id()) noGuild_ = false;
        if (world) game_.hold(window, on && window, kGuildWindow);
        const bool up = open(on && (window || noGuild_), wnd, pixels, w, h);
        giveUpLost(press_), giveUpLost(bar_);
        if (!up) return closed();
        scale = gc::fitScale(targetW, targetH, scale);  // 3.0.23-beta.15: its bottom and its corner on the screen
        if (fresh) show.ask = gc::Ask::None, show.picking = false, dropEmblems();
        turnedTo(gc::Tab(tab));
        if (window) askRights();
        read();
        look();
        give(Key64()
                 .all(gc::keyOf(info_), gc::keyOf(members_), gs::keyOf(rows_), gc::keyOf(show), points_, heard_)
                 .all(emblem_.stamp(), show.emblems ? folder_.stamp() : 0, noGuild_)
                 .value(),
             [this](gl::Model& m) { filled(m); });
        if (fresh) LOG_INFO("guild: the game's guild window - ours shows it");
    }

    void closed() {
        if (press_.dragging) windrag::clear();
        press_ = bar_ = {};
        show.typing = false;
        hide();
    }

    // Just before the game draws its windows
    void hideGames() {
        game_.hold(tabOpen(), true, kGuildWindow);
        // 3.0.27-beta.2 (two players' reports: the game's own «Інформація» during a map's «Please wait»): at every
        // map's start the game makes its guild window and deletes it at once (FUN_00559030) - out of the manager's
        // place, still in its list until the next frame, drawn with the loading screen
        gamewnd::each([this](uint32_t w) {
            if (!read32(w + gamewnd::kShown)) return false;
            for (const gamewnd::Known& its : kTabWindows)
                if (its.is(w) && its.now() != w && write32(w + gamewnd::kShown, 0) && deletedTold_++ < 5)
                    LOG_INFO("guild: the game's guild window %d being deleted (a map's start) hidden",
                             int(&its - kTabWindows));
            return false;
        });
    }

    // ---- what it shows ----

    // The guild's tab open now (its window), 0 none; `tab` its number
    static uint32_t tabOpen(int* tab = nullptr) {
        for (int i = 0; i < gc::kWindows; ++i)
            if (const uint32_t w = kTabWindows[i].now()) {
                if (tab) *tab = i;
                return w;
            }
        return 0;
    }

    void turnedTo(gc::Tab tab) {  // another tab: what was typed on the last one is let go
        show.rights = facts::rights();
        if (std::exchange(show.tab, tab) != tab) {
            show.typing = show.editing = false;
            show.pos = {};
            dropEmblems();
        }
        if (!master()) dropEmblems();
    }

    bool master() const { return gc::isMaster(show.rights); }

    void dropEmblems() {
        show.emblems = false;
        if (show.ask == gc::Ask::Emblem) show.ask = gc::Ask::None;
    }

    // 3.0.27-beta.2 (TestHD 15.12: «без прав · 0 %» and «Ваш податок 0 %» until «Посади» was opened): the positions'
    // rights and tax asked for as it shows - the game asks for them on «Посади» alone
    void askRights() {
        const ULONGLONG now = GetTickCount64();
        if (server_.rightsSeen || (askedAt_ && now - askedAt_ < kAskAgainMs)) return;
        askedAt_ = now;
        LOG_INFO("guild: the positions' rights and tax asked for (0x014f, kind 2) - %s",
                 itemnet::sendOwn(guildtabs::rightsAsk()) ? "sent" : "no session");
    }

    void read() {
        info_ = facts::info(codePage_), members_ = facts::members(codePage_);
        info_.members = int(members_.size());
        points_ = facts::points();
        show.coolMs = gs::coolLeft(usedAt_, GetTickCount64());
        std::vector<gs::Sent> sent;
        for (const facts::Skill& k : facts::skills()) sent.push_back({k.id, k.level, k.inf, k.sp, k.up});
        if (sent.empty())  // the game's list not made yet: what the server's packet said
            for (const guildtabs::Skill& k : server_.skills) sent.push_back({k.id, k.lv, k.inf, k.sp, k.up});
        rows_ = gs::rows(sent, points_, master(), show.coolMs);
        show.me = utf8(readOwnName());
        emblem_.read(facts::id(), facts::emblem(), scale);
        if (show.emblems && show.ask != gc::Ask::Emblem) folder_.read(scale);  // ... asked of one: it stays
        // 3.0.27-beta.4: the one asked about gone meanwhile (expelled by another, the alliance ended) - not asked
        if (show.ask != gc::Ask::None && !gc::askOf(info_, members_, words_, show, {}, folder_.files).shown)
            show.ask = gc::Ask::None;
    }

    void look() {
        const uapad::runtime::Look pad = uapad::runtime::navLook();
        show.pad = pad.shown, show.sony = pad.sony;
        show.caret = busy() && GetTickCount64() / kBlinkMs % 2 == 0;
        float x = 0, y = 0;  // under the controller its own place is lit alone
        show.hover = press_.dragging                 ? gc::Hit{Part::Skill, press_.index}
                     : bar_.index >= 0               ? gc::Hit{Part::MembersBar, -1}
                     : !pad.shown && pointed(x, y) ? panel::hitAt(layout, x, y, gc::kGround)
                                                     : gc::Hit{};
    }

    std::string utf8(const std::string& game) const { return utf8Of(widened(game, codePage_)); }
    // ... and a field's words as the game keeps them, `most` bytes of its letters: the server's room
    std::string game(const std::string& words, size_t most = std::string::npos) const {
        return narrowed(utf8Wide(words), codePage_).substr(0, most);
    }

    void worded() {  // what the server sent in UTF-8, for the views
        words_ = server_;
        for (guildtabs::Position& p : words_.positions) p.name = utf8(p.name);
        for (guildtabs::Expelled& e : words_.expelled)
            e.name = utf8(e.name), e.account = utf8(e.account), e.reason = utf8(e.reason);
        for (guildtabs::Alliance& a : words_.alliances) a.name = utf8(a.name);
        for (guildtabs::Member& m : words_.members) m.name = utf8(m.name);
        words_.subject = utf8(words_.subject), words_.body = utf8(words_.body);
        ++heard_;
    }

    void filled(gl::Model& m) {
        const gc::Texts t = texts();
        const auto lit = [this](Part part, int index = -1) { return show.hover == gc::Hit{part, index}; };
        const auto number = [](auto n) { return std::to_string(n); };
        gl::Frame f;
        f.scale = scale;
        f.hotkey = t.hotkey;
        f.tab = show.tab;
        f.typing = show.typing, f.caret = show.caret, f.all = show.all;
        f.closeHot = lit(Part::Close), f.searchHot = lit(Part::Search), f.allHot = lit(Part::AllMembers);
        f.name = t.title;
        if (noGuild_) {  // 3.0.22-beta.27
            f.noGuild = true;
            f.ngHead = t.noGuild, f.ngSub = t.noGuildSub;
            f.ngJoin = t.join, f.ngJoinText = t.joinText, f.ngMake = t.make, f.ngMakeText = t.makeText;
        } else {
            const auto online = std::count_if(members_.begin(), members_.end(), [](auto& x) { return x.online; });
            if (!info_.name.empty()) f.name = info_.name;
            f.sub = gc::fmt(t.sub, {number(info_.level), number(online), number(members_.size())});
        }
        for (int i = 0; i < gc::kTabs; ++i) {
            const bool may = gc::allowed(i, show.rights), now = i == int(show.tab);
            f.tabs.push_back({t.tabs[i], i == int(gc::Tab::Members) ? number(members_.size()) : "",
                              i == int(gc::Tab::Skills) && master() && points_ > 0 ? number(points_) : "", now,
                              may && !now && lit(Part::Tab, i), !may});
        }
        f.skills = gc::skillsView(rows_, show, t, master());
        f.info = gc::infoView(info_, members_, words_, rows_, show, t, folder_.files);
        for (gc::EmblemV& e : f.info.emblems)
            if (e.id >= 0 && size_t(e.id) < folder_.shown.size()) {
                const panel::Picture& p = folder_.shown[size_t(e.id)].picture;
                e.picture = live.icon(&p), e.side = float(p.width);
            }
        f.members = gc::membersView(info_, members_, words_, show, t, master());
        f.positions = gc::positionsView(words_, show, t, game(show.pos.name).size());
        f.expelled = gc::expelledView(words_, show, t);
        f.notice = gc::noticeView(words_, show, t, game(show.editing ? show.subject : words_.subject).size(),
                                  game(show.editing ? show.body : words_.body).size());
        f.foot = gc::footOf(show, t, points_, master(), canWrite());
        f.ask = gc::askOf(info_, members_, words_, show, t, folder_.files);
        gl::fill(
            m, f,
            [this](const std::string& aegis, int side, float& w) {
                const panel::Picture* p = clienttables::icon(aegis, side, std::max(2.0f, side / 6.0f));
                w = p ? float(p->width) : 0;
                return p ? live.icon(p) : std::string();
            },
            [this](int side) {
                const panel::Picture& p = side > emblem_.head().width ? emblem_.large() : emblem_.head();
                return !noGuild_ && p.width > 0 ? live.icon(&p) : std::string();
            },
            live.pictures(show.sony).badge, [this](int act, int side) { return actPicture(act, side); });
    }

    // 3.0.27-beta.3 (the owner 15.12: «стиль кнопок как у чата»): a member's action's picture, as the chat's buttons'
    // - white on the blue ones («Написати», «Запросити в групу»), the words' ink of its look on the grey pills
    std::string actPicture(int act, int side) {
        using uiicons::Icon;
        constexpr Icon kIcons[gc::kActs] = {Icon::Talk, Icon::Friends, Icon::PersonAdd, Icon::Edit, Icon::Blocked};
        if (act < 0 || act >= gc::kActs) return {};
        const bool blue = act == int(gc::Act::Whisper) || act == int(gc::Act::Party);
        const uint32_t ink = blue ? 0xFFFFFFu : uaui::themed(0xECEFF5, uitheme::groupOf(name()));
        const std::string key = "act" + std::to_string(act) + ':' + std::to_string(side) + ':' + std::to_string(ink);
        return live.made(key, side, side, [&](panel::Picture& p) {
            uiicons::draw(p, kIcons[act], 0, 0, float(side), ink, 0.95f, 2.2f);
        });
    }

    const panel::Picture* skillIcon(int id) const {
        const gs::Def* d = gs::def(id);
        const int side = std::max(8, int(std::lround(kIcon * scale)));
        return d ? clienttables::icon(hotbar::lowered(d->aegis), side, 4 * scale) : nullptr;
    }
    const panel::Picture* carried() override { return press_.dragging ? skillIcon(press_.index) : nullptr; }

    // ---- what is done with it ----

    void toTab(int tab) {  // 3.0.11-beta.210: the game's own (the message 0x45; it checks the rights too)
        int now = -1;
        const uint32_t window = tabOpen(&now);
        if (!window || tab == now || !gc::allowed(tab, facts::rights())) return;
        if (tell()) LOG_INFO("guild: the game's tab %d", tab);
        gamewnd::tell(window, gc::kTabMsg, tab);
    }

    void shut() {
        if (std::exchange(noGuild_, false)) return;
        const uint32_t window = tabOpen();
        if (!window) return;
        if (tell()) LOG_INFO("guild: closed (the open tab's 0x87)");
        gamewnd::press(window, gamewnd::kClose);
    }

    // Esc, the controller's B: what lies open first, the window itself last
    void back() {
        if (show.ask != gc::Ask::None || show.picking) show.ask = gc::Ask::None, show.picking = false;
        else if (show.emblems) show.emblems = false;
        else if (show.typing) show.typing = false;
        else if (show.pos.id >= 0) show.pos = {};
        else if (show.editing) show.editing = false;
        else shut();
    }

    const gs::Row* rowOf(int id) const {
        for (const gs::Row& r : rows_)
            if (r.id == id) return &r;
        return nullptr;
    }
    // ... as the game keeps it at this very moment: its own messages take the record, and the name, by where they are
    static facts::Skill recordOf(int id) {
        for (const facts::Skill& k : facts::skills())
            if (k.id == id) return k;
        return {};
    }

    void raise(int id, const char* by) {
        const gs::Row* r = rowOf(id);
        if (!r || !r->plus) return;
        const bool sent = gamemode::tell(kRaiseMsg, id);
        if (tell())
            LOG_INFO("guild: %s its skill %d +1 (level %d) %s", by, id, r->level,
                     sent ? "asked (0x4A, the packet 0x0112)" : "not asked");
    }

    void use(int id, const char* by) {
        const gs::Row* r = rowOf(id);
        if (!r || !r->usable) return;
        const facts::Skill k = recordOf(id);
        const bool ready = r->coolMs <= 0, sent = ready && k.record && gamemode::tell(kUseMsg, int(k.record), k.level);
        if (tell())
            LOG_INFO("guild: %s uses its skill %d at level %d - %s", by, id, r->level,
                     sent    ? "as the game's own window (0x7E)"
                     : ready ? "not sent (not in the game's list)"
                             : ("not now: the four wait " + gs::clock(r->coolMs)).c_str());
    }

    void drop(int id) {  // dragged out and let go: the game's own drop
        const gs::Row* r = rowOf(id);
        const facts::Skill k = r && r->usable ? recordOf(id) : facts::Skill{};
        const bool let = k.name && gamemode::dropAtCursor(kDragMsg, id, int(k.name), k.level);
        if (tell())
            LOG_INFO("guild: its skill %d dragged off - %s", id,
                     let      ? "let go through the game's own drop"
                     : k.name ? "not dropped (no world, or no cursor)"
                              : "not dropped (not one to use)");
    }

    // The pad's X: the chosen war skill carried to the hotbar (win/pad_carry, «##AEGIS» as «Навички»'s)
    void carry() {
        const gs::Row* r = rowOf(show.skill);
        const gs::Def* d = gs::def(show.skill);
        if (!r || !r->usable || !d) return;
        uagfx::padcarry::Thing t;
        t.from = uagfx::padcarry::From::Skill;
        t.value = std::string("##") + d->aegis;
        t.level = r->level;
        const panel::Box at = panel::spotOf(layout, gc::Hit{Part::Skill, r->id});
        padcarrywin::begin(t, float(layout.x) + at.x + 20 * scale, float(layout.y) + at.y + at.h / 2,
                           skillIcon(r->id), d->name);
        LOG_INFO("guild: the controller's X - %s at level %d taken up", d->aegis, r->level);
    }

    std::vector<size_t> order() const { return gc::memberOrder(members_, words_, show); }
    const gc::Member* chosen() const {
        const std::vector<size_t> rows = order();
        for (const size_t i : rows)
            if (show.member && members_[i].character == show.member) return &members_[i];
        return rows.empty() ? nullptr : &members_[rows.front()];
    }

    bool canWrite() const {  // ... its card's «Написати» is there: in the game, and someone else
        const gc::Member* m = chosen();
        return m && m->online && m->name != show.me;
    }

    // 3.0.22-beta.26: what a member's card does (core guildcard doesFor)
    void act(int a) {
        const gc::Member* m = chosen();
        if (!m || m->name.empty() || a < 0 || a >= gc::kActs) return;
        switch (gc::doesFor(gc::Act(a))) {
            case gc::Does::Whisper:
                LOG_INFO("guild: «Написати» %s - %s", m->name.c_str(),
                         chatwin::whisperTo(m->name) ? "the chat's whisper line" : "no chat line");
                return;
            case gc::Does::PartyInvite: {  // 3.0.22-beta.27: to one in the game, by the account
                const bool sent = m->online && m->account && gamemode::tell(kPartyInviteMsg, int(m->account));
                LOG_INFO("guild: «Запросити в групу» %s - %s", m->name.c_str(),
                         sent        ? "the game mode's 0x41 (the packet 0x00fc)"
                         : m->online ? "no game mode"
                                     : "not in the game");
                return;
            }
            case gc::Does::FriendRequest: {
                char its[24] = {};
                const std::string name = game(m->name);
                if (name.empty() || name.size() >= sizeof its) return;
                std::memcpy(its, name.data(), name.size());
                reinterpret_cast<AddFriendFn>(uintptr_t(kAddFriend))(its);
                LOG_INFO("guild: «У друзі» %s (the game's 0x0202)", m->name.c_str());
                return;
            }
            case gc::Does::AskExpel: return ask(gc::Ask::Expel, m->character);
            case gc::Does::AskLeave: return ask(gc::Ask::Leave, m->character);
            case gc::Does::Nothing: return;
        }
    }

    // 3.0.27-beta.4 (the owner 15.12: «делай на своих пакетах, чтобы не зависить от старого интерфейса»): the guild's
    // changes by our own packets (core guildtabs, laid out as uAthena's clif.c reads them) - the server checks the
    // rights and tells the whole guild (0x0156, 0x015a, 0x015c, 0x0174): our list and the game's follow its answer.
    // What cannot be taken back is asked at the window's foot first. `who`: a member's character, a guild, a file
    void ask(gc::Ask what, uint32_t who) {
        constexpr const char* kWhat[] = {"", "a member's expelling", "the leaving", "an alliance's end",
                                         "an enmity's end", "the emblem's change"};
        show.ask = what, show.asked = who;
        show.reason.clear();
        show.picking = show.typing = false;
        LOG_INFO("guild: %s asked at the window's foot", kWhat[int(what)]);
    }

    void answer() {  // «yes»
        const gc::Ask what = std::exchange(show.ask, gc::Ask::None);
        const uint32_t who = show.asked;
        switch (what) {
            case gc::Ask::Emblem: {  // 0x0153 from the folder's picture
                show.emblems = false;
                const gc::EmblemFile e = who < folder_.files.size() ? folder_.files[who] : gc::EmblemFile{};
                const bool sent = master() && e.fits() &&
                                  itemnet::sendOwn(guildtabs::emblemSet(folder_.shown[who].bytes));
                LOG_INFO("guild: the emblem «emblem\\%s» (%zu packed bytes) - %s", e.name.c_str(), e.packed,
                         sent ? "0x0153 sent" : "not sent");
                return;
            }
            case gc::Ask::Ally:
            case gc::Ask::Enemy: {
                const bool enemy = what == gc::Ask::Enemy;
                const bool sent = master() && itemnet::sendOwn(guildtabs::relationEnd(int(who), enemy));
                LOG_INFO("guild: %s ended - %s", enemy ? "an enmity" : "an alliance",
                         sent ? "0x0183 sent" : "not sent");
                return;
            }
            case gc::Ask::Expel:
            case gc::Ask::Leave: return partWith(who, what == gc::Ask::Expel);
            case gc::Ask::None: return;
        }
    }

    void partWith(uint32_t character, bool expelled) {
        const uint32_t guild = facts::id();
        const std::string reason = game(show.reason, guildtabs::kReasonMost);
        show.reason.clear();
        for (const gc::Member& m : members_) {
            if (m.character != character || !m.account || !m.character || !guild) continue;
            const bool own = m.name == show.me && m.account == facts::ownAccount();
            const auto bytes = expelled ? guildtabs::expel(guild, m.account, m.character, reason)
                                        : guildtabs::leave(guild, m.account, m.character, reason);
            const bool sent = (expelled || own) && itemnet::sendOwn(bytes);
            LOG_INFO("guild: %s - %s", expelled ? "a member's expelling" : "the leaving",
                     !sent      ? "not sent"
                     : expelled ? "0x015b sent"
                                : "0x0159 sent");
            return;
        }
    }

    void setPosition(int position) {  // the master's: the chosen member's (never their own - the core offers none)
        show.picking = false;
        const gc::Member* m = chosen();
        if (!m || !m->account || !m->character || position <= 0 || !master()) return;
        const bool sent = itemnet::sendOwn(guildtabs::positionSet(m->account, m->character, position));
        LOG_INFO("guild: a member's position %d - %s", position, sent ? "0x0155 sent" : "no connection");
    }

    void startPosition() {  // «Змінити» on «Посади», once the rights came
        if (!words_.rightsSeen) return;
        const int id = gc::chosenPosition(words_, show);
        for (const guildtabs::Position& p : words_.positions) {
            if (p.id != id) continue;
            show.ask = gc::Ask::None;
            show.pos = {p.id, p.name, p.invite, p.expel, std::clamp(p.tax, 0, gc::kTaxMost), 0};
            show.position = p.id;
            LOG_INFO("guild: position %d edited on the card", p.id);
        }
    }

    void savePosition() {  // the master's own position keeps the rights it has
        gc::PositionEdit e = std::exchange(show.pos, {});
        if (e.id < 0 || !master() || !words_.rightsSeen) return;
        for (const guildtabs::Position& p : words_.positions)
            if (e.id == 0 && p.id == 0) e.invite = p.invite, e.expel = p.expel;
        const bool sent = itemnet::sendOwn(
            guildtabs::positionInfo(e.id, e.invite, e.expel, e.tax, game(e.name, guildtabs::kNameMost)));
        LOG_INFO("guild: position %d's name, rights and tax %d %% - %s", e.id, e.tax,
                 sent ? "0x0161 sent" : "not sent");
    }

    void startNotice() {
        show.ask = gc::Ask::None;
        show.editing = true, show.field = 0;
        show.subject = words_.subject, show.body = words_.body;
        LOG_INFO("guild: the notice edited on the card");
    }

    void saveNotice() {
        show.editing = false;
        const uint32_t guild = facts::id();
        const std::string subject = game(show.subject, gc::kSubjectMost), body = game(show.body, gc::kBodyMost);
        const auto at = [](const std::string& words) { return int(reinterpret_cast<uintptr_t>(words.c_str())); };
        const bool sent = guild && gamemode::tell(kNoticeMsg, int(guild), at(subject), at(body));
        LOG_INFO("guild: the notice saved - %zu + %zu bytes %s", subject.size(), body.size(),
                 sent ? "sent (0x83, the packet 0x016e)" : "not sent (no game mode or guild)");
    }

    // ---- its lists ----

    // The open tab's long one: its rows, and how many of them are seen; {0, 0} it has none
    std::pair<int, int> list() const {
        if (show.tab == gc::Tab::Members) return {int(order().size()), gc::kMemberRows};
        if (show.tab == gc::Tab::Expelled) return {int(words_.expelled.size()), gc::kExpelledRows};
        if (show.tab == gc::Tab::Info && show.emblems) return {int(folder_.files.size()), gc::kEmblemRows};
        return {};
    }
    int& first() { return show.first[int(show.tab)]; }

    void wheel(int by) {
        const auto [rows, seen] = list();
        first() = std::clamp(first() + by, 0, std::max(0, rows - seen));
    }

    void scrolled(float y) {  // the bar's thumb to the pointer, till the button comes up
        const panel::Box track = panel::spotOf(layout, gc::Hit{Part::MembersBar, -1});
        const auto [rows, seen] = list();
        if (track.h <= 0) return;
        const float at = (y - float(layout.y) - track.y) / track.h;
        first() = int(std::lround(scrollbar::brought(at, float(seen), float(rows))));
    }

    void step(int by) {  // the controller's: the chosen row, and its list after it
        const auto moved = [by](int from, size_t rows) {
            return size_t(std::clamp(from + by, 0, std::max(0, int(rows) - 1)));
        };
        size_t at = 0;
        if (show.tab == gc::Tab::Skills) {
            const std::vector<gs::Def>& all = gs::table();
            show.skill = all[moved(std::max(0, gs::indexOf(show.skill)), all.size())].id;
            return;
        }
        if (show.tab == gc::Tab::Positions) {
            const std::vector<gc::PositionRowV> all = gc::positionsView(words_, show, texts()).rows;
            for (size_t i = 0; i < all.size(); ++i)
                if (all[i].focus) at = i;
            if (!all.empty()) choosePosition(all[moved(int(at), all.size())].id);
            return;
        }
        if (show.tab == gc::Tab::Members) {
            const std::vector<size_t> all = order();
            for (size_t i = 0; i < all.size(); ++i)
                if (members_[all[i]].character == show.member) at = i;
            if (all.empty()) return;
            at = moved(int(at), all.size());
            show.member = members_[all[at]].character;
        } else if (show.tab == gc::Tab::Expelled) {
            at = moved(show.expelled, words_.expelled.size());
            show.expelled = int(at);
        } else {
            return;
        }
        first() = std::clamp(first(), std::max(0, int(at) + 1 - list().second), int(at));
    }

    void choosePosition(int id) {  // another: its editor let go
        if (show.pos.id >= 0 && show.pos.id != id) show.pos = {};
        show.position = id;
    }

    // ---- the mouse ----

    bool mouse(HWND wnd, UINT m, WPARAM wp, LPARAM lp, LRESULT& result) {
        float x = 0, y = 0;
        if (!at(wnd, m, lp, x, y)) return false;
        if (dragged(m, x, y)) return result = 0, true;
        const bool moved = m == WM_MOUSEMOVE, left = m == WM_LBUTTONDOWN || m == WM_LBUTTONDBLCLK;
        if (press_.index >= 0 && moved) return carrying(x, y);
        if (press_.index >= 0 && m == WM_LBUTTONUP) return released(x, y), result = 0, true;
        if (bar_.index >= 0 && (moved || m == WM_LBUTTONUP)) {
            scrolled(y);
            if (!moved) bar_ = {};
            return result = 0, true;
        }
        const gc::Hit hit = panel::hitAt(layout, x - float(layout.x), y - float(layout.y), gc::kGround);
        if (hit.part == Part::None) {  // the world's, or another window's: nothing is searched any longer
            if (left) show.typing = false;
            return false;
        }
        if (moved) return false;
        if (m == WM_MOUSEWHEEL) wheel(GET_WHEEL_DELTA_WPARAM(wp) > 0 ? -kRowsANotch : kRowsANotch);
        if (left) press(hit, m == WM_LBUTTONDBLCLK, x, y);
        return result = 0, true;
    }

    void press(const gc::Hit& hit, bool second, float x, float y) {
        show.all = false;
        if (hit.part != Part::Search) show.typing = false;
        if (hit.part != Part::PickBox && hit.part != Part::Pick) show.picking = false;
        switch (hit.part) {
            case Part::Title:
            case Part::Body: return second ? void() : grab(x, y);  // 3.0.18-beta.92: moved by any empty place of it
            case Part::Close: return shut();
            case Part::Tab: return toTab(hit.index);
            case Part::AllMembers: return toTab(int(gc::Tab::Members));
            case Part::Skill: {
                const bool twice = second && show.skill == hit.index;  // the first press was on it too
                show.skill = hit.index;
                const gs::Row* r = rowOf(hit.index);
                if (twice) return use(hit.index, "a double click");
                if (r && r->usable) windrag::pressed(press_, hit.index, x, y);
                return;
            }
            case Part::Plus: return raise(hit.index, "its «+»");
            case Part::Raise: return raise(show.skill, "«Підняти»");
            case Part::Use: return use(show.skill, "«Використати»");
            case Part::Member: show.member = uint32_t(hit.index); return;
            case Part::Head: {
                using gc::Sort;
                constexpr Sort kSorts[] = {Sort::Online, Sort::Online, Sort::Level, Sort::Position, Sort::Given};
                if (size_t(hit.index) < std::size(kSorts)) show.sort = kSorts[hit.index];
                show.first[int(gc::Tab::Members)] = 0;
                return;
            }
            case Part::MembersBar: windrag::pressed(bar_, 0, x, y); return scrolled(y);
            case Part::Search: show.ask = gc::Ask::None, show.typing = true; return;  // the letters are its now
            case Part::Action: return act(hit.index);
            case Part::PickBox: show.picking = !show.picking; return;
            case Part::Pick: return setPosition(hit.index);
            case Part::Position: return choosePosition(hit.index);
            case Part::Unfold: show.unfolded = true; return;
            case Part::Expelled: show.expelled = hit.index + show.first[int(gc::Tab::Expelled)]; return;
            case Part::Edit:
                if (master() && show.tab == gc::Tab::Positions) startPosition();
                if (master() && show.tab == gc::Tab::Notice && !show.editing) startNotice();
                return;
            case Part::Field: (show.pos.id >= 0 ? show.pos.field : show.field) = hit.index; return;
            case Part::Toggle:  // the master's own position keeps its rights (core guildcard rightsFixed)
                if (show.pos.id > 0 && hit.index == 0) show.pos.invite = !show.pos.invite;
                if (show.pos.id > 0 && hit.index == 1) show.pos.expel = !show.pos.expel;
                return;
            case Part::Step:
                if (show.pos.id >= 0) show.pos.tax = gc::taxBy(show.pos.tax, hit.index == 0 ? -1 : 1);
                return;
            case Part::Save: return show.pos.id >= 0 ? savePosition() : show.editing ? saveNotice() : void();
            case Part::Cancel: show.pos = {}, show.editing = false; return;
            case Part::Ally:
            case Part::Enemy:
                if (master() && hit.index > 0)
                    ask(hit.part == Part::Enemy ? gc::Ask::Enemy : gc::Ask::Ally, uint32_t(hit.index));
                return;
            case Part::Emblem:  // 3.0.27-beta.4: the master's list of the game's emblem folder
                if (show.emblems || !master()) return dropEmblems();
                show.emblems = true, show.first[int(gc::Tab::Info)] = 0;
                return folder_.look();
            case Part::EmblemFile:
                if (size_t(hit.index) < folder_.files.size() && folder_.files[size_t(hit.index)].fits())
                    ask(gc::Ask::Emblem, uint32_t(hit.index));
                return;
            case Part::EmblemDir: {  // made when missing, shown in Explorer
                const bool opened = makeFolders(emblemFolder()) && openPage(widened(emblemFolder(), CP_ACP));
                LOG_INFO("guild: the emblem folder %s", opened ? "opened" : "not opened");
                return;
            }
            case Part::AskYes: return answer();
            case Part::AskNo: show.ask = gc::Ask::None; return;
            case Part::AskField:
            case Part::None: return;
        }
    }

    bool carrying(float x, float y) {
        const bool already = press_.dragging;
        if (!windrag::moved(press_, x, y, scale)) return false;
        if (!already) windrag::set({windrag::Kind::Skill, press_.index, 0, 0});
        return true;
    }

    void released(float x, float y) {
        const int id = windrag::released(press_);
        if (id < 0) return;  // a click: it is chosen already
        windrag::clear();
        if (!onGlass(x, y)) drop(id);
    }

    // ---- the keys ----

    bool busy() const {  // what is typed is its own
        return show.ask != gc::Ask::None || show.typing || show.pos.id >= 0 || show.editing;
    }

    // The field typed into and its room, in bytes of the game's letters; none: a question without one, the tax
    std::pair<std::string*, size_t> typed() {
        if (show.ask == gc::Ask::Expel || show.ask == gc::Ask::Leave) return {&show.reason, guildtabs::kReasonMost};
        if (show.ask != gc::Ask::None) return {};
        if (show.typing) return {&show.search, kSearchMost};
        if (show.pos.id >= 0) return {taxTyped() ? nullptr : &show.pos.name, guildtabs::kNameMost};
        return show.field ? std::pair{&show.body, gc::kBodyMost} : std::pair{&show.subject, gc::kSubjectMost};
    }
    bool taxTyped() const { return show.pos.id >= 0 && show.pos.field == 1; }

    bool key(UINT m, WPARAM wp) {
        if (!busy()) {  // 3.0.22-beta.26: Ctrl+F - «Учасники»'s search
            const bool find = m == WM_KEYDOWN && wp == 'F' && GetKeyState(VK_CONTROL) < 0;
            if (find && show.tab == gc::Tab::Members) show.typing = true, show.all = false;
            return show.typing;
        }
        if (m == WM_KEYDOWN && GetKeyState(VK_MENU) >= 0) {
            if (wp == VK_ESCAPE) return back(), true;
            if (wp == VK_RETURN) return done(), true;
            if (wp == VK_TAB) return nextField(), true;
        }
        const auto [words, most] = typed();
        textfield::Field field{words ? *words : std::string(), show.all};
        uifield::Result result = uifield::Result::None;
        const bool taken = uifield::key(field, m, wp, 3 * most, result);  // 3 of UTF-8 a letter of the game's, or less
        while (game(field.text).size() > most) textfield::backspace(field);
        if (words) *words = field.text, show.all = field.all;
        if (show.typing && result == uifield::Result::Changed) show.first[int(gc::Tab::Members)] = 0;
        if (taken && show.ask == gc::Ask::None && !show.typing && taxTyped()) typeTax(m, wp);
        return taken;
    }

    void typeTax(UINT m, WPARAM wp) {  // 0-50
        int& tax = show.pos.tax;
        if (m == WM_KEYDOWN && wp == VK_BACK) tax /= 10;
        if (m == WM_KEYDOWN && wp == VK_DELETE) tax = 0;
        if (m == WM_CHAR && wp >= '0' && wp <= '9') tax = gc::taxTyped(tax, int(wp - '0'));
    }

    void done() {  // Enter
        if (show.ask != gc::Ask::None) return answer();
        if (show.typing) return void(show.typing = false);
        if (show.pos.id >= 0) return savePosition();
        if (show.editing) saveNotice();
    }

    void nextField() {  // Tab
        show.all = false;
        if (show.ask != gc::Ask::None || show.typing) return;
        int& field = show.pos.id >= 0 ? show.pos.field : show.field;
        field = 1 - field;
    }

    // 3.0.22-beta.27: the game's key handler opens its guild window only with a guild id
    bool altG(WPARAM wp, LPARAM lp) {
        if (wp != 'G' || !(lp & (1 << 29)) || !on || !inGameWorld() || facts::id()) return false;
        if (lp & (1 << 30)) return true;  // held down: once
        noGuild_ = !noGuild_;
        LOG_INFO("guild: Alt+G with no guild - how to join one %s", noGuild_ ? "shown" : "closed");
        return true;
    }

    // ---- the controller ----

    void pad(PadCommand c) {
        if (c == PadCommand::Close) return back();
        if (noGuild_) return;
        show.picking = false;
        const bool skills = show.tab == gc::Tab::Skills;
        switch (c) {
            case PadCommand::Up: return step(-1);
            case PadCommand::Down: return step(1);
            case PadCommand::TabBack: return nextTab(gc::kTabs - 1);
            case PadCommand::TabOn: return nextTab(1);
            case PadCommand::Use:
                if (skills) return use(show.skill, "the controller's A");
                if (show.tab == gc::Tab::Members && canWrite()) act(int(gc::Act::Whisper));
                return;
            case PadCommand::Raise: return skills ? raise(show.skill, "the controller's Y") : void();
            case PadCommand::Assign: return skills ? carry() : void();
            case PadCommand::Close: return;
        }
    }

    void nextTab(int by) {  // the next one the player may open
        int next = int(show.tab);
        do next = (next + by) % gc::kTabs;
        while (next != int(show.tab) && !gc::allowed(next, show.rights));
        toTab(next);
    }

    // ---- the server ----

    void packet(uint16_t id, const uint8_t* data, size_t size) {
        if (id == 0x011A) {  // 3.0.22-beta.26: a skill on someone - the player's war skill begins the shared block
            if (!data || size < 15) return;
            const int skill = data[2] | data[3] << 8;
            uint32_t by = 0;
            std::memcpy(&by, data + 10, sizeof by);
            if (!gs::shared(skill) || !by || by != facts::ownAccount()) return;
            usedAt_ = GetTickCount64();
            LOG_INFO("guild: its skill %d used by the player - the four wait 5 minutes (guild_block_skill)", skill);
            return;
        }
        if (!guildtabs::read(server_, data, size)) return;
        if (tell()) LOG_INFO("guild: the server's 0x%04X taken for its tabs", unsigned(id));
        worded();
    }

    gc::Show show;

private:
    gamewnd::Hidden game_;
    unsigned codePage_ = 0;
    bool noGuild_ = false;  // 3.0.22-beta.27: Alt+G with no guild - how to join one and how to make one
    gc::Info info_;
    std::vector<gc::Member> members_;
    std::vector<gs::Row> rows_;
    int points_ = 0;
    guildtabs::Data server_, words_;  // 3.0.11-beta.220: what the server sent - in the game's letters, in UTF-8
    int heard_ = 0;                   // ... so many times
    GuildEmblem emblem_;
    EmblemFolder folder_;
    windrag::Press press_, bar_;  // a skill: its id; the members' bar
    ULONGLONG usedAt_ = 0;        // the four war skills' block began
    ULONGLONG askedAt_ = 0;       // the positions' rights and tax last asked for
    int deletedTold_ = 0;
};

Window& state() {
    static Window w;
    return w;
}

}  // namespace

PlacedWindow& window() { return state(); }

void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight) {
    state().frame(game, on, codePage, k, targetWidth, targetHeight);
}

bool mouse(HWND game, UINT m, WPARAM wp, LPARAM lp, LRESULT& result) { return state().mouse(game, m, wp, lp, result); }

void beforeGameDraw() {
    if (state().on) state().hideGames();
}

bool key(UINT m, WPARAM wp, LPARAM) { return state().shown && state().key(m, wp); }

bool altG(UINT m, WPARAM wp, LPARAM lp) { return m == WM_SYSKEYDOWN && state().altG(wp, lp); }

void padCommand(PadCommand c) {
    if (state().shown) state().pad(c);
}

void packet(uint16_t id, const uint8_t* data, size_t size) { state().packet(id, data, size); }

}  // namespace uagfx::win::guildcardwin
