// 3.0.29-beta.53 (the audit 31.12, task 16): what a window is drawn from, as one number (core/hash64 Key64) - another
// number, its words said again. A member it leaves out stays on the screen as it was: «Монстри карти» of «Планування»
// were the last map's while the window stood open over a warp
#include <functional>
#include <set>
#include <string>
#include <vector>

#include "core/equip_window.hpp"
#include "core/guild_card.hpp"
#include "core/hash64.hpp"
#include "core/shop_window.hpp"
#include "core/skill_window.hpp"
#include "core/stat_window.hpp"
#include "core/trade_window.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {

template <class T>
using Changes = std::vector<std::function<void(T&)>>;

// How many of the changes, each made alone, give the number of what was there or of another change
template <class T>
int unseen(const T& as, const Changes<T>& changes) {
    std::set<uint64_t> keys = {keyOf(as)};
    for (const auto& change : changes) {
        T other = as;
        change(other);
        keys.insert(keyOf(other));
    }
    return int(changes.size() + 1 - keys.size());
}

// Every place of an array of its own
template <class T, class Each>
void eachOf(Changes<T>& to, int count, const Each& change) {
    for (int i = 0; i < count; ++i) to.push_back([change, i](T& t) { change(t, i); });
}

const panel::Picture& picture() {
    static const panel::Picture p;
    return p;
}

}  // namespace

TEST(key64_counts_an_array_by_its_values) {
    const int a[3] = {1, 2, 3}, b[3] = {1, 2, 4};
    const bool on[2] = {true, false}, off[2] = {false, true};
    CHECK_EQ(Key64().add(a).value(), Key64().all(1, 2, 3).value());
    CHECK(Key64().add(a).value() != Key64().add(b).value());
    CHECK(Key64().add(on).value() != Key64().add(off).value());
    CHECK_EQ(Key64().add("words").value(), Key64().add(std::string("words")).value());  // letters are words
}

TEST(window_keys_the_stats_of_a_character) {
    using D = statwin::Data;
    Changes<D> all = {
        [](D& d) { d.free = 900; },      [](D& d) { d.atk = 901; },        [](D& d) { d.atk2 = 902; },
        [](D& d) { d.matkMin = 903; },   [](D& d) { d.matkMax = 904; },    [](D& d) { d.hit = 905; },
        [](D& d) { d.crit = 906; },      [](D& d) { d.def = 907; },        [](D& d) { d.def2 = 908; },
        [](D& d) { d.mdef = 909; },      [](D& d) { d.mdef2 = 910; },      [](D& d) { d.flee = 911; },
        [](D& d) { d.flee2 = 912; },     [](D& d) { d.aspd = 913; },       [](D& d) { d.job = 914; },
        [](D& d) { d.baseLevel = 915; }, [](D& d) { d.jobLevel = 916; },   [](D& d) { d.hpMost = 917; },
        [](D& d) { d.spMost = 918; },    [](D& d) { d.weight = 919; },     [](D& d) { d.weightMost = 920; },
        [](D& d) { d.weapon = 921; },    [](D& d) { d.other = 922; },      [](D& d) { d.map = "prontera"; },
        [](D& d) { d.mapMobs.push_back({1002, 1, 50, "Poring"}); },
        [](D& d) { d.mapMobs.push_back({1063, 1, 50, "Poring"}); },
        [](D& d) { d.mapMobs.push_back({1002, 3, 50, "Poring"}); },
        [](D& d) { d.mapMobs.push_back({1002, 1, 60, "Poring"}); },
        [](D& d) { d.mapMobs.push_back({1002, 1, 50, "Lunatic"}); },
    };
    eachOf(all, statwin::kStats, [](D& d, int i) { d.base[i] = 7; });
    eachOf(all, statwin::kStats, [](D& d, int i) { d.bonus[i] = 7; });
    eachOf(all, statwin::kStats, [](D& d, int i) { d.need[i] = 7; });
    eachOf(all, statwin::kPlanBuffs, [](D& d, int i) { d.learned[i] = 7; });
    eachOf(all, statwin::kPlanBuffs, [](D& d, int i) { d.buffNow[i] = true; });
    CHECK_EQ(unseen(D{}, all), 0);
}

