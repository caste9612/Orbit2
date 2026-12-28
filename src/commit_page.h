#pragma once
// What there is to commit, in the panel on the left while it is of git: commit.h says what it does.

#include "commit.h"

namespace orbit {

void commit_page(Model* m, Repo* r, ui::Color color); // under the name of the repository, to the bottom
void commit_write(const Repo& r);                     // the keyboard goes to the message
bool commit_has_keyboard();                           // the message, or the files

} // namespace orbit
