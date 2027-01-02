#pragma once
// What can be run in a repository: what its file says, .orbit/run.json, the same that the Orbit of before reads and that is
// in the repository for whoever works at it; and what is found by looking at what is there. No window here.
//
//     { "configurations": [
//         { "name": "Dev", "command": "npm run dev", "cwd": "web" }
//     ] }

#include "celere/core/base.h"

namespace celere {
struct Arena;
}

namespace orbit {
using namespace celere;

struct RunEntry {
    char name[64] = "";
    char command[600] = "";
    char folder[260] = ""; // where, inside the repository, with '/'; empty: in it
};
constexpr u32 k_most_entries = 32;
struct RunList {
    RunEntry items[k_most_entries];
    u32 count = 0;
    bool there = false;  // the file is
    bool broken = false; // it is not JSON: what there was before stays
    bool held = false;   // ...or somebody holds it at this moment: then it is broken too
};
inline bool run_same(const RunEntry& a, const RunEntry& b) { return str_eq(a.command, b.command) && str_eq(a.folder, b.folder); }
Str run_name_of(Str command); // of one that nobody has given a name: what it does, as much of it as there is room for
bool run_folder_inside(Str folder); // it does not go out of the repository: the file may have come with the work of somebody else

void runs_read(Str text, RunList* out);
// `before`: the file as it is. What it says that is not known here stays there: of an entry that has not changed, and of the rest.
Str runs_write(const RunList& list, Str before, Arena* arena);

// What the repository can do, found in the files of its tools: what is used all the time first. From a job.
void runs_find(const char* repository, RunList* out);

} // namespace orbit
