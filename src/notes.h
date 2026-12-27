#pragma once
// The sheet of notes, where prompts are prepared: which lines go together, and so what is sent to a chat. A title ("# ...")
// holds what is under it as far as the next one; where there is no title, an empty line divides. What the title says is for
// the user, and is not sent. Plain computations on a text.

#include "celere/edit/document.h"

namespace orbit {
using namespace celere;

struct Piece {
    u32 from = 0, to = 0; // lines, the last one left out; none: they are the same
    u32 body = 0;         // the first after the title
};
Piece piece_at(edit::Document* d, u32 line);
Str piece_text(const edit::Document& d, const Piece& piece, Arena* arena); // without the empty lines around it; empty: there is nothing to send

} // namespace orbit
