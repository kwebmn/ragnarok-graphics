#include <cmath>
#include <cstdio>

#include "core/settings/strings.hpp"
#include "rml_host.hpp"
#include "test.hpp"
#include "uikit/equip_live.hpp"
#include "uikit/hits.hpp"
#include "uikit/in_sight.hpp"

using namespace uagfx;
namespace ew = uagfx::equipwin;
namespace el = uagfx::uikit::equip;

namespace {

ew::Texts texts() {
    ew::Texts t;
    t.title = "Спорядження";
    t.hotkey = "Alt+Q";
    const char* labels[ew::kSlots] = {"Середня голова", "Нижня голова", "Броня",  "Плащ",  "Аксесуар", "Верхня голова",
                                      "Зброя",          "Щит",          "Взуття", "Аксесуар", "Набої"};
    for (int i = 0; i < ew::kSlots; ++i) t.labels[i] = labels[i];
    t.empty = "—";
    t.cards = "Кружечки — слоти карток";
    t.drag = "Перетягніть річ сюди";
    t.level = "Lv {1} / {2}";
    t.pickNone = "Нічого не підходить";
    return t;
}

panel::Box mid(const panel::Box& b) { return panel::Box{b.x + b.w / 2, b.y + b.h / 2, 0, 0}; }

std::string none(const panel::Picture*) { return {}; }
std::string glyph(int, float h, float& w) {
    w = h;
    return {};
}

}  // namespace

// 3.0.18-beta.96: «Спорядження» laid out by RmlUi; the core hit test on its boxes finds every slot (the ammo's in the
// middle), the controller's list over the middle when picking
TEST(uikit_equip_refit_finds_every_slot_and_the_picks) {
    ew::Data d;
    d.who = "Hero";
    d.job = "Swordman";
    d.baseLevel = 50;
    d.jobLevel = 30;
    d.stats = {{"ATK", "28 + 17"}, {"MATK", "10"}, {"DEF", "5"}, {"MDEF", "3"}};
    d.slots[ew::Weapon].index = 7;
    d.slots[ew::Weapon].name = "Sword";
    d.slots[ew::Weapon].slots = 3;
    d.slots[ew::Weapon].cards[0] = 4001;
    ew::Show sh;
    static el::Model m;
    el::fill(m, d, sh, texts(), 1, none, glyph);
    CHECK_EQ(m.level, std::string("Lv 50 / 30"));
    CHECK_EQ(m.left[2].dots.size(), size_t(3));  // 3.0.18-beta.110: the weapon third in the left column
    std::string error;
    Rml::ElementDocument* doc =
        rmlhost::load(el::rml(), [&](Rml::DataModelConstructor& c) { el::bind(c, m); }, 100, 80, &error);
    if (!error.empty()) std::printf("RmlUi: %s", error.c_str());
    CHECK_EQ(error, std::string());
    ew::Layout L = ew::layout(0, 0, 1, d, sh, texts(), [](const std::string& s, float px, bool) {
        return float(s.size()) * px * 0.55f;
    });
    CHECK(el::refit(doc, L));
    CHECK(std::abs(float(L.w) - 640) < 2.5f);  // 3.0.18-beta.112: smaller (was 880)
    for (int i = 0; i < ew::kSlots; ++i) {
        const panel::Box p = mid(L.slots[i]);
        const ew::Hit h = ew::hitTest(L, p.x, p.y);
        CHECK(h.part == ew::Part::Slot);
        CHECK_EQ(h.index, i);
    }
    CHECK(L.slots[ew::HeadTop].x < L.centre.x);              // 3.0.18-beta.110: the original's left column
    CHECK(L.slots[ew::HeadMid].x >= L.centre.x + L.centre.w - 0.5f);  // and its right (rem rounding)
    CHECK(std::abs(L.slots[ew::HeadLow].y - L.slots[ew::HeadTop].y - 52) < 0.5f);
    CHECK(L.slots[ew::Ammo].y > L.slots[ew::AccR].y + L.slots[ew::AccR].h);  // the ammo in the strip under
    CHECK(L.icons[ew::HeadTop].x < L.slots[ew::HeadTop].x + L.slots[ew::HeadTop].w / 2);  // the outer edges
    CHECK(L.icons[ew::HeadMid].x > L.slots[ew::HeadMid].x + L.slots[ew::HeadMid].w / 2);
    panel::Box p = mid(L.close);
    CHECK(ew::hitTest(L, p.x, p.y).part == ew::Part::Close);
    const int height = L.h;
    sh.picking = true;  // the controller's list over the middle
    sh.pickSlot = ew::Shield;
    d.picks = {ew::Pick{3, 2101, 0, 0x20, "Guard", nullptr}, ew::Pick{4, 2102, 4, 0x20, "Buckler", nullptr}};
    el::fill(m, d, sh, texts(), 1, none, glyph);
    rmlhost::update();
    CHECK(el::refit(doc, L));
    CHECK_EQ(L.h, height);
    CHECK_EQ(L.picks.size(), size_t(2));
    if (L.picks.size() < 2) return;
    p = mid(L.picks[1]);
    const ew::Hit h = ew::hitTest(L, p.x, p.y);
    CHECK(h.part == ew::Part::Pick);
    CHECK_EQ(h.index, 1);
    CHECK_EQ(m.pickTitle, std::string("Щит"));
    rmlhost::close(doc);
}

