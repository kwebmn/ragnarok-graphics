#pragma once
#include <functional>
#include <string>
#include <vector>

#include <RmlUi/Core.h>

#include "core/talk.hpp"

namespace uagfx::uikit {

// 3.0.27-beta.85 (F204: what was said in a whisper's window or a chat room could not be read back - the last 8 or 14
// rows were all there was; the game's own windows scroll): a list that grows at its end -
//   <div class="talk"><ua-log id="talk" class="lines"><div class="line" data-for="l : talk"
//     data-style-color="l.colour">{{l.text}}</div></ua-log>
//   <div class="newer ctl" data-if="talk_newer != ''" data-event-click="talk_end()">{{talk_newer}}</div></div>
// <ua-log> stands at its end and goes on with it; read back (its bar, the wheel: overflow-y: auto) it keeps its place,
// as the game's does. Done at the layout, so in the same frame: nothing to call.
void registerTalkLog();  // <ua-log> known to the markup; once, after Rml::Initialise
// Its end in sight again (the document's «talk»); also when the document is another talk's from now on
void talkToEnd(Rml::ElementDocument& doc);

struct TalkLineView {
    Rml::String text, colour;
};

// What a live window's model says of a talk: «talk» (its lines), «talk_newer» (the pill's words while one reads above,
// empty at the end) and the event «talk_end» (the pill pressed)
class TalkView {
public:
    void bind(Rml::DataModelConstructor& m);
    // The talk now; its colours made for the ground they stand on (core/game_colours); `newer` - the pill's words for
    // so many lines come since one reads above. True: something changed - the model's two to be told («talk»,
    // «talk_newer»). One's own words bring its end back: one has just said them.
    bool frame(Rml::ElementDocument& doc, const std::vector<talk::Line>& lines, uint32_t ground, uint32_t plain,
               const std::function<std::string(int)>& newer);

private:
    std::vector<talk::Line> said_;
    std::vector<TalkLineView> lines_;
    Rml::String newer_;
    int come_ = 0;  // since one reads above
    uint32_t ground_ = 0, plain_ = 0;
};

}  // namespace uagfx::uikit
