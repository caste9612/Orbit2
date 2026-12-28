#pragma once
// A turn of a conversation as it is read: what Claude said it was about to do, one stage after the other, with what it did then
// until it spoke again; and what it came to. story.h has the steps, one by one; here they are put together. No interface, no files.

#include "story.h"

namespace orbit {

enum class StageKind : u8 {
    Work,   // `said`, and what was done
    Heard,  // `said`: what the user has written meanwhile
    Choice, // `said`: what it has asked with a choice; `reply`
};

struct Stage {
    StageKind kind = StageKind::Work;
    Str said; // in Markdown; empty: it went straight to work
    Str reply;
    const TurnFile* files = nullptr; // each once, in the order they were touched
    u32 file_count = 0;
    u32 commands = 0, failed = 0, looked = 0;
    Str failure; // the last command that went wrong: what it was for
    Str did;     // the commands, one on each line; the last ones, if they are many
    bool ends_badly = false; // nothing went well after that one
    Str running; // a command that has not ended, the last one: what it is for
};

struct Stages {
    Stage* items = nullptr;
    u32 count = 0;
    Str answer;   // in Markdown; empty: it goes on, or it was stopped
    Str question; // the answer ends with it, and it is no longer in there. Empty: it does not
};
Stages stages_of(const Story& s, const Turn& turn, Arena* arena);

} // namespace orbit
