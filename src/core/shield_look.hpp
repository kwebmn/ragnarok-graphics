#pragma once

// 3.0.29-beta.70 (R-2KR9SK: «не відображаються пара видів щитів в руках, там вроді можливо підміну картинки зробити»):
// uaRO.exe shows a shield in the hand by its item's number, and knows ten of them (FUN_0064be60: 2101-2108, Holy Guard,
// Sacred Mission without a slot); with any later one the hand looked empty. It has four shields drawn for the hand, and
// which of them a class has (FUN_00639a30: knights and crusaders all four, acolytes, merchants and thieves the first
// two, the rest the Guard). A shield the game does not know is shown as the one of the four its item's picture is most
// like; a class that has no such one drawn shows the Guard, which every class has.
namespace uagfx::shieldlook {

enum Look : int { None = 0, Guard = 1, Buckler = 2, Shield = 3, Mirror = 4 };  // the game's own numbers

// The one of the four an item of the left hand is like; None: a book, an arm guard, a thing we do not know
int like(int item);

// What is shown of `look`: `drawn(look)` - whether the class has it. A class that has none of them (a knight on his
// Peco) keeps it: the game draws nothing, and has it as he dismounts
template <class Drawn>
int fitting(int look, Drawn drawn) {
    return look != None && !drawn(look) && drawn(Guard) ? int(Guard) : look;
}

const char* name(int look);  // for the log

}  // namespace uagfx::shieldlook
