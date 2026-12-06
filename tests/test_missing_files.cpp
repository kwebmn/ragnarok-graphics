#include "core/missing_files.hpp"

#include <string>

#include "test.hpp"

using namespace uagfx;

namespace {

const std::string kUi = "\xC0\xAF\xC0\xFA\xC0\xCE\xC5\xCD\xC6\xE4\xC0\xCC\xBD\xBA";  // 유저인터페이스

}  // namespace

// 3.0.24-beta.157 (the owner 6.12, entering malangdo's house: «ResourceError : Can't find file
// 유저인터페이스\map\mal_in02.bmp»): the game's box for a minimap's missing picture not shown
TEST(missing_files_a_minimaps_picture_unshown) {
    CHECK(missingfiles::quiet(kUi + "\\map\\mal_in02.bmp"));
    CHECK(missingfiles::quiet("data\\texture\\" + kUi + "\\map\\mal_in02.bmp"));
    CHECK(missingfiles::quiet(kUi + "/MAP/Mal_In02.BMP"));
}

// every other file's box as the game shows it
TEST(missing_files_other_files_boxed_as_the_game_does) {
    CHECK(!missingfiles::quiet(""));
    CHECK(!missingfiles::quiet(kUi + "\\mal_in02.bmp"));        // not the minimaps' folder
    CHECK(!missingfiles::quiet(kUi + "\\map\\mal_in02.spr"));   // not a picture
    CHECK(!missingfiles::quiet(kUi + "\\map\\.bmp"));           // no name
    CHECK(!missingfiles::quiet(kUi + "\\map\\x\\mal_in02.bmp"));  // a folder deeper
    CHECK(!missingfiles::quiet("malangdo\\mal_01.bmp"));        // a map's texture
    CHECK(!missingfiles::quiet("sprite\\map\\mal_in02.bmp"));   // another folder named map
}