// 3.0.27-beta.86 (F210): more things fit a slot than its list has rows - the rows shown go with the one the
// controller stands on (it walked past the eighth unseen), a click takes the thing under it, the title counts them
TEST(uikit_equip_a_long_list_of_what_fits_goes_with_the_chosen) {
    ew::Data d;
    ew::Show sh;
    sh.picking = true;
    sh.pickSlot = ew::Shield;
    for (int i = 0; i < 12; ++i)
        d.picks.push_back(ew::Pick{3 + i, 2101 + i, 0, 0x20, "Guard " + std::to_string(i), nullptr});
    static el::Model m;
    el::fill(m, d, sh, texts(), 1, none, glyph);
    Rml::ElementDocument* doc =
        rmlhost::load(el::rml(), [&](Rml::DataModelConstructor& c) { el::bind(c, m); }, 100, 80);
    CHECK(doc != nullptr);
    if (!doc) return;
    const auto measure = [](const std::string& s, float px, bool) { return float(s.size()) * px * 0.55f; };
    int first = 0;
    for (const int focus : {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0, 11, 0}) {
        sh.pickFocus = focus;
        el::fill(m, d, sh, texts(), 1, none, glyph);
        rmlhost::update();
        CHECK_EQ(m.pickCount, std::to_string(focus + 1) + " / 12");
        ew::Layout L = ew::layout(0, 0, 1, d, sh, texts(), measure);
        for (const bool drawn : {false, true}) {  // by the core's boxes, then by the window's own
            if (drawn) CHECK(el::refit(doc, L));
            CHECK_EQ(L.picks.size(), size_t(8));
            bool seen = false;
            for (size_t i = 0; i < L.picks.size(); ++i) {
                const panel::Box p = mid(L.picks[i]);
                const ew::Hit h = ew::hitTest(L, p.x, p.y);
                CHECK(h.part == ew::Part::Pick);
                CHECK_EQ(h.index, L.firstPick + int(i));
                seen = seen || h.index == focus;
            }
            CHECK(seen);
            CHECK(L.firstPick >= 0 && L.firstPick <= 4);
            // the things right before and right after it are seen too, till the ends
            CHECK(focus == 0 || L.firstPick < focus);
            CHECK(focus == 11 || L.firstPick + 8 > focus + 1);
        }
        Rml::ElementList on;
        doc->QuerySelectorAll(on, ".pick.focus .pn");
        CHECK_EQ(on.size(), size_t(1));
        if (on.size() == 1) CHECK_EQ(std::string(on[0]->GetInnerRML()), "Guard " + std::to_string(focus));
        first = L.firstPick;
    }
    CHECK_EQ(first, 0);
    sh.pickFocus = 9;  // under the pointer a thing shown lights up, the whole list counted
    sh.hoverPick = 6;
    el::fill(m, d, sh, texts(), 1, none, glyph);
    rmlhost::update();
    Rml::ElementList hot;
    doc->QuerySelectorAll(hot, ".pick.hot .pn");
    CHECK_EQ(hot.size(), size_t(1));
    if (hot.size() == 1) CHECK_EQ(std::string(hot[0]->GetInnerRML()), std::string("Guard 6"));
    d.picks.resize(8);  // all in sight: nothing to count
    sh.pickFocus = 7;
    el::fill(m, d, sh, texts(), 1, none, glyph);
    CHECK_EQ(m.pickCount, std::string());
    CHECK_EQ(m.picks.size(), size_t(8));
    CHECK_EQ(ew::layout(0, 0, 1, d, sh, texts(), measure).firstPick, 0);
    rmlhost::close(doc);
}