TEST(window_keys_what_the_stats_show) {
    using S = statwin::Show;
    Changes<S> all = {
        [](S& s) { s.hoverRow = 40; },    [](S& s) { s.hoverPlus = 41; },      [](S& s) { s.selected = 42; },
        [](S& s) { s.hoverBattle = 43; }, [](S& s) { s.pinnedBattle = 44; },   [](S& s) { s.hoverTab = 45; },
        [](S& s) { s.hoverArrow = 46; },  [](S& s) { s.hoverPlan = 47; },      [](S& s) { s.hoverPlanIndex = 48; },
        [](S& s) { s.plan.level = 49; },  [](S& s) { s.aspdGoal = 50; },       [](S& s) { s.hoverClose = true; },
        [](S& s) { s.lastItem = 51; },
    };
    eachOf(all, statwin::kStats, [](S& s, int i) { s.plan.base[i] = 7; });
    eachOf(all, statwin::kPlanBuffs, [](S& s, int i) { s.plan.buffs[i] = 1; });
    eachOf(all, statwin::kPlanBuffs, [](S& s, int i) { s.buffOn[i] = true; });
    CHECK_EQ(unseen(S{}, all), 0);
}

TEST(window_keys_a_side_of_the_trade) {
    using S = tradewin::Side;
    Changes<S> all = {[](S& s) { s.zeny = 5000000000; }, [](S& s) { s.zeny = 5; }, [](S& s) { s.ready = true; }};
    eachOf(all, tradewin::kSlots, [](S& s, int i) { s.slots[i].id = 501; });
    eachOf(all, tradewin::kSlots, [](S& s, int i) { s.slots[i].count = 3; });
    eachOf(all, tradewin::kSlots, [](S& s, int i) { s.slots[i].refine = 7; });
    eachOf(all, tradewin::kSlots, [](S& s, int i) { s.slots[i].identified = false; });
    eachOf(all, tradewin::kSlots, [](S& s, int i) { s.slots[i].name = "Jur [3]"; });
    eachOf(all, tradewin::kSlots, [](S& s, int i) { s.slots[i].icon = &picture(); });
    CHECK_EQ(unseen(S{}, all), 0);
}

TEST(window_keys_what_the_trade_shows) {
    using S = tradewin::Show;
    Changes<S> all = {
        [](S& s) { s.hover = 4; },         [](S& s) { s.hoverButton = 1; }, [](S& s) { s.hoverClose = true; },
        [](S& s) { s.tip = false; },       [](S& s) { s.typing = true; },   [](S& s) { s.typed = "100"; },
        [](S& s) { s.traded = true; },     [](S& s) { s.dropping = true; }, [](S& s) { s.late.zeny = true; },
        [](S& s) { s.typing = true, s.caretOn = false; },
    };
    eachOf(all, tradewin::kSlots, [](S& s, int i) { s.late.slots[i] = true; });
    CHECK_EQ(unseen(S{}, all), 0);
    S blinks;  // the caret of a field without the keys is not on the screen
    blinks.caretOn = false;
    CHECK_EQ(keyOf(blinks), keyOf(S{}));
}

TEST(window_keys_the_trades_words) {
    using T = tradewin::Texts;
    CHECK_EQ(unseen(T{}, Changes<T>{
                             [](T& t) { t.title = "a"; }, [](T& t) { t.partner = "a"; }, [](T& t) { t.you = "a"; },
                             [](T& t) { t.zeny = "a"; }, [](T& t) { t.ready = "a"; }, [](T& t) { t.trade = "a"; },
                             [](T& t) { t.cancel = "a"; }, [](T& t) { t.late = "a"; }, [](T& t) { t.hint = "a"; },
                             [](T& t) { t.info = "a"; }, [](T& t) { t.refused = "a"; }}),
             0);
}

