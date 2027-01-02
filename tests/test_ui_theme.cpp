#include <array>
#include <cmath>
#include <set>
#include <string>

#include "core/ui_theme.hpp"
#include "core/ui_theme_css.hpp"
#include "test.hpp"

using namespace uagfx;

namespace {
float lum(uint32_t c) {
    return (0.2126f * float((c >> 16) & 0xFF) + 0.7152f * float((c >> 8) & 0xFF) + 0.0722f * float(c & 0xFF)) / 255;
}
}  // namespace

// 3.0.18-beta.13 (the concept's themes; the plan 2026-11-09-uaui-migration, stage 6): the parts'
// colours and corners by the theme chosen
TEST(ui_theme_standard_keeps_everything) {
    const uitheme::Theme t = uitheme::named("standard");
    CHECK(uitheme::colour(t, 0x10141C) == 0x10141Cu && uitheme::colour(t, 0x5BD36C) == 0x5BD36Cu);
    CHECK(t.radius == 1.0f && t.edge == 1.0f);
}

// 3.0.24-beta.19 (the design 2026-11-27-item-windows-redesign, the themes): dark and light
// for every window, a tone per group, the accent's colour
TEST(ui_theme_light_turns_grounds_light_and_words_dark) {
    uitheme::Look look;
    look.tone = uitheme::Tone::Light;
    const uitheme::Theme t = uitheme::themeFor(look, uitheme::Group::Items);
    CHECK(lum(uitheme::colour(t, 0x10141C)) > 0.90f);  // the windows' ground
    CHECK(lum(uitheme::colour(t, 0xEEF2F8)) < 0.15f);  // the words
    CHECK(lum(uitheme::colour(t, 0x9AA3B5)) < 0.55f);  // the quiet words stay quieter than the words' ground
    CHECK(lum(uitheme::colour(t, 0x9AA3B5)) > lum(uitheme::colour(t, 0xEEF2F8)));
    // the spec's light: the ground #f6f8fc, the cells white, the words #181c26
    CHECK(uitheme::colour(t, 0x10141C) == 0xF6F8FCu && uitheme::colour(t, 0x1B1D24) == 0xFFFFFFu);
    CHECK(uitheme::colour(t, 0xEEF2F8) == 0x181C26u && uitheme::colour(t, 0xFFFFFF) == 0x181C26u);
    // a colour that means something (HP's green) stays that colour, dark enough to read on the light ground
    const uint32_t g = uitheme::colour(t, 0x5FD08A);
    CHECK(((g >> 8) & 0xFF) > ((g >> 16) & 0xFF) && ((g >> 8) & 0xFF) > (g & 0xFF));
    CHECK(lum(g) < 0.5f);
    CHECK(uitheme::colour(t, 0xC0392B) == 0xC0392Bu);  // dark enough already: as it is
}

TEST(ui_theme_accent_follows_the_tone_or_the_choice) {
    uitheme::Look look;
    CHECK(uitheme::colour(uitheme::themeFor(look, uitheme::Group::Hud), 0xE6CB8A) == 0xE6CB8Au);  // dark: gold
    CHECK(uitheme::colour(uitheme::themeFor(look, uitheme::Group::Hud), 0xC9A55B) == 0xC9A55Bu);
    look.tone = uitheme::Tone::Light;
    const uint32_t blue = uitheme::colour(uitheme::themeFor(look, uitheme::Group::Hud), 0xE6CB8A);
    CHECK(blue == 0x2F5FD0u);  // light: blue
    look.tone = uitheme::Tone::Dark;
    look.accent = 0x2E8B57;
    CHECK(uitheme::colour(uitheme::themeFor(look, uitheme::Group::Hud), 0xE6CB8A) == 0x2E8B57u);  // own: green
    const uint32_t g = uitheme::colour(uitheme::themeFor(look, uitheme::Group::Hud), 0xC9A55B);
    CHECK(((g >> 8) & 0xFF) > ((g >> 16) & 0xFF) && ((g >> 8) & 0xFF) > (g & 0xFF));  // a darker gold: a darker green
    CHECK(lum(g) < lum(0x2E8B57));
    CHECK(uitheme::colour(uitheme::themeFor(look, uitheme::Group::Hud), 0xF0A050) == 0xF0A050u);  // orange: not gold
}

