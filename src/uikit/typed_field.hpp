#pragma once

namespace uagfx::uikit {

// 3.0.27-beta.84 (F202): a field one types into -
//   <ua-field class="field" data-attr-caret="at" data-attr-anchor="from">{{words}}<span class="caret"
//     data-if="typing" data-class-off="!blink"></span></ua-field>
// While its caret is shown (class «typed» then) the caret is seen, however long the words are: they stand scrolled by
// it, as in any field of a window (until now they ran past the right edge, the caret with them); without a caret their
// beginning is.
// `caret` - the byte of the words it stands before, `anchor` - the other end of what is chosen, on a ground of the
// field's image-color (a field has no picture of its own to colour); -1 or none of them: at the words' end, nothing
// chosen. Done at the layout and the update, so in the same frame: nothing to call.
void registerTypedField();  // <ua-field> known to the markup; once, after Rml::Initialise

}  // namespace uagfx::uikit
