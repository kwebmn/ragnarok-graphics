#pragma once
#include <functional>
#include <string>
#include <vector>

#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Types.h>

#include "core/guild_card.hpp"
#include "uikit/window_bits.hpp"

namespace Rml {
class ElementDocument;
}

namespace uagfx::uikit::guild {

// 3.0.22-beta.26 (docs/superpowers/plans/2026-11-19-guild-window.md, task 5): «Гільдія» by hand in RmlUi as
// «Навички» is - the head (the emblem, the name, the level and who is in the game, Alt+G, ×), six tabs underlined (the
// members' count, the master's points), the body (the tab's list, the side panel), the foot (points or the role's
// line; the mouse's hints or the controller's buttons). Every list item a plain wrapper (its views a level down), so
// the lists are exact. refit() puts the boxes of every data-hit into core guildcard's layout.
struct TabV {
    Rml::String name, count, badge;
    bool on = false, hot = false, off = false;
};
struct PairV {  // two words and two marks: a level line, a need, a fact, a person, a column's head
    Rml::String a, b;
    bool on = false, hot = false;
};
struct SkillRowV {
    int id = 0;
    Rml::String group, groupMore, icon, name, kind, info, level;
    float iconW = 0, iconH = 0, op = 1;
    bool active = false, locked = false, learned = false, focus = false, hot = false, plus = false, plusHot = false;
    std::vector<int> dots;
};
struct SideV {
    int id = 0;
    Rml::String icon, name, kind, about, you, where, cool, wait, raiseWord, useWord, who;
    Rml::String youLabel, levelsLabel, whereLabel, coolLabel, needsLabel, whoLabel;
    float iconW = 0, iconH = 0;
    bool active = false, ready = false, use = false, useOff = false, raise = false, useHot = false, raiseHot = false;
    std::vector<PairV> levels, needs;
};
struct GiftV {
    Rml::String icon, what, from;
    float iconW = 0, iconH = 0;
};
struct RelationV {  // 3.0.27-beta.4: an ally or an enemy (core guildcard RelationV)
    int id = 0;
    Rml::String name;
    bool hot = false;
};
struct EmblemV {  // 3.0.27-beta.4: a picture of the game's emblem folder (core guildcard EmblemV)
    int id = 0;
    Rml::String name, line, picture;
    float side = 0;
    bool fits = false, hot = false;
};
struct InfoV {
    Rml::String emblem, name, sub, expLine, alliesLabel, enemiesLabel, noticeLabel, giftsLabel, allWord, none;
    Rml::String subject, body, onlineHead, offline, relationHint;
    Rml::String emblemWord, emblemNone, emblemDir, emblemMore;  // 3.0.27-beta.4: the master's emblem
    float emblemW = 0, expShare = 0;
    bool alliances = false, allHot = false, canBreak = false;
    bool canEmblem = false, emblemHot = false, picking = false, dirHot = false;
    std::vector<EmblemV> emblems;
    std::vector<PairV> facts, online;
    std::vector<RelationV> allies, enemies;
    std::vector<GiftV> gifts;
};
struct MemberRowV {
    int ch = 0;
    Rml::String name, job, level, position, given;
    bool online = false, focus = false, hot = false, me = false;
};
struct ActionV {
    int i = 0;
    Rml::String name;
    bool hot = false, danger = false;
    Rml::String icon;  // 3.0.27-beta.3: its picture (ActIcon), `iconW` px square; `blue` - the chat's blue button
    float iconW = 0;
    bool blue = false;
};
struct PickV {  // 3.0.27-beta.4: a position in the master's list on the card (core guildcard PickV)
    int id = 0;
    Rml::String name, line;
    bool on = false, hot = false;
};
struct MembersV {
    Rml::String count, shownSearch, cardName, cardSub, cardPosition, cardGiven, positionLabel, givenLabel;
    bool typing = false, caret = false, searchHot = false, searched = false, card = false;
    bool canPick = false, picking = false, pickHot = false;  // 3.0.27-beta.4: the master's position box
    std::vector<PickV> picks;
    BarV bar;
    // always five - from the making (3.0.24-beta.36: the markup reads them by place before the first fill)
    std::vector<PairV> heads = std::vector<PairV>(5);
    std::vector<MemberRowV> rows;
    std::vector<ActionV> actions;
};
struct PositionRowV {
    int id = 0;
    Rml::String name, tax, people, r1, r2;
    bool focus = false, hot = false;
};
struct PositionsV {
    Rml::String folded, sideName, sideRights, sideTax, sidePeople, editWord, noRights, rightsLabel, taxLabel;
    bool canEdit = false, editHot = false, foldHot = false;
    // 3.0.27-beta.4: the master's editor (core guildcard PositionsView)
    bool editing = false, rightsFixed = false, invite = false, expel = false, caret = false;
    bool inviteHot = false, expelHot = false, minusHot = false, plusHot = false, saveHot = false, cancelHot = false;
    int field = 0;
    Rml::String editName, editTax, nameCount, nameLabel, inviteWord, expelWord, saveWord, cancelWord, hint, taxHint;
    Rml::String fixedNote;
    std::vector<PairV> heads = std::vector<PairV>(4);  // always four, from the making (as the members)
    std::vector<PositionRowV> rows;
};
struct ExpelledRowV {
    int i = 0;
    Rml::String name, reason;
    bool focus = false, hot = false;
};
struct ExpelledV {
    Rml::String head, nameLabel, accountLabel, reasonLabel, sideName, sideAccount, sideReason, none;
    std::vector<ExpelledRowV> rows;
};
struct NoticeV {
    Rml::String subject, body, preSubject, preBody, subjectCount, bodyCount, fieldTitle, fieldBody, hint, previewLabel;
    Rml::String previewNote, saveWord, cancelWord, editWord, label, none;
    bool editing = false, canEdit = false, empty = false, caret = false, saveHot = false, cancelHot = false;
    bool editHot = false;
    int field = 0;
};
struct AskV {  // 3.0.27-beta.4: the foot's asking line (core guildcard AskV)
    bool shown = false, caret = false, fieldHot = false, yesHot = false, noHot = false, field = false;
    Rml::String title, reason, placeholder, yes, no;
};
struct Model {
    float base = 12, emblemW = 0;
    Rml::String ground = "#00000000", emblem, name, sub, hotkey, footLeft;
    bool closeHot = false, footGold = false;
    // 3.0.22-beta.27: no guild - how to join and how to make one (Alt+G)
    bool noGuild = false;
    Rml::String ngHead, ngSub, ngJoin, ngJoinText, ngMake, ngMakeText;
    int tab = 0, chosen = -1;  // 0: all the words of the field typed into (Ctrl+A)
    std::vector<TabV> tabs;
    std::vector<SkillRowV> skills;
    SideV side;
    InfoV info;
    MembersV members;
    PositionsV positions;
    ExpelledV expelled;
    NoticeV notice;
    std::vector<Rml::String> hints;
    std::vector<ButtonV> pad;
    AskV ask;
};

// What the window shows now: core guildcard's views and the head's words
struct Frame {
    float scale = 1;
    std::string name, sub, hotkey;
    bool closeHot = false;
    std::vector<TabV> tabs;
    guildcard::Tab tab = guildcard::Tab::Info;
    guildcard::SkillsView skills;
    guildcard::InfoView info;
    guildcard::MembersView members;
    guildcard::PositionsView positions;
    guildcard::ExpelledView expelled;
    guildcard::NoticeView notice;
    guildcard::FootV foot;
    guildcard::AskV ask;  // 3.0.27-beta.4
    bool typing = false, caret = false, all = false, searchHot = false, allHot = false;
    bool noGuild = false;  // 3.0.22-beta.27: its words from the texts below
    std::string ngHead, ngSub, ngJoin, ngJoinText, ngMake, ngMakeText;
};
// A skill's icon source at `side` pixels (its aegis name in small letters), its width out; the emblem's at `side`; a
// controller button's glyph `h` high, its width out
using Icon = std::function<std::string(const std::string& aegis, int side, float& w)>;
using Emblem = std::function<std::string(int side)>;
using Glyph = std::function<std::string(int button, float h, float& w)>;
// 3.0.27-beta.3: a member's action's picture (core guildcard Act) `side` pixels square - white on the chat's blue
// buttons, the words' ink on the grey ones
using ActIcon = std::function<std::string(int act, int side)>;

const char* rml();
void bind(Rml::DataModelConstructor& c, Model& m);
void fill(Model& m, const Frame& f, const Icon& icon, const Emblem& emblem, const Glyph& glyph,
          const ActIcon& actIcon = nullptr);
bool refit(Rml::ElementDocument* doc, guildcard::Layout& L);
const char* wordOf(guildcard::Part part);  // its data-hit

}  // namespace uagfx::uikit::guild
