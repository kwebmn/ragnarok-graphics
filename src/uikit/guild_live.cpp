#include "uikit/guild_live.hpp"

#include <RmlUi/Core.h>

#include <algorithm>
#include <cmath>
#include <string>

#include "uikit/hits.hpp"
#include "uikit/model.hpp"

namespace uagfx::uikit::guild {
namespace {

namespace gc = uagfx::guildcard;

constexpr Named<gc::Part> kParts[] = {  // those that lie over others first
    {gc::Part::Close, "close"},         {gc::Part::Plus, "plus"},           {gc::Part::MembersBar, "mbar"},
    {gc::Part::Tab, "tab"},             {gc::Part::Skill, "skill"},         {gc::Part::Use, "use"},
    {gc::Part::Raise, "raise"},         {gc::Part::Member, "member"},       {gc::Part::Head, "head"},
    {gc::Part::Search, "search"},       {gc::Part::Action, "action"},       {gc::Part::Position, "position"},
    {gc::Part::Edit, "edit"},           {gc::Part::Expelled, "expelled"},   {gc::Part::Field, "field"},
    {gc::Part::Save, "save"},           {gc::Part::Cancel, "cancel"},       {gc::Part::AllMembers, "allmembers"},
    {gc::Part::PickBox, "pickbox"},     {gc::Part::Pick, "pick"},           {gc::Part::AskField, "askfield"},
    {gc::Part::AskYes, "askyes"},       {gc::Part::AskNo, "askno"},         {gc::Part::Toggle, "toggle"},
    {gc::Part::Step, "step"},           {gc::Part::Unfold, "unfold"},       {gc::Part::Ally, "ally"},
    {gc::Part::Enemy, "enemy"},         {gc::Part::Emblem, "emblem"},       {gc::Part::EmblemFile, "emblemfile"},
    {gc::Part::EmblemDir, "emblemdir"}, {gc::Part::Title, "title"}};

const char* kRml = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lw gdw" data-style-font-size="base + 'px'" data-style-background-color="ground"
  data-class-gwsmall="noGuild">
<div class="gwh" data-hit="title"><img class="gwe" data-if="emblem != ''" data-attr-src="emblem"
  data-style-width="emblemW + 'px'" data-style-height="emblemW + 'px'"/><span class="gwn">{{name}}</span><span
  class="gws">{{sub}}</span><span class="gwg"></span><span class="gwk">{{hotkey}}</span></div>
<div class="gwx" data-hit="close" data-class-hot="closeHot"><span class="cxa"></span><span class="cxb"></span></div>
<div class="gwng" data-if="noGuild"><span class="gwngt">{{ngHead}}</span><span
  class="gwngs">{{ngSub}}</span><div class="gwcds"><div class="gwcd"><span class="gwcdt">{{ngJoin}}</span><span
  class="gwcdx">{{ngJoinText}}</span></div><div class="gwcd"><span class="gwcdt">{{ngMake}}</span><span
  class="gwcdx">{{ngMakeText}}</span></div></div></div>
<div data-if="!noGuild"><div class="gwts"><div data-for="t, i : tabs"><div class="gwt" data-hit="tab"
  data-attr-data-index="i"
  data-class-on="t.on" data-class-hot="t.hot" data-class-off="t.off">{{t.name}}<span class="gwtn"
  data-if="t.count != ''">{{t.count}}</span><span class="gwtp"
  data-if="t.badge != ''">{{t.badge}}</span></div></div></div>
<div class="gwb"><div class="gwa" data-hit="area">
<div data-if="tab == 3"><div data-for="r : skills"><div class="gwgr" data-if="r.group != ''"><span
  class="gwgn">{{r.group}}</span><span class="gwgm">{{r.groupMore}}</span></div><div class="gwsr" data-hit="skill"
  data-attr-data-index="r.id"
  data-class-focus="r.focus" data-class-hot="r.hot"><div class="gwic"><img data-if="r.icon != ''"
  data-attr-src="r.icon" data-style-width="r.iconW + 'px'" data-style-height="r.iconH + 'px'"
  data-style-opacity="r.op"/></div><div class="gwtx"><div class="gwnm" data-class-lock="r.locked">{{r.name}}</div><div
  class="gwin" data-class-need="r.locked"><span class="gwkd" data-if="r.kind != ''"
  data-class-act="r.active">{{r.kind}} &#xB7; </span>{{r.info}}</div></div><div class="gwds"><div
  data-for="d : r.dots"><span class="gwdt" data-class-lv="d == 1"></span></div></div><span class="gwlv"
  data-class-learned="r.learned">{{r.level}}</span><div class="gwpl"><span class="gwplus" data-if="r.plus"
  data-hit="plus" data-attr-data-index="r.id" data-class-hot="r.plusHot">+</span></div></div></div></div>
<div data-if="tab == 0"><div class="gwih"><img data-if="info.emblem != ''" data-attr-src="info.emblem"
  data-style-width="info.emblemW + 'px'" data-style-height="info.emblemW + 'px'"/><div class="gwit"><span
  class="gwinm">{{info.name}}</span><span class="gwisb">{{info.sub}}</span></div><span class="gwbn gwemb"
  data-if="info.canEmblem" data-hit="emblem" data-class-hot="info.emblemHot"
  data-class-open="info.picking">{{info.emblemWord}}</span></div><div class="gwdl gwel" data-if="info.picking"><div
  data-for="e : info.emblems"><div class="gwdo" data-if="e.fits" data-hit="emblemfile" data-attr-data-index="e.id"
  data-class-hot="e.hot"><img data-if="e.picture != ''" data-attr-src="e.picture" data-style-width="e.side + 'px'"
  data-style-height="e.side + 'px'"/><span class="gwdon">{{e.name}}</span><span
  class="gwdor">{{e.line}}</span></div><div class="gwdo gwoff" data-if="!e.fits"><img data-if="e.picture != ''"
  data-attr-src="e.picture" data-style-width="e.side + 'px'" data-style-height="e.side + 'px'"/><span
  class="gwdon">{{e.name}}</span><span class="gwdor">{{e.line}}</span></div></div><div class="gwnone"
  data-if="info.emblemNone != ''">{{info.emblemNone}}</div><div class="gwnone gwmore"
  data-if="info.emblemMore != ''">{{info.emblemMore}}</div><div class="gwdo gwdir" data-hit="emblemdir"
  data-class-hot="info.dirHot"><span class="gwdon">{{info.emblemDir}}</span></div></div><div
  data-if="!info.picking"><div
  data-if="info.expLine != ''"><div class="gwtr"><div class="gwtf"
  data-style-width="info.expShare + '%'"></div></div><div
  class="gwcap">{{info.expLine}}</div></div><div class="gwfs"><div data-for="f : info.facts"><div class="gwfr"><span
  class="gwfk">{{f.a}}</span><span class="gwfv">{{f.b}}<span class="gwon" data-if="f.on"></span></span></div></div><div
  class="gwfr" data-if="info.alliances"><span class="gwfk">{{info.alliesLabel}}</span><div class="gwchs"><span
  class="gwfv" data-if="info.allies.size == 0">{{info.none}}</span><div data-for="a : info.allies"><span
  class="gwch" data-if="!info.canBreak">{{a.name}}</span><span class="gwch gwchp" data-if="info.canBreak"
  data-hit="ally" data-attr-data-index="a.id" data-class-hot="a.hot">{{a.name}}</span></div></div></div><div
  class="gwfr" data-if="info.alliances"><span
  class="gwfk">{{info.enemiesLabel}}</span><div class="gwchs"><span class="gwfv"
  data-if="info.enemies.size == 0">{{info.none}}</span><div data-for="a : info.enemies"><span
  class="gwch gwfoe" data-if="!info.canBreak">{{a.name}}</span><span class="gwch gwfoe gwchp"
  data-if="info.canBreak" data-hit="enemy" data-attr-data-index="a.id"
  data-class-hot="a.hot">{{a.name}}</span></div></div></div><div class="gwrh"
  data-if="info.relationHint != ''">{{info.relationHint}}</div></div><div class="gwnt"
  data-if="info.subject != '' || info.body != ''"><span
  class="gwntl">{{info.noticeLabel}}</span><span class="gwnts">{{info.subject}}</span><span
  class="gwntb">{{info.body}}</span></div><div data-if="info.gifts.size > 0"><div
  class="gwl gwil">{{info.giftsLabel}}</div><div
  data-for="g : info.gifts"><div class="gwgf"><img data-attr-src="g.icon" data-style-width="g.iconW + 'px'"
  data-style-height="g.iconH + 'px'"/><span class="gwgw">{{g.what}}</span><span
  class="gwgo">{{g.from}}</span></div></div></div></div></div>
<div data-if="tab == 1"><div class="gwtl"><ua-field class="gwse" data-hit="search"
  data-attr-anchor="members.typing ? chosen : -1" data-class-typing="members.typing" data-class-full="members.searched"
  data-class-hot="members.searchHot">{{members.shownSearch}}<span class="gwcaret" data-if="members.typing"
  data-class-off="!members.caret"></span></ua-field><span class="gwcn">{{members.count}}</span></div><div
  class="gwmh"><span class="gwc0"></span><span class="gwhc gwc1" data-hit="head" data-index="0"
  data-class-on="members.heads[0].on" data-class-hot="members.heads[0].hot">{{members.heads[0].a}}</span><span
  class="gwhc gwc2">{{members.heads[1].a}}</span><span class="gwhc gwc3" data-hit="head" data-index="2"
  data-class-on="members.heads[2].on" data-class-hot="members.heads[2].hot">{{members.heads[2].a}}</span><span
  class="gwhc gwc4" data-hit="head" data-index="3" data-class-on="members.heads[3].on"
  data-class-hot="members.heads[3].hot">{{members.heads[3].a}}</span><span class="gwhc gwc5" data-hit="head"
  data-index="4" data-class-on="members.heads[4].on"
  data-class-hot="members.heads[4].hot">{{members.heads[4].a}}</span></div><div
  data-for="r : members.rows"><div class="gwmr" data-hit="member" data-attr-data-index="r.ch" data-class-focus="r.focus"
  data-class-hot="r.hot" data-class-gone="!r.online" data-class-me="r.me"><span class="gwc0"><span class="gwdn"
  data-class-gwdf="!r.online"></span></span><span class="gwc1 gwmn">{{r.name}}</span><span
  class="gwc2">{{r.job}}</span><span class="gwc3">{{r.level}}</span><span class="gwc4">{{r.position}}</span><span
  class="gwc5">{{r.given}}</span></div></div><div class="gwsc" data-hit="mbar"
  data-if="members.bar.size > 0"><div class="gwsck"></div><div class="gwsct"
  data-style-top="members.bar.at + '%'" data-style-height="members.bar.size + '%'"></div></div></div>
<div data-if="tab == 2"><div class="gwmh"><span class="gwq1">{{positions.heads[0].a}}</span><span
  class="gwq2"><span>{{positions.heads[1].a}}</span></span><span class="gwq3">{{positions.heads[2].a}}</span><span
  class="gwq4">{{positions.heads[3].a}}</span></div><div data-for="r : positions.rows"><div class="gwpr"
  data-hit="position" data-attr-data-index="r.id" data-class-focus="r.focus" data-class-hot="r.hot"><span
  class="gwq1 gwmn">{{r.name}}</span><div class="gwq2"><span class="gwrt" data-if="r.r1 != ''">{{r.r1}}</span><span
  class="gwrt" data-if="r.r2 != ''">{{r.r2}}</span><span class="gwrt gwrn"
  data-if="r.r1 == '' && r.r2 == ''">{{positions.noRights}}</span></div><span class="gwq3">{{r.tax}}</span><span
  class="gwq4">{{r.people}}</span></div></div><div class="gwfold gwunf" data-hit="unfold"
  data-class-hot="positions.foldHot" data-if="positions.folded != ''">{{positions.folded}}</div></div>
<div data-if="tab == 4"><div class="gwmh"><span class="gwx1">{{expelled.nameLabel}}</span><span
  class="gwx2">{{expelled.reasonLabel}}</span></div><div data-for="r : expelled.rows"><div class="gwer"
  data-hit="expelled" data-attr-data-index="r.i" data-class-focus="r.focus" data-class-hot="r.hot"><span
  class="gwx1 gwmn">{{r.name}}</span><span class="gwx2">{{r.reason}}</span></div></div><div class="gwfold"
  data-if="expelled.rows.size == 0">{{expelled.none}}</div></div>
<div data-if="tab == 5"><div data-if="notice.editing"><div
  class="gwfb"><span>{{notice.fieldTitle}}</span><span>{{notice.subjectCount}}</span></div><ua-field
  class="gwfd" data-hit="field" data-index="0" data-attr-anchor="notice.field == 0 ? chosen : -1"
  data-class-typing="notice.field == 0">{{notice.subject}}<span
  class="gwcaret" data-if="notice.field == 0" data-class-off="!notice.caret"></span></ua-field><div
  class="gwfb gwt8"><span>{{notice.fieldBody}}</span><span>{{notice.bodyCount}}</span></div><div
  class="gwfd gwtall" data-hit="field" data-index="1" data-class-typing="notice.field == 1"
  data-class-gwchosen="notice.field == 1 && chosen == 0">{{notice.body}}<span
  class="gwcaret" data-if="notice.field == 1" data-class-off="!notice.caret"></span></div><div
  class="gwfh2">{{notice.hint}}</div></div><div
  data-if="!notice.editing"><div class="gwnt"><span class="gwntl">{{notice.label}}</span><span
  class="gwnts">{{notice.subject}}</span><span class="gwntb">{{notice.body}}</span><span class="gwntb"
  data-if="notice.empty">{{notice.none}}</span></div></div></div>
</div><div class="gwp" data-hit="side">
<div data-if="tab == 3 && side.id > 0"><div class="gwsh"><img data-if="side.icon != ''" data-attr-src="side.icon"
  data-style-width="side.iconW + 'px'" data-style-height="side.iconH + 'px'"/><div class="gwst"><span
  class="gwsn">{{side.name}}</span><span class="gwsk" data-class-act="side.active">{{side.kind}}</span></div></div><div
  class="gwab">{{side.about}}</div><div data-if="side.you != ''"><div class="gwl">{{side.youLabel}}</div><div
  class="gwln gwgood">{{side.you}}</div></div><div data-if="side.levels.size > 0"><div
  class="gwl">{{side.levelsLabel}}</div><div
  data-for="l : side.levels"><div class="gwlr"
  data-class-now="l.on"><span>{{l.a}}</span><span>{{l.b}}</span></div></div></div><div
  data-if="side.where != ''"><div class="gwl">{{side.whereLabel}}</div><div class="gwln">{{side.where}}</div></div><div
  data-if="side.cool != ''"><div class="gwl">{{side.coolLabel}}</div><div class="gwln">{{side.cool}} <span
  class="gwgood" data-class-gwwait="!side.ready">{{side.wait}}</span></div></div><div
  data-if="side.needs.size > 0"><div class="gwl">{{side.needsLabel}}</div><div data-for="n : side.needs"><div
  class="gwnd"><span class="gwck" data-class-gwno="!n.on">{{n.a}}</span>{{n.b}}</div></div></div><div
  data-if="side.who != ''"><div class="gwl">{{side.whoLabel}}</div><div class="gwln">{{side.who}}</div></div><div
  class="gwbs" data-if="side.use || side.raise"><div class="gwbn gwmain" data-if="side.use" data-hit="use"
  data-class-gwdim="side.useOff" data-class-hot="side.useHot">{{side.useWord}}</div><div class="gwbn"
  data-if="side.raise"
  data-hit="raise" data-class-gwnext="side.use" data-class-hot="side.raiseHot">{{side.raiseWord}}</div></div></div>
<div data-if="tab == 0"><div class="gwl gwtop">{{info.onlineHead}}</div><div data-for="o : info.online"><div
  class="gwol"><span class="gwon gwon0"></span><span class="gwoln">{{o.a}}</span><span
  class="gwolj">{{o.b}}</span></div></div><div class="gwln gwmute">{{info.offline}}</div><div class="gwbs"><div
  class="gwbn" data-hit="allmembers" data-class-hot="info.allHot">{{info.allWord}}</div></div></div>
<div data-if="tab == 1 && members.card"><span class="gwsn">{{members.cardName}}</span><span
  class="gwsk">{{members.cardSub}}</span><div class="gwl">{{members.positionLabel}}</div><div class="gwln"
  data-if="!members.canPick">{{members.cardPosition}}</div><div class="gwdd" data-if="members.canPick"
  data-hit="pickbox" data-class-open="members.picking" data-class-hot="members.pickHot"><span
  class="gwddt">{{members.cardPosition}}</span><span class="gwddc"><span class="gwcva"></span><span
  class="gwcvb"></span></span></div><div class="gwdl" data-if="members.canPick && members.picking"><div
  data-for="k : members.picks"><div class="gwdo" data-hit="pick" data-attr-data-index="k.id" data-class-on="k.on"
  data-class-hot="k.hot"><span class="gwdon">{{k.name}}</span><span
  class="gwdor">{{k.line}}</span></div></div></div><div data-if="!members.picking"><div
  class="gwl">{{members.givenLabel}}</div><div class="gwln">{{members.cardGiven}}</div><div class="gwsep"
  data-if="members.actions.size > 0"></div><div
  class="gwacs"><div class="gwai" data-for="a : members.actions"><div class="gwac" data-hit="action"
  data-attr-data-index="a.i" data-class-hot="a.hot" data-class-gwdanger="a.danger" data-class-gwblue="a.blue"><img
  data-if="a.icon != ''" data-attr-src="a.icon" data-style-width="a.iconW + 'px'"
  data-style-height="a.iconW + 'px'"/><span>{{a.name}}</span></div></div></div></div></div>
<div data-if="tab == 2 && positions.sideName != '' && !positions.editing"><span
  class="gwsn">{{positions.sideName}}</span><div
  class="gwl">{{positions.rightsLabel}}</div><div class="gwln">{{positions.sideRights}}</div><div
  class="gwl">{{positions.taxLabel}}</div><div class="gwln">{{positions.sideTax}}</div><div class="gwln gwt8"
  data-if="positions.sidePeople != ''">{{positions.sidePeople}}</div><div class="gwbs" data-if="positions.canEdit"><div
  class="gwbn gwmain" data-hit="edit" data-class-hot="positions.editHot">{{positions.editWord}}</div></div></div>
<div data-if="tab == 2 && positions.editing"><div class="gwfb"><span>{{positions.nameLabel}}</span><span
  >{{positions.nameCount}}</span></div><ua-field class="gwfd" data-hit="field" data-index="0"
  data-attr-anchor="positions.field == 0 ? chosen : -1" data-class-typing="positions.field == 0"
  >{{positions.editName}}<span class="gwcaret" data-if="positions.field == 0"
  data-class-off="!positions.caret"></span></ua-field><div
  class="gwl">{{positions.rightsLabel}}</div><div class="gwacs" data-if="!positions.rightsFixed"><div
  class="gwai"><div class="gwac gwtg" data-hit="toggle" data-index="0" data-class-gwblue="positions.invite"
  data-class-hot="positions.inviteHot"><span><span
  data-if="positions.invite">&#x2713; </span>{{positions.inviteWord}}</span></div></div><div
  class="gwai"><div class="gwac gwtg" data-hit="toggle" data-index="1" data-class-gwblue="positions.expel"
  data-class-hot="positions.expelHot"><span><span
  data-if="positions.expel">&#x2713; </span>{{positions.expelWord}}</span></div></div></div><div
  data-if="positions.rightsFixed"><div class="gwln">{{positions.sideRights}}</div><div
  class="gwnote">{{positions.fixedNote}}</div></div><div class="gwl">{{positions.taxLabel}}</div><div
  class="gwtxr"><div class="gwstp" data-hit="step" data-index="0"
  data-class-hot="positions.minusHot">&#x2013;</div><ua-field class="gwfd gwtxf" data-hit="field"
  data-index="1" data-class-typing="positions.field == 1">{{positions.editTax}}<span class="gwcaret"
  data-if="positions.field == 1" data-class-off="!positions.caret"></span></ua-field><div class="gwstp" data-hit="step"
  data-index="1" data-class-hot="positions.plusHot">+</div></div><div
  class="gwnote">{{positions.taxHint}}</div><div class="gwfh2">{{positions.hint}}</div><div class="gwbs"><div
  class="gwbn gwmain" data-hit="save" data-class-hot="positions.saveHot">{{positions.saveWord}}</div><div
  class="gwbn gwnext" data-hit="cancel" data-class-hot="positions.cancelHot">{{positions.cancelWord}}</div></div></div>
<div data-if="tab == 4 && expelled.sideName != ''"><span class="gwsn">{{expelled.sideName}}</span><div
  class="gwl" data-if="expelled.sideAccount != ''">{{expelled.accountLabel}}</div><div class="gwln"
  data-if="expelled.sideAccount != ''">{{expelled.sideAccount}}</div><div
  class="gwl">{{expelled.reasonLabel}}</div><div class="gwln">{{expelled.sideReason}}</div></div>
<div data-if="tab == 5"><div class="gwl gwtop">{{notice.previewLabel}}</div><div class="gwnt gwnt0"><span
  class="gwntl">{{notice.label}}</span><span class="gwnts">{{notice.preSubject}}</span><span
  class="gwntb">{{notice.preBody}}</span></div><div class="gwln gwt8">{{notice.previewNote}}</div><div class="gwbs"
  data-if="notice.editing"><div class="gwbn gwmain" data-hit="save"
  data-class-hot="notice.saveHot">{{notice.saveWord}}</div><div
  class="gwbn gwnext" data-hit="cancel" data-class-hot="notice.cancelHot">{{notice.cancelWord}}</div></div><div
  class="gwbs"
  data-if="!notice.editing && notice.canEdit"><div class="gwbn gwmain" data-hit="edit"
  data-class-hot="notice.editHot">{{notice.editWord}}</div></div></div>
</div></div>
<div class="gwf" data-hit="foot" data-if="!ask.shown"><span class="gwfl"
  data-class-gold="footGold">{{footLeft}}</span><div class="gwfh"><div
  data-for="h : hints"><span class="gwfi">{{h}}</span></div><div data-for="p : pad"><div class="gwpi"><img
  data-attr-src="p.glyph" data-style-width="p.w + 'px'"
  data-style-height="p.h + 'px'"/><span>{{p.words}}</span></div></div></div></div>
<div class="gwf gwask" data-if="ask.shown"><span class="gwat">{{ask.title}}</span><span class="gwasp"
  data-if="!ask.field"></span><ua-field class="gwafd" data-if="ask.field"
  data-hit="askfield" data-attr-anchor="chosen" data-class-hot="ask.fieldHot">{{ask.reason}}<span class="gwcaret"
  data-class-off="!ask.caret"></span><span class="gwaph"
  data-if="ask.reason == ''">{{ask.placeholder}}</span></ua-field><div class="gwbn gwyes" data-hit="askyes"
  data-class-hot="ask.yesHot">{{ask.yes}}</div><div class="gwbn gwno" data-hit="askno"
  data-class-hot="ask.noHot">{{ask.no}}</div></div>
</div></body></rml>)RML";

}  // namespace

