#pragma once
// The history of a repository, as a drawing: what the chats have not committed yet, the commits with their branches, and over
// them how much was done in the last two months. A commit that is chosen is shown in the explorer.

#include "chats.h"

namespace orbit {

void past_page(Model* m, Repo* r, f32 width);
void past_page_close(); // before the program ends

} // namespace orbit
