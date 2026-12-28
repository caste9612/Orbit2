#pragma once
// A conversation of Claude Code from its beginning, to be read: what the user asked each time, what was done for it one step
// after the other, and what it came to. talk.h says how things stand now, in little room; this keeps all that is worth reading
// again, which is small: of a conversation of hundreds of megabytes nearly everything is what the tools have answered.
// It is made of the same lines, in their order, and lines can be added while it goes on. Nothing here opens a file.

#include "celere/core/arena.h"
#include "celere/core/base.h"

namespace orbit {
using namespace celere;

enum class StepKind : u8 {
    Said,   // `text`: its words, in Markdown
    Wrote,  // `text`: the path of a file, whole; `added` and `removed`: the lines of it
    Ran,    // `text`: a command, or an agent sent to work: what for, on one line
    Looked, // it has read or searched `times` times, one after the other
    Chose,  // `text`: what it has asked with a choice; `reply`: what was answered, when it was
    Heard,  // `text`: what the user has written while it was at work
};

struct Step {
    StepKind kind = StepKind::Said;
    bool failed = false; // it was refused, or it ended badly
    bool open = false;   // it has no answer yet
    bool last = false;   // Said: with this the turn ends
    u32 added = 0, removed = 0, times = 0;
    Str text, reply;
    Str call; // the request, for its answer
    i64 when = 0;
};

struct Turn {
    Str asked; // whole, as it was written; empty: the conversation began before what is known of it
    i64 began = 0, ended = 0; // in seconds since 1970; `ended`: of the last thing in it
    u32 first = 0, count = 0; // its steps
    bool stopped = false, failed = false; // by the user; by an error, and then the last step says which
};

struct Story {
    Arena words, step_memory, turn_memory; // each of the last two is an array that grows in its place
    Step* steps = nullptr;
    Turn* turns = nullptr;
    u32 step_count = 0, turn_count = 0;
};

void story_open(Story* s);
void story_close(Story* s);
void story_line(Story* s, Str line);

// What a turn has done to the files, each one once and in the order they were first touched.
struct TurnFile {
    Str path;
    u32 added = 0, removed = 0;
};
struct TurnWork {
    TurnFile* files = nullptr;
    u32 file_count = 0;
    u32 added = 0, removed = 0;
    u32 commands = 0, commands_failed = 0;
    const Step* answer = nullptr; // what it came to; none for as long as it goes on, or if it was stopped
};
TurnWork story_work(const Story& s, const Turn& turn, Arena* arena);

} // namespace orbit
