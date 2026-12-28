#pragma once
// What was open, kept as a text a person can read: the repositories, and the chats of each.
//
//     repo D:\Progetti\Misure
//     color 3
//     wide 1350 1000 1000 1000 1000 1000
//     tall 1000 1000 1000 1000 1000 1000
//     chat 5f0c...-... La tabella dei turni
//     heard 3f205e07
//     asks Lo aggiungo anche alle prove?
//     reads
//     writes Sì, e poi:\nle prove
//     named I turni
//     shell
//     current 1
//     one
//     beside 500 open
//     file src/tema.cpp
//     sheet 1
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
// "beside" is the share of the room that notes and files have, in thousandths, and whether they are there; "file" one that is
// open, "sheet" which is in front (0: the notes). "text" and "font" are of all the terminals, "editor" and "editor-font" of files and notes,
// where they are not as they come. "markdown text": those files are opened as they are written, and not as pages.

#include "lettering.h"

namespace celere {
struct Arena;
}

namespace orbit {
using namespace celere;

constexpr u32 k_most_repos = 16;
constexpr u32 k_most_in_repo = 6;
constexpr u32 k_most_files = 15; // open beside the chats: with the notes, k_most_sheets

struct SavedChat {
    bool claude = true;
    char session[40] = "";
    char name[128] = ""; // what it calls itself
    char own[128] = "";  // what the user calls it
    u32 heard = 0;
    char asks[400] = "";
    bool reads = false; // it is shown to be read, and not as a terminal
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
};
struct SavedSession {
    SavedRepo repos[k_most_repos];
    u32 count = 0;
    u32 current = 0;
    u32 explorer = 0; // how wide it is; 0: as it comes
    Lettering lettering, editor;
    bool as_text = false;
    bool wrap = false;
};
Str session_write(const SavedSession& s, Arena* arena);
void session_read(Str text, SavedSession* out, Arena* arena); // lines it does not understand are left out

} // namespace orbit
