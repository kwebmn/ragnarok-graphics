// «Спорядження» as RmlUi lays it out (uikit/equip_live): every slot, button and row of its lists is found where it
// is drawn, long names have room, the list of what fits covers what is under it
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "core/settings/strings.hpp"
#include "rml_host.hpp"
#include "test.hpp"
#include "uikit/equip_live.hpp"
#include "uikit/in_sight.hpp"

using namespace uagfx;
namespace ew = uagfx::equipwin;
namespace el = uagfx::uikit::equip;
using ew::Part;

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
    t.pickNone = "Нічого не підходить";
    t.takenBy = "Зайнято: {1}";
    t.choose = "вибрати із сумки";
    t.mountOff[int(ew::Mount::Peco)] = "Злізти з Пеко";
    t.yes = "Так", t.no = "Ні";
    t.setsTitle = "Комплекти";
    t.setsHint = "збережіть надіте в рядок — і перевдягайтеся одним кліком";
    t.setPut = "Надягти", t.setWorn = "✓ Надіто", t.setKeep = "Зберегти надіте", t.setClear = "Очистити";
    t.setEmpty = "порожній";
    t.off = "Зняти", t.put = "Вдягнути", t.change = "Замінити", t.card = "Картка", t.close = "Закрити";
    t.back = "Назад";
    return t;
}

ew::Worn worn(const std::string& name, int refine = 0) {
    ew::Worn w;
    w.index = 7, w.id = 1201, w.refine = refine;
    w.name = name;
    return w;
}

std::vector<ew::Pick> guards(int count) {
    std::vector<ew::Pick> out;
    for (int i = 0; i < count; ++i) out.push_back({3 + i, 2101 + i, 0, 0x20, "Guard " + std::to_string(i), nullptr});
    return out;
}

// The window told what it shows, laid out, its boxes taken - as each frame of it in the game
struct Window {
    ew::Data d;
    ew::Show sh;
    ew::Texts t = texts();
    el::Model m;
    Rml::ElementDocument* doc = nullptr;
    ew::Layout L;

    explicit Window(float scale = 1) : scale(scale) {}
    Window(const Window&) = delete;
    ~Window() { rmlhost::close(doc); }
    void lay() {
        const el::Sources from = {[](const panel::Picture*) { return std::string(); },
                                  [](int, float h, float& w) {
                                      w = h;
                                      return std::string();
                                  },
                                  [](int) { return std::string(); }};
        el::fill(m, d, sh, t, scale, from);
        if (!doc) {
            std::string error;
            doc = rmlhost::load(el::rml(), [this](Rml::DataModelConstructor& c) { el::bind(c, m); }, 100, 80, &error);
            CHECK_EQ(error, std::string());
        }
        rmlhost::update();
        CHECK(el::refit(doc, L));
    }
    std::vector<panel::Box> boxes(const char* selector) const {  // of what is shown
        std::vector<panel::Box> out;
        const Rml::Vector2f from = doc->GetAbsoluteOffset(Rml::BoxArea::Border);
        for (Rml::Element* e : uikit::shownOf(*doc, selector)) {
            const Rml::Vector2f at = e->GetAbsoluteOffset(Rml::BoxArea::Border) - from;
            const Rml::Vector2f size = e->GetBox().GetSize(Rml::BoxArea::Border);
            out.push_back({at.x, at.y, size.x, size.y});
        }
        return out;
    }
    std::vector<std::string> said(const char* selector) const {
        std::vector<std::string> out;
        for (Rml::Element* e : uikit::shownOf(*doc, selector)) out.push_back(e->GetInnerRML());
        return out;
    }
    std::vector<panel::Box> buttons(Part part) const {
        std::vector<panel::Box> out;
        for (const ew::Layout::Button& b : L.buttons)
            if (b.part == part) out.push_back(b.box);
        return out;
    }
    ew::Hit at(const panel::Box& b) const { return ew::hitTest(L, b.x + b.w / 2, b.y + b.h / 2); }

private:
    float scale;
};

