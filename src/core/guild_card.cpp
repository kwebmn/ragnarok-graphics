#include "core/guild_card.hpp"

#include <algorithm>
#include <cmath>

#include "core/client_libs.hpp"
#include "core/item_window.hpp"
#include "core/pack_source.hpp"

namespace uagfx::guildcard {
namespace {

namespace gs = uagfx::guildskills;

constexpr uint32_t kTabRights[kTabs] = {0, 0x01, 0x02, 0, 0x10, 0x80};  // FUN_0049c4d0's
// At scale 1 the head 46, the tabs 32 and 8 under them, the body, 8, the foot 40 with its line, the edges (RmlUi: 781)
constexpr float kChromeH = 46 + 32 + 8 + 8 + 41 + 4;
const char* const kDot = " \xC2\xB7 ";     // ·
const char* const kDash = "\xE2\x80\x94";  // —

std::string digits(long long v) {  // 1 240 520
    const std::string s = std::to_string(v < 0 ? -v : v);
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (i && (s.size() - i) % 3 == 0) out += ' ';
        out += s[i];
    }
    return v < 0 ? "-" + out : out;
}

const guildtabs::Member* listed(const guildtabs::Data& d, const Member& m) {  // its 0x0154 record
    for (const guildtabs::Member& x : d.members)
        if ((m.character && x.character == m.character) || (!m.character && !m.name.empty() && x.name == m.name))
            return &x;
    return nullptr;
}

const guildtabs::Position* positionOf(const guildtabs::Data& d, int id) {
    for (const guildtabs::Position& p : d.positions)
        if (p.id == id) return &p;
    return nullptr;
}

bool blank(const std::string& s) { return s.find_first_not_of(' ') == std::string::npos; }

// 3.0.27-beta.2 (Plague.Corp: two positions with no name, 45 people): a position's words - its name; none, its number
// as the game counts them («Посада 20» for the 19th)
std::string nameOf(const guildtabs::Position& p, const Texts& t) {
    return blank(p.name) ? fmt(t.positionNumber, {std::to_string(p.id + 1)}) : p.name;
}

std::string rightsOf(const guildtabs::Position& p, const Texts& t) {
    std::string r;
    if (p.invite) r = t.invite;
    if (p.expel) r += (r.empty() ? "" : kDot) + t.expelRight;
    return r.empty() ? t.noRights : r;
}

unsigned long long givenAll(const guildtabs::Data& d) {
    unsigned long long all = 0;
    for (const guildtabs::Member& x : d.members) all += x.exp;
    return all;
}

std::string percent(unsigned long long part, unsigned long long all) {
    if (!all) return "0 %";
    const unsigned long long p = (part * 100 + all / 2) / all;
    return (p == 0 && part > 0 ? std::string("<1") : std::to_string(p)) + " %";
}

std::string lowerName(const char* aegis) { return itemwin::lowered(aegis); }

const Member* chosenMember(const std::vector<Member>& members, const std::vector<size_t>& order, const Show& sh) {
    for (size_t i : order)
        if (sh.member && members[i].character == sh.member) return &members[i];
    return order.empty() ? nullptr : &members[order.front()];
}

std::string kindOf(const gs::Row& r, const Texts& t) {
    if (r.kind == gs::Kind::Active) return t.kinds[2] + kDot + fmt(t.sp, {"1"});
    return t.kinds[r.kind == gs::Kind::Aura ? 1 : 0];
}

}  // namespace

std::string fmt(std::string pattern, const std::vector<std::string>& values) {
    for (size_t i = 0; i < values.size(); ++i) {
        const std::string key = "{" + std::to_string(i + 1) + "}";
        for (size_t at = pattern.find(key); at != std::string::npos; at = pattern.find(key, at + values[i].size()))
            pattern.replace(at, key.size(), values[i]);
    }
    return pattern;
}

bool allowed(int tab, uint32_t rights) {
    if (tab < 0 || tab >= kTabs) return false;
    return kTabRights[tab] == 0 || (rights & kTabRights[tab]) != 0;
}

