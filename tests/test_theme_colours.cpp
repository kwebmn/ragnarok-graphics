// 3.0.27-beta.14 (RO Classic+ idea 13: «свои цвета темы: больше десятка (фоны, рамки, текст, ячейки, подсказки,
// полоски); сохранить тему и передать файлом»)
#include <string>

#include "core/config.hpp"
#include "core/live_config.hpp"
#include "core/settings/schema.hpp"
#include "core/theme_colours.hpp"
#include "core/ui_theme.hpp"
#include "test.hpp"

using namespace uagfx;
namespace tc = uagfx::themecolours;
using tc::Role;

// The role a theme's colour plays where it stands: white is a hover's ground, an edge or the words by its property
TEST(theme_colours_roles_by_the_property_and_the_colour) {
    CHECK(tc::roleOf("background-color", 0x10141C) == Role::Ground);
    CHECK(tc::roleOf("background", 0x161B22) == Role::Ground);
    CHECK(tc::roleOf("background-color", 0x1B1D24) == Role::Cells);
    CHECK(tc::roleOf("background-color", 0x000000) == Role::Insets);
    CHECK(tc::roleOf("background-color", 0xFFFFFF) == Role::Highlight);
    CHECK(tc::roleOf("border", 0xFFFFFF) == Role::Edges);
    CHECK(tc::roleOf("border-color", 0xFFFFFF) == Role::Edges);
    CHECK(tc::roleOf("border-bottom", 0xFFFFFF) == Role::Edges);
    CHECK(tc::roleOf("color", 0xFFFFFF) == Role::Text);
    CHECK(tc::roleOf("color", 0xEEF2F8) == Role::Text);
    CHECK(tc::roleOf("color", 0x9AA3B5) == Role::Muted);
    CHECK(tc::roleOf("background-color", 0x5BD36C) == Role::Hp);
    CHECK(tc::roleOf("background-color", 0x4F8BFF) == Role::Sp);
    CHECK(tc::roleOf("border-color", 0xE5534B) == Role::Danger);
    CHECK(tc::roleOf("color", 0x9FE07C) == Role::Good);
    CHECK(tc::roleOf("color", 0x8CB8FF) == Role::Info);
    CHECK(tc::roleOf("font-effect", 0x000000) == Role::Count);  // a letter's outline stays
    CHECK(tc::roleOf("color", 0xE6CB8A) == Role::Count);        // the gold is the accent's
    CHECK(tc::roleOf("color", 0x123456) == Role::Count);
    // drawn by our own code (no property): only the colours with one role whatever the property
    CHECK(tc::roleOf("", 0x10141C) == Role::Ground);
    CHECK(tc::roleOf("", 0xEEF2F8) == Role::Text);
    CHECK(tc::roleOf("", 0xFFFFFF) == Role::Count);
    CHECK(tc::roleOf("", 0x000000) == Role::Count);
    CHECK(std::string(tc::keyOf(Role::Edges)) == "edges");
    CHECK(tc::roleOfKey("muted") == Role::Muted);
    CHECK(tc::roleOfKey("nothing") == Role::Count);
    CHECK(tc::kRoles >= 11);  // «больше десятка», the accent besides
    // each role's own colour as the dark theme draws it (Alt+O's chip): a colour of that very role
    for (size_t i = 0; i < tc::kRoles; ++i) {
        const Role r = Role(i);
        const char* where = r == Role::Edges                                       ? "border"
                            : r == Role::Text || r == Role::Muted || r == Role::Info ? "color"
                                                                                     : "background-color";
        CHECK(tc::roleOf(where, tc::sample(r)) == r);
    }
    CHECK_EQ(tc::sample(Role::Ground), 0x10141Cu);
}

TEST(theme_colours_a_colour_typed_or_the_theme_s) {
    CHECK_EQ(tc::parse("#C86BFF"), 0xC86BFFu | tc::kSet);
    CHECK_EQ(tc::parse(" c86bff "), 0xC86BFFu | tc::kSet);
    CHECK_EQ(tc::parse("#000000"), tc::kSet);  // black is a colour, not «the theme's»
    CHECK_EQ(tc::parse("auto"), 0u);
    CHECK_EQ(tc::parse("#12345"), 0u);
    CHECK_EQ(tc::parse(""), 0u);
    CHECK_EQ(tc::hexOf(0xC86BFF | tc::kSet), std::string("#c86bff"));
    CHECK_EQ(tc::hexOf(0), std::string("auto"));
}

