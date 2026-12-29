#pragma once
#include <string>

namespace uagfx::win {

// 3.0.28-beta.37: uaRO.exe's GetTextExtentPoint32W answered from core/text_sizes for the words it measured before
bool installTextSizes();
void setTextSizes(bool on);  // [debug] text_sizes, at once
std::string takeTextSizesCounts();  // for the driver's 30 s line

}  // namespace uagfx::win
