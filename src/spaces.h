#pragma once
// The room between the sections of the window (board 51): each stands by itself on the ground, with round corners. Interface thread.

#include "celere/celere.h"

namespace orbit {
using namespace celere;

constexpr f32 k_space = 5;  // between two sections, and around them: logical pixels
constexpr f32 k_corner = 8; // of a section

ui::Color ground(); // what is seen between them

// A section. What is in it is cut at its corners. `width`: 0, all that is left; `height` too.
void section_begin(const char* kind, f32 width = 0, f32 height = 0); // one of a kind in the window
// `border`: lit, for as long as there is something to look at in it. Otherwise it is so while the keyboard is in there.
void section_end(ui::Color border = {});
void section_edge(u64 id, ui::Color border = {}); // the last thing in a box, with that id, that is a section by itself

} // namespace orbit
