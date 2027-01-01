#include "win/talk_rows.hpp"

#include <algorithm>

#include "core/chat_panel.hpp"
#include "core/settings/strings.hpp"
#include "win/code_page.hpp"
#include "win/game_memory.hpp"
#include "win/words.hpp"

namespace uagfx::win {
namespace {

constexpr uint32_t kWords = 0x58, kColours = 0x94, kString = 16, kLetterWide = 8;

// A vector of the game's (its first and its past at `at`), `each` bytes a thing of it
std::vector<uint32_t> vectorAt(uint32_t at, uint32_t each) {
    const uint32_t from = read32(at), past = read32(at + 4);
    if (!from || past <= from || (past - from) / each > 4096) return {};
    std::vector<uint32_t> out((past - from) / each * (each / 4));
    return readGame(from, out.data(), out.size() * 4) ? out : std::vector<uint32_t>{};
}

}  // namespace

const std::vector<talk::Line>& readTalk(talk::Reader& reader, uint32_t box, int width, unsigned codePage,
                                        const std::vector<std::string>& names) {
    const talk::Reader::Game game{[](uint32_t at, uint32_t size) {
                                      std::string letters(size, '\0');
                                      return readGame(at, &letters[0], size) ? letters : std::string();
                                  },
                                  [codePage](const std::string& text) { return utf8Of(widened(text, codePage)); }};
    return reader.lines(box ? vectorAt(box + kWords, kString) : std::vector<uint32_t>{},
                        box ? vectorAt(box + kColours, 4) : std::vector<uint32_t>{},
                        size_t(std::max(0, width)) / kLetterWide, names, codePage, game);
}

std::string talkNewer(int come) {
    chatpanel::Texts t;
    t.newer = "\xE2\x86\x93";
    t.newOne = say(settings::Text::ChatNewOne);
    t.newFew = say(settings::Text::ChatNewFew);
    t.newMany = say(settings::Text::ChatNewMany);
    return chatpanel::newerText(come, t);
}

}  // namespace uagfx::win