TEST(window_keys_what_is_worn) {
    using D = equipwin::Data;
    Changes<D> all = {
        [](D& d) { d.figure = &picture(); },
        [](D& d) { d.figureMade = 9; },
        [](D& d) { d.turns = true; },
        [](D& d) { d.mount = equipwin::Mount::Falcon; },
        [](D& d) { d.setsNote = "a"; },
        [](D& d) { d.picks.push_back({3, 1201, 0, 2, "Knife", nullptr}); },
        [](D& d) { d.picks.push_back({4, 1201, 0, 2, "Knife", nullptr}); },
        [](D& d) { d.picks.push_back({3, 1202, 0, 2, "Knife", nullptr}); },
        [](D& d) { d.picks.push_back({3, 1201, 7, 2, "Knife", nullptr}); },
        [](D& d) { d.picks.push_back({3, 1201, 0, 0x22, "Knife", nullptr}); },
        [](D& d) { d.picks.push_back({3, 1201, 0, 2, "Knife [3]", nullptr}); },
        [](D& d) { d.picks.push_back({3, 1201, 0, 2, "Knife", &picture()}); },
    };
    const auto worn = [&all](auto change) {
        eachOf(all, equipwin::kSlots, [change](D& d, int i) { change(d.slots[i]); });
    };
    using W = equipwin::Worn;
    worn([](W& w) { w.index = 3; });
    worn([](W& w) { w.id = 1201; });
    worn([](W& w) { w.refine = 7; });
    worn([](W& w) { w.slots = 2; });
    worn([](W& w) { w.count = 90; });
    worn([](W& w) { w.location = 0x22; });
    worn([](W& w) { w.cards[0] = 4001; });
    worn([](W& w) { w.cards[3] = 4001; });
    worn([](W& w) { w.identified = false; });
    worn([](W& w) { w.spill = true; });
    worn([](W& w) { w.name = "Knife"; });
    worn([](W& w) { w.icon = &picture(); });
    worn([](W& w) { w.element = 5; });
    worn([](W& w) { w.chance = "60 %"; });
    eachOf(all, equipwin::kSetRows, [](D& d, int i) { d.sets[i].icons.push_back(&picture()); });
    eachOf(all, equipwin::kSetRows, [](D& d, int i) { d.sets[i].things = "Knife"; });
    eachOf(all, equipwin::kSetRows, [](D& d, int i) { d.sets[i].kept = true; });
    eachOf(all, equipwin::kSetRows, [](D& d, int i) { d.sets[i].worn = true; });
    CHECK_EQ(unseen(D{}, all), 0);
}

TEST(window_keys_what_the_gears_window_shows) {
    using S = equipwin::Show;
    using equipwin::Part;
    const Changes<S> all = {
        [](S& s) { s.hover.part = Part::Slot; }, [](S& s) { s.hover = {Part::Slot, 4}; },
        [](S& s) { s.hover = {Part::Pick, 4}; }, [](S& s) { s.focus = 4; },
        [](S& s) { s.pad = true; },              [](S& s) { s.sony = true; },
        [](S& s) { s.keys = true; },             [](S& s) { s.picking = 4; },
        [](S& s) { s.pickFocus = 4; },           [](S& s) { s.dropFits = 4; },
        [](S& s) { s.asked = true; },
    };
    CHECK_EQ(unseen(S{}, all), 0);
}

TEST(window_keys_the_skills) {
    using D = skillwin::Data;
    using K = skillwin::Skill;
    D d;
    d.tabs.resize(2);
    d.tabs[1].skills.resize(2);
    Changes<D> all = {
        [](D& x) { x.points = 3; },
        [](D& x) { x.notice = "Basic Skill 9"; },
        [](D& x) { x.tabs.pop_back(); },
        [](D& x) { x.tabs[1].name = "Knight"; },
        [](D& x) { x.tabs[1].choices = {"Knight"}; },
        [](D& x) { x.tabs[1].choices = {"Knight", "Crusader"}; },
        [](D& x) { x.tabs[1].chosen = 1; },
        [](D& x) { x.tabs[1].skills.pop_back(); },
    };
    const std::function<void(K&)> ofSkill[] = {
        [](K& k) { k.id = 101; },
        [](K& k) { k.name = "Bash"; },
        [](K& k) { k.aegis = "SM_BASH"; },
        [](K& k) { k.needs = "Bash 5"; },
        [](K& k) { k.type = 102; },
        [](K& k) { k.level = 103; },
        [](K& k) { k.most = 104; },
        [](K& k) { k.use = 105; },
        [](K& k) { k.sp = 106; },
        [](K& k) { k.range = 107; },
        [](K& k) { k.up = true; },
        [](K& k) { k.lock = skillwin::Lock::Quest; },
        [](K& k) { k.lockJob = "Swordsman"; },
        [](K& k) { k.req = {{5, 5}}; },
        [](K& k) { k.target = 108; },
        [](K& k) { k.spLevels = {15}; },
        [](K& k) { k.desc = {"A blow."}; },
        [](K& k) { k.icon = &picture(); },
        [](K& k) { k.sent = true; },
    };
    for (const auto& change : ofSkill) all.push_back([change](D& x) { change(x.tabs[1].skills[1]); });
    CHECK_EQ(unseen(d, all), 0);
}

