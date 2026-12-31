#include "core/live_config.hpp"

#include <cstring>
#include <memory>

#include "core/settings/schema.hpp"

namespace uagfx {
namespace {

// How the log and the statistics tell a change: by the key alone («sharpen 50 -> 80»), the ones that say little
// alone («on», «distance») by their section too
std::string toldName(const settings::IniSetting& s) {
    for (const char* section : {"ai", "buffs", "camera", "keys", "mcp", "notify", "panel", "report", "stats", "view3d"})
        if (std::strcmp(s.section, section) == 0) return settings::sectionKey(s);
    return s.key;
}

}  // namespace

// 3.0.29-beta.48: by the settings' table - every key of the file, what it was and what it is (a list written out by
// hand here had missed a newer key three times: 1.9.6, 3.0.20-beta.77, 3.0.27-beta.73)
LiveUpdate liveUpdate(const Config& running, const Config& file) {
    LiveUpdate u;
    u.next = running;
    u.next.written = std::make_shared<const Config>(file);
    Config shown = running;  // 2.2.2: the AI pictures' kinds as shown until now, not as the game started with them
    shown.ai = running.aiNow;
    for (const settings::IniSetting* s : settings::everyKey()) {
        const bool kind = (s->marks & settings::kAiKind) != 0;
        const Config& was = kind ? shown : running;
        if (s->field.same(was, file)) continue;
        if ((s->marks & settings::kNextStart) || (kind && aiWaits(settings::sectionKey(*s), running.ai, file.ai))) {
            u.waiting.push_back(settings::sectionKey(*s));
            continue;
        }
        if (!kind) s->field.copy(u.next, file);
        if (!(s->marks & settings::kQuiet))
            u.applied.push_back(toldName(*s) + " " + settings::tokenOf(*s, was) + " -> " + settings::tokenOf(*s, file));
    }
    // 2.2.1: a kind off is hidden at once, its pictures kept; the network and its models are the start's (Config::ai)
    u.next.aiNow = file.ai;
    u.next.effects = file.effects;  // what the driver adds to them (the night's hour, Pause) anew each frame
    return u;
}

bool waitsForStart(const std::string& key, const Config& running, const Config& file) {
    const settings::IniSetting* s = settings::findKey(key);
    // as shown: a group of the AI pictures without a model of its own waits with the common one
    if (!s || appliesNow(key) || settings::tokenOf(*s, running) == settings::tokenOf(*s, file)) return false;
    return !(s->marks & settings::kAiKind) || aiWaits(key, running.ai, file.ai);
}

bool appliesNow(const std::string& key) {
    const settings::IniSetting* s = settings::findKey(key);
    return s && !(s->marks & (settings::kNextStart | settings::kAiKind));
}

}  // namespace uagfx
