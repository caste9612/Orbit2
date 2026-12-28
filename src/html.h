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
    Str note;             // a piece of it was pointed at: where it is written, for the notes
    bool focused = false; // the page has the keyboard
};
HtmlSignal html_show(Sheet* sheet, const char* repository, ui::Color color, bool take_focus); // declares it
bool html_pointing();                         // the next click in it points at a piece of it...
void html_point(bool on);
void html_point_there();                      // ...or that is the one where the right button was pressed
void html_hear(Sheets* s);                    // what was done in the page: a text of it was changed, and is written in its file
web::Pointed html_pointed();                  // where the right button was pressed
void html_select_all();
void html_again();                            // it is read again
void html_back();                             // of a site: to the page before
void html_find(Str words, bool match_case);   // at every frame; empty: nothing is looked for
void html_find_step(i32 by);
web::Found html_found();
void html_told(const char* repository, const FilesTold& told); // what the page is made of may have changed
void html_frame_end();                        // at the end of the frame: a page that was not declared is not on the screen
void html_close();
void html_invent(const char* picture);        // for a photograph: what the browser had drawn

} // namespace orbit
