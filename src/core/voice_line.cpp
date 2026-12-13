#include "core/voice_line.hpp"

#include "core/chat_line.hpp"

namespace uagfx::voiceline {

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

void hold(Pending& p, uint64_t now) {
    if (p.armed) p.sendAt = now + kHoldMs;
}

void rearm(Pending& p, uint64_t now) {
    if (p.armed) p.sendAt = now + kSendAfterMs;
}

void micOff(Pending& p, uint64_t now, bool keep) {
    if (keep) rearm(p, now);
    else p.armed = false;
}

Problem problemOf(const std::string& word) {
    if (word == "model") return Problem::Model;
    if (word == "mic") return Problem::Microphone;
    return Problem::Other;
}

std::string languageCode(const std::string& setting) {
    const std::string two = setting.substr(0, setting.find('-'));
    if (two == "uk" || two == "ru" || two == "en") return two;
    return "auto";
}

}  // namespace uagfx::voiceline