// 3.0.18-beta.113 (the owner: «чтобы имена не обрезались и не добавлялись точки»): a long name on two lines - its
// slot taller, the one under it lower, nothing cut
TEST(uikit_equip_long_names_wrap_and_grow_their_slot) {
    ew::Data d;
    d.slots[ew::Weapon].index = 7;
    d.slots[ew::Weapon].name = "Quadruple Critical Katana of Double Champion";
    d.slots[ew::Weapon].refine = 9;
    ew::Show sh;
    static el::Model m;
    el::fill(m, d, sh, texts(), 1, none, glyph);
    std::string error;
    Rml::ElementDocument* doc =
        rmlhost::load(el::rml(), [&](Rml::DataModelConstructor& c) { el::bind(c, m); }, 0, 0, &error);
    CHECK_EQ(error, std::string());
    ew::Layout L = ew::layout(0, 0, 1, d, sh, texts(), [](const std::string& s, float px, bool) {
        return float(s.size()) * px * 0.55f;
    });
    CHECK(el::refit(doc, L));
    CHECK(L.slots[ew::Weapon].h > 50);  // two lines
    CHECK(L.slots[ew::Garment].y >= L.slots[ew::Weapon].y + L.slots[ew::Weapon].h);
    CHECK(std::abs(L.slots[ew::HeadLow].h - 46) < 1.5f);  // a short one as before
    rmlhost::close(doc);
}

// 3.0.18-beta.114 (the owner: «нету кнопки для анманта пеко итд»), .116 (the owner chose «2 Значок між стрілками»): a
// sign between ◀ and ▶, found by its box (the window is passive); its words in a tip over it while the cursor is on
// it; none when there is nothing to take off
TEST(uikit_equip_mount_button_between_the_arrows) {
    ew::Data d;
    ew::Show sh;
    static el::Model m;
    el::fill(m, d, sh, texts(), 1, none, glyph);
    m.turns = true;
    m.mountOff = "Злізти з Пеко";
    m.mountIcon = "";
    std::string error;
    Rml::ElementDocument* doc =
        rmlhost::load(el::rml(), [&](Rml::DataModelConstructor& c) { el::bind(c, m); }, 0, 0, &error);
    CHECK_EQ(error, std::string());
    ew::Layout L = ew::layout(0, 0, 1, d, sh, texts(), [](const std::string& s, float px, bool) {
        return float(s.size()) * px * 0.55f;
    });
    CHECK(el::refit(doc, L));
    const std::vector<uikit::Placed> at = uikit::placesOf(doc, "mountoff");
    const std::vector<uikit::Placed> left = uikit::placesOf(doc, "turnleft"), right = uikit::placesOf(doc, "turnright");
    CHECK_EQ(at.size(), size_t(1));
    CHECK(left.size() == 1 && right.size() == 1);
    if (at.size() == 1 && left.size() == 1 && right.size() == 1) {
        const panel::Box& b = at[0].box;
        CHECK(b.x >= left[0].box.x + left[0].box.w && b.x + b.w <= right[0].box.x);  // between them
        CHECK(std::abs((b.y + b.h / 2) - (left[0].box.y + left[0].box.h / 2)) < 1.5f);  // in their row
        CHECK(std::abs(b.w - b.h) < 0.5f);  // round: a sign alone
    }
    CHECK(uikit::placesOf(doc, "mounttip").empty());  // the words only under the cursor
    m.mountHot = true;
    rmlhost::update();
    const std::vector<uikit::Placed> tip = uikit::placesOf(doc, "mounttip");
    CHECK_EQ(tip.size(), size_t(1));
    if (tip.size() == 1 && at.size() == 1) CHECK(tip[0].box.y + tip[0].box.h <= at[0].box.y + 0.5f);  // over it
    m.mountOff = "";
    m.mountHot = false;
    rmlhost::update();
    CHECK(uikit::placesOf(doc, "mountoff").empty());
    rmlhost::close(doc);
}

