#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/config_choices.hpp"

namespace uagfx::dmgnum {

// 3.0.27-beta.12 (RO Classic+ idea 15; the owner 16.12 «идеи хорошие, можно сделать все»): the damage numbers' own
// ways - always the game's own digits, each way a switch of its own, the game's by default. uaRO.exe shows a number
// over an actor by FUN_00557EB0 (thiscall actor, ?, value, ARGB, kind): the value clamped to 0..999999, one effect
// object (0x170 bytes, class 0x69FD90) a digit, the ones first, each set up by its message 0x40 (its frame of
// 이팩트\숫자.act's only action, +0x28, kept to 0..9) and moved by its per-frame FUN_006510B0.

// [interface] short_numbers: from kShortFrom on, thousands and a K - 12345 as 12K, 123456 as 123K, 1234567 as 1234K
// (the game itself shows 999999 for anything larger); kMostShown thousands at most - six of the game's places
constexpr int64_t kShortFrom = 10000;
constexpr uint32_t kMostShown = 99999;
struct Short {
    uint32_t shown = 0;
    bool letter = false;
};
Short shorten(int64_t value);
// What the game is given: with the letter, a digit more - its ones' place, the rightmost and the first the game makes,
// becomes the K (its frame set to kLetterMotion after the game made it)
uint32_t gameValue(const Short& s);
// How many digits the game makes of a value (FUN_00557EB0: clamped to 0..999999, 1 to 6)
int digitCount(int64_t value);

// The K: 숫자.spr's frame and 숫자.act's motion kLetterMotion after the digits' 0-9, added as the game reads the files
// (win/updates_hook) - drawn in the digits' own style: their outline and their fill colours by row (frame 4's), a
// 10 x 13 frame as theirs. Empty: not the file uaRO has (SP 2.1 of ten palette frames; AC 2.x, its first action of
// ten motions) - left as it is, numbers in full.
constexpr int kLetterMotion = 10;
// Which of them a path the game reads is (data\sprite\이팩트\숫자.spr, .act; any case, either slash)
enum class DigitsFile : uint8_t { None, Sprite, Act };
DigitsFile digitsFileOf(const char* path);
std::vector<uint8_t> spriteWithLetter(const uint8_t* data, size_t size);
std::vector<uint8_t> actWithLetter(const uint8_t* data, size_t size);

// The game's number kinds (FUN_00557EB0's last argument, the object's +0x160): kHit and kOther fly to the side at 0.8
// a frame's third, kTaken at 0.5 (all in an arc that falls and bounces, FUN_006510B0's cases 5 and 7); kCritical
// rises straight and grows over its star (case 9) - left as the game's
constexpr int kOther = 0x0E, kTaken = 0x10, kHit = 0x15, kCritical = 0x16;
bool moves(int kind);

// [interface] number_motion = scatter: a number's way on the ground's plane, set into its digits as the game made them
// (+0x118, +0x120 - the game picks its own by the actor's facing only while they are 0): the golden angle on from the
// last number's, at the kind's own speed; x never 0
struct Way {
    float x = 0, z = 0;
};
Way scatterWay(uint32_t number, int kind);

// [interface] number_motion = up or side: the height (the game's y, smaller up) at `frames` (the game's: 24 a second)
// from its start y0 (+0x148): up kUpRise, slowing, over kRiseFrames, then held while it fades; side the game's way
// to the side and kSideRise up, no fall. Game and scatter: `gameY`, the game's own.
constexpr float kRiseFrames = 48.0f, kUpRise = 36.0f, kSideRise = 10.0f;
constexpr float kStartLift = 8.0f;  // the game's first height above y0 (0x69F82C)
float heightAt(NumberMotion m, float y0, float frames, float gameY);

// [interface] number_opacity: a vertex's alpha at `percent` (0-100)
uint8_t alphaAt(uint8_t alpha, int percent);

}  // namespace uagfx::dmgnum