int castles(const std::string& territory) {
    static const char* const kWords[] = {
        "one",       "two",       "three",     "four",     "five",       "six",        "seven",       "eight",
        "nine",      "ten",       "eleven",    "twelve",   "thirteen",   "fourteen",   "fifteen",     "sixteen",
        "seventeen", "eighteen",  "nineteen",  "twenty",   "twenty one", "twenty two", "twenty three"};
    std::string w;
    for (char c : territory) w += char(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
    while (!w.empty() && w.back() == ' ') w.pop_back();
    if (w == "none taken") return 0;
    if (w == "total domination") return 24;
    for (int i = 0; i < 23; ++i)
        if (w == std::string(kWords[i]) + (i ? " castles" : " castle")) return i + 1;
    return -1;
}

Layout layout(int targetW, int targetH, float scale) {
    Layout L;
    L.s = scale > 0 ? scale : 1.0f;
    L.w = int(std::ceil(kWide * L.s));
    L.h = int(std::ceil((kBodyH + kChromeH) * L.s));
    L.glass = panel::Box{0, 0, float(L.w), float(L.h)};
    L.x = std::clamp(int(float(targetW) * 0.56f), 0, std::max(0, targetW - L.w));
    // 3.0.27-beta.6 (the laptop 15.12: 975 px of 1080 at 125 % stood on the bottom edge): too tall for its place 12 %
    // from the top - in the middle, as much room under it as over it
    L.y = std::clamp(int(float(targetH) * 0.12f), 0, std::max(0, (targetH - L.h) / 2));
    return L;
}

float fitScale(int targetW, int targetH, float scale) {
    if (!(scale > 0) || targetW <= 0 || targetH <= 0) return scale;
    constexpr float kMargin = 0.96f;
    const float most = std::min(float(targetH) * kMargin / (kBodyH + kChromeH), float(targetW) * kMargin / kWide);
    return std::min(scale, most);
}

float thumbTop(int first, int total, int rows, float thumbH) {
    const int most = total - rows;
    if (most <= 0) return 0.0f;
    return (100.0f - thumbH) * float(std::clamp(first, 0, most)) / float(most);
}

int firstAt(float frac, int total, int rows) {
    const int most = total - rows;
    if (most <= 0) return 0;
    return std::clamp(int(std::lround(std::clamp(frac, 0.0f, 1.0f) * float(most))), 0, most);
}

Hit hitTest(const Layout& L, float x, float y) {
    const HitBox* best = nullptr;
    for (const HitBox& b : L.hits)
        if (b.box.contains(x, y) && (!best || b.box.w * b.box.h < best->box.w * best->box.h)) best = &b;
    if (best) return Hit{best->part, best->index};
    return L.glass.contains(x, y) ? Hit{Part::Body, -1} : Hit{};
}

// ---- «Навички»
SkillsView skillsView(const std::vector<gs::Row>& rows, const Show& sh, const Texts& t, bool master) {
    SkillsView v;
    const gs::Row* chosen = nullptr;
    int lastGroup = -1;
    for (const gs::Row& r : rows) {
        const gs::Def* d = gs::def(r.id);
        if (!d) continue;
        const int i = gs::indexOf(r.id);
        SkillRowV row;
        row.id = r.id;
        if (int(r.group) != lastGroup) {
            lastGroup = int(r.group);
            row.group = t.groups[lastGroup];
            row.groupMore = t.groupsMore[lastGroup];
        }
        row.aegis = lowerName(d->aegis);
        row.name = d->name;
        row.active = r.kind == gs::Kind::Active;
        row.kind = kindOf(r, t);
        row.locked = r.locked;
        row.learned = r.level > 0;
        if (r.locked) {
            std::string names;
            for (const gs::Need& n : r.missing) {
                const gs::Def* nd = gs::def(n.id);
                names += (names.empty() ? "" : ", ") + std::string(nd ? nd->name : "?") + ' ' + std::to_string(n.level);
            }
            row.info = fmt(t.need, {names});
            row.kind.clear();
        } else if (row.active && r.coolMs > 0) {
            row.info = fmt(t.coolRow, {gs::clock(r.coolMs)});
        } else {
            row.info = i >= 0 && i < 14 ? t.lines[i] : "";
        }
        row.level = std::to_string(r.level) + "/" + std::to_string(r.most);
        if (r.most <= 5)
            for (int n = 0; n < r.most; ++n) row.dots.push_back(n < r.level ? 1 : 0);
        row.focus = r.id == sh.skill;
        row.hot = sh.hover.part == Part::Skill && sh.hover.index == r.id;
        row.plus = r.plus;
        row.plusHot = sh.hover.part == Part::Plus && sh.hover.index == r.id;
        if (row.focus) chosen = &r;
        v.rows.push_back(std::move(row));
    }
    if (!chosen && !rows.empty()) {
        chosen = &rows.front();
        if (!v.rows.empty()) v.rows.front().focus = true;
    }
    if (!chosen) return v;
    const gs::Row& r = *chosen;
    const gs::Def* d = gs::def(r.id);
    const int i = gs::indexOf(r.id);
    SkillSideV& s = v.side;
    s.id = r.id;
    s.aegis = lowerName(d->aegis);
    s.name = d->name;
    s.active = r.kind == gs::Kind::Active;
    s.kind = kindOf(r, t) + kDot + fmt(t.levelOf, {std::to_string(r.level), std::to_string(r.most)});
    s.about = i >= 0 && i < 14 ? t.about[i] : "";
    if (!master && r.kind == gs::Kind::Aura && r.level > 0) s.you = fmt(t.youNear, {gs::auraBonus(r.id, r.level)});
    for (const gs::LevelLine& l : gs::levels(r.id, r.level, t.places))
        s.levels.push_back(LevelV{std::to_string(l.level), l.what, l.now});
    s.where = r.kind == gs::Kind::Aura ? t.whereAura : s.active ? t.whereWar : "";
    if (s.active) {
        s.cool = t.coolShared;
        s.ready = r.coolMs <= 0;
        s.wait = s.ready ? t.ready : fmt(t.wait, {gs::clock(r.coolMs)});
    }
    for (const gs::Need& n : d->needs) {
        const gs::Def* nd = gs::def(n.id);
        bool met = true;
        for (const gs::Need& m : r.missing) met = met && m.id != n.id;
        s.needs.push_back(NeedV{std::string(nd ? nd->name : "?") + ' ' + std::to_string(n.level), met});
    }
    s.use = r.usable;
    s.useOff = r.usable && r.coolMs > 0;
    s.useWord = t.use;
    s.useHot = sh.hover.part == Part::Use;
    s.raise = r.plus;
    s.raiseWord = fmt(t.raiseTo, {std::to_string(r.level + 1)});
    s.raiseHot = sh.hover.part == Part::Raise;
    if (!master) s.who = t.whoRaisesText;
    s.youLabel = t.youLabel;
    s.levelsLabel = t.levelsLabel;
    s.whereLabel = t.whereLabel;
    s.coolLabel = t.coolLabel;
    s.needsLabel = t.needsLabel;
    s.whoLabel = t.whoRaises;
    return v;
}

// ---- «Інформація»
InfoView infoView(const Info& g, const std::vector<Member>& members, const guildtabs::Data& d,
                  const std::vector<gs::Row>& skills, const Show& sh, const Texts& t,
                  const std::vector<EmblemFile>& emblems) {
    InfoView v;
    const bool master = isMaster(sh.rights);
    v.canEmblem = master;  // 3.0.27-beta.4: the master's emblem from the game's emblem folder
    v.emblemWord = t.emblemWord;
    v.emblemHot = master && sh.hover.part == Part::Emblem;
    v.picking = master && sh.emblems;
    if (v.picking) {
        const int n = int(emblems.size());
        const int first = std::clamp(sh.first[int(Tab::Info)], 0, std::max(0, n - kEmblemRows));
        if (first + kEmblemRows < n) v.emblemMore = fmt(t.emblemMore, {std::to_string(n - first - kEmblemRows)});
        for (size_t k = size_t(first); k < emblems.size() && k < size_t(first + kEmblemRows); ++k) {
            const EmblemFile& e = emblems[k];
            EmblemV x;
            x.id = int(k);
            x.name = e.name;
            x.fits = e.fits();
            x.hot = x.fits && sh.hover.part == Part::EmblemFile && sh.hover.index == int(k);
            x.line = x.fits                             ? std::to_string(e.width) + "×" + std::to_string(e.height)
                     : e.width < 0                      ? t.emblemBig  // past 1 MB, not read
                     : e.width == 0                     ? t.emblemNotBmp
                     : e.width != 24 || e.height != 24 ? fmt(t.emblemSize, {std::to_string(e.width),
                                                                             std::to_string(e.height)})
                                                        : t.emblemBig;
            v.emblems.push_back(std::move(x));
        }
        if (emblems.empty()) v.emblemNone = t.emblemNone;
        v.emblemDir = t.emblemDir;
        v.dirHot = sh.hover.part == Part::EmblemDir;
    }
    int online = 0;
    for (const Member& m : members) online += m.online ? 1 : 0;
    v.name = g.name;
    v.sub = fmt(t.infoSub, {std::to_string(g.level), std::to_string(members.size()), std::to_string(g.most),
                            std::to_string(online)});
    if (g.nextExp > 0) {
        v.expShare = std::clamp(float(double(g.exp) / double(g.nextExp)), 0.0f, 1.0f);
        v.expLine = fmt(t.expLine, {digits(g.exp), digits(g.nextExp), std::to_string(int(v.expShare * 100)),
                                    std::to_string(g.level + 1)});
    }
    bool masterOnline = false;
    for (const Member& m : members) masterOnline = masterOnline || (m.name == g.master && m.online);
    v.facts.push_back(FactV{t.master, g.master.empty() ? t.none : g.master, masterOnline});
    v.facts.push_back(FactV{t.average, std::to_string(g.average), false});
    const int n = castles(g.territory);
    v.facts.push_back(
        FactV{t.castles, n > 0 ? std::to_string(n) : n == 0 || g.territory.empty() ? t.none : g.territory, false});
    // the player's own position's tax, once both lists came (3.0.27-beta.2: and its rights and tax, 0x0160)
    for (const guildtabs::Member& x : d.members)
        if (d.rightsSeen && !sh.me.empty() && x.name == sh.me)
            if (const guildtabs::Position* p = positionOf(d, x.position))
                v.facts.push_back(FactV{t.yourTax, fmt(t.yourTaxValue, {std::to_string(p->tax), nameOf(*p, t)}), false});
    v.alliances = d.alliancesSeen;
    // 3.0.27-beta.4: the master's pressable - an alliance or an enmity ended (asked at the foot first)
    v.canBreak = isMaster(sh.rights);
    for (const guildtabs::Alliance& a : d.alliances)
        (a.enemy ? v.enemies : v.allies)
            .push_back(RelationV{a.guild, a.name,
                                 v.canBreak && sh.hover.part == (a.enemy ? Part::Enemy : Part::Ally) &&
                                     sh.hover.index == a.guild});
    if (v.canBreak && !d.alliances.empty()) v.relationHint = t.relationHint;
    v.alliesLabel = t.allies;
    v.enemiesLabel = t.enemies;
    v.subject = d.subject;
    v.body = d.body;
    v.noticeLabel = t.notice;
    v.giftsLabel = t.gifts;
    for (const gs::Row& r : skills) {
        const gs::Def* sd = gs::def(r.id);
        if (r.level <= 0 || !sd) continue;
        std::string what, from = std::string(sd->name) + kDot;
        if (r.kind == gs::Kind::Aura && !master) {  // the master never gets the auras (guild_aura's 16)
            what = gs::auraBonus(r.id, r.level);
            from += t.nearMaster;
        } else if (r.id == 10010 || r.id == 10011 || r.id == 10012) {
            for (const gs::LevelLine& l : gs::levels(r.id, r.level, ""))
                if (l.now) what = l.what;
            from += t.warOnly;
        }
        if (!what.empty()) v.gifts.push_back(GiftV{lowerName(sd->aegis), what, from});
    }
    std::vector<const Member*> on;
    for (const Member& m : members)
        if (m.online) on.push_back(&m);
    std::stable_sort(on.begin(), on.end(), [](const Member* a, const Member* b) { return a->level > b->level; });
    v.onlineHead = fmt(t.online, {std::to_string(on.size())});
    for (size_t i = 0; i < on.size() && i < 16; ++i)
        v.online.push_back(PersonV{on[i]->name, on[i]->job + kDot + std::to_string(on[i]->level)});
    v.offline = fmt(t.offline, {std::to_string(members.size() - on.size())});
    v.allWord = t.allMembers;
    v.none = t.none;
    return v;
}

// ---- «Учасники»
std::vector<size_t> memberOrder(const std::vector<Member>& members, const guildtabs::Data& d, const Show& sh) {
    std::vector<size_t> order;
    const std::string want = itemwin::lowered(sh.search);
    for (size_t i = 0; i < members.size(); ++i)
        if (want.empty() || itemwin::lowered(members[i].name).find(want) != std::string::npos) order.push_back(i);
    const auto pos = [&](size_t i) {
        const guildtabs::Member* x = listed(d, members[i]);
        return x && x->position >= 0 ? x->position : 1000;
    };
    const auto given = [&](size_t i) {
        const guildtabs::Member* x = listed(d, members[i]);
        return x ? (long long)x->exp : -1LL;
    };
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
        const Member &ma = members[a], &mb = members[b];
        switch (sh.sort) {
            case Sort::Level:
                if (ma.level != mb.level) return ma.level > mb.level;
                break;
            case Sort::Position:
                if (pos(a) != pos(b)) return pos(a) < pos(b);
                if (ma.level != mb.level) return ma.level > mb.level;
                break;
            case Sort::Given:
                if (given(a) != given(b)) return given(a) > given(b);
                break;
            case Sort::Online:
                if (ma.online != mb.online) return ma.online;
                if (pos(a) != pos(b)) return pos(a) < pos(b);
                if (ma.level != mb.level) return ma.level > mb.level;
                break;
        }
        return ma.name < mb.name;
    });
    return order;
}

