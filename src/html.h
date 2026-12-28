#pragma once
// An HTML file, seen as a browser shows it: with the engine that is part of Windows (celere/web/web.h), which starts with the
// first page and ends a little after the last one has left the screen. There is one, for the page in front.

#include "sheets.h"

#include "celere/web/web.h"

namespace orbit {

void html_init(const char* data_folder);      // where the browser keeps what is its own
bool html_is(Str path);                       // by its name
bool html_whole(const edit::Document& d);     // a page, and not a piece of one, nor the empty shell of a site that is built
struct HtmlSignal {
    Str link;             // a file of the repository, "/docs/uso.html#avvio", or an address of the web: it was clicked, and it does not go there by itself
    bool focused = false; // the page has the keyboard
};
HtmlSignal html_show(Sheet* sheet, const char* repository, bool take_focus); // declares it
web::Pointed html_pointed();                  // where the right button was pressed
void html_select_all();
void html_find(Str words, bool match_case);   // at every frame; empty: nothing is looked for
void html_find_step(i32 by);
web::Found html_found();
void html_told(const char* repository, const FilesTold& told); // what the page is made of may have changed
void html_frame_end();                        // at the end of the frame: a page that was not declared is not on the screen
void html_close();

} // namespace orbit
