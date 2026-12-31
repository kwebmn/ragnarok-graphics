#include "core/config.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <sstream>

#include "core/ai/kinds.hpp"
#include "core/daylight.hpp"
#include "core/effect_groups.hpp"
#include "core/seasons.hpp"
#include "core/settings/schema.hpp"
#include "core/sprite_exe.hpp"
#include "core/weather.hpp"

namespace uagfx {
namespace {

std::string trim(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    const size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

std::string lower(std::string s) {
    for (char& ch : s) ch = char(std::tolower(static_cast<unsigned char>(ch)));
    return s;
}

// An old file's keys, each read as the one it became, while the file has none of that name: 0.11's AI pictures in
// [quality], 0.13-0.15's one box of all four kinds of sprites; the game's window's from [roext]
// (gamewindow::kKeys, 3.0.29-beta.33)
struct OldKey {
    const char* was;
    const char* now;
};
constexpr OldKey kOldKeys[] = {
    {"quality.ai_textures", "ai.enabled"}, {"quality.ai_budget", "ai.budget"}, {"quality.ai_denoise", "ai.denoise"},
    {"ai.sprites", "ai.monsters"},         {"ai.sprites", "ai.players"},       {"ai.sprites", "ai.npcs"},
    {"ai.sprites", "ai.items"},
};

template <class Take>
void asNow(const std::string& key, Take take) {
    for (const gamewindow::Key& k : gamewindow::kKeys)
        if (key == std::string("roext.") + k.old) take(std::string("display.") + k.name);
    for (const OldKey& k : kOldKeys)
        if (key == k.was) take(std::string(k.now));
}

}  // namespace

bool AiSettings::operator==(const AiSettings& o) const {
    return enabled == o.enabled && ground == o.ground && objects == o.objects && monsters == o.monsters &&
           players == o.players && npcs == o.npcs && items == o.items && dyes == o.dyes &&
           effects == o.effects && icons == o.icons && uiPieces == o.uiPieces && model == o.model &&
           spriteModel == o.spriteModel &&
           denoise == o.denoise && scale == o.scale && budget == o.budget && minSize == o.minSize &&
           maxSize == o.maxSize && ahead == o.ahead &&
           generate == o.generate && compress == o.compress &&
           models == o.models && familyModels == o.familyModels && smallPictures == o.smallPictures &&
           smallSide == o.smallSide &&
           smallModel == o.smallModel;
}

// 3.0.29-beta.48: by the settings' table, as classicLook below - every switch of [effects] off (a new one too), the
// groups' and the numbers as they are; of the 3D view's the neighbouring maps, the own ground's work
EffectSettings effectsOff() {
    EffectSettings e;
    for (const settings::IniSetting* s : settings::effectKeys())
        if (s->field.kind() == settings::Field::Kind::Flag && std::strcmp(s->section, "effects") == 0 &&
            std::strncmp(s->key, "group_", 6) != 0)
            s->field.set(e, 0);
    e.nearMaps = e.nearMapsNormal = e.edgeLand = e.nextMapAhead = false;
    e.nightStrength = 0;  // 2.6.19: the night is the clock's - Pause shows none
    return e;
}

EffectSettings effectsHeld() {
    EffectSettings e = effectsOff();
    e.held = true;
    return e;
}

int nightAmount(const EffectSettings& e, int hour, int minute) {
    const int strength = std::clamp(e.nightStrength, 0, 100);
    const double t = hour + minute / 60.0;
    double f = 0.0;
    if (t >= 21.0 || t < 5.0)
        f = 1.0;
    else if (t >= 20.0)
        f = t - 20.0;  // dusk
    else if (t < 6.0)
        f = 6.0 - t;  // dawn
    return int(strength * f + 0.5);
}

Config classicLook(Config c) {
    for (const settings::IniSetting* s : settings::everyKey())
        if (s->marks & (settings::kWithInterface | settings::kNotInClassic)) s->field.set(c, 0);
    c.numberOpacity = 100;  // 3.0.27-beta.12 (idea 15)
    c.cameraTilt = "game";
    return c;
}

void applyLapse(EffectSettings& e, int minute) {
    e.dayNow = std::clamp(minute, 0, 1439);
    e.nightNow = nightAmount(e, e.dayNow / 60, e.dayNow % 60);  // the night's own curve, the deep one too
}

void applyClock(EffectSettings& e, int localMinute, int serverMinute, float shortDay) {
    int minute = daylight::minuteOf(e.clock, localMinute, serverMinute);
    // 3.0.25-beta.5 (item 18): the computer's clock as the winter's short day's own (a chosen moment, the server's
    // night as they are)
    if (e.clock == daylight::kClockAuto) minute = daylight::winterMinute(minute, shortDay);
    e.dayNow = minute;
    e.nightNow = nightAmount(e, minute / 60, minute % 60);  // 2.6.19: the night always the clock's
    // 2.7.16: «Глибока ніч» - past the strength's whole night (night_ps darkens further above 100), whatever it is
    // but 0 % (the night off: the effects' set «off» makes it so)
    if (e.clock == daylight::kClockDeepNight && e.nightStrength > 0) e.nightNow = 200;
}

bool drawnByRenderer(const EffectSettings& e) {
    return e.smoothLight || e.torch || e.smoke || e.lamps || e.fireLight || e.fireflies || e.mapGlows || e.rays ||
           e.lava || e.actorShadows || e.heat || e.portals || e.weather || e.glow || e.ao ||
           e.grade || e.water || e.nightStrength > 0 || e.foliage ||
           e.litDust ||
           e.sharedWind || e.anime ||
           e.nightWindows ||
           e.rainWet ||
           e.seasons ||
           e.spriteLight ||
           e.worldReflections || e.torchShadows || e.bodyStamp || e.sharpSprites ||
           e.smoothHills ||
           e.ownGround ||
           e.groundSeams ||
           e.materials ||
           e.underwater ||
           e.caveDrips ||
           e.splashes ||
           e.embers ||
           e.leafFall ||
           e.butterflies ||
           e.nightFireflies ||
           e.swamp ||
           e.wetWalls ||
           e.sandDrift ||
           e.troddenPaths || e.troddenGrass ||
           e.morningFog ||
           e.dew ||
           e.flowers ||
           e.treeTints ||
           e.leafLight ||
           e.treeVolume ||
           e.wetGround ||
           e.hitFlash ||
           e.deathFlash || e.bodyTints ||
           e.glint ||
           e.ripples ||
           e.softParticles || e.rimLight || e.motes || e.moonLight ||
           e.relief || e.floorReflections || e.shafts || e.dayCycle || e.bloom ||
           e.regionLooks || e.footprints || e.storms || e.grass || e.skillSparks ||
           e.roundLight;
}

bool EffectSettings::operator==(const EffectSettings& o) const {
    // 2.4: every setting of the settings' table that lives among the effects - the list written out by hand (1.8) left
    // out every field added since 1.9, and a change of one of them alone never reached the 64-bit renderer (the
    // seasons off in the console did nothing under DLSS); then what the driver alone sets
    for (const settings::IniSetting* s : settings::effectKeys())
        if (s->field.value(*this) != s->field.value(o)) return false;
    return nightNow == o.nightNow && dayNow == o.dayNow && hallucinatingNow == o.hallucinatingNow && held == o.held &&
           sleighShift == o.sleighShift && sharpSpecks == o.sharpSpecks && grassThin == o.grassThin && lean == o.lean;
}

AiPreset aiPresetOf(const AiSettings& a) {
    for (AiPreset p : {AiPreset::Recommended, AiPreset::All})
        if (aiPresetSettings(p, a.enabled) == a) return p;
    return AiPreset::Custom;
}

AiSettings aiPresetSettings(AiPreset p, bool enabled) {
    AiSettings a;
    a.enabled = enabled;
    if (p == AiPreset::All) a.monsters = a.players = a.npcs = a.items = a.effects = true;
    return a;
}

bool aiKind(const AiSettings& a, int kind) {
    switch (kind) {
        case 0: return a.ground;
        case 1: return a.objects;
        case 2: return a.sprites();
        case 3: return a.effects;
        case 4: return a.icons;
        default: return false;
    }
}

namespace {

std::string groupModels(const AiSettings& a) {  // 1.6
    std::string t;
    for (int f = 0; f < ai::kFamilies; ++f)  // 2.5.28: the families' first, as a file has them
        if (!a.familyModels[size_t(f)].empty())
            t += std::string(";model_") + ai::familyName(ai::Family(f)) + "=" + a.familyModels[size_t(f)];
    for (int g = 0; g < ai::kGroups; ++g)
        if (!a.models[size_t(g)].empty())
            t += std::string(";model_") + ai::groupName(ai::Group(g)) + "=" + a.models[size_t(g)];
    t += std::string(";small_pictures=") + (a.smallPictures ? "1" : "0") + ";small_side=" +
         std::to_string(a.smallSide) + ";small_model=" + a.smallModel;  // 1.6.3
    return t;
}

}  // namespace

std::string aiArgument(const AiSettings& a) {
    const auto b = [](bool v) { return v ? "1" : "0"; };
    return std::string("enabled=") + b(a.enabled) + ";ground=" + b(a.ground) + ";objects=" + b(a.objects) +
           ";monsters=" + b(a.monsters) + ";players=" + b(a.players) + ";npcs=" + b(a.npcs) + ";items=" + b(a.items) +
           ";effects=" + b(a.effects) + ";icons=" + b(a.icons) +
           ";ui_pieces=" + b(a.uiPieces) + ";model=" + a.model +
           ";sprite_model=" + a.spriteModel + ";denoise=" + std::to_string(a.denoise) +
           ";scale=" + std::to_string(a.scale) + ";budget=" + std::to_string(a.budget) +
           ";min_size=" + std::to_string(a.minSize) + ";max_size=" + std::to_string(a.maxSize) +
           ";ahead=" + b(a.ahead) + ";generate=" + b(a.generate) + ";compress=" + a.compress + groupModels(a);
}

AiSettings parseAiArgument(const std::string& word) {
    std::string text = "[ai]\n";
    for (char ch : word) text += ch == ';' ? '\n' : ch;
    return parseConfig(text).ai;
}

Config parseConfig(const std::string& text) {
    const std::vector<const settings::IniSetting*>& keys = settings::everyKey();
    std::vector<char> named(keys.size());  // whether the file has a word for it
    Config c;
    std::istringstream in(text);
    std::string line;
    std::string section;
    bool first = true;
    while (std::getline(in, line)) {
        if (first && line.rfind("\xEF\xBB\xBF", 0) == 0) line = line.substr(3);  // saved by Notepad with a BOM
        first = false;
        const size_t comment = line.find(';');
        if (comment != std::string::npos) line = line.substr(0, comment);
        line = trim(line);
        if (line.empty()) continue;
        if (line.front() == '[' && line.back() == ']') {
            section = lower(trim(line.substr(1, line.size() - 2)));
            continue;
        }
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = section + "." + lower(trim(line.substr(0, eq)));
        const std::string raw = trim(line.substr(eq + 1));  // as written: a graphics card's name (0.50.2)
        const std::string word = lower(raw);
        // 3.0.29-beta.48: by the settings' table (core/settings/schema) - a key that is not there is left alone
        if (const int at = settings::indexOf(key); at >= 0) {
            if (settings::takeWord(*keys[size_t(at)], word, raw, c)) named[size_t(at)] = 1;
            continue;
        }
        asNow(key, [&](const std::string& now) {
            const int at = settings::indexOf(now);
            if (at >= 0 && !named[size_t(at)]) settings::takeWord(*keys[size_t(at)], word, raw, c);
        });
    }
    c.aiNow = c.ai;
    const auto isNamed = [&](const char* key) { return named[size_t(settings::indexOf(key))] != 0; };
    // 3.0.11-beta.37 (R-TWU5W8 «не появились ни касты ни новый блок персонажа»): the new minimap on - the new
    // interface's parts with it, unless the file names them (the minimap stands over the game's buff icons).
    // 3.0.24-beta.148 (the owner 5.12: «по дефолту были новые интерфейсы», «Да, с пакетами»): the windows of things too
    if (c.newMinimap)
        for (size_t i = 0; i < keys.size(); ++i)
            if ((keys[i]->marks & settings::kWithInterface) && !named[i]) keys[i]->field.set(c, 1);
    // 3.0.18-beta.103 (R-S377Y8): opening one's shop as one's open shop when the file says nothing of it
    if (!isNamed("interface.vend_setup")) c.vendSetupWindow = c.myShopWindow;
    // 3.0.18-beta.183: a file of before - its own boxes say which look (Storm Gust's «як у грі», the soft look); .186:
    // soft unless improved
    if (!isNamed("effects.skill_looks"))
        c.effects.skillLooks = c.effects.crispStormGust ? kSkillImproved : kSkillSoft;
    return c;
}

uint8_t aiKindsShown(const AiSettings& a) {
    if (!a.on()) return 0;
    return uint8_t((a.ground ? 1 : 0) | (a.objects ? 2 : 0) | (a.sprites() ? 4 : 0) | (a.effects ? 8 : 0) |
                   (a.icons ? 16 : 0));
}

uint8_t aiSpritesShown(const AiSettings& a) {
    if (!a.on()) return 0;
    using sprite_exe::Source;
    const auto bit = [](Source s) { return 1 << int(s); };
    return uint8_t((a.monsters ? bit(Source::Monster) : 0) | (a.players ? bit(Source::Player) : 0) |
                   (a.npcs ? bit(Source::Npc) : 0) | (a.items ? bit(Source::Item) : 0));
}

bool aiCellShown(uint8_t source, uint8_t kinds, uint8_t sprites) {
    const auto kind = [&](ai::Kind k) { return (kinds >> int(k) & 1) != 0; };
    switch (sprite_exe::Source(source)) {
        case sprite_exe::Source::Monster:
        case sprite_exe::Source::Player:
        case sprite_exe::Source::Npc:
        case sprite_exe::Source::Item: return (sprites >> source & 1) != 0;
        case sprite_exe::Source::Effect: return kind(ai::Kind::Effects);
        case sprite_exe::Source::Interface: return kind(ai::Kind::Icons);
        case sprite_exe::Source::Unknown: break;
    }
    return kind(ai::Kind::Sprites);
}

bool aiWaits(const std::string& key, const AiSettings& started, const AiSettings& now) {
    const auto on = [&](const AiSettings& a) {
        if (key == "ai.enabled") return a.enabled;
        if (key == "ai.ground") return a.ground && a.on();
        if (key == "ai.objects") return a.objects && a.on();
        if (key == "ai.effects") return a.effects && a.on();
        if (key == "ai.icons") return a.icons && a.on();
        if (key == "ai.monsters") return a.monsters && a.on();
        if (key == "ai.players") return a.players && a.on();
        if (key == "ai.npcs") return a.npcs && a.on();
        if (key == "ai.items") return a.items && a.on();
        return false;
    };
    return on(now) && !on(started);
}


const char* apiToken(Api v) { return settings::choiceToken("renderer.api", int(v)); }
const char* displayModeToken(DisplayMode v) { return settings::choiceToken("display.mode", int(v)); }
const char* uiFilterToken(UiFilter v) { return settings::choiceToken("display.ui_filter", int(v)); }
const char* windowKeysToken(WindowKeys v) { return settings::choiceToken("windows.switch_keys", int(v)); }
const char* walkLookToken(WalkLook v) { return settings::choiceToken("interface.walk_arrow", int(v)); }
const char* cursorLookToken(CursorLook v) { return settings::choiceToken("interface.cursor", int(v)); }
const char* targetRingToken(TargetRing v) { return settings::choiceToken("interface.target_ring", int(v)); }
const char* partyBuffsToken(PartyBuffs v) { return settings::choiceToken("interface.party_buffs", int(v)); }
const char* numberStyleToken(NumberStyle v) { return settings::choiceToken("display.number_style", int(v)); }
const char* numberMotionToken(NumberMotion v) { return settings::choiceToken("interface.number_motion", int(v)); }
const char* mobHpToken(MobHp v) { return settings::choiceToken("interface.mob_hp", int(v)); }
const char* wayOnGroundToken(WayOnGround v) { return settings::choiceToken("interface.minimap_way", int(v)); }
const char* buffsLookToken(BuffsLook v) { return settings::choiceToken("interface.buffs", int(v)); }
const char* buffsOverflowToken(BuffsOverflow v) { return settings::choiceToken("interface.buffs_overflow", int(v)); }
const char* characterLookToken(CharacterLook v) { return settings::choiceToken("interface.character", int(v)); }
const char* panelLayoutToken(PanelLayout v) { return settings::choiceToken("panel.layout", int(v)); }
const char* dpiAwareToken(DpiAware v) { return settings::choiceToken("display.dpi_aware", int(v)); }

uitheme::Look lookOf(const Config& c) {
    uitheme::Look look;
    look.tone = c.uiTheme == "light" ? uitheme::Tone::Light : uitheme::Tone::Dark;
    for (int g = 0; g < uitheme::kGroups; ++g) {
        const std::string& v = c.uiGroups[size_t(g)];
        look.groups[size_t(g)] = v == "dark"    ? uitheme::GroupTone::Dark
                                 : v == "light" ? uitheme::GroupTone::Light
                                                : uitheme::GroupTone::Same;
    }
    look.accent = uitheme::accentOf(c.uiAccent, c.uiAccentColour);
    if (c.ownColours) look.own = c.uiColours;  // 3.0.27-beta.14 (idea 13)
    return look;
}

}  // namespace uagfx