// 3.0.18-beta.117 (the owner: «при анмаунте надо сделать подтверждение да нет»): the sign pressed asks first - its
// words with «?» and Yes / No over it, both found by their boxes; no tip while asking
TEST(uikit_equip_mount_asks_yes_or_no) {
    ew::Data d;
    ew::Show sh;
    static el::Model m;
    el::fill(m, d, sh, texts(), 1, none, glyph);
    m.turns = true;
    m.mountOff = "Злізти з Пеко";
    std::string error;
    Rml::ElementDocument* doc =
        rmlhost::load(el::rml(), [&](Rml::DataModelConstructor& c) { el::bind(c, m); }, 0, 0, &error);
    CHECK_EQ(error, std::string());
    ew::Layout L = ew::layout(0, 0, 1, d, sh, texts(), [](const std::string& s, float px, bool) {
        return float(s.size()) * px * 0.55f;
    });
    CHECK(el::refit(doc, L));
    CHECK(uikit::placesOf(doc, "mountyes").empty());
    m.mountAsk = true;
    m.mountHot = true;
    m.askYes = "Так";
    m.askNo = "Ні";
    rmlhost::update();
    const auto yes = uikit::placesOf(doc, "mountyes"), no = uikit::placesOf(doc, "mountno");
    const auto sign = uikit::placesOf(doc, "mountoff");
    CHECK(yes.size() == 1 && no.size() == 1 && sign.size() == 1);
    CHECK(uikit::placesOf(doc, "mounttip").empty());
    if (yes.size() == 1 && no.size() == 1 && sign.size() == 1) {
        CHECK(yes[0].box.w > 10 && no[0].box.w > 10);
        CHECK(yes[0].box.x + yes[0].box.w <= no[0].box.x + 0.5f);       // Yes, then No
        CHECK(yes[0].box.y + yes[0].box.h <= sign[0].box.y + 0.5f);      // over the sign
        CHECK(yes[0].box.x >= L.centre.x - 0.5f && no[0].box.x + no[0].box.w <= L.centre.x + L.centre.w + 0.5f);
    }
    rmlhost::close(doc);
}