MembersView membersView(const Info& g, const std::vector<Member>& members, const guildtabs::Data& d, const Show& sh,
                        const Texts& t, bool master, uint32_t acts) {
    MembersView v;
    const std::vector<size_t> order = memberOrder(members, d, sh);
    v.total = int(order.size());
    v.first = sh.first[1];
    v.count = fmt(t.count, {std::to_string(members.size()), std::to_string(g.most)});
    v.searchWord = sh.search;
    v.placeholder = t.search;
    v.positionLabel = t.position;
    v.givenLabel = t.given;
    const std::string arrow = " \xE2\x86\x93";  // ↓
    const std::string* names[5] = {&t.colName, &t.colJob, &t.colLevel, &t.colPosition, &t.colGiven};
    const Sort sorts[5] = {Sort::Online, Sort::Online, Sort::Level, Sort::Position, Sort::Given};
    for (int i = 0; i < 5; ++i) {
        const bool on = i != 1 && sorts[i] == sh.sort;
        v.heads.push_back(HeadV{*names[i] + (on ? arrow : ""), on, sh.hover.part == Part::Head && sh.hover.index == i});
    }
    const unsigned long long all = givenAll(d);
    const Member* chosen = chosenMember(members, order, sh);
    const int first = std::clamp(sh.first[int(Tab::Members)], 0, std::max(0, int(order.size()) - kMemberRows));
    for (int n = first; n < int(order.size()) && n < first + kMemberRows; ++n) {
        const Member& m = members[order[size_t(n)]];
        const guildtabs::Member* x = listed(d, m);
        const guildtabs::Position* p = x ? positionOf(d, x->position) : nullptr;
        MemberRowV r;
        r.character = m.character;
        r.name = m.name;
        r.job = m.job;
        r.level = std::to_string(m.level);
        r.position = !blank(m.title) ? m.title : p ? nameOf(*p, t) : kDash;
        r.given = x && d.membersSeen ? percent(x->exp, all) : kDash;
        r.online = m.online;
        r.focus = &m == chosen;
        r.hot = sh.hover.part == Part::Member && sh.hover.index == int(m.character);
        r.me = !sh.me.empty() && m.name == sh.me;
        v.rows.push_back(std::move(r));
    }
    if (!chosen) return v;
    CardV& c = v.card;
    c.shown = true;
    c.name = chosen->name;
    c.online = chosen->online;
    c.master = master;
    c.sub = chosen->job + kDot + t.colLevel + ' ' + std::to_string(chosen->level) + kDot +
            (chosen->online ? t.inGame : t.away);
    const guildtabs::Member* x = listed(d, *chosen);
    const guildtabs::Position* p = x ? positionOf(d, x->position) : nullptr;
    // 3.0.27-beta.2: its rights and tax once 0x0160 came («без прав · 0 %» before it, a guild's real 5 %)
    if (!p)
        c.position = !blank(chosen->title) ? chosen->title : kDash;
    else if (!d.rightsSeen)
        c.position = nameOf(*p, t);
    else
        c.position = nameOf(*p, t) + " \xE2\x80\x94 " + rightsOf(*p, t) + kDot + std::to_string(p->tax) + " %";
    if (x && d.membersSeen) {
        int rank = 1;
        for (const guildtabs::Member& o : d.members) rank += o.exp > x->exp ? 1 : 0;
        c.given = fmt(t.givenValue, {percent(x->exp, all), std::to_string(rank), std::to_string(d.members.size())});
    } else {
        c.given = kDash;
    }
    // 3.0.27-beta.4 (the owner 15.12: «4. все у кого есть права»): who looks - its position's expelling right, once
    // 0x0154 and 0x0160 came (the server's guild_expulsion checks the expeller's position, the master's too); never
    // the master's card; the master never leaves (uAthena's guild_leave would let the guild go without one)
    const Member* self = nullptr;
    for (const Member& m : members)
        if (!sh.me.empty() && m.name == sh.me) self = &m;
    const guildtabs::Member* selfX = self ? listed(d, *self) : nullptr;
    const guildtabs::Position* selfP = selfX ? positionOf(d, selfX->position) : nullptr;
    const bool expeller = d.rightsSeen && selfP && selfP->expel;
    const bool own = !sh.me.empty() && chosen->name == sh.me;
    const bool chosenMaster = !g.master.empty() && chosen->name == g.master;
    if (!own) {
        // 3.0.27-beta.6 (the laptop 15.12): one not in the game - no whisper, party or friend (each answered «not
        // online» by the server); the expelling and the position box stay
        const std::string words[3] = {t.whisper, t.party, t.friendly};
        for (int a = 0; a < 3 && chosen->online; ++a)
            if (acts >> a & 1) c.actions.push_back({a, words[a]});
        if (expeller && !chosenMaster && (acts >> int(Act::Expel) & 1)) c.actions.push_back({int(Act::Expel), t.expel});
    } else if (!master && !chosenMaster && (acts >> int(Act::Leave) & 1)) {
        c.actions.push_back({int(Act::Leave), t.leave});
    }
    if (sh.hover.part == Part::Action) c.hotAction = sh.hover.index;
    // the master's position box on another's card: every position but the master's (0), the member's own marked
    c.canPick = master && !own && !chosenMaster && !d.positions.empty();
    if (!c.canPick) return v;
    c.picking = sh.picking;
    c.pickHot = sh.hover.part == Part::PickBox;
    for (const guildtabs::Position& q : d.positions) {
        if (q.id == 0) continue;
        PickV k;
        k.id = q.id;
        k.name = nameOf(q, t);
        if (d.rightsSeen) k.line = rightsOf(q, t) + kDot + std::to_string(q.tax) + " %";
        k.on = x && x->position == q.id;
        k.hot = sh.hover.part == Part::Pick && sh.hover.index == q.id;
        c.picks.push_back(std::move(k));
    }
    return v;
}