TEST(window_keys_what_the_skills_window_shows) {
    using S = skillwin::Show;
    using skillwin::Part;
    const Changes<S> all = {
        [](S& s) { s.rows = 12; },      [](S& s) { s.tab = 2; },           [](S& s) { s.scroll = 3; },
        [](S& s) { s.focus = 4; },      [](S& s) { s.pad = true; },        [](S& s) { s.sony = true; },
        [](S& s) { s.keys = true; },    [](S& s) { s.tree = true; },       [](S& s) { s.treeX = 5; },
        [](S& s) { s.treeY = 6; },      [](S& s) { s.plan = true; },       [](S& s) { s.applying = true; },
        [](S& s) { s.hover.part = Part::Row; }, [](S& s) { s.hover = {Part::Row, 1}; },
        [](S& s) { s.hover = {Part::Plus, 1}; },
    };
    CHECK_EQ(unseen(S{}, all), 0);
}

TEST(window_keys_the_npcs_shop) {
    using D = shopwin::Data;
    D d;
    d.wares.resize(2);
    d.cart = {{0, 1}};
    CHECK_EQ(unseen(d, Changes<D>{
        [](D& o) { o.tab = shopwin::Tab::Sell; },
        [](D& o) { o.name = "Tool Dealer"; },
        [](D& o) { o.place = "prontera"; },
        [](D& o) { o.zeny = 901; },
        [](D& o) { o.weight = 902; },
        [](D& o) { o.weightMost = 903; },
        [](D& o) { o.waiting = true; },
        [](D& o) { o.wares.emplace_back(); },
        [](D& o) { o.wares[1].id = 904; },
        [](D& o) { o.wares[1].price = 905; },
        [](D& o) { o.wares[1].weight = 906; },
        [](D& o) { o.wares[1].count = 907; },
        [](D& o) { o.wares[1].refine = 908; },
        [](D& o) { o.wares[1].identified = false; },
        [](D& o) { o.wares[1].name = "Red Potion"; },
        [](D& o) { o.wares[1].icon = &picture(); },
        [](D& o) { o.wares[1].type = 909; },
        [](D& o) { o.wares[1].cards = 910; },
        [](D& o) { o.wares[1].place = 911; },
        [](D& o) { o.cart.push_back({1, 1}); },
        [](D& o) { o.cart[0].ware = 1; },
        [](D& o) { o.cart[0].amount = 912; },
    }), 0);
}

TEST(window_keys_what_the_shop_shows) {
    using S = shopwin::Show;
    CHECK_EQ(unseen(S{}, Changes<S>{
        [](S& s) { s.over.part = shopwin::Part::Ware; },
        [](S& s) { s.over.index = 901; },
        [](S& s) { s.rows = 902; },
        [](S& s) { s.scroll = 903; },
        [](S& s) { s.cartScroll = 904; },
        [](S& s) { s.typing = true; },
        [](S& s) { s.caretOn = true; },
        [](S& s) { s.search.text = "wing"; },
        [](S& s) { s.search.all = true; },
        [](S& s) { s.pad = true; },
        [](S& s) { s.sony = true; },
        [](S& s) { s.keys = true; },
        [](S& s) { s.cartFocus = true; },
        [](S& s) { s.framed = true; },
        [](S& s) { s.ware = 905; },
        [](S& s) { s.line = 906; },
        [](S& s) { s.edit.ware = 907; },
        [](S& s) { s.edit.digits = "12"; },
        [](S& s) { s.edit.before = 908; },
        [](S& s) { s.said = "a card in it"; },
    }), 0);
}

