#include <cmath>
#include <cstdio>

#include <RmlUi/Core/ElementText.h>

#include "rml_host.hpp"
#include "test.hpp"
#include "uikit/login_live.hpp"

using namespace uagfx;
namespace lc = uagfx::logincard;
namespace ll = uagfx::uikit::login;

namespace {
panel::Box mid(const panel::Box& b) { return panel::Box{b.x + b.w / 2, b.y + b.h / 2, 0, 0}; }
lc::Texts texts() {
    lc::Texts t;
    t.title = "uaRO";
    t.subtitle = "Вхід у гру";
    t.account = "Логін";
    t.password = "Пароль";
    t.remember = "Запам'ятати логін";
    t.addShelf = "Додати на полицю після входу";
    t.enter = "Увійти";
    t.exit = "Вийти";
    t.register_ = "Створити акаунт";
    t.forgot = "Забули пароль?";
    t.resetPassword = "Скинути пароль";
    return t;
}
}  // namespace

// 3.0.18-beta.107: the login card laid out by RmlUi; its boxes into core logincard's layout BY NAME - the account's
// field is the one above, the password's under it; every part still hit where it is drawn
TEST(uikit_login_fields_by_name_and_every_part_hit) {
    lc::Fields f;
    f.account = "kweb";
    f.passwordLength = 6;
    lc::Show sh;
    lc::Options o;
    o.drop = true;
    static ll::Model m;
    lc::Layout L = lc::layout(1920, 1080, 1, o);
    ll::fill(m, L, o, f, sh, texts());
    CHECK_EQ(m.secret, std::string("\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2"));
    std::string error;
    Rml::ElementDocument* d =
        rmlhost::load(ll::rml(), [&](Rml::DataModelConstructor& c) { ll::bind(c, m); }, 770, 300, &error);
    if (!error.empty()) std::printf("RmlUi: %s", error.c_str());
    CHECK_EQ(error, std::string());
    const lc::Layout core = L;
    CHECK(ll::refit(d, L));
    CHECK(std::abs(float(L.w) - 380) < 2.5f);
    CHECK(L.account.y < L.password.y);  // the roles by name, as drawn
    CHECK(std::abs(L.account.y - core.account.y) < 3 && std::abs(L.password.y - core.password.y) < 3);
    CHECK(lc::hitTest(L, L.account.x + 20, mid(L.account).y) == lc::Part::Account);
    CHECK(lc::hitTest(L, L.password.x + 20, mid(L.password).y) == lc::Part::Password);
    CHECK(lc::hitTest(L, mid(L.drop).x, mid(L.drop).y) == lc::Part::Drop);
    CHECK(lc::hitTest(L, mid(L.eye).x, mid(L.eye).y) == lc::Part::Eye);
    CHECK(lc::hitTest(L, mid(L.remember).x, mid(L.remember).y) == lc::Part::Remember);
    CHECK(lc::hitTest(L, mid(L.addShelf).x, mid(L.addShelf).y) == lc::Part::AddShelf);
    CHECK(lc::hitTest(L, mid(L.enter).x, mid(L.enter).y) == lc::Part::Enter);
    CHECK(lc::hitTest(L, mid(L.exit).x, mid(L.exit).y) == lc::Part::Exit);
    CHECK(lc::hitTest(L, mid(L.link).x, mid(L.link).y) == lc::Part::Register);
    CHECK(lc::hitTest(L, mid(L.forgot).x, mid(L.forgot).y) == lc::Part::Forgot);
    CHECK(L.enter.x < L.exit.x);
    // a refusal of the password: its line under the password's field, the card taller, the account's field kept
    f.error = "Невірний пароль";
    f.errorField = loginerr::Field::Password;
    f.errorAction = loginerr::Action::ResetPassword;
    o.errorAt = loginerr::Field::Password;
    L = lc::layout(1920, 1080, 1, o);
    ll::fill(m, L, o, f, sh, texts());
    rmlhost::update();
    const int before = int(core.h);
    CHECK(ll::refit(d, L));
    CHECK(L.h > before);
    CHECK(L.error.y > L.password.y && L.errorAction.y > L.error.y);
    CHECK(lc::hitTest(L, L.errorAction.x + 10, mid(L.errorAction).y) == lc::Part::ErrorAction);
    CHECK(L.remember.y > L.errorAction.y);
    rmlhost::close(d);
}

