#pragma once
// Which chat of a repository has written a file last, by what their conversations say from the beginning, with those of the
// agents they have sent to work. talk.h knows only of the last turn, and what is not committed yet may be of many.

#include "chats.h"

namespace orbit {

// The files that a line of a conversation says were written, each with its whole path. Not what was only set out to: of a
// request that was refused, or that failed, there is nothing on the disk.
using TakeFile = void (*)(void* user, Str path, i64 when);
void wrote_line(Str line, void* user, TakeFile take);

// Of one repository at a time: the one that is asked of. At every frame, while it is wanted; `now`: another number, and what
// has been written since is read too. 0: it is being read, and nothing is known; else another number each time it has been.
u32 wrote_update(const Model& m, const Repo& r, u32 now);
i32 wrote_by(Str path);  // from the repository: the place in Model::chats of that chat; -1: none of those that are there
void wrote_close();      // before the program ends

} // namespace orbit
