#pragma once
// The panel on the left: what the chats are writing now, and under it the files of the repository.

#include "chats.h"

namespace orbit {

void explorer(Model* m, f32 width); // of the repository in view
void explorer_questions(Model* m); // whether to throw a file away: after everything else
void explorer_search(const Repo& r); // a text in all the files: with what is selected in the file one is in, if it is in one line
void explorer_search_name(); // a file, by its name
void explorer_search_ends(); // back to the files
void explorer_take_keyboard();
bool explorer_has_keyboard(); // in the last frame there was one
Str explorer_taken(); // the file or the folder that has just been pressed, from the repository: it may be on its way somewhere. Once
void explorer_moving(Str path);           // before explorer(): what is being dragged; empty, nothing
bool explorer_takes();                    // after it: let go now it is for the shelf, or from there for the tree
void explorer_let_go(Repo* r);            // it was
void file_menu(Model* m, Repo* r, Str path); // of the file declared just before
void folder_arrow(bool open);
void being_written(); // the pen, and the word for it: at the end of the row of a file
bool is_written(const Model& m, const Repo& r, Str path); // by a chat, now
Str last_folders(Str path); // "examples/pannello", of "src/examples/pannello/main.cpp": which of those that have the same name
void copy_path(const Repo& r, Str path, bool whole); // `whole`: as Windows has it; otherwise from the repository
// In the Explorer of Windows: never opened, since opening a program starts it.
void show_outside(const Repo& r, Str path);

} // namespace orbit
