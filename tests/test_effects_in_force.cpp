// The driver works by the effects in force - Context::effects(), what effect_groups::effective() leaves of the file's:
// the set's for the card, the groups, the light modes -, not by the file's own switches (config.effects), which a set
// leaves as they were. 3.0.29-beta.66: the driver asked for the winter's roads by the file's own, and everyone on the
// automatic set had none from 3.0.25-beta.4 on. Read from the sources of src/win; src/win/gpu aside: its settings are
// what the driver hands on
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>

#include "core/effect_groups.hpp"
#include "test.hpp"

namespace {

const std::string kRoot = UAGFX_SOURCE_DIR;
const std::string kFilesOwn = "config.effects";

std::string textOf(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    std::stringstream s;
    s << in.rdbuf();
    return s.str();
}

// EffectSettings' names of the switches a set decides, from the table that lists them: {"key", Group, level, &E::name}
std::set<std::string> decidedBySets() {
    std::set<std::string> names;
    const std::string text = textOf(kRoot + "/src/core/effect_groups.cpp");
    const std::string mark = ", &E::";
    for (size_t at = text.find(mark); at != std::string::npos; at = text.find(mark, at + 1)) {
        const size_t from = at + mark.size();
        size_t to = from;
        while (to < text.size() && (std::isalnum(static_cast<unsigned char>(text[to])) || text[to] == '_')) ++to;
        names.insert(text.substr(from, to - from));
    }
    return names;
}

// The file's own taken whole, by file: made into those in force (context.cpp, the test's in context_test.cpp), compared
// with the file's of before (context.cpp twice), shown as the file has them (console.cpp)
const std::map<std::string, int> kWhole = {{"context.cpp", 3}, {"context_test.cpp", 1}, {"console.cpp", 2}};

}  // namespace

TEST(effects_in_force_are_what_the_driver_reads) {
    const std::set<std::string> decided = decidedBySets();
    CHECK(int(decided.size()) >= uagfx::effect_groups::memberCount() && decided.count("seasons") == 1);
    std::map<std::string, int> whole;
    int seen = 0;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(kRoot + "/src/win")) {
        const std::string path = entry.path().generic_string(), end = entry.path().extension().string();
        if ((end != ".cpp" && end != ".hpp") || path.find("/src/win/gpu/") != std::string::npos) continue;
        const std::string text = textOf(entry.path());
        for (size_t at = text.find(kFilesOwn); at != std::string::npos; at = text.find(kFilesOwn, at + 1)) {
            size_t to = at + kFilesOwn.size();
            const size_t lineAt = text.rfind('\n', at) + 1;
            const size_t note = text.find("//", lineAt);
            if (note < at) continue;  // told of in a comment
            ++seen;
            const auto line = std::count(text.begin(), text.begin() + long(at), '\n') + 1;
            const std::string where = path.substr(kRoot.size() + 1) + ":" + std::to_string(line);
            if (to < text.size() && text[to] == '.' && to + 1 < text.size() && text[to + 1] != '*') {
                size_t last = ++to;
                while (last < text.size() && std::isalnum(static_cast<unsigned char>(text[last]))) ++last;
                const std::string name = text.substr(to, last - to);
                if (decided.count(name))
                    std::printf("  %s: config.effects.%s is the file's own - Context::effects() has what is drawn\n",
                                where.c_str(), name.c_str());
                CHECK(decided.count(name) == 0);
            } else {
                const std::string file = entry.path().filename().string();
                const auto known = kWhole.find(file);
                const bool fine = ++whole[file] <= (known == kWhole.end() ? 0 : known->second);
                if (!fine)
                    std::printf("  %s: config.effects taken whole is the file's own - Context::effects() has what is "
                                "drawn\n", where.c_str());
                CHECK(fine);
            }
        }
    }
    CHECK(seen > 10);
}
