#include "core/reference_index.hpp"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <tuple>

#include "core/json.hpp"
#include "core/settings/search.hpp"
#include "core/text.hpp"
#include "miniz.h"

namespace uagfx::refindex {
namespace {

using text::lower;

bool has(const std::string& s, std::initializer_list<const char*> words) {
    for (const char* w : words)
        if (s.find(w) != std::string::npos) return true;
    return false;
}

using text::trim;

}  // namespace

bool gunzip(const std::string& gz, std::string& out) {
    const auto* p = reinterpret_cast<const unsigned char*>(gz.data());
    const size_t n = gz.size();
    if (n < 18 || p[0] != 0x1F || p[1] != 0x8B || p[2] != 8) return false;  // deflate only
    const unsigned flags = p[3];
    size_t at = 10;
    if (flags & 4) {  // FEXTRA
        if (at + 2 > n) return false;
        at += 2 + size_t(p[at] | (p[at + 1] << 8));
    }
    for (unsigned f : {8u, 16u}) {  // FNAME, FCOMMENT: zero-ended
        if (!(flags & f)) continue;
        while (at < n && p[at]) ++at;
        ++at;
    }
    if (flags & 2) at += 2;  // FHCRC
    if (at + 8 > n) return false;
    auto le32 = [&](size_t i) { return uint32_t(p[i]) | uint32_t(p[i + 1]) << 8 | uint32_t(p[i + 2]) << 16 |
                                       uint32_t(p[i + 3]) << 24; };
    const uint32_t size = le32(n - 4), crc = le32(n - 8);
    if (size > (64u << 20)) return false;  // not a pack of ours
    std::string data(size, '\0');
    const size_t got = tinfl_decompress_mem_to_mem(data.data(), data.size(), p + at, n - 8 - at, 0);
    if (got == TINFL_DECOMPRESS_MEM_TO_MEM_FAILED || got != size) return false;
    if (mz_crc32(MZ_CRC32_INIT, reinterpret_cast<const unsigned char*>(data.data()), data.size()) != crc) return false;
    out.swap(data);
    return true;
}

NpcKind kindOf(const std::string& name) {
    const std::string n = lower(name);
    if (has(n, {"kafra"})) return NpcKind::Kafra;
    if (has(n, {"heal", "priest", "nurse", "forgetful"})) return NpcKind::Healer;
    if (has(n, {"tool", "item", "dealer", "merchant", "trader", "shop"})) return NpcKind::Tool;
    if (has(n, {"weapon", "blacksmith", "smith", "forge"})) return NpcKind::Weapon;
    if (has(n, {"armor", "armour"})) return NpcKind::Armor;
    if (has(n, {"inn", "innkeeper", "bed", "hotel"})) return NpcKind::Inn;
    if (has(n, {"guide", "info", "wanderer", "signpost", "guard", "soldier"})) return NpcKind::Guide;
    if (has(n, {"job", "master", "guru", "teacher", "trainer"})) return NpcKind::Job;
    if (has(n, {"warp", "airship", "airport", "ship", "boat", "sailor", "captain"})) return NpcKind::Warp;
    return NpcKind::Other;
}

NpcKind kindOfFolder(const std::string& folder, const std::string& name) {
    static const std::pair<const char*, NpcKind> kWords[] = {
        {"kafra", NpcKind::Kafra}, {"quest", NpcKind::Quest}, {"city", NpcKind::City}, {"custom", NpcKind::Custom},
        {"guild", NpcKind::Guild}, {"job", NpcKind::Job}, {"guide", NpcKind::Guide}, {"event", NpcKind::Event},
        {"ferry", NpcKind::Warp},
    };
    for (const auto& [word, kind] : kWords)
        if (folder == word) return kind;
    if (folder == "merchant") {  // a shop by its name's words, else a tool dealer's
        const NpcKind k = kindOf(name);
        const bool shop = k == NpcKind::Healer || k == NpcKind::Weapon || k == NpcKind::Armor || k == NpcKind::Inn;
        return shop ? k : NpcKind::Tool;
    }
    if (folder == "other") return NpcKind::Other;
    return kindOf(name);
}

NpcGroup groupOf(NpcKind k) {
    switch (k) {
        case NpcKind::Kafra: return NpcGroup::Kafra;
        case NpcKind::Healer:
        case NpcKind::Tool:
        case NpcKind::Weapon:
        case NpcKind::Armor:
        case NpcKind::Inn: return NpcGroup::Merchant;
        case NpcKind::Guide: return NpcGroup::Guide;
        case NpcKind::Job: return NpcGroup::Job;
        case NpcKind::Warp: return NpcGroup::Ferry;
        case NpcKind::Quest: return NpcGroup::Quest;
        case NpcKind::City: return NpcGroup::City;
        case NpcKind::Custom: return NpcGroup::Custom;
        case NpcKind::Guild: return NpcGroup::Guild;
        case NpcKind::Event: return NpcGroup::Event;
        case NpcKind::Other: break;
    }
    return NpcGroup::Other;
}

const char* letterOf(NpcKind k) {
    switch (groupOf(k)) {
        case NpcGroup::Kafra: return "K";
        case NpcGroup::Merchant: return "$";
        case NpcGroup::Quest: return "!";
        default: return "";
    }
}

// 3.0.18-beta.240 (the owner 13.11: «меньше цветов, буквы в точках»): five groups by colour, the rest grey
uint32_t colorOf(NpcKind k) {
    switch (groupOf(k)) {
        case NpcGroup::Kafra: return 0xE0447C;
        case NpcGroup::Merchant: return 0x3B8AE0;
        case NpcGroup::Quest: return 0xF08C00;
        case NpcGroup::Custom: return 0xB44FD6;
        case NpcGroup::Guide: return 0xF2C94C;
        default: return 0x7D8694;
    }
}

namespace {

int at(const json::Value& a, size_t i, int fallback = 0) { return int(a[i].asInt(fallback)); }

// 3.0.18-beta.239 (the owner's review of 13.11: Apple's droppers showed Hugeling eight times): a monster's entries of
// one thing and kind as one drop - each entry rolls apart (the server's mob_dead), so together 1 - (1 - a)(1 - b)...
std::vector<Drop> mergedDrops(std::vector<Drop> in) {
    std::vector<Drop> out;
    for (Drop& d : in) {
        const auto same = std::find_if(out.begin(), out.end(),
                                       [&](const Drop& o) { return o.item == d.item && o.kind == d.kind; });
        if (same == out.end()) {
            out.push_back(std::move(d));
            continue;
        }
        if (same->parts.empty()) same->parts.push_back(same->rate);
        same->parts.push_back(d.rate);
        double keep = 1;
        for (const int p : same->parts) keep *= 1 - std::clamp(p, 0, 10000) / 10000.0;
        same->rate = int(std::lround((1 - keep) * 10000));
    }
    return out;
}

void readMobs(const json::Value& v, Index& ix) {
    // {id: [name, lv, hp, exp, jexp, size, race, ele, ele lv, boss, drops, mvp drops, card | null, sprite]} - the
    // sprite's name the site's newer packs have (3.0.11-beta.14)
    for (const auto& m : v["mobs"].members()) {
        const int id = std::atoi(m.first.c_str());
        const json::Value& a = m.second;
        if (id <= 0 || a.items().size() < 10) continue;
        Mob mob;
        mob.name = a[size_t(0)].asString();
        mob.lv = at(a, 1);
        mob.hp = at(a, 2);
        mob.baseExp = at(a, 3);
        mob.jobExp = at(a, 4);
        mob.size = at(a, 5);
        mob.race = at(a, 6);
        mob.element = at(a, 7);
        mob.elementLv = std::max(1, at(a, 8, 1));
        mob.boss = at(a, 9) != 0;
        for (uint8_t kind = 0; kind < 2; ++kind)
            for (const json::Value& d : a[size_t(10 + kind)].items())
                if (at(d, 0) > 0) mob.drops.push_back(Drop{at(d, 0), at(d, 1), kind, {}});
        if (a[size_t(12)].type() == json::Value::Array && at(a[size_t(12)], 0) > 0)
            mob.drops.push_back(Drop{at(a[size_t(12)], 0), at(a[size_t(12)], 1), 2, {}});
        mob.drops = mergedDrops(std::move(mob.drops));  // 3.0.18-beta.239
        if (a.items().size() > 13) mob.sprite = lower(a[size_t(13)].asString());
        if (a.items().size() > 14) {  // 3.0.11-beta.28: kRO's name - the site's newer packs, "" when the same
            mob.other = a[size_t(14)].asString();
            std::string same = lower(mob.other);
            std::replace(same.begin(), same.end(), '_', ' ');
            if (same == lower(mob.name)) mob.other.clear();
        }
        // 3.0.18-beta.253: [atk1, atk2, def, mdef, str, agi, vit, int, dex, luk, range, speed, adelay, mode]
        if (a.items().size() > 15 && a[size_t(15)].type() == json::Value::Array &&
            a[size_t(15)].items().size() >= 14) {
            const json::Value& s = a[size_t(15)];
            Mob::Stats& st = mob.stats;
            st.has = true;
            st.atkMin = at(s, 0), st.atkMax = at(s, 1), st.def = at(s, 2), st.mdef = at(s, 3);
            st.str = at(s, 4), st.agi = at(s, 5), st.vit = at(s, 6), st.intel = at(s, 7), st.dex = at(s, 8);
            st.luk = at(s, 9), st.range = at(s, 10), st.speed = at(s, 11), st.attackDelay = at(s, 12);
            st.mode = at(s, 13);
        }
        if (a.items().size() > 16) mob.inGame = at(a, 16) != 0 ? 1 : 0;  // 3.0.19-beta.3: the site's word
        ix.mobs[id] = std::move(mob);
    }
}

void readItems(const json::Value& v, Index& ix) {  // {id: [name, aegis, type, buy, weight, slots, loc]}
    for (const auto& m : v["items"].members()) {
        const int id = std::atoi(m.first.c_str());
        const json::Value& a = m.second;
        if (id <= 0 || a.items().size() < 6) continue;
        Item item{a[size_t(0)].asString(), a[size_t(1)].asString(), at(a, 2), at(a, 3), at(a, 4), at(a, 5)};
        // 3.0.18-beta.253: [atk, def, weapon level, equip level] - the site's newer packs
        if (a.items().size() > 7 && a[size_t(7)].type() == json::Value::Array && a[size_t(7)].items().size() >= 4) {
            const json::Value& s = a[size_t(7)];
            item.hasStats = true;
            item.atk = at(s, 0), item.def = at(s, 1), item.weaponLv = at(s, 2), item.equipLv = at(s, 3);
        }
        if (a.items().size() > 8) item.inGame = at(a, 8) != 0 ? 1 : 0;  // 3.0.19-beta.3: the site's word
        ix.items[id] = std::move(item);
    }
}

// What refers to what: each list in the order a card shows it
void link(Index& ix) {
    for (const auto& m : ix.maps)  // the monsters met on maps first: the droppers are theirs
        for (const MobOnMap& o : m.second.mobs) ix.spawnsOf[o.id].push_back(Where{m.first, o.count, o.respawnMs});
    for (auto& w : ix.spawnsOf)
        std::sort(w.second.begin(), w.second.end(), [](const Where& a, const Where& b) {
            return a.count != b.count ? a.count > b.count : a.map < b.map;
        });
    // 3.0.18-beta.250 (the owner: «убери мобов которых нету на картах, они отвлекают»): an item's droppers are the
    // monsters met on maps - an event's copy or a summon dropping it too left out (their cards stay)
    for (const auto& m : ix.mobs)
        if (inGame(ix, m.first))  // 3.0.19-beta.3: the site's word when it has one
            for (const Drop& d : m.second.drops)
                ix.droppedBy[d.item].push_back(Source{m.first, d.rate, d.kind, d.parts});
    for (auto& d : ix.droppedBy)
        std::sort(d.second.begin(), d.second.end(), [&](const Source& a, const Source& b) {
            if (a.rate != b.rate) return a.rate > b.rate;
            return ix.mobs[a.mob].name < ix.mobs[b.mob].name;
        });
    for (size_t s = 0; s < ix.shops.size(); ++s)
        for (const auto& it : ix.shops[s].items) ix.soldAt[it.first].emplace_back(int(s), it.second);
    for (auto& s : ix.soldAt)
        std::stable_sort(s.second.begin(), s.second.end(),
                         [](const auto& a, const auto& b) { return a.second < b.second; });
    for (size_t c = 0; c < ix.craft.size(); ++c) {
        ix.craftOf[ix.craft[c].item].push_back(int(c));
        for (const auto& mat : ix.craft[c].mats) ix.usedIn[mat.first].push_back(int(c));
    }
}

}  // namespace

bool build(const std::string& text, Index& out) {
    json::Value v;
    std::string error;
    if (!json::parse(text, v, error) || v.type() != json::Value::Object || v["v"].asInt(0) != 1) return false;
    Index ix;
    ix.data = v["data"].asInt(0);
    ix.commit = v["commit"].asString();
    ix.date = v["date"].asString();
    readMobs(v, ix);
    readItems(v, ix);
    for (const auto& m : v["spawns"].members()) {  // {map: [[mob, count, x, y, xs, ys, respawn ms]]}
        MapHints& h = ix.maps[m.first];
        for (const json::Value& s : m.second.items()) {
            const int id = int(s[size_t(0)].asInt(0));
            if (!ix.mobs.count(id)) continue;  // not one the site lists
            auto it = std::find_if(h.mobs.begin(), h.mobs.end(), [&](const MobOnMap& o) { return o.id == id; });
            if (it == h.mobs.end()) it = h.mobs.insert(h.mobs.end(), MobOnMap{id, 0, 0});
            it->count += int(s[size_t(1)].asInt(0));
            it->respawnMs = std::max(it->respawnMs, int(s[size_t(6)].asInt(0)));
            // 3.0.18-beta.240: an area of the map (its centre and half sizes) - the map's monster zone
            const int zx = at(s, 2), zy = at(s, 3), rx = at(s, 4), ry = at(s, 5);
            if ((zx > 0 || zy > 0) && (rx > 0 || ry > 0))
                h.zones.push_back(Zone{id, int(s[size_t(1)].asInt(0)), zx, zy, rx, ry});
        }
    }
    for (const json::Value& r : v["routes"].items()) {  // [map, x, y, dest, dx, dy, kind w|k|s, name, price, flags]
        const std::string map = r[size_t(0)].asString(), dest = r[size_t(3)].asString(), kind = r[size_t(6)].asString();
        if (map.empty() || dest.empty()) continue;
        if (kind == "w" || kind == "k" || kind == "s") {  // 3.0.11-beta.8: the routes' moves, the ones within too
            const json::Value& price = r[size_t(8)];
            Move m{at(r, 1), at(r, 2), dest, at(r, 4), at(r, 5), kind == "w" ? How::Warp : kind == "k" ? How::Kafra
                                                                                                        : How::Npc,
                   r[size_t(7)].asString(), price.type() == json::Value::Number ? int(price.asInt(0)) : -1};
            m.paid = m.how == How::Kafra || (m.how == How::Npc && (m.price > 0 || (at(r, 9) & 2) != 0));
            m.conditional = (at(r, 9) & 1) != 0;
            m.portal = m.how == How::Warp;
            ix.maps[map].moves.push_back(std::move(m));
        }
        if (dest == map) continue;
        if (kind == "w") {
            ix.maps[map].warps.push_back(Warp{at(r, 1), at(r, 2), dest, at(r, 4), at(r, 5)});
        } else if (kind == "k" || kind == "s") {  // 3.0.11-beta.7: Kafra's and the NPCs' teleports
            const json::Value& price = r[size_t(8)];
            const int zeny = price.type() == json::Value::Number ? int(price.asInt(0)) : -1;
            ix.maps[map].teleports.push_back(Teleport{at(r, 1), at(r, 2), r[size_t(7)].asString(), dest, at(r, 4),
                                                      at(r, 5), zeny, kind == "k", (at(r, 9) & 1) != 0});
        }
    }
    for (const json::Value& s : v["shops"].items()) {  // [map, x, y, name, [[item, price]]]
        Shop shop{s[size_t(0)].asString(), s[size_t(3)].asString(), at(s, 1), at(s, 2), {}};
        for (const json::Value& it : s[size_t(4)].items()) shop.items.emplace_back(at(it, 0), at(it, 1));
        if (!shop.map.empty() && !shop.items.empty()) ix.shops.push_back(std::move(shop));
    }
    for (const json::Value& p : v["pets"].items())  // [mob, lure, egg, equip, food]
        ix.pets.push_back(Pet{at(p, 0), at(p, 1), at(p, 2), at(p, 3), at(p, 4)});
    for (const json::Value& c : v["craft"].items()) {  // [item, item lv, skill, skill lv, [[item, amount]]]
        Craft craft{at(c, 0), at(c, 1), at(c, 2), at(c, 3), {}};
        for (const json::Value& m : c[size_t(4)].items()) craft.mats.emplace_back(at(m, 0), at(m, 1));
        if (craft.item > 0) ix.craft.push_back(std::move(craft));
    }
    for (const auto& f : v["flags"].members())  // {map: [flags]}
        for (const json::Value& flag : f.second.items()) ix.maps[f.first].flags.push_back(flag.asString());
    for (const json::Value& n : v["npcs"].items()) {  // [map, x, y, name, sprite] - the visible ones
        const std::string map = n[size_t(0)].asString();
        if (map.empty()) continue;
        Npc npc{int(n[size_t(1)].asInt(0)), int(n[size_t(2)].asInt(0)), n[size_t(3)].asString(),
                int(n[size_t(4)].asInt(0))};
        // 3.0.18-beta.240: the site's newer packs say its kind by its script's folder (a sixth field)
        npc.kind = n.items().size() > 5 && n[size_t(5)].type() == json::Value::String
                       ? kindOfFolder(n[size_t(5)].asString(), npc.name)
                       : kindOf(npc.name);
        MapHints& h = ix.maps[map];
        if (npc.sprite == 45)  // 3.0.29-beta.67: a portal by its look (the Clock Tower's, Ant Hell's: 84 on 31.12)
            for (Move& mv : h.moves) mv.portal = mv.portal || (mv.x == npc.x && mv.y == npc.y);
        h.npcs.push_back(std::move(npc));
    }
    for (auto& m : ix.maps) {  // a free NPC leading to several maps: where depends on something (Eden's way back)
        std::map<std::tuple<int, int, std::string>, std::vector<std::string>> leads;
        for (const Move& mv : m.second.moves) {
            if (mv.how != How::Npc || mv.paid) continue;
            auto& to = leads[std::make_tuple(mv.x, mv.y, mv.npc)];
            if (std::find(to.begin(), to.end(), mv.to) == to.end()) to.push_back(mv.to);
        }
        for (Move& mv : m.second.moves)
            if (mv.how == How::Npc && !mv.paid && leads[std::make_tuple(mv.x, mv.y, mv.npc)].size() >= 2)
                mv.depends = true;
    }
    for (auto& m : ix.maps) {
        std::stable_sort(m.second.mobs.begin(), m.second.mobs.end(), [&](const MobOnMap& a, const MobOnMap& b) {
            const Mob& ma = ix.mobs[a.id];
            const Mob& mb = ix.mobs[b.id];
            if (ma.boss != mb.boss) return ma.boss;
            if (a.count != b.count) return a.count > b.count;
            return ma.name < mb.name;
        });
    }
    for (auto& m : ix.mobs) {  // 3.0.11-beta.28: the names folded once - not on each key of the search
        m.second.folded = settings::foldCase(m.second.name);
        m.second.otherFolded = settings::foldCase(m.second.other);
    }
    for (auto& i : ix.items) {
        i.second.folded = settings::foldCase(i.second.name);
        i.second.aegisFolded = settings::foldCase(i.second.aegis);
    }
    for (auto& m : ix.maps)
        for (Npc& n : m.second.npcs) n.folded = settings::foldCase(n.name);
    link(ix);
    out = std::move(ix);
    return true;
}

std::map<std::string, std::string> mapNames(const std::string& text) {
    std::map<std::string, std::string> out;
    size_t at = 0;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        const std::string line = text.substr(at, end - at);
        at = end + 1;
        const size_t hash = line.find('#');
        if (hash == std::string::npos) continue;
        std::string code = lower(trim(line.substr(0, hash)));
        if (code.size() > 4 && code.compare(code.size() - 4, 4, ".rsw") == 0) code.resize(code.size() - 4);
        const size_t close = line.find('#', hash + 1);
        const size_t len = close == std::string::npos ? std::string::npos : close - hash - 1;
        const std::string name = trim(line.substr(hash + 1, len));
        if (!code.empty() && !name.empty()) out[code] = name;
    }
    return out;
}

