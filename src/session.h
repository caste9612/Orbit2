#pragma once
// What was open, kept as a text a person can read: the repositories, and the chats of each.
//
//     repo D:\Progetti\Misure
//     color 3
//     wide 1350 1000 1000 1000 1000 1000
//     tall 1000 1000 1000 1000 1000 1000
//     chat 5f0c...-... La tabella dei turni
//     talked
//     in D:\Progetti\Misure\web
//     heard 3f205e07
//     asks Lo aggiungo anche alle prove?
//     reads
//     writes Sì, e poi:\nle prove
//     named I turni
//     shell
//     current 1
//     one
//     beside 500 open
//     notes 12 14
//     file src/tema.cpp
//     at 120 134
//     sheet 1
//     folder src
//     below 400
//     run Dev
//     run-in web
//     run-does npm run dev
//     front 0
//     text 15
//     font JetBrains Mono
//     editor 16
//     editor-font Consolas
//     markdown text
//
// "color" is the one the repository is known by; "wide" and "tall", how the window is shared among the columns of its chats, and
// each column among the chats in it: a thousand is an equal part. "current" is the place of the chat that was in front in its repository, "front" that of the repository. Counted from 0.
// "heard" is of the chat before it: the question it ended with, which the user has said needs no answer (a number made from its text);
// "asks", the one that is waiting for an answer; "named", the name the user has given it; "reads": it is shown to be read, and not as a terminal; "writes",
// what was being written to it there, its lines and its backslashes with one before. "one": the chats of that repository are seen one at a time.
// "away": it is in a window of its own, at that place and that large; "row": reduced to one; "under": the other windows can cover it.
// "talked": there is a conversation to go back to; "in", the folder it is of, where it is not the repository (one begun by hand in a terminal);
// of a shell, the one it had gone to.
// "beside" is the share of the room that notes and files have, in thousandths, and whether they are there; "file" one that is
// open, "sheet" which is in front (0: the notes); "at", and "notes" for those, the first line that was in view and the one of the caret. "folder" is
// one that is open in the tree. "below" is the share of the height that what is run has under the chats, in thousandths; "run", what the play button
// starts: its name, its folder and its command. "text" and "font" are of all the terminals, "editor" and "editor-font" of files and notes,
// where they are not as they come. "markdown text": those files are opened as they are written, and not as pages.

#include "key_choices.h"
#include "lettering.h"
#include "notices.h"
#include "cursors.h"
#include "palettes.h"
#include "runs.h"

namespace celere {
struct Arena;
}

namespace orbit {
using namespace celere;

constexpr u32 k_most_repos = 16;
constexpr u32 k_most_in_repo = 6;
constexpr u32 k_most_files = 15; // open beside the chats: with the notes, k_most_sheets

struct LinePlace { // in a text: the first line in view, and that of the caret. From 0
    u32 top = 0, caret = 0;
};
// A chat in a window of its own (away.h). Its place is in pixels of the screens, frame included; no width: it was never opened.
struct Away {
    bool is = false;
    bool row = false;   // reduced to one row...
    bool above = true;  // ...and over the other windows, also of other programs
    i32 x = 0, y = 0, width = 0, height = 0;
};
struct SavedChat {
    bool claude = true;
    bool talked = false;   // something was said in it: its conversation is on the disk, or was
    char session[40] = "";
    char name[128] = ""; // what it calls itself
    char own[128] = "";  // what the user calls it
    char folder[600] = ""; // its conversation is of this one, and not of the repository; empty: of that
    u32 heard = 0;
    char asks[400] = "";
    bool cut = false;   // it was in the middle of a turn: if its program has ended since, it stopped half way
    bool reads = false; // it is shown to be read, and not as a terminal
    Away away;
    Str writes;         // what the user was writing to it there: of who gives it, or in the arena of session_read
};
struct SavedRepo {
    char folder[600] = "";
    SavedChat chats[k_most_in_repo];
    u32 count = 0;
    u32 current = 0;
    bool one = false;
    u32 columns = 0; // 0: as they come
    u32 color = 0;
    u32 wide[k_most_in_repo] = {}, tall[k_most_in_repo] = {}; // zero: as they come
    u32 beside = 0;      // 0: never opened
    bool beside_open = false;
    char files[k_most_files][520] = {};
    u32 file_count = 0;
    u32 sheet = 0;
    LinePlace notes, at[k_most_files]; // where one was in each
    Str folders;                       // open in the tree, one on each line: of who gives them, or in the arena of session_read
    RunEntry run;                      // what the play button starts; without a command: nothing yet
    u32 below = 0;                     // 0: as it comes
};
struct SavedSession {
    SavedRepo repos[k_most_repos];
    u32 count = 0;
    u32 current = 0;
    u32 explorer = 0; // how wide it is; 0: as it comes
    Lettering lettering, editor;
    bool as_text = false;
    bool wrap = false;
    bool updates_itself = true;
    NoticeChoices notices;
    KeyChoices keys;
    LookChoice look;
    CursorChoice cursor;
};
Str session_write(const SavedSession& s, Arena* arena);
void session_read(Str text, SavedSession* out, Arena* arena); // lines it does not understand are left out
bool session_whole(Str text); // it is one, to its end. (Of a file that is of zeros, or cut, or of something else: no)

u64 key_of_path(Str path); // the same for "C:\a" and "c:/A": in the names of the files that are kept for a repository

} // namespace orbit
