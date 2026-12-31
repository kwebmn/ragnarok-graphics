#pragma once
#include <algorithm>
#include <cstdint>
#include <string>

namespace uagfx::optionscard {

// 3.0.11-beta.162 (task 8 of the remaining windows: the game's options, Alt+O): the game's options window (UI window
// 0xD, FUN_00473dd0) as a card in style A - the music and the sounds (a switch and a volume of 0-127 each), the
// cursor's snap to a target for the attack, the skills and the things on the ground, the game's windows opaque; each
// row the window's own control (a checkbox: message 6 / 0x93 from it with its new state; a slider: message 8 from it
// by a step). The parts that need no Windows; the words by GDI (win/options_card).
constexpr uint32_t kToggleAt[6] = {0x7C, 0x78, 0x80, 0x84, 0x88, 0x8C};  // the window's checkboxes' pointers
constexpr uint32_t kSliderAt[2] = {0x68, 0x6C};                          // its sliders' (the music's, the sounds')
constexpr int kCheckMsg = 0x93, kStepMsg = 8, kCloseButton = 0x87, kVolumeMost = 127;

struct Values {
    bool on[6] = {false, false, false, false, false, false};  // music, sounds, attack / skill / item snap, opaque
    int volume[2] = {0, 0};                                   // the music's, the sounds' (0-127)
    bool operator==(const Values& o) const {
        return std::equal(on, on + 6, o.on) && std::equal(volume, volume + 2, o.volume);
    }
};
// 3.0.11-beta.200 (the tester: «непрозорі вікна - тогл не працює ... не повертає прозорі»): uaRO.exe only keeps its
// «opaque» (m_isOpaque, the session's + 0x814: the registry's, its checkbox's) - nothing draws by it; the interface's
// windows whole by it, else at «Прозорість вікон»
constexpr uint32_t kOpaqueFlag = 0x771148 + 0x814;
inline int windowOpacity(int configured, bool opaque) { return opaque ? 100 : configured; }

struct Texts {
    std::string title, snapHint;
    std::string toggles[6];
};
// 3.0.24-beta.50 (the audit 28.11, item 11: «Музика» on with its slider at 0 - on and silent): a sound's switch and
// its slider as one - the slider to 0 switches it off, up from 0 on; switched on at 0, the slider goes half way
constexpr int kVolumeOnAgain = kVolumeMost / 2;
struct SoundStep {
    bool toggle = false;  // the switch to be turned over
    int volume = -1;      // the slider to be set to (-1: left)
};
SoundStep afterSlider(bool on, int volume);    // the slider just set to `volume`, the switch `on`
SoundStep afterSwitch(bool nowOn, int volume);  // the switch just turned to `nowOn`, the slider at `volume`

}  // namespace uagfx::optionscard
