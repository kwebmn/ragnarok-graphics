#pragma once

namespace uagfx::win {

// 3.0.24-beta.161 (core/skill_sp_gate_exe; the owner: «скил мерчанта говорят не работает»): a skill at 0 SP no
// longer taken for a passive one by the game's bar and skill tree - each of the four places reads the skill's type;
// once, all four or none, after this build's bytes are checked
bool installSkillSpGateFix();

}  // namespace uagfx::win
