#pragma once
// What the user asks for from the tree, one thing at a time: the sheets that are open on what moves are saved before, and go
// with it; the work itself is of a job (disk.h).

#include "chats.h"
#include "disk.h"

namespace orbit {

// `from`: what is there, for another name and for the bin; `to`: the path it is to have. Both from the repository, with '/'.
// False: the one before is not over yet, or it is for a picture.
bool disk_ask(const Repo& r, DiskWork what, Str from, Str to);
void disk_update(Model* m); // at the start of every frame, before anything draws the sheets
void disk_close();          // before the program ends: it waits

} // namespace orbit
