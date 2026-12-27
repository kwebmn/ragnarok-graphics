#include "core/quest_towns.hpp"

#include <algorithm>

namespace uagfx::questlog {
namespace {

struct Town {
    const char* maps;  // the codes' beginnings, a space after each
    const char *uk, *ru, *en;
};

const Town kTowns[] = {
    {"prontera prt_ monk_ ", "Пронтера", "Пронтера", "Prontera"},
    {"izlude iz_ ", "Ізлуд", "Излуд", "Izlude"},
    {"geffen gef_ in_orcs orcs gl_ glast_ ", "Геффен", "Геффен", "Geffen"},
    {"payon pay_ ", "Пайон", "Пайон", "Payon"},
    {"morocc moc_ in_moc in_sphinx ", "Моррок", "Моррок", "Morocc"},
    {"alberta alb alb2 tur_ ", "Альберта", "Альберта", "Alberta"},
    {"aldebaran alde_ c_tower ", "Альдебаран", "Альдебаран", "Aldebaran"},
    {"comodo cmd_ in_rogue job_duncer beach_ ", "Комодо", "Комодо", "Comodo"},
    {"jawaii ", "Джавайї", "Джавайи", "Jawaii"},
    {"umbala um_ ", "Умбала", "Умбала", "Umbala"},
    {"niflheim nif_ ", "Ніфльхейм", "Нифльхейм", "Niflheim"},
    {"xmas ", "Лютія", "Лютия", "Lutie"},
    {"yuno jupe_ juperos_ ", "Юно", "Юно", "Juno"},
    {"einbroch einbech ein_ que_ng ", "Айнброк", "Айнброк", "Einbroch"},
    {"lighthalzen lhz_ ", "Лайтхальцен", "Лайтхальцен", "Lighthalzen"},
    {"hugel hu_ odin_ tha_ thana_ abyss_ ", "Хугель", "Хугель", "Hugel"},
    {"rachel ra_ que_rachel que_san ice_dun ", "Рахель", "Рахель", "Rachel"},
    {"veins ve_ thor_ ", "Вейнс", "Вейнс", "Veins"},
    {"nameless_ abbey ", "Безіменний острів", "Безымянный остров", "Nameless Island"},
    {"amatsu ama_ ", "Амацу", "Амацу", "Amatsu"},
    {"gonryun gon_ ", "Гонрюн", "Гонрюн", "Kunlun"},
    {"louyang lou_ ", "Лоуян", "Лоуян", "Louyang"},
    {"ayothaya ayo_ ", "Айотая", "Айотая", "Ayothaya"},
    {"moscovia mosk_ ", "Московія", "Московия", "Moscovia"},
    {"brasilis bra_ ", "Бразиліс", "Бразилис", "Brasilis"},
    {"dewata dew_ ", "Девата", "Девата", "Dewata"},
    {"malaya ma_ ", "Порт Малайя", "Порт Малайя", "Port Malaya"},
    {"malangdo mal_ ", "Малангдо", "Малангдо", "Malangdo"},
    {"mid_ man_ manuk spl_ splendide dicastes dic_ mora bif_ nyd_ ", "Новий світ", "Новый мир", "New World"},
    {"eclage ecl_ ", "Еклаж", "Эклаж", "Eclage"},
    {"moc_para ", "Eden Group", "Eden Group", "Eden Group"},
    {"airplane airport ", "Дирижабль", "Дирижабль", "The Airship"},
    {"", "Інші місця", "Другие места", "Other places"},
};
constexpr int kCount = int(sizeof(kTowns) / sizeof(kTowns[0]));

}  // namespace

int townOf(const std::string& map) {
    int best = kCount - 1;
    size_t length = 0;  // the longest beginning wins: moc_para is not Morocc
    for (int i = 0; i < kCount; ++i) {
        const std::string maps = kTowns[i].maps;
        for (size_t at = 0; at < maps.size();) {
            const size_t end = maps.find(' ', at), n = end - at;
            if (n > length && map.compare(0, n, maps, at, n) == 0) best = i, length = n;
            at = end + 1;
        }
    }
    return best;
}

int towns() { return kCount; }

const char* townName(int town, settings::Lang l) {
    const Town& t = kTowns[std::clamp(town, 0, kCount - 1)];
    return l == settings::Lang::Uk ? t.uk : l == settings::Lang::Ru ? t.ru : t.en;
}

}  // namespace uagfx::questlog