AskV askOf(const Info& g, const std::vector<Member>& members, const guildtabs::Data& d, const Show& sh,
           const Texts& t, const std::vector<EmblemFile>& emblems) {
    AskV a;
    if (sh.ask == Ask::None) return a;
    if (sh.ask == Ask::Emblem) {  // the emblem folder's picture: still there, still fitting
        if (sh.asked >= emblems.size() || !emblems[sh.asked].fits()) return a;
        a.title = fmt(t.emblemAsk, {emblems[sh.asked].name});
        a.yes = t.emblemDo;
    } else if (sh.ask == Ask::Ally || sh.ask == Ask::Enemy) {  // an alliance or an enmity ended: the guild still so
        const bool enemy = sh.ask == Ask::Enemy;
        const guildtabs::Alliance* r = nullptr;
        for (const guildtabs::Alliance& x : d.alliances)
            if (x.guild == int(sh.asked) && x.enemy == enemy) r = &x;
        if (!r) return a;
        a.title = fmt(enemy ? t.breakEnemyAsk : t.breakAllyAsk, {r->name});
        a.yes = enemy ? t.breakEnemyDo : t.breakAllyDo;
    } else {
        const Member* m = nullptr;
        for (const Member& x : members)
            if (x.character == sh.asked) m = &x;
        if (!m) return a;
        const bool expel = sh.ask == Ask::Expel;
        a.field = true;
        a.title = expel ? fmt(t.expelAsk, {m->name}) : fmt(t.leaveAsk, {g.name});
        a.yes = expel ? t.expelDo : t.leaveDo;
    }
    a.shown = true;
    a.reason = sh.reason;
    a.placeholder = t.reasonHint;
    a.no = t.cancel;
    a.caret = sh.caret;
    a.fieldHot = sh.hover.part == Part::AskField;
    a.yesHot = sh.hover.part == Part::AskYes;
    a.noHot = sh.hover.part == Part::AskNo;
    return a;
}

