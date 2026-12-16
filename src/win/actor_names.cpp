#include "win/actor_names.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <functional>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

#include "core/game_camera.hpp"
#include "core/own_ground.hpp"
#include "core/reference_index.hpp"
#include "core/ui_style.hpp"
#include "win/code_page.hpp"
#include "win/game_camera.hpp"
#include "win/game_memory.hpp"
#include "win/log.hpp"
#include "win/mob_hp.hpp"
#include "win/party_panel.hpp"
#include "win/reference_load.hpp"
#include "win/ui_sheet.hpp"
#include "win/view3d.hpp"
#include "win/world_mouse.hpp"

namespace uagfx::win::actornameswin {
namespace {

namespace an = uagfx::actornames;

// The game's name request (mob_hp's, npc_tag's): the game mode's own, which sends 0x0094 for an actor
constexpr uint32_t kModeNow = 0x74B57C, kModeMsgSlot = 0x14, kModeMsg = 0x5707D0, kAskName = 0x560650;
const uint8_t kAskNameCode[] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x24, 0x8B, 0x45,
                                0x08, 0x53, 0x56, 0x57, 0x85, 0xC0, 0x8B, 0xF9};
using AskNameFn = void(__attribute__((thiscall)) *)(uint32_t mode, uint32_t id);
constexpr size_t kMostKept = 5000;  // names kept before the book starts again

struct Label {
    float x = 0, y = 0;  // the name's middle, its top - the target's pixels
    std::string text;
    uint32_t rgb = 0xFFFFFF;
};

struct State {
    an::Switches on;
    unsigned codePage = 1251;
    an::Book book;
    std::string map;
    std::unordered_map<uint32_t, std::array<float, 4>> boxes;
    std::unordered_map<uint32_t, int> classes;
    std::unordered_map<uint32_t, std::array<float, 3>> places;
    std::vector<uint32_t> toAsk;
    std::vector<Label> labels;
    uisheet::Sheet sheet;
    int gen = 0;
    size_t lastKey = 0;
    float scale = 1, targetW = 0, targetH = 0;
    int shownTold = 0, askTold = 0;
    bool wasOn = false;
};
State& state() {
    static State s;
    return s;
}

std::string utf8(const State& s, const std::string& game) { return utf8Of(widened(game, s.codePage)); }

// The kind a class may turn out to be before its name is known - whether asking it is worth it
bool mayBeShown(const an::Switches& on, int cls) {
    if (cls == 45) return false;
    if (cls < 45 || (cls >= 4000 && cls < 6000)) return on.players;
    if (cls >= 46 && cls <= 999) return on.npcs;
    if (cls >= 1001 && cls <= 3999) return on.monsters || on.pets;
    if (cls >= 6001 && cls <= 6052) return on.pets;
    return false;
}

int referenceLevel(int cls) {
    if (const std::shared_ptr<const refindex::Index> index = reference::index()) {
        const auto it = index->mobs.find(cls);
        if (it != index->mobs.end()) return it->second.lv;
    }
    return 0;
}

uint32_t colourOf(an::Kind k, uint32_t id, int cls, const std::unordered_map<uint16_t, int>& ranks) {
    switch (k) {
        case an::Kind::Monster: {
            const auto r = cls > 0 && cls < 65536 ? ranks.find(uint16_t(cls)) : ranks.end();
            if (r != ranks.end()) return r->second >= 2 ? 0xFFC84A : 0xC9A2FF;  // an MVP gold, a boss violet
            return 0xFFFFFF;
        }
        case an::Kind::Npc: return 0x9FD3FF;
        case an::Kind::Player: return partywin::inParty(id) ? 0x8CF08C : 0xFFFFFF;
        case an::Kind::Pet: return 0xC6EFA0;
        case an::Kind::None: break;
    }
    return 0xFFFFFF;
}

void collect(State& s, double k, int targetWidth, int targetHeight) {
    readActorBoxes(s.boxes, &s.classes);
    const float kk = float(k);
    const int gameW = int(std::lround(float(targetWidth) / kk)), gameH = int(std::lround(float(targetHeight) / kk));
    const uint32_t pointed = pointedActor();  // the game writes its own name under it
    struct Near {
        float d = 0;
        uint32_t id = 0;
        int cls = 0;
    };
    std::vector<Near> shown, unknown;
    for (const auto& [id, box] : s.boxes) {
        const auto c = s.classes.find(id);
        if (c == s.classes.end() || id == pointed) continue;
        const float dx = (box[0] + box[2]) / 2 - float(gameW) / 2, dy = (box[1] + box[3]) / 2 - float(gameH) / 2;
        const Near n{dx * dx + dy * dy, id, c->second};
        const an::Entry* e = s.book.find(id);
        if (!e) {
            if (mayBeShown(s.on, c->second)) unknown.push_back(n);
            continue;
        }
        if (s.on.on(an::kindOf(c->second, e))) shown.push_back(n);
    }
    const auto nearer = [](const Near& a, const Near& b) { return a.d < b.d; };
    std::sort(unknown.begin(), unknown.end(), nearer);
    std::vector<uint32_t> ids;
    for (const Near& n : unknown) ids.push_back(n.id);
    for (const uint32_t id : s.book.due(ids, GetTickCount64(), an::kMostAsked))
        if (s.toAsk.size() < an::kMostAsked) s.toAsk.push_back(id);
    std::sort(shown.begin(), shown.end(), nearer);
    if (shown.size() > an::kMostShown) shown.resize(an::kMostShown);
    if (shown.empty()) return;

    float view[12];
    const bool camera = readGameCamera(view);
    const camera::Projection p = camera::projectionFor(gameW, gameH);
    if (camera) readActorPlaces(s.places);
    uint32_t ranksGen = 0;
    const std::unordered_map<uint16_t, int>& ranks = mobhpwin::classRanks(ranksGen);
    const bool view3d = view3dwin::active();
    for (const Near& n : shown) {
        const an::Entry& e = *s.book.find(n.id);
        const an::Kind kind = an::kindOf(n.cls, &e);
        const std::string name = an::shown(utf8(s, e.name));
        if (name.empty()) continue;
        float fx = 0, fy = 0;
        const auto place = camera ? s.places.find(n.id) : s.places.end();
        bool placed = false;
        if (place != s.places.end()) {
            const float* w = place->second.data();
            if (view3d) {  // the 3D view: a name behind the ground or a wall not written
                const float head[3] = {w[0], w[1] - 12.0f, w[2]};
                if (!view3dwin::seenActor(n.id, head)) continue;
            }
            const float c[3] = {w[0] * view[0] + w[1] * view[3] + w[2] * view[6] + view[9],
                                w[0] * view[1] + w[1] * view[4] + w[2] * view[7] + view[10],
                                w[0] * view[2] + w[1] * view[5] + w[2] * view[8] + view[11]};
            own_ground::Tl2 feet{};
            if (own_ground::placeView(p, c, feet) && feet.rhw > 0 && std::isfinite(feet.x) && std::isfinite(feet.y)) {
                fx = feet.x, fy = feet.y;
                placed = true;
            }
        }
        if (!placed) {  // its sprite's box from the pick list: the name under it
            const auto& b = s.boxes[n.id];
            fx = (b[0] + b[2]) / 2, fy = b[3];
        }
        Label l;
        l.x = fx * kk;
        l.y = (fy + 3) * kk;
        l.text = kind == an::Kind::Monster ? an::monsterLine(name, e.lv > 0 ? e.lv : referenceLevel(n.cls), e.hp)
                                           : name;
        l.rgb = colourOf(kind, n.id, n.cls, ranks);
        s.labels.push_back(std::move(l));
    }
}

void fill(State& s, uisheet::Content& c) {
    c.w = s.targetW, c.h = s.targetH;
    const float px = 12 * s.scale, w = 420 * s.scale, h = 16 * s.scale;
    for (const Label& l : s.labels)
        c.words.push_back(uisheet::Word{l.x - w / 2, l.y, w, h, px, h, l.text, c.hex(l.rgb), "word outline centre"});
}

}  // namespace

