#pragma once
// What has been found in the files of the repository, in the panel of the explorer: each file with its lines under it.

#include "chats.h"

namespace orbit {

// `enter`, `down`: struck in the field above, for the list. It begins the search when the words are others.
void found_list(Model* m, Repo* r, Str words, bool enter, bool down);
u64 found_id(); // of the list, to know whether the keyboard is there
// "48 in 12 file", for the last words given; empty: nothing to say yet.
Str found_count();

} // namespace orbit