const char* rml() { return kRml; }

void bind(Rml::DataModelConstructor& c, Model& m) {
    c.RegisterArray<std::vector<int>>();
    c.RegisterArray<std::vector<Rml::String>>();
    bits(c);
    rows<TabV>(c, "name", &TabV::name, "count", &TabV::count, "badge", &TabV::badge, "on", &TabV::on,
                  "hot", &TabV::hot, "off", &TabV::off);
    rows<PairV>(c, "a", &PairV::a, "b", &PairV::b, "on", &PairV::on, "hot", &PairV::hot);
    rows<SkillRowV>(c, "id", &SkillRowV::id, "group", &SkillRowV::group, "groupMore", &SkillRowV::groupMore,
                       "icon", &SkillRowV::icon, "name", &SkillRowV::name, "kind", &SkillRowV::kind,
                       "info", &SkillRowV::info, "level", &SkillRowV::level, "iconW", &SkillRowV::iconW,
                       "iconH", &SkillRowV::iconH, "op", &SkillRowV::op, "active", &SkillRowV::active,
                       "locked", &SkillRowV::locked, "learned", &SkillRowV::learned, "focus", &SkillRowV::focus,
                       "hot", &SkillRowV::hot, "plus", &SkillRowV::plus, "plusHot", &SkillRowV::plusHot, "dots",
                       &SkillRowV::dots);
    if (auto e = c.RegisterStruct<SideV>())
        members(e, "id", &SideV::id, "icon", &SideV::icon, "name", &SideV::name, "kind", &SideV::kind,
                   "about", &SideV::about, "you", &SideV::you, "where", &SideV::where, "cool", &SideV::cool,
                   "wait", &SideV::wait, "raiseWord", &SideV::raiseWord, "useWord", &SideV::useWord,
                   "who", &SideV::who, "youLabel", &SideV::youLabel, "levelsLabel", &SideV::levelsLabel,
                   "whereLabel", &SideV::whereLabel, "coolLabel", &SideV::coolLabel, "needsLabel", &SideV::needsLabel,
                   "whoLabel", &SideV::whoLabel, "iconW", &SideV::iconW, "iconH", &SideV::iconH,
                   "active", &SideV::active, "ready", &SideV::ready, "use", &SideV::use, "useOff", &SideV::useOff,
                   "raise", &SideV::raise, "useHot", &SideV::useHot, "raiseHot", &SideV::raiseHot,
                   "levels", &SideV::levels, "needs", &SideV::needs);
    rows<GiftV>(c, "icon", &GiftV::icon, "what", &GiftV::what, "from", &GiftV::from, "iconW", &GiftV::iconW,
                   "iconH", &GiftV::iconH);
    rows<RelationV>(c, "id", &RelationV::id, "name", &RelationV::name, "hot", &RelationV::hot);
    rows<EmblemV>(c, "id", &EmblemV::id, "name", &EmblemV::name, "line", &EmblemV::line, "picture", &EmblemV::picture,
                     "side", &EmblemV::side, "fits", &EmblemV::fits, "hot", &EmblemV::hot);
    if (auto e = c.RegisterStruct<InfoV>())
        members(e, "emblem", &InfoV::emblem, "name", &InfoV::name, "sub", &InfoV::sub, "expLine", &InfoV::expLine,
                   "alliesLabel", &InfoV::alliesLabel, "enemiesLabel", &InfoV::enemiesLabel,
                   "noticeLabel", &InfoV::noticeLabel, "giftsLabel", &InfoV::giftsLabel, "allWord", &InfoV::allWord,
                   "none", &InfoV::none, "subject", &InfoV::subject, "body", &InfoV::body,
                   "onlineHead", &InfoV::onlineHead, "offline", &InfoV::offline, "emblemW", &InfoV::emblemW,
                   "expShare", &InfoV::expShare, "alliances", &InfoV::alliances, "allHot", &InfoV::allHot,
                   "facts", &InfoV::facts, "online", &InfoV::online, "allies", &InfoV::allies,
                   "enemies", &InfoV::enemies, "canBreak", &InfoV::canBreak, "relationHint", &InfoV::relationHint,
                   "canEmblem", &InfoV::canEmblem, "emblemHot", &InfoV::emblemHot, "picking", &InfoV::picking,
                   "dirHot", &InfoV::dirHot, "emblemWord", &InfoV::emblemWord, "emblemNone", &InfoV::emblemNone,
                   "emblemDir", &InfoV::emblemDir, "emblemMore", &InfoV::emblemMore, "emblems", &InfoV::emblems,
                   "gifts", &InfoV::gifts);
    rows<MemberRowV>(c, "ch", &MemberRowV::ch, "name", &MemberRowV::name, "job", &MemberRowV::job,
                        "level", &MemberRowV::level, "position", &MemberRowV::position, "given", &MemberRowV::given,
                        "online", &MemberRowV::online, "focus", &MemberRowV::focus, "hot", &MemberRowV::hot,
                        "me", &MemberRowV::me);
    rows<ActionV>(c, "i", &ActionV::i, "name", &ActionV::name, "hot", &ActionV::hot, "danger", &ActionV::danger,
                     "icon", &ActionV::icon, "iconW", &ActionV::iconW, "blue", &ActionV::blue);
    rows<PickV>(c, "id", &PickV::id, "name", &PickV::name, "line", &PickV::line, "on", &PickV::on, "hot", &PickV::hot);
    if (auto e = c.RegisterStruct<MembersV>())
        members(e, "count", &MembersV::count, "shownSearch", &MembersV::shownSearch, "cardName", &MembersV::cardName,
                   "cardSub", &MembersV::cardSub, "cardPosition", &MembersV::cardPosition,
                   "cardGiven", &MembersV::cardGiven, "positionLabel", &MembersV::positionLabel,
                   "givenLabel", &MembersV::givenLabel, "canPick", &MembersV::canPick, "picking", &MembersV::picking,
                   "pickHot", &MembersV::pickHot, "picks", &MembersV::picks, "typing", &MembersV::typing,
                   "caret", &MembersV::caret, "searchHot", &MembersV::searchHot, "searched", &MembersV::searched,
                   "card", &MembersV::card, "heads", &MembersV::heads, "rows", &MembersV::rows,
                   "actions", &MembersV::actions, "bar", &MembersV::bar);
    rows<PositionRowV>(c, "id", &PositionRowV::id, "name", &PositionRowV::name, "tax", &PositionRowV::tax,
                          "people", &PositionRowV::people, "r1", &PositionRowV::r1, "r2", &PositionRowV::r2,
                          "focus", &PositionRowV::focus, "hot", &PositionRowV::hot);
    if (auto e = c.RegisterStruct<PositionsV>())
        members(e, "folded", &PositionsV::folded, "sideName", &PositionsV::sideName,
                   "sideRights", &PositionsV::sideRights, "sideTax", &PositionsV::sideTax,
                   "sidePeople", &PositionsV::sidePeople, "editWord", &PositionsV::editWord,
                   "foldHot", &PositionsV::foldHot, "editing", &PositionsV::editing,
                   "rightsFixed", &PositionsV::rightsFixed, "invite", &PositionsV::invite,
                   "expel", &PositionsV::expel, "caret", &PositionsV::caret, "inviteHot", &PositionsV::inviteHot,
                   "expelHot", &PositionsV::expelHot, "minusHot", &PositionsV::minusHot,
                   "plusHot", &PositionsV::plusHot, "saveHot", &PositionsV::saveHot,
                   "cancelHot", &PositionsV::cancelHot, "field", &PositionsV::field,
                   "editName", &PositionsV::editName, "editTax", &PositionsV::editTax,
                   "nameCount", &PositionsV::nameCount, "nameLabel", &PositionsV::nameLabel,
                   "inviteWord", &PositionsV::inviteWord, "expelWord", &PositionsV::expelWord,
                   "saveWord", &PositionsV::saveWord, "cancelWord", &PositionsV::cancelWord,
                   "hint", &PositionsV::hint, "taxHint", &PositionsV::taxHint, "fixedNote", &PositionsV::fixedNote,
                   "noRights", &PositionsV::noRights, "rightsLabel", &PositionsV::rightsLabel,
                   "taxLabel", &PositionsV::taxLabel, "canEdit", &PositionsV::canEdit,
                   "editHot", &PositionsV::editHot, "heads", &PositionsV::heads, "rows", &PositionsV::rows);
    rows<ExpelledRowV>(c, "i", &ExpelledRowV::i, "name", &ExpelledRowV::name, "reason", &ExpelledRowV::reason,
                          "focus", &ExpelledRowV::focus, "hot", &ExpelledRowV::hot);
    if (auto e = c.RegisterStruct<ExpelledV>())
        members(e, "head", &ExpelledV::head, "nameLabel", &ExpelledV::nameLabel,
                   "accountLabel", &ExpelledV::accountLabel, "reasonLabel", &ExpelledV::reasonLabel,
                   "sideName", &ExpelledV::sideName, "sideAccount", &ExpelledV::sideAccount,
                   "sideReason", &ExpelledV::sideReason, "none", &ExpelledV::none, "rows", &ExpelledV::rows);
    if (auto e = c.RegisterStruct<NoticeV>())
        members(e, "subject", &NoticeV::subject, "body", &NoticeV::body, "preSubject", &NoticeV::preSubject,
                   "preBody", &NoticeV::preBody, "subjectCount", &NoticeV::subjectCount,
                   "bodyCount", &NoticeV::bodyCount, "fieldTitle", &NoticeV::fieldTitle,
                   "fieldBody", &NoticeV::fieldBody, "hint", &NoticeV::hint, "previewLabel", &NoticeV::previewLabel,
                   "previewNote", &NoticeV::previewNote, "saveWord", &NoticeV::saveWord,
                   "cancelWord", &NoticeV::cancelWord, "editWord", &NoticeV::editWord, "label", &NoticeV::label,
                   "none", &NoticeV::none, "editing", &NoticeV::editing, "canEdit", &NoticeV::canEdit,
                   "empty", &NoticeV::empty, "caret", &NoticeV::caret, "saveHot", &NoticeV::saveHot,
                   "cancelHot", &NoticeV::cancelHot, "editHot", &NoticeV::editHot, "field", &NoticeV::field);
    if (auto e = c.RegisterStruct<AskV>())
        members(e, "shown", &AskV::shown, "caret", &AskV::caret, "fieldHot", &AskV::fieldHot, "yesHot", &AskV::yesHot,
                   "noHot", &AskV::noHot, "field", &AskV::field, "title", &AskV::title, "reason", &AskV::reason,
                   "placeholder", &AskV::placeholder, "yes", &AskV::yes, "no", &AskV::no);
    c.Bind("base", &m.base);
    c.Bind("emblemW", &m.emblemW);
    c.Bind("ground", &m.ground);
    c.Bind("emblem", &m.emblem);
    c.Bind("name", &m.name);
    c.Bind("sub", &m.sub);
    c.Bind("hotkey", &m.hotkey);
    c.Bind("footLeft", &m.footLeft);
    c.Bind("closeHot", &m.closeHot);
    c.Bind("footGold", &m.footGold);
    c.Bind("tab", &m.tab);
    c.Bind("tabs", &m.tabs);
    c.Bind("skills", &m.skills);
    c.Bind("side", &m.side);
    c.Bind("info", &m.info);
    c.Bind("members", &m.members);
    c.Bind("positions", &m.positions);
    c.Bind("expelled", &m.expelled);
    c.Bind("notice", &m.notice);
    c.Bind("hints", &m.hints);
    c.Bind("pad", &m.pad);
    c.Bind("ask", &m.ask);
    c.Bind("chosen", &m.chosen);
    c.Bind("noGuild", &m.noGuild);
    c.Bind("ngHead", &m.ngHead);
    c.Bind("ngSub", &m.ngSub);
    c.Bind("ngJoin", &m.ngJoin);
    c.Bind("ngJoinText", &m.ngJoinText);
    c.Bind("ngMake", &m.ngMake);
    c.Bind("ngMakeText", &m.ngMakeText);
}