void frame(HWND game, const actornames::Switches& on, unsigned codePage, double k, int targetWidth, int targetHeight) {
    (void)game;
    State& s = state();
    s.on = on;
    s.codePage = codePage ? codePage : 1251;
    if (on.any() != s.wasOn) {
        s.wasOn = on.any();
        LOG_INFO("actor names: [interface] names_monsters %d, names_npcs %d, names_players %d, names_pets %d",
                 on.monsters, on.npcs, on.players, on.pets);
    }
    s.labels.clear();
    const bool world = on.any() && k > 0 && inGameWorld();
    if (world) {
        const std::string map = readGameMap();
        if (map != s.map || s.book.size() > kMostKept) {
            s.map = map;
            s.book.clear();
        }
        s.scale = uistyle::partScale(k);
        s.targetW = float(targetWidth), s.targetH = float(targetHeight);
        collect(s, k, targetWidth, targetHeight);
    }
    size_t key = std::hash<float>()(s.scale) ^ (s.labels.size() << 1);
    for (const Label& l : s.labels)
        key = key * 1000003u ^ std::hash<std::string>()(l.text) ^ (size_t(std::lround(l.x)) << 7) ^
              (size_t(std::lround(l.y)) << 19) ^ l.rgb;
    if (key != s.lastKey) {
        s.lastKey = key;
        ++s.gen;
    }
    s.sheet.world = true;
    s.sheet.frame("actor names", world && !s.labels.empty(), false, 0, 0, s.gen,
                  [&](uisheet::Content& c) { fill(s, c); });
    if (!s.labels.empty() && s.shownTold < 5) {
        ++s.shownTold;
        LOG_INFO("actor names: %zu names on the screen (%zu known on %s), the nearest first", s.labels.size(),
                 s.book.size(), s.map.c_str());
    }
}

void packet(const packets::Event& e) {
    State& s = state();
    if (!s.on.any()) return;
    if (const auto* n = std::get_if<packets::ActorName>(&e)) {
        s.book.heard(n->id, n->name, false, -1);
    } else if (const auto* a = std::get_if<packets::ActorInfo>(&e)) {
        s.book.heard(a->id, a->name, true, a->hp, a->lv);
    }
}

void beforeGameDraw() {
    State& s = state();
    if (s.toAsk.empty()) return;
    std::vector<uint32_t> ids;
    ids.swap(s.toAsk);
    static int known = -1;
    if (known < 0) {
        uint8_t have[sizeof kAskNameCode] = {};
        known = readGame(kAskName, have, sizeof have) && std::memcmp(have, kAskNameCode, sizeof have) == 0 ? 1 : 0;
        if (!known) LOG_INFO("actor names: the game's name request is not where this build has it - no name asked");
    }
    const uint32_t mode = read32(kModeNow);
    if (!known || !mode || !inGameWorld() || read32(read32(mode) + kModeMsgSlot) != kModeMsg) return;
    for (const uint32_t id : ids) reinterpret_cast<AskNameFn>(uintptr_t(kAskName))(mode, id);
    if (s.askTold < 5) {
        ++s.askTold;
        LOG_INFO("actor names: %zu names asked of the server (the game's own request, 0x0094)", ids.size());
    }
}

}  // namespace uagfx::win::actornameswin