float right(const panel::Box& b) { return b.x + b.w; }
float bottom(const panel::Box& b) { return b.y + b.h; }

}  // namespace

// 3.0.18-beta.96, .110, .112: the original's columns round the character, the ammo in the strip under the left one;
// every slot is found where it is drawn
TEST(uikit_equip_every_slot_is_found_where_it_is_drawn) {
    Window w;
    w.d.slots[ew::Weapon] = worn("Sword");
    w.d.slots[ew::Weapon].slots = 3;
    w.d.slots[ew::Weapon].cards[0] = 4001;
    w.lay();
    CHECK(std::abs(float(w.L.w) - 640) < 2.5f);
    CHECK((w.m.left[2].dots == std::vector<int>{1, 0, 0}));  // the weapon third in the left column
    CHECK_EQ(w.boxes(".left .dot").size(), size_t(3));
    for (int i = 0; i < ew::kSlots; ++i) CHECK((w.at(w.L.slots[size_t(i)]) == ew::Hit{Part::Slot, i}));
    const std::vector<panel::Box> centre = w.boxes(".centre"), left = w.boxes(".left .tile"),
                                  rightTiles = w.boxes(".right .tile");
    CHECK(centre.size() == 1 && left.size() == 5 && rightTiles.size() == 5);
    if (centre.size() != 1 || left.size() != 5 || rightTiles.size() != 5) return;
    const auto slot = [&w](int i) { return w.L.slots[size_t(i)]; };
    CHECK(right(slot(ew::HeadTop)) <= centre[0].x + 0.5f && slot(ew::HeadMid).x >= right(centre[0]) - 0.5f);
    CHECK(std::abs(slot(ew::HeadLow).y - slot(ew::HeadTop).y - 52) < 0.5f);
    CHECK(slot(ew::Ammo).y > bottom(slot(ew::AccR)));
    CHECK(right(left[0]) < slot(ew::HeadTop).x + slot(ew::HeadTop).w / 2);  // the things at the outer edges
    CHECK(rightTiles[0].x > slot(ew::HeadMid).x + slot(ew::HeadMid).w / 2);
    CHECK((w.at(w.L.close) == ew::Hit{Part::Close, -1}));
    CHECK((ew::hitTest(w.L, 300, 10) == ew::Hit{Part::Title, -1}));
}

// 3.0.18-beta.113 (the owner: «чтобы имена не обрезались и не добавлялись точки»): a long name on two lines - its slot
// taller, the one under it lower
TEST(uikit_equip_long_names_wrap_and_grow_their_slot) {
    Window w;
    w.d.slots[ew::Weapon] = worn("Quadruple Critical Katana of Double Champion", 9);
    w.lay();
    const auto slot = [&w](int i) { return w.L.slots[size_t(i)]; };
    CHECK(slot(ew::Weapon).h > 50);
    CHECK(slot(ew::Garment).y >= bottom(slot(ew::Weapon)));
    CHECK(std::abs(slot(ew::HeadLow).h - 46) < 1.5f);  // a short one as before
}

// 3.0.24-beta.47 (the audit 28.11: «Щит: +6 Cross Bow» read as a shield of that name): the other place says who has it
TEST(uikit_equip_the_other_place_of_a_two_hander_says_taken) {
    Window w;
    w.d.slots[ew::Weapon] = w.d.slots[ew::Shield] = worn("Cross Bow", 6);
    w.d.slots[ew::Weapon].chance = w.d.slots[ew::Shield].chance = "до +7: 60 %";
    w.d.slots[ew::Weapon].slots = w.d.slots[ew::Shield].slots = 2;
    w.d.slots[ew::Shield].spill = true;
    w.d.slots[ew::Ammo] = worn("Arrow of Wind");
    w.d.slots[ew::Ammo].count = 696;
    w.lay();
    const el::SlotV& weapon = w.m.left[2];
    const el::SlotV& shield = w.m.right[2];
    CHECK_EQ(std::string(weapon.name), std::string("+6 Cross Bow"));
    CHECK_EQ(std::string(shield.name), std::string("Зайнято: +6 Cross Bow"));
    CHECK_EQ(std::string(weapon.label), std::string("Зброя · до +7: 60 %"));
    CHECK_EQ(std::string(shield.label), std::string("Щит"));  // the thing's own only where it is worn
    CHECK(weapon.dots.size() == 2 && shield.dots.empty());
    CHECK_EQ(std::string(w.m.ammo.name), std::string("Arrow of Wind ×696"));
    CHECK_EQ(std::string(w.m.left[0].name), std::string("—"));
}

