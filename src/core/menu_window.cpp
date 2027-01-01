#include "core/menu_window.hpp"

#include <string>

#include "core/settings/strings.hpp"

namespace uagfx::menuwin {

settings::Text textOf(Action a) {
    using settings::Text;
    switch (a) {
        case Action::Revive: return Text::MenuRevive;
        case Action::SavePoint: return Text::MenuSavePoint;
        case Action::CharSelect: return Text::MenuCharSelect;
        case Action::Exit: return Text::MenuExit;
        case Action::Settings: return Text::MenuSettings;
        case Action::Layout: return Text::MenuLayout;
        case Action::Test: return Text::MenuTest;
        case Action::Report: return Text::MenuReport;
        case Action::Keys: return Text::MenuKeys;
        case Action::Account: return Text::MenuAccount;
        case Action::Back: break;
    }
    return Text::MenuBack;
}

std::vector<Action> actions(Kind k) {
    switch (k) {
        // 3.0.18-beta.121: ours over the game's; .226: «Змінити акаунт» on the top (the owner); 3.0.24-beta.46 (the
        // audit 28.11, the owner's «да» to its order): the everyday ones, the ways out together, «Повернутися»
        case Kind::Alive:
            return {Action::Settings, Action::Keys, Action::Layout, Action::Test, Action::Report, Action::CharSelect,
                    Action::Account, Action::Exit, Action::Back};
        case Kind::Dead: return {Action::SavePoint, Action::CharSelect, Action::Exit, Action::Back};
        case Kind::DeadToken: break;
    }
    return {Action::Revive, Action::SavePoint, Action::CharSelect, Action::Exit, Action::Back};
}

bool groupStart(Kind k, Action a) { return k == Kind::Alive && (a == Action::CharSelect || a == Action::Back); }

bool ours(Action a) {
    return a == Action::Settings || a == Action::Layout || a == Action::Test || a == Action::Report;
}

bool local(Action a) { return a == Action::Keys; }

int buttonId(Kind k, Action a) {
    if (ours(a)) return 0;
    if (a == Action::Back) return 0x77;
    if (k == Kind::Alive)
        return a == Action::CharSelect || a == Action::Account ? 0x9A : a == Action::Exit ? 0x9B : 0;
    switch (a) {
        case Action::SavePoint: return 0x9A;
        case Action::CharSelect: return 0xBA;
        case Action::Exit: return 0xB9;
        case Action::Revive: return k == Kind::DeadToken ? 0x11F : 0;
        default: break;
    }
    return 0;
}

int firstFocus(Kind k) { return int(actions(k).size()) - 1; }

std::vector<KeyLine> keyLines(const std::string& text) {
    std::vector<KeyLine> out;
    size_t from = 0;
    while (from < text.size()) {
        size_t end = text.find('\n', from);
        if (end == std::string::npos) end = text.size();
        const std::string line = text.substr(from, end - from);
        from = end + 1;
        if (line.find_first_not_of(' ') == std::string::npos) continue;
        static const char* const kDashes[] = {" \xE2\x80\x94 ", " - "};  // « — », « - »
        size_t at = std::string::npos, len = 0;
        for (const char* d : kDashes) {
            const size_t p = line.find(d);
            if (p != std::string::npos && p < at) at = p, len = std::char_traits<char>::length(d);
        }
        if (at == std::string::npos)
            out.push_back(KeyLine{"", line});
        else
            out.push_back(KeyLine{line.substr(0, at), line.substr(at + len)});
    }
    return out;
}

}  // namespace uagfx::menuwin