// ---- «Посади»
Does doesFor(Act a) {
    switch (a) {
        case Act::Whisper: return Does::Whisper;
        case Act::Party: return Does::PartyInvite;
        case Act::Friend: return Does::FriendRequest;
        case Act::Expel: return Does::AskExpel;  // 3.0.27-beta.4: asked at the foot, then our own 0x015b
        case Act::Leave: return Does::AskLeave;  // our own 0x0159
    }
    return Does::Nothing;
}

int taxBy(int tax, int by) { return std::clamp(tax + by, 0, kTaxMost); }

int taxTyped(int tax, int digit) {
    const int v = tax * 10 + digit;
    return digit >= 0 && digit <= 9 && v <= kTaxMost ? v : tax;
}

namespace {
// The positions listed: the folded ones (no people, once the members came) out unless unfolded
std::vector<bool> listedPositions(const guildtabs::Data& d, const Show& sh, std::vector<int>& people) {
    people.assign(d.positions.size(), 0);
    for (const guildtabs::Member& x : d.members)
        for (size_t i = 0; i < d.positions.size(); ++i) people[i] += d.positions[i].id == x.position ? 1 : 0;
    std::vector<bool> on(d.positions.size(), true);
    for (size_t i = 0; i < d.positions.size(); ++i) on[i] = sh.unfolded || !d.membersSeen || people[i] > 0;
    return on;
}
}  // namespace

