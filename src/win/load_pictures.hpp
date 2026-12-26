#pragma once

namespace uagfx::win {

// 3.0.27-beta.75 (F180): uaRO.exe's loop over a map's models (in FUN_004ea9a0) draws its loading picture anew for each
// per cent and shows it - some 100 a load, of which a player sees four or five. Its two calls there, the windows drawn
// (0x4EAD24) and the scene made of them (0x4EAD2F), go through the driver now: ten pictures a second are drawn
// (core/load_pace), for the per cents between them neither - the scene answers as when it cannot begin, so the game
// shows nothing and goes on. Its messages are taken at each per cent as before. Once, after installWindowsDraw (which
// knows the first of the two by the game's own function); false: another build of the game, all of them drawn.
bool installLoadPictures();

}  // namespace uagfx::win
