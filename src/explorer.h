#pragma once
// The panel on the left: what the chats are writing now, and under it the files of the repository.

#include "chats.h"

namespace orbit {

void explorer(Model* m); // of the repository in view, as wide as Model::explorer
// In the Explorer of Windows: never opened, since opening a program starts it.
void show_outside(const Repo& r, Str path);

} // namespace orbit