int chosenPosition(const guildtabs::Data& d, const Show& sh) {
    std::vector<int> people;
    const std::vector<bool> on = listedPositions(d, sh, people);
    int first = -1;
    for (size_t i = 0; i < d.positions.size(); ++i) {
        if (!on[i]) continue;
        if (d.positions[i].id == sh.position) return sh.position;
        if (first < 0) first = d.positions[i].id;
    }
    return first;
}

PositionsView positionsView(const guildtabs::Data& d, const Show& sh, const Texts& t, size_t nameBytes) {
    PositionsView v;
    for (const std::string* h : {&t.colPosition, &t.colRights, &t.colTax, &t.colPeople}) v.heads.push_back(HeadV{*h});
    std::vector<int> people;
    const std::vector<bool> on = listedPositions(d, sh, people);
    const int chosenId = chosenPosition(d, sh);
    int folded = 0;
    const guildtabs::Position* chosen = nullptr;
    for (size_t i = 0; i < d.positions.size(); ++i) {
        const guildtabs::Position& p = d.positions[i];
        if (!on[i]) {
            ++folded;
            continue;
        }
        PositionRowV r;
        r.id = p.id;
        r.name = nameOf(p, t);
        if (d.rightsSeen && p.invite) r.rights.push_back(t.invite);
        if (d.rightsSeen && p.expel) r.rights.push_back(t.expelRight);
        r.tax = d.rightsSeen ? std::to_string(p.tax) + " %" : kDash;
        r.people = d.membersSeen ? std::to_string(people[i]) : kDash;
        r.focus = p.id == chosenId;
        r.hot = sh.hover.part == Part::Position && sh.hover.index == p.id;
        if (r.focus) chosen = &p;
        v.rows.push_back(std::move(r));
    }
    if (folded > 0) v.folded = fmt(t.folded, {std::to_string(folded)});
    v.foldHot = sh.hover.part == Part::Unfold;
    if (chosen) {
        v.sideName = nameOf(*chosen, t);
        v.sideRights = d.rightsSeen ? rightsOf(*chosen, t) : kDash;
        v.sideTax = d.rightsSeen ? std::to_string(chosen->tax) + " %" : kDash;
        int n = 0;
        for (const guildtabs::Member& x : d.members) n += x.position == chosen->id ? 1 : 0;
        v.sidePeople = d.membersSeen ? fmt(t.peopleOn, {std::to_string(n)}) : "";
    }
    // 3.0.27-beta.4: «Змінити» once the rights came (the master's own position is sent with them unchanged)
    v.canEdit = isMaster(sh.rights) && d.rightsSeen;
    v.editWord = t.edit;
    v.editHot = sh.hover.part == Part::Edit;
    v.noRights = d.rightsSeen ? t.noRights : kDash;  // 3.0.27-beta.2: unknown until 0x0160
    v.rightsLabel = t.colRights;
    v.taxLabel = t.colTax;
    const PositionEdit& e = sh.pos;
    if (!v.canEdit || e.id < 0 || !positionOf(d, e.id)) return v;
    v.editing = true;
    v.rightsFixed = e.id == 0;
    v.invite = e.invite;
    v.expel = e.expel;
    v.caret = sh.caret;
    v.field = e.field;
    v.editName = e.name;
    v.editTax = std::to_string(e.tax) + " %";
    v.nameCount = fmt(t.counter, {std::to_string(nameBytes), std::to_string(guildtabs::kNameMost)});
    v.nameLabel = t.posName;
    v.inviteWord = t.invite;
    v.expelWord = t.expelRight;
    v.saveWord = t.save;
    v.cancelWord = t.cancel;
    v.hint = t.editHint;
    v.taxHint = t.taxHint;
    v.fixedNote = t.masterRights;
    v.inviteHot = sh.hover.part == Part::Toggle && sh.hover.index == 0;
    v.expelHot = sh.hover.part == Part::Toggle && sh.hover.index == 1;
    v.minusHot = sh.hover.part == Part::Step && sh.hover.index == 0;
    v.plusHot = sh.hover.part == Part::Step && sh.hover.index == 1;
    v.saveHot = sh.hover.part == Part::Save;
    v.cancelHot = sh.hover.part == Part::Cancel;
    return v;
}

