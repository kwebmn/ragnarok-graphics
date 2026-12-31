#include "win/skill_tabs.hpp"

#include <algorithm>
#include <iterator>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "core/char_block.hpp"
#include "core/hotbar_panel.hpp"
#include "core/settings/strings.hpp"
#include "core/skill_costs.hpp"
#include "core/skill_info.hpp"
#include "core/skill_tree.hpp"
#include "core/ui_icons.hpp"
#include "win/client_tables.hpp"
#include "win/game_memory.hpp"
#include "win/game_skill.hpp"
#include "win/info_card.hpp"
#include "win/uaui.hpp"
#include "win/words.hpp"

namespace uagfx::win::skilltabs {
namespace {

namespace kw = uagfx::skillwin;
using settings::Text;

constexpr uint32_t kJob = 0x771148 + 0xE44;  // the session's
constexpr uint32_t kSex = 0x772DEC;          // not 0: a man (FUN_0062e7b0)
constexpr int kBasicSkill = 1, kBasicMost = 9;
constexpr int kMostSpLevels = 10;

std::string jobName(int job) {
    const char* named = charblock::jobName(job);
    return named && *named ? named : "#" + std::to_string(job);
}

// 3.0.24-beta.50 (the audit 28.11: «Increase Weight Limit R» an empty square): the skills' sign in a quiet ink for one
// the client has no picture of - painted again when the size or the theme changes
const panel::Picture* noIcon(int side) {
    static panel::Picture pic;
    static uint32_t inkOf = 0;
    const uint32_t ink = uaui::themed(0x9AA3B5, uitheme::Group::Windows);
    if (pic.width != side || inkOf != ink) {
        inkOf = ink;
        pic.width = pic.height = side;
        pic.px.assign(size_t(side) * size_t(side), 0u);
        const float edge = float(side) * 0.15f;
        uiicons::draw(pic, uiicons::Icon::Skill, edge, edge, float(side) - 2 * edge, ink, 0.9f);
    }
    return &pic;
}

// The tabs under way: the character's jobs, the sent skills and their levels
class Maker {
public:
    Maker(unsigned codePage, float scale) : page_(codePage), scale_(scale) {
        for (const gameskill::Skill& k : sent_) levels_[k.id] = k.level;
    }

    kw::Data make(int next) {
        kw::Data d;
        d.points = gameskill::points();
        for (int job : chain_)
            if (kw::Tab tab = tabOf(job); !tab.skills.empty()) d.tabs.push_back(std::move(tab));
        if (kw::Tab tab = nextTab(next); !tab.skills.empty()) d.tabs.push_back(std::move(tab));
        d.notice = notice_;
        const auto basic = levels_.find(kBasicSkill);
        if (d.notice.empty() && chain_.size() == 1 && basic != levels_.end() && basic->second < kBasicMost &&
            skilltree::maxLevel(job_, kBasicSkill) == kBasicMost)
            d.notice = say(Text::SkillsBasicNotice);  // before a novice's job change
        return d;
    }

private:
    int home(int skill) const {  // the job whose tab it stands on
        const int job = skilltree::homeJob(chain_, skill);
        return job < 0 ? job_ : job;
    }
    // «Bash 5, Provoke 5»; `unmet`: those alone the character has not
    std::string needsOf(int job, int skill, bool unmet) const {
        std::string out;
        for (const auto& [need, level] : skilltree::needs(job, skill)) {
            const auto have = levels_.find(need);
            if (unmet && have != levels_.end() && have->second >= level) continue;
            out += (out.empty() ? "" : ", ") + clienttables::skillTitle(need, page_) + " " + std::to_string(level);
        }
        return out;
    }

    // What is known of a skill on `tab`'s tab by `job`'s tree, sent or not
    kw::Skill skill(int id, int job, int tab) const {
        kw::Skill k;
        k.id = id;
        k.aegis = clienttables::skillAegis(id);
        k.name = clienttables::skillTitle(id, page_);
        k.type = std::max(0, skillinfo::type(id));
        k.most = skilltree::maxLevel(job, id);
        if (!k.most) k.most = skilltree::maxLevel(tab, id);
        k.req = skilltree::needs(job, id);
        for (int level = 1; level <= std::clamp(k.most, 1, kMostSpLevels); ++level) {
            const int sp = skillcost::sp(id, level);
            if (sp < 0) break;
            k.spLevels.push_back(sp);
        }
        const int side = kw::iconSide(scale_);
        const panel::Picture* icon =
            k.aegis.empty() ? nullptr : clienttables::icon(hotbar::lowered(k.aegis), side, 4 * scale_);
        k.icon = icon && icon->width > 0 ? icon : noIcon(side);
        if (!k.aegis.empty()) k.desc = described(k.aegis, k.name);
        return k;
    }
    const std::vector<std::string>& described(const std::string& aegis, const std::string& name) const {
        static std::map<std::string, std::vector<std::string>> all;
        static int of = -1;  // a description has its own words for a job
        if (std::exchange(of, job_) != job_) all.clear();
        const auto at = all.find(aegis);
        return at != all.end() ? at->second
                               : all.emplace(aegis, infocardwin::skillDescription(aegis, name)).first->second;
    }

