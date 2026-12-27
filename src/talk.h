#pragma once
// What a conversation of Claude Code says of its last turn: what the user asked, and the files it has written since. The
// conversation is a file with an object of JSON on each line, and lines are added while it goes on. Nothing here opens it.

#include "celere/core/base.h"

namespace orbit {
using namespace celere;

constexpr u32 k_most_touched = 24;

struct Touched {
    char path[520] = ""; // as Claude Code writes it: whole, with the separators of Windows
    char call[72] = "";  // the request to write it, for as long as it has no answer
    bool writing() const { return call[0] != 0; }
};

struct Talk {
    char asked[600] = ""; // on one line; cut, if it is long
    Touched files[k_most_touched]; // the last one first
    u32 count = 0;
    u32 others = 0; // more, that there was no room for
};

void talk_line(Talk* talk, Str line); // one line of the conversation, in their order

} // namespace orbit
