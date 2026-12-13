#include "core/voice_line.hpp"

#include "core/chat_line.hpp"

namespace uagfx::voiceline {
namespace {

std::string lower(const std::string& s) {
    std::string out = s;
    for (char& c : out)
        if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
    return out;
}

std::string primary(const std::string& tag) { return tag.substr(0, tag.find('-')); }

}  // namespace

std::string tidy(const std::string& utf8) {
    std::string out;
    out.reserve(utf8.size());
    bool space = false;
    for (const char c : utf8) {
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            space = !out.empty();
            continue;
        }
        if (space) out += ' ';
        space = false;
        out += c;
    }
    // one final full stop goes (the chat's lines have none); dots («...») stay
    if (!out.empty() && out.back() == '.' && (out.size() < 2 || out[out.size() - 2] != '.')) out.pop_back();
    while (!out.empty() && out.back() == ' ') out.pop_back();
    size_t letters = 0;  // a letter or a digit: ASCII ones and every UTF-8 letter's first byte
    for (const char c : out) {
        const unsigned char u = static_cast<unsigned char>(c);
        if ((u >= '0' && u <= '9') || (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || u >= 0xC0) ++letters;
    }
    return letters >= 2 ? out : std::string();
}

bool put(Pending& p, const std::string& line, const std::string& phrase, size_t most, uint64_t now, std::string& out) {
    if (phrase.empty()) return false;
    const bool own = !p.text.empty() && line == p.text;
    std::string joined = line;
    while (!joined.empty() && joined.back() == ' ') joined.pop_back();
    if (!joined.empty()) joined += ' ';
    joined += phrase;
    if (chatline::lettersOf(joined) > most) return false;
    const bool armed = line.empty() || (own && p.armed);
    p.text = joined;
    p.armed = armed;
    p.sendAt = armed ? now + kSendAfterMs : 0;
    out = joined;
    return true;
}

void watch(Pending& p, const std::string& line) {
    if (!p.text.empty() && line != p.text) p = Pending{};
}

bool due(const Pending& p, const std::string& line, uint64_t now) {
    return p.armed && !p.text.empty() && line == p.text && now >= p.sendAt;
}

int secondsLeft(const Pending& p, uint64_t now) {
    if (!p.armed || now >= p.sendAt) return 0;
    return int((p.sendAt - now + 999) / 1000);
}

Problem problemOfCode(uint32_t hr) {
    switch (hr) {
    case 0:
        return Problem::None;
    case 0x80045509u:  // SPERR_SPEECH_PRIVACY_POLICY_NOT_ACCEPTED: «Online speech recognition» off
        return Problem::Privacy;
    case 0x80070005u:  // E_ACCESSDENIED: Windows keeps desktop programs from the microphone
    case 0x8004503Au:  // SPERR_NOT_FOUND: no audio input
        return Problem::Microphone;
    case 0x80040154u:  // REGDB_E_CLASSNOTREG: no recogniser here
        return Problem::NoSpeech;
    default:
        return Problem::Other;
    }
}

Problem problemOfStatus(int status) {
    switch (status) {
    case 0:  // Success
    case 4:  // AudioQualityFailure: too quiet or noisy - the next one may do
    case 5:  // UserCanceled: our own stop
    case 7:  // TimeoutExceeded: silence
    case 8:  // PauseLimitExceeded
        return Problem::None;
    case 1:  // TopicLanguageNotSupported
    case 2:  // GrammarLanguageMismatch
        return Problem::Language;
    case 9:  // NetworkFailure
        return Problem::Network;
    case 10:  // MicrophoneUnavailable
        return Problem::Microphone;
    default:  // GrammarCompilationFailure, Unknown, a newer one
        return Problem::Other;
    }
}

std::string chooseLanguage(const std::string& asked, const std::vector<std::string>& offered, bool& missing) {
    missing = false;
    if (asked.empty()) return {};
    const std::string want = lower(asked);
    for (const std::string& o : offered)
        if (lower(o) == want) return o;
    for (const std::string& o : offered)
        if (primary(lower(o)) == primary(want)) return o;
    missing = true;
    return {};
}

bool noSpeechLanguage(const std::vector<std::string>& offered, const std::string& own) {
    return offered.empty() && own.empty();
}

}  // namespace uagfx::voiceline