// 3.0.18-beta.220 (the owner: «так и не понял как это работает, сделай явно чтобы было понятно»): the sets as rows
// under the ammo - a kept one not worn «Надягти», a worn one «✓ Надіто», every one «Зберегти надіте», a kept one
// «Очистити»; the buttons side by side, the rows in the window
TEST(uikit_equip_sets_as_rows_with_their_buttons) {
    ew::Data d;
    ew::Show sh;
    static el::Model m;
    el::fill(m, d, sh, texts(), 1, none, glyph);
    using Row = el::Model::SetRowV;
    Row worn, empty, kept;
    worn.number = "1", worn.things = "Gakkung Bow, Arrow of Wind", worn.saved = worn.on = true;
    worn.icons = {el::Model::SetIconV{"", 22, 22}, el::Model::SetIconV{"", 22, 22}};
    empty.number = "2", empty.things = "порожній";
    kept.number = "3", kept.saved = true;  // a long list: cut in its row, the buttons still in the window
    kept.things = "+7 Gakkung Bow, Arrow of Wind, +6 Lord Kaho's Horn, Hanging Dolls, Holy Order Relic, "
                  "+8 Immune Valkyrian Manteau, Megingjard, Megingjard, Sleipnir";
    m.setRows = {worn, empty, kept};
    m.setsTitle = "Комплекти";
    m.setsNote = "збережіть надіте в рядок — і перевдягайтеся одним кліком";
    m.putWord = "Надягти", m.wornWord = "✓ Надіто", m.keepWord = "Зберегти надіте", m.clearWord = "Очистити";
    std::string error;
    Rml::ElementDocument* doc =
        rmlhost::load(el::rml(), [&](Rml::DataModelConstructor& c) { el::bind(c, m); }, 100, 80, &error);
    CHECK_EQ(error, std::string());
    rmlhost::update();
    const std::vector<uikit::Placed> put = uikit::placesOf(doc, "setput"), keep = uikit::placesOf(doc, "setkeep"),
                                     clear = uikit::placesOf(doc, "setclear");
    CHECK(put.size() == 1 && put[0].index == 2);  // the kept one not worn
    CHECK_EQ(keep.size(), size_t(3));
    CHECK(clear.size() == 2 && clear[0].index == 0 && clear[1].index == 2);
    Rml::ElementList marks;
    doc->QuerySelectorAll(marks, ".sbtn.worn");  // data-if's hidden ones stay in the document
    size_t shown = 0;
    for (Rml::Element* e : marks) shown += e->IsVisible() ? 1 : 0;
    CHECK_EQ(shown, size_t(1));  // «✓ Надіто» on the worn one
    // 3.0.27-beta.67: its things' pictures side by side - they lay in one pile, each box made as wide as nothing
    Rml::ElementList pictures;
    doc->QuerySelectorAll(pictures, ".setrow .si img");
    std::vector<panel::Box> at;
    for (Rml::Element* e : pictures) {
        if (!e->IsVisible() || e->GetBox().GetSize().x < 1.0f) continue;
        const Rml::Vector2f from = e->GetAbsoluteOffset(Rml::BoxArea::Border), size = e->GetBox().GetSize();
        at.push_back({from.x, from.y, size.x, size.y});
    }
    CHECK_EQ(at.size(), size_t(2));
    if (at.size() == 2) CHECK(at[1].x >= at[0].x + at[0].w && at[0].w >= 22.0f && at[1].w >= 22.0f);
    float ammoX = -1, ammoBottom = -1;
    for (const uikit::Placed& p : uikit::placesOf(doc, "slot"))
        if (p.index == ew::Ammo) ammoX = p.box.x, ammoBottom = p.box.y + p.box.h;
    const float width = doc->GetBox().GetSize(Rml::BoxArea::Border).x;
    if (keep.size() == 3 && put.size() == 1 && clear.size() == 2 && ammoX >= 0) {
        for (const uikit::Placed& k : keep) {
            CHECK(k.box.y >= ammoBottom);              // under the ammo
            CHECK(k.box.x + k.box.w <= width + 0.5f);  // inside the window
        }
        CHECK(keep[2].box.y > keep[1].box.y && keep[1].box.y > keep[0].box.y);  // a row each
        CHECK(put[0].box.x + put[0].box.w <= keep[2].box.x + 0.5f);   // «Надягти», then «Зберегти надіте»
        CHECK(keep[2].box.x + keep[2].box.w <= clear[1].box.x + 0.5f);  // then «Очистити»
    }
    rmlhost::close(doc);
}

