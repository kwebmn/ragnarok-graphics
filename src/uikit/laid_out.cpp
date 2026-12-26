#include "uikit/laid_out.hpp"

#include "uikit/applying.hpp"

namespace uagfx::uikit {

void showLaid(Rml::ElementDocument& doc, Rml::DataModelHandle model) {
    const Applying applying;  // as in Context::Update: a slider's «change» here is not a person's
    if (model) model.Update();
    doc.Show(Rml::ModalFlag::None, Rml::FocusFlag::None);  // lays it out
}

void layAgain(Rml::ElementDocument& doc, Rml::DataModelHandle model) {
    const Applying applying;
    if (model) model.Update();
    doc.UpdateDocument();
}

}  // namespace uagfx::uikit
