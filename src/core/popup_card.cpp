#include "core/popup_card.hpp"

#include "core/settings/strings.hpp"

namespace uagfx::popupcard {

std::vector<Item> items(const std::vector<std::string>& raw, const std::string& separator) {
    std::vector<Item> out;
    for (size_t i = 0; i < raw.size(); ++i) {
        if (raw[i] == separator) {
            out.push_back(Item{"", true});
            continue;
        }
        out.push_back(Item{raw[i], false});
        if (i + 1 < raw.size() && raw[i + 1] == raw[i]) ++i;  // its second half row
    }
    return out;
}

std::string translated(const std::string& text, settings::Lang lang) {
    if (lang == settings::Lang::En) return text;
    using settings::Text;
    static const struct {
        const char* game;
        Text ours;
    } kLines[] = {{"Feed Pet", Text::PetFeed},
                  {"Performance", Text::PetPerform},
                  {"Return to Egg Shell", Text::PetEgg},
                  {"Unequip Accessory", Text::PetUnequip},
                  {"Check the Pet Status", Text::PetStatusCheck}};
    for (const auto& l : kLines)
        if (text == l.game) return settings::tr(lang, l.ours);
    return text;
}

int pickNumber(const std::vector<Item>& items, int row) {
    if (row < 0 || row >= int(items.size()) || items[size_t(row)].separator) return -1;
    int n = 0;
    for (int i = 0; i < row; ++i)
        if (!items[size_t(i)].separator) ++n;
    return n;
}

}  // namespace uagfx::popupcard
