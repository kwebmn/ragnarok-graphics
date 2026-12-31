#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "core/card_names.hpp"
#include "core/window_panel.hpp"

namespace uagfx::win::clienttables {

// 3.0.11-beta.41: the client's name tables, read once on the game's thread (the hotbar's, the chat's): a skill's
// name (data\skillnametable.txt «AC_DOUBLE#Double_Strafe#») and an item's number (data\idnum2itemdisplaynametable.txt)
// to their words, an item's number to its icon's file (data\idnum2itemresnametable.txt); the words as the tables have
// them (their «_» kept - hotbar::spaced)
const std::map<std::string, std::string>& skillNames();
const std::map<std::string, std::string>& itemNames();
const std::map<std::string, std::string>& itemFiles();
// 3.0.11-beta.42: an unidentified item's words by its number (data\num2itemdisplaynametable.txt)
const std::map<std::string, std::string>& unknownNames();
// 3.0.29-beta.50: a thing's words by its number (UTF-8), an unidentified one's own; "#501" - none
std::string itemWords(int id, bool identified, unsigned codePage);
// 3.0.11-beta.42: an item's or a skill's icon by its file (data\texture\유저인터페이스\item\<file>.bmp, its magenta
// keyed out) at `side` square, its corners rounded `radius`, premultiplied; read once a file (none: null, logged)
const panel::Picture* icon(const std::string& file, int side, float radius);
const panel::Picture* itemIcon(int id, int side, float radius);  // an item's, by its number
// 3.0.25-beta.28 (R-WVP27C «дуже довго почалось прогружати склад»): once a frame on the game's thread - the icons put
// off by the read budget read ahead within it (core/icon_queue), not only when their window asks again (the item
// windows read their lists every 200-500 ms: the icons came 1-2 at each such read, 100 in 5 s)
void pumpIcons();
// 3.0.11-beta.74 (the owner: «иконки скилов, предметов, и всего остального также по возможности грузить в текстур
// которые обработаны»): an item's or a skill's icon's pixels - the AI texture pack's (4x the game's, its own alpha)
// when it has one and [interface] pack_icons is on (win/pack_pictures), else the game's .bmp with its magenta
// see-through; straight alpha. `from`: where from, or why none (for the log)
bool iconPixels(const std::string& file, std::vector<uint32_t>& argb, int& width, int& height,
                std::string* from = nullptr);
// 3.0.11-beta.149: an item's big picture (data\texture\유저인터페이스\collection\<file>.bmp, its magenta see-through),
// straight alpha; false none (most items have none in uaRO's archives)
bool collectionPixels(const std::string& file, std::vector<uint32_t>& argb, int& width, int& height);
// 3.0.18-beta.110: a card's illustration (data\texture\유저인터페이스\cardbmp\<file>.bmp; num2cardillustnametable.txt
// names it by the card's number)
bool cardArtPixels(const std::string& file, std::vector<uint32_t>& argb, int& width, int& height);
// 3.0.11-beta.81: a skill's AEGIS name by its id in the game's table ([0x74B9AC][id], FUN_00505ce0 - checked once by
// its first name, NV_BASIC); "" none. A skill's words by that name as the client's skillnametable has them (UTF-8),
// the name itself when it has none; and by its id, the server's name (core/skill_info) where the client has neither
std::string skillAegis(int id);
std::string skillWords(const std::string& aegis, unsigned codePage);
std::string skillTitle(int id, unsigned codePage);
// A client's file as the game finds it (its zips and updates too), else from the game's folder's archives
bool readClientFile(const std::string& entry, std::string& out);
// 3.0.18-beta.112: the cards' words in things' names (data\cardprefixnametable.txt, cardpostfixnametable.txt),
// read once
const cardnames::Tables& cardWords();

}  // namespace uagfx::win::clienttables
