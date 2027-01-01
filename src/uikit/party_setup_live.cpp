#include "uikit/party_setup_live.hpp"

#include "core/settings/strings.hpp"
#include "uikit/model.hpp"

namespace uagfx::uikit::partysetup {

namespace ps = uagfx::partysetup;
using settings::Text;

const char* rml() {
    return R"RML(<rml><head><link type="text/rcss" href="uaui:theme.rcss"/></head>
<body class="lw pst" data-style-background-color="ground">
<div class="pstt">{{title}}</div>
<div class="pstr" data-for="r : rows" data-class-lit="r.lit" data-class-fixed="!r.can">
  <div class="pstn">{{r.name}}</div>
  <div class="pstc"><div class="psto ctl" data-class-on="r.value == 0"
    data-event-click="party_choose(r.row, 0)">{{r.first}}</div
  ><div class="psto two ctl" data-class-on="r.value == 1"
    data-event-click="party_choose(r.row, 1)">{{r.second}}</div></div></div>
<div class="pstw" data-if="note != ''">{{note}}</div>
<div class="pstb"><div class="btn main ctl" data-event-click="party_ok()">{{ok}}<span class="key"
  data-if="ok_key != ''">{{ok_key}}</span></div><div class="btn two ctl" data-event-click="party_cancel()"
  >{{cancel}}<span class="key" data-if="cancel_key != ''">{{cancel_key}}</span></div></div>
</body></rml>)RML";
}

void bind(Rml::DataModelConstructor& c, Model& m) {
    rows<RowV>(c, "name", &RowV::name, "first", &RowV::first, "second", &RowV::second, "row", &RowV::row, "value",
               &RowV::value, "can", &RowV::can, "lit", &RowV::lit);
    c.Bind("title", &m.title);
    c.Bind("note", &m.note);
    c.Bind("ok", &m.ok);
    c.Bind("cancel", &m.cancel);
    c.Bind("ok_key", &m.okKey);
    c.Bind("cancel_key", &m.cancelKey);
    c.Bind("rows", &m.rows);
}

Model modelOf(const ps::Show& sh, const std::function<std::string(Text)>& say, const std::string& ok,
              const std::string& cancel) {
    constexpr Text kNames[3] = {Text::PartyExp, Text::PartyPickup, Text::PartyShare};
    Model m;
    m.title = say(Text::PartySetupTitle);
    for (const int r : ps::rows(sh)) {
        RowV v;
        v.name = say(kNames[r]);
        v.first = say(Text::PartyEach), v.second = say(r == 0 ? Text::PartyEven : Text::PartyShared);
        v.row = r, v.value = sh.values[r];
        v.can = ps::changeable(sh, r), v.lit = sh.focus == r;
        m.rows.push_back(std::move(v));
    }
    if (!sh.canChange) m.note = say(Text::PartyLeaderOnly);
    else if (sh.thingsFixed) m.note = say(Text::PartyThingsFixed);  // 3.0.11-beta.200
    m.ok = say(Text::AskOk), m.cancel = say(Text::MsgCancel);
    m.okKey = ok, m.cancelKey = cancel;
    return m;
}

}  // namespace uagfx::uikit::partysetup
