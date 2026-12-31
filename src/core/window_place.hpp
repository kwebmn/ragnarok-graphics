#pragma once
#include <functional>
#include <optional>
#include <string>

#include "core/window_panel.hpp"

namespace uagfx::winplace {

// 3.0.29-beta.52 (the audit 31.12, task 16): where a window stands - its shares of the room it leaves free (0 at the
// left or the top edge, 1 at the right or the bottom one), so that it is whole on a screen of any size. Eight windows
// counted, read and wrote it each by itself
struct Place {
    float x = 0, y = 0;
    void stand(panel::Standing& s, int screenW, int screenH) const;
    void from(int left, int top, const panel::Standing& s, int screenW, int screenH);  // put there: its shares now
    // 3.0.29-beta.54: sized by the player, `was` before and `now` after it - its top left corner where it was
    Place sized(const panel::Standing& was, const panel::Standing& now, int screenW, int screenH) const;
    // its line of the window's file, «at 0.3000 0.2300»; false: another line, or no shares in it - what stood is kept
    bool read(const std::string& line);
    std::string line() const;
};

// 3.0.29-beta.56 (the live check of .55: «Навички» went 26 pixels up under the pointer as «Наступна» was opened, its
// row of jobs making it taller): a window of another height than before - its top left corner stays where it was, as
// far as the window fits there. Of another width, or on another screen, it stands by its shares
class Anchor {
public:
    void stand(const Place& place, panel::Standing& s, int screenW, int screenH);
    void forget() { was_.reset(); }  // put elsewhere
private:
    std::optional<panel::Standing> was_;
    int screenW_ = 0, screenH_ = 0;
};

// A window's file, line by line (the empty ones left out)
void eachLine(const std::string& text, const std::function<void(const std::string& line)>& tell);
// ... one of a number, «tab 3»: false - another line, or no number in it
bool number(const std::string& line, const char* name, int& n);

}  // namespace uagfx::winplace