std::string shortName(const std::string& name) {
    return trim(name.substr(0, name.find(',')));
}

namespace {
std::string withNumber(const std::string& name, size_t same, const std::string& code) {
    size_t digits = code.size();
    while (digits > 0 && std::isdigit(static_cast<unsigned char>(code[digits - 1]))) --digits;
    if (same < 2 || digits == code.size() || code.size() - digits > 4) return name;
    return name + " " + std::to_string(std::atoi(code.c_str() + digits));
}
}  // namespace

MapWords::MapWords(const std::map<std::string, std::string>& names) {
    for (const auto& [code, words] : names) {
        const std::string s = shortName(words);
        shortOf_[code] = s;
        ++maps_[s];
    }
}

std::string MapWords::of(const std::string& code) const {
    const auto s = shortOf_.find(code);
    if (s == shortOf_.end() || s->second.empty()) return code;
    const auto n = maps_.find(s->second);
    return withNumber(s->second, n == maps_.end() ? 0 : n->second, code);
}

std::string gameSpriteName(const std::string& raw) {
    if (raw.empty() || raw.size() > 48) return "";
    std::string out;
    for (const char c : raw) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (c == '.' || c == '\\' || c == '/' || u < 0x20) return "";  // a model's file, a path, not a name
        out += char(u < 0x80 ? std::tolower(u) : u);
    }
    return out;
}