TEST(ui_theme_groups_follow_or_override_the_tone) {
    uitheme::Look look;
    look.tone = uitheme::Tone::Light;
    look.groups[int(uitheme::Group::Hud)] = uitheme::GroupTone::Dark;
    CHECK(uitheme::themeFor(look, uitheme::Group::Hud).greys == uitheme::Greys::Keep);
    CHECK(uitheme::themeFor(look, uitheme::Group::Items).greys == uitheme::Greys::Light);  // .47: the chat original's
    look.tone = uitheme::Tone::Dark;
    look.groups[int(uitheme::Group::Trade)] = uitheme::GroupTone::Light;
    CHECK(uitheme::themeFor(look, uitheme::Group::Trade).greys == uitheme::Greys::Light);
    CHECK(uitheme::themeFor(look, uitheme::Group::Items).greys == uitheme::Greys::Keep);
}

TEST(ui_theme_each_window_has_its_group) {
    using uitheme::Group;
    CHECK(uitheme::groupOf("charblock") == Group::Hud && uitheme::groupOf("hotbar") == Group::Hud);
    CHECK(uitheme::groupOf("minimap") == Group::Hud && uitheme::groupOf("mob hp") == Group::Hud);
    CHECK(uitheme::groupOf("chat") == Group::Chat && uitheme::groupOf("emotes") == Group::Chat);
    CHECK(uitheme::groupOf("items") == Group::Items && uitheme::groupOf("storage") == Group::Items);
    CHECK(uitheme::groupOf("cart") == Group::Items && uitheme::groupOf("equip") == Group::Items);
    CHECK(uitheme::groupOf("shop") == Group::Trade && uitheme::groupOf("vend shop") == Group::Trade);
    CHECK(uitheme::groupOf("trade") == Group::Trade && uitheme::groupOf("my shop") == Group::Trade);
    CHECK(uitheme::groupOf("skills") == Group::Windows && uitheme::groupOf("npc") == Group::Windows);
    CHECK(uitheme::groupOf("options") == Group::Settings);
    CHECK(uitheme::groupOf("party") == Group::Hud && uitheme::groupOf("whisper") == Group::Chat);
    CHECK(uitheme::groupOf("no such window") == Group::Windows);
    CHECK(std::string(uitheme::groupWord(Group::Hud)) == "hud");
    CHECK(std::string(uitheme::groupWord(Group::Trade)) == "trade");
}

TEST(ui_theme_accent_words_and_own_colour) {
    CHECK(uitheme::accentOf("auto", "") == 0u && uitheme::accentOf("gold", "") == 0xE6CB8Au);
    CHECK(uitheme::accentOf("blue", "") == 0x2F5FD0u && uitheme::accentOf("green", "") == 0x2E8B57u);
    CHECK(uitheme::accentOf("red", "") == 0xC0392Bu && uitheme::accentOf("own", "#C86BFF") == 0xC86BFFu);
    CHECK(uitheme::accentOf("own", "#c86bff") == 0xC86BFFu);
    CHECK(uitheme::accentOf("own", "zzz") == 0u && uitheme::accentOf("own", "#12345") == 0u);
    CHECK(uitheme::accentOf("own", "") == 0u && uitheme::accentOf("purple", "") == 0u);
    CHECK(uitheme::accentOf("own", "#12345G") == 0u);
}

TEST(ui_theme_old_names_are_dark) {
    for (const char* n : {"standard", "classic", "contrast", "dark", "unknown"}) {
        const uitheme::Theme t = uitheme::named(n);
        CHECK(t.greys == uitheme::Greys::Keep && t.accent == 0u && t.radius == 1.0f && t.edge == 1.0f);
    }
    CHECK(uitheme::named("light").greys == uitheme::Greys::Light);
}

