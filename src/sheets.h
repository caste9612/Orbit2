#pragma once
// What is written and read beside the chats: for each repository its notes, which are kept outside of it, and the files that
// have been opened. They are saved by themselves, as soon as one goes elsewhere: a chat finds them as they are on the screen.
// What another program has written meanwhile is never covered: the user chooses. Everything here is for the interface thread.

#include "celere/celere.h"
#include "celere/app/page_pictures.h"
#include "celere/ui/reader.h"
#include "files.h"
#include "session.h"

namespace orbit {

constexpr u32 k_most_sheets = 16; // of a repository, the notes being the first: each has a file watched

struct Stretch { // of a line: bytes
    u32 from = 0, to = 0;
};

struct Sheet {
    edit::Document text;
    bool there = false;     // its text has been asked for: only when it is looked at
    char path[520] = "";    // from the repository, with '/'; empty: the notes
    bool passing = false;   // opened to have a look: the next one takes its place, unless something is written in it
    bool closing = false;   // it goes when it is saved
    bool here = false;      // the keyboard was in it, in the last frame
    bool held = false;      // its file is being moved, or thrown away: nothing is written meanwhile
    bool new_file = false;  // it is not in the last commit: every line is new, and none is marked
    bool invented = false;  // of a picture: git is not asked
    const char* problem = nullptr; // it could not be saved
    bool picture = false;   // it is looked at, and not written: there is no text
    app::PictureViewState look; // also of a drawing, which has its text too (page.h)...
    os::FileStamp drawn;        // ...and the file as it was when it was drawn
    i32 go_to = -1;         // a line to go to, once it has been read...
    Stretch go_piece;         // ...and what is chosen in it
    bool go_change = false; // or to the first of the lines that have changed, as soon as git has said which
    u64 seen = 0, tried = 0; // the revisions of the text: the last one seen, and the last one saved without being asked
    f64 edited = 0;          // when it was changed last
    bool whole = false;      // an HTML that is a page of its own (html_whole), as it was at...
    u64 whole_of = 0;        // ...this revision, and one
    bool writing = false;    // of a Markdown, a drawing or an HTML: its text is on the screen, and not the page it is (page.h)
    ui::Reader page;
    app::PagePictures pictures; // those of the page
    bool paged = false;      // there is one
    u64 page_of = 0;         // the revision of the text it was made of
    i32 page_line = -1;      // a line of the text it is to be at, and a heading
    char page_heading[200] = "";
    LinePlace last;          // where one was the last time...
    bool goes_back = false;  // ...and is to be again, once it has been read
    f64 draft_at = 0;        // what was written in it and not saved cannot be read now: when it is tried again
    os::Command* diff = nullptr;
    u64 diff_of = 0;         // what was asked to git: a file, as it was
    u32 diff_failed = 0;     // how many times in a row it has not answered...
    f64 diff_due = 0;        // ...and when it is asked again
    Arena lines_arena;
    FileDiff lines;          // which are not as in the last commit
};

struct Sheets {
    Arena arena; // this, and the sheets
    char repository[600] = "";
    char kept_in[700] = "";  // the folder of the notes, of every repository; empty: they are not kept
    Sheet* items[k_most_sheets] = {};
    u32 count = 0, current = 0;
    u32 first_tab = 0; // of the files, the first there is room for
    bool in_view = false;
    bool with_gone = false;  // among the lines of a file those that are no longer there are shown too: while one looks at what to commit
    bool take_focus = false; // the keyboard goes to the one on the screen
    Str insert;              // for the notes, in this frame: beside() takes it
    ui::EditorCommand command = ui::EditorCommand::None; // chosen in the menu, for the text in front at the next frame
    bool would_take = false;        // a file is being dragged over the notes
    bool insert_at_pointer = false; // the caret goes there first, and the text at the next frame
    bool as_text = false;    // a Markdown opens as it is written, and not as a page (Model::as_text)
    bool wrap = false;       // a long line of code goes on in the row below (Model::wrap)
    bool changed = false;    // others are open, or another is in front: for who keeps the session
    char wanted[520] = "";   // a file to open at the start of the next frame, when nothing draws the sheets any more
    i32 wanted_line = -1;
    Stretch wanted_piece;
    bool wanted_stays = false;
    bool wanted_change = false;
    char wanted_heading[200] = ""; // of a page
};

bool is_picture(Str path); // by its name
bool is_site(const Sheet& sheet); // not a file: its path is the address of a site of this computer (site_address.h)
Sheets* sheets_make(const char* repository, const char* kept_in);
// What there was the last time, read when it is looked at: each at the place where it was left.
void sheets_restore(Sheets* s, const SavedRepo& from);
LinePlace sheet_place(const Sheet& sheet); // where one is in it
// The file the notes of a repository are kept in, in that folder; empty: nowhere.
void sheets_notes_path(const char* kept_in, const char* repository, char (&out)[1000]);
// The scratchpad of the first Orbit under the notes, on the screen or not; nothing, if it is in them already. False: it cannot be, now.
bool sheets_take_notes(Sheets* s, Str theirs);
void sheets_free(Sheets* s);                             // saved
void sheets_update(Sheets* s, const Files* files, bool shown); // every frame, for the repository in view; `shown`: they are on the screen
void sheets_leave(Sheets* s);                            // no longer in view: saved, and not watched
void sheets_save_now(Sheets* s);                         // the program ends: it waits for the files

inline Sheet* sheet_now(const Sheets* s) { return s->items[s->current]; }
void sheet_show(Sheets* s, u32 which);
// A file of the repository; `line`, from 0, to go to it, or -1. `stays`: false, it is only to have a look.
void sheet_open(Sheets* s, Str path, i32 line, bool stays, Stretch piece = {});
void sheet_open_site(Sheets* s, Str address);            // the one of that server, if it is open; it goes to that page
void sheet_open_heading(Sheets* s, Str path, i32 line, Str heading); // from a link of another page, or of this one
void sheet_open_change(Sheets* s, Str path);             // at the first line that has changed, to have a look
bool sheet_next_change(Sheet* sheet, bool forward);      // to the one after (before) where one is; false: there is none
void sheet_close(Sheets* s, u32 which);                  // not the notes
void sheet_save(Sheets* s, Sheet* sheet);                // asked for: also over what others have written
void sheet_rewritten(Sheets* s, Sheet* sheet);           // its text was changed from the page it is shown as: it stays a page, and is saved
void sheet_left(Sheets* s, Sheet* sheet);                // the keyboard has gone elsewhere
void sheet_revert(Sheets* s, Sheet* sheet, const edit::Hunk& piece); // lines that changed together are again as in the last commit, with a notice to go back
void sheets_notice();                                    // every frame, whatever is on the screen: whether that was pressed
bool sheet_unsaved(const Sheet& sheet);

// The file at that path, or those in that folder, are about to move: they are saved, and then held. To be asked again at the
// next frame while it answers Waits; No: there is one that cannot be saved without the user. Then one of the three.
enum class Hold : u8 { Yes, Waits, No };
Hold sheets_hold(Sheets* s, Str path);
Hold sheets_saved(Sheets* s, Str path);        // only the first half: they are as on the screen, and nothing is held
void sheets_moved(Sheets* s, Str from, Str to); // they go on there
void sheets_gone(Sheets* s, Str path);          // they close
void sheets_release(Sheets* s);                 // nothing has happened

void sheets_invent(Sheets* s, Str notes, Str path, Str text, Str hunks); // for a photograph
void sheets_invent_picture(Sheets* s, Str path);                         // the same; the file is there, from the current folder

} // namespace orbit
