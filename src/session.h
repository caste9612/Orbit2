#pragma once
// What was open, kept as a text a person can read: the repositories, and the chats of each.
//
//     repo D:\Progetti\Misure
//     chat 5f0c...-... La tabella dei turni
//     shell
//     current 1
//     front 0
//
// "current" is the place of the chat that was in front in its repository, "front" that of the repository. Counted from 0.

#include "celere/core/base.h"

namespace celere {
struct Arena;
}

namespace orbit {
using namespace celere;

constexpr u32 k_most_repos = 16;
constexpr u32 k_most_in_repo = 6;

struct SavedChat {
    bool claude = true;
    char session[40] = "";
    char name[128] = "";
};
struct SavedRepo {
    char folder[600] = "";
    SavedChat chats[k_most_in_repo];
    u32 count = 0;
    u32 current = 0;
};
struct SavedSession {
    SavedRepo repos[k_most_repos];
    u32 count = 0;
    u32 current = 0;
};
Str session_write(const SavedSession& s, Arena* arena);
void session_read(Str text, SavedSession* out); // lines it does not understand are left out

} // namespace orbit
