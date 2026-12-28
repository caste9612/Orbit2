#pragma once
// Looking for a text in the sheet in front, a file or the notes: a strip above it, that covers nothing, and the places it is in lit in
// the text; what is to take its place, in a second row; and in a strip of the same kind, the line to go to. What is looked for stays from
// one sheet to the other. A Markdown that is read as a page is searched as it is read. (Not in the terminals: the user does not want it there.)

#include "celere/celere.h"
#include "celere/ui/editor.h"
#include "celere/ui/reader.h"

namespace orbit {
using namespace celere;

struct Searched {
    edit::Document* text;
    ui::Reader* page = nullptr; // it is this that is in front
    bool html = false;          // or this same text, as a browser shows it
};
void find_open(const Searched& in, bool replacing = false); // with what is selected there, if it is in one line
void line_open(edit::Document* d);                         // the line to go to
bool find_is_open();
void find_step(i32 by);            // 1: on; -1: back
void find_light(Str words);        // what is looked for in all the files is lit in the one in front too, while the strip is closed
// Before the text is declared, one after the other. The second is true while the keyboard is in the strip.
void find_look(edit::Document* d, ui::EditorLook* look, ui::EditorInput* in, ui::Color color);
void find_look(ui::Reader* page); // the same, for a page
void find_look_html();            // and for one that the browser shows
bool find_strip(const Searched& in, f32 width, bool* closed);
// The same, for the line to go to: `leaves`, the keyboard goes back to the text.
bool line_strip(edit::Document* d, bool* leaves);
void find_close();                 // before the program ends, too

} // namespace orbit