// ---- «Вигнані»
ExpelledView expelledView(const guildtabs::Data& d, const Show& sh, const Texts& t) {
    ExpelledView v;
    v.head = t.expelledHead;
    v.accountLabel = t.account;
    v.reasonLabel = t.reason;
    v.nameLabel = t.colName;
    v.none = t.none;
    const int chosen = std::clamp(sh.expelled, 0, std::max(0, int(d.expelled.size()) - 1));
    const int first = std::clamp(sh.first[int(Tab::Expelled)], 0, std::max(0, int(d.expelled.size()) - kExpelledRows));
    for (int i = first; i < int(d.expelled.size()) && i < first + kExpelledRows; ++i) {
        const guildtabs::Expelled& e = d.expelled[size_t(i)];
        v.rows.push_back(ExpelledRowV{e.name, blank(e.reason) ? kDash : e.reason, i == chosen,
                                      sh.hover.part == Part::Expelled && sh.hover.index == i});
    }
    if (!d.expelled.empty()) {
        const guildtabs::Expelled& e = d.expelled[size_t(chosen)];
        v.sideName = e.name;
        // 3.0.27-beta.2: the server writes «dummy» for every one's account (uAthena int_guild.c) - none shown
        v.sideAccount = e.account == "dummy" ? "" : e.account;
        v.sideReason = blank(e.reason) ? kDash : e.reason;
    }
    return v;
}

