#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace uagfx::askcard {

// 3.0.11-beta.150 (the owner: «сделай все без остановки, в инлайн режиме» - task 2 of the remaining windows): the
// game's small windows as one card in style A at the screen's middle - a trade's, a party's, a guild's or a friend's
// request (UI windows 0x20, 0x23, 0x46, 0x6D) with accept and decline, an NPC's number or text to type (0x38, 0x64)
// with the game's own field shown as it has it and its OK. The parts that need no Windows (win/ask_card,
// win/msg_box).
// 3.0.11-beta.151: the game's messages too (UIWindowMgr::ErrorMsg's box - OK, Yes and No, OK and Cancel - and its
// wait with no button: «Unregistered ID ...», «Please wait...»)
// 3.0.11-beta.155: the game's «how many» window (UI window 0xF) - a number with OK and cancel and quick choices
// 3.0.27-beta.4: another guild's alliance asked for (UI window 0x48) - answered by our own 0x0172
enum class Kind : uint8_t {
    Trade, Party, Guild, Friend, Number, Text, Message, Question, Choice, Wait, Count, Alliance
};
bool request(Kind k);  // accept and decline
bool input(Kind k);    // an NPC's number or words (or a count) with the game's field and its OK
enum class Button : uint8_t { Accept, Decline, Ok, Yes, No, Cancel };
std::vector<Button> buttons(Kind k);
bool refuses(Button b);  // decline, no, cancel - what Esc and the controller's B press
int gameButton(Button b);  // the game's window's own: 0x76 accept and OK, 0x77 decline and cancel, 0x79 yes, 0x7a no

// 3.0.29-beta.59: the keys of the game's message box (its Enter and its Esc were the wrong way round from
// 3.0.11-beta.151 on: «Ні Esc» of «quit?» closed the game). Enter presses the button lit gold - at first the one the
// game's own Enter would (its answer + 0x58: yes, or no where the game is careful), then the one the arrows move to;
// Esc always refuses. The places are buttons()' own.
size_t enterButton(Kind k, int gameAnswer);  // the first one when the game's answer is none of the card's
size_t refusing(Kind k);                     // the one that refuses, else the only one
const char* keyOn(Kind k, size_t i, size_t chosen);  // «Enter», «Esc» or ""

// 3.0.11-beta.170 (R-KD2UQQ): the game's box's words after an ErrorMsg call - a new box the call's words; a call while
// one is up adds its line only when it asks for that (the game answers it at once), else the words stay
std::string boxWords(const std::string& now, const std::string& words, bool boxUp, bool adds);
// 3.0.29-beta.70 (R-QHN995): ... and a line the box has already is not added once more: a login left without an answer
// asks for the same one each turn while the box is up. Nor is any past this many bytes of words
bool boxHas(const std::string& now, const std::string& words);
constexpr size_t kMostBoxWords = 3000;

// 3.0.11-beta.155: a count's quick choices - one, half, all of its most (half at least one); 3.0.24-beta.22 (the
// spec's «Скільки штук»: «кнопки 1 / 10 / половина / усе»): one, ten, half, all
enum class Quick : uint8_t { One, Ten, Half, All };
int quickValue(Quick q, int most);
// 3.0.29-beta.56: those worth offering for that many - no «10» of ten and fewer, no half of three; 0 not known: all
std::vector<Quick> quicks(int most);
// 3.0.18-beta.190 (the tester: «жму ентер не кидає на склад, а мишкою на Готово - все перекине»): what a count's
// field takes when Enter is pressed - the most when it is empty (as «Готово» does: the field is emptied as the card
// shows, 3.0.15-beta.7), "" to leave it as it is (the player's digits)
std::string onEnter(const std::string& field, int most);

}  // namespace uagfx::askcard