std::vector<std::string> spriteNames(const Mob& m, const std::string& game) {
    std::vector<std::string> out;
    auto add = [&](const std::string& n) {
        if (!n.empty() && std::find(out.begin(), out.end(), n) == out.end()) out.push_back(n);
    };
    add(gameSpriteName(game));  // 3.0.19-beta.2: as the game itself draws it
    // 3.0.19-beta.1 (players' logs «no sprite for Egnigem Cenia» and 132 more): the server's variants' prefixes - an
    // MVP's «b_», an instance's «i_», «a_», «r_», «p_» too - taken off the name as it is first (r_baphomet_ -
    // baphomet_, Baphomet Jr.), then off it without its «_»
    static const char* const kPrefixes[] = {"meta_", "provoke_", "conceive_", "mutant_", "event_", "l_", "m_",
                                            "g_",    "e_",       "c_",        "b_",      "a_",     "r_", "i_", "p_"};
    if (!m.sprite.empty()) {
        add(m.sprite);
        std::string t = m.sprite;
        while (!t.empty() && t.back() == '_') t.pop_back();  // FABRE_ - an event's Fabre: the Fabre's look
        add(t);
        const std::string* const forms[2] = {&m.sprite, &t};
        for (const std::string* from : forms)
            for (const char* p : kPrefixes)
                if (from->rfind(p, 0) == 0) add(from->substr(std::strlen(p)));
        if (t.rfind("l_", 0) == 0) add(t.substr(2) + "_1");  // l_kobold, l_goblin: the client's kobold_1..5
    }
    std::string fromName;  // «Archer Skeleton» - archer_skeleton: the packs before 3.0.11-beta.14 have no sprite
    for (char c : lower(m.name)) {
        if (std::isalnum(static_cast<unsigned char>(c))) fromName += c;
        else if (c == ' ' || c == '-' || c == '_') fromName += '_';
    }
    add(fromName);
    for (size_t i = 0, n = out.size(); i < n; ++i) {  // 3.0.19-beta.1: archer_skeleton - the client's skel_archer
        const std::string c = out[i];
        if (c.size() > 9 && c.compare(c.size() - 9, 9, "_skeleton") == 0) add("skel_" + c.substr(0, c.size() - 9));
    }
    return out;
}

