#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/talk.hpp"

namespace uagfx::win {

// 3.0.27-beta.85: the talk of a game's window (a whisper's, a chat room's) as our card says it: `box` its list box
// (class 0x696FD0: its words + 0x58, strings of 16 bytes; their colours + 0x94), `width` the window's (+ 0x1C) - the
// game cuts a message into rows of width / 8 letters. Each frame, on the game's thread
const std::vector<talk::Line>& readTalk(talk::Reader& reader, uint32_t box, int width, unsigned codePage,
                                        const std::vector<std::string>& names);
// The pill over its end while one reads above: «↓», «3 new ↓» - the chat's own words
std::string talkNewer(int come);

}  // namespace uagfx::win
