#pragma once
#include <string_view>

// 3.0.24-beta.157 (the owner 6.12, entering malangdo's house mal_in02: «ResourceError : Can't find file
// 유저인터페이스\map\mal_in02.bmp» over the game): uaRO.exe's box for a file its resource manager could not load
// (CRes's 0x512B30 by the resources' vtables, from Get 0x5131F0) - asked at each map's start for its minimap's picture,
// which 131 of the client's 924 maps lack (mal_in01/02 first reached since the ship's fix, 3.0.24-beta.154). The game
// takes a blank picture in its place either way (its texture manager 0x40C590 keeps a 1 x 1 one) and our minimap draws
// its «Схема» there (3.0.24-beta.145): that box is not shown (win/missing_file_box); every other file's is.
namespace uagfx::missingfiles {

// a minimap's picture - [data\texture\]유저인터페이스\map\<name>.bmp (cp949), any case, either slash
bool quiet(std::string_view name);

}  // namespace uagfx::missingfiles
