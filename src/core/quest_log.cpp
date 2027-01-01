#include "core/quest_log.hpp"

#include <algorithm>

#include "core/item_window.hpp"
#include "core/quest_towns.hpp"
#include "core/settings/strings.hpp"

namespace uagfx::questlog {
namespace {

using settings::Lang;
using settings::Text;

int langOf(Lang l) { return l == Lang::Ru ? refquests::Ru : l == Lang::En ? refquests::En : refquests::Uk; }

const refquests::Quest* cardOf(const std::vector<refquests::Quest>& quests, const std::string& slug) {
    for (const refquests::Quest& q : quests)
        if (q.slug == slug) return &q;
    return nullptr;
}

std::string titleOf(const questprogress::State& s, const refquests::Quest* card, int ql) {
    if (const std::string& own = refquests::textOf(s.title, ql); !own.empty()) return own;
    if (card)
        if (const std::string& t = refquests::textOf(card->title, ql); !t.empty()) return t;
    return s.slug;
}

void add(std::string& to, const std::string& words) { to += (to.empty() || words.empty() ? "" : " ") + words; }

}  // namespace

Words split(const std::string& step) {
    std::string s = step;
    while (!s.empty() && (s.back() == ' ' || s.back() == '\n')) s.pop_back();
    if (!s.empty() && s.back() == ']') {  // the place: told by its own line
        const size_t at = s.rfind('[');
        if (at != std::string::npos) s.erase(at);
        while (!s.empty() && s.back() == ' ') s.pop_back();
    }
    const size_t dot = s.find(". ");
    Words w;
    w.title = s.substr(0, dot);
    if (dot != std::string::npos) w.text = s.substr(dot + 2);
    else if (!w.title.empty() && w.title.back() == '.') w.title.pop_back();
    return w;
}

std::vector<Entry> entries(const std::vector<questprogress::State>& states,
                           const std::vector<refquests::Quest>& quests, Lang l) {
    const auto say = [l](Text t) { return std::string(settings::tr(l, t)); };
    const int ql = langOf(l);
    std::vector<Entry> out;
    for (const questprogress::State& s : states) {
        const refquests::Quest* card = cardOf(quests, s.card);
        Entry e;
        e.tab = s.done ? Tab::Done : s.started ? Tab::Now : Tab::New;
        e.slug = s.slug;
        e.card = card ? s.card : std::string();
        e.title = titleOf(s, card, ql);
        e.step = s.step, e.steps = s.steps;
        e.percent = s.done ? 100 : e.tab == Tab::New || s.steps <= 0
                                 ? 0
                                 : std::clamp(100 * (s.step - 1) / s.steps, 0, 100);
        e.npc = s.npc, e.map = s.map, e.x = s.x, e.y = s.y;
        e.way = !s.done && !s.stuck && s.after.empty() && !s.map.empty() && s.x >= 0 && s.y >= 0;
        if (e.tab == Tab::Now) {
            e.over = e.title + " \xC2\xB7 " +
                     settings::fmt(say(Text::QuestsStep), {std::to_string(s.step), std::to_string(s.steps)});
            std::string words = refquests::textOf(s.text, ql);
            if (words.empty() && card) {
                const std::vector<std::string>& steps = refquests::listOf(card->steps, ql);
                if (s.step >= 1 && size_t(s.step) <= steps.size()) words = steps[size_t(s.step - 1)];
            }
            const Words w = split(words);
            e.heading = w.title.empty() ? e.title : w.title;
            e.text = w.text;
            if (s.stuck) e.note = say(Text::QuestsStuck);
        } else {
            e.over = say(e.tab == Tab::Done ? Text::RefQuestDone : Text::RefQuestNotStarted);
            if (e.tab == Tab::New && card && card->minLevel > 0)
                e.over += " \xC2\xB7 " +
                          settings::fmt(say(Text::RefQuestLevel), {std::to_string(card->minLevel)});
            e.heading = e.title;
            if (card) e.text = refquests::textOf(card->summary, ql);
            if (e.tab == Tab::Done) {
                e.note = say(Text::QuestsDoneText);
            } else if (!s.after.empty()) {
                const questprogress::State* first = questprogress::find(states, s.after);
                e.note = settings::fmt(say(Text::QuestsAfter),
                                       {first ? titleOf(*first, cardOf(quests, first->card), ql) : s.after});
            } else if (e.way) {
                e.note = say(Text::QuestsBegin);
            }
            if (s.repeat) add(e.note, say(Text::QuestsAgain));
        }
        out.push_back(std::move(e));
    }
    return out;
}

std::vector<int> of(const std::vector<Entry>& all, Tab tab) {
    std::vector<int> out;
    for (size_t i = 0; i < all.size(); ++i)
        if (all[i].tab == tab) out.push_back(int(i));
    return out;
}

std::vector<Row> rows(const std::vector<Entry>& all, const View& view, Lang l) {
    std::string want = itemwin::lowered(view.find);
    while (!want.empty() && want.back() == ' ') want.pop_back();
    want.erase(0, std::min(want.find_first_not_of(' '), want.size()));
    const bool byTown = view.tab == Tab::New;
    std::vector<Row> found;
    for (const int i : of(all, view.tab)) {
        const Entry& e = all[size_t(i)];
        Row r;
        r.entry = i, r.name = e.title;
        if (byTown) r.town = townOf(e.map);
        if (!want.empty()) {
            const std::string town = e.map.empty() ? std::string() : townName(townOf(e.map), l);
            if (itemwin::lowered(e.title + "\n" + e.slug + "\n" + e.npc + "\n" + town).find(want) ==
                std::string::npos)
                continue;
        }
        found.push_back(std::move(r));
    }
    if (!byTown) return found;
    std::vector<Row> heads;
    for (int t = 0; t < towns(); ++t) {
        Row h;
        h.town = t, h.name = townName(t, l);
        h.count = int(std::count_if(found.begin(), found.end(), [t](const Row& r) { return r.town == t; }));
        h.open = !want.empty() || std::find(view.open.begin(), view.open.end(), t) != view.open.end();
        if (h.count > 0) heads.push_back(std::move(h));
    }
    const Lang order = l == Lang::Uk ? Lang::Ru : l;  // «І» stands before «А» in the letters' codes
    const auto place = [&view](const Row& r) { return r.town == view.here ? 0 : r.town == towns() - 1 ? 2 : 1; };
    std::stable_sort(heads.begin(), heads.end(), [&place, order](const Row& a, const Row& b) {
        if (place(a) != place(b)) return place(a) < place(b);
        return std::string(townName(a.town, order)) < townName(b.town, order);
    });
    std::vector<Row> out;
    for (const Row& h : heads) {
        out.push_back(h);
        if (!h.open) continue;
        for (const Row& r : found)
            if (r.town == h.town) out.push_back(r);
    }
    return out;
}

}  // namespace uagfx::questlog
