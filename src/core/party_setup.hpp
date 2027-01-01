#pragma once
#include <cstdint>
#include <vector>

namespace uagfx::partysetup {

// 3.0.11-beta.158 (task 6 of the remaining windows: the party's settings, Alt+P): the game's «Config Party» window
// (UI window 0x35, FUN_00485650) as a card in style A - three rows of two choices (the experience: each takes or
// shared; the things picked up and their sharing: each takes or shared), each choice its own radio button's
// (message 6 / 0x95 from that button: the game checks the leader), OK and cancel its own buttons. Its document:
// uikit/party_setup_live.
constexpr int kChooseMsg = 0x95;
struct GameRow {
    uint32_t buttons;  // the window's two radio buttons' pointers (choice 0 at +0, 1 at +4)
    uint32_t value;    // the chosen one (0 or 1)
};
constexpr GameRow kRows[3] = {{0x60, 0x68}, {0x6C, 0x74}, {0x78, 0x80}};
// 3.0.24-beta.155 (R-P2WMJ4, 3.0.21 on lhz_fild01: uaRO.exe 0x48587E read at 0x3f7d9fbe a moment after our «a choice
// pressed»): the window's mode (+0x88, set as it is made - 0x484990) tells the rows the game made. kModeSettings (a
// party's settings, made by 0xF5): all three; 5 (a party being made, 0xB4 - its OK asks the name, window 0x35): the
// things' two alone - 0x484A02 jumps past the experience row, and its two pointers (+0x60, +0x64) keep whatever the
// heap held (the constructor 0x484930 clears +0x84 and +0x88 alone). A choice pressed «from» such a pointer has the
// game call it (0x48585B: the sender is that row's)
constexpr uint32_t kMode = 0x88, kModeSettings = 0x46;
bool rowMade(uint32_t mode, int row);  // whether the game made the row's two radio buttons

struct Show {
    int values[3] = {0, 0, 0};
    bool present[3] = {true, true, true};  // a row whose buttons the game made
    bool canChange = true;                 // the leader (or a party being made)
    // 3.0.11-beta.200 (the tester: «судячи з шари луту справді не вносить зміни»): in a party already - the game sends
    // the experience's choice alone (the packet 0x0102), uAthena keeps the things' as the party was made
    bool thingsFixed = false;
    int focus = -1;  // the controller's row
};
bool changeable(const Show& sh, int row);  // 3.0.11-beta.200: a row's choices pressed: the leader's, not the things'
// The rows shown: those the game made - in a party already the experience's alone (.270, the tester: «можливо прибрати
// з налаштувань дійсної паті, і залишити тільки при створенні»)
std::vector<int> rows(const Show& sh);
int stepped(const Show& sh, int by);  // the controller's row, `by` rows on among those; -1 none is shown

}  // namespace uagfx::partysetup