TEST(ui_theme_palette_and_the_link) {
    CHECK(uitheme::paletteColour(0, 0) != uitheme::paletteColour(2, 0));
    CHECK(lum(uitheme::paletteColour(2, 4)) > lum(uitheme::paletteColour(0, 4)));
    const uint32_t red = uitheme::paletteColour(1, 0);  // the first column: red
    CHECK(((red >> 16) & 0xFF) > ((red >> 8) & 0xFF) && ((red >> 16) & 0xFF) > (red & 0xFF));
    CHECK(uitheme::paletteColour(1, 0) != uitheme::paletteColour(1, 9));
    CHECK(uitheme::themedLink("<link href=\"uaui:theme.rcss\"/>", uitheme::Group::Trade) ==
          "<link href=\"uaui:theme-trade.rcss\"/>");
    CHECK(uitheme::themedLink("<p>no link</p>", uitheme::Group::Hud) == "<p>no link</p>");
}

// the spec: «Текст на кнопке акцента — просто читаемым цветом»: a grey word on the accent's ground turns light or
// dark by that ground
TEST(ui_theme_text_on_the_accent_reads) {
    const std::string css = ".b { background-color: #e6cb8a; color: #10141c; } .c { color: #10141c; }";
    uitheme::Look look;
    CHECK(uitheme::themedCss(uitheme::themeFor(look, uitheme::Group::Items), css) == css);  // dark, gold: as it was
    look.accent = 0x2E8B57;  // a dark green: the word light
    const std::string green = uitheme::themedCss(uitheme::themeFor(look, uitheme::Group::Items), css);
    CHECK(green.find(".b { background-color: #2e8b57; color: #ffffff; }") != std::string::npos);
    CHECK(green.find(".c { color: #10141c; }") != std::string::npos);  // not on the accent: as it was
    look.tone = uitheme::Tone::Light;
    look.accent = 0xF3D27A;  // a light gold on the light theme: the word dark
    const std::string pale = uitheme::themedCss(uitheme::themeFor(look, uitheme::Group::Items), css);
    CHECK(pale.find(".b { background-color: #f3d27a; color: #181c26; }") != std::string::npos);
}

TEST(ui_theme_reads_a_palette_over_the_theme) {
    uitheme::Theme t = uitheme::named("standard");
    std::string bad;
    uitheme::read("# my colours\n#10141C = #202020\nradius = 0.5\nedge = 2\nnonsense\n", t, bad);
    CHECK(uitheme::colour(t, 0x10141C) == 0x202020u);
    CHECK(t.radius == 0.5f && t.edge == 2.0f);
    CHECK_EQ(bad, std::string("nonsense"));
}

// 3.0.18-beta.54 (the owner: «делай все»; the themes in uaUI's markup): a style sheet's colours through the theme,
// their alpha kept; its corners by the theme's radius, its edges by its edge
TEST(ui_theme_rewrites_a_style_sheet) {
    const std::string css = ".a { background-color: #10141ccc; color: #5bd36c; border: 1dp #ffffff17; "
                            "border-radius: 10dp; }";
    CHECK(uitheme::themedCss(uitheme::named("standard"), css) == css);
    const std::string light = uitheme::themedCss(uitheme::named("light"), css);
    // the ground light; 3.0.24-beta.33: a third as see-through (0.8 -> 0.933)
    CHECK(light.find("#10141ccc") == std::string::npos && light.find("#f6f8fcee") != std::string::npos);
    CHECK(light.find("#181c2617") != std::string::npos);  // the white line: a dark line
    CHECK(light.find("border-radius: 10dp") != std::string::npos);
    uitheme::Theme t = uitheme::named("light");
    std::string bad;
    uitheme::read("radius = 0.3\nedge = 1.6\n", t, bad);
    const std::string shaped = uitheme::themedCss(t, css);
    CHECK(shaped.find("border-radius: 3dp") != std::string::npos);  // 10 x 0.3
    CHECK(shaped.find("border: 1.6dp") != std::string::npos);
}

