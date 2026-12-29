#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// 3.0.28-beta.31 (the owner 29.12: «делай» - the items' descriptions in the interface's language): the words of
// uaro-graphics\item-texts.zip (tools/item_words.py) - an item a record: 0x1E, its number, its lines (UTF-8, the
// game's ^RRGGBB colours in them). Names of things and jobs stay as the game has them. An item not in it is shown as
// the game's table has it (English): its figures are not sure
namespace uagfx::itemwords {

class Book {
public:
    explicit Book(std::string text = "");
    size_t size() const { return at_.size(); }
    bool lines(int id, std::vector<std::string>& out) const;  // false, `out` as it was: not in it

private:
    std::string text_;
    std::vector<std::pair<int, uint32_t>> at_;  // by the number: where its lines begin
};

}  // namespace uagfx::itemwords
