#pragma once
#include "core/skill_window.hpp"

namespace uagfx::win::skilltabs {

// 3.0.29-beta.56: what «Навички» shows, read from the game and the client's tables - a tab for each job the character
// passed through: the skills the server sent (win/game_skill), then the closed ones of the server's tree
// (core/skill_tree) with why they are; last «Наступна», the new skills of the job to come - of two jobs the one
// `next` names. With their pictures at `scale`; no plan on them.
skillwin::Data read(unsigned codePage, float scale, int next);

}  // namespace uagfx::win::skilltabs
