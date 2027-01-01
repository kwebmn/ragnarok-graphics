#include "core/update_words.hpp"

#include "core/settings/strings.hpp"

namespace uagfx::update {
namespace {

using settings::Text;

// What stands between `before` and `after` in `s`; false when either is not there. An empty `after`: to the end
bool between(const std::string& s, const std::string& before, const std::string& after, std::string& out) {
    const size_t at = s.find(before);
    if (at == std::string::npos) return false;
    const size_t from = at + before.size(), to = after.empty() ? s.size() : s.find(after, from);
    if (to == std::string::npos) return false;
    out = s.substr(from, to - from);
    return true;
}

}  // namespace

std::string words(settings::Lang l, const std::string& e) {
    const auto has = [&](const char* part) { return e.find(part) != std::string::npos; };
    const auto say = [&](Text t, const std::vector<std::string>& args = {}) {
        return settings::fmt(settings::tr(l, t), args);
    };
    std::string a, b;
    if (between(e, "no answer from ", " (error ", a) && between(e, "(error ", ")", b))
        return say(Text::WhyNoAnswer, {a, b});
    if (between(e, " answered ", " for ", b))
        return say(Text::WhyAnswered, {e.substr(0, e.find(' ')), b});
    if (has("the connection broke")) return say(Text::WhyBroke);
    if (has("SHA-256 differs") || has("arrived damaged")) return say(Text::WhyDamaged);
    if (between(e, "the disk has ", " MB free", a) && between(e, " MB free, ", " MB needed", b))
        return say(Text::WhyDisk, {a, b});
    if (has("not signed with our key")) return say(Text::WhyNotSigned);  // 3.0.29-beta.47
    if (has("the disk is full")) return say(Text::WhyDiskFull);
    if (has("administrator rights")) return say(Text::WhyAdmin);
    if (has("the game is running") || has("uaro-render64.exe still runs")) return say(Text::WhyGame);
    if (has("uaRO Studio is open")) return say(Text::WhyStudio);
    for (const char* cannot : {"cannot replace ", "cannot put back ", "cannot put ", "cannot write ", "cannot remove ",
                               "cannot take ", "cannot unpack "}) {
        if (e.rfind(cannot, 0) != 0) continue;
        a = e.substr(std::string(cannot).size());
        for (const char* tail : {" in its place", " away", " (error"})
            if (a.find(tail) != std::string::npos) a.resize(a.find(tail));
        return say(Text::WhyFile, {a});
    }
    return e;
}

}  // namespace uagfx::update
