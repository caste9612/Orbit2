#pragma once
// The panel between the explorer and the chats: the notes of the repository and the files that are open; or, while one is with
// git, its history.

#include "chats.h"

namespace orbit {

constexpr ui::Keys k_turn_page = {Key::V, Mod_Ctrl | Mod_Shift}; // of a Markdown: the page, or its text
constexpr ui::Keys k_read_again = {Key::F5}; // an HTML, or a site
constexpr ui::Keys k_wrap_lines = {Key::Z, Mod_Alt}; // of a text for a machine: those of one for people always go on in the row below
constexpr ui::Keys k_close_file = {Key::W, Mod_Ctrl}; // the one in front; in a terminal it is of the program

struct BesideSignal {
    bool send = false;  // what is chosen in the notes goes to the chat: beside_take
    bool close = false; // the panel
    bool history = false; // back to it, from a file that was over it
    bool find = false;  // a text is looked for in the one in front
    bool replace = false, line = false; // the same, to change it; a line to go to
    bool wrap = false;  // the long lines: in the row below, or no longer
    bool in_notes = false, in_file = false; // the keyboard is there
    bool paste_other = false; // in the notes, files or a picture
    i32 turn = 0;   // of a Markdown: to read it as a page (1), or to write in it (-1)
    bool outside = false; // the page, in the browser of the user
    Str note;       // for the notes: where the piece of a page is written that was pointed at
    Str link;       // clicked in a page: where it leads is for link_path to say
    i32 change = 0; // to the next lines that have changed (1), or to those before (-1)
    i32 larger = 0; // the text, by so much: the wheel was turned with Ctrl
};
// Of the repository in view; `to`: the name of the chat the notes go to, empty if there is none that can take them; `text`: of
// the files, and one larger that of the notes; `alone`: there is no panel on the left of it.
BesideSignal beside(Model* m, Repo* r, f32 width, Str to, const Lettering& text, bool alone);
// Whether the pointer is on the notes, and they can be written in: what is dropped there is for them.
bool beside_on_notes(const Repo& r);
// What goes to the chat: what is selected in the notes, or the piece the caret is in. Empty: there is nothing.
Str beside_take(Repo* r, Arena* arena);

} // namespace orbit
