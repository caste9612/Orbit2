#pragma once
// A file written in Markdown, read as a page. It is what one sees when it is opened; its text is one key away, at the same place.
// So are a drawing (SVG), and an HTML, which a browser shows (html.h).

#include "lettering.h"
#include "sheets.h"

namespace orbit {

bool page_can(const Sheet& sheet);   // it is a Markdown, a drawing (SVG) or a whole HTML, and there is something to read
bool page_shown(const Sheet& sheet); // and it is on the screen as a page, or as what is drawn
bool drawing_shown(const Sheet& sheet);
bool html_shown(const Sheet& sheet);
void page_turn(Sheet* sheet, bool as_page);
// Declares it. What was clicked in it is for who asks (link_path).
ui::Reader* page_ready(Sheet* sheet); // the page of the text as it is now
ui::ReaderSignal page_show(Sheet* sheet, const char* repository, const Lettering& text, ui::Color color, const ui::ReaderInput& in);

} // namespace orbit
