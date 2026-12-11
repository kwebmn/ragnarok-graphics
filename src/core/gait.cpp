#include "core/gait.hpp"

#include <algorithm>
#include <cstring>
#include <string>

#include "core/sprite_exe.hpp"

namespace uagfx::gait {
namespace {

// The monsters' sprites by how they go - their files' names (lower case, the game's copies taken back to the one;
// an underscore at the end is another monster: deleter_ the flying Deleter). The HD client's 921 monster files of
// 11.12, each put in a list by its frames; a monster in none has legs.
const char* const kHop[] = {
    "adarkporing", "ancient_mimic", "angeling", "angry_mimic", "archangeling", "bombporing", "boiled_rice",
    "botaring", "dark_poring", "deviling", "drops", "easter_bunny", "eclipse", "fire_poring", "goldporing",
    "heavy_metaling", "hollow_poring", "jejeling", "king_poring", "little_poring", "lunatic", "magmaring", "marin",
    "mastering", "metaling", "mimic", "mystcase", "poison_spore", "poison_toad", "poporing", "poring", "poring_",
    "pouring", "roda_frog", "siroma", "spore", "spring_rabbit", "stapo", "thara_frog", "toad", "vanilmirth",
    "vanilmirth2", "vanilmirth_h", "vanilmirth_h2",
};
const char* const kCrawl[] = {
    "ambernite", "anacondaq", "ancient_worm", "caterpillar", "fabre", "faceworm", "faceworm_dark", "faceworm_larva",
    "faceworm_queen", "faceworm_queen_b", "faceworm_queen_g", "faceworm_queen_r", "faceworm_queen_y", "hode", "isis",
    "naga", "pupa", "sageworm", "side_winder", "snake", "stem_worm", "venomous", "worm_tail",
};
const char* const kNone[] = {
    // flyers: butterflies, flies, bees, bats, birds, flying books and swords, lanterns; the swimmers too
    "anopheles", "antique_book", "blood_butterfly", "chocho", "creamy", "cremy_fear", "deleter_", "deviruchi",
    "dragon_fly", "drainliar", "executioner", "farmiliar", "filir", "filir2", "filir_h", "filir_h2", "giant_honet",
    "giant_hornet", "harpy", "hornet", "hunter_fly", "imp", "kasa", "lichtern_b", "lichtern_g", "lichtern_r",
    "lichtern_y", "luciola_vespa", "manananggal", "marina", "marine_sphere", "marse", "megalodon", "mini_demon",
    "mistress", "mysteltainn", "obeaune", "phen", "rideword", "rotar_zairo", "seeker", "skeggiold", "skeggiold_",
    "skogul", "stainer", "steel_chocho", "sword_fish", "the_paper", "tirfing",
    // ghosts and what floats: spirits, puppets, plasma, gas
    "banshee", "banshee_master", "beholder", "beholder_master", "dark_frame", "dark_illusion", "evil_cloud_hermit",
    "ghostring", "lude", "marionette", "miyabi_ningyo", "noxious", "plasma_b", "plasma_g", "plasma_p", "plasma_r",
    "plasma_y", "quve", "tha_despero", "tha_dolor", "tha_maero", "tha_odium", "whisper", "whisper_boss",
    "wicked_nymph", "wind_ghost", "wraith", "wraith_dead",
};
// The game's copies of a monster: an event's, a guardian's, a new one's, an instance's, Christmas's, a mutant
const char* const kCopies[] = {"e_", "g_", "n_", "i_", "em_", "xm_", "xmas_", "mutant_"};

template <size_t N>
bool listed(const char* const (&list)[N], const std::string& name) {
    for (const char* n : list)
        if (name == n) return true;
    return false;
}

Gait listedGait(const std::string& name) {
    if (listed(kHop, name)) return Gait::Hop;
    if (listed(kCrawl, name)) return Gait::Crawl;
    if (listed(kNone, name)) return Gait::None;
    return Gait::Unknown;
}

// The file's name the lists know it by: lower case, no folder, no .spr; a costume's Korean word after it
// (whisper_영혼고리_) cut off with the underscores before it
std::string stem(const char* path) {
    std::string n = path;
    const size_t slash = n.find_last_of("\\/");
    if (slash != std::string::npos) n.erase(0, slash + 1);
    for (char& c : n)
        if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
    if (n.size() > 4 && n.compare(n.size() - 4, 4, ".spr") == 0) n.resize(n.size() - 4);
    const auto korean = std::find_if(n.begin(), n.end(), [](char c) { return (unsigned char)c >= 0x80; });
    if (korean != n.end()) {
        n.erase(korean, n.end());
        while (!n.empty() && n.back() == '_') n.pop_back();
    }
    return n;
}

}  // namespace

const char* name(Gait g) {
    switch (g) {
        case Gait::Feet: return "feet";
        case Gait::Hop: return "hop";
        case Gait::Crawl: return "crawl";
        case Gait::None: return "none";
        default: return "unknown";
    }
}

Gait ofSprite(const char* path) {
    if (!path) return Gait::Unknown;
    const sprite_exe::Source source = sprite_exe::sourceOf(path);
    if (source == sprite_exe::Source::Player || source == sprite_exe::Source::Npc) return Gait::Feet;
    if (source != sprite_exe::Source::Monster) return Gait::Unknown;
    const std::string n = stem(path);
    Gait g = listedGait(n);
    for (const char* copy : kCopies) {
        if (g != Gait::Unknown) break;
        const size_t k = std::strlen(copy);
        if (n.size() > k && n.compare(0, k, copy) == 0) g = listedGait(n.substr(k));
    }
    return g == Gait::Unknown ? Gait::Feet : g;
}

std::vector<Gait> ofShadows(const std::vector<actor_shadows::Blob>& blobs,
                            const std::vector<actor_shadows::Layer>& layers) {
    std::vector<Gait> out(blobs.size(), Gait::Unknown);
    for (const actor_shadows::Layer& l : layers) {
        const int b = actor_shadows::standsOn(blobs, l);
        if (b < 0) continue;
        const uint8_t g = std::min(l.gait, uint8_t(Gait::None));
        if (g > uint8_t(out[size_t(b)])) out[size_t(b)] = Gait(g);
    }
    return out;
}

std::vector<ShadowGait> shadowsOf(const FrameRecord& rec, size_t from, const breath::TextureOf& texture) {
    std::vector<actor_shadows::Blob> blobs;
    std::vector<actor_shadows::Layer> layers;
    breath::charactersOf(rec, from, texture,
                         breath::bit(sprite_exe::Source::Monster) | breath::bit(sprite_exe::Source::Player) |
                             breath::bit(sprite_exe::Source::Npc),
                         blobs, layers);
    const std::vector<Gait> gaits = ofShadows(blobs, layers);
    std::vector<ShadowGait> out(blobs.size());
    for (size_t i = 0; i < blobs.size(); ++i) out[i] = ShadowGait{blobs[i].draw, gaits[i]};
    return out;
}

Gait at(const std::vector<ShadowGait>& shadows, uint32_t draw) {
    const auto it = std::lower_bound(shadows.begin(), shadows.end(), draw,
                                     [](const ShadowGait& s, uint32_t d) { return s.draw < d; });
    return it != shadows.end() && it->draw == draw ? it->gait : Gait::Unknown;
}

}  // namespace uagfx::gait
