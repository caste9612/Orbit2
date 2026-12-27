#pragma once
// The text of the terminals, and that of files and notes: which font, and how large. One choice for each, kept with the session.

#include "celere/celere.h"

namespace orbit {
using namespace celere;

constexpr u32 k_text_size = 14, k_smallest_text = 9, k_largest_text = 32;

struct Lettering {
    char family[64] = ""; // empty: that of the theme
    u32 size = k_text_size;
};

gfx::FontId lettering_font(const Lettering& l);
gfx::FontId lettering_heavier(const Lettering& l); // the words of a language, the titles
bool lettering_zoom(Lettering* l, i32 by); // 0: as it comes. False: it is the same

// The settings. The fonts are those of this machine that all have one width, seen as they are; what is chosen is there at
// once, behind the dialog too.
void settings_ask(bool of_files); // which of the two is in front: where one is
bool settings_dialog(Lettering* terminals, Lettering* files, f32 height); // true: another choice
void lettering_close(); // before the program ends
void lettering_invent(const char* const* families, u32 count); // for a picture

} // namespace orbit