// The theme in a file of its own - what a friend puts into uaro-graphics\ui\themes and takes in Alt+O
TEST(theme_colours_the_file_written_and_read_back) {
    tc::File f;
    f.tone = "light";
    f.accent = "own";
    f.accentColour = "#c86bff";
    f.own[size_t(Role::Ground)] = tc::parse("#202830");
    f.own[size_t(Role::Edges)] = tc::parse("#ff0000");
    const std::string text = tc::write(f);
    CHECK(text.find("ground = #202830") != std::string::npos);
    CHECK(text.find("cells = auto") != std::string::npos);
    tc::File back;
    std::string bad;
    CHECK(tc::read(text, back, bad));
    CHECK_EQ(bad, std::string());
    CHECK_EQ(back.tone, std::string("light"));
    CHECK_EQ(back.accent, std::string("own"));
    CHECK_EQ(back.accentColour, std::string("#c86bff"));
    CHECK(back.own == f.own);
    tc::File odd;  // a line not understood: told, the rest taken
    CHECK(!tc::read("# a friend's theme\r\nground = #101010\r\nsparkles = 3\r\ntone = pink\r\n", odd, bad));
    CHECK_EQ(odd.own[size_t(Role::Ground)], tc::parse("#101010"));
    CHECK_EQ(odd.tone, std::string("dark"));  // not a tone: the dark one
    CHECK(bad.find("sparkles") != std::string::npos);
    tc::File bom;  // Notepad's mark before the first line
    CHECK(tc::read("\xEF\xBB\xBFground = #101010\r\n", bom, bad));
    CHECK_EQ(bom.own[size_t(Role::Ground)], tc::parse("#101010"));
    // as uaro-graphics.ini's edits: the switch on and every key of it
    bool on = false, ground = false, cells = false, tone = false;
    for (const auto& [key, value] : tc::editsOf(f)) {
        on = on || (key == "own_colours" && value == "1");
        ground = ground || (key == "colour_ground" && value == "#202830");
        cells = cells || (key == "colour_cells" && value == "auto");
        tone = tone || (key == "theme" && value == "light");
    }
    CHECK(on && ground && cells && tone);
    CHECK_EQ(tc::fileName(2026, 12, 7, 1, 5), std::string("theme 2026-12-07 01-05.txt"));
    CHECK(tc::themeFile("theme 2026-12-07 01-05.txt"));
    CHECK(tc::themeFile("Мій.TXT"));
    CHECK(!tc::themeFile("..\\uaro-graphics.ini"));
    CHECK(!tc::themeFile("a/b.txt"));
    CHECK(!tc::themeFile("notes.md"));
}

// The theme's style sheet with own colours: each where it stands - the gold and the outlines stay
TEST(theme_colours_in_the_style_sheet) {
    uitheme::Look look;
    look.own[size_t(Role::Ground)] = tc::parse("#203040");
    look.own[size_t(Role::Edges)] = tc::parse("#ff0000");
    look.own[size_t(Role::Text)] = tc::parse("#00ff00");
    const uitheme::Theme t = uitheme::themeFor(look, uitheme::Group::Windows);
    const std::string css = uitheme::themedCss(
        t, ".a { background-color: #10141ccc; border: 1dp #ffffff17; color: #eef2f8; }\n"
           ".b { background-color: #ffffff0f; color: #e6cb8a; font-effect: outline(2px #000000d9); }\n");
    CHECK(css.find("background-color: #203040cc") != std::string::npos);  // its alpha kept
    CHECK(css.find("border: 1dp #ff000017") != std::string::npos);
    CHECK(css.find("color: #00ff00;") != std::string::npos);
    CHECK(css.find("background-color: #ffffff0f") != std::string::npos);  // a hover's white: not an edge
    CHECK(css.find("color: #e6cb8a") != std::string::npos);
    CHECK(css.find("outline(2px #000000d9)") != std::string::npos);
    CHECK_EQ(uitheme::colour(t, 0x10141C), 0x203040u);  // our own drawn parts too
    uitheme::Look plain;
    CHECK(plain != look);  // the style sheets made anew when they change
    CHECK_EQ(uitheme::colour(uitheme::themeFor(plain, uitheme::Group::Windows), 0x10141C), 0x10141Cu);
}

// [interface] own_colours: off by default; the colours only while it is on; the rows in «Тема»
TEST(theme_colours_off_by_default_and_the_look) {
    const Config c = parseConfig("");
    CHECK(!c.ownColours);
    const char* ini = "[interface]\nown_colours = 1\ncolour_ground = #203040\ncolour_text = auto\n";
    const Config on = parseConfig(ini);
    CHECK(on.ownColours);
    CHECK_EQ(lookOf(on).own[size_t(Role::Ground)], tc::parse("#203040"));
    CHECK_EQ(lookOf(on).own[size_t(Role::Text)], 0u);
    const Config off = parseConfig("[interface]\ncolour_ground = #203040\n");
    CHECK_EQ(lookOf(off).own[size_t(Role::Ground)], 0u);  // kept for later, not worn
    CHECK(!classicLook(on).ownColours);
    CHECK(appliesNow("interface.own_colours"));
    CHECK(appliesNow("interface.colour_ground"));
    const LiveUpdate u = liveUpdate(c, on);  // at once, the game running
    CHECK(u.next.ownColours);
    CHECK_EQ(u.next.uiColours[size_t(Role::Ground)], tc::parse("#203040"));
    CHECK(u.waiting.empty());
    CHECK_EQ(parseConfig("[interface]\ncolour_role = edges\n").colourRole, std::string("edges"));
    CHECK_EQ(parseConfig("[interface]\ncolour_role = sparkles\n").colourRole, std::string("ground"));
    CHECK_EQ(parseConfig("[interface]\ntheme_file = auto\n").themeFile, std::string());
    CHECK_EQ(parseConfig("[interface]\ntheme_file = Мій.txt\n").themeFile, std::string("Мій.txt"));
    for (const char* key : {"interface.own_colours", "interface.colour_role", "interface.theme_file"}) {
        const settings::IniSetting* row = settings::findSetting(key);
        CHECK(row && row->page == settings::Page::Interface);
    }
    CHECK_EQ(settings::tokenOf(*settings::findSetting("interface.colour_role"), parseConfig("")),
             std::string("ground"));
}
