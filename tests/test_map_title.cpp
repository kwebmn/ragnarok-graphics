// 3.0.29-beta.62 (the owner 31.12 «есть такая фишка в новых клиентах, когда заходишь на карту там по центру вверху
// пишется на какую карту ты зашел и красиво так»): core/map_title - which places are named and when, what stands under
// the name, where its parts are as it opens and goes
#include <cmath>
#include <string>

#include "core/config.hpp"
#include "core/live_config.hpp"
#include "core/map_title.hpp"
#include "core/reference_index.hpp"
#include "test.hpp"

using namespace uagfx;
using maptitle::Kind;
using settings::Lang;

namespace {

const std::map<std::string, std::string>& names() {
    static const std::map<std::string, std::string> all{
        {"prontera", "Prontera City, Capitol of Rune-Midgard"}, {"prt_in", "Inside Prontera"},
        {"prt_fild08", "Prontera Field"}, {"pay_dun00", "Payon Cave"}, {"gl_in01", "Inside Glast Heim"},
        {"aldeg_cas01", "Neuschwanstein, Luina"}, {"pvp_y_1-1", "PVP: Prontera"}, {"comodo", "Comodo, the Beach Town"},
        {"prt_monk", "St. Capitolina Abbey"}, {"mosk_in", "Inside Moscovia"}, {"payon_in02", "Inside Payon"},
        {"ice_dun04", "Ice Cave"}, {"moc_fild19", "Sograt Desert"}};
    return all;
}

refindex::Index index() {
    refindex::Index ix;
    const auto mob = [&](int id, int lv, bool boss, int mode) {
        refindex::Mob& m = ix.mobs[id];
        m.name = "m" + std::to_string(id), m.lv = lv, m.boss = boss;
        m.stats.has = mode >= 0, m.stats.mode = std::max(0, mode);
    };
    mob(1, 1, false, 0);      // a mushroom: never moves
    mob(2, 8, false, 0x81);
    mob(3, 15, false, 0x81);
    mob(4, 71, true, 0xB5);   // a boss
    mob(5, 30, false, -1);    // an older pack: its mode not known
    const auto on = [&](const char* map, std::vector<int> ids) {
        for (const int id : ids) ix.maps[map].mobs.push_back({id, 5, 0});
        ix.maps[map];
    };
    on("pay_dun00", {1, 2, 3, 4});
    on("prt_fild08", {5});
    on("gl_in01", {4, 4, 4});
    on("payon_in02", {2});  // a few chicks in a house's yard
    on("ice_dun04", {}), on("moc_fild19", {});
    on("prt_in", {}), on("prontera", {}), on("prt_monk", {}), on("mosk_in", {});
    on("comodo", {1}), on("aldeg_cas01", {2}), on("pvp_y_1-1", {});
    ix.maps["comodo"].npcs.push_back({});
    ix.maps["comodo"].npcs.back().kind = refindex::NpcKind::Kafra;
    ix.maps["aldeg_cas01"].flags = {"gvg_castle"};
    ix.maps["pvp_y_1-1"].flags = {"pvp"};
    return ix;
}

std::string under(const char* map, const refindex::Index* ix, Lang l = Lang::En) {
    return maptitle::caption(maptitle::of(map, names(), ix), l);
}

maptitle::Sizes screen(float w = 1920, float h = 1080, size_t letters = 13) {
    maptitle::Sizes s;
    s.w = w, s.h = h;
    s.ems.assign(letters, 0.7f);
    s.nameEm = float(letters) * 0.55f, s.captionEm = 15;
    return s;
}

constexpr MapTitleLook kLooks[] = {MapTitleLook::Ribbon, MapTitleLook::Letters, MapTitleLook::Plate};

}  // namespace

TEST(map_title_says_what_the_place_is) {
    const refindex::Index ix = index();
    CHECK_EQ(maptitle::of("prontera", names(), &ix).name, std::string("Prontera City"));  // to its comma
    CHECK_EQ(under("prontera", &ix), std::string("Town"));
    CHECK_EQ(under("comodo", &ix), std::string("Town"));  // a Kafra, and few monsters
    CHECK_EQ(under("pay_dun00", &ix), std::string("Dungeon · monsters of levels 8–15"));  // no mushroom, no boss
    CHECK_EQ(under("pay_dun00", &ix, Lang::Ru), std::string("Подземелье · монстры 8–15 уровня"));
    CHECK_EQ(under("prt_fild08", &ix), std::string("Field · monsters of level 30"));
    CHECK_EQ(under("gl_in01", &ix), std::string("Dungeon · monsters of level 71"));  // nothing but its boss
    CHECK_EQ(under("aldeg_cas01", &ix), std::string("Guild castle"));
    CHECK_EQ(under("pvp_y_1-1", &ix), std::string("PvP arena"));
    CHECK_EQ(under("prt_monk", &ix), std::string());  // under the sky, nobody to fight: the name alone
    CHECK_EQ(under("ice_dun04", &ix), std::string("Dungeon"));  // only a quest's monsters
    CHECK_EQ(under("moc_fild19", &ix), std::string("Field"));
    CHECK(maptitle::of("sec_in02", names(), &ix).name.empty());
    // the reference not there: by the maps' own names
    CHECK_EQ(under("prontera", nullptr), std::string("Town"));
    CHECK_EQ(under("prt_fild08", nullptr), std::string("Field"));
    CHECK_EQ(under("pay_dun00", nullptr), std::string("Dungeon"));
}

