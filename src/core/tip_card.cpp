#include "core/tip_card.hpp"

#include "core/text.hpp"

namespace uagfx::tipcard {

using text::trim;

std::vector<std::string> paragraphs(const std::vector<std::string>& lines) {
    std::vector<std::string> out;
    for (const std::string& line : lines) {
        std::string t = trim(line);
        if (out.empty() && !t.empty() && t[0] == '*') t = trim(t.substr(1));
        if (!t.empty()) out.push_back(t);
    }
    return out;
}

std::string counter(int number, int count) {
    if (count <= 0 || number <= 0) return "";
    return std::to_string(number) + " / " + std::to_string(count);
}

int gameButton(Part p) {
    switch (p) {
        case Part::Back: return 0xB4;
        case Part::Next: return 0x98;
        case Part::Close: return 0x87;
        case Part::Startup: return 0x93;
        case Part::None: break;
    }
    return 0;
}

}  // namespace uagfx::tipcard
