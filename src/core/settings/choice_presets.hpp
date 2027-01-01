#pragma once
#include <string>
#include <utility>
#include <vector>

#include "core/config_choices.hpp"
#include "core/settings/lang.hpp"

namespace uagfx::settings::presets {

// 3.0.17-beta.2 (the concept «простой старт і налаштування»: «пресеты» for the players who will not sort hundreds of
// switches): three choices, each its own keys of uaro-graphics.ini so any mix works - «Картинка» (the effects'
// preset and tier), «Інтерфейс» (the new interface whole, its screen with the game's windows, or the game's own),
// «Текстури» (the HD texture pack, lighter, or the game's pictures). A choice writes only its keys; what the player
// changed by hand shows as «змінено N».

// 3.0.29-beta.17 (the owner 30.12, «ввести аниме режим в лаунчере для выбора?», «да, делать»): «Стиль світу» - a look
// over any «Картинка», not a fifth of them
enum class Choice : int { Picture, Interface, Textures, Style };
constexpr int kChoices = 4;
enum class Picture : int { Auto, Game, Better, Remaster };  // «Авто», «Як у грі», «Покращена», «Ремастер»
enum class Ui : int { New, NewScreen, Classic };            // «Новий», «Новий екран, вікна гри», «Класичний»
enum class Textures : int { Hd, HdLight, Original };        // «HD», «HD економно», «Оригінальні»
enum class Style : int { Usual, Anime };                    // «Звичайний», «Аніме»

int variants(Choice c);
// The variant's keys: "section.key" -> the token it writes
std::vector<std::pair<std::string, std::string>> keysOf(Choice c, int variant);

struct Match {
    int variant = 0;  // the nearest
    int changed = 0;  // how many of its keys the settings have otherwise
};
Match match(Choice c, const Config& config);

// 3.0.17-beta.9 (the owner: «тест видеокарты ... просто запустил оно посмотрело видеокарту и выбрало», then «без
// этого всего» - no recorded scenes): «Картинка» and «Текстури» for the card - its level 1-3 (as the game judged
// its drawing, card_speed, else by its memory, effect_groups::cardLevel) and its own memory (integrated: the
// computer's, HD light)
struct Suggestion {
    int picture = 0, textures = 0;
};
Suggestion suggest(int cardLevel, unsigned long long vramMb, bool integrated);

// 3.0.17-beta.10 (the concept: the first start's cards, one press for the three choices): the kinds of players
enum class Kind : int { AllNew, NewLookOldUi, WeakPc, Classic };
constexpr int kKinds = 4;
struct Persona {
    int picture = 0, ui = 0, textures = 0;
};
Persona persona(Kind k, const Suggestion& card);  // the new look takes the card's picture and textures
// 3.0.18-beta.196 (the launcher's first start): the card «для вашої відеокарти» - everything new where the card draws
// it (level 2-3, its own 2 GB and more), else the weak computer's
Kind suggestedKind(int cardLevel, unsigned long long vramMb, bool integrated);
Text kindName(Kind k);  // «Хочу все нове», ...

Text headOf(Choice c);             // «Картинка», «Інтерфейс», «Текстури», «Стиль світу»
Text nameOf(Choice c, int variant);  // the variant's words

}  // namespace uagfx::settings::presets
