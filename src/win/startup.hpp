#pragma once
#include <string>

#include "core/computer.hpp"
#include "core/config.hpp"
#include "core/renderer_choice.hpp"
#include "core/settings/lang.hpp"

namespace uagfx::win {

// What the first call of any export decides, once: the settings, the log and the renderer.
struct Startup {
    Config config;
    RendererChoice choice;
    int cardLevel = 1;  // 2.2: the card's for the automatic effects set (effect_groups::cardLevel)
    // 3.0.4-beta.35: its memory's alone (a weak one's grass thinned), and whether its speed was judged already
    // (core/card_speed.hpp: the judged level is cardLevel - the game's own judge goes on from it; 3.0.11-beta.58 the
    // whole ladder, every card)
    int memoryLevel = 1;
    bool cardSettled = false;
    // 2.2.1: the card's name, maker and video memory (the statistics, core/usage.hpp)
    std::string adapter;
    unsigned vendor = 0;
    unsigned long long vramMb = 0;
    Computer computer;  // 2.5.15: the processor, the memory, the power (the log, the statistics)
    settings::Lang lang = settings::Lang::En;  // 2.15: the player's (the settings app's choice, else Windows')
    bool graphicsTest = false;  // 3.0.5-beta.7: the settings app's «Тест графіки» started it (UARO_GRAPHICS_TEST)
};
const Startup& startup();

}  // namespace uagfx::win
