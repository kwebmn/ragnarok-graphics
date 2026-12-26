#pragma once

namespace uagfx::win {

// 3.0.27-beta.76 (F181, core/skill_saves): the levels chosen for the skills - 1075 registry values the game writes at
// every way out of a map. On the way to another map only the changed ones go there. Another build of the game: as
// before, with a line in the log
bool installSkillSaves();

}  // namespace uagfx::win
