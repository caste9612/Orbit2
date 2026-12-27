#pragma once
// How the repository has changed, a day at a time: one that is chosen is shown in the explorer.

#include "chats.h"

namespace orbit {

void days_page(Repo* r, f32 width);
void day_name(i32 date, char (&out)[40]); // "Oggi", "Ieri", "Giovedì", "18 dicembre"

} // namespace orbit
