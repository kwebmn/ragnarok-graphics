#include "core/chat_line.hpp"

#include <algorithm>

namespace uagfx::chatline {

namespace {

bool tail(unsigned char c) { return (c & 0xC0) == 0x80; }

size_t prevOf(const std::string& s, size_t i) {
    if (i == 0) return 0;
    --i;
    while (i > 0 && tail(static_cast<unsigned char>(s[i]))) --i;
    return i;
}

size_t nextOf(const std::string& s, size_t i) {
    if (i >= s.size()) return s.size();
    ++i;
    while (i < s.size() && tail(static_cast<unsigned char>(s[i]))) ++i;
    return i;
}

bool space(const std::string& s, size_t i) { return s[i] == ' '; }

// The first `most` letters' bytes of `utf8` (never half a letter)
size_t bytesOf(const std::string& utf8, size_t most) {
    size_t at = 0;
    for (size_t n = 0; n < most && at < utf8.size(); ++n) at = nextOf(utf8, at);
    return at;
}

}  // namespace

size_t lettersOf(const std::string& utf8) {
    size_t n = 0;
    for (unsigned char c : utf8)
        if (!tail(c)) ++n;
    return n;
}

size_t LineEdit::letters() const { return lettersOf(text_); }

void LineEdit::keep(bool typing) {
    if (typing && typing_) return;  // the same word's letters: one step
    undo_.push_back(Step{text_, caret_, anchor_});
    if (undo_.size() > 50) undo_.erase(undo_.begin());
    typing_ = typing;
}

void LineEdit::eraseChosen() {
    const size_t a = from(), b = to();
    text_.erase(a, b - a);
    caret_ = anchor_ = a;
}

bool LineEdit::insert(const std::string& utf8) {
    if (utf8.empty()) return false;
    const size_t room = kMost - std::min(kMost, letters() - lettersOf(selected()));
    const std::string put = utf8.substr(0, bytesOf(utf8, room));
    if (put.empty()) return false;
    // a letter typed goes on the word's step (its space ends it); a paste or letters over chosen ones: a step of
    // their own
    const bool single = lettersOf(put) == 1 && !hasSelection();
    keep(single);
    eraseChosen();
    text_.insert(caret_, put);
    caret_ = anchor_ = caret_ + put.size();
    typing_ = single && put != " ";
    return true;
}

bool LineEdit::back() {
    if (hasSelection()) {
        keep(false);
        eraseChosen();
        return true;
    }
    if (caret_ == 0) return false;
    keep(false);
    const size_t at = prevOf(text_, caret_);
    text_.erase(at, caret_ - at);
    caret_ = anchor_ = at;
    return true;
}

bool LineEdit::del() {
    if (hasSelection()) {
        keep(false);
        eraseChosen();
        return true;
    }
    if (caret_ >= text_.size()) return false;
    keep(false);
    text_.erase(caret_, nextOf(text_, caret_) - caret_);
    return true;
}

void LineEdit::moveTo(size_t at, bool shift) {
    caret_ = std::min(at, text_.size());
    if (!shift) anchor_ = caret_;
    typing_ = false;
}

void LineEdit::left(bool shift) {
    if (!shift && hasSelection()) return moveTo(from(), false);
    moveTo(prevOf(text_, caret_), shift);
}

void LineEdit::right(bool shift) {
    if (!shift && hasSelection()) return moveTo(to(), false);
    moveTo(nextOf(text_, caret_), shift);
}

void LineEdit::home(bool shift) { moveTo(0, shift); }
void LineEdit::end(bool shift) { moveTo(text_.size(), shift); }

void LineEdit::wordLeft(bool shift) {
    size_t i = caret_;
    while (i > 0 && space(text_, prevOf(text_, i))) i = prevOf(text_, i);
    while (i > 0 && !space(text_, prevOf(text_, i))) i = prevOf(text_, i);
    moveTo(i, shift);
}

void LineEdit::wordRight(bool shift) {
    size_t i = caret_;
    while (i < text_.size() && !space(text_, i)) i = nextOf(text_, i);
    while (i < text_.size() && space(text_, i)) i = nextOf(text_, i);
    moveTo(i, shift);
}

void LineEdit::selectAll() {
    anchor_ = 0;
    caret_ = text_.size();
    typing_ = false;
}

void LineEdit::place(size_t byte, bool shift) {
    size_t at = std::min(byte, text_.size());
    while (at > 0 && at < text_.size() && tail(static_cast<unsigned char>(text_[at]))) --at;
    moveTo(at, shift);
}

std::string LineEdit::cut() {
    if (!hasSelection()) return "";
    const std::string out = selected();
    keep(false);
    eraseChosen();
    return out;
}

bool LineEdit::undo() {
    if (undo_.empty()) return false;
    const Step s = undo_.back();
    undo_.pop_back();
    text_ = s.text;
    caret_ = std::min(s.caret, text_.size());
    anchor_ = std::min(s.anchor, text_.size());
    typing_ = false;
    return true;
}

void LineEdit::set(const std::string& utf8) {
    keep(false);
    text_ = utf8.substr(0, bytesOf(utf8, kMost));
    caret_ = anchor_ = text_.size();
    typing_ = false;
}

void LineEdit::clear() {
    text_.clear();
    caret_ = anchor_ = 0;
    undo_.clear();
    typing_ = false;
}

std::vector<std::string> piecesByLetters(const std::string& utf8, size_t most) {
    std::vector<std::string> out;
    if (most == 0) return out;
    size_t at = 0;
    while (at < utf8.size()) {
        while (at < utf8.size() && utf8[at] == ' ') ++at;  // no piece starts with a space
        if (at >= utf8.size()) break;
        const std::string rest = utf8.substr(at);
        if (lettersOf(rest) <= most) {
            std::string last = rest;
            while (!last.empty() && last.back() == ' ') last.pop_back();
            out.push_back(last);
            break;
        }
        const size_t limit = at + bytesOf(rest, most);  // the first byte past `most` letters
        size_t cut = utf8.rfind(' ', limit);
        if (cut == std::string::npos || cut <= at) cut = limit;  // one long word: cut where it must
        std::string piece = utf8.substr(at, cut - at);
        while (!piece.empty() && piece.back() == ' ') piece.pop_back();
        out.push_back(piece);
        at = cut;
    }
    return out;
}

size_t messages(const std::string& utf8) { return piecesByLetters(utf8).size(); }

std::string counter(const std::string& utf8) {
    std::string out = std::to_string(lettersOf(utf8)) + " / " + std::to_string(kMessage);
    const size_t n = messages(utf8);
    if (n > 1) out += " \xC2\xB7 " + std::to_string(n);
    return out;
}

}  // namespace uagfx::chatline