// 3.0.29-beta.87 (the owner 15.12: no see-through windows): a tip lies over a window's or a panel's own words - they
// showed through it, the mercenary's kind between the letters of «Job 33»
TEST(ui_theme_a_tip_lets_nothing_through) {
    const std::string css = uitheme::builtInCss();
    const std::string key = "background-color: #";
    std::set<std::string> tips;
    for (size_t from = 0, open = css.find('{'); open != std::string::npos; open = css.find('{', from)) {
        const size_t close = css.find('}', open);
        std::string name = css.substr(from, open - from);
        if (const size_t note = name.rfind("*/"); note != std::string::npos) name.erase(0, note + 2);
        name.erase(0, name.find_first_not_of(" \n"));
        name.erase(name.find_last_not_of(" \n") + 1);
        const std::string rule = css.substr(open, close - open);
        from = close + 1;
        const bool tip = name == ".ht .glass" || (name.size() > 4 && name.substr(name.size() - 4) == ".tip");
        const size_t at = rule.find(key);
        if (!tip || at == std::string::npos) continue;
        tips.insert(name);
        const size_t colour = at + key.size();
        CHECK_EQ(name + std::to_string(rule.find_first_not_of("0123456789abcdefABCDEF", colour) - colour), name + "6");
    }
    CHECK(tips.size() >= 6 && tips.count(".ht .glass") && tips.count(".igl .tip") && tips.count(".trl .tip"));
}

// 3.0.24-beta.19 (task 3): each group's style sheet a file of its own - the name the markup's link gets is the one
// uaUI's files answer
TEST(ui_theme_style_file_names_round_trip) {
    for (int i = 0; i < uitheme::kGroups; ++i) {
        const uitheme::Group g = uitheme::Group(i);
        const std::string rml = uitheme::themedLink("<link type=\"text/rcss\" href=\"uaui:theme.rcss\"/>", g);
        const size_t from = rml.find("href=\"") + 6;
        uitheme::Group back = uitheme::Group::Hud;
        CHECK(uitheme::styleGroup(rml.substr(from, rml.find('"', from) - from), back) && back == g);
    }
    uitheme::Group g = uitheme::Group::Hud;
    CHECK(uitheme::styleGroup("uaui:theme.rcss", g) && g == uitheme::Group::Windows);  // a link not rewritten
    CHECK(!uitheme::styleGroup("uaui:window.rml", g) && !uitheme::styleGroup("uaui:theme-nope.rcss", g));
    CHECK(!uitheme::styleGroup("theme.rcss", g));
}

TEST(ui_theme_group_style_differs_by_tone) {
    uitheme::Look look;
    look.tone = uitheme::Tone::Light;
    look.groups[int(uitheme::Group::Hud)] = uitheme::GroupTone::Dark;
    const std::string css = "body { background-color: #10141c; }";
    CHECK(uitheme::themedCss(uitheme::themeFor(look, uitheme::Group::Hud), css) == css);
    CHECK(uitheme::themedCss(uitheme::themeFor(look, uitheme::Group::Windows), css) != css);
    uitheme::Look other = look;
    CHECK(other == look);
    other.accent = 0x2E8B57;
    CHECK(!(other == look));
}

// the colours the windows' code writes (uaUI's own and the live kits') through the group's theme in use
TEST(ui_theme_active_themes_paint_by_group) {
    CHECK(uitheme::paint(0xEEF2F8, uitheme::Group::Items) == 0xEEF2F8u);  // none set: the dark, as drawn
    uitheme::Look look;
    look.groups[int(uitheme::Group::Items)] = uitheme::GroupTone::Light;
    std::array<uitheme::Theme, uitheme::kGroups> themes;
    for (int i = 0; i < uitheme::kGroups; ++i) themes[size_t(i)] = uitheme::themeFor(look, uitheme::Group(i));
    uitheme::setActive(themes);
    CHECK(uitheme::paint(0xEEF2F8, uitheme::Group::Items) == 0x181C26u);
    CHECK(uitheme::paint(0xEEF2F8, uitheme::Group::Hud) == 0xEEF2F8u);
    CHECK(uitheme::active(uitheme::Group::Items).greys == uitheme::Greys::Light);
    uitheme::setActive({});  // as it was for the other tests
    CHECK(uitheme::paint(0xEEF2F8, uitheme::Group::Items) == 0xEEF2F8u);
}