namespace {

// How close a name is to the query (both folded): the whole of it; its start or a word's start (alike: «wing» finds Fly
// Wing, found in 185 places, before Wing Staff); anywhere
int closeness(const std::string& name, const std::string& query) {
    if (name == query) return 0;
    const std::string first = query.substr(0, query.find(' '));
    for (size_t at = name.find(first); at != std::string::npos; at = name.find(first, at + 1))
        if (at == 0 || name[at - 1] == ' ' || name[at - 1] == '_' || name[at - 1] == '-') return 1;
    return 2;
}

// 3.0.11-beta.28: every word of the query (folded, apart by spaces) in a folded name - settings::textMatches without
// folding both again for each name (the search's 16 ms a key)
bool hasAll(const std::string& folded, const std::vector<std::string>& words) {
    for (const std::string& w : words)
        if (folded.find(w) == std::string::npos) return false;
    return !words.empty();
}

// A name folded: build()'s, else folded now (an index made by hand)
const std::string& foldedOf(const std::string& kept, const std::string& name, std::string& scratch) {
    if (!kept.empty() || name.empty()) return kept;
    scratch = settings::foldCase(name);
    return scratch;
}

}  // namespace

Found search(const Index& ix, const std::string& query, size_t most) {
    Found f;
    const std::string q = trim(settings::foldCase(query));
    if (q.empty()) return f;
    struct Scored {
        int close, rank;
        const std::string* name;  // 3.0.11-beta.28: the index's own (no copies), then a map's code (an NPC's)
        const std::string* tie;
        Hit hit;
    };
    auto finish = [&](std::vector<Scored>& list, std::vector<Hit>& hits, size_t& all, size_t cut) {
        const auto before = [](const Scored& a, const Scored& b) {
            if (a.close != b.close) return a.close < b.close;
            if (a.rank != b.rank) return a.rank < b.rank;
            if (*a.name != *b.name) return *a.name < *b.name;
            return a.tie && b.tie && *a.tie < *b.tie;
        };
        const size_t n = std::min(cut, list.size());  // 3.0.11-beta.28: the first `cut` in order, the rest left
        std::partial_sort(list.begin(), list.begin() + std::ptrdiff_t(n), list.end(), before);
        all = list.size();
        for (size_t i = 0; i < n; ++i) hits.push_back(list[i].hit);
    };
    std::vector<std::string> words;
    for (size_t b = 0; b < q.size();) {
        const size_t e = std::min(q.find_first_of(" \t", b), q.size());
        if (e > b) words.push_back(q.substr(b, e - b));
        b = e + 1;
    }
    std::vector<Scored> mobs, items, maps, aegis;
    std::string scratch, scratch2;
    for (const auto& m : ix.mobs) {
        const std::string& name = foldedOf(m.second.folded, m.second.name, scratch);
        const bool byName = hasAll(name, words);
        const std::string& other = byName ? scratch2 : foldedOf(m.second.otherFolded, m.second.other, scratch2);
        if (!byName && (other.empty() || !hasAll(other, words))) continue;
        if (!inGame(ix, m.first)) continue;  // 3.0.18-beta.250: none off the maps; 3.0.19-beta.3: the site's word
        const int rank = m.second.lv;               // the lower first
        mobs.push_back(Scored{closeness(byName ? name : other, q), rank, &m.second.name, nullptr,
                              Hit{Kind::Mob, m.first, "", uint8_t(byName ? 0 : 1)}});
    }
    for (const auto& i : ix.items) {
        const std::string& name = foldedOf(i.second.folded, i.second.name, scratch);
        const bool byName = hasAll(name, words);
        scratch2.clear();
        const std::string& service = byName ? scratch2 : foldedOf(i.second.aegisFolded, i.second.aegis, scratch2);
        if (!byName && (service.empty() || !hasAll(service, words))) continue;
        if (!obtainable(ix, i.first)) continue;  // 3.0.18-beta.250: none no one can get
        const auto by = ix.droppedBy.find(i.first);
        const auto at = ix.soldAt.find(i.first);
        const int places = int((by == ix.droppedBy.end() ? 0 : by->second.size()) +
                               (at == ix.soldAt.end() ? 0 : at->second.size()));
        (byName ? items : aegis)
            .push_back(Scored{closeness(byName ? name : service, q), -places, &i.second.name, nullptr,
                              Hit{Kind::Item, i.first, "", uint8_t(byName ? 0 : 2)}});
    }
    for (const auto& m : ix.maps) {
        const auto named = ix.mapNames.find(m.first);
        const std::string name = named == ix.mapNames.end() ? "" : settings::foldCase(named->second);
        const std::string code = settings::foldCase(m.first);
        const bool byCode = hasAll(code, words), byName = !name.empty() && hasAll(name, words);
        if (!byCode && !byName) continue;
        const int close = std::min(byCode ? closeness(code, q) : 9, byName ? closeness(name, q) : 9);  // either
        maps.push_back(Scored{close, m.second.mobs.empty() ? 1 : 0, &m.first, nullptr, Hit{Kind::Map, 0, m.first}});
    }
    std::vector<Scored> npcs;  // 3.0.11-beta.15: the NPCs by their names (all of them: the page puts the nearest first)
    for (const auto& m : ix.maps)
        for (size_t n = 0; n < m.second.npcs.size(); ++n) {
            const std::string& name = foldedOf(m.second.npcs[n].folded, m.second.npcs[n].name, scratch);
            if (name.empty() || !hasAll(name, words)) continue;
            npcs.push_back(Scored{closeness(name, q), 0, &m.second.npcs[n].name, &m.first,
                                  Hit{Kind::Npc, int(n), m.first}});
        }
    finish(mobs, f.mobs, f.mobsAll, most);
    finish(items, f.items, f.itemsAll, most);
    finish(aegis, f.aegis, f.aegisAll, most);
    finish(maps, f.maps, f.mapsAll, most);
    finish(npcs, f.npcs, f.npcsAll, SIZE_MAX);
    return f;
}