// 3.0.18-beta.114, .116 (the owner chose «2 Значок між стрілками»): the sign between ◀ and ▶, its words over it while
// the pointer is on it; none with nothing to take off
TEST(uikit_equip_the_sign_between_the_arrows) {
    Window w;
    w.d.turns = true;
    w.lay();
    CHECK(w.buttons(Part::Mount).empty());
    w.d.mount = ew::Mount::Peco;
    w.lay();
    const auto sign = w.buttons(Part::Mount), back = w.buttons(Part::TurnLeft), on = w.buttons(Part::TurnRight);
    CHECK(sign.size() == 1 && back.size() == 1 && on.size() == 1);
    if (sign.size() != 1 || back.size() != 1 || on.size() != 1) return;
    CHECK(sign[0].x >= right(back[0]) && right(sign[0]) <= on[0].x);
    CHECK(std::abs((sign[0].y + sign[0].h / 2) - (back[0].y + back[0].h / 2)) < 1.5f);
    CHECK(std::abs(sign[0].w - sign[0].h) < 0.5f);  // round
    CHECK(w.at(sign[0]).part == Part::Mount && w.at(back[0]).part == Part::TurnLeft);
    CHECK(w.boxes(".tp").empty());
    w.sh.hover = {Part::Mount, -1};
    w.lay();
    const std::vector<panel::Box> tip = w.boxes(".tp");
    CHECK(tip.size() == 1 && bottom(tip[0]) <= sign[0].y + 0.5f);
    CHECK(w.said(".tp") == std::vector<std::string>{"Злізти з Пеко"});
}

// 3.0.18-beta.117 (the owner: «при анмаунте надо сделать подтверждение да нет»): pressed, it asks over itself
TEST(uikit_equip_the_sign_asks_yes_or_no) {
    Window w;
    w.d.turns = true;
    w.d.mount = ew::Mount::Peco;
    w.lay();
    CHECK(w.buttons(Part::MountYes).empty());
    w.sh.asked = true;
    w.sh.hover = {Part::Mount, -1};
    w.lay();
    const auto yes = w.buttons(Part::MountYes), no = w.buttons(Part::MountNo), sign = w.buttons(Part::Mount);
    CHECK(yes.size() == 1 && no.size() == 1 && sign.size() == 1);
    CHECK(w.boxes(".tp").empty());  // no tip while it asks
    if (yes.size() != 1 || no.size() != 1 || sign.size() != 1) return;
    CHECK(yes[0].w > 10 && no[0].w > 10 && right(yes[0]) <= no[0].x + 0.5f);
    CHECK(bottom(yes[0]) <= sign[0].y + 0.5f);
    const panel::Box centre = w.boxes(".centre")[0];
    CHECK(yes[0].x >= centre.x - 0.5f && right(no[0]) <= right(centre) + 0.5f);
    CHECK(w.at(yes[0]).part == Part::MountYes && w.at(no[0]).part == Part::MountNo);
    w.d.mount = ew::Mount::None;  // off it by itself meanwhile: nothing left to ask
    w.lay();
    CHECK(w.buttons(Part::MountYes).empty());
}

