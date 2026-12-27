#pragma once
// What git says of a repository, read from the lines it writes: which files are not as in the last commit, by how
// many lines, and which it leaves out. Plain computations on texts: nothing here runs git.

#include "celere/core/base.h"

namespace celere {
struct Arena;
}

namespace orbit {
using namespace celere;

enum class Change : u8 { None, New, Modified, Deleted, Conflict };

struct FileChange {
    Str path; // from the folder that was opened, with '/'
    Change change = Change::None;
    u32 added = 0, removed = 0;
    bool counted = false; // git counts the lines of what it follows; those of a new file are for who has the file
};

struct GitNews {
    FileChange* files = nullptr; // in the order of their paths, after git_news_sort
    u32 count = 0, room = 0;
    Str* ignored = nullptr; // files, and folders without their last '/'
    u32 ignored_count = 0, ignored_room = 0;
    char branch[128] = "";
    char last[44] = ""; // the commit one is at; "(initial)": there is none yet
    u32 added = 0, removed = 0; // in all: git_news_total
    bool partial = false;       // the new files were too many to count their lines: the total is not one
};

// A line of `git status --porcelain=v2 --branch --untracked-files=all --ignored=matching --no-renames`. `below`: the folder
// that was opened, from the root of the repository ("src/", or nothing): what is outside of it is left out.
void git_status_line(GitNews* news, Arena* arena, Str line, Str below);
void git_news_sort(GitNews* news);
// A line of `git diff --numstat --no-renames HEAD`. After git_news_sort.
void git_numstat_line(GitNews* news, Str line, Str below);
void git_news_total(GitNews* news);

// Where a file differs from the last commit, from a line of `git diff -U0 HEAD -- file` that begins with "@@". False: another line.
struct LineHunk {
    u32 line = 0;               // from 0: the first of those that are new; if none is, the one the others were before
    u32 added = 0, removed = 0; // lines
};
bool git_hunk(Str line, LineHunk* out);

FileChange* git_find(const GitNews& news, Str path); // null: as in the last commit, or not known to git
bool git_changed_below(const GitNews& news, Str folder); // some file in it, however deep
bool git_ignores(const GitNews& news, Str path); // it, or a folder it is in

// A path as git writes it: between quotation marks, as in C, when there is one in it, or a backslash, or a control character.
Str git_plain_path(Str path, Arena* arena);

i32 path_order(Str a, Str b); // byte by byte: below 0 when a comes first

} // namespace orbit
