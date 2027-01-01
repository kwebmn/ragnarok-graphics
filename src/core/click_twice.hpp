#pragma once
#include <cstdint>
#include <utility>

namespace uagfx::panel {

// 3.0.29-beta.60: what a press on a picture that answers to one click and to two does. RmlUi tells a double click as
// down, click, down, dblclick, click - its let-go is a click as well. A press the controller's A (or Enter by the
// arrows) makes has the same down and click, and never a double one: it does at once what the mouse's second does, as
// a click without any down.
class ClickTwice {
public:
    enum class Does : uint8_t { Nothing, Once, Twice };

    void down(bool made) { last_ = made ? Last::None : Last::Down; }  // `made`: not the mouse's own
    Does twice() {
        last_ = Last::Twice;
        return Does::Twice;
    }
    Does click() {
        const Last was = std::exchange(last_, Last::None);
        return was == Last::Twice ? Does::Nothing : was == Last::Down ? Does::Once : Does::Twice;
    }

private:
    enum class Last : uint8_t { None, Down, Twice };
    Last last_ = Last::None;
};

}  // namespace uagfx::panel
