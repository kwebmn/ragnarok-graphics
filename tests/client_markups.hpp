#pragma once
#include <string>
#include <vector>

// The live windows' markup (R"RML(...)RML" in src/win and src/uikit) as the tests lay it out: read from the sources
// themselves, so a new window is looked at too - its bindings taken out, each {{word}} «Words», each data-for one row,
// each data-if shown
namespace clientmarkups {

struct Markup {
    std::string name, rml;  // the source file's name without its folder and ending
};

// `typed`: the words one types - those right before a caret - this line instead of «Words»
std::vector<Markup> all(const std::string& typed = "Words");

}  // namespace clientmarkups
