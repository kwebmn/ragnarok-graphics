#pragma once
#include <vector>

namespace uagfx::loginsnow {

// 3.0.25-beta.7 (the seasons page's 27: «зимний экран входа»): snow falling over the login screen (win/login_card)
// and over the launcher's winter picture (app/launcher_view) - each flake by the time alone (no state: the same
// picture for the same moment), three depths (the far ones small, slow and faint), drifting with the wind and swaying;
// about one a 9000 square pixels. `scale` the interface's size (the flakes and their speeds with it).
struct Flake {
    float x = 0, y = 0;  // its middle in the picture's pixels
    float size = 0;      // across
    float alpha = 0;     // 0-1
    int depth = 0;       // 0 far, 1, 2 near
};
void flakes(double seconds, int width, int height, float scale, std::vector<Flake>& out);

}  // namespace uagfx::loginsnow
