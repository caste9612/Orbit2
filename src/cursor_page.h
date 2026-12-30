#pragma once
// The cursor of what one writes, in the settings: some ways that are ready, each thing of them, and a field where to try it.

#include "cursors.h"

namespace orbit {

bool cursor_page(CursorChoice* cursor, bool turned); // `turned`: it was not in view until now. True: another choice

} // namespace orbit
