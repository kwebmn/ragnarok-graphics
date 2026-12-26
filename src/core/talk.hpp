#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace uagfx::talk {

// 3.0.27-beta.85 (F204, seen live 26.12: only the last 8 rows of a whisper's window to be read, each half the card
// wide): the talk of a whisper's window or of a chat room. The game's list box keeps it in rows cut by the width of the
// game's own window; our cards show a message a line, its words going on where the card's own width ends.
struct Line {
    std::string text;  // UTF-8
    uint32_t rgb = 0;  // 0xRRGGBB, as the game writes it
    bool operator==(const Line& o) const { return rgb == o.rgb && text == o.text; }
};

constexpr size_t kMostRows = 240;       // the game's list box keeps no more: the first go (its + 0xA0)
constexpr uint32_t kOwnWords = 0x007800;  // one's own words and the server's answers to them (0x5803D0)

// The game (0x4C8EB0) cuts a message into rows of `limit` letters at most: at a space where there is one - it stays at
// the row's end - else at the limit's letter. So a row goes on in the next one when it ends with a space or is full,
// unless that one has another colour or begins with a speaker: «name : », one of `names` (one's own, the partner's, the
// members'); none known - any word of a name's length.
std::vector<Line> joined(const std::vector<Line>& rows, size_t limit, const std::vector<std::string>& names);

// How many of `now`'s lines came since it was `was` - whose first lines, or the first one's first rows, may be gone
size_t added(const std::vector<Line>& was, const std::vector<Line>& now);

// The game's list box read every picture, made into lines again only when it changed
class Reader {
public:
    struct Game {
        std::function<std::string(uint32_t at, uint32_t size)> letters;  // of its memory
        std::function<std::string(const std::string&)> utf8;             // out of its code page
    };
    // `strings` - the box's own, four words each (the second where its letters are, the third how many), `colours` -
    // one a string, 0x00BBGGRR. `names` - who speaks there now; who has spoken before is remembered
    const std::vector<Line>& lines(std::vector<uint32_t> strings, std::vector<uint32_t> colours, size_t limit,
                                   const std::vector<std::string>& names, unsigned codePage, const Game& game);

private:
    std::vector<uint32_t> strings_, colours_;
    std::string first_, last_;  // the letters of the first and the last string: a full box moves them in their places
    std::vector<std::string> names_;
    size_t limit_ = 0;
    unsigned codePage_ = 0;
    std::vector<Line> lines_;
};

}  // namespace uagfx::talk
