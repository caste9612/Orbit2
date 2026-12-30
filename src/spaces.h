#pragma once
// The room between the sections of the window: each stands on a ground of its own, with round corners. Interface thread.

#include "celere/celere.h"

namespace orbit {
using namespace celere;

f32 spaces();       // between two sections, and around them: logical pixels. 0: they touch, with a line between them
f32 border_width(); // of what is between two sections: that room, or the line
f32 corner();       // of a section
bool loose();       // the names of the chats and each chat are sections too
ui::Color ground(); // what is seen between them

// A section. What is in it is cut at its corners. `width`: 0, what is left.
void section_begin(f32 width, const char* kind);
void section_edge(ui::Color border = {}, f32 thick = 1); // the last thing in it. `border`: lit, for as long as it is to be looked at
void section_end(ui::Color border = {}, f32 thick = 1);  // the two together

} // namespace orbit