    kw::Skill sent(const gameskill::Skill& raw, int tab) const {
        kw::Skill k = skill(raw.id, job_, tab);
        k.type = raw.type, k.level = raw.level, k.use = gameskill::useLevel(raw.id, raw.level);
        k.sp = raw.sp, k.range = raw.range, k.up = raw.up;
        k.sent = true;
        if (raw.level <= 0) k.needs = needsOf(job_, raw.id, false);
        return k;
    }

    // 3.0.11-beta.223 (the skills concept, stage 1): one the server has not sent, and why
    kw::Skill closed(int id, int job, const std::vector<int>& chain) const {
        kw::Skill k = skill(id, job, job);
        if (skillinfo::quest(id)) k.lock = kw::Lock::Quest;
        else if (skillinfo::wedding(id)) k.lock = kw::Lock::Wedding;
        else if (skillinfo::soulLink(id)) k.lock = kw::Lock::SoulLink;
        else if (k.needs = needsOf(job, id, true); !k.needs.empty()) k.lock = kw::Lock::Needs;
        else k.lock = kw::Lock::Earlier, k.lockJob = jobName(before(chain, skilltree::homeJob(chain, id)));
        return k;
    }
    static int before(const std::vector<int>& chain, int job) {
        const auto at = std::find(chain.begin(), chain.end(), job);
        return at != chain.end() && at != chain.begin() ? *std::prev(at) : chain.front();
    }

    kw::Tab tabOf(int job) {
        std::vector<const gameskill::Skill*> list;
        for (const gameskill::Skill& k : sent_)
            if (home(k.id) == job) list.push_back(&k);
        std::stable_sort(list.begin(), list.end(), [job](const auto* a, const auto* b) {
            return skilltree::order(job, a->id) < skilltree::order(job, b->id);
        });
        kw::Tab tab;
        tab.name = jobName(job);
        for (const gameskill::Skill* k : list) tab.skills.push_back(sent(*k, job));
        for (int id : tree_) {
            if (levels_.count(id) || home(id) != job) continue;
            tab.skills.push_back(closed(id, job_, chain_));
            const kw::Skill& k = tab.skills.back();
            if (k.lock == kw::Lock::Earlier && notice_.empty())  // player_skillup_limit
                notice_ = settings::fmt(say(Text::SkillsEarlierNotice), {tab.name, k.lockJob});
        }
        return tab;
    }

    // 3.0.11-beta.226 (stage 4: «Наступна»)
    kw::Tab nextTab(int next) const {
        kw::Tab tab;
        const std::vector<int> jobs = skilltree::nextJobs(job_, read32(kSex) != 0);
        if (jobs.empty()) return tab;
        for (int job : jobs) tab.choices.push_back(jobName(job));
        tab.chosen = std::clamp(next, 0, int(jobs.size()) - 1);
        tab.name = say(Text::SkillsNextTab) + (jobs.size() == 1 ? " \xC2\xB7 " + tab.choices.front() : "");
        const int job = jobs[size_t(tab.chosen)];
        std::vector<int> chain = chain_;
        chain.push_back(job);
        for (int id : skilltree::skills(job)) {
            if (levels_.count(id) || std::find(tree_.begin(), tree_.end(), id) != tree_.end()) continue;
            tab.skills.push_back(closed(id, job, chain));
            if (kw::Skill& k = tab.skills.back(); k.lock == kw::Lock::Earlier) k.lock = kw::Lock::NextJob;
        }
        return tab;
    }

    const unsigned page_;
    const float scale_;
    const std::vector<int> chain_ = skilltree::chain(std::max(0, int(read32(kJob))));  // its jobs from the first on
    const int job_ = chain_.back();
    const std::vector<int> tree_ = skilltree::skills(job_);
    const std::vector<gameskill::Skill> sent_ = gameskill::all();
    std::map<int, int> levels_;
    std::string notice_;
};

}  // namespace

skillwin::Data read(unsigned codePage, float scale, int next) { return Maker(codePage, scale).make(next); }

}  // namespace uagfx::win::skilltabs
