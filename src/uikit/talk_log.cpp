#include "uikit/talk_log.hpp"

#include <algorithm>
#include <cstdio>
#include <map>

#include "core/game_colours.hpp"

namespace uagfx::uikit {
namespace {

bool atEnd(Rml::Element& log) { return log.GetScrollHeight() - log.GetClientHeight() - log.GetScrollTop() < 1; }
void toEnd(Rml::Element& log) { log.SetScrollTop(log.GetScrollHeight()); }  // no further than there is

class ElementTalkLog final : public Rml::Element {
public:
    explicit ElementTalkLog(const Rml::String& tag) : Rml::Element(tag) {}

protected:
    void OnUpdate() override {  // the wheel and the bar have moved it by now, this picture's lines are not laid out yet
        Rml::Element::OnUpdate();
        stays_ = !atEnd(*this);
    }
    void OnLayout() override {
        Rml::Element::OnLayout();
        if (!stays_) toEnd(*this);
    }

private:
    bool stays_ = false;  // one reads above its end
};
Rml::ElementInstancerGeneric<ElementTalkLog> g_talkLog;

}  // namespace

void registerTalkLog() { Rml::Factory::RegisterElementInstancer("ua-log", &g_talkLog); }

void talkToEnd(Rml::ElementDocument& doc) {
    if (Rml::Element* log = doc.GetElementById("talk")) toEnd(*log);
}

void TalkView::bind(Rml::DataModelConstructor& m) {
    if (auto v = m.RegisterStruct<TalkLineView>()) {
        v.RegisterMember("text", &TalkLineView::text);
        v.RegisterMember("colour", &TalkLineView::colour);
    }
    m.RegisterArray<std::vector<TalkLineView>>();
    m.Bind("talk", &lines_);
    m.Bind("talk_newer", &newer_);
    m.BindEventCallback("talk_end", [](Rml::DataModelHandle, Rml::Event& ev, const Rml::VariantList&) {
        Rml::Element* pill = ev.GetTargetElement();
        if (Rml::ElementDocument* doc = pill ? pill->GetOwnerDocument() : nullptr) talkToEnd(*doc);
    });
}

bool TalkView::frame(Rml::ElementDocument& doc, const std::vector<talk::Line>& lines, uint32_t ground, uint32_t plain,
                     const std::function<std::string(int)>& newer) {
    Rml::Element* log = doc.GetElementById("talk");
    bool above = log && !atEnd(*log), changed = false;
    if (!(lines == said_)) {
        const size_t come = talk::added(said_, lines);
        const auto own = [](const talk::Line& l) { return l.rgb == talk::kOwnWords; };
        if (above && std::any_of(lines.end() - long(come), lines.end(), own)) toEnd(*log), above = false;
        come_ += int(come);
        said_ = lines;
        changed = true;
    }
    if (!above) come_ = 0;
    if (changed || ground != ground_ || plain != plain_) {
        ground_ = ground, plain_ = plain;
        std::map<uint32_t, Rml::String> colours;  // a talk has two or four of them
        lines_.clear();
        for (const talk::Line& l : said_) {
            Rml::String& colour = colours[l.rgb];
            if (colour.empty()) {
                char hex[16];
                std::snprintf(hex, sizeof hex, "#%06x", unsigned(gamecolour::onGround(l.rgb, ground, plain)));
                colour = hex;
            }
            lines_.push_back(TalkLineView{l.text, colour});
        }
        changed = true;
    }
    const Rml::String pill = above ? newer(come_) : std::string();
    if (pill != newer_) newer_ = pill, changed = true;
    return changed;
}

}  // namespace uagfx::uikit