TEST(map_title_rooms_have_none) {
    const refindex::Index ix = index();
    for (const char* in : {"prt_in", "mosk_in", "payon_in02"})
        CHECK(maptitle::room(in, &ix) && maptitle::room(in, nullptr));
    for (const char* in : {"prontera", "comodo", "pay_dun00", "gl_in01", "aldeg_cas01", "pvp_y_1-1", "prt_monk"})
        CHECK(!maptitle::room(in, &ix));
}

TEST(map_title_when_it_is_due) {
    maptitle::Watch w;
    CHECK(!w.due(false, false, ""));
    CHECK(!w.due(true, false, "prontera"));  // the map is being loaded
    CHECK(w.due(true, true, "prontera") && w.due(true, true, "prontera"));  // until it is named
    w.named("prontera");
    CHECK(!w.due(true, true, "prontera"));
    CHECK(w.due(true, true, "prt_in"));
    w.passed("prt_in");  // a house: none
    CHECK(!w.due(true, true, "prt_in"));
    CHECK(!w.due(true, true, "prontera"));  // and out of it again: no new place
    CHECK(w.due(true, true, "prt_fild08"));
    w.named("prt_fild08");
    CHECK(w.due(true, true, "prontera"));
    w.named("prontera");
    w.due(false, false, "");  // the login
    CHECK(w.due(true, true, "prontera"));
}

TEST(map_title_comes_stands_and_goes) {
    for (const MapTitleLook look : kLooks) {
        const maptitle::Sizes in = screen();
        CHECK(maptitle::at(look, in, 0).alpha == 0);
        CHECK(maptitle::at(look, in, 0.1f).alpha > 0 && maptitle::at(look, in, 0.1f).alpha < 1);
        CHECK(maptitle::at(look, in, 1).alpha == 1 && maptitle::at(look, in, 3).alpha == 1);
        CHECK(maptitle::at(look, in, 3.9f).alpha < 0.4f);
        CHECK(maptitle::at(look, in, maptitle::kSeconds).alpha == 0);
        // it stands still: nothing is said anew
        const maptitle::Scene a = maptitle::at(look, in, 1.2f), b = maptitle::at(look, in, 2.9f);
        CHECK(a.base == b.base && a.ribbon.x == b.ribbon.x && a.ribbon.w == b.ribbon.w && a.line.w == b.line.w);
        for (size_t i = 0; i < a.letters.size(); ++i)
            CHECK(a.letters[i].x == b.letters[i].x && a.letters[i].alpha == 1);
    }
    CHECK(maptitle::at(MapTitleLook::Off, screen(), 1).alpha == 0);
}

TEST(map_title_opens_and_its_letters_close_up) {
    const maptitle::Sizes in = screen();
    const maptitle::Scene first = maptitle::at(MapTitleLook::Ribbon, in, 0.05f);
    const maptitle::Scene last = maptitle::at(MapTitleLook::Ribbon, in, 2);
    CHECK(first.ribbon.w < 0.75f * last.ribbon.w);
    CHECK(first.letters.front().x < last.letters.front().x && first.letters.back().x > last.letters.back().x);
    maptitle::Sizes still = in;
    still.moves = false;  // [interface] animations off
    CHECK(maptitle::at(MapTitleLook::Ribbon, still, 0.05f).ribbon.w == last.ribbon.w);
    CHECK(maptitle::at(MapTitleLook::Letters, still, 0.05f).letters.front().alpha == 1);
    const maptitle::Scene golden = maptitle::at(MapTitleLook::Letters, in, 0.2f);
    CHECK(golden.letters[6].alpha > golden.letters.front().alpha);  // the middle ones first
}