// the final review: a faint gold ground (a chosen row's tint, #e6cb8a1f) is the window's, not the accent's - its grey
// words stay the window's words (the light theme's ink), only a solid one's turn light or dark by the accent
TEST(ui_theme_a_faint_accent_ground_keeps_its_words) {
    const std::string css = ".s { background-color: #e6cb8a1f; color: #eef2f8; } "
                            ".b { background-color: #e6cb8aff; color: #10141c; }";
    uitheme::Look look;
    look.tone = uitheme::Tone::Light;
    const std::string out = uitheme::themedCss(uitheme::themeFor(look, uitheme::Group::Items), css);
    CHECK(out.find(".s { background-color: #2f5fd01f; color: #181c26; }") != std::string::npos);
    CHECK(out.find(".b { background-color: #2f5fd0ff; color: #ffffff; }") != std::string::npos);
}

// 3.0.24-beta.30 (the deferred minors of part 1): the windows' drop shadows dark in the light theme too - a colour
// inside ua-shadow(...) is not turned over (its black would come out white); a plain translucent black still is
TEST(ui_theme_shadows_stay_dark_in_light) {
    uitheme::Look look;
    look.tone = uitheme::Tone::Light;
    const std::string out = uitheme::themedCss(uitheme::themeFor(look, uitheme::Group::Windows),
                                               ".a { decorator: ua-shadow(16dp #00000059); }"
                                               " .f { background-color: #00000059; }");
    CHECK(out.find("ua-shadow(16dp #00000059)") != std::string::npos);
    CHECK(out.find(".f { background-color: #00000059; }") == std::string::npos);
}

// ... and the grey words on a solid red or green button readable in it (as on the accent's): light on the ground as
// the theme draws it (a light colour darkened to read); a faint one is a tint - the greys' rule
TEST(ui_theme_words_on_red_and_green_buttons_stay_readable) {
    uitheme::Look look;
    look.tone = uitheme::Tone::Light;
    const uitheme::Theme light = uitheme::themeFor(look, uitheme::Group::Windows);
    const std::string out = uitheme::themedCss(light, ".r { background-color: #b03a2e; color: #eef2f8; }"
                                                      " .g { background-color: #9be29bff; color: #eef2f8; }"
                                                      " .t { background-color: #b03a2e1f; color: #eef2f8; }");
    CHECK(out.find(".r { background-color: #b03a2e; color: #ffffff; }") != std::string::npos);
    CHECK(out.find("color: #ffffff; } .t") != std::string::npos);  // the green's word light too
    CHECK(out.find(".t { background-color: #b03a2e1f; color: #181c26; }") != std::string::npos);
    look.accent = 0xE6CB8A;  // the light theme with the gold chosen: a gold button's words light as well
    const std::string gold = uitheme::themedCss(uitheme::themeFor(look, uitheme::Group::Windows),
                                                ".b { background-color: #e6cb8aff; color: #eef2f8; }");
    CHECK(gold.find("color: #181c26") == std::string::npos);
}

