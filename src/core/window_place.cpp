#include "core/window_place.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "core/text.hpp"

namespace uagfx::winplace {

void Place::stand(panel::Standing& s, int screenW, int screenH) const {
    s.x = int(std::lround(x * float(std::max(0, screenW - s.w))));
    s.y = int(std::lround(y * float(std::max(0, screenH - s.h))));
}

void Place::from(int left, int top, const panel::Standing& s, int screenW, int screenH) {
    x = std::clamp(float(left) / float(std::max(1, screenW - s.w)), 0.0f, 1.0f);
    y = std::clamp(float(top) / float(std::max(1, screenH - s.h)), 0.0f, 1.0f);
}

Place Place::sized(const panel::Standing& was, const panel::Standing& now, int screenW, int screenH) const {
    panel::Standing stood = was;
    stand(stood, screenW, screenH);
    Place after;
    after.from(stood.x, stood.y, now, screenW, screenH);
    return after;
}

void Anchor::stand(const Place& place, panel::Standing& s, int screenW, int screenH) {
    if (was_ && was_->w == s.w && was_->h != s.h && screenW_ == screenW && screenH_ == screenH) {
        place.sized(*was_, s, screenW, screenH).stand(s, screenW, screenH);
        return;
    }
    place.stand(s, screenW, screenH);
    was_ = s, screenW_ = screenW, screenH_ = screenH;
}

bool Place::read(const std::string& line) {
    float a = 0, b = 0;
    if (std::sscanf(line.c_str(), "at %f %f", &a, &b) != 2) return false;
    if (!(a >= 0 && a <= 1 && b >= 0 && b <= 1)) return false;
    x = a, y = b;
    return true;
}

std::string Place::line() const {
    char text[48];
    std::snprintf(text, sizeof text, "at %.4f %.4f\n", x, y);
    return text;
}

void eachLine(const std::string& text, const std::function<void(const std::string& line)>& tell) {
    for (size_t at = 0; at < text.size();) {
        const size_t end = std::min(text.find('\n', at), text.size());
        if (const std::string line = text::trim(text.substr(at, end - at)); !line.empty()) tell(line);
        at = end + 1;
    }
}

bool number(const std::string& line, const char* name, int& n) {
    const size_t len = std::strlen(name);
    if (line.size() <= len + 1 || line.compare(0, len, name) != 0 || line[len] != ' ') return false;
    char* end = nullptr;
    const long v = std::strtol(line.c_str() + len + 1, &end, 10);
    if (end == line.c_str() + len + 1 || *end) return false;
    n = int(v);
    return true;
}

}  // namespace uagfx::winplace