TEST(map_title_in_the_middle_under_the_panels_within_the_screen) {
    for (const MapTitleLook look : kLooks)
        for (const auto& [w, h] : {std::pair<float, float>{1920, 1080}, {1097, 617}, {800, 600}, {3840, 2160}})
            for (const size_t letters : {size_t(3), size_t(13), size_t(43)})
                for (const float clear : {0.0f, h * 0.13f, h * 0.28f}) {
                    maptitle::Sizes in = screen(w, h, letters);
                    in.clear = clear;
                    const maptitle::Scene s = maptitle::at(look, in, 2);
                    float left = s.ribbon.x, right = s.ribbon.x + s.ribbon.w, top = s.ribbon.y, text = s.ribbon.w;
                    if (look != MapTitleLook::Plate) {
                        const float from = s.letters.front().x, till = s.letters.back().x + 0.7f * s.px;
                        text = till - from;
                        CHECK(std::fabs((from + till) / 2 - w / 2) <= 1);
                        if (look == MapTitleLook::Letters) left = from, right = till, top = s.base - 0.75f * s.px;
                    }
                    CHECK(std::fabs((left + right) / 2 - w / 2) <= 1.5f);
                    CHECK(left >= 0 && right <= w && text <= 0.9f * w);
                    CHECK(top >= clear);
                    CHECK(s.px >= 0.4f * 30 * h / 720 - 0.1f);
                    CHECK(s.caption.y > s.base && s.caption.y + s.caption.h <= h * 0.55f);
                    if (look == MapTitleLook::Ribbon) CHECK(text < 0.63f * s.ribbon.w);  // where it is dark
                    if (look == MapTitleLook::Plate)
                        CHECK(s.words.x > s.signX && s.words.x + in.nameEm * s.px <= right &&
                              s.caption.x + in.captionEm * s.captionPx <= right);
                }
}

TEST(map_title_its_pictures) {
    panel::Picture face;
    face.width = 1, face.height = 40, face.px.assign(40, 0);
    maptitle::paintFace(std::vector<uint8_t>(40, 255), 38, 50, face);
    CHECK(face.px[2] >> 24 == 255 && (face.px[2] & 255) > 190);                 // light at its top
    CHECK((face.px[21] & 255) < 110 && (face.px[21] >> 16 & 255) > 200);        // deep gold below its middle
    CHECK((face.px[39] & 255) > (face.px[21] & 255));                           // light again at its foot
    panel::Picture shade;
    shade.width = shade.height = 30, shade.px.assign(900, 0);
    maptitle::paintShade(std::vector<uint8_t>(100, 255), 10, 10, 10, 2, shade);
    CHECK(shade.px[15 * 30 + 15] >> 24 == 255 && shade.px[15 * 30 + 22] >> 24 > 20 && shade.px[0] >> 24 < 8);
    panel::Picture band;
    band.width = 200, band.height = 1, band.px.assign(200, 0);
    maptitle::paintRibbon(band);
    CHECK(band.px[0] >> 24 < 3 && band.px[199] >> 24 < 3 && band.px[100] >> 24 > 200 && band.px[70] >> 24 > 200);
    for (const Kind k : {Kind::Town, Kind::Field, Kind::Dungeon, Kind::Castle, Kind::Arena, Kind::Other}) {
        panel::Picture badge;
        badge.width = badge.height = 50, badge.px.assign(2500, 0);
        maptitle::paintBadge(k, 1, badge);
        int gold = 0;
        for (int y = 8; y < 42; ++y)
            for (int x = 8; x < 42; ++x) gold += (badge.px[size_t(y * 50 + x)] >> 16 & 255) > 200;
        CHECK(gold > 25);  // its sign is there
        CHECK(badge.px[2 * 50 + 25] >> 24 > 0 && badge.px[0] >> 24 == 0);
    }
    panel::Picture diamond;
    diamond.width = diamond.height = 40, diamond.px.assign(1600, 0);
    maptitle::paintDiamond(2, diamond);
    CHECK((diamond.px[20 * 40 + 20] >> 16 & 255) > 240 && diamond.px[20 * 40 + 20] >> 24 == 255);  // whole inside
    CHECK((diamond.px[20 * 40 + 5] >> 16 & 255) < 80 && diamond.px[20 * 40 + 5] >> 24 == 255);     // its dark edge
}

TEST(map_title_is_a_choice) {
    const Config d = parseConfig("");
    CHECK(d.mapTitle == MapTitleLook::Ribbon);
    for (const MapTitleLook v : {MapTitleLook::Off, MapTitleLook::Ribbon, MapTitleLook::Letters, MapTitleLook::Plate}) {
        const Config c = parseConfig(std::string("[interface]\nmap_title = ") + mapTitleToken(v) + "\n");
        CHECK(c.mapTitle == v);
        CHECK(classicLook(c).mapTitle == MapTitleLook::Off);
        CHECK_EQ(liveUpdate(d, c).applied.size(), size_t(v == MapTitleLook::Ribbon ? 0 : 1));
    }
}