// ---- «Оголошення»
NoticeView noticeView(const guildtabs::Data& d, const Show& sh, const Texts& t, size_t subjectBytes,
                      size_t bodyBytes) {
    NoticeView v;
    v.editing = sh.editing;
    v.canEdit = isMaster(sh.rights);
    v.subject = sh.editing ? sh.subject : d.subject;
    v.body = sh.editing ? sh.body : d.body;
    v.empty = d.subject.empty() && d.body.empty();
    v.subjectCount = fmt(t.counter, {std::to_string(subjectBytes), std::to_string(kSubjectMost + 1)});
    v.bodyCount = fmt(t.counter, {std::to_string(bodyBytes), std::to_string(kBodyMost + 1)});
    v.fieldTitle = t.fieldTitle;
    v.fieldBody = t.fieldBody;
    v.hint = t.editHint;
    v.previewLabel = t.preview;
    v.previewNote = t.previewNote;
    v.saveWord = t.save;
    v.cancelWord = t.cancel;
    v.editWord = t.edit;
    v.label = t.notice;
    v.none = t.noticeEmpty;
    v.field = sh.field;
    v.caret = sh.caret;
    v.saveHot = sh.hover.part == Part::Save;
    v.cancelHot = sh.hover.part == Part::Cancel;
    v.editHot = sh.hover.part == Part::Edit;
    return v;
}

FootV footOf(const Show& sh, const Texts& t, int points, bool master) {
    FootV f;
    const auto hints = [](const std::string& words) {  // «a|b|c»
        std::vector<std::string> out;
        size_t from = 0;
        while (from <= words.size()) {
            const size_t at = words.find('|', from);
            const std::string one = words.substr(from, at == std::string::npos ? std::string::npos : at - from);
            if (!one.empty()) out.push_back(one);
            if (at == std::string::npos) break;
            from = at + 1;
        }
        return out;
    };
    constexpr int kA = 0, kB = 1, kX = 2, kY = 3, kLB = 4, kUp = 8;  // padglyph::Button's
    if (sh.tab == Tab::Skills) {
        f.left = master ? fmt(t.points, {std::to_string(points)}) : t.memberFoot;
        f.gold = master && points > 0;
        f.hints = hints(t.skillHints);
        if (!master && f.hints.size() > 1) f.hints.resize(1);  // a member uses and drags nothing
        f.pad = {{kLB, t.padTabs}, {kUp, t.padPick}};
        if (master) {
            f.pad.push_back({kA, t.padUse});
            f.pad.push_back({kY, t.padRaise});
            f.pad.push_back({kX, t.padAssign});
        }
    } else if (sh.tab == Tab::Members) {
        f.hints = hints(t.membersHints);
        f.pad = {{kLB, t.padTabs}, {kUp, t.padPick}, {kA, t.padActions}};
    } else {
        f.pad = {{kLB, t.padTabs}, {kUp, t.padPick}};
    }
    f.pad.push_back({kB, t.padClose});
    if (sh.pad) f.hints.clear();
    else f.pad.clear();
    return f;
}

EmblemFile emblemFile(const std::string& name, const std::string& bytes) {
    EmblemFile e;
    e.name = name;
    std::vector<uint32_t> argb;
    int w = 0, h = 0;
    if (bytes.size() < 2 || bytes[0] != 'B' || bytes[1] != 'M' ||
        !pack::decodeBmp(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size(), argb, w, h) || w <= 0 ||
        h <= 0)
        return e;
    e.width = w;
    e.height = h;
    const std::vector<uint8_t> p = guildtabs::emblemSet(bytes);
    e.packed = p.size() > 4 ? p.size() - 4 : 0;
    if (p.empty()) e.packed = guildtabs::kEmblemMost + 1;  // past the server's (or not packed at all)
    return e;
}

std::vector<uint32_t> emblemPixels(const std::string& file, int side) {
    if (side <= 0 || file.size() < 2) return {};
    std::string bmp;
    if (file[0] == 'B' && file[1] == 'M') {
        bmp = file;
    } else {  // packed: an emblem's BMP is a few KB (24 x 24 at 24 bits 1782 bytes), at most 64 x 64 at 32
        std::vector<unsigned char> out(64 * 1024);
        unsigned long len = static_cast<unsigned long>(out.size());
        if (client_libs::zlibUncompress(out.data(), &len, reinterpret_cast<const unsigned char*>(file.data()),
                                        static_cast<unsigned long>(file.size())) != 0)
            return {};
        bmp.assign(reinterpret_cast<const char*>(out.data()), len);
    }
    std::vector<uint32_t> argb;
    int w = 0, h = 0;
    if (!pack::decodeBmp(reinterpret_cast<const uint8_t*>(bmp.data()), bmp.size(), argb, w, h) || w <= 0 || h <= 0 ||
        w > 256 || h > 256)
        return {};
    std::vector<uint32_t> px(size_t(side) * size_t(side), 0u);
    for (int y = 0; y < side; ++y)
        for (int x = 0; x < side; ++x) {
            const uint32_t c = argb[size_t(y * h / side) * size_t(w) + size_t(x * w / side)];
            const uint32_t r = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, b = c & 0xFF;
            px[size_t(y) * size_t(side) + size_t(x)] = r >= 0xF8 && g <= 0x08 && b >= 0xF8 ? 0u : (c | 0xFF000000u);
        }
    return px;
}

}  // namespace uagfx::guildcard
