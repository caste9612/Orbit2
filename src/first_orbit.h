#pragma once
// What the first Orbit keeps of what is open in it: its repositories, and the chats of each. Only read, never written: it may be running,
// and it goes on with them. Plain computations on texts: who opens the files is from_orbit.h.
//
// In its folder (%APPDATA%\com.visialab.lume) there are
//     windows/<id>.json        for each of its windows that is open, and
//     windows-restore.json     a list of the same, for those it will open again: {"folder": ..., "key": ...}
//     sessions/<name>.json     where the name is a number made from a key:
//         "<key of the window>|<its folder>"   the repositories of the window, in their order: {"repos": [...]}
//         "<key of the window>|#terminals"     the chats of each: {"repos": [{"root": ..., "tabs": [{"kind": "claude", "chat": {"id": ..., "cwd": ...}}]}]}

#include "session.h"

namespace orbit {

constexpr u32 k_most_first_chats = 12, k_most_first_repos = 32;
struct FirstRepo {
    char folder[600] = "";
    SavedChat chats[k_most_first_chats]; // those that were used; only what it knows of them: session, name, own, folder, talked
    u32 count = 0;
    bool notes = false; // its scratchpad has something that is not in ours
};
struct FirstOrbit {
    FirstRepo repos[k_most_first_repos];
    u32 count = 0;
};
struct FirstWindow {
    char key[80] = "", folder[600] = "";
};
bool first_window(Str json, FirstWindow* out);      // false: it has no key, as those of an older one
void first_file(Str key, Str what, char (&out)[32]); // the name of the file of "<key>|<what>"
void first_repos(Str json, FirstOrbit* out);        // added to those that are there already
void first_terminals(Str json, FirstOrbit* out);    // the same, and its chats to each

// Its scratchpad under our notes. Empty: there is nothing in it, or it is in them already.
Str first_notes(Str ours, Str theirs, Arena* arena);

} // namespace orbit