// 3.0.24-beta.33 (R-8BCJAH «белый интерфейс не читабелен»: the chat and the character's block see-through in the
// light theme, the world under them stronger than their words): a ground that turns light lets a third of what it let
// through; its colour's words and the dark theme as they were; the game's colours read darker on the light ground
TEST(ui_theme_light_grounds_less_see_through) {
    uitheme::Look look;
    look.tone = uitheme::Tone::Light;
    // 3.0.24-beta.47: the character block's (the light tone's chat is the original's since - dark, its line white)
    const uitheme::Theme light = uitheme::themeFor(look, uitheme::Group::Hud);
    const uitheme::Theme dark = uitheme::themeFor(uitheme::Look{}, uitheme::Group::Hud);
    CHECK(std::abs(uitheme::groundAlpha(light, 0x10141C, 0.36f) - (1 - 0.64f / 3)) < 0.001f);  // the quiet chat
    CHECK(std::abs(uitheme::groundAlpha(light, 0x10141C, 0.9f) - (1 - 0.1f / 3)) < 0.001f);
    CHECK(uitheme::groundAlpha(light, 0x10141C, 1.0f) == 1.0f && uitheme::groundAlpha(light, 0x10141C, 0) == 0);
    CHECK(uitheme::groundAlpha(dark, 0x10141C, 0.36f) == 0.36f);   // the dark theme's glass as it was
    CHECK(uitheme::groundAlpha(light, 0xE6CB8A, 0.36f) == 0.36f);  // the accent's fill: no ground
    CHECK(uitheme::groundAlpha(light, 0xFFFFFF, 0.09f) == 0.09f);  // a faint edge (white turns to ink): no ground
    // the style sheet's grounds alike: #10141c66 -> the light ground, a third as see-through
    CHECK_EQ(uitheme::themedCss(light, ".a { background-color: #10141c66; }"),
             std::string(".a { background-color: #f6f8fccc; }"));
    // a colour that means something no lighter than 0.38 on the light ground (the chat's yellow, the game's)
    CHECK(lum(uitheme::colour(light, 0xFFFF00)) <= 0.385f);
}

// The laptop's run (3.0.24-beta.35, «Речі» in the light theme): the quiet words (the tabs' #7e889a, the keys' hint)
// came out #828a98 on the light tabs - 2.7:1; in the light theme a grey word no lighter than 0.42
TEST(ui_theme_light_quiet_words_readable) {
    uitheme::Look look;
    look.tone = uitheme::Tone::Light;
    const uitheme::Theme t = uitheme::themeFor(look, uitheme::Group::Items);
    CHECK(lum(uitheme::colour(t, 0x7E889A)) <= 0.425f);
    CHECK(lum(uitheme::colour(t, 0x9AA3B5)) <= 0.425f);
    CHECK(lum(uitheme::colour(t, 0x9AA3B5)) > lum(uitheme::colour(t, 0xEEF2F8)));  // still quieter than the words
    CHECK(lum(uitheme::colour(t, 0x10141C)) > 0.90f);                               // the grounds as they were
    CHECK(lum(uitheme::colour(t, 0x2A3040)) > 0.75f);                               // a dark inset light
}

// 3.0.24-beta.47 (the owner: «в светлой форме чат должен быть похож на чат с оригинала» - «как оригинал целиком»):
// the light tone's chat (its own tone «same») as the original's - its strip dark as the dark tone's, its line white;
// the chat chosen light on its own (theme_chat light) stays light, and the dark tone's chat is as it was
TEST(ui_theme_light_tones_chat_as_the_original) {
    uitheme::Look look;
    look.tone = uitheme::Tone::Light;
    const uitheme::Theme chat = uitheme::themeFor(look, uitheme::Group::Chat);
    CHECK(chat.whiteLine);
    CHECK(uitheme::colour(chat, 0x10141C) == 0x10141Cu);  // the strip's ground as the dark tone's
    CHECK(uitheme::colour(chat, 0xEEF2F8) == 0xEEF2F8u);  // its words light
    CHECK(!uitheme::themeFor(look, uitheme::Group::Items).whiteLine);
    look.groups[size_t(uitheme::Group::Chat)] = uitheme::GroupTone::Light;  // the chat light on its own
    CHECK(!uitheme::themeFor(look, uitheme::Group::Chat).whiteLine);
    CHECK(lum(uitheme::colour(uitheme::themeFor(look, uitheme::Group::Chat), 0x10141C)) > 0.90f);
    uitheme::Look dark;
    CHECK(!uitheme::themeFor(dark, uitheme::Group::Chat).whiteLine);
}

