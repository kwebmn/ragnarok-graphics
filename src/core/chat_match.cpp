#include "core/chat_match.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace uagfx::chatmatch {
namespace {

using chatpanel::Source;

std::string trimmedLeft(const std::string& s) {
    const size_t at = s.find_first_not_of(' ');
    return at == std::string::npos ? std::string() : s.substr(at);
}

// «( To NAME ) : words» or «( From NAME ) : words»: NAME
std::string headName(const std::string& text) {
    for (const char* head : {"( To ", "( From "}) {
        const std::string h = head;
        if (text.compare(0, h.size(), h) != 0) continue;
        const size_t end = text.find(" ) : ", h.size());
        if (end != std::string::npos) return text.substr(h.size(), end - h.size());
    }
    return "";
}

std::string wordsOf(const chatpanel::Line& l) {
    std::string w;
    for (const chatpanel::Span& sp : l.spans) w += sp.text;
    return w;
}

}  // namespace

size_t letters(const std::string& utf8) {
    size_t n = 0;
    for (const char c : utf8) n += (static_cast<unsigned char>(c) & 0xC0) != 0x80;
    return n;
}

void Matcher::heard(Source source, const std::string& words, const std::string& who, uint64_t ms) {
    saw(ms);
    // an answer no line came for, a long answer's rows: over once another packet comes
    q_.erase(std::remove_if(q_.begin(), q_.end(), [](const Heard& h) { return h.answer; }), q_.end());
    next_.on = false;
    if (trimmedLeft(words).empty()) return;
    Heard h;
    h.source = source;
    h.rest = words;
    h.who = who;
    h.ms = ms;
    q_.push_back(std::move(h));
    while (q_.size() > 64) q_.pop_front();
}

void Matcher::whisperResult(uint64_t ms) {
    saw(ms);
    q_.erase(std::remove_if(q_.begin(), q_.end(), [](const Heard& h) { return h.answer; }), q_.end());
    next_.on = false;
    Heard h;
    h.source = Source::WhisperResult;
    h.ms = ms;
    h.answer = true;
    q_.push_back(std::move(h));
}

void Matcher::saw(uint64_t ms) {
    sawAt_ = std::max(sawAt_, ms);
    sawAny_ = true;
}

bool Matcher::live(uint64_t ms) const { return sawAny_ && (ms <= sawAt_ || ms - sawAt_ <= kLiveMs); }

Source Matcher::match(const std::string& pushed, uint64_t ms, bool& known, std::string& who) {
    known = false;
    while (!q_.empty() && ms > q_.front().ms + kKeepMs) q_.pop_front();
    if (next_.on && ms > next_.ms + 100) next_.on = false;
    const std::string p = trimmedLeft(pushed);
    for (auto it = q_.begin(); it != q_.end(); ++it) {
        if (it->answer) continue;
        const std::string rest = trimmedLeft(it->rest);
        size_t took = 0;
        // whole, or a row of its words in turn (the first row of a cut is long)
        if (!p.empty() && rest.compare(0, p.size(), p) == 0 &&
            (p.size() == rest.size() || p.size() >= kFirstRowAtLeast || it->started)) {
            took = p.size();
        } else if (const size_t h = pushed.find(" : "); h != std::string::npos && !it->started) {
            // after a head: «( From NAME ) : words»
            const std::string tail = pushed.substr(h + 3);
            if (!tail.empty() && rest.compare(0, tail.size(), tail) == 0) took = tail.size();
        }
        if (!took) continue;
        known = true;
        who = it->who;
        const Source source = it->source;
        it->rest = rest.substr(took);
        it->started = true;
        if (trimmedLeft(it->rest).empty()) q_.erase(it);
        next_.on = false;
        return source;
    }
    for (auto it = q_.begin(); it != q_.end(); ++it) {
        if (!it->answer) continue;
        known = true;
        who = headName(pushed);
        const Source source = it->source;
        q_.erase(it);
        next_ = Next{pushed.size() >= kCutAtLeast, source, who, ms};
        return source;
    }
    if (next_.on) {  // a long answer's next row
        known = true;
        who = next_.who;
        next_.on = pushed.size() >= kCutAtLeast;
        next_.ms = ms;
        return next_.source;
    }
    return Source::Other;
}

bool pickupEcho(const std::string& pushed, const std::string& itemName) {
    if (itemName.empty()) return false;
    const std::string head = "You got " + itemName + " (";
    if (pushed.compare(0, head.size(), head) != 0) return false;
    const size_t close = pushed.find(')', head.size());
    if (close == std::string::npos || close == head.size()) return false;
    for (size_t i = head.size(); i < close; ++i)
        if (!std::isdigit(static_cast<unsigned char>(pushed[i]))) return false;
    return true;
}

bool mergeEvent(chatpanel::Line& last, const chatpanel::Line& next) {
    if (!last.event || !next.event || last.kind != chatpanel::Kind::System || next.kind != chatpanel::Kind::System)
        return false;
    if (last.repeat != 1 || next.repeat != 1 || next.ms < last.ms || next.ms - last.ms > kMergeMs) return false;
    const size_t mine = letters(wordsOf(last)), theirs = letters(wordsOf(next));
    if (theirs > kShortLetters || mine + 3 + theirs > kMergedLetters) return false;
    last.spans.push_back(chatpanel::Span{" \xC2\xB7 ", chatpanel::kFaint, false, false});
    for (const chatpanel::Span& sp : next.spans) last.spans.push_back(sp);
    last.ms = next.ms;
    return true;
}

bool screenshotLine(const std::string& text, std::string& file) {
    std::string low = text;
    std::transform(low.begin(), low.end(), low.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    size_t end = std::string::npos;
    for (const char* ext : {".jpg", ".jpeg", ".bmp", ".png"}) {
        const std::string e = ext;
        for (size_t at = low.find(e); at != std::string::npos; at = low.find(e, at + 1)) {
            const size_t after = at + e.size();
            if (after < low.size() && std::isalnum(static_cast<unsigned char>(low[after]))) continue;
            if (end == std::string::npos || after > end) end = after;
        }
    }
    if (end == std::string::npos) return false;
    const size_t sep = text.find_last_of("\\/", end - 1);
    if (sep == std::string::npos || sep + 1 >= end) return false;
    file = text.substr(sep + 1, end - sep - 1);
    return true;
}

bool emptyExp(const std::string& text) {
    const size_t b = text.find("Experience Gained Base:");
    if (b == std::string::npos) return false;
    const size_t j = text.find("Job:", b);
    if (j == std::string::npos) return false;
    const char* base = text.c_str() + b + 23;
    const char* job = text.c_str() + j + 4;
    if (!std::isdigit(static_cast<unsigned char>(*base)) || !std::isdigit(static_cast<unsigned char>(*job)))
        return false;
    return std::strtoull(base, nullptr, 10) == 0 && std::strtoull(job, nullptr, 10) == 0;
}

}  // namespace uagfx::chatmatch