// The list of what fits a slot over the middle: the window as high as it was, nothing under the list pressed
TEST(uikit_equip_the_list_covers_the_middle) {
    Window w;
    w.d.turns = true;
    w.d.mount = ew::Mount::Peco;
    w.lay();
    const int height = w.L.h;
    const panel::Box sign = w.buttons(Part::Mount)[0], back = w.buttons(Part::TurnLeft)[0];
    w.sh.picking = ew::Shield;
    w.d.picks = {{3, 2101, 0, 0x20, "Guard", nullptr}, {4, 2102, 4, 0x20, "Buckler", nullptr}};
    w.lay();
    CHECK_EQ(w.L.h, height);
    CHECK_EQ(w.L.picks.size(), size_t(2));
    if (w.L.picks.size() != 2) return;
    CHECK((w.at(w.L.picks[1]) == ew::Hit{Part::Pick, 1}));
    CHECK((w.at(sign) == ew::Hit{Part::List, -1}) && (w.at(back) == ew::Hit{Part::List, -1}));
    CHECK(w.said(".ptw") == std::vector<std::string>{"Щит"});
    CHECK((w.said(".pn") == std::vector<std::string>{"Guard", "+4 Buckler"}));
    w.d.picks.clear();
    w.lay();
    CHECK(w.said(".pnone") == std::vector<std::string>{"Нічого не підходить"});
}

// 3.0.29-beta.73: an empty slot under the mouse says what its press does; nothing moves for it in any language, and it
// is not said while a thing is dragged nor with its list open already
TEST(uikit_equip_an_empty_slot_says_what_its_press_does) {
    rmlhost::plex(true);
    for (const settings::Lang lang : {settings::Lang::En, settings::Lang::Uk, settings::Lang::Ru}) {
        Window w(1.75f);
        w.t.choose = settings::tr(lang, settings::Text::EquipChoose);
        w.d.slots[ew::Weapon] = worn("Cross Bow", 6);
        w.lay();
        const auto before = w.L.slots;
        const int width = w.L.w, height = w.L.h;
        const auto said = [&w](int slot) {
            w.sh.hover = {Part::Slot, slot};
            w.lay();
            int times = 0;
            for (const std::string& name : w.said(".nm"))
                if (name.find(w.t.choose) != std::string::npos) ++times;
            return times;
        };
        for (const int slot : {int(ew::HeadTop), int(ew::HeadMid), int(ew::Shoes), int(ew::AccL), int(ew::Ammo)}) {
            CHECK_EQ(said(slot), 1);
            CHECK(w.L.w == width && w.L.h == height);
            for (int i = 0; i < ew::kSlots; ++i) CHECK(w.L.slots[i].y == before[i].y && w.L.slots[i].h == before[i].h);
        }
        CHECK_EQ(said(ew::Weapon), 0);
        w.sh.carried = true;
        CHECK_EQ(said(ew::Shoes), 0);
        w.sh.carried = false, w.sh.picking = ew::Shoes;
        CHECK_EQ(said(ew::Shoes), 0);
        CHECK_EQ(said(ew::AccL), 1);
    }
    rmlhost::plex(false);
}

// 3.0.27-beta.86 (F210): more things fit than the list has rows - the rows shown go with the one the controller
// stands on (it walked past the eighth unseen), a press takes the thing under it, the title counts them
TEST(uikit_equip_a_long_list_goes_with_the_chosen) {
    Window w;
    w.sh.picking = ew::Shield;
    w.d.picks = guards(12);
    for (const int focus : {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0, 11, 0}) {
        w.sh.pickFocus = focus;
        w.lay();
        CHECK_EQ(std::string(w.m.pickCount), std::to_string(focus + 1) + " / 12");
        CHECK_EQ(w.L.picks.size(), size_t(8));
        for (size_t i = 0; i < w.L.picks.size(); ++i)
            CHECK((w.at(w.L.picks[i]) == ew::Hit{Part::Pick, w.L.firstPick + int(i)}));
        CHECK(w.said(".pick.focus .pn") == std::vector<std::string>{"Guard " + std::to_string(focus)});
        CHECK(focus == 0 || w.L.firstPick < focus);  // the one before it and the one after it seen too
        CHECK(focus == 11 || w.L.firstPick + 8 > focus + 1);
    }
    w.sh.pickFocus = 9;
    w.sh.hover = {Part::Pick, 6};
    w.lay();
    CHECK(w.said(".pick.hot .pn") == std::vector<std::string>{"Guard 6"});
    w.d.picks.resize(8);  // all in sight: nothing to count
    w.sh.pickFocus = 7;
    w.lay();
    CHECK_EQ(std::string(w.m.pickCount), std::string());
    CHECK_EQ(w.L.firstPick, 0);
}

