#pragma once
// Looking for a text in the sheet in front, a file or the notes: a strip above it, that covers nothing, and the places it is in lit in
// the text; what is to take its place, in a second row; and in a strip of the same kind, the line to go to. What is looked for stays from
// one sheet to the other. (Not in the terminals: the user does not want it there.)

#include "celere/celere.h"
#include "celere/ui/editor.h"

namespace orbit {
using namespace celere;

void find_open(edit::Document* d, bool replacing = false); // with what is selected there, if it is in one line
void line_open(edit::Document* d);                         // the line to go to
bool find_is_open();
void find_step(i32 by);            // 1: on; -1: back
void find_light(Str words);        // what is looked for in all the files is lit in the one in front too, while the strip is closed
// Before the text is declared, one after the other. The second is true while the keyboard is in the strip.
void find_look(edit::Document* d, ui::EditorLook* look, ui::EditorInput* in, ui::Color color);
bool find_strip(edit::Document* d, f32 width, bool* closed);
// The same, for the line to go to: `leaves`, the keyboard goes back to the text.
bool line_strip(edit::Document* d, bool* leaves);
void find_close();                 // before the program ends, too

} // namespace orbit