void fill(Model& m, const Frame& f, const Icon& icon, const Emblem& emblem, const Glyph& glyph,
          const ActIcon& actIcon) {
    const float s = f.scale > 0 ? f.scale : 1;
    const int small = std::max(8, int(std::lround(24 * s))), big = std::max(16, int(std::lround(48 * s)));
    m.base = 12 * s;
    m.emblemW = float(std::max(8, int(std::lround(28 * s))));
    m.emblem = emblem ? emblem(int(m.emblemW)) : "";
    m.name = f.name;
    m.sub = f.sub;
    m.hotkey = f.hotkey;
    m.closeHot = f.closeHot;
    m.tab = int(f.tab);
    m.tabs = f.tabs;
    m.chosen = f.all ? 0 : -1;
    m.noGuild = f.noGuild;
    m.ngHead = f.ngHead;
    m.ngSub = f.ngSub;
    m.ngJoin = f.ngJoin;
    m.ngJoinText = f.ngJoinText;
    m.ngMake = f.ngMake;
    m.ngMakeText = f.ngMakeText;
    const auto iconOf = [&](const std::string& aegis, int side, float& w, float& h) {
        w = h = 0;
        if (!icon || aegis.empty()) return std::string();
        float got = 0;
        std::string src = icon(aegis, side, got);
        if (src.empty()) return src;
        w = h = got > 0 ? got : float(side);
        return src;
    };
    m.skills.clear();
    for (const gc::SkillRowV& r : f.skills.rows) {
        SkillRowV v;
        v.id = r.id;
        v.group = r.group;
        v.groupMore = r.groupMore;
        v.icon = iconOf(r.aegis, small, v.iconW, v.iconH);
        v.op = r.locked ? 0.35f : r.learned ? 1.0f : 0.55f;
        v.name = r.name;
        v.kind = r.kind;
        v.info = r.info;
        v.level = r.level;
        v.active = r.active;
        v.locked = r.locked;
        v.learned = r.learned;
        v.focus = r.focus;
        v.hot = r.hot;
        v.plus = r.plus;
        v.plusHot = r.plusHot;
        v.dots = r.dots;
        m.skills.push_back(std::move(v));
    }
    const gc::SkillSideV& sd = f.skills.side;
    SideV& side = m.side;
    side = SideV{};
    side.id = sd.id;
    side.icon = iconOf(sd.aegis, big, side.iconW, side.iconH);
    side.name = sd.name;
    side.kind = sd.kind;
    side.about = sd.about;
    side.you = sd.you;
    side.where = sd.where;
    side.cool = sd.cool;
    side.wait = sd.wait;
    side.raiseWord = sd.raiseWord;
    side.useWord = sd.useWord;
    side.who = sd.who;
    side.youLabel = sd.youLabel;
    side.levelsLabel = sd.levelsLabel;
    side.whereLabel = sd.whereLabel;
    side.coolLabel = sd.coolLabel;
    side.needsLabel = sd.needsLabel;
    side.whoLabel = sd.whoLabel;
    side.active = sd.active;
    side.ready = sd.ready;
    side.use = sd.use;
    side.useOff = sd.useOff;
    side.raise = sd.raise;
    side.useHot = sd.useHot;
    side.raiseHot = sd.raiseHot;
    for (const gc::LevelV& l : sd.levels) side.levels.push_back(PairV{l.n, l.what, l.now, false});
    for (const gc::NeedV& n : sd.needs)
        side.needs.push_back(PairV{n.met ? "\xE2\x9C\x93" : "\xE2\x80\xA2", n.what, n.met, false});  // ✓ •
    const gc::InfoView& iv = f.info;
    InfoV& info = m.info;
    info = InfoV{};
    info.emblemW = float(big);
    info.emblem = emblem ? emblem(big) : "";
    info.name = iv.name;
    info.sub = iv.sub;
    info.expLine = iv.expLine;
    info.expShare = iv.expShare * 100;
    info.alliesLabel = iv.alliesLabel;
    info.enemiesLabel = iv.enemiesLabel;
    info.noticeLabel = iv.noticeLabel;
    info.giftsLabel = iv.giftsLabel;
    info.allWord = iv.allWord;
    info.none = iv.none;
    info.subject = iv.subject;
    info.body = iv.body;
    info.onlineHead = iv.onlineHead;
    info.offline = iv.offline;
    info.alliances = iv.alliances;
    info.allHot = f.allHot;
    for (const gc::FactV& x : iv.facts) info.facts.push_back(PairV{x.label, x.value, x.dot, false});
    for (const gc::PersonV& p : iv.online) info.online.push_back(PairV{p.name, p.job, true, false});
    for (const gc::RelationV& a : iv.allies) info.allies.push_back(RelationV{a.id, a.name, a.hot});
    for (const gc::RelationV& a : iv.enemies) info.enemies.push_back(RelationV{a.id, a.name, a.hot});
    info.canBreak = iv.canBreak;  // 3.0.27-beta.4
    info.relationHint = iv.relationHint;
    info.canEmblem = iv.canEmblem;
    info.emblemHot = iv.emblemHot;
    info.picking = iv.picking;
    info.dirHot = iv.dirHot;
    info.emblemWord = iv.emblemWord;
    info.emblemNone = iv.emblemNone;
    info.emblemDir = iv.emblemDir;
    info.emblemMore = iv.emblemMore;
    for (const gc::EmblemV& e : iv.emblems)
        info.emblems.push_back(EmblemV{e.id, e.name, e.line, e.picture, e.side, e.fits, e.hot});
    for (const gc::GiftV& g : iv.gifts) {
        GiftV v;
        v.icon = iconOf(g.aegis, small, v.iconW, v.iconH);
        v.what = g.what;
        v.from = g.from;
        info.gifts.push_back(std::move(v));
    }
    const gc::MembersView& mv = f.members;
    MembersV& ms = m.members;
    ms = MembersV{};
    ms.count = mv.count;
    ms.searched = !mv.searchWord.empty();
    ms.shownSearch = ms.searched || f.typing ? mv.searchWord : mv.placeholder;
    ms.typing = f.typing;
    ms.caret = f.caret;
    ms.searchHot = f.searchHot;
    ms.positionLabel = mv.positionLabel;
    ms.givenLabel = mv.givenLabel;
    for (size_t i = 0; i < ms.heads.size(); ++i)  // the five there from the making
        ms.heads[i] = i < mv.heads.size() ? PairV{mv.heads[i].name, "", mv.heads[i].on, mv.heads[i].hot} : PairV{};
    for (const gc::MemberRowV& r : mv.rows) {
        MemberRowV v;
        v.ch = int(r.character);
        v.name = r.name;
        v.job = r.job;
        v.level = r.level;
        v.position = r.position;
        v.given = r.given;
        v.online = r.online;
        v.focus = r.focus;
        v.hot = r.hot;
        v.me = r.me;
        ms.rows.push_back(std::move(v));
    }
    ms.bar = bar(scrollbar::thumb(float(mv.first), float(gc::kMemberRows), float(mv.total)));
    ms.card = mv.card.shown;
    ms.cardName = mv.card.name;
    ms.cardSub = mv.card.sub;
    ms.cardPosition = mv.card.position;
    ms.cardGiven = mv.card.given;
    ms.canPick = mv.card.canPick;  // 3.0.27-beta.4: the master's position box and its list
    ms.picking = mv.card.picking;
    ms.pickHot = mv.card.pickHot;
    for (const gc::PickV& k : mv.card.picks) ms.picks.push_back(PickV{k.id, k.name, k.line, k.on, k.hot});
    // 3.0.27-beta.3: the chat's buttons - «Написати» and «Запросити в групу» its blue, the others grey pills, each but
    // the expelling with its picture
    const int actSide = std::max(8, int(std::lround(15 * s)));
    for (const auto& [act, words] : mv.card.actions) {
        ActionV a;
        a.i = act;
        a.name = words;
        a.hot = act == mv.card.hotAction;
        a.danger = act == int(gc::Act::Expel);
        a.blue = act == int(gc::Act::Whisper) || act == int(gc::Act::Party);
        if (actIcon && !a.danger) a.icon = actIcon(act, actSide);
        a.iconW = float(actSide);
        ms.actions.push_back(std::move(a));
    }
    const gc::PositionsView& pv = f.positions;
    PositionsV& ps = m.positions;
    ps = PositionsV{};
    for (size_t i = 0; i < ps.heads.size(); ++i)  // the four there from the making
        ps.heads[i] = i < pv.heads.size() ? PairV{pv.heads[i].name, "", false, false} : PairV{};
    for (const gc::PositionRowV& r : pv.rows) {
        PositionRowV v;
        v.id = r.id;
        v.name = r.name;
        v.tax = r.tax;
        v.people = r.people;
        if (!r.rights.empty()) v.r1 = r.rights[0];
        if (r.rights.size() > 1) v.r2 = r.rights[1];
        v.focus = r.focus;
        v.hot = r.hot;
        ps.rows.push_back(std::move(v));
    }
    ps.folded = pv.folded;
    ps.sideName = pv.sideName;
    ps.sideRights = pv.sideRights;
    ps.sideTax = pv.sideTax;
    ps.sidePeople = pv.sidePeople;
    ps.editWord = pv.editWord;
    ps.foldHot = pv.foldHot;  // 3.0.27-beta.4: the master's editor
    ps.editing = pv.editing;
    ps.rightsFixed = pv.rightsFixed;
    ps.invite = pv.invite;
    ps.expel = pv.expel;
    ps.caret = pv.caret;
    ps.inviteHot = pv.inviteHot;
    ps.expelHot = pv.expelHot;
    ps.minusHot = pv.minusHot;
    ps.plusHot = pv.plusHot;
    ps.saveHot = pv.saveHot;
    ps.cancelHot = pv.cancelHot;
    ps.field = pv.field;
    ps.editName = pv.editName;
    ps.editTax = pv.editTax;
    ps.nameCount = pv.nameCount;
    ps.nameLabel = pv.nameLabel;
    ps.inviteWord = pv.inviteWord;
    ps.expelWord = pv.expelWord;
    ps.saveWord = pv.saveWord;
    ps.cancelWord = pv.cancelWord;
    ps.hint = pv.hint;
    ps.taxHint = pv.taxHint;
    ps.fixedNote = pv.fixedNote;
    ps.noRights = pv.noRights;
    ps.rightsLabel = pv.rightsLabel;
    ps.taxLabel = pv.taxLabel;
    ps.canEdit = pv.canEdit;
    ps.editHot = pv.editHot;
    const gc::ExpelledView& ev = f.expelled;
    ExpelledV& ex = m.expelled;
    ex = ExpelledV{};
    ex.head = ev.head;
    ex.nameLabel = ev.nameLabel;
    ex.accountLabel = ev.accountLabel;
    ex.reasonLabel = ev.reasonLabel;
    ex.sideName = ev.sideName;
    ex.sideAccount = ev.sideAccount;
    ex.sideReason = ev.sideReason;
    ex.none = ev.none;
    for (size_t i = 0; i < ev.rows.size(); ++i)
        ex.rows.push_back(ExpelledRowV{int(i), ev.rows[i].name, ev.rows[i].reason, ev.rows[i].focus, ev.rows[i].hot});
    const gc::NoticeView& nv = f.notice;
    NoticeV& no = m.notice;
    no = NoticeV{};
    no.subject = nv.subject;
    no.body = nv.body;
    no.preSubject = nv.subject;
    no.preBody = nv.body;
    no.subjectCount = nv.subjectCount;
    no.bodyCount = nv.bodyCount;
    no.fieldTitle = nv.fieldTitle;
    no.fieldBody = nv.fieldBody;
    no.hint = nv.hint;
    no.previewLabel = nv.previewLabel;
    no.previewNote = nv.previewNote;
    no.saveWord = nv.saveWord;
    no.cancelWord = nv.cancelWord;
    no.editWord = nv.editWord;
    no.label = nv.label;
    no.none = nv.none;
    no.editing = nv.editing;
    no.canEdit = nv.canEdit;
    no.empty = nv.empty && !nv.editing;
    no.caret = nv.caret;
    no.saveHot = nv.saveHot;
    no.cancelHot = nv.cancelHot;
    no.editHot = nv.editHot;
    no.field = nv.field;
    m.footLeft = f.foot.left;
    m.footGold = f.foot.gold;
    m.ask = AskV{f.ask.shown, f.ask.caret, f.ask.fieldHot, f.ask.yesHot, f.ask.noHot, f.ask.field, f.ask.title,
                 f.ask.reason, f.ask.placeholder, f.ask.yes, f.ask.no};
    m.hints.clear();
    for (const std::string& h : f.foot.hints) m.hints.push_back(h);
    m.pad.clear();
    const float h = std::round(17 * s);
    for (const auto& [button, words] : f.foot.pad) {
        ButtonV v;
        v.h = h;
        v.glyph = glyph ? glyph(button, h, v.w) : "";
        v.words = words;
        m.pad.push_back(std::move(v));
    }
}

bool refit(Rml::ElementDocument* doc, gc::Layout& L) { return spotted(doc, kParts, L); }

const char* wordOf(gc::Part part) { return uikit::wordOf(kParts, part); }

}  // namespace uagfx::uikit::guild
