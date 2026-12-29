#pragma once
// The colours, in the settings: some sets that are ready, and a small window in which one clicks what is to be of another colour.

#include "palettes.h"

namespace orbit {

bool theme_page(LookChoice* look, bool turned); // `turned`: it was not in view until now. True: another choice: theme_use, from the next frame
void theme_use(const LookChoice& look);         // before anything is drawn

} // namespace orbit
