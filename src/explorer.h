#pragma once
// The panel on the left: what the chats are writing now, and under it the files of the repository.

#include "chats.h"

namespace orbit {

void explorer(Model* m); // of the repository in view, as wide as Model::explorer
void explorer_questions(Model* m); // whether to throw a file away: after everything else
void explorer_search(const Repo& r); // a text in all the files: with what is selected in the file one is in, if it is in one line
void explorer_take_keyboard();
bool explorer_has_keyboard(); // in the last frame there was one
void file_menu(Model* m, Repo* r, Str path); // of the file declared just before
void folder_arrow(bool open);
void copy_path(const Repo& r, Str path, bool whole); // `whole`: as Windows has it; otherwise from the repository
// In the Explorer of Windows: never opened, since opening a program starts it.
void show_outside(const Repo& r, Str path);

} // namespace orbit
