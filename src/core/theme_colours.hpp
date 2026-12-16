#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace uagfx::themecolours {

// 3.0.27-beta.14 (RO Classic+ idea 13: «свои цвета темы: больше десятка (фоны, рамки, текст, ячейки, подсказки,
// полоски); сохранить тему и передать файлом»): [interface] own_colours - the theme's colours by their roles, each
// its own ([interface] colour_<role> = #RRGGBB, auto the theme's), over the tone and the accent (core/ui_theme): a
// role is a set of the theme's colours where they stand (white is a hover's ground, an edge or the words by its style
// property). A theme kept in a file of its own (uaro-graphics\ui\themes\*.txt: «ground = #203040» lines, the tone and
// the accent) - saved from Alt+O and taken there, a friend's too.
enum class Role : uint8_t {
    Ground,     // the windows' and the tips' grounds
    Cells,      // the cells' grounds
    Insets,     // the dark insets (the bars' tracks, the fields)
    Highlight,  // the hover's and the chosen's light
    Edges,      // the frames' lines
    Text,       // the words
    Muted,      // the quiet words (hints, numbers aside)
    Hp,         // the HP bars
    Sp,         // the SP bars
    Danger,     // low, dead, failed: the reds
    Good,       // gains, the ready: the greens
    Info,       // the blue words
    Count
};
constexpr size_t kRoles = size_t(Role::Count);
constexpr uint32_t kSet = 0x01000000;  // a colour of the player's (black too); 0: the theme's own
using Own = std::array<uint32_t, kRoles>;

const char* keyOf(Role r);  // "ground", ... ([interface] colour_<key>)
Role roleOfKey(const std::string& key);  // Count: none
// The role the theme's colour `rgb` (0xRRGGBB) plays in the style property (background-color, border-left, color...);
// "": drawn by our own code - only the colours with one role whatever the property. Count: none of ours (the gold
// is the accent's; outlines and shadows stay)
Role roleOf(const std::string& property, uint32_t rgb);
uint32_t sample(Role r);  // the role's main colour as the dark theme draws it (Alt+O's chip of the role): 0xRRGGBB

uint32_t parse(const std::string& hex);  // «#RRGGBB» (the # and spaces optional): rgb | kSet; else 0
std::string hexOf(uint32_t own);         // «#rrggbb»; «auto» for 0

// A theme's file: its tone (dark | light), its accent (auto, gold, ..., own with its colour) and the roles
struct File {
    std::string tone = "dark", accent = "auto", accentColour;
    Own own{};
};
std::string write(const File& f);  // «# uaRO theme» then «tone = …», «accent = …», «ground = #203040» … (CRLF)
// Its lines over `f` (a remark «#»; a line not understood named in `bad`, the rest taken); false when one was not
bool read(const std::string& text, File& f, std::string& bad);
// As uaro-graphics.ini's [interface] keys and their values: own_colours = 1, theme, accent, accent_colour,
// colour_<role> each
std::vector<std::pair<std::string, std::string>> editsOf(const File& f);
std::string fileName(int year, int month, int day, int hour, int minute);  // «theme 2026-12-07 01-05.txt»
bool themeFile(const std::string& name);  // a file's own name in the themes' folder, «.txt» (no folder in it)

}  // namespace uagfx::themecolours
