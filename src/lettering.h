#pragma once
// The text of the terminals: which font, and how large. One choice for all of them, kept with the session.

#include "celere/celere.h"

namespace orbit {
using namespace celere;

constexpr u32 k_text_size = 14, k_smallest_text = 9, k_largest_text = 32;

struct Lettering {
    char family[64] = ""; // empty: that of the theme
    u32 size = k_text_size;
};

gfx::FontId lettering_font(const Lettering& l);
bool lettering_zoom(Lettering* l, i32 by); // 0: as it comes. False: it is the same

// The fonts of this machine that a terminal can be in, seen as they are; what is chosen is there at once, behind the dialog too.
void lettering_ask();
bool lettering_dialog(Lettering* l, f32 height); // true: another choice
void lettering_close();                          // before the program ends
void lettering_invent(const char* const* families, u32 count); // for a picture

} // namespace orbit