// 3.0.27-beta.87 (F215, seen live): the list's title with its «9 / 12» went into two lines, the second over the first
// thing, and the list's frame ended before its eighth row
TEST(uikit_equip_the_lists_title_in_one_line_its_frame_round_every_row) {
    for (const settings::Lang lang : {settings::Lang::En, settings::Lang::Uk, settings::Lang::Ru})
        for (const settings::Text label :
             {settings::Text::EquipHeadTop, settings::Text::EquipHeadMid, settings::Text::EquipHeadLow,
              settings::Text::EquipAccessory, settings::Text::EquipWeapon}) {
            Window w;
            w.t.labels[ew::Weapon] = settings::tr(lang, label);
            w.sh.picking = ew::Weapon;
            w.sh.pickFocus = 11;
            w.d.picks = guards(12);
            w.lay();
            const auto frame = w.boxes(".picks"), title = w.boxes(".ptitle"), rows = w.boxes(".pick"),
                       word = w.boxes(".ptw"), count = w.boxes(".pcnt");
            CHECK(frame.size() == 1 && title.size() == 1 && rows.size() == 8 && word.size() == 1 && count.size() == 1);
            if (frame.size() != 1 || title.size() != 1 || rows.size() != 8 || word.empty() || count.empty()) return;
            CHECK(word[0].h > 5 && word[0].h < 30 && count[0].h > 5 && count[0].h < 30);  // one line each
            CHECK(right(word[0]) <= count[0].x + 0.5f && right(count[0]) <= right(frame[0]));
            CHECK(bottom(title[0]) <= rows[0].y + 0.5f && bottom(rows[7]) <= bottom(frame[0]));
        }
}

// 3.0.29-beta.55: a long name in that list ran over its frame into the right column - on two lines now, the row as high
TEST(uikit_equip_long_names_stay_in_the_list) {
    for (const float scale : {1.0f, 0.7f, 1.5f}) {
        Window w(scale);
        w.sh.picking = ew::Weapon;
        w.d.picks = guards(8);
        w.d.picks[2].name = "Quadruple Critical Katana of Double Champion [4]";
        w.d.picks[2].refine = 10;
        w.lay();
        const auto names = w.boxes(".pn"), rows = w.boxes(".pick"), frame = w.boxes(".picks");
        CHECK(names.size() == 8 && rows.size() == 8 && frame.size() == 1);
        if (names.size() != 8 || rows.size() != 8 || frame.size() != 1) return;
        for (size_t i = 0; i < names.size(); ++i) {
            CHECK(right(names[i]) <= right(frame[0]));
            CHECK(names[i].y >= rows[i].y && bottom(names[i]) <= bottom(rows[i]));
            CHECK(i == 0 || rows[i].y >= bottom(rows[i - 1]));
        }
        CHECK(names[2].h > 1.5f * names[1].h);              // more lines than one
        CHECK(std::abs(rows[1].h - 32 * scale) < 1.5f);    // a short one as before
        CHECK(bottom(rows[7]) <= bottom(frame[0]) + 0.5f);  // the list as high as they are
    }
}

