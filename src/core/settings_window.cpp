#include "core/settings_window.hpp"

#include <algorithm>

#include "core/config.hpp"
#include "core/effect_groups.hpp"
#include "core/settings/catalogue.hpp"
#include "core/settings/choice_presets.hpp"
#include "core/settings/game_settings.hpp"
#include "core/settings/schema.hpp"
#include "core/settings/search.hpp"

namespace uagfx::settingswin {
namespace {

namespace cat = settings::catalogue;

const settings::Text kGameNames[6] = {settings::Text::OptionsMusic,      settings::Text::OptionsSounds,
                                      settings::Text::OptionsAttackSnap, settings::Text::OptionsSkillSnap,
                                      settings::Text::OptionsItemSnap,   settings::Text::OptionsOpaque};

// Two of the game's next start stand here as cards of the simple page (3.0.24-beta.2): the controller's switch and the
// sound engine's. 3.0.27-beta.78: in their groups and found by the search too, where there was no way to them
bool cardOfStart(const cat::Row& r) { return r.key == "pad.enabled" || r.key == "sound.engine"; }

bool inGame(const cat::Row& r) {
    return (cat::homeOf(r) == cat::Home::Game || cardOfStart(r)) && settings::findSetting(r.key);
}

Line row(Kind kind, const std::string& key, int group, int entry, settings::Text name) {
    Line l;
    l.kind = kind;
    l.key = key;
    l.group = group;
    l.entry = entry;
    l.groupName = name;
    return l;
}

// The first entry's rows: the choices, then the game's own four - its music and sounds (0, 1) stand under
// «Звук і сповіщення» (3.0.24-beta.138, the owner on 2.12: «куда пропала настройка звука и музыки в игре?», «делай»)
constexpr int kGameSounds = 2;
std::vector<Line> firstLines() {
    std::vector<Line> out;
    for (int i = 0; i < settings::presets::kChoices; ++i)
        out.push_back(row(Kind::Picture, "picture." + std::to_string(i), kLookGroup, 0, settings::Text::LookHead));
    for (int i = kGameSounds; i < 6; ++i)
        out.push_back(row(Kind::Game, "game." + std::to_string(i), kGameGroup, 0, settings::Text::OptionsTitle));
    return out;
}

// 3.0.24-beta.138: the game's music and sounds - the first group of «Звук і сповіщення» (`entry` its place)
std::vector<Line> gameSoundLines(int entry) {
    std::vector<Line> out;
    for (int i = 0; i < kGameSounds; ++i)
        out.push_back(
            row(Kind::Game, "game." + std::to_string(i), kGameSoundGroup, entry, settings::Text::GameSoundHead));
    return out;
}

void head(std::vector<Line>& lines) {  // a group's name over its first line
    for (size_t i = 0; i < lines.size(); ++i) lines[i].heads = i == 0 || lines[i].group != lines[i - 1].group;
}

int entryOf(cat::Area area) {
    const std::vector<Nav>& list = nav();
    for (size_t i = 1; i < list.size(); ++i)
        if (list[i].area == int(area)) return int(i);
    return -1;
}

bool setDecides(const Config& shown) { return shown.effects.preset != EffectPreset::Custom; }

}  // namespace

const std::vector<Nav>& nav() {
    static const std::vector<Nav> list = [] {
        std::vector<Nav> out;
        out.push_back(Nav{settings::Text::LookHead, -1, settings::presets::kChoices + 6 - kGameSounds});
        for (int a = 0; a < cat::kAreaCount; ++a) {
            int rows = cat::Area(a) == cat::Area::Sound ? kGameSounds : 0;
            for (const cat::Group& g : cat::groups())
                if (g.area == cat::Area(a))
                    for (const cat::Row& r : g.rows) rows += inGame(r) ? 1 : 0;
            if (rows > 0) out.push_back(Nav{cat::areaName(cat::Area(a)), a, rows});
        }
        out.push_back(Nav{settings::Text::SettingsChanged, kChangedArea, 0});  // 3.0.21-beta.10
        return out;
    }();
    return list;
}

std::vector<Line> lines(int entry) {
    std::vector<Line> out;
    const std::vector<Nav>& list = nav();
    if (entry < 0 || size_t(entry) >= list.size()) return out;
    if (list[size_t(entry)].area == kChangedArea) return out;  // changedLines(): they go by the settings
    if (list[size_t(entry)].area < 0) {
        out = firstLines();
        head(out);
        return out;
    }
    if (list[size_t(entry)].area == int(cat::Area::Sound)) out = gameSoundLines(entry);  // 3.0.24-beta.138
    const std::vector<cat::Group>& groups = cat::groups();
    for (size_t g = 0; g < groups.size(); ++g) {
        if (int(groups[g].area) != list[size_t(entry)].area) continue;
        // A row with its parts right under it is one piece (the catalogue keeps a part after its row); a piece is
        // basic or a detail by its first row. The basic pieces, then the details at once: with both - the small
        // heading between them, the details marked as the group's inner part
        struct Piece {
            bool basic = false;
            std::vector<const cat::Row*> rows;
        };
        std::vector<Piece> pieces;
        for (const cat::Row& r : groups[g].rows) {
            if (!inGame(r)) continue;
            if (pieces.empty() || r.under.empty()) pieces.push_back(Piece{r.level == cat::Level::Basic, {}});
            pieces.back().rows.push_back(&r);
        }
        int basics = 0, details = 0;
        for (const Piece& p : pieces) (p.basic ? basics : details) += 1;
        for (int pass = 0; pass < 2; ++pass) {
            const bool inner = pass == 1 && basics > 0;
            if (inner && details > 0) {
                Line sub = row(Kind::Keys, "", int(g), entry, groups[g].name);
                sub.what = Line::What::Sub;
                out.push_back(std::move(sub));
            }
            for (const Piece& p : pieces) {
                if (p.basic != (pass == 0)) continue;
                for (const cat::Row* r : p.rows) {
                    Line l = row(Kind::Keys, r->key, int(g), entry, groups[g].name);
                    l.part = !r->under.empty();
                    l.detail = inner;
                    out.push_back(std::move(l));
                }
            }
        }
    }
    head(out);
    return out;
}

std::vector<Line> find(const std::string& query, settings::Lang l) {
    std::vector<Line> out;
    if (query.find_first_not_of(' ') == std::string::npos) return out;
    const settings::Query wanted(query);
    std::vector<Line> named = gameSoundLines(entryOf(cat::Area::Sound));  // 3.0.24-beta.138: the music first
    for (Line& line : firstLines()) named.push_back(std::move(line));
    for (Line& line : named) {
        const int i = line.key.back() - '0';
        const settings::Text name = line.kind == Kind::Game
                                        ? kGameNames[i]
                                        : settings::presets::headOf(settings::presets::Choice(i));
        if (wanted.in(settings::foldCase(settings::tr(l, name)))) out.push_back(std::move(line));
    }
    const std::vector<cat::Group>& groups = cat::groups();
    for (size_t g = 0; g < groups.size(); ++g) {
        const int entry = entryOf(groups[g].area);
        if (entry < 0) continue;
        for (const cat::Row& r : groups[g].rows) {
            const settings::IniSetting* s = inGame(r) ? settings::findSetting(r.key) : nullptr;
            if (!s || !wanted.in(*s)) continue;
            Line found = row(Kind::Keys, r.key, int(g), entry, groups[g].name);
            found.part = !r.under.empty();
            out.push_back(std::move(found));
        }
    }
    head(out);
    return out;
}

std::vector<InLauncher> inLauncher(const std::string& query, settings::Lang l) {
    std::vector<InLauncher> out;
    for (const settings::Hit& hit : settings::findSettings(query, l, settings::Mode::Detailed)) {
        if (hit.elsewhere) continue;  // it lives in the game
        settings::Text name = settings::Text::Count;
        if (hit.kind == settings::HitKind::Ini) {
            const settings::IniSetting& s = settings::iniSettings()[hit.index];
            const cat::Row* r = cat::find(settings::sectionKey(s));
            if (r && inGame(*r)) continue;  // a card of the simple page
            name = s.label;
        } else {
            name = hit.kind == settings::HitKind::Reg ? settings::regSettings()[hit.index].label
                                                      : settings::actions()[hit.index].label;
        }
        const settings::Text page = settings::viewName(hit.place.view);
        const std::string word = settings::tr(l, name);  // «Розмір вікна» is a row and a part of its page
        if (std::any_of(out.begin(), out.end(), [&](const InLauncher& o) { return word == settings::tr(l, o.name); }))
            continue;
        out.push_back({name, page});
        if (out.size() == kInLauncher) break;
    }
    return out;
}

Config defaults(int cardLevel) {
    Config d = parseConfig("[effects]\npreset = auto\n");
    d.effects = effect_groups::shown(d.effects, cardLevel);
    return d;
}

bool changed(const std::string& key, const Config& shown, const Config& defaults) {
    const settings::IniSetting* s = settings::findSetting(key);
    if (!s) return false;
    if (effect_groups::bySet(key) && setDecides(shown)) return false;
    return settings::tokenOf(*s, shown) != settings::tokenOf(*s, defaults);
}

std::vector<Reset> resetsOf(int group, const Config& shown, const Config& defaults) {
    std::vector<Reset> out;
    const std::vector<cat::Group>& groups = cat::groups();
    if (group < 0 || size_t(group) >= groups.size()) return out;
    for (const cat::Row& r : groups[size_t(group)].rows) {
        if (!inGame(r) || !changed(r.key, shown, defaults)) continue;
        out.push_back(Reset{r.key, settings::tokenOf(*settings::findSetting(r.key), defaults)});
    }
    return out;
}

std::vector<Reset> resetsAll(const Config& shown, const Config& defaults) {
    std::vector<Reset> out;
    for (size_t g = 0; g < cat::groups().size(); ++g)
        for (const Reset& r : resetsOf(int(g), shown, defaults)) out.push_back(r);
    return out;
}

std::vector<Line> changedLines(const Config& shown, const Config& defaults) {
    std::vector<Line> out;
    const std::vector<cat::Group>& groups = cat::groups();
    for (size_t g = 0; g < groups.size(); ++g) {
        const int entry = entryOf(groups[g].area);
        if (entry < 0) continue;
        for (const cat::Row& r : groups[g].rows) {
            if (!inGame(r) || !changed(r.key, shown, defaults)) continue;
            Line off = row(Kind::Keys, r.key, int(g), entry, groups[g].name);
            off.part = !r.under.empty();
            out.push_back(std::move(off));
        }
    }
    head(out);
    return out;
}

settings::Text noteOf(int entry, bool view3d) {
    const std::vector<Nav>& list = nav();
    if (entry < 0 || size_t(entry) >= list.size()) return settings::Text::Count;
    if (list[size_t(entry)].area == int(cat::Area::View3d) && !view3d) return settings::Text::SettingsNote3d;
    return settings::Text::Count;
}

int entryOfGroup(int group) {
    const std::vector<cat::Group>& all = cat::groups();
    if (group < 0 || size_t(group) >= all.size()) return -1;
    return entryOf(all[size_t(group)].area);
}

std::vector<Line> simpleLines() {
    using settings::Text;
    struct Item {
        Text section;
        const char* key;
        Text desc;                // Text::Count: a plain row
        Text name = Text::Count;  // a plain row's name here, Count: its setting's
    };
    static const Item kItems[] = {
        {Text::LookHead, "picture.0", Text::Count}, {Text::LookHead, "picture.1", Text::Count},
        {Text::LookHead, "picture.2", Text::Count}, {Text::LookHead, "picture.3", Text::Count},
        {Text::SimpleWorld, "effects.group_time", Text::SimpleTime},
        {Text::SimpleWorld, "effects.group_weather", Text::SimpleWeather},
        {Text::SimpleWorld, "effects.group_waters", Text::SimpleWater},
        {Text::SimpleWorld, "effects.group_plants", Text::SimplePlants},
        {Text::SimpleWorld, "effects.group_ground", Text::SimpleGround},
        {Text::SimpleWorld, "effects.group_creatures", Text::SimpleCreatures},
        {Text::SimpleWorld, "effects.group_caves", Text::SimpleCaves},
        {Text::SimpleWorld, "effects.group_sky", Text::SimpleAir},
        {Text::SimpleLightFire, "effects.group_lights", Text::SimpleLights},
        {Text::SimpleLightFire, "effects.group_fire", Text::SimpleFire},
        {Text::SimpleFight, "interface.mob_hp", Text::Count},
        {Text::SimpleFight, "effects.group_characters", Text::SimpleCharacters},
        {Text::SimpleFight, "effects.group_skill_effects", Text::SimpleSkills},
        {Text::SimpleFight, "interface.who_hits", Text::SimpleWhoHits},
        {Text::SimpleFight, "interface.boss_bars", Text::SimpleBossBars},
        {Text::SimpleFight, "interface.drop_names", Text::SimpleDropNames},
        {Text::View3dHeading, "view3d.panorama", Text::SimplePanorama},
        {Text::View3dHeading, "view3d.room_walls", Text::SimpleRoomWalls},
        {Text::View3dHeading, "view3d.weather", Text::SimpleWeather3d},
        {Text::View3dHeading, "view3d.grass", Text::SimpleGrass3d},
        {Text::View3dHeading, "view3d.stars", Text::SimpleStars},
        {Text::ViewInterface, "interface.theme", Text::Count},  // 3.0.24-beta.19: dark or light
        {Text::ViewInterface, "interface.circle_look", Text::Count},  // 3.0.29-beta.90
        {Text::ViewInterface, "interface.circle_numbers", Text::Count},
        {Text::ViewInterface, "interface.hp_bars", Text::Count, Text::InterfaceSecHeadBars},  // 3.0.29-beta.75
        {Text::ViewInterface, "interface.exp_bars_look", Text::Count, Text::SimpleExpStrip},  // 3.0.29-beta.78
        {Text::ViewInterface, "interface.exp_gain_look", Text::Count, Text::SimpleExpLook},
        {Text::ViewInterface, "interface.exp_gain_back", Text::Count},  // 3.0.29-beta.76
        {Text::ViewInterface, "interface.map_title", Text::Count},
        {Text::ViewInterface, "interface.minimap", Text::SimpleNewUi},
        {Text::ViewInterface, "interface.reference", Text::SimpleReference},
        {Text::SimpleSmooth, "frames.fps_limit", Text::Count},
        {Text::SimpleSmooth, "frames.keep_fps", Text::SimpleKeepFps},
        {Text::SimpleSmooth, "frames.save_power", Text::SimpleSavePower},
        {Text::SimpleSound, "game.0", Text::Count}, {Text::SimpleSound, "game.1", Text::Count},
        {Text::SimpleSound, "sound.engine", Text::SimpleSurround},
        {Text::SimpleSound, "notify.on", Text::SimpleNotify},
        {Text::CatControls, "interface.arrows_walk", Text::SimpleArrows},
        {Text::CatControls, "interface.walk_mode", Text::SimpleWalkMode},
        {Text::CatControls, "interface.space_action", Text::SimpleSpace},
        {Text::CatControls, "pad.enabled", Text::SimplePad}};
    std::vector<Line> out;
    const std::vector<cat::Group>& all = cat::groups();
    for (const Item& it : kItems) {
        const std::string key = it.key;
        const Kind kind = key.rfind("picture.", 0) == 0 ? Kind::Picture
                          : key.rfind("game.", 0) == 0  ? Kind::Game
                                                        : Kind::Keys;
        Line l = row(kind, key, kLookGroup, 0, it.section);
        l.name = it.name;
        l.heads = out.empty() || out.back().groupName != it.section;
        if (it.desc != Text::Count) {
            l.card = true;
            l.desc = it.desc;
            // the group behind it: the one it switches as a whole (its first row), else the row's own group
            if (const cat::Group* g = cat::groupOf(key)) {
                l.opens = int(g - all.data());
                for (const cat::Row& r : g->rows) l.inside += inGame(r) ? 1 : 0;
                if (l.inside <= 1) l.opens = -1, l.inside = 0;
            }
            // the new interface's own switch: all of «Інтерфейс» stands behind it
            l.entry = l.opens >= 0 ? entryOfGroup(l.opens) : 0;
            if (key == "interface.minimap") {
                l.opens = -1;
                l.entry = entryOf(cat::Area::Interface);
                l.inside = l.entry > 0 ? nav()[size_t(l.entry)].rows : 0;
            }
        }
        out.push_back(std::move(l));
    }
    return out;
}

CardPart cardPart(const std::string& key) {
    const settings::IniSetting* s = settings::findSetting(key);
    if (!s) return CardPart::None;
    if (s->control == settings::Control::Check) return CardPart::Switch;
    return s->control == settings::Control::Choice ? CardPart::Choices : CardPart::None;
}

}  // namespace uagfx::settingswin
