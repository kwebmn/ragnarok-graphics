#include "core/server_lines.hpp"

#include <cctype>

namespace uagfx::serverlines {
namespace {

struct Known {
    Line line;
    const char* begins;
};
constexpr Known kKnown[] = {
    {Line::AutolootAt, "Autolooting items with drop rates of "},
    {Line::AutolootAt, "Автопідбір предметів із шансом дропу "},
    {Line::AutolootAt, "Автоподбор предметов с шансом дропа "},
    {Line::AutolootAt, "Autoloot item dengan drop rate "},
    {Line::AutolootOff, "Autoloot is now off"},
    {Line::AutolootOff, "Автопідбір тепер вимкнено"},
    {Line::AutolootOff, "Автоподбор теперь выключен"},
    {Line::AutolootOff, "Autoloot sekarang nonaktif"},
    {Line::ExpOn, "Gained exp is now shown"},
    {Line::ExpOn, "Отриманий досвід тепер показується"},
    {Line::ExpOn, "Полученный опыт теперь показывается"},
    {Line::ExpOn, "Exp yang didapat sekarang ditampilkan"},
    {Line::ExpOff, "Gained exp will not be shown"},
    {Line::ExpOff, "Отриманий досвід не показуватиметься"},
    {Line::ExpOff, "Полученный опыт не будет показываться"},
    {Line::ExpOff, "Exp yang didapat tidak akan ditampilkan"},
    {Line::ZenyOn, "Gained zeny is now shown"},
    {Line::ZenyOn, "Отримані zeny тепер показуються"},
    {Line::ZenyOn, "Полученные zeny теперь показываются"},
    {Line::ZenyOn, "Zeny yang didapat sekarang ditampilkan"},
    {Line::ZenyOff, "Gained zeny will not be shown"},
    {Line::ZenyOff, "Отримані zeny не показуватимуться"},
    {Line::ZenyOff, "Полученные zeny не будут показываться"},
    {Line::ZenyOff, "Zeny yang didapat tidak akan ditampilkan"},
};

}  // namespace

Line read(const std::string& utf8, std::string* rate) {
    for (const Known& k : kKnown) {
        const std::string begins = k.begins;
        if (utf8.compare(0, begins.size(), begins) != 0) continue;
        if (k.line != Line::AutolootAt) return k.line;
        size_t end = begins.size();
        while (end < utf8.size() && (std::isdigit(static_cast<unsigned char>(utf8[end])) || utf8[end] == '.' ||
                                     utf8[end] == '%'))
            ++end;
        if (end == begins.size()) return Line::None;
        if (rate) *rate = utf8.substr(begins.size(), end - begins.size());
        return k.line;
    }
    return Line::None;
}

void ExpTeller::said(Line line) {
    if (line == Line::ExpOn) on_ = true;
    if (line == Line::ExpOff) left();
}

void ExpTeller::gained(uint64_t ms) { at_ = ms; }

void ExpTeller::left() { on_ = false, at_ = 0; }

bool ExpTeller::tells(uint64_t ms) const {
    constexpr uint64_t kHeardMs = 120000;
    return on_ || (at_ && ms - at_ < kHeardMs);
}

}  // namespace uagfx::serverlines