TEST(window_keys_a_guild) {
    using I = guildcard::Info;
    CHECK_EQ(unseen(I{}, Changes<I>{
        [](I& g) { g.name = "Bastion"; },
        [](I& g) { g.master = "Bastion's"; },
        [](I& g) { g.territory = "Two Castles"; },
        [](I& g) { g.level = 901; },
        [](I& g) { g.members = 902; },
        [](I& g) { g.most = 903; },
        [](I& g) { g.average = 904; },
        [](I& g) { g.tax = 905; },
        [](I& g) { g.exp = 906; },
        [](I& g) { g.nextExp = 907; },
    }), 0);
    using M = std::vector<guildcard::Member>;
    CHECK_EQ(unseen(M(2), Changes<M>{
        [](M& m) { m.emplace_back(); },
        [](M& m) { m[1].name = "Oren"; },
        [](M& m) { m[1].title = "Captain"; },
        [](M& m) { m[1].job = "Hunter"; },
        [](M& m) { m[1].level = 901; },
        [](M& m) { m[1].online = true; },
        [](M& m) { m[1].account = 902; },
        [](M& m) { m[1].character = 903; },
    }), 0);
    using R = std::vector<guildskills::Row>;  // a wait within the same second: the same words
    CHECK_EQ(unseen(R(2), Changes<R>{
        [](R& r) { r.emplace_back(); },
        [](R& r) { r[1].id = 901; },
        [](R& r) { r[1].level = 902; },
        [](R& r) { r[1].locked = true; },
        [](R& r) { r[1].plus = true; },
        [](R& r) { r[1].usable = true; },
        [](R& r) { r[1].coolMs = 61000; },
    }), 0);
    R waiting(1), later(1);
    waiting[0].coolMs = 60990, later[0].coolMs = 60010;
    CHECK_EQ(guildskills::keyOf(waiting), guildskills::keyOf(later));
}

TEST(window_keys_what_the_guilds_window_shows) {
    using S = guildcard::Show;
    using namespace guildcard;
    Changes<S> all = {
        [](S& s) { s.tab = Tab::Notice; },          [](S& s) { s.rights = 0x57; },
        [](S& s) { s.pad = true; },                 [](S& s) { s.sony = true; },
        [](S& s) { s.skill = 10011; },              [](S& s) { s.member = 901; },
        [](S& s) { s.position = 902; },             [](S& s) { s.expelled = 903; },
        [](S& s) { s.hover.part = Part::Member; },  [](S& s) { s.hover.index = 904; },
        [](S& s) { s.editing = true; },             [](S& s) { s.subject = "To all"; },
        [](S& s) { s.body = "Tonight"; },           [](S& s) { s.field = 1; },
        [](S& s) { s.caret = false; },              [](S& s) { s.search = "or"; },
        [](S& s) { s.typing = true; },              [](S& s) { s.all = true; },
        [](S& s) { s.sort = Sort::Given; },         [](S& s) { s.coolMs = 61000; },
        [](S& s) { s.me = "Oren"; },                [](S& s) { s.picking = true; },
        [](S& s) { s.ask = Ask::Expel; },           [](S& s) { s.asked = 905; },
        [](S& s) { s.reason = "away"; },            [](S& s) { s.unfolded = true; },
        [](S& s) { s.emblems = true; },             [](S& s) { s.pos.id = 3; },
        [](S& s) { s.pos.name = "Captain"; },       [](S& s) { s.pos.invite = true; },
        [](S& s) { s.pos.expel = true; },           [](S& s) { s.pos.tax = 906; },
        [](S& s) { s.pos.field = 1; },
    };
    eachOf(all, kTabs, [](S& s, int i) { s.first[i] = 7; });
    CHECK_EQ(unseen(S{}, all), 0);
}
