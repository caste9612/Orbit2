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

struct Ignored { // by git
    Str path; // of a folder without its last '/'
    bool folder = false;
};

struct GitNews {
    FileChange* files = nullptr; // in the order of their paths, after git_news_sort
    u32 count = 0, room = 0;
    Ignored* ignored = nullptr; // a folder that is, and not what is in it
    u32 ignored_count = 0, ignored_room = 0;
    char branch[128] = "";
    char last[44] = ""; // the commit one is at; "(initial)": there is none yet
    bool follows = false;   // the branch has one on the server that it goes with...
    u32 ahead = 0, behind = 0; // ...and these are the commits that only one of the two has, as of the last time it was asked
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

struct FileDiff { // of one file, as `git diff -U0` tells it
    LineHunk* hunks = nullptr;
    u32 count = 0, room = 0;
    Str* gone = nullptr; // the lines that are no longer there, those of a hunk after those of the one before
    u32 gone_count = 0, gone_room = 0;
    bool whole = true;   // `gone` has them all: of too many it has some
};
void file_diff_line(FileDiff* diff, Arena* arena, Str line); // one line of what git writes, after the other
bool file_diff_has_gone(const FileDiff& diff); // there are some, and they are as many as the hunks say

FileChange* git_find(const GitNews& news, Str path); // null: as in the last commit, or not known to git
bool git_changed_below(const GitNews& news, Str folder); // some file in it, however deep
bool git_ignores(const GitNews& news, Str path); // it, or a folder it is in
const Ignored* git_ignored(const GitNews& news, Str path); // it is one of them, by itself

// A path as git writes it: between quotation marks, as in C, when there is one in it, or a backslash, or a control character.
Str git_plain_path(Str path, Arena* arena);

i32 path_order(Str a, Str b); // byte by byte: below 0 when a comes first

bool branch_name_ok(Str name); // git would take it for a new one, and a command line reads it as it is

} // namespace orbit
