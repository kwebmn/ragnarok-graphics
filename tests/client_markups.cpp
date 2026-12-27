#include "client_markups.hpp"

#include <filesystem>
#include <fstream>
#include <regex>
#include <sstream>

namespace clientmarkups {

std::vector<Markup> all(const std::string& typed) {
    static const std::regex joined(R"(\)RML"\s*(?:\w+\s*)?R"RML\()"), bound(R"re(data-[a-z0-9-]+\s*=\s*"[^"]*")re"),
        field(R"re(\{\{[^}]*\}\}(\s*</span>)?(\s*<span\s+class="(?:gw)?caret"))re");
    std::vector<Markup> out;
    for (const char* folder : {"src/win", "src/uikit"})
        for (const auto& f : std::filesystem::directory_iterator(std::string(UAGFX_SOURCE_DIR) + "/" + folder)) {
            if (f.path().extension() != ".cpp") continue;
            std::ifstream in(f.path());
            std::stringstream text;
            text << in.rdbuf();
            const std::string t = std::regex_replace(text.str(), joined, "");
            for (size_t at = t.find("R\"RML("); at != std::string::npos; at = t.find("R\"RML(", at + 1)) {
                const size_t end = t.find(")RML\"", at);
                if (end == std::string::npos) break;
                std::string r = t.substr(at + 6, end - at - 6);
                if (r.find("<rml>") == std::string::npos) continue;
                // a window put together of pieces: the ones after it, up to the document's end
                for (size_t next = end; r.find("</rml>") == std::string::npos;) {
                    next = t.find("R\"RML(", next);
                    const size_t stop = next == std::string::npos ? next : t.find(")RML\"", next);
                    if (stop == std::string::npos) break;
                    r += t.substr(next + 6, stop - next - 6);
                    next = stop;
                }
                if (r.find("</rml>") == std::string::npos) r += "</body></rml>";  // closed by an ordinary string there
                r = std::regex_replace(r, field, typed + "$1$2");
                r = std::regex_replace(r, bound, "");
                for (size_t a = r.find("{{"); a != std::string::npos; a = r.find("{{", a)) {
                    const size_t b = r.find("}}", a);
                    if (b == std::string::npos) break;
                    r.replace(a, b + 2 - a, "Words");
                }
                out.push_back(Markup{f.path().stem().string(), r});
            }
        }
    return out;
}

}  // namespace clientmarkups