// 3.0.18-beta.220 (the owner: «сделай явно чтобы было понятно»): the sets as rows under the ammo - a kept one not worn
// «Надягти», a worn one «✓ Надіто», every one «Зберегти надіте», a kept one «Очистити»
TEST(uikit_equip_the_sets_as_rows_with_their_buttons) {
    Window w;
    const panel::Picture icon;
    w.d.sets[0].kept = w.d.sets[0].worn = true;
    w.d.sets[0].things = "Gakkung Bow, Arrow of Wind";
    w.d.sets[0].icons = {&icon, &icon};
    w.d.sets[2].kept = true;  // a long list: cut in its row, the buttons still in the window
    w.d.sets[2].things = "+7 Gakkung Bow, Arrow of Wind, +6 Lord Kaho's Horn, Hanging Dolls, Holy Order Relic, "
                         "+8 Immune Valkyrian Manteau, Megingjard, Megingjard, Sleipnir";
    w.sh.pad = true;
    w.sh.focus = ew::kSlots + 1;
    w.sh.hover = {Part::SetClear, 2};
    w.lay();
    const auto put = w.buttons(Part::SetPut), keep = w.buttons(Part::SetKeep), clear = w.buttons(Part::SetClear);
    CHECK(put.size() == 1 && keep.size() == 3 && clear.size() == 2);
    CHECK(w.said(".sbtn.worn") == std::vector<std::string>{"✓ Надіто"});
    CHECK((w.said(".stx.empty") == std::vector<std::string>{"порожній"}));
    CHECK(w.boxes(".setrow.focus").size() == 1 && w.boxes(".setrow.on").size() == 1);
    CHECK(w.said(".sbtn.hot") == std::vector<std::string>{"Очистити"});
    CHECK(w.said(".setsnote") == std::vector<std::string>{w.t.setsHint});
    // 3.0.27-beta.67: its things' pictures side by side - they lay in one pile
    const std::vector<panel::Box> icons = w.boxes(".setrow .si img");
    CHECK(icons.size() == 2 && icons[1].x >= right(icons[0]) && icons[0].w >= 22 && icons[1].w >= 22);
    if (put.size() != 1 || keep.size() != 3 || clear.size() != 2) return;
    CHECK((w.at(put[0]) == ew::Hit{Part::SetPut, 2}) && (w.at(clear[1]) == ew::Hit{Part::SetClear, 2}));
    for (int i = 0; i < 3; ++i) {
        const panel::Box& k = keep[size_t(i)];
        CHECK((w.at(k) == ew::Hit{Part::SetKeep, i}));
        CHECK(k.y >= bottom(w.L.slots[ew::Ammo]) && right(k) <= w.L.glass.w + 0.5f);
        CHECK(i == 0 || k.y >= bottom(keep[size_t(i - 1)]));  // a row each
    }
    CHECK(right(put[0]) <= keep[2].x + 0.5f && right(keep[2]) <= clear[1].x + 0.5f);
    w.d.setsNote = "Комплект 1 надіто";  // what came of the last press, in the hint's place
    w.lay();
    CHECK(w.said(".setsnote") == std::vector<std::string>{"Комплект 1 надіто"});
}

// 3.0.29-beta.55: a set's number is in the sets' gold (a rule of the numbers that are gone made it grey)
TEST(uikit_equip_a_sets_number_as_its_title) {
    Window w;
    w.lay();
    const auto colour = [&w](const char* of) {
        const std::vector<Rml::Element*> e = uikit::shownOf(*w.doc, of);
        return e.empty() ? Rml::Colourb(0, 0, 0, 0) : e.front()->GetComputedValues().color();
    };
    CHECK(colour(".setrow .sn") == colour(".sht"));
}

// The footer: what the mouse does, or the controller's buttons with what each does now
TEST(uikit_equip_the_footer_says_what_the_buttons_do) {
    Window w;
    w.d.slots[ew::Weapon] = worn("Sword");
    w.sh.focus = ew::Weapon;
    w.lay();
    CHECK(w.said(".drag") == std::vector<std::string>{w.t.drag} && w.boxes(".pad").empty());
    CHECK(w.boxes(".slot.focus").empty());  // the ring only while its buttons are shown
    w.sh.pad = true;
    w.lay();
    CHECK(w.boxes(".drag").empty() && w.boxes(".slot.focus").size() == 1);
    CHECK((w.said(".pad span") == std::vector<std::string>{"Зняти", "Замінити", "Картка", "Закрити"}));
    for (const panel::Box& b : w.boxes(".pad")) CHECK(right(b) <= w.L.glass.w);
}
