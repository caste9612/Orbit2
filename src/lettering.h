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

// Its page in the settings. The fonts are those of this machine that all have one width, seen as they are. `of_files`: which of the
// two is in front. `turned`: it was not in view until now. True: another choice.
bool lettering_page(Lettering* terminals, Lettering* files, bool* of_files, bool turned);
void lettering_close(); // before the program ends
void lettering_invent(const char* const* families, u32 count); // for a picture

} // namespace orbit
