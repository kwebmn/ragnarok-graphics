#include "win/stash_watch.hpp"

#include <map>
#include <unordered_map>

#include "core/hotbar_panel.hpp"
#include "core/layout.hpp"
#include "core/settings/search.hpp"
#include "core/settings/strings.hpp"
#include "win/client_tables.hpp"
#include "win/collection_watch.hpp"
#include "win/code_page.hpp"
#include "win/game_camera.hpp"
#include "win/log.hpp"
#include "win/paths.hpp"
#include "win/real_ddraw.hpp"
#include "win/reference_load.hpp"
#include "win/words.hpp"

namespace uagfx::win::stashwatch {
namespace {

constexpr uint32_t kOwnAccount = 0x771F7C, kOwnGuild = 0x74B6D4;

struct State {
    bool loaded = false;
    stashbook::Book book;
    std::unordered_map<int, std::string> folded;  // the game's names, case folded
    unsigned foldedPage = 0;
    std::string lastSearch, lastLine;
    int told = 0;
};

State& state() {
    static State s;
    return s;
}

std::string path() { return layout::join(gameDir(), layout::kStash); }

void load(State& s) {
    if (s.loaded) return;
    s.loaded = true;
    std::string text;
    if (readTextFile(path(), text)) s.book = stashbook::Book::parse(text);
}

std::string ownName(unsigned codePage) {
    const std::string name = readOwnName();
    return name.empty() ? std::string() : utf8Of(widened(name, codePage));
}

// The character's own place of the kind: by its name, a storage by its account's number or its guild's
stashbook::Place ownPlace(stashbook::Kind kind, unsigned codePage) {
    const bool guild = kind == stashbook::Kind::Guild;
    if (!guild && kind != stashbook::Kind::Storage) return {kind, ownName(codePage)};
    uint32_t number = 0;
    const bool known = readGame(guild ? kOwnGuild : kOwnAccount, &number, 4) && number;
    return {kind, known ? std::to_string(number) : std::string(), ownName(codePage)};
}

}  // namespace

void note(stashbook::Kind kind, const std::vector<uagfx::itemwin::Item>& items, unsigned codePage) {
    collectionwatch::noteItems(items);  // 3.0.25-beta.22: the collection book (while [interface] collection is on)
    State& s = state();
    load(s);
    const stashbook::Place place = ownPlace(kind, codePage);
    if (place.owner.empty()) return;
    std::map<int, int> counts;
    for (const auto& it : items)
        if (it.id > 0) counts[it.id] += std::max(1, it.count);
    if (!s.book.note(place, counts)) return;
    s.lastSearch.clear();
    if (!writeFileAtomic(path(), s.book.text()) && s.told++ < 5)
        LOG_INFO("stash: %s cannot be written", path().c_str());
}

void prices(std::vector<uagfx::itemwin::Item>& items) {
    const auto live = reference::live();
    const std::string words = say(settings::Text::ItemsMarket);
    const std::string average = say(settings::Text::ItemsMarketAverage);  // 3.0.24-beta.29: from three deals
    for (auto& it : items) {
        it.market.clear();
        if (!live) continue;
        const auto m = live->market.find(it.id);
        if (m != live->market.end()) it.market = reflive::marketLine(m->second, words, average);
    }
}

std::string also(const std::string& search, unsigned codePage, const std::vector<stashbook::Kind>& shownHere) {
    State& s = state();
    if (search.empty()) return "";
    load(s);
    std::string key = search + '#' + std::to_string(int(language()));
    for (const stashbook::Kind k : shownHere) key += '#' + std::to_string(int(k));  // «Речі» and «Склад» ask in turn
    if (key == s.lastSearch) return s.lastLine;
    if (s.foldedPage != codePage || s.folded.empty()) {
        s.folded.clear();
        s.foldedPage = codePage;
        for (const auto& [id, name] : clienttables::itemNames())
            s.folded[std::atoi(id.c_str())] = settings::foldCase(utf8Of(widened(hotbar::spaced(name), codePage)));
    }
    const std::string words = settings::foldCase(search);
    std::vector<stashbook::Place> here;
    for (const stashbook::Kind k : shownHere) here.push_back(ownPlace(k, codePage));
    const auto found = s.book.find(
        [&](int id) {
            const auto n = s.folded.find(id);
            return n != s.folded.end() && n->second.find(words) != std::string::npos;
        },
        here);
    const stashbook::Texts t{say(settings::Text::StashAlso), say(settings::Text::StashStorage),
                             say(settings::Text::StashCart), say(settings::Text::StorageGuild),
                             say(settings::Text::StashOther)};
    s.lastSearch = key;
    s.lastLine = stashbook::line(
        found, t, {ownPlace(stashbook::Kind::Storage, codePage), ownPlace(stashbook::Kind::Guild, codePage)});
    if (!s.lastLine.empty() && s.told++ < 10) LOG_INFO("stash: «%s» lies elsewhere too", search.c_str());
    return s.lastLine;
}

}  // namespace uagfx::win::stashwatch