std::string mapTitle(const Index& ix, const std::string& code) {
    const auto named = ix.mapNames.find(code);
    if (named == ix.mapNames.end()) return code;
    const std::string name = shortName(named->second);
    return name.empty() ? code : name + " (" + code + ")";
}

bool isTown(const Index& ix, const std::string& code) {
    const auto it = ix.maps.find(code);
    if (it == ix.maps.end()) return false;
    const MapHints& m = it->second;
    const auto flag = [&](const char* f) { return std::find(m.flags.begin(), m.flags.end(), f) != m.flags.end(); };
    if (flag("town")) return true;
    if (flag("gvg_castle") || flag("gvg") || flag("gvg_dungeon") || flag("indoors") || flag("pvp")) return false;
    const auto letter = [](char ch) { return std::isalpha(static_cast<unsigned char>(ch)) != 0; };
    for (size_t i = 1; i + 1 < code.size(); ++i)
        if (code[i] == '2' && letter(code[i - 1]) && letter(code[i + 1])) return false;
    int mobs = 0;
    for (const MobOnMap& o : m.mobs) mobs += o.count;
    return mobs <= 10 && std::any_of(m.npcs.begin(), m.npcs.end(), [](const Npc& n) {
               return n.kind == NpcKind::Kafra;
           });
}

bool inGame(const Index& ix, int mob) {
    const auto it = ix.mobs.find(mob);
    if (it == ix.mobs.end()) return false;
    if (it->second.inGame >= 0) return it->second.inGame == 1;
    return ix.spawnsOf.count(mob) > 0;
}

bool obtainable(const Index& ix, int item) {
    // 3.0.19-beta.3: the site's word when its pack has one (boxes' and NPCs' things too)
    if (const auto it = ix.items.find(item); it != ix.items.end() && it->second.inGame >= 0)
        return it->second.inGame == 1;
    if (ix.droppedBy.count(item) || ix.soldAt.count(item) || ix.craftOf.count(item) || ix.questsOf.count(item))
        return true;
    for (const Pet& p : ix.pets)
        if (p.lure == item || p.egg == item || p.equip == item || p.food == item) return true;
    return false;
}

}  // namespace uagfx::refindex
