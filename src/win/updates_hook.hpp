#pragma once
#include <string>
#include <vector>

#include "core/frame_pace.hpp"

namespace uagfx::win {

// 3.0.2-beta.5 (the user: the admin's new content as a GRF of his own in a folder of its own): the GRFs in
// <client>\updates\ over the game's archives (core/updates.hpp) - uaRO.exe's archive functions hooked at the driver's
// load, the archives opened at the first lookup. The game's loose data\ files still come first. Nothing when the
// folder holds no GRF, [client] updates is off or the build is another.
void installUpdates();
// Its lines for the driver's log, which opens later (real_ddraw)
void logUpdates();
// 3.0.11-beta.15: a file of the game's as the game itself finds it (its CFileMgr::GetData: updates\ first when
// mounted, then DATA.INI's archives in its order with its own names - zips, GRFs) - the driver's own pictures (the
// reference's sprites and icons). The game's thread only; false: another uaRO.exe build, or no such file.
bool readGameFile(const std::string& name, std::string& out);
// 3.0.19-beta.51 (core/frame_pace): the game's archive reads on the calling thread since its last call - how many,
// their time, the slowest; from now on that thread's reads are the ones counted (the game's, at its present)
void takeFrameReads(framepace::GameFrame& frame);
// 3.0.22-beta.2 (core/read_ahead): the game's slow archive reads on that thread since the last call (their names, 64
// at most) - kept by map and read ahead at the next start and map (win/read_ahead)
std::vector<std::string> takeSlowReads();
// 3.0.25-beta.6 (core/holiday_tree.hpp): Lutie's tree in Prontera's map as the game reads it - wanted ([effects]
// seasons and holiday_tree, as the effects are made) on the holiday's days ([effects] holiday: core/holiday's kAuto,
// kAlways, kNever). Needs the game's GetData hooked (installUpdates). 3.0.25-beta.21: the snowmen round it, wanted by
// [effects] holiday_snowmen. 3.0.25-beta.46: the same tree in Payon, Geffen, Alberta, Aldebaran and Juno ([effects]
// holiday_town_trees)
void setHolidayTree(bool tree, bool snowmen, bool townTrees, int holiday);
// 3.0.25-beta.14 (core/game_weather): the maps the client's own data\etcinfo.txt gives its sakura (as the game read
// it at its start: "prontera", "pay_arche"); none before it is read, or with the game's GetData not hooked
std::vector<std::string> clientSakuraMaps();

}  // namespace uagfx::win
