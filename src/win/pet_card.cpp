#include "win/pet_card.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "core/pet_card.hpp"
#include "core/settings/strings.hpp"
#include "win/code_page.hpp"
#include "win/game_camera.hpp"
#include "win/game_memory.hpp"
#include "win/game_wnd.hpp"
#include "win/live_card.hpp"
#include "win/log.hpp"
#include "win/words.hpp"

namespace uagfx::win::petcardwin {
namespace {

namespace pt = uagfx::petcard;
using settings::Text;

// uaRO.exe's: the pet window; the pet as the game keeps it (0x01a2's): its name (24 bytes), level, fullness,
// closeness, the accessory worn
constexpr gamewnd::Known kPet{gamewnd::kManager + 0x1B4, 0x697FD8, 0x464C50};
constexpr const char* kPetWindow = "pet: the game's pet window";
constexpr uint32_t kName = 0x771A78, kLevel = 0x771AA0, kHunger = 0x771AA4, kIntimacy = 0x771AA8;
constexpr uint32_t kAccessory = 0x771A98;

// 3.0.18-beta.81 (item 4): the pet a live window - its gauges and four commands laid out by flexbox
const char* kLive = R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lw petw" data-style-background-color="ground">
<div class="head"><span class="title">{{title}}</span></div>
<span class="x ctl" data-event-click="pet_close()"><span class="cxa"></span><span class="cxb"></span></span>
<div class="namerow"><span class="name">{{name}}</span><span class="lv">{{level}}</span></div>
<div class="stat"><span class="lbl">{{hunger_word}}</span><span class="val">{{hunger_state}}</span></div>
<div class="gauge"><div class="fill" data-style-width="hunger + '%'"></div></div>
<div class="stat"><span class="lbl">{{intimacy_word}}</span><span class="val">{{intimacy_state}}</span></div>
<div class="gauge"><div class="fill love" data-style-width="intimacy + '%'"></div></div>
<div class="btns grid4"><div class="btn ctl" data-for="c, i : commands" data-class-main="i == 0" data-class-off="!c.allowed"
  data-event-click="pet_command(i)">{{c.label}}</div></div>
<div id="ring" class="ring"></div>
</body></rml>)RML";

struct CommandView {
    Rml::String label;
    bool allowed = false;
    bool operator==(const CommandView& o) const { return label == o.label && allowed == o.allowed; }
};

struct State : LiveCard {
    State() : LiveCard(winstack::Win::Pet) {}
    gamewnd::Hidden game;
    pt::Info info;
    std::vector<CommandView> commands;
    Rml::String title, name, level, hungerWord, hungerState, intimacyWord, intimacyState;
    float hunger = 0, intimacy = 0;  // of 100
    int told = 0;
};

State& state() {
    static State s;
    return s;
}

pt::Info infoOf(unsigned codePage) {
    pt::Info i;
    char name[25] = {};
    readGame(kName, name, 24);
    i.name = utf8Of(widened(name, codePage));
    i.level = int32_t(read32(kLevel));
    i.hunger = int32_t(read32(kHunger));
    i.intimacy = int32_t(read32(kIntimacy));
    i.accessory = read32(kAccessory) != 0;
    return i;
}

void command(State& s, int index) {
    const uint32_t window = kPet.now();
    if (!window || index < 0 || index > 3 || !pt::allowed(s.info, pt::Command(index))) return;
    const char* const names[4] = {"feed", "perform", "the accessory off", "back into the egg"};
    if (s.told++ < 30) LOG_INFO("pet: %s - the window's menu choice %d (its message 0x27)", names[index], index);
    gamewnd::tell(window, pt::kMenuMsg, pt::gameChoice(pt::Command(index)));
}

void closeIt(State& s) {
    const uint32_t window = kPet.now();
    if (!window) return;
    if (s.told++ < 30) LOG_INFO("pet: closed (the window's 0x87)");
    gamewnd::press(window, pt::kCloseButton);
}

void words(State& s) {
    constexpr Text kHungry[5] = {Text::PetHungry0, Text::PetHungry1, Text::PetHungry2, Text::PetHungry3,
                                 Text::PetHungry4};
    constexpr Text kClose[5] = {Text::PetClose0, Text::PetClose1, Text::PetClose2, Text::PetClose3, Text::PetClose4};
    constexpr Text kCommands[4] = {Text::PetFeed, Text::PetPerform, Text::PetUnequip, Text::PetEgg};
    const pt::Info& i = s.info;
    std::vector<CommandView> commands;
    for (int c = 0; c < 4; ++c) commands.push_back(CommandView{say(kCommands[c]), pt::allowed(i, pt::Command(c))});
    uikit::Values(s.live.doc)(s.title, say(Text::PetTitle))(s.name, i.name)(s.commands, std::move(commands))(
        s.level, settings::fmt(say(Text::PetLevel), {std::to_string(i.level)}))(s.hungerWord, say(Text::PetHunger))(
        s.hungerState, say(kHungry[pt::hungerState(i.hunger)]))(s.intimacyWord, say(Text::PetIntimacy))(
        s.intimacyState, say(kClose[pt::intimacyState(i.intimacy)]))(s.hunger, float(std::clamp(i.hunger, 0, 100)))(
        s.intimacy, float(std::clamp(i.intimacy, 0, 1000)) / 10);
}

}  // namespace

void frame(HWND game, bool on, unsigned codePage, double k, int targetWidth, int targetHeight) {
    State& s = state();
    s.turn(on, "pet: [interface] pet");
    s.make("pet", kLive, [&s](Rml::DataModelConstructor& m) {
        uikit::rows<CommandView>(m, "label", &CommandView::label, "allowed", &CommandView::allowed);
        m.Bind("commands", &s.commands);
        m.Bind("title", &s.title);
        m.Bind("name", &s.name);
        m.Bind("level", &s.level);
        m.Bind("hunger_word", &s.hungerWord);
        m.Bind("hunger_state", &s.hungerState);
        m.Bind("intimacy_word", &s.intimacyWord);
        m.Bind("intimacy_state", &s.intimacyState);
        m.Bind("hunger", &s.hunger);
        m.Bind("intimacy", &s.intimacy);
        uikit::on(m, "pet_command", [&s](int i) { command(s, i); });
        uikit::on(m, "pet_close", [&s] { closeIt(s); });
    });
    const bool world = inGameWorld();
    const uint32_t window = world ? kPet.now() : 0;
    if (world) s.game.hold(window, on, kPetWindow);
    if (!s.open(on && window, game, k, targetWidth, targetHeight)) return;
    if (s.fresh) LOG_INFO("pet: the game's pet window - the new card shows it");
    s.info = infoOf(codePage);
    words(s);
    s.put([&s](int w, int h) {
        return cardplace::inside(int(float(s.targetW) * 0.68f), int(float(s.targetH) * 0.30f), w, h, s.targetW,
                                 s.targetH);
    }, ".btn, .x");
}

bool close() {
    State& s = state();
    if (!s.shown) return false;
    closeIt(s);
    return true;
}

void beforeGameDraw() {
    State& s = state();
    if (s.on && inGameWorld()) s.game.hold(kPet.now(), true, kPetWindow);
}

LiveCard& card() { return state(); }

}  // namespace uagfx::win::petcardwin
