#pragma once
#include <string>

namespace uagfx::serverlines {

// 3.0.27-beta.53 (R-XMMV74's cause in the chat): since 02.12 the server says its own lines in the player's language
// (uAthena db/lang_*.txt, chosen at the Sorceress) - the ones the chat knows by their words in each language the game's
// clients get: English, Ukrainian, Russian, Indonesian and Malay (both one here). «Experience Gained Base:…», the
// daily play time and «Character '…' is not online.» stay English there
enum class Line { None, AutolootAt, AutolootOff, ExpOn, ExpOff, ZenyOn, ZenyOff };
Line read(const std::string& utf8, std::string* rate = nullptr);  // rate: AutolootAt's, «12.50%»

}  // namespace uagfx::serverlines
