#pragma once
// The signs of Orbit, the same wherever they are. What needs the user is a full plate, in amber; what goes on by itself
// is three small bars; what belongs to a repository has the color of that repository.

#include "celere/celere.h"

namespace orbit {
using namespace celere;

ui::Color repo_color(u32 which);
ui::Color added_color();   // of what is new, and of the lines that are
ui::Color removed_color();
void waiting_plate(u32 how_many, bool in_words = true); // else only the number
void working_sign(ui::Color lit);             // the three bars of Celere, one lit at a time
void line_counts(u32 added, u32 removed);     // "+12 -4", each in its color; nothing for none
bool clicked_twice(u64 id);                   // to be asked at each click on that widget: it is the second one in a moment
void file_sign(Str name, bool faint = false); // what kind of file it is: two letters, or a small drawing

} // namespace orbit
