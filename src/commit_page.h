#pragma once
// What there is to commit, in the explorer in place of the tree: commit.h says what it does.

#include "commit.h"

namespace orbit {

void commit_page(Model* m, Repo* r, ui::Color color); // under the name of the repository, to the bottom
void commit_open(const Repo& r);                      // and the keyboard is in the message; or back to the tree

} // namespace orbit