// 3.0.27-beta.84 (F202): nothing typed yet - the caret at the field's beginning, not at the card's
TEST(uikit_login_an_empty_field_has_its_caret_at_its_beginning) {
    lc::Fields f;
    f.focus = lc::Focus::Account;
    f.caret = true;
    f.caretAt = f.caretFrom = 0;
    static ll::Model m;
    const lc::Layout L = lc::layout(1920, 1080, 1, lc::Options{});
    ll::fill(m, L, lc::Options{}, f, lc::Show{}, texts());
    Rml::ElementDocument* d =
        rmlhost::load(ll::rml(), [&](Rml::DataModelConstructor& c) { ll::bind(c, m); }, 770, 300);
    CHECK(d != nullptr);
    if (!d) return;
    Rml::Element* field = d->QuerySelector("[data-hit=\"account\"]");
    Rml::Element* caret = field->QuerySelector(".caret");
    const float at = caret->GetAbsoluteOffset(Rml::BoxArea::Border).x -
                     field->GetAbsoluteOffset(Rml::BoxArea::Border).x;
    CHECK(at > 11 && at < 18);
    CHECK(caret->GetBox().GetSize(Rml::BoxArea::Border).y > 16);  // by the card's letters, not the interface's
    rmlhost::close(d);
}

// The caret of the field typed in stands where the game's does, and what the game has chosen in it - a click chooses
// the whole login, the next letter replaces it - is marked; a name longer than the field is seen at its end, clear of ▾
// and the eye
TEST(uikit_login_the_caret_and_what_is_chosen_are_the_games) {
    lc::Fields f;
    f.account = "kweb_main";
    f.passwordLength = 6;
    f.focus = lc::Focus::Account;
    f.caret = true;
    f.caretAt = 4, f.caretFrom = 0;
    lc::Options o;
    o.drop = true;
    static ll::Model m;
    const lc::Layout L = lc::layout(1920, 1080, 1, o);
    const auto say = [&] { ll::fill(m, L, o, f, lc::Show{}, texts()); };
    say();
    std::string error;
    Rml::ElementDocument* d =
        rmlhost::load(ll::rml(), [&](Rml::DataModelConstructor& c) { ll::bind(c, m); }, 770, 300, &error);
    CHECK_EQ(error, std::string());
    if (!d) return;
    struct Seen {
        float caret = -1, words = 0, right = 0;
        std::string text;
        Rml::ElementText* t = nullptr;
    };
    const auto look = [&](const char* field) {
        rmlhost::update();
        Rml::Element* e = d->QuerySelector(std::string("[data-hit=\"") + field + "\"] ua-field");
        Seen s;
        CHECK(e != nullptr);
        if (!e) return s;
        s.right = e->GetAbsoluteOffset(Rml::BoxArea::Border).x + e->GetBox().GetSize(Rml::BoxArea::Border).x;
        s.t = rmlui_dynamic_cast<Rml::ElementText*>(e->GetFirstChild());
        if (s.t) s.words = s.t->GetAbsoluteOffset(Rml::BoxArea::Content).x, s.text = s.t->GetText();
        Rml::Element* c = e->QuerySelector(".caret");
        if (c && c->IsVisible(true)) s.caret = c->GetAbsoluteOffset(Rml::BoxArea::Border).x;
        return s;
    };
    const auto wide = [](const Seen& s, const std::string& words) {
        return s.t ? float(Rml::ElementUtilities::GetStringWidth(s.t, words)) : 0.0f;
    };
    Seen s = look("account");
    CHECK(std::fabs(s.caret - s.words - wide(s, "kweb")) < 3 && look("password").caret < 0);
    rmlhost::frame();
    int grounds = 0;
    for (const rmlhost::Quad& q : rmlhost::quads())
        grounds += std::fabs(q.x0 - s.words) < 1.5f && std::fabs(q.x1 - s.words - wide(s, "kweb")) < 1.5f;
    CHECK_EQ(grounds, 1);
    // the password: its dots' own places - the caret before the third, nothing chosen
    f.focus = lc::Focus::Password;
    f.caretAt = f.caretFrom = 6;
    say();
    s = look("password");
    CHECK_EQ(s.text, m.secret);
    CHECK(std::fabs(s.caret - s.words - wide(s, "\xE2\x80\xA2\xE2\x80\xA2")) < 3 && look("account").caret < 0);
    // a login longer than its field, typed at its end; then the keys taken elsewhere: its beginning
    f.focus = lc::Focus::Account;
    f.account = "a login longer than its field is wide, however one looks at it";
    f.caretAt = f.caretFrom = -1;
    say();
    s = look("account");
    const float left = d->GetAbsoluteOffset(Rml::BoxArea::Border).x;
    CHECK(s.words < left && s.caret > s.right - 20 && s.caret < s.right - 2);
    CHECK(s.right < left + L.drop.x + 6);  // clear of ▾
    f.focus = lc::Focus::None;
    say();
    CHECK(look("account").words > left);
    rmlhost::close(d);
}
