#pragma once

namespace uagfx::win::actorclassguard {

// 3.0.24-beta.151 (R-NX46YS): a player's figure (CPc and its two kin) sent a class the client has no name for - the
// game's CGameActor::SetJob 0x54AE30 through ours first: such a class left for the one the figure had
// (core/actor_class), told in the log. Other figures (monsters, NPCs, mercenaries) as before. On the game's thread.
void install();

}  // namespace uagfx::win::actorclassguard
