#pragma once
#include <cstdint>
#include <string>

namespace uagfx::serverlines {

// 3.0.27-beta.53 (R-XMMV74's cause in the chat): since 02.12 the server says its own lines in the player's language
// (uAthena db/lang_*.txt, chosen at the Sorceress) - the ones the chat knows by their words in each language the game's
// clients get: English, Ukrainian, Russian, Indonesian and Malay (both one here). «Experience Gained Base:…», the
// daily play time and «Character '…' is not online.» stay English there
enum class Line { None, AutolootAt, AutolootOff, ExpOn, ExpOff, ZenyOn, ZenyOff };
Line read(const std::string& utf8, std::string* rate = nullptr);  // rate: AutolootAt's, «12.50%»

// 3.0.12-beta.3 (a player's picture: «Досвід: Base +19 950 · Job +25 110», then «Base EXP +19 950», «Job EXP +25 110»):
// whether the server tells a kill's experience itself (@showexp) - the chat's own lines of it are held then.
// 3.0.29-beta.75 (seen live: the first kill after a pause told twice): it says so at each login and at the command, and
// that holds until it says otherwise or the character goes out to the list (the next one's own choice); heard by its
// lines of a gain alone - for two minutes after the last of them, as before
class ExpTeller {
  public:
    void said(Line line);      // ExpOn, ExpOff; the rest are nothing to it
    void gained(uint64_t ms);  // «Experience Gained Base:…»
    void left();               // out to the character list
    bool tells(uint64_t ms) const;

  private:
    bool on_ = false;
    uint64_t at_ = 0;  // the last line of a gain, 0 none
};

}  // namespace uagfx::serverlines
