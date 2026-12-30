#pragma once
// The cursor of what one writes, in the settings: some ways that are ready, each thing of them, and a field where to try it.

#include "cursors.h"

namespace orbit {

// As the framework wants it. `repo`: the colour of the repository one is in.
ui::CaretLook caret_of(const CursorChoice& cursor, ui::Color repo);
bool cursor_page(CursorChoice* cursor, bool turned); // `turned`: it was not in view until now. True: another choice

} // namespace orbit