// 3.0.24-beta.47 (the audit 28.11: «Щит: +6 Cross Bow» - a two-hander's second place read as a shield of that name):
// the other place a thing takes says «Зайнято: {1}»
TEST(uikit_equip_the_other_place_of_a_two_hander_says_taken) {
    ew::Data d;
    for (const int slot : {int(ew::Weapon), int(ew::Shield)}) {
        d.slots[slot].index = 2;
        d.slots[slot].id = 1710;
        d.slots[slot].name = "Cross Bow";
        d.slots[slot].refine = 6;
    }
    d.slots[ew::Shield].spill = true;
    ew::Texts t = texts();
    t.takenBy = "Зайнято: {1}";
    ew::Show sh;
    static el::Model m;
    el::fill(m, d, sh, t, 1, none, glyph);
    std::string weapon, shield;
    for (const std::vector<el::SlotV>* side : {&m.left, &m.right})
        for (const el::SlotV& s : *side) {
            if (s.index == ew::Weapon) weapon = s.name;
            if (s.index == ew::Shield) shield = s.name;
        }
    CHECK(weapon.find("Cross Bow") != std::string::npos && weapon.find("Зайнято") == std::string::npos);
    CHECK(shield.rfind("Зайнято: ", 0) == 0 && shield.find("Cross Bow") != std::string::npos);
}

// 3.0.27-beta.87 (F215, seen live): the list's title with its «9 / 12» went into two lines, the second over the first
// thing, and the list's frame ended before its eighth row
TEST(uikit_equip_the_list_s_title_in_one_line_its_frame_round_every_row) {
    for (const settings::Lang lang : {settings::Lang::En, settings::Lang::Uk, settings::Lang::Ru})
        for (const settings::Text label :
             {settings::Text::EquipHeadTop, settings::Text::EquipHeadMid, settings::Text::EquipHeadLow,
              settings::Text::EquipAccessory, settings::Text::EquipWeapon}) {
            ew::Texts t = texts();
            t.labels[ew::Weapon] = settings::tr(lang, label);
            ew::Data d;
            ew::Show sh;
            sh.picking = true;
            sh.pickSlot = ew::Weapon;
            sh.pickFocus = 11;
            for (int i = 0; i < 12; ++i) d.picks.push_back(ew::Pick{3 + i, 1201, 0, 0x2, "Knife", nullptr});
            static el::Model m;
            el::fill(m, d, sh, t, 1, none, glyph);
            Rml::ElementDocument* doc =
                rmlhost::load(el::rml(), [&](Rml::DataModelConstructor& c) { el::bind(c, m); }, 100, 80);
            CHECK(doc != nullptr);
            if (!doc) return;
            const auto edge = [&](const char* what, bool last) {
                const std::vector<Rml::Element*> all = uikit::shownOf(*doc, what);  // not data-for's hidden row
                CHECK(!all.empty());
                if (all.empty()) return panel::Box{};
                Rml::Element* e = last ? all.back() : all.front();
                const Rml::Vector2f at = e->GetAbsoluteOffset(Rml::BoxArea::Border);
                const Rml::Vector2f size = e->GetBox().GetSize(Rml::BoxArea::Border);
                return panel::Box{at.x, at.y, size.x, size.y};
            };
            const panel::Box frame = edge(".picks", false), title = edge(".ptitle", false), row = edge(".pick", true);
            const panel::Box word = edge(".ptw", false), count = edge(".pcnt", false);
            CHECK(word.h > 5 && word.h < 30 && count.h > 5 && count.h < 30);  // one line each
            CHECK(word.x + word.w <= count.x + 0.5f && count.x + count.w <= frame.x + frame.w);
            CHECK(title.y + title.h <= edge(".pick", false).y + 0.5f);
            const ew::Layout L = ew::layout(0, 0, 1, d, sh, t, [](const std::string& w, float px, bool) {
                return float(w.size()) * px * 0.55f;
            });
            CHECK_EQ(L.picks.size(), size_t(ew::kPicks));  // the places before RmlUi has laid it out
            CHECK(L.picks.back().y + L.picks.back().h <= L.pickList.y + L.pickList.h);
            CHECK(row.y > title.y + 100 && row.y + row.h <= frame.y + frame.h);
            rmlhost::close(doc, true);
        }
}
