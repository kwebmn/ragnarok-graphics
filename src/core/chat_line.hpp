#pragma once
#include <cstddef>
#include <string>
#include <vector>

namespace uagfx::chatline {

// 3.0.26-beta.3 (the chat's way B, stage 2): the chat's own input line - its words UTF-8 (any language), a caret and
// the other end of a selection (bytes, always on a letter's start), the edits of a modern field: letters over the
// chosen ones, Backspace, Delete, ← → Home End (Shift chooses), Ctrl+← → by words, Ctrl+A, cut, undo by words. At
// most kMost letters (the game's own field took 70; longer lines go as several messages). No Windows here.
constexpr size_t kMost = 255;
constexpr size_t kMessage = 70;  // the server's line (uAthena CHATBOX_SIZE): a longer one in pieces cut at spaces

class LineEdit {
public:
    const std::string& text() const { return text_; }
    size_t caret() const { return caret_; }
    size_t anchor() const { return anchor_; }
    bool hasSelection() const { return caret_ != anchor_; }
    size_t from() const { return caret_ < anchor_ ? caret_ : anchor_; }
    size_t to() const { return caret_ < anchor_ ? anchor_ : caret_; }
    std::string selected() const { return text_.substr(from(), to() - from()); }
    size_t letters() const;

    bool insert(const std::string& utf8);  // over the chosen ones; cut to the most; false: nothing changed
    bool back();
    bool del();
    void left(bool shift);
    void right(bool shift);
    void home(bool shift);
    void end(bool shift);
    void wordLeft(bool shift);
    void wordRight(bool shift);
    void selectAll();
    void place(size_t byte, bool shift);  // the mouse: the caret on that letter's start
    std::string cut();                     // the chosen words out (an undo step)
    bool undo();
    void set(const std::string& utf8);     // the whole line (a history line), the caret at its end
    void clear();

private:
    struct Step {
        std::string text;
        size_t caret = 0, anchor = 0;
    };
    void keep(bool typing);  // an undo step before an edit (letters of one word: one step)
    void eraseChosen();
    void moveTo(size_t at, bool shift);

    std::string text_;
    size_t caret_ = 0, anchor_ = 0;
    std::vector<Step> undo_;
    bool typing_ = false;
};

// Letters of a line; how many messages it goes as (pieces of kMessage letters cut at spaces); «9 / 70», «90 / 70 · 2»
size_t lettersOf(const std::string& utf8);
std::vector<std::string> piecesByLetters(const std::string& utf8, size_t most = kMessage);
size_t messages(const std::string& utf8);
std::string counter(const std::string& utf8);

}  // namespace uagfx::chatline
