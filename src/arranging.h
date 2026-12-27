#pragma once
// How the chats of a repository stand: one beside the other, one above the other, in as many columns as one likes, or as
// it comes. A button that is a drawing of how they are, and a list of drawings to choose from.

#include "chats.h"
#include "layout.h"

namespace orbit {

void arrange_as(Model* m, Repo* r, u32 columns); // layout.h; 0: as it comes
void arrange_next(Model* m, Repo* r);            // the one after this in the list
void arrange_button(Model* m, Repo* r, const Arrangement& now);

} // namespace orbit
