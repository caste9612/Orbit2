#pragma once
// Looking for a text in all the files of a repository: git does it (git grep), which leaves out what .gitignore says and what
// is not a text. It begins again when other words are written, and when a file changes. No interface here.

#include "celere/celere.h"

namespace orbit {
using namespace celere;

constexpr u32 k_most_found = 2000; // lines: who has more has to look for something else

struct FoundLine {
    Str text;            // without the room before it, and not all of it when it is very long
    u32 line = 0;        // from 0
    u32 column = 0;      // bytes, from the beginning of the line in the file
    u32 from = 0, to = 0; // where the words are, in `text`
};
struct FoundFile {
    Str path; // from the repository, with '/'
    u32 first = 0, count = 0;
    bool closed = false; // its lines are not shown
};
struct Found {
    Arena arena;
    char words[256] = "";
    FoundFile* files = nullptr;
    FoundLine* lines = nullptr;
    u32 file_count = 0, file_room = 0, line_count = 0, line_room = 0;
    bool more = false; // there were too many
};

void found_begin(Found* f, Str words);  // empty again
bool found_take(Found* f, Str line);    // one of those of `git grep -z -n --column`; false: it is not one, or there is no room
void found_keep_closed(const Found& before, Found* f); // the files that were closed are closed
usize grep_words(Str words, char* out, usize capacity); // between quotation marks, as git reads its arguments

// Every frame, while it is wanted. `written`: another number when a file of the repository has changed. Null: nothing to show yet.
Found* inside_search(const char* repository, Str words, u32 written);
bool inside_searching(); // the answer is not whole
void inside_stop();      // nobody looks at it any more
void inside_close();     // the program ends
void inside_invent(Str lines); // "path:line:column:text": for a picture

} // namespace orbit
