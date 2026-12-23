#include "uikit/restyle.hpp"

#include <RmlUi/Core.h>

namespace uagfx::uikit {

void restyle(const std::vector<Rml::ElementDocument*>& docs) {
    Rml::Factory::ClearStyleSheetCache();
    Rml::Factory::ClearTemplateCache();
    for (Rml::ElementDocument* d : docs)
        if (d) d->ReloadStyleSheet(false);
}

}  // namespace uagfx::uikit