// 3.0.24-beta.55 (the audit 28.11, H8: the light hotbar's empty cells hardly seen over light stones): the cells' own
// near-whites - unseen by the dark look (as white at the same alpha) - in the light look a ground of their own:
// 0xFFFFFE white at 0.6, 0xFFFFFD the ink at 0.25 (a line round them)
TEST(ui_theme_light_cells_have_a_ground_of_their_own) {
    uitheme::Look look;
    const std::string css = ".hb .cell { background-color: #fffffe0d; border: 1rem #fffffd1a; }";
    CHECK(uitheme::themedCss(uitheme::themeFor(look, uitheme::Group::Hud), css) == css);  // dark: as it was
    look.tone = uitheme::Tone::Light;
    const std::string light = uitheme::themedCss(uitheme::themeFor(look, uitheme::Group::Hud), css);
    CHECK(light.find("#ffffff99") != std::string::npos);  // white at 0.6
    CHECK(light.find("#181c2640") != std::string::npos);  // the ink's line at 0.25
    CHECK(light.find("#fffffe") == std::string::npos && light.find("#fffffd") == std::string::npos);
}

// 3.0.25-beta.7 (the seasons page's 26: «зимняя тема окон»): winter's rules - frost on the windows (ua-frost), the soft
// shadow kept beside it; white on the dark grounds, a cold blue on the light; the windows' groups, not the HUD's
TEST(ui_theme_winter_frosts_the_windows) {
    const uitheme::Theme dark = uitheme::named("dark"), light = uitheme::named("light");
    const std::string d = uitheme::winterCss(dark), l = uitheme::winterCss(light);
    CHECK(d.find("ua-frost(") != std::string::npos && d.find(".lw") != std::string::npos);
    CHECK(d.find(".ua-window") != std::string::npos);
    CHECK(d.find("ua-shadow(16dp #00000059), ua-frost(") != std::string::npos);  // the shadow kept
    CHECK(d.find("#dcebff") != std::string::npos && l.find("#dcebff") == std::string::npos);
    CHECK(d != l);
    CHECK(uitheme::frosted(uitheme::Group::Windows) && uitheme::frosted(uitheme::Group::Items));
    CHECK(uitheme::frosted(uitheme::Group::Trade) && uitheme::frosted(uitheme::Group::Settings));
    CHECK(!uitheme::frosted(uitheme::Group::Hud) && !uitheme::frosted(uitheme::Group::Chat));
    uitheme::Look a, b;
    b.winter = true;
    CHECK(a != b);  // the themes made again when winter comes
}

// 3.0.29-beta.44 (the audit, task 19): a style's colours and numbers found by hand, not by a regular expression - what
// is no colour left alone, a number after its property alone made bigger
TEST(ui_theme_a_styles_colours_and_numbers_by_hand) {
    uitheme::Theme t = uitheme::named("light");
    std::string bad;
    uitheme::read("radius = 2\nedge = 3\n", t, bad);
    const auto same = [&](const std::string& css) { return uitheme::themedCss(t, css) == css; };
    CHECK(same("#a_10141c { x: y; }") && same("#1014 { x: #1; }") && same(".a { x: #10141c7; }"));  // 7 figures: none
    CHECK(same(".a { x: #10141c_; y: #10141cz; z: #10141ccc0; w: #; }") && same("#"));
    CHECK(uitheme::themedCss(t, ".a { color: #10141c-; }") == ".a { color: #f6f8fc-; }");  // a word's end
    CHECK(uitheme::themedCss(t, ".a{border:1dp;border-width:\n 2.5dp;border-radius:4dp 5dp;border-width:thin;}") ==
          ".a{border:3dp;border-width:\n 7.5dp;border-radius:8dp 5dp;border-width:thin;}");
}
