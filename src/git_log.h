#pragma once
// The commits of a repository, asked to git in the background, and asked again when the last one is another.

#include "celere/core/arena.h"
#include "celere/core/jobs.h"
#include "celere/platform/os.h"
#include "days.h"

namespace orbit {

struct GitLog {
    History history;      // the last answer. Of the first one, the days that are whole so far
    bool known = false;   // there is something to look at
    char last[44] = "";   // the commit one was at when it was asked

    os::Command* command = nullptr;
    JobHandle ending;
    bool ends = false, whole = false;
    Arena arena, next_arena;
    History next;
    u32 failed = 0; // how many times in a row
    f64 due = 0;
};

// Every frame. `arguments`: those of k_history, or of k_history_since. `last`: the commit one is at now. True: the history is another.
bool git_log_update(GitLog* g, const char* folder, const char* arguments, Str last, bool wanted);
void git_log_close(GitLog* g); // as it was before the first time

} // namespace orbit
